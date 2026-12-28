//! A state part that restyles a child it names (`:hover:`, then `#dot:`): what the plan holds,
//! which names and rows are refused, and what a host without it says.
use contract::{compile, compile_path_ported_for_target};
use exact_kernel_style::{PropId, StyleId};
use exact_plan::{BindingKind, NodesId, Plan};

/// `:hover #dot opacity` as rows: the state, the element in it, and the child with its rows.
fn looks(plan: &Plan) -> Vec<(u8, u32, u32, Vec<StyleId>)> {
    let looks = plan.looks.iter().zip(plan.look_owners());
    let rows = looks.map(|(look, owner)| {
        let bindings = look.bindings.iter().map(|id| plan.binding(id).id);
        let rows = bindings.map(|id| StyleId::from_bit(id.into()).unwrap());
        (look.held(), owner.unwrap().0, look.node.0, rows.collect())
    });
    rows.collect()
}

fn nested(text: &str) -> String {
    let lines = text.lines().map(|line| format!("  {line}\n"));
    lines.collect()
}

/// A row with `parts` in it and `children` below them.
fn row(parts: &str, children: &str) -> String {
    let indented = |text: &str| nested(&nested(&nested(text)));
    format!(
        "component App:\n  state on = true\n  state items = [\"a\"]\n  action flip:\n    on = !on\n  view:\n    column press=flip role=\"button\" aria-label=\"Row\":\n{}{}",
        indented(parts),
        indented(children)
    )
}

fn refused(parts: &str, children: &str) -> (String, String) {
    let error = compile(&row(parts, children)).err();
    let error = error.unwrap_or_else(|| panic!("accepted:\n{parts}\n{children}"));
    (error.id.to_string(), error.message)
}

const FADE: &str = ":hover:\n  #dot:\n    opacity=0.8\n";

#[test]
fn a_state_gives_each_child_of_the_name_its_rows() {
    let parts = ":active:\n  #dot:\n    scale=0.5\n    background-color=\"#ff0000\"\n:hover:\n  opacity=0.9\n  #dot:\n    border-color=\"#00ff00\"\n  #name:\n    color=\"#0000ff\"\n";
    // The row is node 0, and each arm of the `if` has a dot. One stands in a box of its own.
    let children = "if on:\n  view#dot\nelse:\n  view:\n    view#dot\ntext \"A\" id=\"name\"\n";
    let plan = compile(&row(parts, children)).unwrap();
    use StyleId::*;
    let sides = vec![
        BorderColorTop,
        BorderColorRight,
        BorderColorBottom,
        BorderColorLeft,
    ];
    let pressed = vec![Scale, BackgroundColor];
    assert_eq!(
        looks(&plan),
        [
            (1, 0, 0, vec![Opacity]),
            (1, 0, 1, sides.clone()),
            (3, 0, 1, pressed.clone()),
            (1, 0, 3, sides),
            (3, 0, 3, pressed),
            (1, 0, 4, vec![TextColor]),
        ]
    );
    let bytes = plan.encode();
    assert_eq!(looks(&Plan::decode(&bytes).unwrap()), looks(&plan));
    // An owner past the root, then no state at two different depths.
    let mut plan = plan;
    plan.looks.last_mut().unwrap().state += 4;
    assert_eq!(plan.look_owners().last(), Some(&None));
    for state in [0, 4] {
        plan.looks.last_mut().unwrap().state = state;
        assert!(Plan::decode(&plan.encode()).is_err(), "{state}");
    }
}

#[test]
fn a_child_belongs_to_the_component_that_names_it() {
    let card = "component Card():\n  slot\n  view:\n    column:\n      :hover:\n        #dot:\n          opacity=0.5\n      view#dot\n      children\n";
    let uses = "component App:\n  view:\n    column:\n      Card():\n        view#dot\n      Card():\n        text \"B\"\n";
    for source in [
        format!("{uses}{card}"),
        format!("{uses}      Card()\n{card}"),
    ] {
        let plan = compile(&source).unwrap();
        let ids = |node: NodesId| {
            let mut rows = plan.node(node).bindings.iter().map(|id| plan.binding(id));
            rows.any(|b| b.kind == BindingKind::Prop && b.id == PropId::Id as u16)
        };
        for (state, owner, child, _) in looks(&plan) {
            assert_eq!((state, child), (1, owner + 1));
            // A page has as many of them as there are cards, so it is no id there.
            assert!(!ids(NodesId(child)));
        }
        // The caller's own dot keeps its id, and the card does not restyle it.
        let named = (0..plan.nodes.len()).filter(|&i| ids(NodesId(i as u32)));
        assert_eq!(named.count(), 1);
    }
}

