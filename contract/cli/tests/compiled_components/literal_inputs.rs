use crate::compiled_components::{
    boot, compare, compile_both_source, find_by_test_id, snap_tree, NodeSnap, Outcome, Plan, PropId,
};

#[test]
fn prop_fed_literal_attributes_match_inline() {
    for (name, ty, value, body, refusal) in [
        (
            "aria-hidden",
            "string",
            r#""false""#,
            "text id testId=id aria-hidden=value",
            None,
        ),
        (
            "aria-pressed",
            "string",
            r#""mixd""#,
            "text id testId=id aria-pressed=value",
            Some("lower-attr-value"),
        ),
        (
            "hover",
            "number",
            "0.5",
            "text id testId=id\n      :hover\n        opacity=value",
            None,
        ),
        (
            "loading",
            "string",
            r#""lazy""#,
            "column\n      image \"/sample.png\" loading=value testId=id",
            None,
        ),
        (
            "intersect-margin",
            "string",
            r#""20px""#,
            "text id testId=id intersect-margin=value",
            None,
        ),
        (
            "glassGroup",
            "number",
            "4",
            "column glassGroup=value testId=id",
            None,
        ),
        (
            "negative glassGroup",
            "number",
            "-2",
            "column glassGroup=value testId=id",
            Some("lower-attr-value"),
        ),
        (
            "image src",
            "string",
            r#""symbol:gear""#,
            "column\n      image value testId=id",
            None,
        ),
        (
            "backgroundMaterial",
            "string",
            r#""nope""#,
            "column testId=id backgroundMaterial=value",
            Some("lower-attr-value"),
        ),
        (
            "markup",
            "string",
            r#""nope""#,
            "text id testId=id markup=value",
            Some("lower-attr-value"),
        ),
    ] {
        let source = format!("component App\n  view\n    column\n      Badge(id=\"a\", value={value})\n      Badge(id=\"b\", value={value})\ncomponent Badge\n  props\n    id: string\n    value: {ty}\n  view\n    {body}\n");
        let pair = compile_both_source(&source).unwrap();
        match (&pair.0, &pair.1, refusal) {
            (Outcome::Accepted(compiled), Outcome::Accepted(_), None) => {
                assert!(compiled.component_uses.is_empty(), "{name}");
                if name == "image src" {
                    let runner = boot(compiled.redecode().unwrap()).unwrap();
                    for id in ["a", "b"] {
                        let node = runner
                            .kernel()
                            .node(find_by_test_id(&runner, id).unwrap())
                            .unwrap();
                        assert_eq!(node.props.str(PropId::ImageSource), Some("symbol:settings"));
                    }
                }
            }
            (Outcome::Refused(a), Outcome::Refused(b), Some(id)) => {
                assert_eq!((a.as_str(), b.as_str()), (id, id), "{name}");
            }
            _ => panic!("{name} has unexpected admission"),
        }
        compare(name, pair, &[]).unwrap();
    }
}

#[test]
fn shared_admission_checks_constant_derives() {
    for (row, value) in [
        ("margin-top", "nope"),
        ("color", "not-a-color"),
        ("aria-pressed", "mixd"),
    ] {
        let source = format!(
            "component App\n  view\n    column\n      Badge()\n      Badge()\n\
             component Badge\n  derive styled = {value:?}\n  view\n    text \"Badge\" {row}=styled\n"
        );
        assert!(
            matches!(
                compile_both_source(&source).unwrap(),
                (Outcome::Refused(a), Outcome::Refused(b)) if a == "lower-attr-value" && a == b
            ),
            "{row}"
        );
    }
}

