//! The extension that draws the `widgets` and `live_activities` of app.json (LLP 1126.000).
use super::*;
use contract::snapshot::{compile_drawn, row_lists, timelines, Declaration, Entry};
use exact_apple_stamp::plist::{Entitlements, PlistOptions};
use sha2::{Digest, Sha256};
use std::fmt::Write as _;

/// The first iOS whose widgets have a container background. An older iPhone runs the app alone.
const MINIMUM_OS: &str = "17.0";

type Entries = std::collections::BTreeMap<String, Entry>;

/// The build calls this once before the app's link, which takes minutes.
pub(crate) fn entries(app_dir: &Path, manifest: &contract::Manifest) -> Result<Entries> {
    compile_drawn(app_dir, manifest)
        .map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))
}

/// The table of the `live_activities`, or nothing for an app without one.
fn activities(entries: &Entries) -> String {
    let mut rows = String::new();
    for (kind, entry) in entries {
        if let Declaration::Activity(_) = entry.declaration {
            let shape = contract::snapshot::shape_digest(&entry.plan);
            let shown = entry.public;
            let viewport =
                entry.plan.resources.iter().any(|resource| {
                    entry.plan.str(resource.name) == contract::snapshot::VIEWPORT_SLOT
                });
            let _ = writeln!(
                rows,
                "  {kind:?}: DeclaredActivity(shape: {shape:?}, shown: {shown:?}, viewport: {viewport}),"
            );
        }
    }
    return_if!(rows.is_empty() => rows);
    format!("let declaredActivities: [String: DeclaredActivity] = [\n{rows}]\n")
}

/// The `WidgetBundle` that names each entry of app.json.
fn bundle(
    widgets: &[&contract::Widget],
    kinds: &[contract::EntityKind],
    activities: &str,
) -> String {
    let hidden = exact_scene::state::HIDDEN;
    let mut swift =
        format!("import SwiftUI\nimport WidgetKit\nlet hiddenState: UInt32 = {hidden}\n");
    if chooses(widgets) {
        swift += "import AppIntents\n";
    } else {
        swift += "struct WidgetSelection { func apply(_ session: UnsafeMutableRawPointer) -> Bool { true } }\n";
    }
    for kind in kinds {
        swift += &choices::entity(kind, widgets);
    }
    for (index, widget) in widgets.iter().enumerate() {
        let words = || widget.words();
        let name = widget.title.clone().unwrap_or_else(words);
        let description = widget.description.clone().unwrap_or_else(words);
        let families = widget.families.iter().map(|family| format!(".{family}"));
        let families = families.collect::<Vec<_>>().join(", ");
        let kind = &widget.kind;
        let source = if let Some(configuration) = &widget.configuration {
            swift += &choices::swift(widget, configuration, kinds);
            let intent = choices::intent(widget);
            format!("AppIntentConfiguration(kind: {kind:?}, intent: {intent}.self, provider: ChoicesProvider<{intent}>(kind: {kind:?}))")
        } else {
            format!("StaticConfiguration(kind: {kind:?}, provider: WidgetProvider(kind: {kind:?}))")
        };
        let _ = write!(
            swift,
            "private struct Widget{index}: Widget {{\n\
             \x20 var body: some WidgetConfiguration {{\n\
             \x20   {source} {{\n\
             \x20     WidgetContent(entry: $0)\n\
             \x20   }}.declared({}, {}, [{families}])\n\
             \x20 }}\n\
             }}\n",
            literal(&name),
            literal(&description),
        );
    }
    // A bundle takes at most ten widgets, or bundles of widgets.
    let groups: Vec<_> = (0..widgets.len()).collect();
    let mut body = String::new();
    for (index, group) in groups.chunks(10).enumerate() {
        let rows: String = group.iter().map(|i| format!("    Widget{i}()\n")).collect();
        let _ = write!(
            swift,
            "private struct Group{index}: WidgetBundle {{\n\x20 var body: some Widget {{\n{rows}\x20 }}\n}}\n"
        );
        let _ = writeln!(body, "    Group{index}().body");
    }
    if !activities.is_empty() {
        body += "    ActivityWidget()\n";
        swift += activities;
    }
    let _ = write!(
        swift,
        "@main struct {NAME}: WidgetBundle {{\n\x20 var body: some Widget {{\n{body}\x20 }}\n}}\n"
    );
    swift
}

/// Whether an activity has buttons.
fn presses(entries: &Entries) -> bool {
    entries
        .values()
        .any(|entry| matches!(&entry.declaration, Declaration::Activity(a) if a.press.is_some()))
}