#[test]
fn a_child_can_fill_the_slot_of_another_component() {
    let card = "component Card():\n  slot\n  view:\n    column:\n      view:\n        children\n";
    let children = "Card():\n  if on:\n    view#dot\nCard():\n  Card():\n    text \"A\"\n";
    let plan = compile(&format!("{}{card}", row(FADE, children))).unwrap();
    // The nodes of the card between them are not counted: they are written elsewhere.
    let rows = looks(&plan).into_iter();
    let found: Vec<_> = rows.map(|(state, owner, ..)| (state, owner)).collect();
    assert_eq!(found, [(1, 0)]);
    assert!(Plan::decode(&plan.encode()).is_ok());
    // What fills a slot cannot be where its own component is used.
    let mut plan = plan;
    let frame = &plan.component_use_frames[0];
    let (site, arm) = (frame.use_id.0 as usize, frame.slot_arm);
    (
        plan.component_uses[site].parent,
        plan.component_uses[site].arm,
    ) = (None, arm);
    assert_eq!(plan.look_owners(), [None]);
}

#[test]
fn a_name_that_something_refers_to_stays_an_id() {
    let dot = |label: &str| {
        let name = if label == "label()" { "dot" } else { "" };
        let source = format!("fn label() -> string = \"{name}\"\ncomponent App:\n  view:\n    Card()\ncomponent Card():\n  view:\n    column:\n      :hover:\n        #dot:\n          opacity=0.5\n      text \"dot\" id=\"dot\" testId=\"a dot\"\n      view aria-labelledby={label}\n");
        let plan = compile(&source).unwrap();
        let mut rows = plan.bindings.iter();
        rows.any(|b| b.kind == BindingKind::Prop && b.id == PropId::Id as u16)
    };
    assert!(dot("\"dot\""));
    assert!(dot("\"other dot\""));
    assert!(dot("label()"));
    assert!(!dot("\"dots\""));
}

#[test]
fn a_name_that_is_not_in_reach_is_refused_with_the_ones_that_are() {
    let (id, message) = refused(FADE, "view#mark\nview:\n  view#line\n");
    assert_eq!(id, "syntax-state");
    assert_eq!(
        message,
        "no child is named `dot`; the names in reach are `#mark`, `#line`"
    );
    let (_, message) = refused(FADE, "text \"A\"\n");
    assert!(message.contains("give the child one, as `view#dot`"));
    let (_, message) = refused(FADE, "for item in items key=item:\n  view#dot\n");
    assert!(message.contains("`#dot` is inside a `for`"), "{message}");
    let (_, message) = refused(FADE, "view#dot\nfor item in items key=item:\n  view#dot\n");
    assert!(message.contains("also the name of an element inside a `for`"));
    // The name of another component's element, or of an element beside the row, is not in reach.
    let other = format!(
        "{}component Card():\n  view:\n    view#dot\n",
        row(FADE, "Card()\n")
    );
    assert_eq!(compile(&other).unwrap_err().id, "syntax-state");
}