/// A call with a key cannot expand. If the checks above cost it its frame, the page compiles
/// again without them. A style around the call, or around `children` in the component, still
/// reaches the text inside.
#[test]
fn a_call_with_a_key_keeps_its_frame_where_others_expand() {
    let slot = "component Frame:\n  slot\n  view:\n    column:\n      children\n";
    for (call, card) in [
        (
            "Card() key=1",
            "component Card:\n  view:\n    column height=90:\n      Rows()\ncomponent Rows:\n  view:\n    scroll:\n      text \"long\"\n",
        ),
        (
            "Card(tone=\"red\") key=1",
            "component Card(tone: string):\n  view:\n    column:\n      with style(color=tone):\n        text \"a\"\n",
        ),
        (
            "Card() key=1",
            "style Native:\n  appearance=\"auto\"\ncomponent Card:\n  view:\n    column:\n      button \"b\" class=Native\n",
        ),
        (
            "Card() key=1",
            "component Card:\n  view:\n    column:\n      Label(size=-1)\ncomponent Label(size: number):\n  state n = 0\n  view:\n    column:\n      if size > 0:\n        with style(font-size=size):\n          text `${n}`\n      else:\n        text `${n}`\n",
        ),
        (
            "Card(size=-1) key=1",
            "component Card(size: number):\n  view:\n    column:\n      if size > 0:\n        Label(size=size)\ncomponent Label(size: number):\n  view:\n    text \"a\" font-size=size\n",
        ),
        (
            "Frame() key=1:\n        Badge(tone=\"red\")",
            "component Badge(tone: string):\n  state n = 0\n  view:\n    column:\n      with style(color=tone):\n        text `${n}`\n",
        ),
        (
            "Card() key=1:\n        text \"in\"",
            "component Card:\n  slot\n  view:\n    column:\n      with style(color=\"red\"):\n        children\n",
        ),
        (
            "Card() key=1:\n        text \"in\"",
            "component Card:\n  slot\n  state on = true\n  derive ink = \"red\"\n  view:\n    column:\n      if on:\n        with style(color=\"red\"):\n          children\n      else:\n        with style(color=ink):\n          children\n",
        ),
        (
            "Card():\n        text \"in\"\n      Card():\n        text \"on\"",
            "component Card:\n  slot\n  view:\n    column:\n      with style(color=\"red\"):\n        Frame() key=1:\n          children\n",
        ),
        (
            "with style(color=\"red\"):\n        Card():\n          text \"in\"\n        Card():\n          text \"on\"",
            "component Card:\n  slot\n  view:\n    column:\n      Frame() key=1:\n        children\n",
        ),
        (
            "Wrap()",
            "component Wrap:\n  view:\n    column:\n      Card()\n      Card()\n      Card()\n      Card()\n      Card()\n      Card()\n      Card()\n      Card() key=1\ncomponent Card:\n  view:\n    column height=90:\n      Rows()\ncomponent Rows:\n  view:\n    scroll:\n      text \"long\"\n",
        ),
        (
            "with style(color=\"red\"):\n        Card() key=1",
            "component Card:\n  view:\n    column:\n      with style(color=\"red\"):\n        Row()\ncomponent Row:\n  state n = 0\n  view:\n    row:\n      text `${n}`\n",
        ),
    ] {
        let page = format!("component App:\n  view:\n    column:\n      {call}\n{card}{slot}");
        let keyed = contract::compile(&page).unwrap_or_else(|e| panic!("{page}\n{e}"));
        assert!(!keyed.component_defs.is_empty(), "{page}");
        // An expanded page refuses the size below zero, also in the arm that is off.
        let plain = page.replace(" key=1", "").replace("size=-1", "size=0");
        let plain = contract::compile_inline(&plain).unwrap();
        let [keyed, plain] = [keyed, plain].map(|plan| snap_tree(&boot(plan).unwrap()));
        assert_eq!(keyed, plain, "{page}");
    }
}

/// The texts under `source`, with their styles, at boot and after each press of "next".
fn styled_texts(source: &str) -> Vec<Vec<(String, String)>> {
    fn texts(nodes: &[NodeSnap], out: &mut Vec<(String, String)>) {
        for node in nodes {
            if let Some(text) = node.props.get("Text") {
                out.push((text.clone(), node.style.clone()));
            }
            texts(&node.children, out);
        }
    }
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{source}\n{e}"));
    let mut runner = boot(plan).unwrap();
    let mut seen = Vec::new();
    for _ in 0..2 {
        let mut out = Vec::new();
        texts(&snap_tree(&runner), &mut out);
        seen.push(out);
        let next = find_by_test_id(&runner, "next").unwrap();
        runner
            .dispatch(next, crate::compiled_components::exact_runner::Event::Press)
            .unwrap();
    }
    seen
}