fn widgets(entries: &Entries) -> Vec<&contract::Widget> {
    entries
        .values()
        .filter_map(|entry| match &entry.declaration {
            Declaration::Widget(widget) => Some(widget),
            _ => None,
        })
        .collect()
}

/// Whether the Edit Widget sheet of a widget has a row.
fn chooses(widgets: &[&contract::Widget]) -> bool {
    widgets.iter().any(|widget| widget.configuration.is_some())
}

/// A Swift string literal. The manifest admits no control character in a label.
pub(super) fn literal(text: &str) -> String {
    format!("\"{}\"", text.replace('\\', "\\\\").replace('"', "\\\""))
}

/// A session opens a plan that names no entry. The file has the entry's name.
fn plan(entry: &Entry) -> Vec<u8> {
    let mut plan = entry.plan.clone();
    plan.snapshot_entry.clear();
    plan.snapshot_refresh = None;
    plan.activity_slots.clear();
    plan.encode()
}

/// The name of each widget and Live Activity in the list that an update is compared with (LLP 1126.000 D13). The digest
/// covers what the binary alone holds: the entry of app.json, the drawing, and the names that the
/// app saves the values by.
pub(crate) fn digests(
    app_dir: &Path,
    manifest: &contract::Manifest,
    app: &exact_plan::Plan,
) -> Result<Vec<String>> {
    use exact_delivery::{IOS_ACTIVITY, IOS_WIDGET};
    let keys = [("widgets", IOS_WIDGET), ("live_activities", IOS_ACTIVITY)];
    return_if!(keys.iter().all(|(key, _)| manifest.json[key].get(0).is_none()) => Ok(Vec::new()));
    let manifest = crate::build::activities::for_plan(manifest, app, false);
    let entries = entries(app_dir, &manifest)?;
    let refused = |errors: Vec<_>| Failure::check(contract::format_compile_errors(&errors));
    let saved = timelines(&entries, app).map_err(refused)?;
    let widgets = manifest.widgets()?;
    let kinds = manifest.entity_kinds(&widgets)?;
    let lists = row_lists(&manifest, app).map_err(refused)?;
    let declared = keys.iter().flat_map(|(key, name)| {
        let rows = manifest.json[key].as_array().into_iter().flatten();
        rows.map(move |widget| (name, widget))
    });
    let names = declared.filter_map(|(name, widget)| {
        let kind = widget["kind"].as_str()?;
        let saved = saved.iter().find(|row| row.kind == kind);
        let saved = saved.map(|row| (&row.value, &row.resources));
        // Without a row of the app the digest is that of an entry alone.
        let mut binary = vec![json!(widget), json!(saved)];
        let widget = widgets.iter().find(|widget| widget.kind == kind);
        for (kind, list) in kinds.iter().zip(&lists) {
            if widget.is_some_and(|widget| widget.offers(&kind.kind)) {
                let words = (&kind.kind, &kind.title, &kind.within);
                binary.push(json!([words, list.value, list.resources]));
            }
        }
        let mut digest = Sha256::new_with_prefix(json!(binary).to_string());
        digest.update(plan(entries.get(kind)?));
        let digest = digest.finalize();
        Some(format!("{name}{kind}#{digest:x}"))
    });
    Ok(names.collect())
}

/// Write the generated sources to `work`, and compile them with the extension's own.
fn module(
    work: &Path,
    entries: &Entries,
    kinds: &[contract::EntityKind],
    sdk_name: &str,
    sdk: &str,
    triple: &str,
) -> Result<(Vec<String>, bool)> {
    fs::create_dir_all(work)?;
    let (header, scene) = scene_headers(false, false, true, true, true, false);
    fs::write(work.join("Scene.h"), header)?;
    fs::write(work.join("Scene.swift"), scene)?;
    let widgets = widgets(entries);
    let activities = activities(entries);
    let presses = presses(entries);
    let mut bundle = bundle(&widgets, kinds, &activities);
    if presses {
        let _ = writeln!(bundle, "let pressPath = {:?}", contract::snapshot::PRESS);
    } else {
        bundle += r#"struct WidgetTarget: Sendable {
  let link: URL?
  init(_ address: String?) { link = address.flatMap { URL(string: "exact3://" + $0) } }
}
"#;
    }
    if !activities.is_empty() && !presses {
        bundle += "func activityButtons(_: [WidgetItem], _: String, _: String) -> some View { EmptyView() }\n";
    }
    fs::write(work.join("Declared.swift"), bundle)?;

    let mut args = strings(&["--sdk", sdk_name]);
    args.extend(swift_link::optimized_module(NAME, "6", sdk, triple));
    args.push("-I".into());
    args.push(work.display().to_string());
    args.push("-import-objc-header".into());
    args.push(root().join("apple/include/Session.h").display().to_string());
    for name in ["WidgetDriver", "WidgetProvider", "WidgetText", "WidgetView"] {
        let file = root().join(format!("apple/widget/{name}.swift"));
        args.push(file.display().to_string());
    }
    let mut optional = Vec::new();
    let choices = chooses(&widgets);
    if choices {
        optional.push("widget/WidgetChoices");
    }
    if !kinds.is_empty() {
        optional.push("widget/WidgetRows");
    }
    if !activities.is_empty() {
        optional.extend(["activities/Attributes", "widget/ActivityView"]);
    }
    if presses {
        optional.extend(["activities/Press", "widget/ActivityPress"]);
    }
    for name in optional {
        let file = root().join(format!("apple/{name}.swift"));
        args.push(file.display().to_string());
    }
    for name in ["Scene.swift", "Declared.swift"] {
        args.push(work.join(name).display().to_string());
    }
    Ok((args, choices))
}

