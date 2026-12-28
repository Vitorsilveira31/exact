//! A `dl` with one title and one value, laid out and read as a grouped list's value cell.
use super::*;
use exact_core_plan::StyleColumn;
use exact_engine_api::Event;
use exact_scene::{Authored, Role};

const LONG: &str = "a small animal with fur, four legs and a tail that lives with people";

const APP: &str = r#"component App:
  state preview = "Cat"
  action save:
    preview = "Dog"
  action extend:
    preview = "a small animal with fur, four legs and a tail that lives with people"
  view:
    column:
      button "Save" press=save testId="save"
      button "Extend" press=extend testId="extend"
      list listStyle="inset-grouped":
        section:
          dl testId="plain":
            dt testId="plain-dt":
              text "Meaning" testId="plain-title"
            dd testId="plain-dd":
              text preview line-clamp=1 testId="plain-value"
          link href="/meaning" testId="linked":
            dl:
              dt testId="linked-dt":
                text "Meaning" testId="linked-title"
              dd testId="linked-dd":
                text preview line-clamp=1 testId="linked-value"
          row testId="led":
            image "symbol:settings" alt=""
            dl testId="led-pair":
              dt testId="led-dt":
                text "Meaning" testId="led-title"
              dd testId="led-dd":
                text preview line-clamp=1 testId="led-value"
          row:
            text "Meaning" testId="texts-title"
            text preview line-clamp=1 testId="texts-value"
          for name in ["One", "Two"] key=name:
            dl testId=name:
              dt:
                text name
              dd:
                text preview
"#;

struct App(CoreEngine, Snapshot);

impl App {
    fn open(plan: &Plan, column: StyleColumn, width: f32, font: f32) -> Self {
        let mut sample = sample_at(width, 844.);
        sample.font = font;
        let mut inputs = host(sample.viewport());
        inputs.column = column;
        let engine = if column == StyleColumn::Ios {
            grouped::uikit(plan, inputs)
        } else {
            CoreEngine::new(plan, 1, inputs).unwrap()
        };
        let mut app = Self(engine, Snapshot::default());
        app.0.open("/").unwrap();
        sync_snapshot(&mut app.0, &mut app.1);
        app
    }

