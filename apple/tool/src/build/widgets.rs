//! One WidgetKit bundle: the app's declared widgets, its own extension, or its recording button
//! and Live Activity (LLP 1172.016 E10).
use super::*;
use exact_module_schema::local::{self, media};
use serde_json::{json, Value};
use swift_link::SwiftLinkInputs;

pub(super) mod choices;
pub(crate) mod declared;
pub(crate) mod own;
pub mod tools;

pub(super) const EXTENSION: &str = "PlugIns/ExactWidgets.appex";
const NAME: &str = "ExactWidgets";

pub(crate) fn check(
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    standalone_development: bool,
) -> std::result::Result<(), String> {
    return_if!(manifest.json.get("controls").is_none() => Ok(()));
    let refuse = |need: &str| {
        format!("Recording controls need {need}. Remove controls from app.json to build without the button.")
    };
    reject_if!(!standalone_development || publication::supports_multiple_scenes(plan) =>
        refuse("a single-window standalone iOS development build"));
    let ios = &manifest.json["host"]["ios"];
    reject_if!(ios.get("minimumOS").is_none() || exact_apple_stamp::plist::minimum_os(manifest, Some("18.0")).is_err() =>
        refuse("host.ios.minimumOS of 18.0 or later"));
    reject_if!(!local::requests_background_audio(&manifest.json) =>
        refuse("audio in host.ios.backgroundModes"));
    reject_if!(["widgets", "live_activities"].iter().any(|key| manifest.json[key].get(0).is_some()) =>
        refuse("the built-in Live Activity alone. Remove widgets and live_activities"));
    let calls = plan
        .modules
        .iter()
        .filter(|m| local::provider_interface(plan.str(m.package)) == media::PACKAGE_ID)
        .map(|m| plan.str(m.declared))
        .collect::<Vec<_>>();
    reject_if!(!calls.contains(&media::START) || !calls.contains(&media::STOP) ||
        calls.iter().any(|name| media::VIDEO_CALLS.contains(name)) =>
        refuse(&format!("{} and {} from {} without video capture", media::START, media::STOP, media::PACKAGE_ID)));
    Ok(())
}

fn intent(ctx: &SwiftLinkInputs<'_>) -> PathBuf {
    ctx.out.join("RecordingIntent.swift")
}

fn placed(ctx: &SwiftLinkInputs<'_>) -> PathBuf {
    ctx.out.join("PlacedWidgets.swift")
}

/// What Xcode reads of App Intents in a Swift module.
const INTENTS: &str = r#"["AnyResolverProviding", "AppEntity", "AppEnum", "AppIntent", "AppIntentsPackage", "AppShortcutProviding", "AppShortcutsProvider", "DynamicOptionsProvider", "EntityQuery", "IntentValueQuery", "LiveActivityIntent", "Resolver", "TransientEntity"]"#;

fn collect(ctx: &SwiftLinkInputs<'_>, args: &mut Vec<String>, target: &str) {
    collect_values(ctx.out, args, target, "protocols.json");
}

fn collect_values(out: &Path, args: &mut Vec<String>, target: &str, protocols: &str) {
    args.extend(strings(&[
        "-Xfrontend",
        "-const-gather-protocols-file",
        "-Xfrontend",
        &out.join(protocols).display().to_string(),
        "-emit-const-values-path",
        &out.join(format!("{target}.swiftconstvalues"))
            .display()
            .to_string(),
    ]));
}

fn app_sources<'a>(ctx: &'a SwiftLinkInputs<'_>) -> Vec<(PathBuf, &'a str)> {
    let mut files = Vec::new();
    if let Some(swift) = ctx.own.placed_widgets.as_deref() {
        files.push((placed(ctx), swift));
    }
    if let Some(tools) = &ctx.own.tools {
        files.push((ctx.out.join("AppTools.swift"), &tools.swift));
    }
    if ctx.own.activity_presses {
        let press = include_str!("../../../activities/Press.swift");
        files.push((ctx.out.join("ActivityPress.swift"), press));
    }
    files
}