#[test]
fn a_dead_press_says_where_its_rows_show() {
    let warned = |source: &str| {
        let (plan, warnings) = contract::compile_warned(source);
        plan.unwrap();
        let mut dead = warnings.into_iter().filter(|w| w.id == "lower-state-dead");
        dead.next().map(|w| w.message)
    };
    let held = |tag: &str| format!("{tag}:\n  :active:\n    opacity=0.5\n");
    let said = |children: &str| warned(&row("", children)).unwrap();
    let start = "`:active` never holds here: the node writes no `press`, so its rows never show";
    let pressed = ". To show them while the `column` on line 7 is pressed, ";
    for (children, place) in [
        (held("view#dot"), "put them under `#dot:` in its `:active:` block"),
        (
            format!("if on:\n  view:\n{}", nested(&nested(&held("text \"A\"")))),
            "name this element, as `text#name`, and put them under `#name:` in the other's `:active:` block",
        ),
        (
            held("image \"symbol:add\" alt=\"A\" id=\"dot\""),
            "put them under `#dot:` in its `:active:` block",
        ),
        (
            held("svg#dot viewBox=\"0 0 1 1\" aria-label=\"A\""),
            "put them under `#dot:` in its `:active:` block",
        ),
    ] {
        assert_eq!(said(&children), format!("{start}{pressed}{place}"));
    }
    // The compiler takes what the message says, and has nothing left to warn of.
    for child in [
        "view#dot",
        "image \"symbol:add\" alt=\"A\" id=\"dot\"",
        "svg#dot viewBox=\"0 0 1 1\" aria-label=\"A\"",
    ] {
        let moved = row(
            ":active:\n  #dot:\n    opacity=0.5\n",
            &format!("{child}\n"),
        );
        assert_eq!(warned(&moved), None);
    }
    // No block of the row can name these.
    let each = format!("for item in items key=item:\n{}", nested(&held("view")));
    let ids = ["(on ? \"a\" : \"b\")", "\"1\"", "\"a b\"", "\"if\"", "\"\""];
    for children in ids
        .map(|id| held(&format!("view id={id}")))
        .into_iter()
        .chain([each])
    {
        assert_eq!(said(&children), start, "{children}");
    }
    // A `#name:` block takes literals only, and no other name.
    for rows in [
        "opacity=(on ? 0.5 : 1)\n",
        "#icon:\n      opacity=0.5\n  view#icon\n",
    ] {
        let children = format!("view#dot:\n  :active:\n    {rows}");
        assert_eq!(said(&children), start, "{children}");
    }
    // An element names no child that another component writes, used in it or put in its slot.
    let dot = held("view#dot");
    let used = format!(
        "{}component Dot():\n  view:\n{}",
        row("", "Dot()\n"),
        nested(&nested(&dot))
    );
    assert_eq!(warned(&used).unwrap(), start);
    let filled = row("", &dot).replace(
        "column press=flip role=\"button\" aria-label=\"Row\"",
        "Row(onPress=flip)",
    );
    let filled = format!("{filled}component Row(onPress: action):\n  slot\n  view:\n    column press=onPress role=\"button\" aria-label=\"Row\":\n      children\n");
    assert_eq!(warned(&filled).unwrap(), start);
    // A native button's press restyles no child. One that the app draws does.
    for (look, native) in [("", true), (" appearance=\"none\"", false)] {
        let button = format!(
            "button press=flip aria-label=\"A\"{look}:\n{}",
            nested(&held("view#dot"))
        );
        let alone = row("", &button).replace(" press=flip role=\"button\" aria-label=\"Row\"", "");
        let message = warned(&alone).unwrap();
        assert!(message.starts_with(start), "{message}");
        let owner = "while the `button` on line 8 is pressed";
        assert_eq!(message.contains(owner), !native, "{message}");
        assert_eq!(message == start, native, "{message}");
    }
}

#[test]
fn a_childs_shadow_is_none_of_the_section_that_names_it() {
    let section = "list listStyle=\"inset-grouped\":\n  section background-color=\"transparent\":\n    :hover:\n      #dot:\n        box-shadow=\"0px 1px 2px #000000\"\n    view aria-label=\"A\" role=\"group\":\n      view#dot\n";
    let plan = compile(&row("", section)).unwrap();
    assert_eq!(looks(&plan).len(), 1);
}

