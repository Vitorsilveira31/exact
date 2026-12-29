//! The delegate pins one generation for all windows, including the embedded fallback.

use exact_apple_tool::build::{delivery, world_table_name};
use exact_apple_tool::swift_sources;

/// The world of a `canvas` that names none.
pub(crate) const DEFAULT_WORLD: &str = "world";

/// Selection flags that shape the build or the window, not what a plan can call. `styled_measure`
/// follows the archive choice that the core flags already name. A native store or data actor
/// stays in the list: it changes which provider answers a call. A flag that only corrects AppKit
/// is left out too: an installed app without it runs the update as before.
const BUILD_ONLY: &str =
    "core.development core.debug_info styled_measure keep_running hidden_title window_background accessory automatic_activation launch workspace menu_titles menu_languages menu_language_choice first_click bare_field password_field link_titles";

/// The final selection's features that a delivered plan can need, the engine's native tables,
/// which the core link emits only for a build with native hints, and the files that the plan's
/// numbers point into: drawings come from the release, the font table, the route settings and the
/// worlds of canvases have to be the installed ones.
pub(crate) fn host_features(
    selected: &super::SelectedPlan,
    plan: &exact_plan::Plan,
) -> Vec<String> {
    use exact_core_plan::native_tables::selection_for_native as tables;
    let linked = selected
        .capabilities()
        .into_iter()
        .filter(|name| !BUILD_ONLY.split(' ').any(|flag| flag == *name));
    let tables = selected
        .native_hints
        .then(|| tables(plan, selected.scene_admission));
    let bits = (0..8).filter(|bit| tables.unwrap_or(0) & (1 << bit) != 0);
    let vectors = exact_apple_stamp::vectors::needed(plan).then(|| "vectors-file".to_owned());
    let fonts = selected
        .custom_fonts
        .then(|| exact_core_link::serialize_custom_font_stacks(plan));
    let fonts = fonts.flatten();
    let routes = numbered_settings(selected);
    let routes = delivery::table_name("routes#", &routes);
    let worlds = selected
        .worlds
        .then(|| world_table_name("worlds:", plan, DEFAULT_WORLD));
    linked
        .map(str::to_owned)
        .chain(bits.map(|bit| format!("tables.{bit}")))
        .chain(vectors)
        .chain(fonts.map(|table| delivery::font_table(&table)))
        .chain(routes)
        .chain(worlds.flatten())
        .collect()
}

/// The settings that the build writes into the app by route number, one a line. An update cannot
/// change them.
fn numbered_settings(selected: &super::SelectedPlan) -> String {
    use std::fmt::Write;
    let mut out = String::new();
    for split in &selected.route_dividers {
        let _ = writeln!(out, "split {split:?}");
    }
    for height in &selected.route_heights {
        let _ = writeln!(out, "height {height:?}");
    }
    for width in &selected.form_widths {
        let _ = writeln!(out, "width {width:?}");
    }
    out
}

/// A release links only its own product kinds. A fixed evaluator also requires
/// each step body, including its operands. Repeated uses need one entry.
fn evaluator_features(
    selected: &super::SelectedPlan,
    plan: &exact_plan::Plan,
    update: bool,
) -> Result<Vec<String>, String> {
    use sha2::{Digest, Sha256};

    let (links, host) = contract::target_links("macos", plan);
    let used = links.admit_on(host, plan, |_, _| {})?.used;
    let mut names: Vec<_> = exact_core_plan::kinds(plan, &used)
        .into_iter()
        .map(|kind| format!("kind.{kind}"))
        .collect();
    if selected.archive_plan.any_expression {
        if update {
            let mut required = std::collections::BTreeSet::new();
            plan.each_code(&mut |row| {
                required.extend(delivery::expression_instructions(&plan.code_at(row)));
            });
            for name in required {
                names.push(name.ok_or("unknown instruction in Mac update")?);
            }
        } else {
            names.extend(exact_core_link::Reach::instructions(plan));
        }
    } else if exact_core_plan::needs_session(plan, &used, links.opcodes) {
        let mut bodies = std::collections::BTreeSet::new();
        plan.each_step_body(&mut |row| {
            if row.len != 0 {
                bodies.insert(plan.code_at(row));
            }
        });
        // Keep the body list below half the 32 KiB bootstrap budget. A large
        // evaluator must keep its whole set, including bodies it stops using.
        if bodies.len() > 128 {
            let mut set = Sha256::new();
            for body in bodies {
                set.update(Sha256::digest(body));
            }
            names.push(format!("expressions#{:x}", set.finalize()));
        } else {
            names.extend(
                bodies
                    .into_iter()
                    .map(|body| format!("expression#{:x}", Sha256::digest(body))),
            );
        }
    }
    Ok(names)
}

