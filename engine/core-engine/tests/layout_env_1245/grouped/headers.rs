//! Section headers of a grouped list: their gap, their edge, their colour and their pinning.
use super::*;

#[test]
fn controller_sets_the_opening_gap_only_for_a_headerless_first_section() {
    for style in ["inset-grouped", "grouped"] {
        for (attrs, start) in [("", 0.), ("margin-top=12", 12.), ("class=Space", 7.)] {
            let plan = compile(&format!(
                r#"
routes nav:
  home "/"
style Space:
  margin-top=7
component App:
  state titled = false
  action toggle:
    titled = !titled
  view:
    main viewport-fit="cover" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}` position="absolute" inset=0 testId="owner":
          list listStyle="{style}" height=400 testId="list":
            section testId="first" {attrs}:
              header position="sticky" top=0 testId="label":
                if titled:
                  text "Mountains"
              row min-height=52:
                text "Mount Fuji"
            section testId="second":
              row min-height=52:
                text "Mount Everest"
          button "Toggle" testId="toggle" press=toggle
"#
            ));
            let mut engine =
                CoreEngine::new(&plan, 1, host(sample_at(466., 678.).viewport())).unwrap();
            engine.open("/").unwrap();
            let mut scene = Snapshot::default();
            sync_snapshot(&mut engine, &mut scene);
            let owner = mounted(&mut engine, &scene, "owner");
            let port = node_id(&mut engine, "list");
            let first = node_id(&mut engine, "first");
            let second = node_id(&mut engine, "second");
            let positions = |s: &Snapshot| {
                let a = s.window_frame(first).unwrap();
                let b = s.window_frame(second).unwrap();
                (a.1 - s.window_frame(port).unwrap().1, b.1 - a.1 - a.3)
            };
            let original = positions(&scene);
            assert_eq!(
                original,
                (if attrs.is_empty() { 35.328125 } else { start }, 35.)
            );
            let report = OwnerSample {
                width: 466.,
                height: 678.,
                cover: 1,
                safe_area: SafeAreaInsets {
                    top: 82.,
                    ..Default::default()
                },
            };
            for top in [35., 0., 35., -1., f32::NAN] {
                let margins = exact_engine_api::ControllerMargins {
                    left: 20.,
                    right: 0.,
                    first_section_top: top,
                };
                for repeat in [false, true] {
                    let pass = engine.viewport_layout_pass();
                    let result = engine.update_controller_native(
                        owner,
                        report,
                        None,
                        margins,
                        Default::default(),
                        Default::default(),
                    );
                    if !top.is_finite() || top < 0. {
                        assert_eq!(result, Verdict::AppRefused);
                        assert_eq!(engine.viewport_layout_pass(), pass);
                        break;
                    }
                    assert!(matches!(result, Verdict::Accepted | Verdict::Idle));
                    if repeat {
                        assert_eq!(engine.viewport_layout_pass(), pass);
                    }
                    sync_snapshot(&mut engine, &mut scene);
                    assert_eq!(
                        positions(&scene),
                        (if attrs.is_empty() { top } else { start }, original.1),
                        "{style} {attrs}, initial {original:?}"
                    );
                }
            }
            press_toggle(&mut engine);
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(positions(&scene), (start, original.1));
            let header = node_id(&mut engine, "label");
            let flags = scene.item(header).unwrap().node.flags;
            assert_ne!(flags & exact_scene::flag::STICKYTOPHEADER, 0);
            press_toggle(&mut engine);
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(
                positions(&scene),
                (if attrs.is_empty() { 35. } else { start }, original.1)
            );
            assert!(matches!(
                engine.update_owner(owner, Some(report)),
                Verdict::Accepted | Verdict::Idle
            ));
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(positions(&scene), original);
        }
    }
}

#[test]
fn pinned_section_headers_follow_the_resolved_top_edge() {
    let plan = compile(
        r#"
routes nav:
  home "/"
component App:
  state pinned = true
  action toggle:
    pinned = !pinned
  view:
    column flex=1:
      list listStyle="inset-grouped" height=200 testId="list":
        section:
          header position=(pinned ? "sticky" : "static") top=0 testId="first":
            text "First"
          row min-height=240:
            text "One"
        section:
          header testId="ordinary":
            text "Ordinary"
          row min-height=120:
            text "Two"
        section:
          header position="sticky" top=(pinned ? 12 : 0) testId="third":
            text "Third"
          row min-height=180:
            text "Three"
        section:
          header position="sticky" testId="automatic":
            text "Automatic"
          row min-height=130:
            text "Four"
      button "Toggle" testId="toggle" press=toggle
"#,
    );
    let mut inputs = host(sample_at(466., 678.).viewport());
    inputs.column = Column::Ios;
    let mut engine = CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut natural = None;
    for step in 0..3 {
        if step != 0 {
            press_toggle(&mut engine);
        }
        sync_snapshot(&mut engine, &mut scene);
        let frame = node_frame(&mut engine, &scene, "first");
        assert_eq!(frame, *natural.get_or_insert(frame));
        for (name, expected) in [
            ("first", step != 1),
            ("ordinary", false),
            ("third", step == 1),
            ("automatic", false),
        ] {
            let id = node_id(&mut engine, name);
            let flags = scene.item(id).unwrap().node.flags;
            assert_eq!(
                flags & exact_scene::flag::STICKYTOPHEADER != 0,
                expected,
                "{name} at step {step}"
            );
        }
    }
}

#[test]
fn grouped_headers_leave_ios_leading_to_the_host() {
    use std::{cell::Cell, rc::Rc};

    #[derive(Default, Clone)]
    struct Label(Rc<Cell<Option<(f32, Option<f32>)>>>);
    impl exact_engine_api::StyledPlatform for Label {
        fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> exact_engine_api::Metrics {
            let run = &r.runs[0];
            if run.text == "Heading" {
                self.0
                    .set(Some((run.style.font_size, run.style.line_height)));
            }
            exact_engine_api::Metrics::new(60., 20., 16.)
        }
    }

    for (outer, local, height) in [
        ("", "", None),
        (r#"line-height="36px""#, "", Some(36.)),
        (r#"line-height="36px""#, r#"line-height="38px""#, Some(38.)),
        ("", r#"font-size="-exact-body""#, Some(22.)),
    ] {
        let plan = compile(&format!(
            r#"
component App:
  view:
    column flex=1 {outer}:
      list listStyle="inset-grouped" height=300:
        section:
          header position="sticky" top=0 {local}:
            text "Heading"
          row:
            text "Row"
"#
        ));
        let label = Label::default();
        let at = |font| Viewport {
            width: 360.,
            height: 600.,
            font,
        };
        let mut inputs = host(at(17.));
        inputs.platform = Box::new(label.clone());
        let mut engine = uikit(&plan, inputs);
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(label.0.take(), Some((17., height)), "{outer} / {local}");
        assert_eq!(engine.resize(at(33.)), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        let larger = if local.contains("font-size") {
            Some(40.)
        } else {
            height
        };
        assert_eq!(label.0.take(), Some((33., larger)), "{outer} / {local}");
    }
}

#[test]
fn grouped_headers_inherit_the_host_label_colour() {
    // UIKit products can share the web metrics. Exercise AppKit's header
    // role on a plain section without requesting a platform card material.
    for (column, list, reference) in [
        (Column::Web, "inset-grouped", "-exact-secondary-label"),
        (Column::Ios, "inset-grouped", "-exact-secondary-label"),
        (Column::Mac, "plain", "-exact-label"),
    ] {
        let plan = compile(&format!(
            r#"
component App:
  view:
    column flex=1:
      list listStyle="{list}" height=420:
        section:
          header:
            text "Heading" testId="heading"
          row:
            text "Row"
        section:
          header position="sticky" top=0:
            text "Pinned" testId="pinned"
          row:
            text "Row"
        section:
          header:
            text "Override" color="red" testId="override"
          row:
            text "Row"
      text "Reference" color="{reference}" testId="reference"
      text "Red" color="red" testId="red"
"#
        ));
        let mut inputs = host(Viewport {
            width: 390.,
            height: 780.,
            font: 17.,
        });
        inputs.column = if column == Column::Web {
            Column::Ios
        } else {
            column
        };
        let mut engine = CoreEngine::product(&plan, 1, inputs, exact_core_link::dynamic(column))
            .unwrap_or_else(|err| panic!("{column:?} {err}"));
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let mut ink = |name| {
            let node = node_id(&mut engine, name);
            (
                scene
                    .row::<exact_scene::TextColour>(node)
                    .map(|(c, _)| (c.light, c.dark)),
                scene
                    .row::<exact_scene::ColourRoles>(node)
                    .map(|(c, _)| c.text),
            )
        };
        let expected = ink("reference");
        let red = ink("red");
        assert!(expected.0.is_some(), "{column:?}");
        if column == Column::Ios {
            use exact_kernel_style::style::roles;
            let role = roles::role(reference).and_then(roles::role_of).unwrap();
            assert_eq!(expected, (Some((role.light, role.dark)), None));
        }
        assert_ne!(expected, red);
        assert_eq!(ink("override"), red);
        assert_eq!(ink("heading"), expected, "{column:?}");
        assert_eq!(ink("pinned"), expected, "{column:?}");
    }
}

#[test]
fn moving_the_safe_edge_keeps_the_pinned_section_and_skips_its_rows() {
    for count in [8, 512] {
        let plan = compile(&format!(
            r#"
routes nav:
  home "/"
component App:
  view:
    main viewport-fit="cover" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}` width="100%" height="100%" testId="owner":
          list listStyle="inset-grouped" flex=1 min-height=0 box-sizing="border-box" padding-top="var(--exact-safe-area-inset-top, 0px)":
            section testId="section":
              header position="sticky" top=0 testId="heading":
                text "Landmarks"
              for i in range({count}) key=i:
                row min-height=44:
                  text "Result"
"#
        ));
        let mut engine = uikit(&plan, host(sample_at(466., 678.).viewport()));
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let id = mounted(&mut engine, &scene, "owner");
        let heading = node_id(&mut engine, "heading");
        let mut natural = None;
        for top in [106., 98., 47., 106.] {
            let report = OwnerSample {
                width: 466.,
                height: 678.,
                cover: 1,
                safe_area: SafeAreaInsets {
                    top,
                    ..Default::default()
                },
            };
            assert_eq!(
                engine.update_controller(id, report, None, [16., 16.]),
                Verdict::Accepted
            );
            if natural.is_some() {
                let work = engine.work().unwrap().1;
                assert!(
                    work.child_visits <= 6,
                    "{count} rows, {} visits",
                    work.child_visits
                );
                assert_eq!(work.host_measurements, 0);
            }
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(node_id(&mut engine, "heading"), heading);
            assert_ne!(
                scene.item(heading).unwrap().node.flags & exact_scene::flag::STICKYTOPHEADER,
                0
            );
            assert_eq!(node_frame(&mut engine, &scene, "section").1, top);
            let frame = node_frame(&mut engine, &scene, "heading");
            assert_eq!(frame, *natural.get_or_insert(frame));
        }
    }
}