pub(super) fn link(
    ctx: &SwiftLinkInputs<'_>,
    sources: &mut Vec<PathBuf>,
    args: &mut Vec<String>,
) -> Result<()> {
    let files = app_sources(ctx);
    if !files.is_empty() || ctx.manifest.json.get("controls").is_some() {
        if let Some((module, _)) = shortcut_provider(ctx.out, ctx.own.packages.local_swift())? {
            return Err(Failure::check(conflict(module, "generated app intents")));
        }
    }
    if !files.is_empty() {
        for (path, swift) in files {
            fs::write(&path, swift)?;
            sources.push(path);
        }
        fs::write(ctx.out.join("protocols.json"), INTENTS)?;
        collect(ctx, args, "app");
    }
    let_or_return!(Some(control) = ctx.manifest.json.pointer("/controls/0") => Ok(()));
    let title = control["title"].as_str().unwrap();
    let kind = control["kind"].as_str().unwrap();
    let symbol = control["symbol"].as_str().unwrap();
    let shared = include_str!("../../../widgets/RecordingIntent.swift");
    fs::write(
        intent(ctx),
        format!(
            r#"{shared}
extension RecordAudio {{ static let title: LocalizedStringResource = {title:?} }}
let recordingKind = "{id}.{kind}"
let recordingSymbol = "{symbol}"
"#,
            id = ctx.identifier
        ),
    )?;
    fs::write(
        ctx.out.join("protocols.json"),
        r#"["AppIntent", "AudioRecordingIntent", "LiveActivityIntent"]"#,
    )?;
    collect(ctx, args, "app");
    sources.push(intent(ctx));
    sources.push(root().join("apple/widgets/Start.swift"));
    #[cfg(test)]
    if ctx.app_dir == root().join("modules/packages/media/tests/record-control") {
        sources.push(ctx.app_dir.join("ControlTest.swift"));
    }
    Ok(())
}

/// Whether iOS will run the intent in the background, without unlocking, to record.
pub(super) fn records_in_background(data: &Value) -> bool {
    let action = &data["actions"]["RecordAudio"];
    let protocols = action["systemProtocols"].as_array();
    action["openAppWhenRun"] == false
        && action["authenticationPolicy"] == 0
        && action["isAuthPolExplicit"] == true
        && ["AudioRecording", "SessionStarting"].iter().all(|name| {
            let id = json!(format!("com.apple.link.systemProtocol.{name}"));
            protocols.is_some_and(|p| p.contains(&id))
        })
}

fn metadata(ctx: &SwiftLinkInputs<'_>, bundle: &Path, module: &str, target: &str) -> Result<()> {
    let system = (ctx.minimum_os, ctx.triple);
    extract(ctx, system, bundle, module, target, &[intent(ctx)])?;
    let data: Value = serde_json::from_slice(&fs::read(
        bundle.join("Metadata.appintents/extract.actionsdata"),
    )?)
    .map_err(|e| e.to_string())?;
    reject_if!(!records_in_background(&data) =>
        "Missing background recording intent metadata in {module}. Check the Xcode toolchain.");
    Ok(())
}

/// Write what the system reads of the App Intents in `files` into `bundle`, for the oldest system
/// and the triple of its module.
fn extract(
    ctx: &SwiftLinkInputs<'_>,
    (minimum_os, triple): (&str, &str),
    bundle: &Path,
    module: &str,
    target: &str,
    files: &[PathBuf],
) -> Result<()> {
    IntentTarget {
        out: ctx.out,
        sdk: ctx.sdk,
        minimum_os,
        triple,
        bundle,
        executable: None,
    }
    .write(module, target, files)
}

struct IntentTarget<'a> {
    out: &'a Path,
    sdk: &'a str,
    minimum_os: &'a str,
    triple: &'a str,
    bundle: &'a Path,
    executable: Option<&'a Path>,
}

impl IntentTarget<'_> {
    fn write(&self, module: &str, target: &str, files: &[PathBuf]) -> Result<()> {
        // The installed compiler records some source paths relative to its working directory.
        // Xcode resolves those paths again when matching constants to the source list.
        let cwd = std::env::current_dir()?;
        let out = cwd.join(self.out);
        let run = |program, args: &[String]| crate::run_in(&cwd, program, args);
        let compiler = run("xcrun", &strings(&["--find", "swiftc"]))?;
        let toolchain = Path::new(&compiler)
            .ancestors()
            .nth(3)
            .ok_or("missing toolchain directory")?;
        let version = run("xcodebuild", &strings(&["-version"]))?;
        let sources = out.join("intent-sources");
        let values = out.join("intent-values");
        let files: String = files
            .iter()
            .map(|f| format!("{}\n", cwd.join(f).display()))
            .collect();
        fs::write(&sources, files)?;
        fs::write(
            &values,
            format!(
                "{}\n",
                out.join(format!("{target}.swiftconstvalues")).display()
            ),
        )?;
        let mut args = strings(&[
            "appintentsmetadataprocessor",
            "--force",
            "--module-name",
            module,
            "--output",
            &cwd.join(self.bundle).display().to_string(),
            "--toolchain-dir",
            &toolchain.display().to_string(),
            "--xcode-version",
            version
                .split_whitespace()
                .last()
                .ok_or("missing Xcode build number")?,
            "--sdk-root",
            self.sdk,
            "--platform-family",
            "iOS",
            "--deployment-target",
            self.minimum_os,
            "--target-triple",
            self.triple,
            "--source-file-list",
            &sources.display().to_string(),
            "--swift-const-vals-list",
            &values.display().to_string(),
        ]);
        if let Some(path) = self.executable {
            args.extend(strings(&[
                "--binary-file",
                &cwd.join(path).display().to_string(),
            ]));
        }
        run("xcrun", &args)?;
        Ok(())
    }
}

