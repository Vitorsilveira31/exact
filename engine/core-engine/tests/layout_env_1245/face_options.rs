use super::*;

#[test]
fn symbols_and_capitals_inherit_while_texts_are_drawn_with_their_own_tightening() {
    let plan = compile(
        r#"component App:
  state selected = false
  action toggle:
    selected = !selected
  view:
    column width=300:
      button press=toggle aria-label="Toggle favourites" display="flex" testId="row" -exact-symbol-variant=(selected ? "fill" : "none"):
        image "symbol:star" testId="star"
        image "symbol:star-fill" testId="stated"
        image "symbol:star" testId="opted" -exact-symbol-variant="none"
      column -exact-symbol-variant=(selected ? "fill" : "none"):
        button appearance="auto" aria-label="Keep":
          image "symbol:sf/bell" testId="native"
      image "symbol:sf/wifi" testId="wifi" -exact-symbol-value=(selected ? 1 : 0)
      column font-variant-caps=(selected ? "all-small-caps" : "small-caps") -exact-allows-tightening="true":
        text "Read Later" testId="small" -exact-allows-tightening=(!selected)
        text "Read Later" testId="reset" font-variant-caps="normal" font-variant-numeric="tabular-nums"
        text "99" testId="goal" font-variant-numeric="tabular-nums" -exact-content-transition=(selected ? "numeric-countdown" : "numeric")
        text "Chapter 12" testId="figures" font-variant-numeric="tabular-nums"
        input value="Plain" aria-label="Plain" testId="field"
        input value="Small" aria-label="Small" testId="own" font-variant-caps="small-caps"
"#,
    );
    let mut inputs = host(sample_at(402., 874.).viewport());
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut links = exact_core_link::dynamic_images(inputs.column);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::selected(&plan, 1, inputs, links).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let button = node_id(&mut engine, "row");
    let wifi = node_id(&mut engine, "wifi");
    for selected in [false, true, false] {
        sync_snapshot(&mut engine, &mut scene);
        let (images, _) = engine.image_and_vector_rows().unwrap();
        let symbol = images.iter().find(|i| i.node == wifi).unwrap();
        let level = if selected { 1f32 } else { 0f32 };
        assert_eq!(symbol.source, "wifi");
        assert_eq!(symbol.symbol_value, level.to_bits() + 1);
        #[cfg(exact_canvas_images)]
        {
            let (style, _) = scene.row::<exact_scene::ImageStyle>(wifi).unwrap();
            assert_eq!(style.palette_count, symbol.symbol_value << 2);
        }
        for (id, plain, filled) in [
            ("star", "star", "star+fill"),
            ("stated", "star.fill", "star.fill"),
            ("opted", "star", "star"),
            ("native", "bell", "bell+fill"),
        ] {
            let node = node_id(&mut engine, id);
            let image = images.iter().find(|i| i.node == node).unwrap();
            assert_eq!(image.source, if selected { filled } else { plain }, "{id}");
        }
        #[cfg(exact_typography)]
        for (id, plain, changed) in [
            ("small", 1 << 1 | 2 << 4, 2 << 1 | 1 << 4),
            ("reset", 1, 1),
            ("goal", 3 | 1 << 6, 5 | 2 << 6),
            ("figures", 1 | 1 << 1, 1 | 2 << 1),
            ("field", 0, 0),
            ("own", 1 << 1, 1 << 1),
        ] {
            let node = node_id(&mut engine, id);
            let style = scene.row::<exact_scene::TextStyle>(node);
            assert_eq!(
                style.map_or(0, |(style, _)| style.numeric),
                if selected { changed } else { plain },
                "{id}"
            );
        }
        let node = node_id(&mut engine, "small");
        assert_eq!(
            scene.row::<exact_scene::Text>(node).unwrap().1,
            "Read Later"
        );
        engine.post(exact_engine_api::Event::Press { node: button });
        assert_eq!(engine.run(), Verdict::Accepted);
    }
}

#[test]
#[cfg(exact_typography)]
fn texts_are_drawn_with_the_new_numeric_transition_when_only_its_mode_changes() {
    let plan = compile(
        r#"component App:
  state selected = false
  action toggle:
    selected = !selected
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      text "99" testId="goal" -exact-content-transition=(selected ? "numeric" : "none")
      text "99" testId="timer" -exact-content-transition=(selected ? "numeric-countdown" : "numeric")
"#,
    );
    let mut inputs = host(sample_at(402., 874.).viewport());
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut links = exact_core_link::dynamic_images(inputs.column);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::selected(&plan, 1, inputs, links).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let button = node_id(&mut engine, "toggle");
    for mode in [0, 1, 0] {
        sync_snapshot(&mut engine, &mut scene);
        for (id, expected) in [("goal", mode), ("timer", mode + 1)] {
            let node = node_id(&mut engine, id);
            let style = scene.row::<exact_scene::TextStyle>(node);
            assert_eq!(style.map_or(0, |(s, _)| s.numeric >> 6), expected, "{id}");
        }
        engine.post(exact_engine_api::Event::Press { node: button });
        assert_eq!(engine.run(), Verdict::Accepted);
    }
}
