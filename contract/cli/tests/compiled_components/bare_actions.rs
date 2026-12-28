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

/// Statements and children supply the parameters: a value that a `let` or a `match` names, a value
/// that a caller binds, and a payload that a child adds. Each call has its own action.
const PASSED: &str = r#"component App:
  state log = ""
  action pick(id, n):
    log = `${log}p${id}${n} `
  action drop(from: string, id, n):
    log = `${log}d${from}${id}${n} `
  action name(id, value):
    log = `${log}n${id}${value} `
  action done:
    log = `${log}c `
  view:
    column:
      text log testId="log"
      Row(id="a", best=some(4), pick=pick, rename=name, done=done)
      Row(id="b", best=none, pick=drop("x"), rename=name, done=done)
      for id in ["c", "d"] key=id:
        Row(id=id, best=some(5), pick=drop(id), rename=name, done=done)
component Row(id: string, best: number?, pick: action, rename: action, done: action):
  state taps = 0
  action go:
    let next = taps + 1
    taps = next
    match best:
      some(n):
        if next > 1:
          pick(id, next * n)
      none:
        done()
  view:
    row:
      button press=go testId=id appearance="none" aria-label=`Go ${id}`:
        text `${id}${taps}`
      Foot(id=id, pick=pick(id), rename=rename, done=done)
component Foot(id: string, pick: action, rename: action, done: action):
  view:
    row:
      button "7" press=pick(7) testId=`${id}-7` appearance="none"
      Field(id=id, rename=rename(id))
      button "x" press=done testId=`${id}-x` appearance="none"
component Field(id: string, rename: action):
  view:
    row:
      input aria-label=id input=rename testId=`${id}-field`
test "each call runs its own action":
  tap "a"
  tap "a"
  tap "b"
  tap "c-7"
  tap "d-7"
  type "b-field" "q"
  type "c-field" "r"
  tap "c-x"
  tap "d"
  tap "d"
"#;

/// The child binds what a prop of its caller takes. `Bare` stays inline while one caller has an
/// action that takes the event as well.
const TYPED: &str = r#"component App:
  state log = ""
  action pick(id: string):
    log = `${log}${id}`
  action far(id: string, event: MouseEvent):
    log = `${log}${id}${event.metaKey ? 1 : 0}`
  view:
    column:
      text log
      Outer(id="a", pick=pick)
      Outer(id="b", pick=pick)
      Bare(id="c", pick=pick)
      Bare(id="d", pick=pick)
      Bare(id="e", pick=far)
component Outer(id: string, pick: action(string)):
  view:
    row:
      Inner(id=id, pick=pick)
component Bare(id: string, pick: action):
  view:
    row:
      Inner(id=id, pick=pick)
component Inner(id: string, pick: action):
  view:
    button press=pick(id) testId=id appearance="none":
      text id
test "each call":
  tap "a"
  tap "c"
  tap "e"
  tap "d"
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
fn statements_and_children_give_a_bare_action_its_parameters() {
    let passed = [("Field", 1), ("Foot", 1), ("Row", 3)];
    shares_alike("passed", PASSED, &passed);
    shares_alike("event", TYPED, &[("Inner", 1), ("Outer", 2)]);
    let typed = TYPED
        .replace("      Bare(id=\"e\", pick=far)\n", "")
        .replace("  tap \"e\"\n", "");
    shares_alike("typed", &typed, &[("Bare", 2), ("Inner", 2), ("Outer", 2)]);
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

/// A `ListActionEvent` needs the list row around the button, also where a bare `action` passes it on.
#[test]
fn a_bare_action_that_passes_a_list_action_on_stays_in_its_row() {
    let source = r#"source archiveCards(keys: string[]) -> string:
  url "https://example.invalid/archive"
  method "POST"
  body json
component App:
  mutation saved as shape string
  action archive(e: ListActionEvent):
    send saved = archiveCards(e.keys)
  view:
    list listStyle="none" height=200:
      for card in ["A", "B"] key=card:
        column:
          Outer(done=archive)
          Outer(done=archive)
component Outer(done: action):
  view:
    row:
      Inner(done=done)
component Inner(done: action(ListActionEvent)):
  view:
    button "Done" press=done
"#;
    assert!(accepted(source).0.component_uses.is_empty());
}