fn conflict(module: &str, other: &str) -> String {
    format!("AppShortcutsProvider in {module} and {other} both need the app's intent metadata. Remove one of them.")
}

pub(crate) fn check_shortcuts(
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    packages: &native_views::local::Packages,
) -> std::result::Result<(), String> {
    let generated = if manifest.json.get("controls").is_some() {
        "controls"
    } else if manifest.json.pointer("/intents/tools").is_some() {
        "intents.tools"
    } else if plan
        .resources
        .iter()
        .any(|r| plan.str(r.source) == exact_plan::PLACED_WIDGETS)
    {
        "placedWidgets"
    } else if activities::pressed(manifest) {
        "press of live_activities"
    } else {
        return Ok(());
    };
    for (name, sources) in packages.local_swift() {
        for file in sources {
            let text = fs::read_to_string(file).map_err(|e| format!("{}: {e}", file.display()))?;
            if declares_shortcuts(&text) {
                return Err(conflict(name, generated));
            }
        }
    }
    Ok(())
}

// Catch direct declarations at admission. Swift resolves conditional and indirect conformances.
fn declares_shortcuts(text: &str) -> bool {
    if !text.contains("AppShortcutsProvider") {
        return false;
    }
    let mut conditional = 0;
    let mut header = String::new();
    let mut skip_until: Option<&str> = None;
    for line in text.lines() {
        if let Some(end) = skip_until {
            if line.contains(end) {
                skip_until = None;
            }
            continue;
        }
        let line = line.split_once("//").map_or(line, |(code, _)| code).trim();
        if line.starts_with("#if") {
            conditional += 1;
        } else if line.starts_with("#endif") {
            conditional -= 1;
        }
        if conditional != 0 || line.is_empty() {
            continue;
        }
        if let Some((_, tail)) = line.split_once("/*") {
            skip_until = (!tail.contains("*/")).then_some("*/");
            continue;
        }
        if let Some((_, tail)) = line.split_once("\"\"\"") {
            skip_until = (!tail.contains("\"\"\"")).then_some("\"\"\"");
            continue;
        }
        if line
            .split_whitespace()
            .any(|word| matches!(word, "struct" | "enum" | "class" | "extension" | "actor"))
        {
            header.clear();
        } else if header.is_empty() {
            continue;
        }
        let Some((part, _)) = line.split_once('{') else {
            header.push_str(line);
            continue;
        };
        header.push_str(part);
        if let Some((name, protocols)) = header.split_once(':') {
            let mut types = protocols.split(',').map(str::trim);
            if !name.contains('"')
                && types.any(|p| {
                    matches!(
                        p,
                        "AppShortcutsProvider" | "AppIntents.AppShortcutsProvider"
                    )
                })
            {
                return true;
            }
        }
        header.clear();
    }
    false
}

pub(super) fn collect_shortcuts(
    out: &Path,
    module: &str,
    sources: &[PathBuf],
    args: &mut Vec<String>,
) -> std::io::Result<()> {
    // A mention only selects the compiler pass. Swift decides which declarations conform.
    for source in sources {
        if fs::read_to_string(source)?.contains("AppShortcutsProvider") {
            fs::write(out.join("shortcut-protocols.json"), INTENTS)?;
            collect_values(out, args, module, "shortcut-protocols.json");
            return Ok(());
        }
    }
    let values = out.join(format!("{module}.swiftconstvalues"));
    if values.try_exists()? {
        fs::remove_file(values)?;
    }
    Ok(())
}

type SwiftSources<'a> = (&'a str, &'a [PathBuf]);

