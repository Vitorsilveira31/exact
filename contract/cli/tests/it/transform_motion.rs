//! Keyframes of `transform` that every host plays as `translate`, `rotate` and `scale`
//! (LLP 1055.000 D5), and what a saved plan says to a host that lacks a look.
use exact_kernel_style::svg::{transform, TransformList};
use exact_motion::{Animation, FillMode, Keyframes, Property, Value};
use exact_plan::Plan;
use std::path::Path;

const MOVE: &str = r#"keyframes move:
  from transform="translate(10.1px, 4px) rotate(30deg) scale(1.5)" opacity=0
  40% transform="translate(-6px, 0) rotate(-0.25turn) scale(200%)"
  to transform="none" opacity=1
"#;
const ROWS: &str = r#"keyframes move:
  from translate="10.1px 4px" rotate="30deg" scale=1.5 opacity=0
  40% translate="-6px 0px" rotate="-90deg" scale=2
  to translate="0px 0px" rotate="0deg" scale=1 opacity=1
"#;

/// The keyframes `name` in the plan of an app that has `view` under its column.
fn keyframes(rules: &str, name: &str, view: &str) -> String {
    let source = format!("{rules}component App:\n  state on = true\n  action off:\n    on = false\n  action drop(key: string, before: string?):\n    on = false\n  action drag(bw: number, bh: number, pw: number, ph: number):\n    on = false\n  action release(x: number, y: number, scale: number, vx: number, vy: number, vs: number):\n    on = false\n  view:\n    column:\n      {view}\n");
    let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    let row = plan
        .keyframes
        .iter()
        .find(|row| plan.str(row.name) == name)
        .unwrap();
    plan.str(row.css).to_owned()
}

fn animation(css: &str) -> Animation {
    Animation {
        duration: 1.,
        fill: FillMode::Both,
        keyframes: Keyframes::parse(css).unwrap(),
        ..Animation::default()
    }
}

#[test]
fn a_canonical_transform_plays_as_the_individual_properties() {
    let view = "box animation=\"move 1s\"";
    let lowered = keyframes(MOVE, "move", view);
    let [ours, theirs] = [&lowered, &keyframes(ROWS, "move", view)].map(|css| animation(css));
    // The list itself, as CSS plays it.
    let list = animation("0%{transform:translate(10.1px,4px) rotate(30deg) scale(1.5)}40%{transform:translate(-6px,0px) rotate(-90deg) scale(2)}100%{transform:none}");
    for at in [0., 0.2, 0.4, 0.5, 0.7, 1.] {
        let read = |a: &Animation| {
            [Property::Translate, Property::Rotate, Property::Scale]
                .map(|p| a.sample(at, p, Value::four(0., 0., 0., 0.)).unwrap())
        };
        let rows = read(&ours);
        assert_eq!(rows, read(&theirs), "{at}");
        let [t, r, s] = rows;
        let shown = transform::mul(
            transform::translate(t.x as f32, t.y as f32),
            transform::mul(
                transform::rotate(r.x as f32),
                transform::scale(s.x as f32, s.y as f32),
            ),
        );
        let css = list.transform(at, &TransformList::default()).unwrap();
        for (a, b) in shown.iter().zip(css.matrix()) {
            assert!((a - b).abs() < 1e-4, "{at}: {shown:?} {:?}", css.matrix());
        }
    }
}

#[test]
fn a_transform_that_differs_from_the_properties_stays_a_list() {
    let up = "keyframes up:\n  from transform=\"translateY(8px)\"\n";
    let rule = |list: &str| format!("keyframes up:\n  from transform=\"{list}\"\n");
    let plain = "box animation=\"up 1s\"";
    let grow = format!("{up}keyframes grow:\n  to transform=\"scale(2)\"\n");
    let down = format!("{up}keyframes down:\n  to transform=\"translate(0, 9px)\"\n");
    let fade = format!("{up}keyframes fade:\n  to opacity=0\n");
    let wide = format!("{up}keyframes wide:\n  to scale=2\n");
    let hover = "column:\n        :hover:\n          #dot:\n            scale=2\n        box id=\"dot\" animation=\"up 1s\"";
    let list = "list id=\"rows\" virtualized=true height=200 reorderdrop=drop:\n        for row in [\"a\", \"b\"] key=row:\n          row reorderFor=\"rows\" height=40:\n            text row\n      box animation=\"up 1s\"";
    let drag = "column id=\"photo\" width=9 height=9 animation=\"up 1s\":\n        column transformDragFor=\"photo\" transformgeometry=drag transformrelease=release";
    for (rules, view, rows) in [
        (up, plain, true),
        (up, "rect animation=\"up 1s\"", true),
        (&fade, "box animation=\"up 1s, fade 1s\"", true),
        (&down, "box animation=\"up 1s\" -exact-exit-animation=\"down 1s\"", true),
        (&grow, "box animation=(on ? \"up 1s\" : \"grow 1s\")", true),
        (up, "box scale=2 animation=\"fade 1s\"", true),
        // Functions in another order, or with no property.
        (&rule("scale(2) translateY(8px)"), plain, false),
        (&rule("translateY(8px) translateY(8px)"), plain, false),
        (&rule("translateY(8px) skewX(3deg)"), plain, false),
        (&rule("none"), plain, false),
        (&format!("{} scale=2\n", up.trim_end()), plain, false),
        // Something else moves the box.
        (up, "box scale=2 animation=\"up 1s\"", false),
        (up, "box transform=\"rotate(5deg)\" animation=\"up 1s\"", false),
        (up, "box gesture=\"swipe(left)\" swipeleft=off animation=\"up 1s\"", false),
        (up, "button \"Go\" press=off appearance=\"none\" animation=\"up 1s\":\n        :active:\n          scale=0.9", false),
        (up, hover, false),
        (up, list, false),
        (up, drag, false),
        (&grow, "box animation=\"up 1s, grow 1s\"", false),
        (&grow, "box animation=\"up 1s\" -exact-exit-animation=\"grow 1s\"", false),
        (&wide, "box animation=\"up 1s, wide 1s\"", false),
        (up, "box animation=`up ${on ? 1 : 2}s`", false),
    ] {
        let (rules, view) = match view {
            _ if view.contains("fade") && !rules.contains("fade") => (fade.as_str(), format!("{view}\n      {plain}")),
            _ if view.starts_with("rect") => (rules, format!("svg width=9 height=9 viewBox=\"0 0 9 9\":\n        {view} width=9 height=9")),
            _ => (rules, view.to_owned()),
        };
        let css = keyframes(rules, "up", &view);
        assert_eq!(css.contains("translate:"), rows, "{view}: {css}");
        assert_eq!(css.contains("transform:"), !rows, "{view}: {css}");
    }
}

