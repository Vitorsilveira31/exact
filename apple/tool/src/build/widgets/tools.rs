//! Consume the Apple projection at build time. The standalone plan keeps the action and derive.
use super::*;
use contract::agent_manifest::{agent_manifest, project_apple_intents};

use exact_plan::{Opcode, Plan};
use std::collections::BTreeSet;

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
    pub(in crate::build) entities: BTreeSet<String>,
}

impl Tools {
    pub(in crate::build) fn link_entity(&mut self, kind: &contract::EntityKind) -> bool {
        if !self.entities.contains(&kind.kind) {
            return false;
        }
        self.swift += &choices::entity(kind, &[]);
        true
    }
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
    let mut entities = BTreeSet::new();
    let rows = std::cell::LazyCell::new(|| contract::snapshot::row_lists(manifest, plan));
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
        let action = plan.action(row.action);
        let writes_route = action.writes.iter().any(|id| {
            let slot = plan.write(id).slot;
            Some(slot) == plan.router || plan.pane_slots().any(|(_, pane)| pane == slot)
        });
        let local = exact_plan::bytecode::instructions(plan.read_code(plan.code(action.body)).0)
            .all(|op| {
                op.is_ok_and(|op| match op.op {
                    Opcode::Send
                    | Opcode::SendKey
                    | Opcode::Refresh
                    | Opcode::MoreResource
                    | Opcode::RetryResource
                    | Opcode::CallActionProp => false,
                    Opcode::Command => exact_plan::TOOL_SKIPS
                        .contains(&plan.str(exact_plan::StrId(op.args[0] as u32))),
                    _ => true,
                })
            });
        if action.params.len == 0
            || (row.returns.is_some()
                && d["outputSchema"]["properties"]["value"]["anyOf"][0]["type"] != "number")
            || row.available.is_some()
            || writes_route
            || !local
            || d["consequence"] == "destroys"
        {
            return Err(need("a local action with arguments and numeric or no returns, without navigation, sends, refreshes, external commands, destroys or available"));
        }
        let mut fields = String::new();
        let mut collect = String::new();
        for id in action.params.iter() {
            let key = plan.str(plan.param(id).name);
            let parameter = &params["properties"][key];
            if parameter.get("enum").is_some() {
                return Err(need(&format!(
                    "an unrestricted string for parameter `{key}` instead of an enum"
                )));
            }
            let field = if action.params.len == 1 {
                "input".into()
            } else {
                format!("input_{}", choices::name(key))
            };
            let argument = format!("arg_{field}");
            let (ty, append) = match (
                parameter["type"].as_str(),
                d["parameterEntities"][key].as_str(),
            ) {
                (Some("string"), Some(kind)) => {
                    let rows = rows
                        .as_ref()
                        .map_err(|errors| (index, contract::format_compile_errors(errors)))?;
                    let list = rows.iter().find(|r| r.kind == kind).ok_or_else(|| {
                        need("an entity offered by a declared widget with a live rows value")
                    })?;
                    entities.insert(kind.to_owned());
                    let names = std::iter::once(&list.value)
                        .chain(&list.resources)
                        .map(|s| literal(s))
                        .collect::<Vec<_>>()
                        .join(", ");
                    (
                        format!("Row_{}", choices::name(kind)),
                        format!(
                            "entity({argument}.id, rows: [{names}].joined(separator: \"\\0\"))"
                        ),
                    )
                }
                (Some("string"), None) => ("String".into(), format!("string({argument})")),
                (Some("integer"), None) => ("Int".into(), format!("integer({argument})")),
                (Some("number"), None) => ("Double".into(), format!("number({argument})")),
                _ => return Err(need("string, numeric or widget entity parameters")),
            };
            let question = face["parameters"][key]["prompt"].as_str().map(literal);
            let prompt = question
                .as_ref()
                .map(|text| format!(", requestValueDialog: {text}"))
                .unwrap_or_default();
            let title = literal(parameter["title"].as_str().unwrap_or(key));
            fields += &format!("  @Parameter(title: {title}{prompt}) var {field}: {ty}\n");
            collect += &format!(
                r#"    let {argument}: {ty}
    if #available(iOS 18.2, *), case .unset = ${field}.valueState {{
      {argument} = try await ${field}.requestValue({})
    }} else {{
      {argument} = {field}
    }}
    arguments.{append}
"#,
                question.unwrap_or_default()
            );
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
        let (output, binding, answer) = if row.returns.is_some() {
            (" & ReturnsValue<Double>", "value", ".result(value: value)")
        } else {
            ("", "_", ".result()")
        };
        names.push(intent.clone());
        swift += &format!(
            r#"
struct {intent}: ForegroundContinuableIntent {{
  static let title: LocalizedStringResource = {title}
  static let description = IntentDescription({description})
  static let authenticationPolicy: IntentAuthenticationPolicy = .{auth}
  @available(iOS 26.0, *)
  static let supportedModes: IntentModes = [.background, .foreground(.dynamic)]
{fields}
  func perform() async throws -> some IntentResult{output} {{
    var arguments = ToolArguments()
{collect}    {confirm}
    let ({binding}, failed) = try await callTool({action}, {result}, {fails}, arguments)
    if failed {{
      {failure}
    }}
    return {answer}
  }}
}}
"#,
            title = literal(title),
            description = literal(plan.str(row.description)),
            action = row.action.0,
            result = row.returns.map_or(u32::MAX, |id| id.0),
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
            shortcuts += &format!("      AppShortcut(intent: {intent}(), phrases: [{phrases}], shortTitle: {}, systemImageName: {image}),\n", literal(title));
        }
    }
    if !shortcuts.is_empty() {
        swift += &format!("struct ToolShortcuts: AppShortcutsProvider {{\n  static nonisolated var appShortcuts: [AppShortcut] {{\n    return [\n{shortcuts}    ]\n  }}\n}}\n");
    }
    Ok(Some(Tools {
        swift,
        names,
        entities,
    }))
}

