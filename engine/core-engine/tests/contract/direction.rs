//! A direction that changes while the app runs.
use super::*;

/// A language that changes while the app runs leaves the scene that an app opened in that
/// language has: the same boxes, and the same direction on every control.
#[test]
fn a_changed_direction_publishes_the_scene_of_a_fixed_one() {
    use exact_engine_api::{Answered, Question};
    use exact_scene::{flag, Kind};
    let controls = [
        r#"button "Go" text-align="start" width=100"#,
        r#"button "Go" appearance="none" text-align="start" width=100"#,
        "button:\n          image \"symbol:forward-chevron\"\n          text \"Go\"",
        r#"input aria-label="Name" value=name input=rename"#,
        r#"textarea aria-label="Name" value=name input=rename rows=2"#,
        "select aria-label=\"Pick\" value=name change=rename:\n          option \"One\" value=\"one\"",
        r#"progress aria-label="Load" value=0.3"#,
        r#"input type="range" aria-label="Level" value=3 min=0 max=10"#,
        r#"input type="range" appearance="-exact-stepper" aria-label="Count" value=3 min=0 max=10 width=300"#,
        r#"input type="checkbox" role="switch" aria-label="On" checked=true"#,
        r#"a "Go" href="https://example.org" width=100"#,
        r#"text "Plain" width=100"#,
    ];
    let scene = |control: &str, first: bool, turn: bool| {
        let source = format!(
            r#"component App:
  state rtl = {first}
  state name = "one"
  action turn:
    rtl = !rtl
  action rename(v: string):
    name = v
  view:
    column width=300:
      button "Turn" testId="turn" press=turn
      column direction=(rtl ? "rtl" : "ltr"):
        {control}
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        if turn {
            let find = Question::Find {
                test_id: "turn".into(),
            };
            let Ok(Answered::Node(Some(node))) = engine.sync(find) else {
                panic!("no button")
            };
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            present(&mut engine, &mut scene);
        }
        let shown = |item: &exact_scene::Item| {
            let style = scene.row::<exact_scene::TextStyle>(item.node.node);
            format!("{:?} {style:?}", item.node)
        };
        let items = &scene.tables().items;
        // A host mirrors these by the flag on the control itself.
        for item in items.iter() {
            if let Some(Kind::Range | Kind::Switch | Kind::Select) = Kind::of(item.node.kind) {
                let marked = item.node.flags & flag::LAYOUTRTL != 0;
                assert_eq!(marked, first != turn, "{control}");
            }
        }
        items.iter().map(shown).collect::<Vec<_>>()
    };
    for control in controls {
        let (ltr, rtl) = (scene(control, false, false), scene(control, true, false));
        assert_ne!(ltr, rtl, "{control} has no direction");
        assert_eq!(scene(control, false, true), rtl, "{control}");
        assert_eq!(scene(control, true, true), ltr, "{control}");
    }
}

/// `with style` adds no element, so its text begins where text inside a box of that direction
/// does. A direction that the text writes itself wins over both.
#[test]
fn a_text_in_a_styled_scope_starts_where_an_inheriting_one_does() {
    let scene = |body: &str| {
        let source = format!("component App:\n  view:\n    column width=300:\n{body}");
        let plan = contract::compile(&source).unwrap();
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        let tables = scene.tables();
        let items = tables.items.iter();
        let mut texts = items.filter(|i| i.node.kind == exact_scene::Kind::Text as u32);
        let text = texts.next_back().unwrap().node;
        let style = scene.row::<exact_scene::TextStyle>(text.node);
        let rtl = text.flags & exact_scene::flag::LAYOUTRTL != 0;
        (rtl, style.map(|(s, _)| s.alignment))
    };
    for text in [
        r#"text "Plain" width=100"#,
        r#"text "Plain" width=100 text-align="start""#,
        r#"text "Plain" width=100 text-align="end""#,
        r#"text "Plain" width=100 direction="ltr""#,
        "button text-align=\"start\":\n          text \"Caption\"",
    ] {
        let inherited = scene(&format!("      view direction=\"rtl\":\n        {text}\n"));
        let styled = scene(&format!(
            "      with style(direction=\"rtl\"):\n        {text}\n"
        ));
        let own = text.contains("direction");
        assert_eq!(inherited.0, !own, "{text}");
        assert_eq!(styled, inherited, "{text}");
    }
}
