//! Fonts that an app declares and packs (LLP 1271.007 D4).
#![cfg(feature = "standard")]
#[cfg(windows)]
mod support;
use exact_plan::Plan;
use exact_windows_api::{admit, describe, encode, Art, Runner};
use exact_windows_app::check;

/// An app folder with the variable Inter of the web tests.
fn app(body: &str) -> (tempfile::TempDir, Plan) {
    with_font(r#"font "Inter" = "assets/Inter.ttf""#, body)
}

fn with_font(declaration: &str, body: &str) -> (tempfile::TempDir, Plan) {
    let folder = tempfile::tempdir().unwrap();
    let assets = folder.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    let inter = concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../../../web/tests/fixtures/InterVariable.ttf"
    );
    std::fs::copy(inter, assets.join("Inter.ttf")).unwrap();
    let entry = folder.path().join("app.contract");
    let source = format!(
        "{declaration}\n\ncomponent App:\n  view:\n    column align-items=\"start\" background-color=\"#ffffff\" color=\"#000000\":\n{body}"
    );
    std::fs::write(&entry, source).unwrap();
    let plan = contract::compile_path(&entry).unwrap_or_else(|e| panic!("{e}"));
    (folder, plan)
}

const CLOCK: &str = "      text(\"1:22:00\", font-family=\"Inter, system-ui\", font-size=64)\n";

#[test]
fn seeded_a_declared_font_travels_in_the_package() {
    let (folder, plan) = app(CLOCK);
    let described = describe(folder.path(), false).unwrap();
    assert_eq!(admit(&plan, &described).unwrap(), Runner::Standard);
    let mut art = Art::collect(folder.path(), &plan).unwrap();
    let file = std::fs::read(folder.path().join("assets/Inter.ttf")).unwrap();
    assert!(art.fonts["assets/Inter.ttf"] == file);
    let load = |art: &Art| {
        let bytes = encode(&described, &plan, art).unwrap();
        check(&bytes, Runner::Standard).map(|(_, _, page)| page.fonts.is_some())
    };
    assert_eq!(load(&art), Ok(true));
    art.fonts.clear();
    assert!(load(&art)
        .unwrap_err()
        .contains("no font `assets/Inter.ttf`"));
}

#[cfg(unix)]
#[test]
fn seeded_a_font_link_replaced_after_compilation_cannot_leave_the_app() {
    let (folder, plan) = app(CLOCK);
    let outside = tempfile::tempdir().unwrap();
    let path = folder.path().join("assets/Inter.ttf");
    let moved = outside.path().join("Inter.ttf");
    std::fs::rename(&path, &moved).unwrap();
    std::os::unix::fs::symlink(moved, path).unwrap();
    let result = Art::collect(folder.path(), &plan);
    assert!(result.is_err_and(|errors| errors[0].message.contains("assets/Inter.ttf")));
}

#[test]
fn seeded_a_file_that_is_no_font_is_refused_by_name() {
    let (folder, plan) = app(CLOCK);
    std::fs::write(folder.path().join("assets/Inter.ttf"), "wOF2").unwrap();
    let found = Art::collect(folder.path(), &plan).unwrap_err();
    assert!(found[0]
        .message
        .starts_with("`assets/Inter.ttf`: this file is not"));
}

#[test]
fn seeded_a_font_over_the_limit_is_refused_before_it_is_read() {
    let (folder, plan) = app(CLOCK);
    let path = folder.path().join("assets/Inter.ttf");
    let file = std::fs::File::options().write(true).open(&path).unwrap();
    let limit = 32 << 20;
    file.set_len(limit).unwrap();
    assert!(Art::collect(folder.path(), &plan).is_ok());
    file.set_len(limit + 1).unwrap();
    // The length alone is enough to refuse it.
    #[cfg(unix)]
    std::fs::set_permissions(&path, std::os::unix::fs::PermissionsExt::from_mode(0)).unwrap();
    let found = Art::collect(folder.path(), &plan).unwrap_err();
    assert!(found[0].message.contains("up to 32 MiB"), "{found:?}");
}

#[cfg(windows)]
mod drawn {
    use super::*;
    use crate::support::*;
    use exact_windows::Display;
    use exact_windows_app::Standard;

    fn page(body: &str) -> Display<Standard> {
        let (folder, plan) = app(body);
        painted_in(folder.path(), plan, 96)
    }