#[test]
fn book_and_page_are_requested_and_sent_in_action_order() {
    let app = tempfile::tempdir().unwrap();
    let source = app.path().join("app.contract");
    let text = r#"type Row = { id: string, title: string }
component Shelf:
  state currentPage = 120 persist
  derive bookRows = [Row(id="seed-2", title="Piranesi")]
  tool logPages writes idempotent closed "Set the page you're on in a book." = logPages
  tool markPage writes idempotent closed "Mark a page." = logPages
  action logPages(id: string, page: number):
    if id == "seed-2":
      currentPage = page
  view:
    text currentPage.toString()
"#;
    fs::write(&source, text).unwrap();
    let mut json = json!({
        "app":{"id":"org.example.shelf","name":"Shelf"},
        "host":{"ios":{"minimumOS":"17.0"}},
        "intents":{"entities":{"book":{"title":"Book","rows":"bookRows"}},
          "tools":{"markPage":{"title":"Mark Page","apple":{"phrases":["Mark page in ${applicationName}"]}},"logPages":{"title":"Log Pages","apple":{"phrases":["Log pages in ${applicationName}"]},"parameters":{
            "id":{"title":"Book","entity":"book"},"page":{"title":"Page","type":"integer"}
          }}}},
        "widgets":[{"kind":"library","component":"Card","props":"Props","refresh":"timeline",
          "preview":{"title":"Piranesi"},"families":["systemSmall"],
          "configuration":{"title":"Your Shelf","parameters":[{"name":"book","title":"Book","type":"entity","entity":"book"}]}}]
    });
    let compile = |json: &Value| {
        fs::write(app.path().join("app.json"), json.to_string()).unwrap();
        let manifest = contract::Manifest::read(app.path()).unwrap();
        let plan = contract::compile_path(&source).unwrap();
        lower(&manifest, &plan, true, app.path())
    };
    let mut plain = json.clone();
    plain["intents"]["tools"]["logPages"]["parameters"]["id"] = json!({"title":"Book"});
    plain["intents"]["entities"]["book"]["rows"] = json!("unknown");
    assert!(compile(&plain).unwrap().is_some());
    let tools = compile(&json).unwrap().unwrap();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    let plan = contract::compile_path(&source).unwrap();
    let mut selected = core_product::Selected::of(&BuildAction::Compile);
    selected
        .select_companions(&BuildAction::Compile, &manifest)
        .unwrap();
    selected.set_tools(Some(tools));
    let linked = selected.link_companions(
        app.path(),
        &manifest,
        &plan,
        &mut String::new(),
        &mut Vec::new(),
    );
    let refusal = linked.unwrap_err();
    assert!(refusal.to_string().contains("exact build ios"), "{refusal}");
    let mut tools = selected.tools.unwrap();
    let kinds = manifest.entity_kinds(&manifest.widgets().unwrap()).unwrap();
    assert!(tools.link_entity(&kinds[0]));
    assert!(tools.swift.contains("struct Rows_book: EntityStringQuery"));
    let swift = tools.swift;
    assert!(swift.contains("var input_id: Row_book"));
    assert!(swift.contains("var input_page: Int"));
    let id = swift.find("arguments.entity(arg_input_id.id").unwrap();
    let page = swift.find("arguments.integer(arg_input_page)").unwrap();
    assert!(id < page && page < swift.rfind("try await callTool(").unwrap());
    assert!(!swift.contains("ReturnsValue<Double>"));
    assert!(swift.contains("static nonisolated var appShortcuts"));
    assert!(swift.contains(r#"phrases: ["Log pages in \(.applicationName)"]"#));
    assert_eq!(swift.matches("AppShortcut(intent:").count(), 2);
    json["intents"]["tools"]["logPages"]["parameters"]["page"] = json!({"title":"Page"});
    assert!(compile(&json)
        .unwrap()
        .unwrap()
        .swift
        .contains("var input_page: Double"));
    fs::write(
        &source,
        text.replace(
            "currentPage = page",
            "currentPage = page\n      preventDefault()",
        ),
    )
    .unwrap();
    assert!(compile(&json).unwrap_err().1.contains("external commands"));
    fs::write(&source, text).unwrap();
    json.as_object_mut().unwrap().remove("widgets");
    assert!(compile(&json).unwrap_err().1.contains("entity offered"));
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

#[test]
fn tool_checks_the_selected_action() {
    let app = tempfile::tempdir().unwrap();
    fs::write(
        app.path().join("app.json"),
        json!({
            "app":{"id":"org.example.notes","name":"Notes"},
            "host":{"ios":{"minimumOS":"17.0"}},
            "intents":{"tools":{"edit":{"title":"Edit","apple":{},"doors":["apple"]}}}
        })
        .to_string(),
    )
    .unwrap();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        r#"type Reply = { ok: bool }
routes nav:
  library "/" split width=320 minWidth=600:
    article "/article"
component App:
  state last = ""
  mutation saved as shape Reply
  mutation archived as shape Reply parallel
  resource notes = notes() as shape Reply[]
  tool edit writes additive "Edit a note." = edit
  action edit(title: string):
    last = title
  action route(title: string):
    nav = push(nav, "/article")
  action pane(title: string):
    hidePane("library")
  action submit(title: string):
    send saved = save(title)
  action keyed(title: string):
    send archived = archive(title) key=title
  action reload(title: string):
    refresh notes
  action choose(title: enum<"a", "b">):
    last = "chosen"
  view:
    text last
"#,
    )
    .unwrap();
    let mut plan = contract::compile_path(&source).unwrap();
    assert!(lower(&manifest, &plan, true, app.path()).unwrap().is_some());
    // Bind each action after Contract checks so the pane write reaches iOS admission.
    let mut accepted = Vec::new();
    for name in ["route", "pane", "submit", "keyed", "reload", "choose"] {
        let index = plan
            .actions
            .iter()
            .position(|a| plan.str(a.name) == name)
            .unwrap();
        plan.tools[0].action = exact_plan::ActionsId(index as u32);
        match lower(&manifest, &plan, true, app.path()) {
            Ok(_) => accepted.push(name),
            Err((_, why)) => assert!(
                why.contains(if name == "choose" {
                    "title"
                } else {
                    "local action"
                }),
                "{why}"
            ),
        }
    }
    assert!(accepted.is_empty(), "{accepted:?}");
}
