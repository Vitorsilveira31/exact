//! A bare `action` prop takes the parameters that the handlers of its component supply.

use super::{accepted, compare, compile_both_source, Outcome};
use exact_plan::Plan;

/// Calls supply arguments, an event's payload, or both, beside a call that binds more.
const ROWS: &str = r#"type Stop = { id: string, zones: number[] }
component App:
  state log = ""
  action pick(id):
    log = `${log}p${id}`
  action over(id, on):
    log = `${log}h${id}${on ? 1 : 0}`
  action typed(name, value):
    log = `${log}t${name}${value}`
  action zone(at: number, n):
    log = `${log}z${at}${n}`
  action far(id, event: MouseEvent):
    log = `${log}f${id}${event.metaKey ? 1 : 0}`
  state stops: Stop[] = [Stop(id="a", zones=[1, 2]), Stop(id="b", zones=[])]
  view:
    column:
      text log testId="log"
      for stop in stops key=stop.id:
        Row(stop=stop, press=pick, hover=over, input=typed("i"), zone=zone(7))
      Row(stop=Stop(id="c", zones=[]), press=far, hover=over, input=typed("j"), zone=zone(8))
      for stop in stops key=stop.id:
        Row(stop=stop, press=pick, hover=over, input=typed("k"), zone=zone(9))
component Row:
  props:
    stop: Stop
    press: action
    hover: action
    input: action
    zone: action
  view:
    row hover=hover(stop.id):
      button press=press(stop.id) testId=stop.id appearance="none":
        text stop.id
      input aria-label="i" input=input testId=`${stop.id}-field`
      for n in stop.zones key=n:
        button press=zone(n) testId=`${stop.id}-${n}` appearance="none":
          text `${n}`
test "each call runs its own action":
  tap "a"
  tap "b"
  tap "a-2"
  type "b-field" "x"
  tap "b"
"#;

/// A `canvas` takes the platform's look from a button, so only calls outside it share.
const CANVAS: &str = r#"component App:
  state log = ""
  action pick(id):
    log = `${log}${id}`
  view:
    column:
      text log testId="log"
      canvas surface=glass() width=300 height=300:
        column:
          Cell(name="a", pick=pick)
          Cell(name="b", pick=pick)
          Tile(name="c", pick=pick)
          Tile(name="d", pick=pick)
      Cell(name="e", pick=pick)
      Cell(name="f", pick=pick)
component Cell(name: string, pick: action):
  view:
    column:
      button press=pick(name) testId=name:
        text name
component Tile(name: string, pick: action):
  view:
    row:
      button press=pick(name) testId=name background-color="gray":
        text name
test "in and out of the canvas":
  tap "a"
  tap "c"
  tap "e"
"#;

/// The button is in a component that another component calls. A call site has one form in every
/// copy of the body around it, so the callers expand everywhere, and `Tile` still shares.
const NESTED: &str = r#"component App:
  state log = ""
  action pick(id):
    log = `${log}${id}`
  view:
    column:
      text log testId="log"
      canvas surface=glass() width=300 height=300:
        column:
          Outer(name="a", pick=pick)
      Outer(name="b", pick=pick)
      Outer(name="c", pick=pick)
      Tile(name="d")
      Tile(name="e")
component Tile(name: string):
  view:
    row padding=4:
      text name
component Outer(name: string, pick: action(string)):
  view:
    row:
      text name
      Middle(name=name, pick=pick)
component Middle(name: string, pick: action(string)):
  view:
    row:
      Inner(name=name, pick=pick)
component Inner(name: string, pick: action(string)):
  view:
    column:
      button press=pick(name) testId=name:
        text name
test "in and out of the canvas":
  tap "a"
  tap "b"
"#;

pub(super) fn uses(plan: &Plan) -> Vec<(&str, usize)> {
    let defs = plan.component_defs.iter().enumerate();
    defs.map(|(i, def)| {
        let of = |u: &&exact_plan::ComponentUsesRow| u.def.0 as usize == i;
        let count = plan.component_uses.iter().filter(of).count();
        (plan.str(def.name), count)
    })
    .collect()
}

pub(super) fn shares_alike(name: &str, src: &str, expected: &[(&str, usize)]) {
    let (shared, inline) = accepted(src);
    assert_eq!(uses(&shared), expected, "{name}");
    let tests = contract_syntax::parse(src).unwrap().tests;
    let plans = (Outcome::Accepted(shared), Outcome::Accepted(inline));
    let steps = compare(name, plans, &tests).unwrap();
    assert!(tests.is_empty() || steps > 0, "{name}: no step ran");
}

#[test]
fn handlers_give_a_bare_action_its_parameters() {
    shares_alike("rows", ROWS, &[("Row", 2)]);
}

#[test]
fn a_canvas_expands_only_the_buttons_that_it_changes() {
    shares_alike("canvas", CANVAS, &[("Cell", 2), ("Tile", 2)]);
    shares_alike("nested", NESTED, &[("Tile", 2)]);
}

/// Each body supplies no single known signature, so its calls stay expanded.
#[test]
fn a_bare_action_without_one_signature_stays_inline() {
    let page = |params: &str, body: &str| {
        format!(
            r#"component App:
  state log = ""
  action act({params}):
    log = `${{log}}!`
  view:
    column:
      Cell(name="a", act=act)
      Cell(name="b", act=act)
component Cell(name: string, act: action):
{body}"#
        )
    };
    for (name, params, body) in [
        (
            "one type that is not complete",
            "id",
            "  view:\n    column:\n      button \"x\" press=act(some(name))\n      button \"y\" press=act(none)\n",
        ),
        (
            "an argument with no complete type",
            "id: option<string>",
            "  view:\n    column:\n      button \"x\" press=act(none)\n",
        ),
        (
            "a statement with an argument",
            "id: string",
            "  action go:\n    act(name)\n  view:\n    column:\n      button \"x\" press=go\n",
        ),
        (
            "an event's record",
            "id: string, event: MouseEvent",
            "  view:\n    column:\n      button \"x\" press=act(name)\n",
        ),
    ] {
        let src = page(params, body);
        let outcomes = compile_both_source(&src).unwrap_or_else(|e| panic!("{name}: {e}"));
        if let Outcome::Accepted(plan) = &outcomes.0 {
            assert!(plan.component_uses.is_empty(), "{name}");
        }
        compare(name, outcomes, &[]).unwrap();
    }
}
