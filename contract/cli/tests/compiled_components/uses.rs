//! A component called often is checked and lowered once. The number of its calls changes
//! neither what the page is told nor what it draws.

use super::{
    accepted, assert_both_refused, boot, compare, compile_both_source, explore, find_by_test_id,
    pressable_views, Event,
};
use exact_kernel_style::PropId;
use std::path::PathBuf;

/// From eight calls on, the type pass leaves a plain component unexpanded.
const USES: [usize; 4] = [1, 7, 8, 60];

/// A page with a call of `Card` for each of `args`.
fn page(args: &[&str], props: &str, body: &str) -> String {
    let mut src = String::from("component App:\n  view:\n    column:\n      text \"page\"\n");
    for args in args {
        src += &format!("      Card({args})\n");
    }
    src += &format!("component Card({props}):\n  state n = 0\n  action tap:\n    n = n + 1\n");
    src += "  view:\n    column:\n";
    for line in body.lines() {
        src += &format!("      {line}\n");
    }
    src
}

struct App(PathBuf);

impl App {
    fn new(name: &str) -> App {
        let dir =
            std::env::temp_dir().join(format!("exact-contract-{name}-{}", std::process::id()));
        std::fs::create_dir_all(dir.join("assets")).unwrap();
        std::fs::write(dir.join("assets/broken.svg"), "<svg><path").unwrap();
        App(dir.canonicalize().unwrap())
    }

    /// The ids of a page's refusals and warnings, each once.
    fn told(&self, src: &str) -> Vec<String> {
        let path = self.0.join("app.contract");
        std::fs::write(&path, src).unwrap();
        let (result, warned) = contract::compile_path_all_with_warnings(&path, false);
        let refused = result.err().unwrap_or_default();
        let mut ids: Vec<_> = refused.into_iter().chain(warned).map(|e| e.id).collect();
        ids.sort_unstable();
        ids.dedup();
        ids
    }
}

