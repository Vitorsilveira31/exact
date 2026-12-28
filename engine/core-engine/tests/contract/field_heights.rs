//! The height of a field and a text area on AppKit: the system's border around their lines, unless
//! the author replaces it.
use super::{find, host, present, Engine, Event, Snapshot, Verdict, VIEWPORT};
use exact_engine_api::{Metrics, StyledPlatform};
use exact_scene::text::Measurement;

/// Lines of 16 points, a border of 8 for a field and of 14 for a text area.
struct Editors;

impl StyledPlatform for Editors {
    fn measure(&self, r: &Measurement<'_>) -> Metrics {
        let lines = r.runs[0].text.split('\n').count() as f32;
        Metrics::new(100., 16. * lines, 12.)
    }
    fn measure_single_line_field(&self, _: &Measurement<'_>) -> Metrics {
        Metrics::new(100., 24., 16.)
    }
    fn measure_field(&self, r: &Measurement<'_>) -> Metrics {
        let bare = self.measure(r);
        Metrics::new(bare.width, bare.height + 14., bare.baseline + 7.)
    }
    fn measure_bare_field(&self, r: &Measurement<'_>) -> Metrics {
        self.measure(r)
    }
}

#[test]
fn a_field_and_a_text_area_have_room_for_the_border_of_the_system() {
    let source = r##"component App
  state room = 0
  action pad
    room = 8 - room
  view
    column width=400 align-items="start"
      input value="" aria-label="Plain" testId="field 24"
      input type="password" value="" aria-label="Secret" testId="password 24"
      input value="" padding=0 aria-label="No padding" testId="no-padding 24"
      input value="" height=20 aria-label="Fixed" testId="fixed 20"
      input value="" padding=8 aria-label="Padded" testId="padded 32"
      input value="" padding-left=8 aria-label="Left" testId="left 24"
      input value="" padding-top=3 aria-label="Top" testId="top 24"
      input value="" padding-bottom=12 aria-label="Bottom" testId="bottom 32"
      input value="" appearance="none" aria-label="Bare" testId="bare 16"
      input value="" border="1px solid #888888" aria-label="Bordered" testId="bordered 18"
      textarea value="" aria-label="Area" testId="area 46"
      textarea value="" rows=1 aria-label="One" testId="one 30"
      textarea value="" rows=5 aria-label="Five" testId="five 94"
      textarea value="" rows=5 appearance="none" aria-label="Bare five" testId="bare-five 80"
      textarea value="" padding=8 aria-label="Padded area" testId="padded-area 48"
      textarea value="" rows=5 padding=8 aria-label="Padded five" testId="padded-five 96"
      textarea value="" padding-left=8 aria-label="Left area" testId="left-area 46"
      textarea value="" padding-top=4 aria-label="Top area" testId="top-area 43"
      textarea value="" padding=0.5 aria-label="Thin area" testId="thin-area 46"
      input value="" padding=room aria-label="Changing" testId="changing"
      row align-items="baseline"
        text "Beside" testId="beside"
        input value="" aria-label="Beside" testId="baseline"
      button "Pad" press=pad testId="pad"
"##;
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    let inputs = exact_core_engine::HostInputs {
        platform: Box::new(Editors),
        ..host(VIEWPORT)
    };
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let cases = source.split("testId=\"").skip(1);
    let cases = cases.filter_map(|rest| rest.split_once('"')?.0.split_once(' '));
    let mut wrong = Vec::new();
    for (name, height) in cases {
        let node = find(&mut engine, &format!("{name} {height}")).unwrap();
        let got = scene.item(node).unwrap().node.height;
        if got != height.parse::<f32>().unwrap() {
            wrong.push(format!("{name}: {got}, not {height}"));
        }
    }
    assert!(wrong.is_empty(), "{wrong:#?}");

    let [field, text] = ["baseline", "beside"].map(|id| {
        let node = find(&mut engine, id).unwrap();
        scene.item(node).unwrap().node.y
    });
    assert_eq!(text - field, 4., "the baselines differ");
    for height in [24., 32., 24.] {
        let node = find(&mut engine, "changing").unwrap();
        assert_eq!(scene.item(node).unwrap().node.height, height);
        let node = find(&mut engine, "pad").unwrap();
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
    }
}
