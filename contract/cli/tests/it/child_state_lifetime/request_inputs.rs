//! What may start a child's state, whether the compiler expands its calls or keeps them.

use super::{boot, press, texts};

/// `Panel` holds `calls`, and owns a request that they may read.
fn panel(calls: &str) -> String {
    format!(
        r#"type P = {{
  n: number,
}}
component App:
  view:
    column:
      Panel(kind="rows")
component Panel(kind: string):
  resource rows = wait() as shape P[]
  view:
    column:
      text(kind)
{calls}
component Child(start: number):
  state n = start
  view:
    text `${{n}}`
component Wrap(from: number):
  view:
    column:
      let next = from + 1
      Child(start=next)
component Card:
  slot
  view:
    column:
      children
component Fold:
  slot
  state open = false
  view:
    column:
      if open:
        children
"#
    )
}

/// The source line of the refusal, or `None` when the page compiles.
fn refused(source: &str) -> Option<&str> {
    let e = contract::compile(source).err()?;
    assert_eq!(e.id, "type-state-reads-request", "{e:?}");
    source.lines().nth(e.span.line as usize - 1)
}

/// `count` calls of `call`, of which number `at` reads the request.
fn calls(count: usize, at: usize, call: impl Fn(&str) -> String) -> String {
    let start = |i: usize| match i == at {
        true => "rows.length".into(),
        false => i.to_string(),
    };
    let lines: Vec<_> = (0..count).map(|i| call(&start(i))).collect();
    lines.join("\n")
}

#[test]
fn a_request_is_refused_at_whichever_call_starts_a_state_from_it() {
    for count in [7, 8] {
        for at in [0, 3, count - 1] {
            for call in ["Child(start=", "Wrap(from="] {
                let page = panel(&calls(count, at, |v| format!("      {call}{v})")));
                let line = refused(&page).unwrap_or("accepted");
                assert!(
                    line.contains("Child(start="),
                    "{count} calls, {call} {at}: {line}"
                );
            }
            let filled = |v: &str| format!("      Card():\n        Child(start={v})");
            let page = panel(&calls(count, at, filled));
            assert!(refused(&page).is_some(), "{count} fills, {at}");
        }
    }
}

#[test]
fn a_kept_call_reads_a_request_through_a_let() {
    let constants = calls(8, 8, |v| format!("      Child(start={v})"));
    let bound = "      let total = rows.length\n      Child(start=total)";
    assert!(refused(&panel(&format!("{constants}\n{bound}"))).is_some());
}

/// A state in a region starts when the region mounts, after the request may have answered.
#[test]
fn a_kept_call_in_a_region_may_read_a_request() {
    let constants = calls(8, 8, |v| format!("      Child(start={v})"));
    for region in [
        "      if rows.length > 1:\n        Child(start=rows.length)",
        "      Fold():\n        Child(start=rows.length)",
    ] {
        assert_eq!(refused(&panel(&format!("{constants}\n{region}"))), None);
    }
}

/// `seed` is the view's, so the counter's compiled body cannot read it by itself.
#[test]
fn a_state_starts_from_a_view_binding_beside_an_action_and_a_fill() {
    let second = "      Counter(start=seed + 4, go=hit):\n        text \"other\"\n";
    for (pads, second, starts) in [
        (0, "", vec!["2"]),
        (8, "", vec!["2"]),
        (0, second, vec!["2", "5"]),
        (8, second, vec!["2", "5"]),
    ] {
        let source = format!(
            r#"component App:
  state hits = 0
  action hit:
    hits = hits + 1
  view:
    column:
{}      let seed = 1
      text `${{hits}}` testId="hits"
      Counter(start=seed + 1, go=hit):
        button "hit" press=hit testId="fill"
{second}component Counter(start: number, go: action):
  slot
  state n = start
  view:
    column:
      text `${{n}}` testId="n"
      button "go" press=go testId="go"
      children
component Pad:
  view:
    text "pad"
"#,
            "      Pad()\n".repeat(pads)
        );
        let mut page = boot(&source);
        assert_eq!(texts(&page, "n"), starts);
        press(&mut page, "fill").unwrap();
        press(&mut page, "go").unwrap();
        assert_eq!(texts(&page, "hits"), ["2"]);
    }
}