/// Each set of styles around the calls gets a body of its own. A style can follow a state of the
/// page, and a style around `children` can follow a prop.
#[test]
fn styles_cross_the_frame_of_a_call_with_a_key() {
    let app = |calls: &str| {
        format!(
            "component App\n  state tone = \"#112233\"\n  derive ink = tone == \"#112233\" ? \"#445566\" : tone\n  action next:\n    tone = \"#778899\"\n  view\n    column\n      button \"next\" appearance=\"none\" press=next testId=\"next\"\n{calls}"
        )
    };
    let card = "component Card(ink: string = \"#010203\")\n  slot\n  state tone = \"own\"\n  view\n    column\n      text tone\n      Row()\n      with style(color=ink, font-size=13)\n        column\n          children\ncomponent Row\n  state n = 0\n  view\n    row\n      with style(font-weight=700)\n        text `${n}`\n";
    for calls in [
        "      with style(color=tone, font-size=20)\n        Card() key=1\n          text \"in\"\n      with style(color=ink)\n        with style(font-size=30)\n          Card(ink=tone) key=2\n            text \"on\"\n      Card(ink=\"#aabbcc\") key=3\n        text \"at\"\n        text \"own\" color=\"#000000\"\n",
        "      with style(color=\"#112233\")\n        Card() key=1\n          with style(line-height=2)\n            Row() key=2\n        for size in [10, 20] key=size\n          Card() key=1\n            text \"in\" font-size=size\n",
    ] {
        let keyed = app(calls) + card;
        let seen = styled_texts(&keyed);
        let mut plain = keyed;
        for key in 1..=3 {
            plain = plain.replace(&format!(") key={key}"), ")");
        }
        assert_eq!(seen, styled_texts(&plain), "{calls}");
        assert_eq!(seen[0] != seen[1], calls.contains("color=tone"), "{calls}");
    }
}

/// A row of a loop and a state of the card have no value on the other side of the frame.
#[test]
fn a_style_that_cannot_cross_the_frame_of_a_call_with_a_key_is_refused() {
    let page = |calls: &str, rows: &str| {
        format!("component App\n  view\n    column\n{calls}component Card\n  slot\n  state tone = \"red\"\n  view\n    column\n{rows}")
    };
    let around = "      for ink in [\"red\"] key=ink\n        with style(color=ink)\n          Card() key=1\n            text \"in\" color=\"blue\"\n";
    let plain = "      Card() key=1\n        text \"in\"\n";
    let children = "      children\n";
    for (page, reads, line) in [
        (
            page(around, "      text \"a\"\n      children\n"),
            "`ink`",
            5,
        ),
        (
            page(
                plain,
                "      with style(color=tone)\n        column\n          children\n",
            ),
            "`tone`",
            11,
        ),
        (
            page(plain, "      with style(color=\"red\")\n        column\n          children\n      children\n"),
            "`children`",
            11,
        ),
    ] {
        let refused = contract::compile(&page).unwrap_err();
        assert_eq!(refused.id, "lower-component-style", "{page}\n{refused}");
        assert_eq!(refused.span.line, line, "{page}\n{refused}");
        assert!(refused.message.contains(reads), "{refused}");
        assert!(refused.message.contains("key="), "{refused}");
    }
    // No element takes the style.
    contract::compile(&page(around, children)).unwrap();
}

/// A loop or a `match` can give the name of a prop or a derive another value.
#[test]
fn a_style_around_children_does_not_read_a_prop_that_the_view_hides() {
    for (own, rows, line) in [
        ("", "      for ink in [\"blue\"] key=ink\n        with style(color=ink)\n          children\n", 11),
        ("", "      match on\n        case some(ink)\n          with style(color=ink)\n            children\n        case none\n          text \"none\"\n", 12),
        ("  derive tone = ink\n", "      for tone in [\"blue\"] key=tone\n        with style(color=tone)\n          children\n", 12),
    ] {
        let page = format!("component App\n  view\n    column\n      Card(ink=\"red\") key=1\n        text \"in\"\ncomponent Card(ink: string)\n  slot\n{own}  state on: option<string> = some(\"blue\")\n  view\n    column\n{rows}");
        let refused = contract::compile(&page).unwrap_err();
        assert_eq!(refused.id, "lower-component-style", "{page}\n{refused}");
        assert_eq!(refused.span.line, line + 1, "{page}\n{refused}");
    }
}

