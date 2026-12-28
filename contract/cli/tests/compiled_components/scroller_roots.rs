//! A component whose root is a `list` or a `scroll`, or an `if` with one in an arm.

use super::bare_actions::{shares_alike, uses};
use super::{accepted, assert_both_refused, compile_both_source};

const LISTS: &str = r#"component App:
  state end = false
  state items = ["x", "y"]
  state log = ""
  action flip:
    end = !end
  action add:
    items = items.concat([`n${items.length}`])
  action pick(id: string):
    log = `${log}${id} `
  view:
    column:
      text log
      button "Flip" press=flip testId="flip"
      button "Add" press=add testId="add"
      Rows(id="a", items=items, end=end, pick=pick)
      Rows(id="b", items=["x"], end=!end, pick=pick)
      row:
        Rows(id="c", items=items, end=end, pick=pick)
      for id in ["d", "e"] key=id:
        Rows(id=id, items=items, end=end, pick=pick)
component Rows(id: string, items: string[], end: bool, pick: action(string)):
  state picked = ""
  action choose(item: string):
    picked = item
    pick(`${id}-${item}`)
  view:
VIEW
"#;

const LIST: &str = r#"    list id=id height=120 STYLE:
      for item in items key=item:
        button press=choose(item) testId=`${id}-${item}` appearance="none":
          text `${item}${picked === item ? "!" : ""}`
"#;

const STEPS: &str = r#"test "rows and arms":
  tap "a-y"
  tap "c-x"
  tap "add"
  tap "a-n2"
  tap "d-n2"
  tap "flip"
  tap "b-x"
  tap "a-x"
  tap "add"
  tap "flip"
  tap "e-n3"
"#;

fn lists(view: &str) -> String {
    let view = view.replace("===", "==");
    LISTS.replace("VIEW\n", view.trim_end_matches('\n'))
}

/// `view` one level deeper, as the arm of an `if`.
fn arm(view: &str) -> String {
    view.lines().map(|line| format!("  {line}\n")).collect()
}

#[test]
fn a_list_at_the_root_shares_one_body() {
    for style in ["listStyle=\"none\"", ""] {
        let view = LIST
            .replace(" STYLE", &format!(" {style}"))
            .replace(" :", ":");
        let source = format!("{}\n{STEPS}", lists(&view));
        shares_alike(style, &source, &[("Rows", 4)]);
    }
}

#[test]
fn an_if_with_a_scroller_in_each_arm_shares_one_body() {
    let list = LIST.replace("STYLE", "listStyle=\"none\"");
    let scroll = "    scroll max-height=90:\n      column:\n".to_owned()
        + &arm(list.split_once('\n').unwrap().1);
    let view = format!("    if end:\n{}    else:\n{}", arm(&scroll), arm(&list));
    let source = format!("{}\n{STEPS}", lists(&view));
    shares_alike("arms", &source, &[("Rows", 4)]);
}

/// Each of these lowers by what is around the call, or by what the call gives.
#[test]
fn a_scroller_that_reads_its_place_stays_inline() {
    let page = |calls: &str, props: &str, view: &str| {
        format!(
            "component App:\n  view:\n    column height=400:\n{calls}component Box({props}):\n  view:\n{view}"
        )
    };
    let two = "      Box(n=1)\n      Box(n=2)\n";
    for (name, calls, view) in [
        (
            "bounded by the page",
            two,
            "    scroll flex=\"0 1 auto\" min-height=0:\n      text `${n}`\n",
        ),
        ("bounded by the call", two, "    scroll flex=n:\n      text `${n}`\n"),
        (
            "a window of rows",
            two,
            "    list virtualized=true height=90:\n      for i in [n] key=i:\n        text `${i}`\n",
        ),
        (
            "a grouped list",
            two,
            "    list listStyle=\"inset-grouped\" height=90:\n      section:\n        text `${n}`\n",
        ),
        (
            "a safe area around the call",
            "      column -exact-safe-area-ignore=\"container\":\n        Box(n=1)\n        Box(n=2)\n",
            "    list height=90:\n      text `${n}`\n",
        ),
    ] {
        let source = page(calls, "n: number", view);
        let (shared, inline) = accepted(&source);
        assert!(shared.component_uses.is_empty(), "{name}: {:?}", uses(&shared));
        assert_eq!(shared.encode(), inline.encode(), "{name}");
    }
    let children = r#"component App:
  view:
    column:
      Box():
        text "a"
      Box():
        text "b"
component Box:
  slot
  view:
    list height=90:
      children
"#;
    assert!(accepted(children).0.component_uses.is_empty());
}

#[test]
fn an_unbounded_scroll_is_refused_as_in_an_expanded_call() {
    let source = r#"component App:
  view:
    column:
      Box(n=1)
      Box(n=2)
component Box(n: number):
  view:
    scroll:
      text `${n}`
"#;
    assert_both_refused(
        compile_both_source(source).unwrap(),
        "lower-scroll-unbounded",
    );
}

/// A route finds its scroller by id, and a grouped list in a route gives it its ground.
#[test]
fn the_scroller_of_a_route_stays_in_the_route() {
    let page = |route: &str, beside: &str| {
        format!(
            r#"routes nav:
  home "/":
    item "/item"
component App:
  view:
    main navigationKey=`${{top(nav).id}}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}`{route}:
          Box(id="feed")
          Box(id="more")
{beside}component Box(id: string):
  view:
    list id=id height=90:
      text id
"#
        )
    };
    let grouped = "          column:\n            column:\n              list listStyle=\"inset-grouped\":\n                section:\n                  text \"x\"\n";
    for (route, beside, shared) in [
        ("", "", 2),
        (" navigationScroll=\"feed\"", "", 0),
        (" -exact-safe-area-ignore=\"container\"", "", 0),
        ("", grouped, 0),
    ] {
        let source = page(route, beside);
        let (plan, _) = accepted(&source);
        assert_eq!(plan.component_uses.len(), shared, "{route}{beside}");
        if shared > 0 {
            shares_alike("route", &source, &[("Box", shared)]);
        }
    }
}