#[test]
fn a_named_child_takes_what_its_parents_state_can_apply() {
    for (parts, children, id, says) in [
        (
            ":hover:\n  #dot:\n    width=4\n",
            "view#dot\n",
            "lower-state-row",
            "`width` in `:hover`",
        ),
        (
            ":active:\n  #dot:\n    opacity=(on ? 1 : 0)\n",
            "view#dot\n",
            "lower-state-literal",
            "`opacity` in `:active` is computed",
        ),
        (
            ":active:\n  #dot:\n    color=\"inherit\"\n",
            "view#dot\n",
            "lower-attr-value",
            "names a colour",
        ),
        (
            ":disabled:\n  #dot:\n    opacity=0.5\n",
            "view#dot\n",
            "syntax-state",
            "choose the value on the child",
        ),
        (
            ":destructive:\n  #dot:\n    opacity=0.5\n",
            "view#dot\n",
            "syntax-state",
            "choose the value on the child",
        ),
        (
            ":hover:\n  #dot:\n    :active:\n      opacity=0.5\n",
            "view#dot\n",
            "syntax-state",
            "a named child takes rows only",
        ),
        (
            FADE,
            "input#dot type=\"checkbox\" aria-label=\"A\"\n",
            "lower-state-target",
            "`#dot` is a native control",
        ),
        (
            FADE,
            "text:\n  text \"A\" id=\"dot\"\n",
            "lower-state-target",
            "`#dot` is a run inside a paragraph",
        ),
        (
            FADE,
            "svg width=4 height=4 viewBox=\"0 0 4 4\":\n  circle#dot cx=2 cy=2 r=2\n",
            "lower-state-target",
            "`#dot` is a shape in an `svg`",
        ),
    ] {
        let (found, message) = refused(parts, children);
        assert!(found == id && message.contains(says), "{found}: {message}");
    }
    let select = "select value=on input=pick aria-label=\"A\":\n  :active:\n    #dot:\n      opacity=0.5\n  option \"A\" value=\"A\" id=\"dot\"\n";
    let list = "list:\n  for item in items key=item:\n    view aria-label=item role=\"group\":\n      :hover:\n        #dot:\n          opacity=0.5\n      view#dot\n";
    for (parent, says) in [
        (select, "a native control's states"),
        (list, "on a list's row"),
    ] {
        let view: String = parent.lines().map(|line| format!("    {line}\n")).collect();
        let source = format!("component App:\n  state on = \"A\"\n  state items = [\"a\"]\n  action pick(v: string):\n    on = v\n  view:\n{view}");
        let error = compile(&source).unwrap_err();
        assert_eq!(error.id, "lower-state-target", "{error}");
        assert!(error.message.contains(says), "{error}");
    }
    let media = "@media (max-width: 400px):\n  :hover:\n    #dot:\n      opacity=0.5\n";
    assert!(refused(media, "view#dot\n").1.contains("outside `@media`"));
    for owner in [
        "style Row:",
        "style row(faded: bool):",
        "atom row prefix=\"@\"",
    ] {
        let block = format!(
            "{owner}\n  :hover:\n    #dot:\n      opacity=0.8\n{}",
            row("", "view#dot\n")
        );
        let message = compile(&block).unwrap_err().message;
        assert!(
            message.contains("only in an element's own `:hover` block"),
            "{owner}: {message}"
        );
    }
}

#[test]
fn a_host_without_it_names_the_press_and_shows_the_resting_style_of_the_rest() {
    let files = crate::diagnostics::App::new("child-looks");
    let press = |rows: &str| row(&format!(":active:\n  #dot:\n{rows}"), "view#dot\n");
    let (fade, ink) = (
        press("    opacity=0.5\n"),
        press("    opacity=0.5\n    color=\"#ff0000\"\n"),
    );
    for (name, source, line, hosts) in [
        ("hover", row(FADE, "view#dot\n"), 0, &[][..]),
        ("fade", fade, 10, &["windows"]),
        (
            "ink",
            ink,
            10,
            &["ios", "android", "linux", "windows", "macos"],
        ),
    ] {
        let path = files.write(&format!("{name}.contract"), &source);
        for target in ["web", "ios", "android", "macos", "linux", "windows"] {
            let compiled = compile_path_ported_for_target(&path, target);
            if !hosts.contains(&target) {
                assert!(
                    compiled.is_ok(),
                    "{name} for {target}: {:?}",
                    compiled.err()
                );
                continue;
            }
            let errors = compiled.err().unwrap();
            assert_eq!(errors.len(), 1, "{errors:?}");
            let error = &errors[0];
            assert!(
                error.message.starts_with(&format!("`{target}` ")),
                "{error}"
            );
            // A host that takes the first row names the second.
            let some = target != "windows";
            assert_eq!(error.span.line, line + u32::from(some));
            let plan = compile(&source).unwrap();
            assert!(contract::check_plan_target(&plan, target, None, &path).is_err());
        }
    }
}

#[test]
fn a_host_that_shows_one_press_refuses_a_second_and_a_pair_of_factors() {
    let files = crate::diagnostics::App::new("child-presses");
    let name = |rows: &str| format!(":active:\n  #dot:\n    {rows}\n");
    let fade = name("opacity=0.5");
    let own = "view#dot:\n  :active:\n    opacity=0.2\n";
    let inner = format!("view:\n{}  view#dot\n", nested(&fade));
    for (file, parts, children, says) in [
        ("one", name("scale=0.5"), "view#dot scale=\"1 2\"\n", ""),
        ("own", fade.clone(), own, "shows one press on an element"),
        ("two", fade, inner.as_str(), "shows one press on an element"),
        (
            "pair",
            name("scale=\"0.5 2\""),
            "view#dot\n",
            "by one number",
        ),
        ("flip", name("scale=-1"), "view#dot\n", "from 0 up"),
        ("gone", name("scale=0"), "view#dot\n", ""),
    ] {
        let path = files.write(&format!("{file}.contract"), &row(&parts, children));
        for target in ["web", "ios", "android", "macos", "linux"] {
            let compiled = compile_path_ported_for_target(&path, target);
            if says.is_empty() || matches!(target, "web" | "macos") {
                assert!(
                    compiled.is_ok(),
                    "{file} for {target}: {:?}",
                    compiled.err()
                );
                continue;
            }
            let errors = compiled.err().unwrap();
            assert_eq!(errors.len(), 1, "{errors:?}");
            assert!(errors[0].message.contains(says), "{}", errors[0]);
            assert_ne!(errors[0].span.line, 0);
        }
    }
}