/// A call with a key cannot supply a color that the system's scheme chooses.
#[test]
fn a_call_with_a_key_checks_the_scheme_that_chooses_its_colors() {
    let own = "component Card(tone: string)\n  state n = 0\n  view\n    column\n      text `${n}` color=tone\n";
    let with = "component Card(tone: string)\n  state n = 0\n  derive ink = tone\n  view\n    column\n      with style(color=ink)\n        text `${n}`\n";
    let row = own.replace("Card", "Row");
    let nested =
        format!("component Card(tone: string)\n  view\n    column\n      Row(tone=tone)\n{row}");
    let chosen = format!("component Card(dark: bool)\n  view\n    column\n      Row(tone=(dark ? \"#fff\" : \"#000\"))\n{row}");
    let dark = "m.prefersColorScheme == \"dark\"";
    for (arg, card) in [
        (format!("tone=({dark} ? \"#fff\" : \"#000\")"), own),
        (format!("tone=({dark} ? \"#fff\" : \"#000\")"), with),
        (format!("tone=({dark} ? white : black)"), &nested),
        (format!("dark=({dark})"), &chosen),
    ] {
        let page = format!("type M = {{\n  prefersColorScheme: string,\n}}\ncomponent App\n  state white = \"#fff\"\n  state black = \"#000\"\n  resource m = exactViewport() as shape M\n  view\n    column\n      text `${{white}}${{black}}`\n      Card({arg}) key=1\n{card}");
        let plain = contract::compile_inline(&page.replace(" key=1", "")).unwrap_err();
        let keyed = contract::compile(&page).unwrap_err();
        assert_eq!(keyed.id, "lower-scheme-color", "{page}\n{keyed}");
        assert_eq!((keyed.id, keyed.span), (plain.id, plain.span), "{page}");
    }
}

/// A color that the source fixes is checked before the app runs, however it is composed.
#[test]
fn a_call_with_a_key_checks_a_color_that_the_source_composes() {
    let page = |call: &str, state: &str, color: &str| {
        format!("component App\n  derive ink = \"INK\"\n  view\n    column\n      text ink\n      {call}\ncomponent Card(tone: string)\n  state n = 0\n{state}  view\n    column\n      text `${{n}}` color={color}\n")
    };
    let started = "  state own = tone\n";
    for (call, state, color, at) in [
        ("Card(tone=\"INK\") key=1", "", "`${tone}`", (11, 25)),
        ("Card(tone=\"INK\") key=1", started, "own", (6, 17)),
        ("Card(tone=`${\"INK\"}`) key=1", "", "tone", (6, 17)),
        ("Card(tone=ink) key=1", "", "tone", (2, 16)),
    ] {
        let source = page(call, state, color);
        let refused = contract::compile(&source.replace("INK", "nope")).unwrap_err();
        assert_eq!(refused.id, "lower-attr-value", "{source}\n{refused}");
        assert_eq!((refused.span.line, refused.span.col), at, "{source}");
        let keyed = source.replace("INK", "red");
        let plain = contract::compile_inline(&keyed.replace(" key=1", "")).unwrap();
        let [keyed, plain] =
            [contract::compile(&keyed).unwrap(), plain].map(|plan| snap_tree(&boot(plan).unwrap()));
        assert_eq!(keyed, plain, "{source}");
    }
}

