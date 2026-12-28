//! An icon whose shapes an `if` chooses shares its drawings when its calls hold more of them.

use super::bare_actions::{shares_alike, uses};
use super::{accepted, compile_both_source, Outcome};

/// One call follows a state, and the others name `literal` drawings.
fn page(literal: usize, svg: &str, first: &str) -> String {
    let calls: String = (0..literal)
        .map(|i| {
            let name = ["home", "cart", "none"][i % 3];
            format!("      Icon(name=\"{name}\", size={})\n", 16 + i)
        })
        .collect();
    format!(
        r#"component App:
  state on = "home"
  action flip:
    on = on == "home" ? "cart" : on == "cart" ? "gone" : "home"
  view:
    column color="red":
      button "Flip" press=flip testId="flip"
      Icon(name=on, size=30)
{calls}component Icon(name: string, size: number):
  view:
    svg width=size height=size viewBox="0 0 24 24" fill="none" stroke="currentColor"{svg}:
{first}      if name == "home":
        path d="M3 10.5 12 3l9 7.5V20z"
      elif name == "cart":
        circle cx=11 cy=11 r=7
        path d="M6 7h12l-1 13H7z"
test "each arm":
  tap "flip"
  tap "flip"
  tap "flip"
"#
    )
}

#[test]
fn an_icon_with_an_if_shares_its_drawings() {
    let shape = "      path d=\"M1 1h22\"\n";
    for (name, first) in [("arms", ""), ("a shape before the arms", shape)] {
        shares_alike(name, &page(3, "", first), &[("Icon", 4)]);
        let (shared, inline) = accepted(&page(3, "", first));
        assert!(shared.encode().len() < inline.encode().len(), "{name}");
    }
}

/// A prop inside the drawing, a second `if` and too few calls each keep an icon inline.
#[test]
fn an_icon_stays_inline_when_its_drawings_depend_on_the_call_or_are_few() {
    let second = "      if size > 20:\n        path d=\"M1 1h22\"\n";
    for (name, src) in [
        ("a prop in a drawing", page(9, " stroke-width=size", "")),
        ("two conditions", page(9, "", second)),
        ("one drawing for each arm", {
            page(3, "", "").replace("Icon(name=on", "Icon(name=\"home\"")
        }),
    ] {
        let (shared, inline) = compile_both_source(&src).unwrap();
        let (Outcome::Accepted(shared), Outcome::Accepted(inline)) = (shared, inline) else {
            panic!("{name}: refused");
        };
        assert_eq!(uses(&shared), [], "{name}");
        assert_eq!(shared.encode(), inline.encode(), "{name}");
    }
}
