//! The look of a `button` without an `appearance`, by what it can show and where it is called.

use super::{accepted, boot, snap_tree, NodeSnap};

/// Eight calls that the type pass leaves unexpanded, on the page of every other case.
const PLAIN: &str = r#"component Plain(label: string):
  view:
    column:
      text label
      text "plain"
      text "text"
"#;

/// Whether each innermost button is the platform's own.
fn native(nodes: &[NodeSnap], out: &mut Vec<bool>) {
    for node in nodes {
        let before = out.len();
        native(&node.children, out);
        if before == out.len() && node.events.contains(&exact_plan::EventKind::Press) {
            out.push(node.kind == "Control");
        }
    }
}

/// Compiles a page that calls `Card` once, twice and eight times in `around`, alone and beside a
/// shared component, and expects one look in each call, shared and expanded.
#[track_caller]
fn looks(name: &str, around: &str, components: &str, expected: bool) {
    for uses in [1, 2, 8] {
        for beside in [0, 8] {
            let depth = around
                .lines()
                .last()
                .map_or(4, |l| l.len() - l.trim_start().len());
            let pad = " ".repeat(depth + 2);
            let mut src = String::from("component App:\n  view:\n    column:\n");
            src += &"      Plain(label=\"p\")\n".repeat(beside);
            src += around;
            for i in 0..uses {
                src += &format!("{pad}Card(label=\"c{i}\", kind=\"a\", big=false)\n");
            }
            src += PLAIN;
            src += components;
            let (shared, inline) = accepted(&src);
            assert!(beside == 0 || !shared.component_defs.is_empty(), "{name}");
            for (how, plan) in [("shared", shared), ("expanded", inline)] {
                let mut found = Vec::new();
                native(&snap_tree(&boot(plan).unwrap()), &mut found);
                let label = format!("{name}: {uses} calls beside {beside}, {how}\n{src}");
                assert_eq!(found, vec![expected; uses], "{label}");
            }
        }
    }
}

fn card(face: &str) -> String {
    let mut out = String::from(
        r#"component Card(label: string, kind: enum<"a", "b">, big: bool):
  state n = 0
  action tap:
    n = n + 1
  view:
    column:
      button press=tap:
"#,
    );
    for line in face.lines() {
        out += &format!("        {line}\n");
    }
    out
}

#[test]
fn a_button_is_native_when_each_alternative_is_a_face() {
    let custom = "\n    view:\n      text \"B\"";
    let text = "\n    text \"B\"";
    let arms = |b| format!("match kind:\n  case \"a\":\n    text \"A\"\n  case \"b\":{b}");
    let two = |b| format!("text label\nmatch kind:\n  case \"a\":\n    empty\n  case \"b\":{b}");
    for (name, face, expected) in [
        ("enum", arms(text), true),
        ("enum, one arm custom", arms(custom), false),
        ("enum, one arm empty", arms("\n    empty"), false),
        ("title and enum", two(text), true),
        ("title and custom arm", two(custom), false),
        (
            "let",
            "let caption = `${label}!`\ntext caption".into(),
            true,
        ),
        (
            "let and custom",
            "text label\nlet caption = `${label}!`\nview:\n  text caption".into(),
            false,
        ),
        (
            "with style",
            "with style(color=\"red\"):\n  text label".into(),
            true,
        ),
        (
            "with style, no button's row",
            "with style(font-family=\"serif\"):\n  text label".into(),
            false,
        ),
        (
            "with style and custom",
            "text label\nwith style(color=\"red\"):\n  view:\n    text label".into(),
            false,
        ),
    ] {
        looks(name, "", &card(&face), expected);
    }
}

