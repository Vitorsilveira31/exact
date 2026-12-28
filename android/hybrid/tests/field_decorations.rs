//! The painted ranges of a field in the bytes that the Android host receives (LLP 1114.007).

use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

const SOURCE: &str = r##"decoration mention color="light-dark(#d52052, #ff85ad)"
component App:
  state note = "hi @sam"
  state shown = true
  derive start = note.indexOf("@")
  derive marks = TextDecorations(value=note, spans=[TextDecorationSpan(name="mention", start=start, end=note.length)])
  action typed(value: string):
    note = value
  action hide:
    shown = false
  view:
    column:
      if shown:
        input value=note input=typed aria-label="Title" decorations=marks testId="title"
        textarea value=note input=typed aria-label="Note" decorations=marks testId="note"
      button "Hide" press=hide testId="hide"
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

#[test]
fn a_field_without_decorations_sends_no_paint() {
    let source = "component App:\n  state note = \"hi\"\n  action typed(value: string):\n    note = value\n  view:\n    input value=note input=typed aria-label=\"Note\"\n";
    let mut session = boot(source).unwrap();
    let delta = session.take_and_acknowledge_delta().unwrap();
    assert!(!delta.windows(4).any(|bytes| bytes == b"DECO"));
}

#[cfg(not(any(exact_core_product, exact_field_decorations)))]
#[test]
fn decorations_need_a_host_that_paints_them() {
    let error = boot(SOURCE).err().unwrap();
    assert!(error.contains("exact_field_decorations"), "{error}");
}

#[cfg(all(exact_native, exact_field_decorations, exact_android_canvas))]
mod wire;

#[cfg(all(exact_native, exact_field_decorations, exact_android_canvas))]
#[test]
fn paint_follows_the_text_the_scheme_and_the_field() {
    let mut session = boot(SOURCE).unwrap();
    let mut mirror = wire::Mirror::default();
    let mut next = |session: &mut Session| {
        let delta = session.take_and_acknowledge_delta().expect("a delta");
        mirror.apply(&delta);
        mirror.clone()
    };
    let find = |mirror: &wire::Mirror, id: &str| {
        let found = mirror.nodes.iter().find(|(_, node)| node.test_id == id);
        let (&id, node) = found.unwrap_or_else(|| panic!("missing `{id}`"));
        (id, node.generation)
    };
    // The scheme and the row that both fields have.
    let paint = |mirror: &wire::Mirror| {
        let (removals, rows) = mirror.decorations.clone().expect("a table of paint");
        assert!(removals.is_empty());
        let [title, note] = &rows[..] else {
            panic!("{rows:?}");
        };
        assert_eq!((title.1, &title.2), (note.1, &note.2));
        (note.1, note.2.clone())
    };

    let first = next(&mut session);
    // The bytes of a `FieldSpan`: its range, the bit for `color`, and that colour in each scheme.
    let words = |end: u32| {
        let words = [3, end, 1, 0xd520_52ff, 0xff85_adff, 0, 0].map(u32::to_le_bytes);
        exact_scene::exgl::encode_base64(words.as_flattened())
    };
    assert_eq!(paint(&first), (false, words(7)));

    let (note, generation) = find(&first, "note");
    assert!(session.text(first.revision, note, generation, "hi @samu".into(), 16));
    let typed = next(&mut session);
    assert_eq!(paint(&typed), (false, words(8)));

    assert!(session.set_dark(true));
    assert_eq!(paint(&next(&mut session)), (true, words(8)));

    let (hide, generation) = find(&typed, "hide");
    let mut fields = vec![find(&typed, "title").0, note];
    fields.sort_unstable();
    assert!(session.press(typed.revision, hide, generation, 48));
    assert_eq!(next(&mut session).decorations, Some((fields, vec![])));
}

/// Both kinds of field are painted for the scheme that their parent forces, not for the device's.
#[cfg(all(exact_native, exact_field_decorations, exact_android_canvas))]
#[test]
fn paint_follows_a_scheme_that_a_parent_forces() {
    let source = r##"decoration mention color="light-dark(#d52052, #ff85ad)"
component App:
  state note = "hi @sam"
  state tone = "dark"
  derive marks = TextDecorations(value=note, spans=[TextDecorationSpan(name="mention", start=3, end=7)])
  action typed(value: string):
    note = value
  action turn(next: string):
    tone = next
  view:
    column color-scheme=tone:
      input value=note input=typed color="light-dark(#111111, #eeeeee)" background-color="light-dark(#ffffff, #000000)" aria-label="Title" decorations=marks testId="title"
      textarea value=note input=typed color="light-dark(#111111, #eeeeee)" background-color="light-dark(#ffffff, #000000)" aria-label="Note" decorations=marks testId="note"
      button "Light" press=turn("light") testId="light"
      button "Dark" press=turn("dark") testId="dark"
"##;
    let mut session = boot(source).unwrap();
    let mut mirror = wire::Mirror::default();
    // The scheme that the canvas last heard for the ranges of each field.
    let mut painted = std::collections::HashMap::new();
    for (press, device, dark) in [
        ("", false, true),
        ("light", false, false),
        ("light", true, false),
        ("dark", true, true),
        ("light", false, false),
        ("dark", false, true),
    ] {
        session.set_dark(device);
        if !press.is_empty() {
            let id = mirror.by_test_id(press).unwrap();
            let revision = session.snapshot().header.revision;
            session.press(revision, id, mirror.nodes[&id].generation, 1);
        }
        while let Some(delta) = session.take_and_acknowledge_delta() {
            mirror.apply(&delta);
            let rows = mirror.decorations.take().map(|(_, rows)| rows);
            painted.extend(rows.into_iter().flatten().map(|row| (row.0, row.1)));
        }
        for name in ["title", "note"] {
            let id = mirror.by_test_id(name).unwrap();
            let field = &mirror.nodes[&id];
            let paint = if dark {
                [0xFFEE_EEEE, 0xFF00_0000]
            } else {
                [0xFF11_1111, 0xFFFF_FFFF]
            };
            let context = format!("{name} after {press:?} on a dark device: {device}");
            assert_eq!(field.field_dark, dark, "{context}");
            assert_eq!([field.text_color, field.background], paint, "{context}");
            assert_eq!(painted[&id], dark, "{context}");
        }
    }
}
