//! A `textarea markup="markdown"` in the bytes that the Android host receives, and the edits and
//! styles that its editor asks for (LLP 1045).

use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

#[cfg(all(exact_native, exact_markdown_field, exact_field_commands))]
const SOURCE: &str = r##"component App:
  state note = "# Plan"
  state markup = "markdown"
  state edits = 0
  action typed(value: string):
    note = value
  action bold:
    setSelectionRange("note", 2, 6)
    format("note", "bold")
    format("note", "link", "https://e.dev/é")
  action wrap:
    edits = edits + 1
    format("note", "bold")
    blur()
  action plain:
    markup = "none"
  view:
    column:
      textarea id="note" value=note input=typed markup=markup aria-label="Note" testId="note"
      textarea value=note input=typed aria-label="Source" testId="source"
      button "Bold" press=bold testId="bold"
      button "Wrap" press=wrap testId="wrap"
      text edits.toString()
      button "Plain" press=plain testId="plain"
"##;

fn boot(source: &str) -> Result<Session, String> {
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let plan = contract::compile(source).unwrap().encode();
    Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure)
}

#[cfg(not(any(exact_core_product, exact_markdown_field)))]
#[test]
fn a_markdown_field_needs_a_host_that_draws_it() {
    let source = r#"component App:
  state note = "a"
  view:
    column:
      textarea bind=note aria-label="Note" markup="markdown"
"#;
    let error = boot(source).err().unwrap();
    assert!(error.contains("exact_markdown_field"), "{error}");
}

#[cfg(all(exact_native, exact_markdown_field, exact_field_commands))]
mod wire;

#[cfg(all(exact_native, exact_markdown_field, exact_field_commands))]
#[test]
fn the_field_says_that_it_is_markdown_and_format_carries_its_text() {
    let mut session = boot(SOURCE).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let shows = |scene: &wire::Mirror, name| scene.nodes[&scene.by_test_id(name).unwrap()].markdown;
    assert!(shows(&scene, "note") && !shows(&scene, "source"));

    let press = |session: &mut Session, scene: &mut wire::Mirror, name| {
        let id = scene.by_test_id(name).unwrap();
        assert!(session.press(scene.revision, id, scene.nodes[&id].generation, 1));
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
    };
    press(&mut session, &mut scene, "bold");
    let field = scene.by_test_id("note").unwrap();
    // Each text follows the three rows of 24 bytes.
    assert_eq!(
        scene.reveals,
        [
            [field, 5, 2, 6, 0, 0],
            [field, 7, 72, 5, 0, 0],
            [field, 7, 77, 21, 0, 0]
        ]
    );
    assert_eq!(scene.formats, ["bold\n", "link\nhttps://e.dev/é"]);

    press(&mut session, &mut scene, "wrap");
    assert_eq!(
        scene.reveals,
        [[field, 7, 48, 5, 0, 0], [0, 4, 0, 0, 0, 0]],
        "an action that also changes the scene keeps its order"
    );

    press(&mut session, &mut scene, "plain");
    assert!(!shows(&scene, "note"), "markup turned off");
}

#[cfg(all(exact_native, exact_markdown_field))]
#[path = "../../../markdown/tests/commands/cases.rs"]
mod cases;

#[cfg(all(exact_native, exact_markdown_field))]
mod edits {
    use super::cases::CASES;
    use exact_android::fields::markdown::{format, rows, Formatted};
    use exact_markdown::Range;

    fn units(text: &str) -> Vec<u16> {
        text.encode_utf16().collect()
    }

    /// The text without its marks, and the UTF-16 offsets that they name.
    fn read(marked: &str) -> (Vec<u16>, Range) {
        let mut parts = marked.split('|').map(|part| units(part).len() as u32);
        let start = parts.next().unwrap();
        let inside = parts.next().unwrap();
        // One mark is a caret, and what follows it is the rest of the text.
        let end = parts.next().map_or(start, |_| start + inside);
        (units(&marked.replace('|', "")), Range::new(start, end))
    }

    fn applied(source: &[u16], selection: Range, edit: &Formatted) -> (Vec<u16>, Range) {
        let Some([start, end, a, b]) = edit.ranges else {
            return (source.to_vec(), selection);
        };
        let mut text = source.to_vec();
        text.splice(start as usize..end as usize, units(&edit.text));
        (text, Range::new(a, b))
    }

    #[test]
    fn a_command_is_one_replacement() {
        for [before, name, argument, after] in CASES {
            let (source, selection) = read(before);
            let edit = format(&source, selection, &[*name, *argument].join("\n"));
            assert_eq!(edit.ranges.is_none(), before == after, "{before} {name}");
            assert_eq!(
                applied(&source, selection, &edit),
                read(after),
                "{before} {name}"
            );
        }
    }

    #[test]
    fn a_block_moves_and_says_where() {
        let (source, selection) = read("one\n\nt|wo");
        let edit = format(&source, selection, "moveBlockUp\n");
        assert_eq!(applied(&source, selection, &edit), read("t|wo\n\none"));
        assert!(!edit.said.is_empty());
        let stuck = format(&source, selection, "moveBlockDown\n");
        assert!(stuck.ranges.is_none() && stuck.said == "Block is already last");
    }

    #[test]
    fn half_a_character_is_styled_around_and_never_rewritten() {
        let mut source = units("**a** ");
        source.push(0xd83d);
        assert_eq!(rows(&source).len(), 9, "two markers and the bold text");
        let edit = format(&source, Range::new(2, 3), "bold\n");
        assert_eq!(edit, Formatted::default());
    }

    /// `MarkdownFieldTest.kt` draws these rows.
    #[test]
    fn a_page_with_each_kind_of_mark_has_these_rows() {
        let page = include_str!("jvm/markdown-page.md");
        let text = units(page);
        let mut table = String::new();
        for row in rows(&text).chunks(3) {
            let [start, end, look] = [row[0], row[1], row[2]];
            let covered = String::from_utf16_lossy(&text[start as usize..end as usize]);
            table += &format!("{start} {end} {look} {covered:?}\n");
        }
        assert_eq!(table, include_str!("jvm/markdown-page.rows"));
    }
}