fn shortcut_provider<'a>(
    out: &Path,
    providers: impl IntoIterator<Item = SwiftSources<'a>>,
) -> Result<Option<SwiftSources<'a>>> {
    let mut selected = None;
    for (name, sources) in providers {
        let values = out.join(format!("{name}.swiftconstvalues"));
        if !values.try_exists()? {
            continue;
        }
        let types: Vec<Value> = serde_json::from_slice(&fs::read(values)?)?;
        for row in types {
            if row["conformances"]
                .as_array()
                .is_some_and(|list| list.iter().any(|p| p == "AppIntents.AppShortcutsProvider"))
            {
                if let Some((other, _)) = selected {
                    let modules = if other == name {
                        name.to_owned()
                    } else {
                        format!("{other} and {name}")
                    };
                    return Err(format!("Multiple AppShortcutsProvider declarations in {modules}. Combine the shortcuts in one provider.").into());
                }
                selected = Some((name, sources));
            }
        }
    }
    Ok(selected)
}

pub(super) fn shortcuts(
    packages: &native_views::local::Packages,
    build: &native_views::local::Build<'_>,
    minimum_os: &str,
    executable: &Path,
) -> Result<()> {
    let Some((module, sources)) = shortcut_provider(build.out, packages.local_swift())? else {
        return Ok(());
    };
    write_shortcuts(build.resources, module, || {
        IntentTarget {
            out: build.out,
            sdk: build.sdk,
            minimum_os,
            triple: build.triple,
            bundle: build.resources,
            executable: Some(executable),
        }
        .write(module, module, sources)
    })
}

fn write_shortcuts(
    bundle: &Path,
    module: &str,
    extract: impl FnOnce() -> Result<()>,
) -> Result<()> {
    let metadata = bundle.join("Metadata.appintents");
    reject_if!(metadata.try_exists()? =>
        "AppShortcutsProvider in {module} needs the app's intent metadata. Remove the conflicting app intents or the provider.");
    extract()?;
    let actions: Value = serde_json::from_slice(&fs::read(metadata.join("extract.actionsdata"))?)?;
    reject_if!(actions["autoShortcuts"].get(0).is_none() =>
        "No App Shortcuts extracted for {module}. Check the AppShortcutsProvider and its phrases.");
    Ok(())
}

pub(super) fn package(
    ctx: &SwiftLinkInputs<'_>,
    opts: &mut exact_apple_stamp::plist::PlistOptions,
    app: &exact_apple_stamp::plist::Entitlements,
) -> Result<()> {
    return_if!(own::package(ctx, opts, app)? => Ok(()));
    let files: Vec<_> = app_sources(ctx).into_iter().map(|(path, _)| path).collect();
    if !files.is_empty() {
        let system = (ctx.minimum_os, ctx.triple);
        extract(ctx, system, ctx.bundle, &opts.module_name, "app", &files)?;
        if let Some(tools) = &ctx.own.tools {
            let data: Value = serde_json::from_slice(&fs::read(
                ctx.bundle.join("Metadata.appintents/extract.actionsdata"),
            )?)?;
            for name in &tools.names {
                reject_if!(data["actions"][name].is_null() => "Missing App Intent metadata for {name}. Check the Xcode toolchain.");
            }
        }
    }
    return_if!(ctx.manifest.json.get("controls").is_none() => declared::package(ctx, opts, app));
    metadata(ctx, ctx.bundle, &opts.module_name, "app")?;
    opts.live_activities = true;
    let (args, sections) = link_arguments(ctx, opts, app)?;
    run_swift(&args, ctx.swift_cache_root)?;
    sections.remove()?;
    let bundle = ctx.bundle.join(EXTENSION);
    metadata(ctx, &bundle, NAME, "widget")?;
    publication::finish_extension(&bundle, &bundle.join(NAME), ctx.options.simulator)
}

pub(super) fn extension_info(
    opts: &exact_apple_stamp::plist::PlistOptions,
    simulator: bool,
) -> Value {
    let point = json!({"NSExtensionPointIdentifier": "com.apple.widgetkit-extension"});
    publication::extension_info(opts, NAME, "widgets", point, simulator)
}