impl Drop for App {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

#[test]
fn a_page_is_told_the_same_however_often_it_calls_a_component() {
    let app = App::new("uses");
    for (id, body) in [
        ("lower-asset-path", r#"image "missing.png" alt="x""#),
        ("lower-image-svg", r#"image "assets/broken.svg" alt="x""#),
        ("lower-press-not-control", "column press=tap\n  text label"),
        (
            "lower-control-image-unnamed",
            "button appearance=\"none\" press=tap\n  text \" \"\n  image \"symbol:add\"",
        ),
        (
            "lower-attr-value",
            "button appearance=\"none\" press=tap interestfor=\"tip\"\n  text label",
        ),
        (
            "lower-nested-button",
            "button appearance=\"none\" press=tap\n  text label\n  button appearance=\"none\" press=tap\n    text \"b\"",
        ),
        ("lower-symbol-alias", r#"image "symbol:gear" alt="x""#),
        ("lower-image-source", r#"image "logo" alt="x""#),
        ("lower-flex-on-block", "view gap=8\n  text label\n  text \"b\""),
        ("lower-width-padding", "column width=\"100%\" padding=8\n  text label"),
        ("lower-text-px-width", "text \"a sentence of some words\" width=40"),
        ("lower-colour-one-scheme", r#"text label color="black""#),
        ("lower-count-plural", "text `${n} items`"),
    ] {
        for uses in USES {
            let once = page(&vec![r#"label="a""#; uses], "label: string", body);
            // The type pass leaves a component that draws its fill twice unexpanded at any count.
            let twice = once.replace(r#"(label="a")"#, "(label=\"a\"):\n        text \"fill\"")
                + "      children\n      children\n";
            let twice = twice.replace("  state n = 0", "  slot\n  state n = 0");
            for src in [once, twice] {
                let told = app.told(&src);
                assert!(told.iter().any(|t| t == id), "{id}: {told:?}\n{src}");
            }
        }
    }
}

/// A warning about a box and what stands around it, at the same places for one call and for many.
#[test]
fn a_body_and_its_fill_are_read_where_they_stand() {
    #[derive(Clone, Copy)]
    enum At {
        /// Each fill, once.
        Fill,
        /// This line of `Card`.
        Body(u32),
        Nowhere,
    }
    use At::*;
    const TEXT: &str = "text \"some long words\"";
    const NARROW: &str = "text \"some long words\" width=40";
    const GROWS: &str = "text \"some long words\" width=40 flex-grow=1";
    const WIDE: &str = "column width=\"100%\" padding=8";
    const BUTTON: &str = "button \"in\" press=go";
    const BARE: &str = "button appearance=\"none\" press=tap";
    let app = App::new("fills");
    let [text, width, button] = [
        "lower-text-px-width",
        "lower-width-padding",
        "lower-nested-button",
    ];
    for (id, around, body, fill, at) in [
        // The body bounds the text of the fill, or the fill its own.
        (text, "column", "column width=40\n  children", TEXT, Body(7)),
        (
            text,
            "column",
            "column width=40\n  column\n    children",
            TEXT,
            Body(7),
        ),
        (
            text,
            "column",
            "column width=40\n  Inner():\n    children",
            TEXT,
            Body(7),
        ),
        (
            text,
            "column",
            "column\n  Inner():\n    children",
            NARROW,
            Fill,
        ),
        (text, "column", "column width=40\n  children", WIDE, Nowhere),
        (
            text,
            "column",
            "column font-size=16\n  children",
            NARROW,
            Nowhere,
        ),
        (
            text,
            "column font-size=16",
            "column\n  children",
            NARROW,
            Nowhere,
        ),
        // A row can widen its items.
        (text, "column", "column\n  children", GROWS, Fill),
        (text, "row", "column\n  children", GROWS, Fill),
        (text, "column", "row\n  children", GROWS, Nowhere),
        (
            text,
            "column",
            "row width=40 flex-grow=1\n  children",
            TEXT,
            Body(7),
        ),
        (
            text,
            "row",
            "row width=40 flex-grow=1\n  children",
            TEXT,
            Nowhere,
        ),
        (width, "column", "column\n  children", WIDE, Fill),
        (width, "row", "column\n  children", WIDE, Fill),
        (width, "column", "row\n  children", WIDE, Nowhere),
        (
            width,
            "column",
            "row\n  children\n  Inner():\n    children",
            WIDE,
            Fill,
        ),
        (
            width,
            "column",
            "column width=\"100%\" padding=8\n  children",
            TEXT,
            Body(7),
        ),
        (
            width,
            "row",
            "column width=\"100%\" padding=8\n  children",
            TEXT,
            Nowhere,
        ),
        (
            button,
            "column",
            &format!("{BARE}\n  text \"out\"\n  children"),
            BUTTON,
            Fill,
        ),
        (
            button,
            "column",
            &format!("{BARE}\n  text \"out\"\n  Inner():\n    children"),
            BUTTON,
            Fill,
        ),
        // One finding for each outer button: the first button in it.
        (
            button,
            "column",
            &format!("{BARE}\n  button \"first\" press=tap\n  children"),
            BUTTON,
            Body(8),
        ),
        (
            button,
            "column",
            &format!("column\n  {BARE}\n    text \"out\"\n  children"),
            BUTTON,
            Nowhere,
        ),
        (
            button,
            "column",
            &format!("{BARE}\n  text \"out\"\n  children"),
            TEXT,
            Nowhere,
        ),
    ] {
        for uses in USES {
            let mut src = format!("component App:\n  state n = 0\n  action go:\n    n = n + 1\n  view:\n    {around}:\n");
            src += &format!("      Card():\n        {fill}\n").repeat(uses);
            let above = src.lines().count() as u32;
            src += "component Card():\n  slot\n  state n = 0\n  action tap:\n    n = n + 1\n";
            src += "  view:\n";
            src += &body
                .lines()
                .map(|line| format!("    {line}\n"))
                .collect::<String>();
            src += "component Inner():\n  slot\n  view:\n    column:\n      children\n";
            let path = app.0.join("app.contract");
            std::fs::write(&path, &src).unwrap();
            let (result, warned) = contract::compile_path_all_with_warnings(&path, false);
            result.unwrap_or_else(|e| panic!("{e:?}\n{src}"));
            let lines: Vec<_> = (warned.iter().filter(|w| w.id == id))
                .map(|w| w.span.line)
                .collect();
            let expected: Vec<_> = match at {
                Fill => (0..uses as u32).map(|i| 8 + 2 * i).collect(),
                Body(line) => vec![above + line],
                Nowhere => Vec::new(),
            };
            // One compile says at most twenty warnings.
            let shown = expected.len().min(20);
            assert_eq!(lines, expected[..shown], "{id}, {uses} calls\n{src}");
        }
    }
}

/// The text of a control can come from an input, from the children, or from a component in it.
#[test]
fn a_call_that_leaves_a_control_unnamed_is_refused_among_many() {
    let words = "component Words(label: string):\n  view:\n    text label\n";
    let press = "component Press(label: string):
  state n = 0
  derive shown = `${label}`
  action tap:
    n = n + 1
  view:
    column:
      button appearance=\"none\" press=tap:
        text shown
";
    let slot = "component Go():
  slot
  view:
    link href=\"/\":
      text \" \"
      children
";
    // A prop with a default keeps `Own` expanded, so its children stand around calls of `Go`.
    let own = "component Own(wide: bool = true):
  slot
  view:
    column:
      children
      Go():
        text \"own\"
";
    let one_of = press.replace("label: string", "label: enum<\"a\", \" \">");
    // An expanded call binds a derive that is read twice.
    let twice = press.replace(
        "  derive shown = `${label}`",
        "  derive part = `${label}`\n  derive shown = `${part}${part}`",
    );
    let view_let = press
        .replace(
            "  view:\n    column:",
            "  view:\n    let seen = shown\n    column:",
        )
        .replace("text shown", "text seen");
    let link = "component Tab(label: string):\n  view:\n    link href=\"/\":\n      column:\n        Words(label=label)\n";
    let hand = "component Hand(label: string):\n  view:\n    column:\n      Press(label=label)\n";
    for (call, components) in [
        ("Press(label=\"{}\")", press.to_owned()),
        ("Press(label=\"{}\")", one_of),
        ("Press(label=\"{}\")", twice),
        ("Press(label=\"{}\")", view_let),
        ("Hand(label=\"{}\")", hand.to_owned() + press),
        ("Go():\n        text \"{}\"", slot.to_owned()),
        ("Tab(label=\"{}\")", link.to_owned() + words),
        (
            "link href=\"/\":\n        column:\n          Words(label=\"{}\")",
            words.to_owned(),
        ),
        (
            "Own():\n        text \" \"\n      Go():\n        text \"{}\"",
            slot.to_owned() + own,
        ),
    ] {
        for uses in USES {
            let page = |unnamed: Option<usize>| {
                let label = |i| if unnamed == Some(i) { " " } else { "a" };
                let calls = (0..uses).map(|i| format!("      {}\n", call.replace("{}", label(i))));
                "component App:\n  view:\n    column:\n      text \"page\"\n".to_owned()
                    + &calls.collect::<String>()
                    + &components
            };
            accepted(&page(None));
            for unnamed in [0, uses - 1] {
                let both = compile_both_source(&page(Some(unnamed))).unwrap();
                assert_both_refused(both, "lower-control-unnamed");
            }
        }
    }
}

#[test]
fn children_that_a_component_does_not_draw_are_dropped() {
    let below = "component Hand():
  slot
  view:
    column:
      Go():
        link href=\"/\":
          text \"\"
      children
component Go():
  slot
  view:
    text \"go\"
component Need():
  inject:
    tok: string
  view:
    text tok
";
    for uses in USES {
        // `Need` could not take this number.
        let mut src =
            String::from("component App:\n  provide:\n    tok = 3\n  view:\n    column:\n");
        src += &"      Hand():\n        Go():\n          link href=\"/\":\n            text \"\"\n          Need()\n"
            .repeat(uses);
        src += below;
        let label = format!("{uses} calls");
        accepted(&src);
        compare(&label, compile_both_source(&src).unwrap(), &[]).unwrap();
    }
}

/// A button is the platform's own or a bare box by its content, which a call can change.
/// Only a component with calls that draw it apart is expanded.
#[test]
fn a_button_keeps_the_look_that_its_call_gives_it() {
    let two = "button press=tap\n  text label\n  text rest";
    let boxed = "button press=tap\n  text label\n  if big:\n    view:\n      text rest";
    let arm = "button press=tap\n  text label\n  if big:\n    text rest";
    let handed = "Row(label=label, rest=rest)";
    let below = "component Row(label: string, rest: string):\n  state n = 0\n  action tap:\n    n = n + 1\n  view:\n    button press=tap:\n      text label\n      text rest\n";
    let plain = "component Plain(label: string):\n  view:\n    column:\n      text label\n      text \"plain\"\n      text \"text\"\n";
    let props = "label: string = \"a\", rest: string = \"b\", big: bool = true";
    for (body, more, odd, shared) in [
        (two, "", r#"rest="""#, 1),
        (handed, below, r#"rest="""#, 1),
        (boxed, "", "big=false", 1),
        (arm, "", "big=false", 2),
    ] {
        let usual = r#"label="a""#;
        for uses in USES {
            let mut mixed = vec![usual; uses];
            mixed[uses / 2] = odd;
            for args in [vec![odd; uses], vec![usual; uses], mixed] {
                let src = page(&args, props, body) + more;
                let label = format!("{uses} calls\n{src}");
                compare(&label, compile_both_source(&src).unwrap(), &[]).unwrap();
            }
        }
        let src = page(&[usual, odd, usual, odd], props, body) + more + plain;
        let beside = "      Plain(label=\"p\")\n      Plain(label=\"q\")\n";
        let (plan, _) =
            accepted(&src.replacen("      Card", &(beside.to_owned() + "      Card"), 1));
        assert_eq!(plan.component_defs.len(), shared, "{body}");
    }
}

/// Expanded, the state is initialized at the root, where the `let` is not in scope.
#[test]
fn a_state_starts_from_a_let_around_its_call() {
    for uses in USES {
        let mut src = String::from("component App:\n  state count = 2\n  view:\n    let more = count + 1\n    let seed = more * 10\n    column:\n");
        src += &"      Box(start=seed)\n".repeat(uses);
        src += "component Box(start: number):\n  state n = start\n  action add:\n    n = n + start\n  view:\n    column:\n      button press=add appearance=\"none\":\n        text `${n}` testId=\"n\"\n";
        let (plan, inline) = accepted(&src);
        let mut runner = boot(plan.redecode().unwrap()).unwrap();
        let button = pressable_views(&runner)[0];
        runner.dispatch(button, Event::Press).unwrap();
        let view = find_by_test_id(&runner, "n").unwrap();
        let node = runner.kernel().node(view).unwrap();
        assert_eq!(node.props.str(PropId::Text), Some("60"), "{uses} calls");
        explore("a state from a let", plan, inline).unwrap();
        // The state keeps its written type, which `size` asks for.
        let list = src
            .replace("let seed = more * 10", "let seed = [more, more]")
            .replace("start: number", "start: number[5]")
            .replace("state n = start", "state n: number[5] = start")
            .replace("n = n + start", "n = []")
            .replace("`${n}`", "`${size(n)}`");
        let list = "fn size(xs: number[5]) -> number = xs.length\n".to_owned() + &list;
        accepted(&list);
        // A row of its own name does not start from the `let`, and `base` keeps that `let`.
        let rows = src
            .replace("let more = count + 1", "let row = count + 97")
            .replace("let seed = more * 10", "let base = row + 1")
            .replace(
                "    column:\n      Box",
                "    column:\n      for row in [1] key=row:\n        Box",
            )
            .replace("\n      Box(start=seed)", "\n        Box(start=seed)")
            .replace("start=seed", "start=base * 10 + row");
        let (plan, _) = accepted(&rows);
        let runner = boot(plan.redecode().unwrap()).unwrap();
        let view = find_by_test_id(&runner, "n").unwrap();
        let node = runner.kernel().node(view).unwrap();
        assert_eq!(node.props.str(PropId::Text), Some("1001"), "{uses} calls");
    }
}

/// The page and the component each stay within the limit of 256 nested elements. The body that
/// the type pass would show at a call does not.
#[test]
fn a_call_too_deep_to_expand_stays_a_call() {
    let nest = |count: usize, inner: &str| {
        let views = (0..count).map(|i| " ".repeat(4 + 2 * i) + "view:\n");
        let pad = " ".repeat(4 + 2 * count);
        let inner = inner.lines().map(|line| format!("{pad}{line}\n"));
        views.chain(inner).collect::<String>()
    };
    for (slot, call, inner) in [
        ("", "Card()\n", "text \"a\""),
        ("  slot\n", "Card():\n  text \"in\"\n", "children"),
    ] {
        let page = nest(150, &call.repeat(8));
        let body = nest(110, inner);
        let src = format!("component App:\n  view:\n{page}component Card:\n{slot}  view:\n{body}");
        let plan = contract::compile(&src).unwrap();
        assert_eq!(plan.component_uses.len(), 8);
    }
}

/// A title names its control if the page or the calls of its components put the two in one
/// list, however often the components are called. The controls of a page get their names in
/// order, and a component whose own body holds both stays shared.
#[test]
fn a_title_names_its_control_through_calls() {
    let title = "component Title(id: string, label: string):\n  view:\n    text label id=id\n";
    let row = "component Row(id: string, label: string):\n  view:\n    row:\n      text label id=`t-${id}`\n      input aria-labelledby=`t-${id}` testId=\"control\"\n";
    let nested = "component Row(id: string, label: string):\n  view:\n    row:\n      Title(id=id, label=label)\n      input aria-labelledby=id testId=\"control\"\n";
    let card = "component Card:\n  slot\n  view:\n    row padding=4:\n      children\n";
    let field =
        "component Field(by: string):\n  view:\n    input aria-labelledby=by testId=\"control\"\n";
    let input = "input aria-labelledby=\"a\" testId=\"control\"";
    for (calls, more, body, shared) in [
        (
            format!("Title(id=\"a\", label=\"A\")\n{input}"),
            "Title(id=\"x\", label=\"X\")",
            title.to_owned(),
            0,
        ),
        (
            format!("Card():\n  Title(id=\"a\", label=\"A\")\n{input}"),
            "Card():\n  Title(id=\"x\", label=\"X\")",
            title.to_owned() + card,
            0,
        ),
        (
            format!(
                "Card():\n  Title(id=\"x\", label=\"X\")\nCard():\n  Title(id=\"a\", label=\"A\")\n{input}"
            ),
            "Title(id=\"x\", label=\"X\")",
            title.to_owned() + card,
            0,
        ),
        (
            format!("text \"A\" id=\"a\"\nCard():\n  {input}"),
            "Card():\n  text \"X\"",
            card.to_owned(),
            0,
        ),
        (
            format!("Card():\n  text \"A\" id=\"a\"\n  {input}"),
            "Card():\n  text \"X\"",
            card.to_owned(),
            1,
        ),
        (
            "text \"A\" id=\"a\"\nField(by=\"a\")".to_owned(),
            "Field(by=\"a\")",
            field.to_owned(),
            0,
        ),
        (
            "Row(id=\"a\", label=\"A\")".to_owned(),
            "Row(id=\"x\", label=\"X\")",
            row.to_owned(),
            1,
        ),
        (
            "Row(id=\"a\", label=\"A\")".to_owned(),
            "Row(id=\"x\", label=\"X\")",
            title.to_owned() + nested,
            1,
        ),
    ] {
        for uses in USES {
            let mut src = String::from("component App:\n  view:\n    column:\n");
            for (i, line) in std::iter::once(calls.as_str())
                .chain(std::iter::repeat_n(more, uses - 1))
                .flat_map(str::lines)
                .enumerate()
            {
                // An ID names one element of the page.
                let line = line.replace("\"x\"", &format!("\"x{i}\""));
                src += &format!("      {line}\n");
            }
            src += &body;
            let label = format!("{uses} calls\n{src}");
            let (plan, _) = accepted(&src);
            let sharing = if uses == 1 { 0 } else { shared };
            assert_eq!(plan.component_defs.len(), sharing, "{label}");
            compare(&label, compile_both_source(&src).unwrap(), &[]).unwrap();
            let runner = boot(plan).unwrap();
            let control = find_by_test_id(&runner, "control").unwrap();
            let node = runner.kernel().node(control).unwrap();
            assert_eq!(
                node.props.str(PropId::AccessibilityLabel),
                Some("A"),
                "{label}"
            );
        }
    }
}
