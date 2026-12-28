use super::*;

fn run(style: &str, content: &str) -> exact_op::Outcome {
    let source = format!(
        r##"component App:
  state name = ""
  state ink = "#123456"
  action rename(next: string):
    name = next
  view:
    column {style}:
      input type="text" aria-label="Name" value=name input=rename testId="name"
      text "Hello" testId="hello"
{content}"##
    );
    run_fixture(
        &source,
        r#"test "opens":
  type "name" "Ada"
  expect state name == "Ada"
  expect text "hello" == "Hello"
"#,
    )
}

#[test]
fn supported_layout_and_host_paint_styles_let_the_test_run() {
    let field = "      input type=\"text\" aria-label=\"Ink\" caret-color=\"#123456\"\n";
    let turned = "      svg width=12 height=12 transform=\"scale(0.8)\":\n        circle r=2\n";
    // No portable session takes a mask, so this app runs with UIKit's rules.
    let masked = r##"      svg width=12 height=12 transform="scale(0.8)" mask="url(#m)":
        mask id="m":
          rect width=4 height=4 fill="#ffffff"
        circle r=2
"##;
    let clip = r#"clip-path="circle(4px)""#;
    for (style, content) in [
        ("", field),
        ("order=1", ""),
        ("caret-color=ink", field),
        (r##"text-shadow="0 1px 2px #000000""##, field),
        (r##"outline="2px solid #000000""##, field),
        (r#"backdrop-filter="blur(4px)""#, field),
        (r#"font-feature-settings="'tnum'""#, field),
        (clip, field),
        ("", turned),
        (clip, masked),
    ] {
        let outcome = run(style, content);
        assert!(
            outcome.findings.is_empty(),
            "{style}: {:?}",
            outcome.findings
        );
        let rows = failures(&outcome);
        assert!(
            rows.len() == 1 && rows[0].1.is_empty(),
            "{style} {content}: {rows:?}"
        );
    }
}

#[test]
fn a_style_whose_layout_is_unknown_lets_the_rest_of_the_test_run() {
    let outcome = run("break-inside=\"avoid\" grid-auto-flow=\"row\"", "");
    assert_eq!(outcome.text, "1 tests, 0 failed", "{:?}", outcome.findings);
}

/// An app whose button takes its layout from `condition`, with one more test step.
fn run_conditional(condition: &str, step: &str) -> exact_op::Outcome {
    let source = format!(
        r#"type Page = {{ platform: string }}

style Ask:
  display="flex"
  padding=8

component App:
  state open = false
  resource page = exactPage() as shape Page
  derive web = page.platform == "web"
  action ask():
    open = true
  view:
    column:
      button "Ask" press=ask style=[{condition} ? Ask : none] testId="ask"
      if open:
        text "Sure?" testId="sure"
"#
    );
    let test = "test \"asks\":\n  tap \"ask\"\n  expect text \"sure\" == \"Sure?\"\n";
    run_fixture(&source, &format!("{test}{step}"))
}

#[test]
fn a_style_for_one_platform_lets_the_test_run() {
    for condition in ["web", "!web"] {
        let outcome = run_conditional(condition, "");
        let rows = failures(&outcome);
        assert!(
            outcome.findings.is_empty() && rows.len() == 1 && rows[0].1.is_empty(),
            "{condition}: {:?} {rows:?}",
            outcome.findings
        );
    }
}

#[test]
fn a_layout_that_a_state_changes_runs_and_is_named_by_a_step_that_measures_it() {
    let outcome = run_conditional("open", "");
    assert_eq!(outcome.text, "1 tests, 0 failed", "{:?}", outcome.findings);
    let outcome = run_conditional("open", "  expect layout \"ask\" height == 1\n");
    let said = outcome.result["tests"][0]["unknown"].to_string();
    assert!(said.contains("`display` (app.contract:4)"), "{said}");
}