    /// The width of an element's box, and of the dark ink in it.
    fn widths(display: &Display<Standard>, name: &str) -> (i32, i32) {
        let [x, y, w, h] = bounds(display, name);
        let inked = |x: &i32| (y..y + h).any(|y| pixel(display, *x, y) & 255 < 128);
        let mut columns = (x..x + w).filter(inked);
        let first = columns.next().expect("ink");
        (w, columns.next_back().unwrap_or(first) + 1 - first)
    }

    #[test]
    fn seeded_a_packed_font_is_measured_and_painted() {
        let display = page(
            r#"      text "1:22:00" font-family="Inter, system-ui" font-size=64 testId="inter"
      text "1:22:00" font-family="Inter, system-ui" font-size=64 font-weight=700 testId="bold"
      row font-size=64:
        text "1111" font-family="Inter, system-ui" testId="ones"
        text "1111" testId="system"
      row font-size=64:
        text testId="mixed":
          text "1:22" font-family="Inter"
          text ":00" font-family="Inter"
"#,
        );
        // Core Text gives this text 201.6 and 216.1 in the same file, at an optical size of 32.
        for (name, wide) in [("inter", 202), ("bold", 216)] {
            let (measured, painted) = widths(&display, name);
            assert!((measured - wide).abs() <= 1, "{name}: {measured}");
            assert!(
                (measured - 14..=measured).contains(&painted),
                "{name}: {painted}"
            );
        }
        assert!((widths(&display, "mixed").0 - 202).abs() <= 1);
        // The clock widths can differ by just one pixel. The digit 1 is narrower in Inter.
        let inter = widths(&display, "ones");
        let system = widths(&display, "system");
        assert!(
            inter.0 < system.0 && inter.1 < system.1,
            "{inter:?} {system:?}"
        );
    }

    #[test]
    fn seeded_a_packed_regular_face_takes_inherited_bold_and_italic() {
        let (folder, plan) = with_font(
            "font \"Inter\":\n  400 = \"assets/Inter.ttf\"",
            r#"      column font-family="Inter" font-size=64 align-items="start":
        text "IIII" testId="regular"
        column font-style="italic" align-items="start":
          text "IIII" testId="italic"
        column font-weight=700 align-items="start":
          text "IIII" testId="bold"
          column font-style="italic" align-items="start":
            text "IIII" testId="both"
"#,
        );
        let display = painted_in(folder.path(), plan, 96);
        for (plain, italic) in [("regular", "italic"), ("bold", "both")] {
            let (width, upright) = widths(&display, plain);
            let (italic_width, slanted) = widths(&display, italic);
            assert_eq!(italic_width, width, "{italic}");
            assert!(slanted > upright + 2, "{italic}: {upright} {slanted}");
        }
        for (plain, bold) in [("regular", "bold"), ("italic", "both")] {
            assert!(
                count(&display, bold, 0) > count(&display, plain, 0),
                "{bold}"
            );
        }
    }

    #[test]
    fn seeded_a_character_that_the_font_lacks_comes_from_the_next_family() {
        let display = page(
            r#"      text "╬╬" font-family="Inter, monospace" font-size=64 testId="next"
      text "╬╬" font-family="monospace" font-size=64 testId="mono"
      text "字" font-family="Inter, monospace" font-size=64 testId="system"
"#,
        );
        assert_eq!(widths(&display, "next"), widths(&display, "mono"));
        // The system's fonts for Chinese and Japanese draw each character in a square.
        let (measured, painted) = widths(&display, "system");
        assert!(
            (63..=65).contains(&measured) && painted > 40,
            "{measured} {painted}"
        );
    }

    #[test]
    fn seeded_a_field_shows_its_text_in_the_packed_font() {
        let input = |family: &str| {
            format!("      input value=\"1:22:00\" aria-label=\"Time\" font-size=48 width=390 height=80 {family} testId=\"field\"\n")
        };
        let shown = |family: &str| widths(&page(&input(family)), "field").1;
        // Three quarters of the width at 64 pixels, less the space beside the outer digits.
        let inter = shown("font-family=\"Inter, system-ui\" border-width=0");
        let system = shown("border-width=0");
        assert!((136..=152).contains(&inter), "{inter}");
        assert_ne!(inter, system);
    }
}