/// A list that has to stay one keeps the rules that play beside it lists too.
#[test]
fn a_rule_that_stays_a_list_keeps_its_partners() {
    let rules = "keyframes up:\n  from transform=\"translateY(8px)\"\nkeyframes down:\n  to transform=\"translateY(9px)\"\n";
    let view = "box animation=\"up 1s\" -exact-exit-animation=\"down 1s\"\n      box scale=2 animation=\"up 1s\"";
    for name in ["up", "down"] {
        let css = keyframes(rules, name, view);
        assert!(css.contains("transform:"), "{name}: {css}");
    }
}

#[test]
fn a_saved_plan_is_refused_for_the_looks_its_source_is() {
    let path = Path::new("app.contract");
    let sway = |rule: &str| {
        format!("keyframes k:\n  to {rule}\ncomponent App:\n  view:\n    box animation=\"k 1s\"\n")
    };
    let app = |view: &str| format!("component App:\n  state on = true\n  view:\n    {view}\n");
    let dialog = |rows: &str| {
        app(&format!(
            "dialog aria-label=\"Edit\":\n      ::backdrop:\n        {rows}\n      text \"Edit\""
        ))
    };
    for (source, refused) in [
        (sway("transform=\"skewX(5deg)\""), "ios android macos windows"),
        (sway("transform=\"scale(2) rotate(5deg)\""), "ios android macos windows"),
        (app("box transform=(on ? \"none\" : \"matrix(1, 0, 1, 1, 0, 0)\")"), "ios android macos windows"),
        (sway("transform=\"scaleY(0)\""), "windows"),
        (sway("scale=\"0.5 1\""), "windows"),
        (sway("transform=\"rotate(5deg) scale(2)\""), ""),
        (app("svg width=9 height=9 viewBox=\"0 0 9 9\":\n      rect width=9 height=9 transform=\"skewX(5deg)\""), ""),
        // Keyframes that stay a list, beside a function that no property has.
        (
            format!("keyframes up:\n  from transform=\"translateY(8px)\"\n{}", app("column:\n      box scale=2 animation=\"up 1s\"\n      box transform=\"skewX(5deg)\"")),
            "ios android macos windows",
        ),
        // Text that a condition compares is no list.
        (app("box transform=(`${on}` == \"skewX(5deg)\" ? \"none\" : \"scale(2) rotate(5deg)\")"), "ios android macos windows"),
        (app("box transform=(on ? \"skewX(5deg)\" : \"matrix(1, 0, 1, 1, 0, 0)\")"), "ios android macos windows"),
        (dialog("background-color=\"#00000066\""), ""),
        (dialog("backdrop-filter=\"blur(4px)\""), ""),
        (dialog("background-color=\"oklch(0.7 0.2 30)\""), "ios macos android linux windows"),
        (app("dialog aria-label=\"exact-backdrop-color\":\n      text \"Edit\""), ""),
    ] {
        let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
        let saved = Plan::decode(&plan.encode()).unwrap();
        for target in ["web", "ios", "android", "macos", "linux", "windows"] {
            let told = |map| {
                let errors = contract::check_plan_target(&saved, target, map, path).err();
                let errors = errors.unwrap_or_default().into_iter();
                errors.map(|e| (e.id, e.message)).collect::<Vec<_>>()
            };
            let authored = told(Some(&map));
            assert_eq!(told(None), authored, "{target}: {source}");
            let expected = refused.split(' ').any(|t| t == target);
            assert_eq!(!authored.is_empty(), expected, "{target}: {source}{authored:?}");
        }
    }
}

/// The colour of a saved dialog is the value of its key, whatever the app's own data says.
#[test]
fn a_saved_backdrop_colour_is_not_read_from_the_data_of_the_app() {
    for data in [
        r#"data-a=(on ? "exact-backdrop-color" : "b")"#,
        r#"data-a="exact-backdrop-color" data-b=on"#,
        r#"data-a="b" data-b=word(on) data-c=(name ?? "exact-backdrop-color") data-z="exact-backdrop-color""#,
    ] {
        for (color, refused) in [("oklch(0.7 0.2 30)", true), ("#00000066", false)] {
            let source = format!("fn word(on: bool) -> string = on ? \"exact-backdrop-color\" : \"b\"\ncomponent App:\n  state on = true\n  state name: string? = none\n  view:\n    dialog aria-label=\"Edit\" {data}:\n      ::backdrop:\n        background-color=\"{color}\"\n      text \"Edit\"\n");
            let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}\n{source}"));
            let saved = Plan::decode(&plan.encode()).unwrap();
            let told = contract::check_plan_target(&saved, "ios", None, Path::new("app.contract"));
            assert_eq!(told.is_err(), refused, "{source}{told:?}");
        }
    }
}