#[test]
fn grouped_search_keeps_rows_under_header_motion() {
    let plan = compile(
        r#"
routes nav:
  home "/"
component App:
  view:
    main viewport-fit="cover" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0 testId="owner" display="flex" flex-direction="column":
          column flex=1 min-height=0 display="flex" flex-direction="column":
            list listStyle="inset-grouped" flex=1 min-height=0 testId="list" box-sizing="border-box":
              for k in range(64) key=k:
                section:
                  header position="sticky" top=0:
                    text "Landmarks"
                  for i in range(2) key=i:
                    link href="/" display="flex" align-items="center":
                      image "assets/thumb.jpg" width=48 height=48
                      column flex=1:
                        text "Mount Fuji"
                        text "Asia"
              section testId="end":
                row testId="last":
                  text "More results"
"#,
    );
    let mut engine = uikit(&plan, host(sample_at(466., 678.).viewport()));
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let owner = mounted(&mut engine, &scene, "owner");
    let mut end = None;
    for top in [106., 98., 47., 106.] {
        let report = OwnerSample {
            width: 466.,
            height: 678.,
            cover: 0,
            safe_area: SafeAreaInsets {
                top,
                ..Default::default()
            },
        };
        assert_eq!(
            engine.update_controller(owner, report, None, [16., 16.]),
            Verdict::Accepted
        );
        let work = engine.work().unwrap().1;
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_frame(&mut engine, &scene, "owner").1, top);
        assert_eq!(node_frame(&mut engine, &scene, "list").3, 678. - top);
        let section = node_frame(&mut engine, &scene, "end");
        assert!(section.1 > 64. * 2. * 52.);
        assert_eq!(section.2, 466.);
        assert_eq!(node_frame(&mut engine, &scene, "last").2, 434.);
        assert_eq!(*end.get_or_insert(section), section);
        assert_eq!(work.host_measurements, 0);
        assert!(
            work.child_visits <= 4,
            "{} visits at {top}",
            work.child_visits
        );
    }
}