#[test]
fn a_row_behind_a_slash_and_a_dash_is_left_out() {
    let parts = ":hover:\n  opacity=0.5\n  /- scale=2\n  /- #dot:\n    scale=3\n  #dot:\n    opacity=0.8\n    /- scale=3\n";
    let plan = compile(&row(parts, "view#dot\n")).unwrap();
    let rows = looks(&plan)
        .into_iter()
        .map(|(_, _, node, rows)| (node, rows));
    let opacity = || vec![StyleId::Opacity];
    assert_eq!(rows.collect::<Vec<_>>(), [(0, opacity()), (1, opacity())]);
}

#[test]
fn a_named_child_formats_and_parses_the_same() {
    let source = row(
        ":hover:\n  opacity=0.9\n  #dot:\n    opacity = 0.8  scale=2\n  /- #dot:\n    scale=3\n",
        "view#dot\n",
    );
    let once = contract_syntax::fmt::format(&source).unwrap();
    assert_eq!(contract_syntax::fmt::format(&once).unwrap(), once);
    assert!(
        once.contains("        #dot:\n          opacity=0.8"),
        "{once}"
    );
    assert_eq!(
        compile(&once).unwrap().encode(),
        compile(&source).unwrap().encode()
    );
}

#[test]
fn a_shared_background_tracks_descendant_presses_only_on_hosts_that_paint_it() {
    let files = crate::diagnostics::App::new("shared-background");
    let source = r##"style Row:
  :has(:active):
    background-color="#b9ddff"
component App:
  state on = false
  action flip:
    on = !on
  view:
    row class=Row:
      button "One" press=flip
      button "Two" press=flip
"##;
    let path = files.write("app.contract", source);
    let plan = compile(source).unwrap();
    let copy = Plan::decode(&plan.encode()).unwrap();
    assert_eq!(looks(&copy), [(3, 0, 0, vec![StyleId::BackgroundColor])]);
    let formatted = contract_syntax::fmt::format(source).unwrap();
    assert!(formatted.contains(":has(:active):"), "{formatted}");
    assert_eq!(compile(&formatted).unwrap().encode(), plan.encode());
    for target in ["ios", "web", "android", "macos", "windows", "linux"] {
        let result = compile_path_ported_for_target(&path, target);
        if matches!(target, "ios" | "web") {
            assert!(result.is_ok(), "{target}: {:?}", result.err());
        } else {
            let errors = result.err().expect(target);
            assert_eq!(errors.len(), 1, "{errors:?}");
            let error = &errors[0];
            assert_eq!(error.span.line, 3);
            assert!(
                error.message.contains(":has(:active)") && error.message.contains("button"),
                "{error}"
            );
            assert!(contract::check_plan_target(&copy, target, None, &path).is_err());
        }
    }
    let both = source.replace(
        ":has(:active):",
        ":active:\n    opacity=0.5\n  :has(:active):",
    );
    let path = files.write("both.contract", &both);
    let errors = compile_path_ported_for_target(&path, "ios").err().unwrap();
    assert_eq!(errors.len(), 1, "{errors:?}");
    assert!(errors[0].message.contains("Keep `:has(:active)`"));
    assert!(compile_path_ported_for_target(&path, "web").is_ok());
    for (rows, id) in [
        ("opacity=0.5", "lower-state-row"),
        (
            "background-color=(on ? \"red\" : \"blue\")",
            "lower-state-literal",
        ),
        ("#dot:\n    opacity=0.5", "syntax-state"),
    ] {
        assert_eq!(
            refused(&format!(":has(:active):\n  {rows}"), "view#dot").0,
            id
        );
    }
}
