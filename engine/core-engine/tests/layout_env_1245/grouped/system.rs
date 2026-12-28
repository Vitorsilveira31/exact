//! What a grouped list leaves to UIKit: the lines of its labels and the curve of its cards.

use super::*;
use std::{cell::Cell, rc::Rc};

/// The size and line height of the last text that the host measured with this name.
#[derive(Clone)]
struct Label(&'static str, Rc<Cell<Option<(f32, Option<f32>)>>>);
impl exact_engine_api::StyledPlatform for Label {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> exact_engine_api::Metrics {
        let run = &r.runs[0];
        if run.text == self.0 {
            self.1
                .set(Some((run.style.font_size, run.style.line_height)));
        }
        exact_engine_api::Metrics::new(60., 20., 16.)
    }
}

/// UIKit gives a section's footer the footnote with tight leading: 2 points less at every size.
#[test]
fn grouped_footers_take_the_tight_lines_of_uikit() {
    let footnote = exact_kernel_style::TEXT_STYLES.iter();
    let rows = |name| footnote.clone().find(|s| s.name == name).unwrap();
    let [plain, tight] = ["footnote", "list-footer"].map(rows);
    assert_eq!(plain.sizes, tight.sizes);
    for (plain, tight) in plain.ios_pitches.iter().zip(tight.ios_pitches) {
        assert_eq!(plain - tight, 2.);
    }
    for (outer, footer, text, at_17, at_53) in [
        ("", "", "", (13., 16.), (44., 50.)),
        (r#"line-height="36px""#, "", "", (13., 36.), (44., 36.)),
        ("", r#"font-size="-exact-body""#, "", (17., 22.), (53., 62.)),
        // The author's size keeps the proportion of the footer's lines.
        ("", "", "font-size=26", (26., 32.), (26., 26. * 50. / 44.)),
    ] {
        let plan = compile(&format!(
            r#"
component App:
  view:
    column flex=1 {outer}:
      list listStyle="inset-grouped" height=300:
        section:
          row:
            text "Row"
          footer {footer}:
            text "Footer" {text}
"#
        ));
        let label = Label("Footer", Rc::default());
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
        for (body, (size, line)) in [(17., at_17), (53., at_53)] {
            if body != 17. {
                assert_eq!(engine.resize(at(body)), Verdict::Accepted);
            }
            sync_snapshot(&mut engine, &mut scene);
            let (found, height) = label.1.take().unwrap();
            let height = height.unwrap();
            assert_eq!(found, size, "{outer} / {footer} / {text}");
            assert!((height - line).abs() < 0.001, "{height}, not {line}");
        }
    }
}

/// UIKit cuts a card's corners with the continuous curve. A `grouped` list has no corners there.
#[test]
fn only_an_inset_grouped_card_has_continuous_corners() {
    use exact_core_plan::{presentation::resolve_for, AdmissionHost::*};

    for (style, host, curved) in [
        ("inset-grouped", UIKit, 1),
        ("grouped", UIKit, 0),
        ("plain", UIKit, 0),
        ("inset-grouped", AppKit, 0),
    ] {
        let plan = compile(&format!(
            r#"
component App:
  view:
    list listStyle="{style}" height=300:
      section:
        row:
          text "Row"
"#
        ));
        let rows = resolve_for(&plan, None, host);
        let found = rows.iter().filter(|(_, row)| row.continuous).count();
        assert_eq!(found, curved, "{style}");
    }
}

#[test]
fn grouped_headers_leave_ios_leading_to_the_host() {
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
        let label = Label("Heading", Rc::default());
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
        assert_eq!(label.1.take(), Some((17., height)), "{outer} / {local}");
        assert_eq!(engine.resize(at(33.)), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        let larger = if local.contains("font-size") {
            Some(40.)
        } else {
            height
        };
        assert_eq!(label.1.take(), Some((33., larger)), "{outer} / {local}");
    }
}
