//! `lh` is the used line height of the element that a length is written on. A line height in `em` or
//! percent is a length of the element that states it, and a bare number is a multiple.
use super::super::{find, host, present, receipt, Engine, Event, Snapshot, Verdict, VIEWPORT};

const DEFINITIONS: &str = r#"component App
  state size = SIZE
  state leading = "normal"
  state nothing = ""
  action grow
    size = 30
  action space
    leading = "40px"
  view
    column width=220 font-size=size line-height=leading testId="list"
      text nothing min-height="2lh" line-clamp=2 testId="empty"
      text "Short" min-height="2lh" line-clamp=2 testId="short"
      text "A definition that wraps onto a second line" min-height="2lh" line-clamp=2 testId="wrapped"
      text "A definition that is not clamped takes the lines that it needs, here more than two" min-height="2lh" testId="taller"
      text "Short" min-height="calc(2lh + 4px)" testId="sum"
      view padding-top="1lh" font-size=10 line-height="normal" testId="own"
      button "Grow" testId="grow" press=grow
      button "Space" testId="space" press=space
"#;

fn heights(engine: &mut exact_core_engine::CoreEngine, scene: &Snapshot) -> Vec<f32> {
    ["empty", "short", "wrapped", "taller", "sum", "own"]
        .map(|id| {
            let node = find(engine, id).unwrap_or_else(|| panic!("{id}"));
            scene.item(node).unwrap().node.height
        })
        .to_vec()
}

fn opened(size: u32) -> (exact_core_engine::CoreEngine, Snapshot) {
    let source = DEFINITIONS.replace("SIZE", &size.to_string());
    let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}"));
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    (engine, scene)
}

/// The measurer answers one font size for a line, and 11 points for a character of 22.
#[test]
fn a_label_reserves_lines_of_its_own_font() {
    let (mut engine, mut scene) = opened(22);
    assert_eq!(
        heights(&mut engine, &scene),
        [44., 44., 44., 110., 48., 10.]
    );
    // The text stays, and a larger font reserves larger lines.
    let mut press = |engine: &mut exact_core_engine::CoreEngine, id| {
        let node = find(engine, id).unwrap();
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(engine, &mut scene);
        heights(engine, &scene)
    };
    let grown = press(&mut engine, "grow");
    assert_eq!(grown[..3], [60.; 3]);
    assert_eq!(grown[4..], [64., 10.]);
    let (mut fresh, scene_of_fresh) = opened(30);
    assert_eq!(grown, heights(&mut fresh, &scene_of_fresh));
    // A declared line height is the element's `lh`.
    let spaced = press(&mut engine, "space");
    assert_eq!([spaced[0], spaced[1], spaced[4]], [80., 80., 84.]);
}

const PLACES: &str = r#"component App
  view
    column align-items="stretch" width=300 line-height="24px"
      row width=300 height=60 position="relative"
        view flex-basis="2lh" flex-grow=0 flex-shrink=0 testId="basis"
        view position="absolute" top="1lh" left="2lh" width=10 height=10 testId="offset"
      view padding-inline="1lh" margin-inline-start="1lh" testId="inline"
        view height=10 testId="inside"
      view height=10 margin-top="calc(space.md + 1lh)" testId="token"
      view height=10 margin-top="space.md" testId="after"
"#;

/// Every property that keeps the unit until layout resolves it there.
#[test]
fn a_line_is_the_elements_own_in_every_place() {
    let plan = contract::compile(PLACES).unwrap_or_else(|e| panic!("{e}"));
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let [basis, offset, inline, inside, token, after] =
        ["basis", "offset", "inline", "inside", "token", "after"].map(|id| {
            let node = find(&mut engine, id).unwrap();
            let node = scene.item(node).unwrap().node;
            [node.x, node.y, node.width]
        });
    assert_eq!(basis[2], 48.);
    assert_eq!(offset[..2], [basis[0] + 48., basis[1] + 24.]);
    assert_eq!([inline[0], inline[2]], [24., 300. - 24.]);
    assert_eq!([inside[0], inside[2]], [24., 300. - 24. - 48.]);
    let token_alone = after[1] - (token[1] + 10.);
    assert_eq!(token[1] - (inline[1] + 10.), token_alone + 24.);
}