/// A call with a key checks the strings that it gives to a style, as an expanded call does.
#[test]
fn a_call_with_a_key_checks_the_colors_it_supplies() {
    let own = "component Card(tone: string)\n  state n = 0\n  view\n    column\n      text `${n}` color=tone\n";
    let with = "component Card(tone: string)\n  state n = 0\n  derive ink = tone\n  view\n    column\n      with style(color=ink)\n        text `${n}`\n";
    let nested = format!(
        "component Card(tone: string)\n  view\n    column\n      Row(tone=tone)\n{}",
        own.replace("Card", "Row")
    );
    let disabled = "component Card(tone: string)\n  state n = 0\n  view\n    column\n      button \"b\" appearance=\"none\" disabled=(n == 0)\n        :disabled\n          color=tone\n";
    for card in [own, with, &nested, disabled] {
        let page = |call: &str| {
            format!("component App\n  state on = true\n  view\n    column\n      {call}\n{card}")
        };
        for call in [
            "Card(tone=\"red\") key=1",
            "Card(tone=(on ? \"red\" : \"#fff\")) key=1",
        ] {
            let keyed = page(call);
            let plain = contract::compile_inline(&keyed.replace(" key=1", "")).unwrap();
            let [keyed, plain] = [contract::compile(&keyed).unwrap(), plain]
                .map(|plan| snap_tree(&boot(plan).unwrap()));
            assert_eq!(keyed, plain, "{card}");
        }
        for (call, col) in [
            ("Card(tone=\"not-a-color\") key=1", 17),
            ("Card(tone=(on ? \"red\" : \"nope\")) key=1", 31),
        ] {
            let refused = contract::compile(&page(call)).unwrap_err();
            assert_eq!(refused.id, "lower-attr-value", "{card}\n{refused}");
            assert_eq!(
                (refused.span.line, refused.span.col),
                (5, col),
                "{card}\n{refused}"
            );
        }
    }
}

/// Two nested calls read a derive of the component around them. Eight calls of another component
/// leave every body shared, and each derive still comes before what reads it.
#[test]
fn nested_calls_read_their_parents_derive_beside_other_shared_calls() {
    let page = |pads: usize| {
        format!(
            r#"component App:
  state name = "a"
  view:
    column:
{}      column testId="outer":
        Outer(name=name)
        Outer(name="z")
component Outer(name: string):
  derive label = name + "!"
  view:
    column:
      Inner(words=label + "1")
      Inner(words=label + "2")
component Inner(words: string):
  derive shown = words + words
  view:
    column:
      text shown
      text `${{shown}}x`
component Pad:
  view:
    text "pad"
"#,
            "      Pad()\n".repeat(pads)
        )
    };
    let shown = |pads: usize, tier: contract::ComponentTier| {
        let plan = contract::compile_at_tier(&page(pads), tier).unwrap();
        let runner = boot(Plan::decode(&plan.encode()).unwrap()).unwrap();
        let mut stack = vec![find_by_test_id(&runner, "outer").unwrap()];
        let mut texts = Vec::new();
        while let Some(view) = stack.pop() {
            let node = runner.kernel().node(view).unwrap();
            texts.extend(node.props.str(PropId::Text).map(str::to_owned));
            stack.extend(node.children().iter().rev());
        }
        texts
    };
    use contract::ComponentTier::{Defs, Frames, Inline};
    for pads in [0, 8] {
        for tier in [Inline, Defs, Frames] {
            assert_eq!(
                shown(pads, tier),
                [
                    "a!1a!1", "a!1a!1x", "a!2a!2", "a!2a!2x", "z!1z!1", "z!1z!1x", "z!2z!2",
                    "z!2z!2x"
                ],
                "{pads}"
            );
        }
    }
}

