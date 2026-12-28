//! A `textarea` with `field-sizing="content"`: its height follows the value.

use super::{host, present, received, sample, Snapshot, VIEWPORT};
use exact_engine_api::{Engine, Event, Verdict};

#[test]
fn content_sized_textarea_publishes_the_editors_height_in_the_edit_revision() {
    let source = r#"component App:
  state draft = "A\nB"
  action edit(v: string):
    draft = v
  view:
    column align-items="flex-start":
      textarea aria-label="Composer" width="100%" font-size=16 min-height=20 max-height=58 value=draft input=edit placeholder="One\nTwo\nThree" field-sizing="content"
      text "After" font-size=16
"#;
    let plan = contract::compile(source).unwrap();
    let mut inputs = host(sample(80.));
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut engine = exact_core_engine::CoreEngine::new(plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    for (height, edit) in [
        (32., Some("x")),
        (20., Some("x\n")),
        (32., Some("")),
        (48., Some("one\ntwo\nthree\nfour")),
        (58., Some("abcdefghijklmnop")),
        (32., None),
    ] {
        present(&mut engine, &mut scene);
        let kids = &scene.item(scene.tables().roots[0]).unwrap().children;
        let field = kids[0];
        assert_eq!(scene.item(field).unwrap().node.height, height);
        assert_eq!(scene.item(kids[1]).unwrap().node.y, height);
        if let Some(text) = edit {
            assert_eq!(
                engine.post(Event::Text {
                    node: field,
                    text: text.into()
                }),
                Verdict::Queued
            );
            assert_eq!(engine.run(), Verdict::Accepted);
        }
    }
    assert_eq!(engine.resize(sample(f32::NAN)), Verdict::AppRefused);
    assert_eq!(engine.resize(sample(40.)), Verdict::Accepted);
    present(&mut engine, &mut scene);
    let kids = &scene.item(scene.tables().roots[0]).unwrap().children;
    assert_eq!(scene.item(kids[0]).unwrap().node.height, 58.);
    assert_eq!(scene.item(kids[1]).unwrap().node.y, 58.);
}

#[test]
fn content_sizing_measures_a_saved_value_when_a_region_opens() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    std::fs::write(
        dir.path().join("app.forma"),
        "forma palette\n\ntheme\n  content = light-dark(#FFFFFF, #222222)\n",
    )
    .unwrap();
    std::fs::write(&entry, r#"component App:
  state visible = false
  state draft = "A\nB"
  action open:
    visible = true
  action edit(v: string):
    draft = v
  view:
    column align-items="flex-start" background-color="content":
      button "Open" press=open
      if visible:
        textarea aria-label="Composer" value=draft input=edit field-sizing="content" rows=1 width="100%" padding=0 font-size=16
"#).unwrap();
    let plan = contract::compile_path(&entry).unwrap();
    let mut inputs = host(sample(80.));
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut engine = exact_core_engine::CoreEngine::new(plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let root = scene.tables().roots[0];
    let node = scene.item(root).unwrap().children[0];
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    received(&mut engine, &mut scene);
    let field = scene.item(root).unwrap().children[1];
    assert_eq!(scene.item(field).unwrap().node.height, 32.);
}

#[test]
fn content_sizing_refuses_fields_without_a_controlled_multiline_edit() {
    for declaration in [
        r#"textarea aria-label="Draft" field-sizing="content" value=draft change=edit"#,
        r#"textarea aria-label="Draft" field-sizing="content" input=edit"#,
        r#"textarea aria-label="Draft" field-sizing=mode value=draft input=edit"#,
        r#"input aria-label="Draft" field-sizing="content" value=draft input=edit"#,
    ] {
        let source = format!(
            r#"component App:
  state draft = ""
  state mode = "content"
  action edit(v: string):
    draft = v
  view:
    {declaration}
"#
        );
        let mut inputs = host(VIEWPORT);
        inputs.column = exact_core_plan::StyleColumn::Ios;
        let plan = contract::compile(&source).unwrap();
        let error = exact_core_engine::CoreEngine::new(plan, 1, inputs)
            .err()
            .expect(declaration);
        assert!(
            error.contains("value.style.field_sizing"),
            "{declaration}: {error}"
        );
    }
}