/// A platform whose fonts have lines of `line` times the size, and whose editors have chrome.
struct Faces(std::rc::Rc<std::cell::Cell<f32>>);

impl exact_engine_api::StyledPlatform for Faces {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> exact_engine_api::Metrics {
        let size = r.runs[0].style.font_size;
        exact_engine_api::Metrics::new(size, size * self.0.get(), size)
    }
    fn measure_field(&self, r: &exact_scene::text::Measurement<'_>) -> exact_engine_api::Metrics {
        let size = r.runs[0].style.font_size;
        exact_engine_api::Metrics::new(size, size * self.0.get() + 20., size)
    }
}

/// A field's line is its font's, without the editor around it. Lines follow the reader's text
/// size and a face that arrives late.
#[test]
fn a_line_follows_the_font_and_not_the_editor() {
    let source = r#"component App
  view
    column align-items="start"
      input value="" aria-label="Code" font-size=10 width="10lh" testId="field"
      text "Named" font="-exact-body" min-height="3lh" testId="named"
      view font-size=10 padding-left="1lh" testId="box"
"#;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    let line = std::rc::Rc::new(std::cell::Cell::new(1.5));
    let inputs = exact_core_engine::HostInputs {
        platform: Box::new(Faces(line.clone())),
        ..host(VIEWPORT)
    };
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut sizes = |engine: &mut exact_core_engine::CoreEngine| {
        present(engine, &mut scene);
        let [field, named] = ["field", "named"].map(|id| {
            let node = find(engine, id).unwrap();
            scene.item(node).unwrap().node
        });
        [field.width, named.height]
    };
    let first = sizes(&mut engine);
    assert_eq!(first[0], 150.);
    let node = find(&mut engine, "box").unwrap();
    assert_eq!(engine.terminal_padding(node), Some([0., 0., 0., 15.]));
    // Layout is current before the next frame. A resize would solve every calculation again.
    line.set(2.);
    engine.set_layout_env_revision(1);
    assert_eq!(engine.terminal_padding(node), Some([0., 0., 0., 20.]));
    let larger = super::super::Viewport {
        font: 2. * VIEWPORT.font,
        ..VIEWPORT
    };
    assert_eq!(engine.resize(larger), Verdict::Accepted);
    let grown = sizes(&mut engine);
    assert_eq!(grown[0], 200.);
    assert!(grown[1] > first[1] / 1.5 * 2., "{first:?} {grown:?}");
}

/// A host that draws a box's inside itself gets the padding that layout resolved. The platform's
/// button does not inherit a line height, so its line is the normal one of its font.
#[test]
fn a_host_reads_the_padding_that_a_line_gives() {
    let source = r#"component App
  state pressed = false
  action press
    pressed = true
  view
    column line-height="20px" padding-left="1lh" padding-top=4 testId="box"
      button "Go" appearance="auto" press=press padding-left="2lh" testId="go"
"#;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    let inputs = exact_core_engine::HostInputs {
        platform: Box::new(Faces(std::rc::Rc::new(std::cell::Cell::new(1.5)))),
        ..host(VIEWPORT)
    };
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let node = find(&mut engine, "box").unwrap();
    assert_eq!(engine.terminal_padding(node), Some([4., 0., 0., 20.]));
    #[cfg(exact_native)]
    {
        let node = find(&mut engine, "go").unwrap();
        let (face, _) = scene.row::<exact_scene::ButtonFace>(node).unwrap();
        assert_eq!((face.inset_left, face.flags & 15), (48., 8));
    }
}