/// The session library that lays the widgets out. An activity's state arrives as JSON.
fn session(simulator: bool, activities: bool) -> Result<PathBuf> {
    let target = catalogue::target(simulator);
    let base = Path::new("target/skelios");
    let mut flags = Vec::new();
    let mut dir = "target/skelios/rust-widget".to_owned();
    if activities {
        dir += "-activities";
        flags.extend(["--cfg", "exact_activities"]);
    }
    let mut args = rust_archive_in(target, &dir, "exact-apple-session");
    catalogue_flags(&mut flags, "rust-native", true);
    flags.extend_from_slice(release_size_flags(target, false));
    push_rustflags(&mut args, &flags);
    push_own_std(&mut args, target, false);
    args.push("--message-format=json-render-diagnostics".into());
    let cargo = catalogue::device_cargo(&root(), base, &mut args)?;
    core_product::run_archive(cargo, &args, "exact_apple_session")
}

pub(super) fn package(
    ctx: &SwiftLinkInputs<'_>,
    opts: &PlistOptions,
    app: &Entitlements,
) -> Result<()> {
    let declared = |key: &str| ctx.manifest.json[key].get(0).is_some();
    return_if!(!declared("widgets") && !declared("live_activities") => Ok(()));
    let entries = entries(ctx.app_dir, ctx.manifest)?;
    let extension = ctx.bundle.join(EXTENSION);
    let newer = opts
        .minimum_os
        .split('.')
        .next()
        .and_then(|major| major.parse().ok());
    let newer = newer.is_some_and(|major: u32| major >= 17);
    let minimum_os = if newer { &opts.minimum_os } else { MINIMUM_OS };
    let opts = PlistOptions {
        minimum_os: minimum_os.to_owned(),
        ..opts.clone()
    };
    let point = json!({"NSExtensionPointIdentifier": "com.apple.widgetkit-extension"});
    let info = publication::extension_info(&opts, NAME, "widgets", point);
    publication::prepare_extension(&extension, &info)?;
    for (kind, entry) in &entries {
        fs::write(extension.join(format!("{kind}.plan")), plan(entry))?;
    }

    let work = ctx.out.join("widgets");
    let triple = ctx.triple.replace(ctx.minimum_os, minimum_os);
    let kinds = ctx.manifest.entity_kinds(&ctx.manifest.widgets()?)?;
    let (mut args, choices) = module(&work, &entries, &kinds, ctx.sdk_name, ctx.sdk, &triple)?;
    let presses = presses(&entries);
    let session = session(ctx.options.simulator, declared("live_activities"))?;
    args.push(session.display().to_string());
    if choices || presses {
        fs::write(ctx.out.join("protocols.json"), INTENTS)?;
        collect(ctx, &mut args, "widget");
    }
    let executable = extension.join(NAME);
    args.extend(strings(&["-Xlinker", "-dead_strip", "-o"]));
    args.push(executable.display().to_string());
    let sections = swift_link::link_extension(
        &mut args,
        &extension,
        ctx.options.simulator,
        &app.widget_extension(ctx.manifest),
    )?;
    run_swift(&args, ctx.swift_cache_root)?;
    sections.remove()?;
    if choices || presses {
        let system = (minimum_os, triple.as_str());
        let mut intents = vec![work.join("Declared.swift")];
        if presses {
            intents.push(root().join("apple/activities/Press.swift"));
        }
        extract(ctx, system, &extension, NAME, "widget", &intents)?;
    }
    publication::finish_extension(&extension, &executable, ctx.options.simulator)
}

#[cfg(test)]
#[path = "declared_tests.rs"]
mod tests;