pub(super) fn link_arguments(
    ctx: &SwiftLinkInputs<'_>,
    opts: &exact_apple_stamp::plist::PlistOptions,
    app: &exact_apple_stamp::plist::Entitlements,
) -> Result<(Vec<String>, swift_link::SimulatorEntitlements)> {
    let bundle = ctx.bundle.join(EXTENSION);
    let info = extension_info(opts, ctx.options.simulator);
    publication::prepare_extension(&bundle, &info)?;
    let executable = bundle.join(NAME);
    let mut args = strings(&["--sdk", ctx.sdk_name]);
    args.extend(swift_link::optimized_module(NAME, "6", ctx.sdk, ctx.triple));
    source_paths(&mut args, ctx.swift_cache_root, ctx.sdk);
    collect(ctx, &mut args, "widget");
    args.extend(strings(&[
        &intent(ctx).display().to_string(),
        &root()
            .join("apple/widgets/Widgets.swift")
            .display()
            .to_string(),
        "-o",
        &executable.display().to_string(),
    ]));
    let sections = swift_link::link_extension(
        &mut args,
        &bundle,
        ctx.options.simulator,
        &app.widget_extension(ctx.manifest),
    )?;
    Ok((args, sections))
}

#[test]
#[ignore = "builds a standalone app with the iOS simulator SDK"]
fn app_intent_exports_the_contract_tool() -> Result<()> {
    let app = tempfile::tempdir()?;
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        r#"component App:
  state count = 0
  tool addNote writes additive "Add a note by title." = addNote
    returns count
    fails when count == 2
  action addNote(title: string):
    count = count + 1
  view:
    main:
      text `${count}`
"#,
    )?;
    fs::write(app.path().join("app.json"), json!({
        "id":"org.example.toolface","app":{"id":"org.example.toolface","name":"Toolface"},
        "host":{"ios":{"minimumOS":"17.0"}},
        "intents":{"tools":{"addNote":{"title":"Add Note","parameters":{"title":{"title":"Title","prompt":"What did you eat?"}},
        "apple":{"systemImage":"fork.knife","openOnFailure":true,"phrases":["Add a note in ${applicationName}"]},"doors":["apple"]}}}
    }).to_string())?;
    let product = build_path(Options::release(true), "toolface", &source, true)?;
    let out = product.bundle.parent().unwrap();
    let binary = fs::read(&product.executable)?;
    assert!(binary.windows(16).any(|s| s == b"__swift5_fieldmd"));
    let swift = fs::read_to_string(out.join("AppTools.swift"))?;
    let request = swift
        .find(r#"$input.requestValue("What did you eat?")"#)
        .unwrap();
    assert!(request < swift.find("requestConfirmation(").unwrap());
    assert!(swift.contains("throw needsToContinueInForegroundError()"));
    // Xcode records requestValueDialog in the parameter initializer, outside extract.actionsdata.
    let constants: Vec<Value> =
        serde_json::from_slice(&fs::read(out.join("app.swiftconstvalues"))?)?;
    let dialog = constants
        .iter()
        .filter_map(|intent| intent["properties"].as_array())
        .flatten()
        .filter_map(|property| property["value"]["arguments"].as_array())
        .flatten()
        .find(|arg| arg["label"] == "requestValueDialog")
        .expect("missing Siri dialog");
    assert_eq!(dialog["value"], "What did you eat?");
    let data = fs::read_to_string(
        product
            .bundle
            .join("Metadata.appintents/extract.actionsdata"),
    )?;
    let data: Value = serde_json::from_str(&data)?;
    let action = &data["actions"]["ExactTool_addNote"];
    assert_eq!(action["title"]["key"], "Add Note");
    assert_eq!(action["parameters"][0]["title"]["key"], "Title");
    assert_eq!(action["parameters"][0]["isOptional"], false);
    assert_eq!(action["authenticationPolicy"], 1);
    assert!(action["outputType"]["primitive"].is_object());
    let shortcut = &data["autoShortcuts"][0];
    assert_eq!(shortcut["systemImageName"], "fork.knife");
    assert_eq!(shortcut["actionIdentifier"], "ExactTool_addNote");
    assert_eq!(
        shortcut["phraseTemplates"][0]["key"],
        "Add a note in ${applicationName}"
    );
    let list = fs::read_to_string(&source)?.replace(
        "    main:",
        "    column:
      list virtualized=true height=144 estimated-item-height=48:
        for i in range(20) key=i:
          row height=48:
            text i.toString()",
    );
    fs::write(&source, list)?;
    let list = build_path(Options::release(true), "toolface", &source, true)?;
    assert!(list
        .bundle
        .join("Metadata.appintents/extract.actionsdata")
        .is_file());
    Ok(())
}

#[cfg(test)]
mod shortcuts_tests;
