//! Consume the Apple projection at build time. The standalone plan keeps the action and derive.
use super::*;
use contract::agent_manifest::{agent_manifest, project_apple_intents};

use exact_plan::Plan;

fn literal(text: &str) -> String {
    use std::fmt::Write;
    let mut out = String::from("\"");
    for c in text.chars() {
        match c {
            '\\' | '"' => {
                out.push('\\');
                out.push(c);
            }
            c if c.is_control() => write!(out, "\\u{{{:x}}}", c as u32).unwrap(),
            _ => out.push(c),
        }
    }
    out.push('"');
    out
}

#[derive(Debug)]
pub struct Tools {
    pub(super) swift: String,
    pub(super) names: Vec<String>,
}

/// Leave unfaced tools for the ordinary table diagnostic, including its source ranges.
pub fn lower(
    manifest: &contract::Manifest,
    plan: &Plan,
    standalone: bool,
    app_dir: &Path,
) -> std::result::Result<Option<Tools>, (usize, String)> {
    if plan.tools.is_empty() || !standalone || manifest.json.pointer("/intents/tools").is_none() {
        return Ok(None);
    }
    if app_dir.join("delivery.json").is_file() {
        return Err((0,"App Intents bind the action and result in the bundled plan. Remove delivery.json or the tool declarations.".into()));
    }
    let descriptors = project_apple_intents(&agent_manifest(plan).map_err(|e| (0, e))?);
    let mut swift = include_str!("../../../../intents/Tool.swift").to_owned();
    let mut shortcuts = String::new();
    let mut names = Vec::new();
    for (index, row) in plan.tools.iter().enumerate() {
        let name = plan.str(row.name);
        let face = &manifest.json["intents"]["tools"][name];
        let apple = &face["apple"];
        let need = |what: &str| {
            (index,format!("iOS tool `{name}` needs {what}. Remove its tool declaration and intents.tools.{name} to build without it."))
        };
        let d = descriptors
            .iter()
            .find(|d| d["name"] == name)
            .filter(|_| apple.is_object())
            .ok_or_else(|| need("the apple door and an apple object"))?;
        if publication::supports_multiple_scenes(plan)
            || own::folder(manifest).is_some()
            || manifest.json.get("controls").is_some()
        {
            return Err(need(
                "one window without recording controls or a custom widget bundle",
            ));
        }
        if manifest.json.pointer("/host/ios/minimumOS").is_none()
            || exact_apple_stamp::plist::minimum_os(manifest, Some("17.0")).is_err()
        {
            return Err(need(
                r#"iOS 17 or later. Set "minimumOS": "17.0" in host.ios in app.json"#,
            ));
        }
        let params = &d["parameters"];
        let key = params["required"][0].as_str().unwrap_or_default();
        let parameter = &params["properties"][key];
        if plan.action(row.action).params.len != 1
            || parameter["type"] != "string"
            || !d["parameterEntities"][key].is_null()
            || d["outputSchema"]["properties"]["value"]["anyOf"][0]["type"] != "number"
            || row.available.is_some()
            || !plan.sources.is_empty()
            || !plan.modules.is_empty()
            || plan.router.is_some()
            || d["consequence"] == "destroys"
        {
            return Err(need("a local action with one string parameter and numeric returns, without entities, routing, sources, modules, destroys or available"));
        }
        let phrases = apple["phrases"].as_array().filter(|p| !p.is_empty());
        if apple.get("systemImage").is_some() && phrases.is_none() {
            return Err(need(
                "apple.phrases to create a shortcut for apple.systemImage",
            ));
        }
        let failure = if apple["openOnFailure"] == true {
            if row.fails.is_none() {
                return Err(need("a fails when clause for apple.openOnFailure"));
            }
            "try Task.checkCancellation()\n      throw needsToContinueInForegroundError()"
        } else {
            "throw ToolFailure.failed"
        };
        let question = face["parameters"][key]["prompt"].as_str().map(literal);
        let prompt = question
            .as_ref()
            .map(|text| format!(", requestValueDialog: {text}"))
            .unwrap_or_default();
        let auth = match apple["authentication"].as_str() {
            None | Some("required") => "requiresAuthentication",
            Some("local") => "requiresLocalDeviceAuthentication",
            Some("always") => "alwaysAllowed",
            _ => return Err(need("a supported authentication policy")),
        };
        let title = d["title"].as_str().unwrap();
        let dialog = face["confirm"]["message"].as_str();
        let confirm = if dialog.is_some() || d["requiresConfirmation"] == true {
            format!("if #available(iOS 18.0, *) {{\n      try await requestConfirmation(dialog: {0})\n    }} else {{\n      try await requestConfirmation(result: .result(dialog: {0}))\n    }}", literal(dialog.unwrap_or(title)))
        } else {
            String::new()
        };
        let intent = format!("ExactTool_{name}");
        names.push(intent.clone());
        swift += &format!(
            r#"
struct {intent}: ForegroundContinuableIntent {{
  static let title: LocalizedStringResource = {title}
  static let description = IntentDescription({description})
  static let authenticationPolicy: IntentAuthenticationPolicy = .{auth}
  @available(iOS 26.0, *)
  static let supportedModes: IntentModes = [.background, .foreground(.dynamic)]
  @Parameter(title: {label}{prompt}) var input: String

  func perform() async throws -> some IntentResult & ReturnsValue<Double> {{
    let argument: String
    if #available(iOS 18.2, *), case .unset = $input.valueState {{
      argument = try await $input.requestValue({question})
    }} else {{
      argument = input
    }}
    {confirm}
    let (value, failed) = try await callTool({action}, {result}, {fails}, argument)
    if failed {{
      {failure}
    }}
    return .result(value: value)
  }}
}}
"#,
            question = question.unwrap_or_default(),
            title = literal(title),
            description = literal(plan.str(row.description)),
            label = literal(parameter["title"].as_str().unwrap_or(key)),
            action = row.action.0,
            result = row.returns.unwrap().0,
            fails = row.fails.map_or(u32::MAX, |id| id.0)
        );
        if let Some(phrases) = phrases {
            let image = literal(apple["systemImage"].as_str().unwrap_or("app"));
            let phrases = phrases
                .iter()
                .map(|p| {
                    literal(p.as_str().unwrap())
                        .replace("${applicationName}", r#"\(.applicationName)"#)
                })
                .collect::<Vec<_>>()
                .join(", ");
            shortcuts += &format!("    AppShortcut(intent: {intent}(), phrases: [{phrases}], shortTitle: {}, systemImageName: {image}),\n", literal(title));
        }
    }
    if !shortcuts.is_empty() {
        swift += &format!("struct ToolShortcuts: AppShortcutsProvider {{\n  static let appShortcuts: [AppShortcut] = [\n{shortcuts}  ]\n}}\n");
    }
    Ok(Some(Tools { swift, names }))
}