/// Adds the final selection to the bundled `delivery.json`.
pub(crate) fn record_host(
    bootstrap: Option<Vec<u8>>,
    selected: &super::SelectedPlan,
    bundle: &std::path::Path,
    (plan, bytes): (&exact_plan::Plan, &[u8]),
    vectors: &[u8],
    update: bool,
) -> Result<Option<Vec<u8>>, String> {
    let Some(json) = bootstrap else {
        return Ok(None);
    };
    let mut linked = host_features(selected, plan);
    linked.extend(evaluator_features(selected, plan, update)?);
    let names = linked.iter().map(String::as_str);
    delivery::record_mac_host(&json, names, bundle, (plan, bytes), vectors)
        .map(Some)
        .map_err(|e| format!("record Mac host features: {e:?}"))
}

/// Reads the drawings of the plan that runs: the release's, or the bundled ones of the embedded
/// plan. Views and menus ask for it, so it runs on the main thread.
fn emit_vectors(swift: &mut String, delivery: bool) {
    swift_sources! { swift;
        true => ["func macVectorData() -> Data {\n"];
        delivery => [r#"  let delivered = MainActor.assumeIsolated {
    (NSApp.delegate as? ExactMacAppDelegate).flatMap {
      DeliveryHost.planFile("vectors.bin", attachedTo: $0)
    }
  }
  if let delivered { return delivered }
"#];
        true => [r#"  return Bundle.main.url(forResource: "vectors", withExtension: "bin")
    .flatMap { url in try? Data(contentsOf: url, options: .mappedIfSafe) } ?? Data()
}
"#];
        delivery => ["func deliveryPlanFiles(_: DeliveryHost) -> [String] { [\"vectors.bin\"] }\n"];
    }
}