/// Children inherit the length that `em` or a percentage makes of the font size, and a number as
/// it is (CSS Inline 3 §4.2). The line heights are Chromium's.
#[test]
fn children_inherit_the_length_of_an_em_and_the_multiple_of_a_number() {
    // The value and how state writes it. Then the line of the box, and those of a child of 40 px
    // and of 10 px, with a box of 20 px and after it grows to 30 px.
    let table = [
        ("1.5", "n", [[30., 60., 15.], [45., 60., 15.]]),
        ("\"1.5em\"", "`${n}em`", [[30.; 3], [45.; 3]]),
        ("\"150%\"", "`${n * 100}%`", [[30.; 3], [45.; 3]]),
        ("\"24px\"", "`${n * 16}px`", [[24.; 3], [24.; 3]]),
    ];
    for (literal, live, expected) in table {
        for value in [literal, live] {
            let source = format!(
                r#"component App
  state n = 1.5
  state size = 20
  action grow
    size = 30
  view
    column font-size=size line-height={value}
      view height="1lh" testId="own"
      view height="1lh" font-size=40 testId="larger"
      view height="1lh" font-size=10 testId="smaller"
      button "Grow" testId="grow" press=grow
"#
            );
            let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}"));
            let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
            engine.open("/").unwrap();
            let mut scene = Snapshot::default();
            for lines in expected {
                // Lines in px stay as they are, and then there is no new frame.
                if let Some(revision) = engine.take_revision().unwrap() {
                    scene.apply(&revision).unwrap();
                    engine.acknowledge(receipt(revision.header));
                }
                let heights = ["own", "larger", "smaller"].map(|id| {
                    let node = find(&mut engine, id).unwrap();
                    scene.item(node).unwrap().node.height
                });
                assert_eq!(heights, lines, "{value}");
                let node = find(&mut engine, "grow").unwrap();
                assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                assert_eq!(engine.run(), Verdict::Accepted);
            }
        }
    }
}

/// Lines as high as their font without a line height, and one below zero with room between them.
struct Lines;
impl exact_engine_api::StyledPlatform for Lines {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> exact_engine_api::Metrics {
        let style = &r.runs[0].style;
        let font = style.font_size;
        let lines = r.runs[0].text.split('\n').count() as f32;
        let (line, gap) = match style.line_height {
            Some(both) if both < 0. => {
                let line = both.to_bits() >> 15 & 0xffff;
                let line = if line == 0 { font } else { line as f32 / 64. };
                (line, (both.to_bits() & 0x7fff) as f32 / 64.)
            }
            height => (height.unwrap_or(font), 0.),
        };
        exact_engine_api::Metrics::new(20., line * lines + gap * (lines - 1.), line)
    }
}

/// A text style brings a line height, and the gap leaves that alone as well.
#[test]
fn a_gap_adds_room_to_the_lines_of_a_text_style() {
    let source = r#"component App
  state gap = 0
  action widen
    gap = 4
  view
    column
      column font="-exact-body" line-height=`-exact-gap(${gap}px)`
        text "One" testId="one"
        text "One\ntwo\nthree" testId="three"
        text "One\ntwo\nthree" font-size=34 testId="larger"
        text "One\ntwo\nthree" font-size="-exact-title1" testId="title"
        text "One\ntwo\nthree" line-height="24px" testId="own"
      column line-height=`-exact-gap(${gap}px)`
        text "One\ntwo\nthree" font-size="-exact-title1" testId="loose"
        text "One\ntwo\nthree" font="-exact-title1" testId="shorthand"
      column line-height=1.5
        text "One\ntwo\nthree" font-size=20 line-height=`-exact-gap(${gap}px)` testId="declared"
      button "Widen" testId="widen" press=widen
"#;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    let mut inputs = host(VIEWPORT);
    inputs.platform = Box::new(Lines);
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let ids = [
        "one",
        "three",
        "larger",
        "title",
        "own",
        "loose",
        "shorthand",
        "declared",
    ];
    let heights = |engine: &mut exact_core_engine::CoreEngine, scene: &Snapshot| {
        ids.map(|id| scene.item(find(engine, id).unwrap()).unwrap().node.height)
    };
    let without = heights(&mut engine, &scene);
    // iOS sets a body text of 16 px on lines of 21 px.
    assert_eq!(without[..2], [21., 63.]);
    let node = find(&mut engine, "widen").unwrap();
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    engine.run();
    scene
        .apply(&engine.take_revision().unwrap().unwrap())
        .unwrap();
    let with = heights(&mut engine, &scene);
    // A `font` starts a new line height and a declared one replaces the gap, as in CSS.
    let room = [0., 8., 8., 8., 0., 8., 0., 8.];
    for (i, id) in ids.iter().enumerate() {
        assert!(
            (with[i] - without[i] - room[i]).abs() < 0.1,
            "{id}: {with:?} {without:?}"
        );
    }
    assert_eq!(
        without[7], 60.,
        "the lines of the font replace the declared 1.5"
    );
}

