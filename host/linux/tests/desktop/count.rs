//! `Count` in a link of a grouped list, as the number in libadwaita's sidebar (LLP 1084).
use super::*;

const TITLE: &str = "Notes about the garden and all that grows in it";

/// The page with 128, then in the dark scheme, then with 7 and with zero.
fn frames() -> Vec<Frame> {
    let source = format!(
        r#"use Count from "exact:content"
component App:
  state unread = 128
  action read:
    unread = unread == 128 ? 7 : 0
  view:
    column width=240 height=400:
      button "Read" press=read testId="read"
      list listStyle="inset-grouped" flex=1:
        section:
          link href="https://example.com/notes" testId="notes":
            text "{TITLE}"
            Count(value=unread)
"#
    );
    let plan = lines::plan(&source);
    let links = api::window_links(&plan);
    let font = text::Font {
        row: 24.,
        edges: 0.,
        slider: 0.,
        round: true,
        theme: None,
    };
    let measure = Box::new(font.measurer());
    let host: Host = Host::boot_measured(plan, "/", (), (), (240, 400), links, measure).unwrap();
    let read = target(&host, "read");
    let events = [
        Action::Presented(1),
        Action::Appearance(appearance::System {
            dark: true,
            ..Default::default()
        }),
        Action::Presented(2),
        Action::Press(read),
        Action::Presented(3),
        Action::Press(read),
        Action::Presented(4),
        Action::End,
    ];
    replies(host, events)
}

#[test]
fn a_count_is_a_sidebar_badge_that_keeps_its_digits_and_leaves_at_zero() {
    let frames = frames();
    assert_eq!(frames.len(), 4);
    let (light, dark) = (0x00000652, 0xffffff66);
    let shown = [("128", light), ("128", dark), ("7", dark), ("", dark)];
    for (frame, (digits, fill)) in frames.iter().zip(shown) {
        let mut all = frame.controls.iter();
        let row = all.find(|c| c.meta.test_id.as_deref() == Some("notes"));
        let row = row.unwrap();
        assert_eq!(row.name, format!("{TITLE} {digits}").trim());
        let parts: Vec<_> = (frame.controls.iter())
            .filter(|c| c.parent == Some(row.target))
            .collect();
        // The row draws its chevron itself.
        let [title, badge] = parts.as_slice() else {
            assert_eq!((parts.len(), digits), (1, ""));
            continue;
        };
        assert_eq!(badge.title, digits);
        assert!(title.rect.x + title.rect.w <= badge.rect.x);
        let paint = badge.background.unwrap();
        // The worker puts the fill of the window's scheme in the light slot.
        assert_eq!(paint.background_light, fill);
        assert!(paint.top_left_x * 2. >= badge.rect.h as f32);
        // Bold white digits, five sixths of a title of 16, in a box 1.6 times as high.
        assert_eq!(badge.ink, Some(0xffffffff));
        assert_eq!(badge.style.unwrap().weight, 700);
        assert_eq!(badge.font.unwrap().round(), 13.);
        // 21.3, on whole pixels.
        assert!((21..=22).contains(&badge.rect.h), "{:?}", badge.rect);
        // One digit is a circle, and more digits widen it.
        let wider = badge.rect.w - badge.rect.h;
        assert_eq!(wider > 1, digits.len() > 1, "{:?}", badge.rect);
    }
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_window_draws_the_digits_in_the_middle_of_the_badge() {
    let mut state = opacity::window();
    for frame in frames().into_iter().take(3) {
        let mut parts = frame.controls.iter();
        let badge = parts.rfind(|c| ["128", "7"].contains(&c.title.as_str()));
        let (mut at, mut up) = (badge.unwrap().rect, badge.unwrap().parent);
        while let Some(c) = up.and_then(|t| frame.controls.iter().find(|c| c.target == t)) {
            (at.x, at.y, up) = (at.x + c.rect.x, at.y + c.rect.y, c.parent);
        }
        state.present(frame).unwrap();
        state.window.present();
        composition::wait_for_editor_frame(&state.window);
        let seen = opacity::shot(&state);
        // Away from the corners, where the card shows.
        let ink = |x: i32, y: i32| seen((at.x + x) as usize, (at.y + y) as usize)[0] > 230;
        let columns = (0..at.w).filter(|&x| (at.h / 3..at.h * 2 / 3).any(|y| ink(x, y)));
        let rows = (0..at.h).filter(|&y| (at.w / 3..at.w * 2 / 3).any(|x| ink(x, y)));
        let (columns, rows): (Vec<_>, Vec<_>) = (columns.collect(), rows.collect());
        for (drawn, size) in [(columns, at.w), (rows, at.h)] {
            let (before, after) = (drawn[0], size - 1 - drawn[drawn.len() - 1]);
            assert!(
                before >= 4 && (before - after).abs() <= 3,
                "{before} {after} of {size}"
            );
        }
    }
}
