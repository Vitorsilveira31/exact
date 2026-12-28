use super::*;

/// A platform whose accented letters need a line twice as tall.
struct Accents(Box<dyn exact_engine_api::StyledPlatform>);

impl exact_engine_api::StyledPlatform for Accents {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> exact_engine_api::Metrics {
        let mut metrics = self.0.measure(r);
        if r.runs.iter().any(|run| run.text.contains('è')) {
            metrics.height *= 2.;
        }
        metrics
    }
}

/// The size of the first button for each title it shows in turn: English, pressed, translated
/// to French and pressed again. The button after it starts where it ends.
fn faces(title: &str, attributes: &str) -> [[f32; 2]; 4] {
    reported_faces(title, attributes, [None; 4])
}

/// The host reports the width of the button that shows a symbol, as a whole.
fn report_face(engine: &mut exact_core_engine::CoreEngine, scene: &mut Snapshot, width: f32) {
    let symbol = engine.image_and_vector_rows().unwrap().0.remove(0);
    let report = exact_image_api::ImageSize {
        session: scene.header.session,
        revision: scene.header.revision,
        node: symbol.node,
        generation: scene.item(symbol.node).unwrap().node.generation,
        source: symbol.source,
        width,
        height: 34.,
    };
    assert_eq!(engine.image_sizes(&[report]), Verdict::Accepted);
    engine.run();
    while let Some(revision) = engine.take_revision().unwrap() {
        scene.apply(&revision).unwrap();
        engine.acknowledge(receipt(revision.header));
    }
}

/// The same for a host that reports the width of each button that shows a symbol as a whole.
fn reported_faces(title: &str, attributes: &str, widths: [Option<f32>; 4]) -> [[f32; 2]; 4] {
    let source = r#"component App:
  state shown = false
  state french = false
  derive hide = french ? "Masquer" : "Hide"
  derive reveal = french ? "Afficher le caractère" : "Reveal character"
  action toggle:
    shown = !shown
  action translate:
    french = !french
  view:
    row align-items="flex-start":
      button TITLE press=toggle ATTRIBUTES
      button "Next" press=translate
"#;
    let source = source
        .replace("TITLE", title)
        .replace("ATTRIBUTES", attributes);
    let plan = contract::compile(&source).unwrap();
    let mut inputs = host(sample(480.));
    inputs.platform = Box::new(Accents(inputs.platform));
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.set_native_button_sizing(true);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let row = scene
        .item(scene.tables().roots[0])
        .unwrap()
        .children
        .clone();
    let steps = [
        (None, "Reveal character", widths[0]),
        (Some(row[0]), "Hide", widths[1]),
        (Some(row[1]), "Masquer", widths[2]),
        (Some(row[0]), "Afficher le caractère", widths[3]),
    ];
    steps.map(|(press, title, width)| {
        if let Some(node) = press {
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            present(&mut engine, &mut scene);
        }
        let size = |scene: &Snapshot| {
            let [button, next] = [0, 1].map(|i| scene.item(row[i]).unwrap().node);
            assert_eq!(scene.name(row[0]).unwrap(), title);
            assert_eq!(button.x + button.width, next.x);
            [button.width, button.height]
        };
        let before = size(&scene);
        let Some(width) = width else {
            return before;
        };
        report_face(&mut engine, &mut scene, width);
        if press.is_some() && attributes.contains("titles") {
            assert_eq!(before, size(&scene), "{title} moves the next button");
        }
        size(&scene)
    })
}

#[test]
fn a_native_button_keeps_the_size_of_the_largest_title_it_names() {
    let title = "(shown ? hide : reveal)";
    let own = faces(title, "");
    let [reveal, hide, masquer, afficher] = own;
    assert!(hide[0] < masquer[0] && masquer[0] < reveal[0] && reveal[0] < afficher[0]);
    assert!(hide[1] == reveal[1] && masquer[1] < afficher[1]);
    // An empty list names no title.
    assert_eq!(faces(title, "-exact-sizing-titles=[]"), own);
    assert_eq!(
        faces(
            title,
            r#"-exact-sizing-titles=["Hide", "Reveal character"]"#
        ),
        [reveal, reveal, reveal, afficher]
    );
    // A computed list is measured again when one of its titles changes.
    let computed = "-exact-sizing-titles=[hide, reveal]";
    let kept = [reveal, reveal, afficher, afficher];
    assert_eq!(faces(title, computed), kept);
    assert_eq!(
        faces(title, &format!("{computed} width=200")).map(|face| face[0]),
        [200.; 4]
    );
    // The captions of two branches are one title at a time.
    let branches = "\n        if shown\n          text hide\n        else\n          text reveal";
    assert_eq!(faces("", &format!("{computed}{branches}")), kept);
}