#[test]
fn an_arm_that_a_call_excludes_has_no_say_in_a_button() {
    let custom = "view:\n    text label";
    for (name, face, expected) in [
        ("else", format!("if big:\n  {custom}\nelse:\n  text label"), true),
        ("then", format!("if !big:\n  text label\nelse:\n  {custom}"), true),
        ("enum value", format!("if kind == \"b\":\n  {custom}\nelse:\n  text label"), true),
        ("beside a title", format!("text label\nif big:\n  {custom}"), true),
        ("taken arm custom", format!("if big:\n  text label\nelse:\n  {custom}"), false),
        ("live condition", format!("if n > 0:\n  {custom}\nelse:\n  text label"), false),
        ("excluded progress", "if big:\n  progress value=0.5\nelse:\n  text label".into(), true),
        ("excluded spinner", "if big:\n  progress\nelse:\n  text label".into(), true),
        ("written constant", "if false:\n  view:\n    progress value=0.5\nelse:\n  text label".into(), true),
        ("live progress", "if n > 0:\n  progress value=0.5\nelse:\n  text label".into(), false),
        ("shrinking title", "if big:\n  text label white-space=\"nowrap\" text-fit=\"shrink 90%\"\nelse:\n  text label".into(), true),
    ] {
        looks(name, "", &card(&face), expected);
    }
}

#[test]
fn a_button_in_a_call_reads_the_button_or_canvas_around_the_call() {
    let title = card("text label");
    let through = title.replace("component Card", "component Inner")
        + r#"component Card(label: string, kind: enum<"a", "b">, big: bool):
  view:
    row:
      Inner(label=label, kind=kind, big=big)
"#;
    let own = through.replace("    row:\n", "    button appearance=\"none\":\n");
    for (name, around, components, expected) in [
        ("page", "      row:\n", &title, true),
        (
            "button",
            "      button appearance=\"none\":\n",
            &title,
            false,
        ),
        (
            "box in a button",
            "      button appearance=\"none\":\n        column:\n",
            &title,
            false,
        ),
        (
            "canvas",
            "      canvas surface=glass() width=300 height=300:\n        column:\n",
            &title,
            false,
        ),
        (
            "through a call",
            "      button appearance=\"none\":\n",
            &through,
            false,
        ),
        ("through a call on the page", "      row:\n", &through, true),
        ("button in the caller", "      row:\n", &own, false),
    ] {
        looks(name, around, components, expected);
    }
}

/// The children of a shared call are lowered where the call is written, not where they are drawn.
#[test]
fn a_button_among_children_reads_the_button_that_the_callee_draws_around_them() {
    let title = card("text label");
    let chip = "component Chip:\n  slot\n  view:\n    button appearance=\"none\" aria-label=\"chip\":\n      children\n";
    let outer = chip
        .replace("Chip:", "Outer:")
        .replace("button appearance=\"none\" aria-label=\"chip\"", "Chip()");
    let plain = chip.replace("button appearance=\"none\" aria-label=\"chip\"", "row");
    let direct = "button press=go:\n          text \"direct\"";
    let call = "Card(label=\"x\", kind=\"a\", big=false)";
    for (name, callee, components, expected) in [
        ("boxes its children", "Chip", chip.to_owned(), false),
        ("hands them on", "Outer", outer + chip, false),
        ("draws them in a row", "Chip", plain, true),
    ] {
        for child in [direct, call] {
            for uses in [1, 2, 8] {
                let calls = format!("      {callee}():\n        {child}\n").repeat(uses);
                let src = format!("component App:\n  state n = 0\n  action go:\n    n = n + 1\n  view:\n    column:\n{calls}{components}{title}");
                let (shared, inline) = accepted(&src);
                for plan in [shared, inline] {
                    let mut found = Vec::new();
                    native(&snap_tree(&boot(plan).unwrap()), &mut found);
                    assert_eq!(found, vec![expected; uses], "{name}: {uses} calls\n{src}");
                }
            }
        }
    }
}

#[test]
fn a_style_in_a_button_needs_a_caption_and_counts_as_its_style() {
    let src = r#"component App:
  state n = 0
  action add:
    n = n + 1
  view:
    column:
      button press=add aria-label="Add":
        image "symbol:add"
      button press=add aria-label="Add":
        with style(color="red"):
          image "symbol:add"
      button press=add:
        with style(color="red"):
          text "Add"
"#;
    let (plan, map) = contract::compile_path_source_mapped("app.contract".as_ref(), src).unwrap();
    let mut found = Vec::new();
    native(&snap_tree(&boot(plan).unwrap()), &mut found);
    let migrations: Vec<_> = map
        .button_migrations()
        .iter()
        .map(|(_, span)| span.line)
        .collect();
    assert_eq!((found, migrations), (vec![true, false, true], vec![12]));
}

