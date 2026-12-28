//! The `::backdrop` of a dialog in the `EXDG` tail.
use super::dialog_tests::pump_all;
use super::wire::Mirror;
use exact_android::dialogs::DIALOG_TAIL_MAGIC;
use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

/// The app with its dialog open, and the deltas that opened it.
fn app(dialog: &str, rows: &str) -> (Session, Mirror, Vec<Vec<u8>>) {
    open(dialog, rows, "")
}

fn open(dialog: &str, rows: &str, state: &str) -> (Session, Mirror, Vec<Vec<u8>>) {
    let source = format!(
        r##"theme:
  veil="light-dark(#11223344, #aabbccdd)"
component App:
{state}  view:
    column:
      button "Ask" command="show-modal" commandfor="sure" testId="ask"
      dialog id="sure" {dialog} aria-label="Sure":
{rows}        text "Sure?"
        button "OK" command="close" commandfor="sure"
"##
    );
    let plan = contract::compile(&source).unwrap().encode();
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let session = Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure);
    let (mut session, mut scene) = (session.unwrap(), Mirror::default());
    pump_all(&mut session, &mut scene);
    let ask = scene.any_by_test_id("ask")[0];
    assert!(session.press(scene.revision, ask, scene.nodes[&ask].generation, 1));
    let opened = pump_all(&mut session, &mut scene);
    (session, scene, opened)
}

/// `DialogBackdropStub.kt` reads nothing between the root and the title, and the build links it
/// exactly when it leaves out `exact_dialog_backdrop`. That holds for the general engine too.
#[test]
fn a_dialog_row_has_a_backdrop_field_only_in_a_build_that_links_its_reader() {
    let (_, _, opened) = app("", "");
    let magic = DIALOG_TAIL_MAGIC.to_le_bytes();
    let tail = opened.iter().find_map(|delta| {
        let at = delta.windows(4).position(|word| word == magic)?;
        Some(&delta[at..])
    });
    // The magic and the count, two words, five bytes and the root.
    let mut title = vec![0; usize::from(cfg!(exact_dialog_backdrop))];
    title.extend(*b"\x04\0\0\0Sure");
    assert!(tail.unwrap()[25..].starts_with(&title));
}

#[cfg(all(exact_dialog_backdrop, exact_scene_admission))]
#[test]
fn an_open_dialog_carries_its_backdrop_in_the_scheme_that_it_shows() {
    let colour = "        ::backdrop:\n          background-color=\"veil\"\n";
    let both = &format!("{colour}          backdrop-filter=\"blur(8px)\"\n");
    let blur = "        ::backdrop:\n          backdrop-filter=\"blur(8px)\"\n";
    let (light, dark, host) = (0x4411_2233, 0xddaa_bbcc, 0x7300_0000);
    let eight = 8f32.to_bits();
    for (dialog, rows, expected) in [
        ("", colour, [Some([light, 0]), Some([dark, 0])]),
        ("", both, [Some([light, eight]), Some([dark, eight])]),
        ("color-scheme=\"dark\"", colour, [Some([dark, 0]); 2]),
        ("color-scheme=\"light\"", colour, [Some([light, 0]); 2]),
        ("", blur, [Some([host, eight]); 2]),
        ("", "", [None; 2]),
        // The system draws an alert and what is behind it.
        ("role=\"alertdialog\"", colour, [None; 2]),
    ] {
        let (mut session, mut scene, _) = app(dialog, rows);
        let shown = |scene: &Mirror| {
            let tail = scene.dialogs.as_ref().unwrap();
            assert_eq!(tail.open_stack.len(), 1);
            tail.dialogs[0].backdrop
        };
        assert_eq!(shown(&scene), expected[0], "{dialog} {rows}");
        session.set_dark(true);
        pump_all(&mut session, &mut scene);
        assert_eq!(shown(&scene), expected[1], "{dialog} {rows}, dark");
    }
}

#[cfg(exact_scene_admission)]
#[test]
fn the_panel_keeps_its_scheme_without_a_backdrop() {
    for (dialog, expected) in [
        ("", None),
        ("color-scheme=\"light\"", Some(false)),
        ("color-scheme=\"dark\"", Some(true)),
    ] {
        let (mut session, mut scene, _) = app(dialog, "");
        let scheme = |scene: &Mirror| scene.dialogs.as_ref().unwrap().dialogs[0].panel_dark;
        assert_eq!(scheme(&scene), expected, "{dialog}");
        session.set_dark(true);
        pump_all(&mut session, &mut scene);
        assert_eq!(scheme(&scene), expected, "{dialog}, dark");
    }
}

#[cfg(exact_scene_admission)]
#[test]
fn an_open_panel_sends_its_new_scheme() {
    let (mut session, mut scene, _) = open(
        "color-scheme=scheme",
        "        button \"Dark\" press=change testId=\"change\"\n",
        r#"  state scheme = "light"
  action change:
    scheme = "dark"
"#,
    );
    let scheme = |scene: &Mirror| scene.dialogs.as_ref().unwrap().dialogs[0].panel_dark;
    assert_eq!(scheme(&scene), Some(false));
    let button = scene.any_by_test_id("change")[0];
    assert!(session.press(scene.revision, button, scene.nodes[&button].generation, 2));
    pump_all(&mut session, &mut scene);
    assert_eq!(scheme(&scene), Some(true));
}