/// The whole row takes the press, in the link's colour, whether a component or a direct text
/// names it. The author's `display` and `align-self` still apply.
#[test]
fn a_link_named_by_a_component_looks_and_measures_as_one_named_by_text() {
    use exact_kernel_style::{style::roles::role, ColorValue};
    let label = "component Label(name: string):\n  view:\n    text name\n";
    let held = "component Label(name: string):\n  state shown = name\n  view:\n    text shown\n";
    for (attrs, width) in [
        ("", Some(320.)),
        (" display=\"flex\"", Some(320.)),
        (" display=\"grid\"", Some(320.)),
        (" align-self=\"flex-start\"", None),
    ] {
        let link = |name: &str| {
            let page = format!(
                "component App:\n  view:\n    column width=320:\n      link href=\"https://a.test/\" testId=\"link\"{attrs}:\n        {name}\n"
            );
            let runner = boot(contract::compile(&page).unwrap_or_else(|e| panic!("{page}\n{e}")));
            let mut runner = runner.unwrap();
            let offer = super::super::exact_runner::Offer::definite(800.0, 600.0);
            let root = runner.roots()[0];
            runner.kernel_mut().compute_layout(root, offer).unwrap();
            let key = runner.kernel().find_by_test_id("link")[0];
            let node = runner.kernel().node_by_key(key).unwrap();
            assert_eq!(
                node.style.text_color,
                ColorValue::Role(role("LinkText").unwrap())
            );
            (node.frame.width, snap_tree(&runner))
        };
        let direct = link("text \"Some words\"");
        match width {
            Some(width) => assert_eq!(direct.0, width, "{attrs}"),
            None => assert!(direct.0 < 320., "{attrs}"),
        }
        for component in [label, held] {
            for key in ["", " key=1"] {
                let call = format!("Label(name=\"Some words\"){key}\n{component}");
                assert_eq!(link(&call), direct, "{attrs} {call}");
            }
        }
    }
}

/// Where each call with a key keeps its frame, the other calls pass the same checks as in a page
/// without a key.
#[test]
fn a_key_that_keeps_its_frame_leaves_the_other_calls_checked() {
    let frame = "component Frame:\n  slot\n  view:\n    column:\n      children\n";
    let page = |calls: &str, card: &str| {
        format!("component App:\n  view:\n    column:\n      {calls}\n{card}{frame}")
    };
    let field = "component Field(kind: string):\n  view:\n    column:\n      input type=kind aria-label=\"Email\"\n";
    let badge = "component Badge(tone: string):\n  view:\n    column:\n      with style(color=tone):\n        text \"a\"\n";
    for page in [
        page(
            "Card() key=1\n      with style(color=\"red\"):\n        Card()",
            "component Card:\n  view:\n    column:\n      text \"a\"\n",
        ),
        page(
            "Head() key=1\n      Frame() key=2:\n        Count()",
            "component Head:\n  view:\n    column:\n      Note()\ncomponent Note:\n  view:\n    column role=\"note\":\n      text \"n\"\ncomponent Count:\n  state n = 0\n  view:\n    column:\n      text `${n}`\n      Note()\n",
        ),
        page("Frame() key=1:\n        Field(kind=\"email\")", field),
        page("Frame() key=1:\n        Badge(tone=\"red\")", badge),
    ] {
        let keyed = contract::compile(&page).unwrap_or_else(|e| panic!("{page}\n{e}"));
        assert!(!keyed.component_defs.is_empty(), "{page}");
        let plain = page.replace(" key=1", "").replace(" key=2", "");
        let plain = contract::compile_inline(&plain).unwrap();
        let [keyed, plain] = [keyed, plain].map(|plan| snap_tree(&boot(plan).unwrap()));
        assert_eq!(keyed, plain, "{page}");
    }
    let wrong = page("Frame() key=1:\n        Badge(tone=\"not-a-color\")", badge);
    let refused = contract::compile(&wrong).unwrap_err();
    assert_eq!(refused.id, "lower-attr-value", "{refused}");
    // No call reaches the key.
    let red = "with style(color=\"red\"):\n        Label()\n        Label()";
    let plain = page(red, "component Label:\n  view:\n    text \"a\"\n");
    let keyed = format!("{plain}component Unused:\n  view:\n    column:\n      Label() key=1\n");
    let [keyed, plain] = [keyed, plain].map(|page| contract::compile(&page).unwrap().encode());
    assert_eq!(keyed, plain);
}