pub(super) fn emit(swift: &mut String, delivery: bool, ibex: bool, framed: bool, vectors: bool) {
    if vectors {
        emit_vectors(swift, delivery);
    }
    swift_sources! { swift;
        true => [crate::bundle_plan::reader(delivery || framed)];
        ibex => [r#"
private final class MacIbcSlot {}
private let ibcKey = unsafeBitCast(MacIbcSlot.self, to: UnsafeRawPointer.self)
extension ExactMacAppDelegate {
  var macDeliveryIbc: Data? { objc_getAssociatedObject(self, ibcKey) as? Data }
  func pinBytecode(_ bytes: Data) {
    objc_setAssociatedObject(self, ibcKey, bytes as NSData, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
}
"#];
        true => ["@MainActor func loadMacLaunchPlan(_ app: ExactMacAppDelegate, embedded: Data) -> Data {\n"];
        delivery => [r#"  if let host = DeliveryHost.launchBundled() {
    DeliveryHost.attach(host, to: app)
"#,
            if ibex { r#"    if let pair = DeliveryHost.loadPlanAndAsset(attachedTo: app, planName: "plan.bin", assetName: "app.ibc") {
      app.pinBytecode(pair.asset)
      return host.runsStaged ? pair.plan : embedded
    }
"# } else { r#"    if let plan = DeliveryHost.loadPlan(attachedTo: app, name: "plan.bin") {
      return host.runsStaged ? plan : embedded
    }
"# },
            "    DeliveryHost.detach(from: app)\n  }\n"
        ];
        ibex => [r#"  if let url = Bundle.main.url(forResource: "app", withExtension: "ibc"),
    let bytes = try? Data(contentsOf: url, options: .mappedIfSafe) { app.pinBytecode(bytes) }
"#];
        true => ["  return embedded\n}\n"];
        delivery => [r#"@MainActor func macDeliveryFirstFrame() {
  guard let app = NSApp.delegate as? ExactMacAppDelegate else { return }
  DeliveryHost.attached(to: app)?.notifyFirstPixelAndScheduleHealth()
}
@MainActor func macDeliveryRefused() {
  guard let app = NSApp.delegate as? ExactMacAppDelegate,
    let host = DeliveryHost.attached(to: app) else { return }
  defer { DeliveryHost.detach(from: app) }
  do { try host.markAbnormalExit(nowMs: DispatchTime.now().uptimeNanoseconds / 1_000_000) }
  catch { NSLog("ExactDelivery: %@", error.localizedDescription) }
}
@MainActor func closeMacUpdates(_ app: ExactMacAppDelegate) {
  if let host = DeliveryHost.attached(to: app) {
    do { try host.markCleanExit() }
    catch { NSLog("ExactDelivery: %@", error.localizedDescription) }
    DeliveryHost.detach(from: app)
  }
}
"#] else r#"@inline(__always) func macDeliveryFirstFrame() {}
@inline(__always) func macDeliveryRefused() {}
@inline(__always) func closeMacUpdates(_ app: ExactMacAppDelegate) {}
"#;
    }
}

#[test]
fn workspace_count_requires_the_linked_cell_for_updates() {
    let mut config = crate::MacosAppConfig::defaults_for("notes");
    config.workspace = Some(
        serde_json::from_value(serde_json::json!({
            "panes": ["a","b"], "dividers": ["d"], "rows": "r",
            "documentField": "f", "documentTitle": "t"
        }))
        .unwrap(),
    );
    for (tail, required) in [
        ("Count(value=128)", true),
        (r#"time datetime=120000 format="relative""#, false),
        (r#"text "128" font-variant-numeric="tabular-nums""#, false),
        ("", false),
    ] {
        let source = format!(
            r#"use Count from "exact:content"
component App:
  view:
    list listStyle="inset-grouped" testId="r":
      section:
        link href="/notes":
          text "Notes"
          {tail}
"#
        );
        let plan =
            contract::compile_path_source(std::path::Path::new("app.contract"), &source).unwrap();
        let selected = crate::select::select_for_plan(&plan, &config, true);
        assert_eq!(selected.workspace_counts, required, "{tail}");
        let features = host_features(&selected, &plan);
        assert_eq!(
            features.iter().any(|name| name == "workspace_counts"),
            required
        );
    }
}

#[cfg(test)]
#[allow(dead_code)]
#[path = "../../../delivery/tests/common/mod.rs"]
mod signed;

#[cfg(test)]
type Names = std::collections::BTreeSet<String>;

/// What a build of `source` lists in its `delivery.json`.
#[cfg(test)]
fn recorded(source: &str, worlds: bool) -> Names {
    recorded_with_evaluator(source, worlds, false, false)
}

#[cfg(test)]
fn recorded_with_evaluator(source: &str, worlds: bool, any: bool, update: bool) -> Names {
    let plan = contract::compile(source).unwrap();
    let mut config = crate::MacosAppConfig::defaults_for("mail");
    config.any_expression = any;
    let mut selected = crate::select::select_for_plan(&plan, &config, true);
    selected.worlds = worlds;
    let mut fixture = signed::Fixture::new();
    fixture.root.expires_at = u64::from(u32::MAX);
    let root = String::from_utf8(fixture.bootstrap().root_bytes).unwrap();
    let bootstrap = serde_json::json!({
        "domain": fixture.root.domain, "channel": fixture.root.channel,
        "origin": "https://example.com", "root_version": 1, "root_text": root,
        "target": "macos-arm64", "runtime_abi": 1, "plan_format": 1, "schema_version": 1
    });
    let bootstrap = Some(bootstrap.to_string().into_bytes());
    let bytes = plan.encode();
    let json = record_host(
        bootstrap,
        &selected,
        fixture.dir.path(),
        (&plan, &bytes),
        &delivery::NO_VECTORS,
        update,
    );
    let json: serde_json::Value = serde_json::from_slice(&json.unwrap().unwrap()).unwrap();
    serde_json::from_value(json["linked_capabilities"].clone()).unwrap()
}

/// What an app with the list `installed` says to an update with the list `listed`.
#[cfg(test)]
fn stage(installed: &Names, listed: Names) -> String {
    let mut fixture = signed::Fixture::new();
    fixture.envelope.linked_capabilities = installed.clone();
    let mut update = fixture.manifest(&[("plan.bin", b"plan"), ("vectors.bin", b"")]);
    update.linked_capabilities = listed;
    let signed = fixture.signed(1, &update);
    let staged = fixture.open().stage_update(signed.input(), signed::SCHEMA);
    staged.map_or_else(|error| error.to_string(), |_| "staged".into())
}

#[test]
fn a_mac_update_keeps_the_route_settings_of_the_installed_app() {
    let sheets = include_str!("../tests/mail/route-heights.contract");
    let split = r#"routes nav:
  home "/" split Home width=240 minWidth=600 minPane=200 maxPane=300:
    item "/item"
component App:
  view:
    main:
      outlet
component Home:
  view:
    text "Home"
"#;
    // Adding a route can renumber string operands. Let the evaluator
    // take those changes so this test isolates the numbered settings.
    let build = |s: &str| recorded_with_evaluator(s, false, true, false);
    let reason = "route settings, which only a new binary can change";
    for (source, setting) in [
        (sheets, "width=640"),
        (sheets, "fit-content"),
        (split, "maxPane=300"),
    ] {
        let installed = build(source);
        let changed = setting.replace("640", "650").replace("300", "310");
        let changed = changed.replace("fit-content", "50%");
        let edited = source.replacen(setting, &changed, 1);
        let above = source.replacen("  home", "  first \"/first\"\n  home", 1);
        let plain = "component App:\n  view:\n    text \"Hello\"\n";
        for after in [&edited, &above, plain] {
            let refused = stage(&installed, build(after));
            assert!(refused.contains(reason), "{refused}: {after}");
        }
        let below = source.replacen("component App:", "  last \"/last\"\ncomponent App:", 1);
        let text = source.replacen("text \"Home\"", "text \"New\"", 1);
        let text = text.replacen("text \"Open\"", "text \"New\"", 1);
        for after in [below, text] {
            assert_ne!(source, after);
            assert_eq!(stage(&installed, build(&after)), "staged");
        }
    }
}

#[test]
fn a_mac_update_keeps_the_canvas_worlds_of_the_installed_app() {
    let source = r#"component App:
  view:
    column:
      canvas surface=garden()
      canvas surface=arena()
      text "Below"
"#;
    let named = |names: &Names| names.iter().any(|name| name.contains("worlds:"));
    let installed = recorded(source, true);
    assert!(named(&installed));
    assert!(!named(&recorded(source, false)));
    let above = source.replace("column:\n", "column:\n      text \"New\"\n");
    let refused = stage(&installed, recorded(&above, true));
    let reason = "canvas worlds, which only a new binary can change";
    assert!(refused.contains(reason), "{refused}");
    let text = source.replace("Below", "Under");
    assert_eq!(stage(&installed, recorded(&text, true)), "staged");
}

#[test]
fn a_mac_update_needs_swipe_reporting_beside_popover_reporting() {
    let source = r#"component App:
  state shown = false
  action go:
    shown = false
  action changed(e: ToggleEvent):
    shown = e.newState == "open"
  view:
    column:
      column id="options" popover="auto" toggle=changed:
        text "Menu"
      column delete=go:
        text "Card"
"#;
    let before = recorded(source, false);
    let next = recorded(
        &source.replace("delete=go", "delete=go toggle=changed"),
        false,
    );
    let reason = stage(&before, next.clone());
    assert!(reason.contains("swipe_toggles"), "{reason}");
    assert_eq!(stage(&next, next.clone()), "staged");
}

#[test]
fn a_mac_update_needs_the_linked_expression_and_product_kinds() {
    let source = r#"component App:
  state count = 0
  action add:
    count = count + 1
  view:
    button "Add" press=add
"#;
    for any in [false, true] {
        let installed = recorded_with_evaluator(source, false, any, false);
        let candidate = |s: &str| recorded_with_evaluator(s, false, any, true);
        let edit = |from, to| stage(&installed, candidate(&source.replace(from, to)));
        assert_eq!(edit("Add", "Plus"), "staged");
        let changed = edit("+ 1", "+ 2");
        if any {
            assert_eq!(changed, "staged");
            let mut older = installed.clone();
            assert!(older.remove("host.macos.v1.opcode.Sub"));
            let needs_sub = candidate(&source.replace("+ 1", "- 1"));
            let refusal = stage(&older, needs_sub);
            assert!(refusal.contains("opcode.Sub"), "{refusal}");
            assert_eq!(stage(&older, candidate(source)), "staged");
        } else {
            assert!(changed.contains("expression"), "{changed}");
        }
        let changed = edit("press=add", "press=add title=\"Add\"");
        assert!(changed.contains("prop.title"), "{changed}");
    }
}

#[test]
fn a_mac_update_checks_standard_calls_and_shared_function_bodies() {
    let source = r#"fn adjust(x: number) -> number = (x + 1) * 2 + 3 + 4
component App:
  state count = 0
  action change:
    count = adjust(adjust(adjust(count)))
  view:
    button "Change" press=change
"#;
    let candidate = |s: &str| recorded_with_evaluator(s, false, true, true);
    let original = candidate(source);
    assert!(original.contains("host.macos.v1.opcode.CallFn"));
    let mut installed = recorded_with_evaluator(source, false, true, false);
    for (feature, from, to) in [
        (
            "host.macos.v1.stdlib.round",
            "adjust(count)",
            "adjust(round(count))",
        ),
        ("host.macos.v1.opcode.Sub", "x + 1", "x - 1"),
    ] {
        assert!(installed.remove(feature));
        let refusal = stage(&installed, candidate(&source.replace(from, to)));
        assert!(refusal.contains(feature), "{feature}: {refusal}");
    }
    assert_eq!(stage(&installed, original), "staged");
}

#[test]
fn a_large_fixed_evaluator_records_one_digest_for_the_set() {
    use std::fmt::Write;
    let mut source = "component App:\n  state n = 1\n  view:\n    column:\n".to_owned();
    for i in 1..=350 {
        writeln!(source, "      text (n + {i})").unwrap();
    }
    let installed = recorded(&source, false);
    let prefix = "host.macos.v1.expressions#";
    assert_eq!(
        installed.iter().filter(|s| s.starts_with(prefix)).count(),
        1
    );
    let changed = source.replace("n + 350", "n + 351");
    assert!(stage(&installed, recorded(&changed, false)).contains(prefix));
}