/// `lh` is a line and the room after it.
#[test]
fn a_gap_leaves_a_line_the_height_of_its_font() {
    let source = r#"component App
  state gap = 4
  action widen
    gap = 6
  action close
    gap = 0
  view
    column font-size=20 line-height=`-exact-gap(${gap}px)`
      view height="1lh" testId="own"
      view height="1lh" line-height="normal" testId="own-font"
      column font-size=40
        view height="1lh" testId="larger"
        view height="1lh" line-height="normal" testId="larger-font"
        text "One\ntwo\nthree" testId="text"
      button "Widen" testId="widen" press=widen
      button "Close" testId="close" press=close
"#;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    let mut inputs = host(VIEWPORT);
    inputs.platform = Box::new(Lines);
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    // The font is 40 px, and a line without a height is as high as that.
    let measured = |gap: f32| 3. * 40. + 2. * gap;
    for (gap, next) in [(4., "widen"), (6., "close"), (0., "widen")] {
        let mut height = |id| {
            let node = find(&mut engine, id).unwrap();
            scene.item(node).unwrap().node.height
        };
        assert_eq!(height("own"), height("own-font") + gap);
        assert_eq!(height("larger"), height("larger-font") + gap);
        assert!(height("own-font") < height("larger-font"));
        assert_eq!(height("text"), measured(gap), "{gap}");
        let node = find(&mut engine, next).unwrap();
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
    }
}

/// No host links the lines for a word that the plan does not hold.
#[test]
fn a_gap_that_the_plan_cannot_foresee_leaves_the_line_height() {
    for (action, height) in [
        ("`${start}gap(4px)`", 20.),
        ("`-exact-gap(${room}px)`", 44.),
    ] {
        let source = format!(
            r#"component App
  state start = "-exact-"
  state room = 4
  state height = "20px"
  action open
    height = {action}
  view
    column font-size=40 line-height=height
      view height="1lh" testId="own"
      button "Open" testId="open" press=open
"#
        );
        let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}"));
        let mut inputs = host(VIEWPORT);
        inputs.platform = Box::new(Lines);
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        let own = find(&mut engine, "own").unwrap();
        assert_eq!(scene.item(own).unwrap().node.height, 20.);
        let node = find(&mut engine, "open").unwrap();
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        engine.run();
        if let Some(revision) = engine.take_revision().unwrap() {
            scene.apply(&revision).unwrap();
        }
        assert_eq!(scene.item(own).unwrap().node.height, height, "{action}");
    }
}

/// The length follows the font size that a text style or the reader's text size gives.
#[test]
fn a_line_in_ems_follows_a_text_style_and_the_readers_text_size() {
    let source = r#"component App
  view
    column
      column line-height="1.5em"
        view height="1lh" testId="body"
        view height="1.5em" testId="body-size"
      column font-size="-exact-title1" line-height="150%"
        view height="1lh" testId="title"
        view height="1.5em" testId="title-size"
"#;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut lines = |engine: &mut exact_core_engine::CoreEngine| {
        present(engine, &mut scene);
        let ids = ["body", "body-size", "title", "title-size"];
        let [body, body_size, title, title_size] = ids.map(|id| {
            let node = find(engine, id).unwrap();
            scene.item(node).unwrap().node.height
        });
        assert_eq!([body, title], [body_size, title_size]);
        [body, title]
    };
    let before = lines(&mut engine);
    let larger = exact_engine_api::Viewport {
        font: VIEWPORT.font * 2.,
        ..VIEWPORT
    };
    assert_eq!(engine.resize(larger), Verdict::Accepted);
    let after = lines(&mut engine);
    assert!(before[0] < before[1] && before[0] < after[0] && before[1] < after[1]);
}
