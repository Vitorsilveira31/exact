use super::app;
use exact_core_engine::{CoreEngine, HostInputs};
use exact_engine_api::{Engine, Event, Verdict, Viewport};
use exact_linux_api::{decode, describe, desktop_links, encode};
use exact_plan::Plan;

const COMMANDS: [&str; 3] = ["aim_left", "fire", "aim_right"];

const WEAPON: &str = r##"component Weapon(name: string, press: action):
  view:
    button press=press(name) background-color="#1d324d" testId=name:
      text name
"##;

/// ChronoBounce with a control for each command and one for a panel of the HUD, all calls
/// of one component.
fn hud(call: &str, components: &str) -> String {
    let (root, _) = app("chronobounce");
    let page = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let row = "      row position=\"absolute\" bottom=12";
    assert!(page.contains(row));
    let calls = COMMANDS.map(|name| format!("        {}\n", call.replace("NAME", name)));
    let panel = call.replace("say", "show").replace("NAME", "inventory");
    let controls = format!(
        "      row position=\"absolute\" top=200 left=12:\n{}        {panel}\n{row}",
        calls.concat()
    );
    let show = "  state panel = \"\"\n  action show(name: string):\n    panel = name\n  view:";
    let page = page
        .replacen("  view:", show, 1)
        .replacen(row, &controls, 1);
    format!("{page}\n{components}")
}

/// Give `WEAPON` an action of its own, which its button runs.
fn own_action(action: &str, press: &str) -> String {
    WEAPON
        .replace("press: action", "press: action(string)")
        .replace("  view:", &format!("  {action}\n  view:"))
        .replace("press=press(name)", press)
}

/// What each control posts to the game.
fn posted(plan: Plan, controls: [&str; 3]) -> Vec<String> {
    let inputs = HostInputs {
        viewport: Viewport {
            width: 540.,
            height: 840.,
            font: exact_linux::font::SIZE,
        },
        platform: exact_linux::font::platform(&plan).unwrap(),
        column: exact_core_plan::StyleColumn::Neutral,
    };
    let mut engine: CoreEngine = CoreEngine::product(plan, 1, inputs, desktop_links()).unwrap();
    engine.open("/").unwrap();
    let (_, display) = engine.take_revision_with_display(None).unwrap().unwrap();
    for id in controls {
        let mut nodes = display.nodes.iter();
        let button = nodes.find(|(_, meta)| meta.test_id.as_deref() == Some(id));
        let node = *button.unwrap().0;
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
    }
    let messages = engine.take_surface_messages().into_iter();
    messages.map(|m| m.text).collect()
}

#[test]
fn seeded_shared_hud_controls_post_the_commands_of_inline_copies() {
    const BARE: &str = r#"Weapon(name="NAME", press=say)"#;
    const BOUND: &str = r#"Weapon(name="NAME", press=say("NAME"))"#;
    let (root, original) = app("chronobounce");
    let nested = WEAPON
        .replace("Weapon", "Inner")
        .replace("press: action", "press: action(string)")
        + r#"
component Weapon(name: string, press: action(string)):
  view:
    column:
      Inner(name=name, press=press)
"#;
    let without = own_action("action go:\n    press()", "press=go").replace("(string)", "()");
    let with = own_action("action go:\n    press(name)", "press=go");
    let param = own_action("action go(to: string):\n    press(to)", "press=go(name)");
    for (call, components) in [
        (BARE, WEAPON),
        (BOUND, &WEAPON.replace("press(name)", "press")),
        (BARE, &nested),
        (BOUND, &without),
        (BARE, &with),
        (BARE, &param),
    ] {
        let source = hud(call, components);
        let plan = contract::compile(&source).unwrap();
        assert!(plan.component_use_actions.len() >= 3, "{components}");
        let game = describe(&root, &plan, false).unwrap();
        let (_, plan) = decode(&encode(&game, &plan).unwrap()).unwrap();
        assert_eq!(posted(plan, COMMANDS), COMMANDS, "{components}");
        let inline = contract::compile_inline(&source).unwrap();
        assert_eq!(posted(inline, COMMANDS), COMMANDS, "{components}");

        // One call with a command that the game does not have.
        let bad = source.replace(&call.replace("NAME", "fire"), &call.replace("NAME", "fyre"));
        let bad = contract::compile(&bad).unwrap();
        let refusal = describe(&root, &bad, true).unwrap_err();
        assert!(refusal.contains("declared postMessage"), "{components}");
        let package = encode(&describe(&root, &original, false).unwrap(), &bad).unwrap();
        assert!(decode(&package).is_err(), "{components}");
    }
    // The text of a field is not a command.
    let typed = WEAPON.replace("press: action", "press: action(string)")
        + "    input aria-label=name input=press\n";
    let typed = typed.replace("  view:\n", "  view:\n   column:\n");
    let plan = contract::compile(&hud(BARE, &typed)).unwrap();
    assert!(plan.component_use_actions.len() >= 3);
    let refusal = describe(&root, &plan, true).unwrap_err();
    assert!(refusal.contains("declared postMessage"));
}

#[test]
fn seeded_shared_hud_controls_supply_the_number_of_a_command() {
    let (root, _) = app("plant-life");
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let (types, _) = source.split_once("component PlantLifeHud:").unwrap();
    let page = r##"component App:
  resource hud = exactSurface("world") as shape Hud
  action buy(kind: number):
    postMessage(`buy ${kind}`, "world")
  view:
    canvas surface=world() width="100%" height="100%":
      row:
        Shelf(kind=1, press=buy)
        Shelf(kind=2, press=buy)
        Shelf(kind=3, press=buy)
component Shelf(kind: number, press: action):
  view:
    button press=press(kind) background-color="#1d3326" testId=`shelf-${kind}`:
      text `${kind}`
"##;
    let plan = contract::compile(&format!("{types}{page}")).unwrap();
    assert!(plan.component_use_actions.len() >= 3);
    describe(&root, &plan, false).unwrap();
    let sent = posted(plan, ["shelf-1", "shelf-2", "shelf-3"]);
    assert_eq!(sent, ["buy 1", "buy 2", "buy 3"]);
}

#[test]
fn a_game_cannot_silently_drop_keys_on_the_hud() {
    let (root, _) = app("chronobounce");
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let keys = source
        .replace(
            "  view:",
            "  state key = \"\"\n  action hear(k: string):\n    key = k\n  view:",
        )
        .replacen("row position", "row keydown=hear position", 1);
    let plan = contract::compile(&keys).unwrap();
    let why = describe(&root, &plan, false).unwrap_err();
    assert!(why.contains("`keydown`"), "{why}");
}