    fn press(&mut self, id: &str) {
        let node = node_id(&mut self.0, id);
        assert_eq!(self.0.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(self.0.run(), Verdict::Accepted);
        sync_snapshot(&mut self.0, &mut self.1);
    }

    fn frame(&mut self, id: &str) -> (f32, f32, f32, f32) {
        node_frame(&mut self.0, &self.1, id)
    }

    fn name(&mut self, id: &str) -> String {
        let node = node_id(&mut self.0, id);
        self.1.name(node).unwrap()
    }

    fn hidden(&mut self, id: &str) -> bool {
        let node = node_id(&mut self.0, id);
        self.1
            .row::<Authored>(node)
            .is_some_and(|(row, _)| row.state & exact_scene::state::HIDDEN != 0)
    }

    /// Whether VoiceOver stops at a box whose contents are silent, by the rules of
    /// `passiveGroup` on UIKit and of `Snapshot.tier` on AppKit.
    fn apple_stop(&mut self, id: &str, column: StyleColumn) -> bool {
        let node = node_id(&mut self.0, id);
        let role = self.1.role(node).unwrap_or(Role::None);
        let scene: serde_json::Value =
            serde_json::from_str(include_str!("../../../../scene/tables/scene.json")).unwrap();
        let access = &scene["roles"][role as usize]["uikit"];
        match column {
            StyleColumn::Ios => access["named"] == true && access["element"] == false,
            _ => role != Role::None && self.1.row::<exact_scene::Label>(node).is_some(),
        }
    }
}

#[test]
fn a_pair_puts_its_value_at_the_far_edge_or_below_the_title() {
    let plan = compile(APP);
    for (column, width, font) in [
        (StyleColumn::Ios, 390., 17.),
        (StyleColumn::Ios, 390., 53.),
        (StyleColumn::Mac, 360., 13.),
        (StyleColumn::Mac, 900., 13.),
    ] {
        let mut app = App::open(&plan, column, width, font);
        for long in [false, true] {
            if long {
                app.press("extend");
            }
            if !(long && column == StyleColumn::Mac) {
                let texts = [app.frame("texts-title"), app.frame("texts-value")];
                let pair = [app.frame("plain-dt"), app.frame("plain-dd")];
                assert_eq!(pair, texts, "as two texts at {width}, {font}, {long}");
            }
            let below = column == StyleColumn::Ios && (long || font == 53.);
            for id in ["plain", "linked", "led"] {
                let row = app.frame(id);
                let title = app.frame(&format!("{id}-dt"));
                let value = app.frame(&format!("{id}-dd"));
                let at = format!("{id} at {width}, {font}, {long}: {row:?} {title:?} {value:?}");
                // The measuring host draws a letter half as wide as its size.
                assert!(title.2 >= 7. * font / 2., "the title keeps its words: {at}");
                assert_eq!(title.3, font, "the title keeps one line: {at}");
                if below {
                    assert_eq!(value.0, 0., "{at}");
                    assert!(value.1 >= title.1 + title.3, "{at}");
                } else {
                    assert!(value.0 >= title.0 + title.2, "{at}");
                    assert!(value.1 < title.1 + title.3, "{at}");
                }
            }
        }
    }
}

#[test]
fn a_pair_is_one_stop_that_follows_its_value() {
    let plan = compile(APP);
    for column in [StyleColumn::Ios, StyleColumn::Mac] {
        let mut app = App::open(&plan, column, 390., 17.);
        for value in ["Cat", "Dog", LONG] {
            match value {
                "Dog" => app.press("save"),
                LONG => app.press("extend"),
                _ => {}
            }
            assert_eq!(app.name("plain"), format!("Meaning, {value}"));
            assert_eq!(app.name("led-pair"), format!("Meaning, {value}"));
            assert_eq!(app.name("Two"), format!("Two, {value}"));
            // The link's chevron adds nothing.
            assert_eq!(app.name("linked"), format!("Meaning {value}"));
        }
        for id in ["plain", "led-pair", "Two"] {
            assert!(app.apple_stop(id, column), "{id}");
        }
        for id in ["plain", "led"] {
            assert!(app.hidden(&format!("{id}-title")), "{id}");
            assert!(app.hidden(&format!("{id}-value")), "{id}");
        }
    }
}

#[test]
fn a_name_or_role_of_the_author_adds_nothing() {
    for attr in [
        "aria-label=\"Word\"",
        "aria-labelledby=\"heading\"",
        "role=\"note\"",
    ] {
        let app = APP
            .replace(
                "dl testId=\"plain\"",
                &format!("dl {attr} testId=\"plain\""),
            )
            .replace(
                "      button \"Save\"",
                "      text \"Word\" id=\"heading\"\n      button \"Save\"",
            );
        let mut app = App::open(&compile(&app), StyleColumn::Ios, 390., 17.);
        assert!(
            !app.hidden("plain-title") && !app.hidden("plain-value"),
            "{attr}"
        );
        let node = node_id(&mut app.0, "plain");
        assert_ne!(app.1.role(node), Some(Role::Group), "{attr}");
        assert_ne!(app.1.name(node).as_deref(), Some("Meaning, Cat"), "{attr}");
    }
}

#[test]
fn a_pair_takes_the_alignment_of_its_row() {
    let row = "row testId=\"led\"";
    let title = "text \"Meaning\" testId=\"led-title\"";
    let tall = APP.replace(title, &format!("{title} font-size=30"));
    let offset = |source: &str| {
        let mut app = App::open(&compile(source), StyleColumn::Mac, 900., 13.);
        app.frame("led-dd").1 - app.frame("led-dt").1
    };
    let start = " align-items=\"flex-start\"";
    let started = tall.replace(row, &format!("{row}{start}"));
    assert!(offset(&tall) > 0.);
    assert_eq!(offset(&started), 0.);
    let pair = "dl testId=\"led-pair\"";
    let own = started.replace(pair, &format!("{pair} align-items=\"center\""));
    assert_eq!(offset(&own), offset(&tall));
}

/// UIListContentConfiguration.valueCell(), iPhone 17 Pro, iOS 27.0. The text
/// guides have these heights with and without the keyboard symbol. The grid
/// host normally uses the point size as the height of a line.
#[test]
fn a_stacked_value_uses_the_whole_row_below_the_symbol_and_title() {
    let plan = compile(
        r#"component App:
  view:
    list listStyle="inset-grouped":
      section:
        link href="/detail" testId="auto" requires="value-row":
          image "symbol:sf/keyboard" aria-hidden=true testId="symbol"
          dl:
            dt:
              text "Setup" testId="title"
            dd:
              text "Added" testId="value"
        link href="/detail" testId="direct" requires="value-row":
          image "symbol:sf/keyboard" aria-hidden=true testId="icon"
          text "Setup" testId="label"
          text "Added" testId="detail"
          image "symbol:forward-chevron" aria-hidden=true
        dl testId="plain":
          dt:
            text "Setup"
          dd:
            text "Added" testId="plain-value"
        link href="/detail" testId="long":
          image "symbol:sf/keyboard" aria-hidden=true testId="long-symbol"
          dl:
            dt:
              text "Setup for a long keyboard title" testId="long-title"
            dd:
              text "Added" testId="long-value"
"#,
    );
    for (font, line, y, height) in [
        (17., 20.33, 16., 52.),
        (28., 33.67, 52.67, 101.33),
        (53., 63.33, 82.33, 160.67),
    ] {
        let mut sample = sample_at(402., 900.);
        sample.font = font;
        let inputs = grid_host(sample.viewport(), Some(line));
        let mut app = App(
            grouped::with_row_inset(&plan, inputs, 16.),
            Snapshot::default(),
        );
        app.0.open("/").unwrap();
        sync_snapshot(&mut app.0, &mut app.1);
        for (row, value, leading) in [
            ("auto", "value", Some(("symbol", "title"))),
            ("direct", "detail", Some(("icon", "label"))),
            ("plain", "plain-value", None),
            ("long", "long-value", Some(("long-symbol", "long-title"))),
        ] {
            let row_id = node_id(&mut app.0, row);
            let mut origin = |id| {
                let mut node = node_id(&mut app.0, id);
                let (mut x, mut y) = (0., 0.);
                while node != row_id {
                    let frame = app.1.item(node).unwrap().node;
                    x += frame.x;
                    y += frame.y;
                    node = app.1.parent(node).unwrap();
                }
                (x, y)
            };
            let (x, top) = origin(value);
            if let Some((image, title)) = leading {
                let icon = origin(image);
                let label = origin(title);
                assert!(label.0 > icon.0);
                if font > 17. {
                    assert!(
                        (icon.1 - label.1).abs() < 1.,
                        "{row} {font} {icon:?} {label:?}"
                    );
                    assert_eq!(x, icon.0);
                    if row == "long" {
                        assert!(top > y + line - 1.);
                        continue;
                    }
                }
            }
            if row == "long" {
                continue;
            }
            if font > 17. {
                assert!((x - 16.).abs() < 0.1, "{row} {font} {x}");
            } else {
                assert!(x > 200.);
            }
            assert!(
                (top - y).abs() < if font > 17. { 0.1 } else { 1. },
                "{row} {font} {top}"
            );
            let h = app.frame(row).3;
            assert!((h - height).abs() < 0.1, "{row} {font} {h}");
        }
    }
}