#[test]
fn only_the_standalone_build_consumes_the_apple_door() {
    let app = tempfile::tempdir().unwrap();
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        r#"component App:
  state count = 0
  state size = "10px"
  tool addNote writes additive "Add a note." = add
    returns count
  action add(title: string):
    count = count + 1
    size = "calc(2vw - " + title
    haptic("success")
  view:
    column height=size:
      text `${count}`
      button "Set" press=add("4px)")
"#,
    )
    .unwrap();
    for door in ["apple", "web"] {
        fs::write(app.path().join("app.json"), json!({
            "host":{"ios":{"minimumOS":"17.0"}}, "id":"org.example.notes", "app":{"id":"org.example.notes","name":"Notes"},
            "intents":{"tools":{"addNote":{"title":"Add Note","apple":{"authentication":"local"},"doors":[door]}}}
        }).to_string()).unwrap();
        let manifest = contract::Manifest::read(app.path()).unwrap();
        let plan = contract::compile_path(&source).unwrap();
        assert!(lower(&manifest, &plan, false, app.path())
            .unwrap()
            .is_none());
        assert_eq!(plan.tools.len(), 1);
        let result = lower(&manifest, &plan, true, app.path());
        if door == "web" {
            assert!(result.is_err());
            assert_eq!(plan.tools.len(), 1);
        } else {
            let output = result.unwrap().unwrap();
            let links = exact_core_link::ios_target();
            assert_eq!(exact_core_link::length_refusals(&plan, links).count(), 1);
            assert!(output.swift.contains(".requiresLocalDeviceAuthentication"));
            assert!(output
                .swift
                .contains("requestConfirmation(dialog: \"Add Note\")"));
            assert!(!output.swift.contains("AppShortcutsProvider"));
            assert!(!output.swift.contains("requestValueDialog"));
            assert!(!output.swift.contains("needsToContinueInForegroundError"));

            let mut manifest = manifest;
            manifest.json["intents"]["tools"]["addNote"]["apple"]["systemImage"] =
                json!("fork.knife");
            let error = lower(&manifest, &plan, true, app.path()).unwrap_err();
            assert!(error.1.contains("apple.phrases"));
            manifest.json["intents"]["tools"]["addNote"]["apple"] = json!({"openOnFailure":true});
            let error = lower(&manifest, &plan, true, app.path()).unwrap_err();
            assert!(error.1.contains("fails when"));
            let mut own = core_product::Selected::default();
            own.set_tools(Some(output));
            assert!(own.has_companions());
        }
    }
}

#[test]
fn swift_literal_escapes_controls_and_interpolation() {
    assert_eq!(literal("\t\u{b}\u{7f}\\(x)"), r#""\u{9}\u{b}\u{7f}\\(x)""#);
}

#[test]
fn tool_is_an_external_command_entry() {
    let app = tempfile::tempdir().unwrap();
    fs::write(app.path().join("app.json"), json!({
        "host":{"ios":{"minimumOS":"17.0"}}, "id":"org.example.notes", "app":{"id":"org.example.notes","name":"Notes"},
        "intents":{"tools":{"addNote":{"title":"Add Note","apple":{},"doors":["apple"]}}}
    }).to_string()).unwrap();
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        r#"component App:
  state count = 0
  tool addNote writes additive "Add a note." = add
    returns count
  action add(title: string):
    haptic("success")
    count = count + 1
  view:
    column:
      text count.toString()
      list virtualized=true height=144 estimated-item-height=48:
        for i in range(20) key=i:
          row height=48:
            text i.toString()
"#,
    )
    .unwrap();
    let plan = contract::compile_path(&source).unwrap();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    let mut own = core_product::Selected::default();
    own.set_tools(lower(&manifest, &plan, true, app.path()).unwrap());
    let hooks = crate::build::swift_hooks::SwiftHooks {
        row_recycle: crate::selection::reports(&plan),
        text_styles: true,
        ..Default::default()
    };
    assert!(hooks.row_recycle);
    let worker = hooks.worker_engine_enabled(
        app.path(),
        own.is_core() && !own.has_companions(),
        false,
        false,
    );
    assert_eq!(
        (exact_core_plan::haptic_commands_required(&plan), worker),
        (true, false)
    );
}

#[test]
fn rebuild_drops_previous_intents() {
    let app = tempfile::tempdir().unwrap();
    let bundle = app.path().join("Toolface.app");
    let metadata = bundle.join("Metadata.appintents");
    fs::create_dir_all(&metadata).unwrap();
    fs::write(metadata.join("extract.actionsdata"), "stale").unwrap();
    publication::prepare_bundle(&bundle).unwrap();
    assert!(!metadata.exists());
}