/// Each of these pages is refused at first, and then compiles with other calls shared. The second
/// compile must not come before that and take the color from the text in the styled call.
#[test]
fn a_page_shares_other_calls_before_it_compiles_again() {
    fn texts(nodes: &[NodeSnap], out: &mut Vec<(String, String)>) {
        for node in nodes {
            if let Some(text) = node.props.get("Text") {
                out.push((text.clone(), node.style.clone()));
            }
            texts(&node.children, out);
        }
    }
    let link = "component Link(shown: bool = true):\n  slot\n  view:\n    column:\n      text \"title\"\n      if shown:\n        link href=\"https://example.com\":\n          children\ncomponent Label:\n  view:\n    text \"label\"\n";
    for (calls, card) in [
        (
            "Link():\n        Label() key=1\n      with style(color=\"red\"):\n        Link():\n          text \"in\"\n      Extra(show=false)",
            "component Extra(show: bool):\n  view:\n    column:\n      if show:\n        Link():\n          text \"extra\"\n",
        ),
        (
            "Link():\n        Label() key=1\n      Link():\n        Ask()\n      with style(color=\"red\"):\n        Link():\n          text \"in\"",
            "type R = { t: string }\ncomponent Ask:\n  resource got = wait() as shape R[]\n  view:\n    text got.length.toString()\n",
        ),
    ] {
        let page = format!("component App:\n  view:\n    column:\n      {calls}\n{card}{link}");
        let keyed = contract::compile(&page).unwrap_or_else(|e| panic!("{page}\n{e}"));
        let plain = contract::compile_inline(&page.replace(" key=1", "")).unwrap();
        let [keyed, plain] = [keyed, plain].map(|plan| {
            let mut out = Vec::new();
            texts(&snap_tree(&boot(plan).unwrap()), &mut out);
            out
        });
        assert!(plain.len() >= 4, "{page}");
        assert_eq!(keyed, plain, "{page}");
    }
}