#[test]
fn a_symbol_beside_the_titles_and_its_gap_count_once() {
    let symbol = "\n        image \"symbol:search\"\n        text (shown ? hide : reveal)";
    for direction in ["row", "column"] {
        let own = faces("", &format!("flex-direction=\"{direction}\"{symbol}"));
        let [reveal, hide, _, afficher] = own;
        assert!(hide[0] < reveal[0] && reveal[0] < afficher[0], "{own:?}");
        let titles = "-exact-sizing-titles=[hide, reveal]";
        let named = faces(
            "",
            &format!("flex-direction=\"{direction}\" {titles}{symbol}"),
        );
        assert_eq!(named, [reveal, reveal, afficher, afficher]);
    }
    // The symbol takes its place beside the text.
    let alone = faces("(shown ? hide : reveal)", "")[0][0];
    assert!(faces("", symbol)[0][0] > alone + 10.);
}

/// The size of the one button in `view`, before and after its press.
fn pressed(view: &str) -> [[f32; 2]; 2] {
    let source = format!(
        "component App:\n  state shown = \"\"\n  action show:\n    shown = \"Reveal character\"\n  view:\n    column align-items=\"flex-start\":\n{view}"
    );
    let plan = contract::compile(&source).unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(sample(480.))).unwrap();
    engine.set_native_button_sizing(true);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let node = scene.item(scene.tables().roots[0]).unwrap().children[0];
    let size = |scene: &Snapshot| {
        let button = scene.item(node).unwrap().node;
        [button.width, button.height]
    };
    let before = size(&scene);
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    present(&mut engine, &mut scene);
    [before, size(&scene)]
}

#[test]
fn a_changed_list_measures_a_button_whose_own_title_stays() {
    let button = |attributes: &str| pressed(&format!("      button {attributes} press=show\n"));
    let [own, wide] = button(r#"(shown == "" ? "Hide" : shown)"#);
    assert!(own[0] < wide[0]);
    assert_eq!(
        button(r#""Hide" -exact-sizing-titles=[shown]"#),
        [own, wide]
    );
    let emptied = r#""Hide" -exact-sizing-titles=(shown == "" ? ["Reveal character"] : [])"#;
    assert_eq!(button(emptied), [wide, own]);
}

#[test]
fn listed_titles_take_the_font_of_a_caption_that_is_still_blank() {
    let button = |titles: &str| {
        pressed(&format!(
            "      button press=show{titles}:\n        text shown font-size=32\n"
        ))
    };
    let [blank, filled] = button("");
    assert!(blank[0] < filled[0]);
    let titles = r#" -exact-sizing-titles=["Reveal character"]"#;
    assert_eq!(button(titles), [filled, filled]);
}

#[test]
fn a_caption_in_a_branch_reads_the_titles_from_its_row() {
    let [blank, filled] = pressed(
        r#"      for label in ["Reveal character"] key=label
        button press=show -exact-sizing-titles=[label, "Hide"]:
          if shown == ""
            text "Hide"
          else
            text label
"#,
    );
    assert_eq!(blank, filled);
}

#[test]
fn a_symbol_in_a_face_that_the_host_measures_counts_once() {
    let symbol = "\n        image \"symbol:search\"\n        text (shown ? hide : reveal)";
    // What the platform puts beside a title: its insets, the symbol and a distance of its own.
    let texts = faces("(shown ? hide : reveal)", "").map(|[width, _]| width + 27.);
    let own = reported_faces("", symbol, texts.map(Some));
    assert_eq!(own.map(|[width, _]| width), texts);
    let [reveal, _, _, afficher] = own;
    let titles = format!("-exact-sizing-titles=[hide, reveal]{symbol}");
    let named = reported_faces("", &titles, texts.map(Some));
    assert_eq!(named, [reveal, reveal, afficher, afficher]);
    // A host rounds each face up to its pixels.
    for rounding in [[0.2, 0.7, 0.1, 0.6], [0.7, 0.2, 0.6, 0.1]] {
        let mut faces = texts;
        faces
            .iter_mut()
            .zip(rounding)
            .for_each(|(w, more)| *w += more);
        let [a, b, c, d] = reported_faces("", &titles, faces.map(Some));
        assert_eq!([a, c], [b, d]);
        assert!((a[0] - reveal[0]).abs() <= 1. && (c[0] - afficher[0]).abs() <= 1.);
    }
}

#[test]
fn a_symbol_whose_title_is_still_blank_leaves_room_for_the_gap() {
    let width = |titles: &str| {
        let source = r#"component App:
  state title = ""
  action find:
    title = "Hide"
  view:
    row align-items="flex-start":
      button aria-label="Find" gap="6px" press=find TITLES
        image "symbol:search"
        text title
"#;
        let plan = contract::compile(&source.replace("TITLES", titles)).unwrap();
        let inputs = host(sample(480.));
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, inputs).unwrap();
        engine.set_native_button_sizing(true);
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        report_face(&mut engine, &mut scene, 40.);
        let row = scene.item(scene.tables().roots[0]).unwrap();
        scene.item(row.children[0]).unwrap().node.width
    };
    assert_eq!(width(""), 40.);
    let title = |title: &str| width(&format!(r#"-exact-sizing-titles=["{title}"]"#));
    let [hide, twice] = ["Hide", "HideHide"].map(title);
    assert_eq!(hide - (twice - hide), 40. + 6.);
}
