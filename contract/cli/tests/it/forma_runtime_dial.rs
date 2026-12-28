//! A design's dial that changes while the app runs, and `dial` and `setDial`,
//! which read and set it (LLP 1172.020 E3).

use crate::exact_runner::{DataError, DataSource, Event, Kernel, Runner};
use exact_kernel_style::PropId;
use exact_plan::{Plan, Value};
use std::path::PathBuf;

const DESIGN: &str = "forma t

dials
  hue: number = 295  in 0..360  step=1  runtime
  tilt: number = 30  in 0..60  step=1

theme
  bg.page = light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))
  half.page = light-dark(#ffffff, oklch(0.17 0.015 hue))
  plain = light-dark(#336699, oklch(0.5 0.1 tilt))
";

const APP: &str = "use Swatch from \"./ui.contract\"

fn label(name: string) -> string = `${name} ${dial(\"hue\")}`

component App:
  action pick(value: number):
    setDial(\"hue\", value)
  view:
    column background-color=\"bg.page\" color=\"half.page\":
      input type=\"range\" min=0 max=360 step=1 value=dial(\"hue\") input=pick aria-label=\"Hue\" testId=\"hue\"
      text label(\"Hue\") testId=\"text\" color=\"plain\"
      Swatch(at=40.4)
";

const UI: &str = "component Swatch:
  props:
    at: number
  action choose:
    setDial(\"hue\", at)
  action nothing:
    setDial(\"hue\", (at - at) / (at - at))
  view:
    row:
      text `${dial(\"hue\")}` testId=\"swatch\"
      button \"Choose\" press=choose testId=\"choose\"
      button \"Nothing\" press=nothing testId=\"nothing\"
";

struct NoData;
impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

struct App(PathBuf);
impl App {
    fn new(name: &str, design: &str, app: &str) -> Self {
        let dir = std::env::temp_dir().join(format!("exact-dial-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        for (file, text) in [
            ("app.forma", design),
            ("app.contract", app),
            ("ui.contract", UI),
        ] {
            std::fs::write(dir.join(file), text).unwrap();
        }
        Self(dir)
    }
    fn compile(&self) -> Result<Plan, contract::CompileError> {
        contract::compile_path(&self.0.join("app.contract"))
    }
}
impl Drop for App {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

#[test]
fn the_plan_has_the_dial_and_the_formula_of_each_token_that_follows_it() {
    let plan = App::new("plan", DESIGN, APP).compile().unwrap();
    let dials: Vec<_> = plan.dials.iter().collect();
    let [dial] = dials.as_slice() else {
        panic!("{} rows for the one run-time dial", dials.len());
    };
    assert_eq!((plan.str(dial.name), dial.initial), ("hue", 295.0));
    assert_eq!((plan.slots.len(), plan.derives.len()), (1, 1));
    assert_eq!(dial.value.0, 0);

    let value = |name: &str| {
        let row = plan.theme.iter().find(|row| plan.str(row.name) == name);
        plan.str(row.unwrap().value)
    };
    assert_eq!(value("bg.page"), "light-dark(oklch(0.985 0.005 var(--exact-dial-hue)), oklch(0.17 0.015 var(--exact-dial-hue)))");
    assert_eq!(
        value("half.page"),
        "light-dark(#ffffffff, oklch(0.17 0.015 var(--exact-dial-hue)))"
    );
    // The same design with an ordinary dial has no dial, and the same plain colour.
    let folded = App::new(
        "folded",
        &DESIGN.replace("  runtime", ""),
        "component App:\n  view:\n    text \"a\" color=\"plain\"\n",
    );
    let entry = folded.0.join("app.contract");
    let input = folded.0.join("app.plan");
    let (folded, map) = contract::compile_path_mapped(&entry).unwrap();
    for &target in contract::MODULE_TARGETS {
        contract::check_plan_target(&folded, target, Some(&map), &entry).unwrap();
        contract::check_plan_target(&folded, target, None, &input).unwrap();
    }
    assert!(folded.dials.is_empty() && folded.slots.is_empty() && folded.derives.is_empty());
    let row = folded
        .theme
        .iter()
        .find(|row| folded.str(row.name) == "plain");
    assert_eq!(value("plain"), folded.str(row.unwrap().value));
    assert!(!value("plain").contains("dial"), "{}", value("plain"));
}

#[test]
fn a_saved_plan_needs_the_same_host_for_a_runtime_dial() {
    let app = App::new("target", DESIGN, APP);
    let entry = app.0.join("app.contract");
    let input = app.0.join("app.plan");
    let (plan, map) = contract::compile_path_mapped(&entry).unwrap();
    let saved = Plan::decode(&plan.encode()).unwrap();
    contract::CompileSession::new()
        .check_target(&entry, None, &mut Default::default())
        .unwrap();

    for &target in contract::MODULE_TARGETS {
        let source = contract::check_plan_target(&plan, target, Some(&map), &entry);
        let decoded = contract::check_plan_target(&saved, target, None, &input);
        if target != "tvos" {
            source.unwrap();
            decoded.unwrap();
            continue;
        }
        let [authored]: [_; 1] = source.unwrap_err().try_into().unwrap();
        let [loaded]: [_; 1] = decoded.unwrap_err().try_into().unwrap();
        assert_eq!(authored.id, "forma-dial-target", "{target}");
        assert_eq!(
            authored.file.as_deref(),
            Some(app.0.join("app.forma").as_path())
        );
        assert_eq!(authored.span.line, 4);
        assert_eq!(loaded.id, authored.id);
        assert!(
            authored.message.ends_with("Remove `runtime` and `setDial`"),
            "{}",
            authored.message
        );
        assert_eq!(loaded.message, authored.message);
        assert_eq!(loaded.file.as_deref(), Some(input.as_path()));
        assert_eq!(loaded.span.line, 0);
    }
}

fn boot(plan: Plan) -> Runner<NoData> {
    let plan = contract::bake(plan, NoData).unwrap();
    Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap()
}

fn text(r: &Runner<NoData>, id: &str) -> String {
    let k = r.kernel();
    let node = k.node_by_key(k.find_by_test_id(id)[0]).unwrap();
    node.props.str(PropId::Text).unwrap().to_string()
}

#[test]
fn a_value_is_kept_in_the_range_and_on_a_step() {
    // The control gives values that the dial does not have.
    let app = APP.replace("min=0 max=360 step=1", "min=-9999 max=9999 step=0.1");
    let mut r = boot(App::new("steps", DESIGN, &app).compile().unwrap());
    let shown = |r: &Runner<NoData>| [text(r, "text"), text(r, "swatch")];
    let hue = r.kernel().find_by_test_id("hue")[0];
    assert_eq!(shown(&r), ["Hue 295", "295"]);
    for (value, want) in [
        (40.4, 40),
        (40.5, 41),
        (-5.0, 0),
        (9999.0, 360),
        (120.0, 120),
    ] {
        r.dispatch(hue, Event::Input(value.into())).unwrap();
        assert_eq!(shown(&r), [format!("Hue {want}"), want.to_string()]);
        // The stored value is rounded too, not only what is read.
        assert_eq!(
            r.slot("#dial.hue"),
            Some(&Value::Number(want.into())),
            "{value}"
        );
    }
    // A child sets the app's dial: to 40.4, then to a value that is not a number.
    for id in ["choose", "nothing"] {
        let button = r.kernel().find_by_test_id(id)[0];
        r.dispatch(button, Event::Press).unwrap();
        assert_eq!(shown(&r), ["Hue 40", "40"], "{id}");
    }
}

/// The slot can hold what the range or the step of a later release leaves out.
#[test]
fn a_read_rounds_what_the_slot_holds() {
    let app = APP.replace("  action pick", "  state stored = 0\n  action pick");
    for (stored, want) in [("500", "Hue 360"), ("40.4", "Hue 40"), ("0 - 5", "Hue 0")] {
        let app = app.replace("stored = 0", &format!("stored = {stored}"));
        let mut plan = App::new("slot", DESIGN, &app).compile().unwrap();
        let named = |name: &str| {
            let mut slots = plan.slots.iter();
            slots.position(|s| plan.str(s.name) == name).unwrap()
        };
        let (dial, state) = (named("#dial.hue"), named("stored"));
        plan.slots[dial].init = plan.slots[state].init;
        assert_eq!(text(&boot(plan), "text"), want);
    }
}

#[test]
fn a_wrong_use_of_the_two_words_is_refused_by_name() {
    let set = |set: &str| APP.replace("setDial(\"hue\", value)", set);
    let read = |read: &str| APP.replace("value=dial(\"hue\")", &format!("value={read}"));
    let other = "`hues` is not a run-time dial of the design. It has `hue`";
    let fixed =
        "`tilt` is fixed at build. Add `runtime` to its line to change it while the app runs";
    let runtime = "forma-dial-runtime";
    let words = |name: &str| format!("{name} names both");
    for (app, id, message) in [
        (read("dial(\"hues\")"), runtime, other.into()),
        (set("setDial(\"hues\", value)"), runtime, other.into()),
        (read("dial(\"tilt\")"), runtime, fixed.into()),
        (set("setDial(\"tilt\", value)"), runtime, fixed.into()),
        (
            read("dial(value)"),
            "type-dial",
            "in quotes: `dial(\"hue\")`".into(),
        ),
        (
            set("setDial(\"hue\")"),
            "type-dial",
            "`setDial(\"hue\", value)`".into(),
        ),
        // The parameter that `label` gets for the dial is not counted.
        (
            APP.replace("label(\"Hue\")", "label()"),
            "type-arity",
            "`label` takes 1 argument(s), given 0".into(),
        ),
        (
            APP.replace("input=pick", "input=setDial(\"hue\", 3)"),
            "type-dial",
            "`setDial` is a statement. Write it in an action".into(),
        ),
        (
            set("setDial(\"hue\", value)\n    setDial(\"hue\", dial(\"hue\") + 1)"),
            "analyze-read-after-assign",
            "`dial(\"hue\")` is read here after `setDial` sets it at line 7. Every read sees"
                .into(),
        ),
        (
            // The other file would need a `use` of the `fn`.
            format!("{APP}\nfn dial(n: string) -> string = n\n")
                .replace("use Swatch from \"./ui.contract\"\n", "")
                .replace("      Swatch(at=40.4)\n", ""),
            "syntax-call-ambiguous",
            words("`dial()`"),
        ),
        (
            APP.replace(
                "  view:",
                "  action setDial(name: string, n: number):\n    pick(n)\n  view:",
            ),
            "syntax-call-ambiguous",
            words("`setDial()`"),
        ),
        (
            format!("{APP}\nassert dial(\"hue\") == 295\n"),
            runtime,
            "`dial(\"hue\")` changes while the app runs, and this value is fixed at build".into(),
        ),
    ] {
        let error = App::new("wrong", DESIGN, &app).compile().unwrap_err();
        assert_eq!(error.id, id, "{error}\n{app}");
        assert!(
            error.message.contains(&message),
            "{error}\nwanted: {message}"
        );
    }
}

#[test]
fn persist_keeps_the_dials_slot_and_no_other() {
    let design = DESIGN.replace("runtime", "runtime persist");
    let app = APP.replace("  action pick", "  state seen = 0\n  action pick");
    for (design, kept) in [(design.as_str(), vec!["#dial.hue"]), (DESIGN, vec![])] {
        let plan = App::new("kept", design, &app).compile().unwrap();
        let slots = plan.slots.iter().filter(|s| s.persist);
        assert_eq!(slots.map(|s| plan.str(s.name)).collect::<Vec<_>>(), kept);
    }
    let closed = app.replace("component App:", "app App uses []\n\ncomponent App:");
    let error = App::new("closed", &design, &closed).compile().unwrap_err();
    let why = "`persist` on the dial `hue` requires `storage` in `app App uses [...]`";
    assert_eq!((error.message.as_str(), error.span.line), (why, 4));
}

/// An editor and `why` list what the author wrote, not what the two words declare.
#[test]
fn no_listing_has_a_name_that_a_dial_declares() {
    let app = App::new("symbols", DESIGN, APP);
    let path = app.0.join("app.contract");
    for listing in [
        contract::symbols_json(&path, None).unwrap(),
        contract::editor_symbols_json(&path, None).unwrap(),
        contract::why_path_json(&path, "App", None).to_string(),
    ] {
        assert!(listing.contains("\"App\""), "{listing}");
        let lower = listing.to_lowercase();
        assert!(
            !lower.contains("dial(") && !lower.contains("#dial"),
            "{listing}"
        );
    }
}

#[test]
fn an_apps_own_dial_and_set_dial_keep_their_meaning_without_a_run_time_dial() {
    let app = |read: &str, set: &str| {
        format!(
            "fn {read}(name: string) -> string = `${{name}}!`\n\ncomponent App:\n  state n = 0\n  action {set}(name: string, v: number):\n    n = v\n  action go:\n    {set}(\"hue\", 3)\n  view:\n    column color=\"plain\":\n      button {read}(\"hue\") press=go\n      button `${{n}}` press={set}(\"a\", 4)\n"
        )
    };
    let design = DESIGN.replace("  runtime", "");
    let plan = |read: &str, set: &str| {
        let plan = App::new("own", &design, &app(read, set)).compile().unwrap();
        plan.encode()
    };
    let own = plan("dial", "setDial");
    let renamed = plan("diax", "setDiax");
    assert_eq!(own.len(), renamed.len());
    let text = |bytes: &[u8]| {
        String::from_utf8_lossy(bytes)
            .replace("diax", "dial")
            .replace("setDiax", "setDial")
    };
    assert_eq!(text(&own), text(&renamed));
}

#[test]
fn a_preview_shows_a_component_that_reads_and_sets_the_dial() {
    let app = format!("{APP}\npreview \"Swatch\"(width=200, height=60):\n  Swatch(at=9)\n");
    let app = App::new("preview", DESIGN, &app);
    let report =
        contract::verify_previews_path_json(&app.0.join("app.contract"), None, None).unwrap();
    assert_eq!(report["ok"], true, "{report}");
    assert_eq!(
        report["previews"][0]["a11y_tree"][0]["label"], "295",
        "{report}"
    );
}

/// The build passes, so a write that breaks a row of the view is refused at that row.
#[cfg(unix)]
#[test]
fn the_design_server_names_the_view_row_that_a_write_breaks() {
    use super::{forma_package_params::reading, forma_rows_check::same_words};
    let design = "forma t\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime\n\ntheme\n  ink = #111111\n  bg.page = oklch(0.985 0.005 hue)\n  mute = #777777\n";
    let contract = "use Card from \"@acme/reading\"\ncomponent App\n  action pick\n    setDial(\"hue\", 3)\n  view\n    column background-color=\"bg.page\" color=\"mute\"\n      button \"Go\" press=pick\n      Card()\n";
    same_words(
        &reading("rows-runtime-dial"),
        design,
        contract,
        serde_json::json!({"op": "remove-token", "name": "mute"}),
        &design.replace("  mute = #777777\n", ""),
    );
}

/// `ui` is the other file of the program.
fn with_ui(name: &str, design: &str, app: &str, ui: &str) -> App {
    let app = App::new(name, design, app);
    std::fs::write(app.0.join("ui.contract"), ui).unwrap();
    app
}

const OWN: &str = "fn dial(n: string) -> string = `own ${n}`

component Swatch:
  view:
    text dial(\"a\") testId=\"swatch\"
";

/// An app of two files that uses `names` of [`OWN`] and shows `value`.
fn two_files(names: &str, value: &str) -> String {
    format!("use {names} from \"./ui.contract\"\n\nfn same(dial: string) -> string = dial\n\ncomponent App:\n  view:\n    column color=\"plain\":\n      Swatch()\n      text {value} testId=\"text\"\n")
}

const HANDLER: &str = "component App:
  state n = \"\"
  action dial(to: string):
    n = to
  view:
    column color=\"plain\":
      button \"Call\" press=dial(\"555\") testId=\"call\"
      text n testId=\"text\"
";

/// The other file's `fn` is renamed when the files merge, and a `use` can give
/// any `fn` the name.
#[test]
fn a_dial_of_another_file_keeps_its_meaning_without_a_run_time_dial() {
    let design = DESIGN.replace("  runtime", "");
    let other = OWN.replace("dial(", "other(");
    for (names, value, ui) in [
        ("Swatch, dial", "dial(\"b\")", OWN),
        ("Swatch, dial as knob", "knob(\"b\")", OWN),
        ("Swatch, other as dial", "dial(\"b\")", &other),
    ] {
        let app = with_ui("two", &design, &two_files(names, value), ui);
        let plan = app.compile().unwrap();
        let encoded = plan.encode();
        let r = boot(plan);
        assert_eq!(
            [text(&r, "text"), text(&r, "swatch")],
            ["own b", "own a"],
            "{names}"
        );
        // The word changes nothing in the plan.
        let spelled = |text: &str| text.replace("dial", "diax");
        let app = with_ui(
            "diax",
            &design,
            &spelled(&two_files(names, value)),
            &spelled(ui),
        );
        let plan = app.compile().unwrap().encode();
        assert_eq!(encoded, plan, "{names}");
    }
    let forgotten = two_files("Swatch", "dial(\"b\")");
    let error = with_ui("forgotten", &design, &forgotten, OWN)
        .compile()
        .unwrap_err();
    assert_eq!(error.id, "contract-use-missing", "{error}");

    let mut r = boot(App::new("handler", &design, HANDLER).compile().unwrap());
    let button = r.kernel().find_by_test_id("call")[0];
    r.dispatch(button, Event::Press).unwrap();
    assert_eq!(text(&r, "text"), "555");
}

#[test]
fn a_dial_of_another_file_is_ambiguous_only_where_a_file_calls_it_so() {
    let silent = OWN.replace("text dial(\"a\")", "text \"none\"");
    let other = OWN.replace("dial(", "other(");
    let compile = |app: &str, ui: &str| with_ui("both", DESIGN, app, ui).compile();
    for (names, value, ui) in [
        ("Swatch", "\"b\"", OWN),
        ("Swatch, dial", "dial(\"hue\")", &silent),
        ("Swatch, other as dial", "dial(\"hue\")", &other),
    ] {
        let error = compile(&two_files(names, value), ui).unwrap_err();
        assert_eq!(error.id, "syntax-call-ambiguous", "{names}: {error}");
        assert!(
            error.message.contains("a `fn` or shape of the app"),
            "{error}"
        );
    }
    let error = compile(HANDLER, "").unwrap_err();
    assert_eq!(error.id, "syntax-call-ambiguous", "{error}");
    assert!(
        error.message.contains("an action, prop or inject of `App`"),
        "{error}"
    );

    // This file has no `dial` of its own, whatever the other calls its `fn`.
    let read = two_files("Swatch", "`${dial(\"hue\")}`");
    let r = boot(compile(&read, &silent).unwrap());
    assert_eq!(text(&r, "text"), "295");
    let known = two_files("Swatch, dial as knob", "`${knob(\"b\")} ${dial(\"hue\")}`");
    let r = boot(compile(&known, &silent).unwrap());
    assert_eq!(text(&r, "text"), "own b 295");
    // `contract fmt --uses` has no `use` to write.
    let app = with_ui("fixes", DESIGN, &read, &silent);
    let path = app.0.join("app.contract");
    let (written, _) = contract::fix_uses(&path).unwrap();
    assert!(written.is_empty());
    // A deploy reads the graph, which scopes the files without the design.
    let graph = contract::source_graph(&path);
    assert!(graph.errors.is_empty(), "{:?}", graph.errors);
}

#[test]
fn set_dial_where_a_value_belongs_is_refused_without_a_run_time_dial_too() {
    let app = "component App:\n  view:\n    input value=\"\" input=setDial(\"hue\", 3) aria-label=\"Hue\" color=\"plain\"\n";
    let design = DESIGN.replace("  runtime", "");
    let error = App::new("value", &design, app).compile().unwrap_err();
    assert_eq!(error.id, "type-dial", "{error}");
    let app = "fn setDial(n: string) -> string = `own ${n}`\ncomponent App:\n  view:\n    text setDial(\"b\") testId=\"text\" color=\"plain\"\n";
    for design in [&design, DESIGN] {
        let r = boot(App::new("setter", design, app).compile().unwrap());
        assert_eq!(text(&r, "text"), "own b");
    }
}

#[test]
fn the_root_of_a_scene_has_the_accent_that_follows_a_dial() {
    let follows = "light-dark(oklch(0.54 0.15 hue), oklch(0.8 0.15 hue))";
    let fixed = "light-dark(#0088ff, #0091ff)";
    for (accent, root, count) in [
        (follows, "", 1),
        (follows, " accent-color=\"#e0218a\"", 1),
        (fixed, "", 0),
    ] {
        let design = format!("{DESIGN}  AccentColor = {accent}\n");
        let view = format!("component App:\n  view:\n    column background-color=\"bg.page\"{root}:\n      column:\n        text \"A\"\n");
        let plan = App::new("root-accent", &design, &view).compile().unwrap();
        let id = exact_kernel_style::StyleId::AccentColor as u16;
        let accents = (plan.bindings.iter())
            .filter(|b| b.kind == exact_plan::BindingKind::Style && b.id == id)
            .count();
        assert_eq!(accents, count, "{accent} {root}");
    }
}