/// AppKit reads from the action whether to show the menu of a text, so a child that takes its
/// action from a keyed call is not copied either.
#[test]
fn a_page_that_compiles_again_keeps_the_text_menu_check() {
    let page = r#"component App
  action block:
    preventDefault()
  view
    column
      Card(menu=block) key=1
component Card(menu: action())
  view
    column
      Reader(menu=menu)
component Reader(menu: action())
  view
    text "Book" user-select="text" contextmenu=menu
"#;
    let refused = contract::compile(page).unwrap_err();
    assert_eq!(refused.id, "lower-component-key", "{refused}");
    assert_eq!(refused.span.line, 6, "{refused}");
    for part in ["`Reader`", "selectable text", "`contextmenu=`", "`Card`"] {
        assert!(refused.message.contains(part), "{part}: {refused}");
    }
    let plain = page.replace(r#""text""#, r#""none""#);
    contract::compile(&plain).unwrap();
    // Without a selection, the menu is not why a call loses its frame.
    let scrolled = plain.replace("    column\n      Reader(", "    scroll\n      Reader(");
    let refused = contract::compile(&scrolled).unwrap_err();
    assert_eq!(refused.id, "lower-component-key", "{refused}");
    assert!(!refused.message.contains("contextmenu"), "{refused}");
    // Both ways to keep the menu that the message names.
    contract::compile(&page.replace(
        "      Card(menu=block) key=1",
        "      for id in [1] key=id\n        Card(menu=block)",
    ))
    .unwrap();
    contract::compile(
        r#"component App
  action block:
    preventDefault()
  view
    column
      Card() key=1
        text "Book" user-select="text" contextmenu=block
component Card
  slot
  view
    column
      children
"#,
    )
    .unwrap();
}

/// The second compile starts from what the build held before the first. `assert` and previews
/// compile a component as the app does.
#[test]
fn a_page_that_compiles_again_reports_once() {
    let page = r#"component App
  view
    column
      text "Mon" width=48
      Panel()
component Panel
  state n = 0
  action more:
    n = n + 1
  view
    column
      button "m" press=more
      Card() key=1
component Card
  view
    column height=90
      Rows()
component Rows
  view
    scroll
      column height=200
        text "long"
assert Panel():
  do more()
  expect n == 1
"#;
    let ids = |page: &str| {
        let (plan, warnings) = contract::compile_warned(page);
        let ids = warnings.into_iter().map(|w| w.id);
        (plan.map_err(|e| e.id), ids.collect::<Vec<_>>())
    };
    let (plan, warnings) = ids(page);
    plan.unwrap();
    assert_eq!(warnings, ["lower-text-px-width"]);
    let preview = page.replace("      Panel()\n", "") + "preview \"Panel\":\n  Panel()\n";
    let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("app.contract");
    let report = contract::verify_previews_path_json(&path, None, Some(&preview)).unwrap();
    assert_eq!(report["ok"], true, "{report}");
    // A scenario runs the component's own state. That of a card starts from the card's inputs.
    let card = page
        .replace("Card() key=1", "Card(id=n) key=n")
        .replace(
            "component Card\n",
            "component Card(id: number)\n  state first = id\n",
        )
        .replace("Rows()", "text `${first}`\n      Rows()");
    ids(&card).0.unwrap();
    let plain = card.replace("    scroll\n", "    column\n");
    ids(&plain).0.unwrap();
    // `Bad` loses its frame both times. The shared `Label` would hide its fixed font.
    let refused = r#"component App
  view
    row height=90
      with style(font-size=16)
        Label()
        Label()
      Bad() key=1
component Label
  view
    text "Mon" width=48
component Bad
  view
    scroll
      text "long"
"#;
    let (plan, warnings) = ids(refused);
    assert_eq!(plan.unwrap_err(), "lower-component-key");
    assert!(warnings.is_empty(), "{warnings:?}");
    // The scenario has no key and compiles once, so the refusal is that of the page.
    let field = r#"component Panel
  view
    column
      FieldRow(kind="email")
      FieldRow(kind="password")
component FieldRow(kind: string)
  view
    column
      Field(kind=kind)
component Field(kind: string)
  view
    column
      input type=kind aria-label="Email"
assert Panel():
  expect 1 == 1
"#;
    let (plan, _) = ids(&(refused
        .replace("      Bad() key=1\n", "      Bad() key=1\n      Panel()\n")
        + field));
    assert_eq!(plan.unwrap_err(), "lower-component-key");
}

/// A component used eight times keeps the arms that a call's argument excludes, also when the taken
/// arm of another condition replaces it.
#[test]
fn a_replaced_condition_leaves_the_others_as_they_are() {
    let badges = "      Badge()\n".repeat(8);
    let shape = |badges: &str, arm: &str| {
        let plan = contract::compile(&format!(
            "component App\n  view\n    column\n{badges}      Label(shown=true)\n{arm}\
             component Badge\n  view\n    text \"new\"\n\
             component Label\n  props\n    shown: bool\n  view\n    column\n      if shown\n        text \"on\"\n      else\n        text \"off\"\n\
             component Box\n  state wide = 4\n  view\n    column width=wide\n"
        ))
        .unwrap();
        (plan.regions.len(), plan.nodes.len(), plan.slots.len())
    };
    let alone = shape(&badges, "      Box()\n");
    assert_eq!(shape(&badges, "      if true\n        Box()\n"), alone);
    // Calls that only the arm left out holds count for nothing.
    let unused = badges.replace("      ", "        ");
    let unused = format!("      if false\n{unused}        Box()\n");
    assert_eq!(shape("", &unused), shape("", ""));
}

/// `exact verify` compares the bytes of a compile without caller locations with the app's plan.
#[test]
fn a_replaced_condition_compiles_alike_without_caller_locations() {
    let path = std::env::temp_dir().join(format!("replaced-condition-{}", std::process::id()));
    std::fs::create_dir(&path).unwrap();
    let entry = path.join("app.contract");
    for condition in ["true", "false"] {
        let source = format!(
            "component App\n  view\n    svg viewBox=\"0 0 24 24\"\n      if {condition}\n        Dot()\n      else\n        Dot()\n\
             component Dot\n  state ink = \"red\"\n  view\n    circle r=8 fill=ink\n"
        );
        std::fs::write(&entry, source).unwrap();
        let plan = contract::compile_path(&entry).unwrap();
        assert_eq!(
            (plan.regions.len(), plan.slots.len()),
            (0, 1),
            "{condition}"
        );
        let (verified, _) = contract::compile_path_for_verification(&entry).unwrap();
        assert_eq!(verified.encode(), plan.encode(), "{condition}");
    }
    std::fs::remove_dir_all(&path).unwrap();
}