#[test]
fn a_button_that_never_wraps_the_children_preserves_sharing() {
    let calls = "      Chip():\n        button \"Add\" press=add\n".repeat(8);
    let src = format!(
        r#"component App:
  state n = 0
  action add:
    n = n + 1
  view:
    column:
{calls}component Chip:
  slot
  view:
    column:
      if false:
        button appearance="none" aria-label="chip":
          children
      else:
        children
"#
    );
    let (shared, _) = accepted(&src);
    assert_eq!(shared.component_uses.len(), 8);
    let mut found = Vec::new();
    native(&snap_tree(&boot(shared).unwrap()), &mut found);
    assert_eq!(found, [true; 8]);
}

#[test]
fn expanding_eight_buttons_does_not_copy_the_excluded_arms() {
    let mut src = String::from("component App:\n  view:\n    column:\n");
    src += &"      Card(label=\"Add\", kind=\"a\", big=false)\n".repeat(8);
    src += &card(
        r#"if !big:
  text label
else:
  view:
    text "large"
if kind == "b":
  view:
    text "other""#,
    );
    let (shared, inline) = accepted(&src);
    for plan in [shared, inline] {
        assert!(plan.strings.iter().any(|s| s == "Add"));
        assert!(!plan.strings.iter().any(|s| s == "large" || s == "other"));
    }
}

#[test]
fn a_call_beside_a_shared_body_checks_both_arms_and_emits_only_one() {
    let calls = "      Plain(label=\"p\")\n".repeat(8);
    let source = format!(
        r#"component App:
  view:
    column:
{calls}      Card(big=false)
{PLAIN}
component Card(big: bool):
  view:
    column:
      if big:
        button testId="gone":
          text "large"
      else:
        text "small"
"#
    );
    let (shared, _) = accepted(&source);
    assert!(!shared.component_defs.is_empty());
    assert!(shared.strings.iter().any(|s| s == "small"));
    assert!(!shared.strings.iter().any(|s| s == "gone" || s == "large"));

    let invalid = source.replace("text \"large\"", "text \"large\" \"extra\"");
    super::assert_both_refused(
        super::compile_both_source(&invalid).unwrap(),
        "lower-positional",
    );
}

/// A source map needs the full check before the pruned lowering. Publishing without
/// a map must give the same plan and the same diagnostics for the excluded arm.
#[test]
fn excluded_arms_agree_with_mapped_lowering() {
    let calls = "      Plain(label=\"p\")\n".repeat(8);
    for parents in [
        "column",
        "column a11y-merge=true",
        "svg width=32 height=32",
        "p",
        "list listStyle=\"inset-grouped\"/section",
        "list listStyle=\"inset-grouped\"/section/row",
        "list listStyle=\"inset-grouped\"/section/header",
        "column navigationKey=\"home\"/header",
        "column navigationKey=\"home\"",
    ] {
        let mut source = format!(
            r#"data greeting: string = "hello"
component App:
  view:
    main navigationKey="home":
{calls}      Card(big=false)
      text greeting
{PLAIN}
component Card(big: bool):
  view:
"#
        );
        let mut indent = "    ".to_owned();
        for tag in parents.split('/') {
            source.push_str(&format!("{indent}{tag}:\n"));
            indent.push_str("  ");
        }
        source.push_str(&format!(
            "{indent}if big:\n{indent}  text `discardedWord ${{greeting}}`\n{indent}else:\n{indent}  text \"small\"\n"
        ));
        let compile = |src: &str, mapped| {
            contract::compile_path_source_all("probe.contract".as_ref(), src, mapped)
                .map(|(plan, _)| plan)
        };
        let expected = compile(&source, true).unwrap();
        let plan = compile(&source, false).unwrap();
        assert!(!plan.component_defs.is_empty(), "{parents}");
        assert!(plan.encode() == expected.encode(), "{parents}");
        assert!(
            !plan.strings.iter().any(|s| s.contains("discardedWord")),
            "{parents}"
        );
        if matches!(parents, "column" | "column navigationKey=\"home\"/header") {
            let invalid = source.replace("greeting}`", "greeting}` \"extra\"");
            let errors = compile(&invalid, false).err().unwrap();
            assert_eq!(errors[0].id, "lower-positional");
            assert_eq!(errors, compile(&invalid, true).err().unwrap());
        }
    }
}
