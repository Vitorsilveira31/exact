//! The pills of a Markdown `text` in the bytes that the Android canvas receives (LLP 1045.000).

use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

const VIEWPORT: Viewport = Viewport {
    width: 390.0,
    height: 844.0,
    font: 16.0,
};

const SOURCE: &str = r##"atom who link="who:"
component App:
  state look = "checkmark"
  state shown = true
  state said = "nothing"
  derive faces = [AtomFace(source="[Sam](who:1)", label="Sam Lee", icon=`symbol:${look}`, title="", color="light-dark(#112233, #445566)", backgroundColor="", direction="", ariaLabel="")]
  action pressed(e: AtomEvent):
    said = `${e.kind} ${e.href} ${e.start.toString()} ${e.end.toString()}`
  action change:
    look = "search"
  action hide:
    shown = false
  view:
    column:
      if shown:
        text "A&amp;k [Sam](who:1) **now**" markup="markdown" atoms="who" atomFaces=faces atompress=pressed testId="ask"
      text said testId="said"
      button "Change" press=change testId="change"
      button "Hide" press=hide testId="hide"
"##;

fn boot(source: &str) -> Result<Session, String> {
    let plan = contract::compile(source).unwrap().encode();
    Session::boot(&plan, 1, VIEWPORT, SafeAreaInsets::default(), FixedMeasure)
}

#[test]
fn a_text_without_markdown_sends_no_pills() {
    let mut session = boot("component App:\n  view:\n    text \"Ask Sam\"\n").unwrap();
    let delta = session.take_and_acknowledge_delta().unwrap();
    assert!(!delta.windows(4).any(|bytes| bytes == b"ATOM"));
}

#[cfg(not(any(exact_core_product, exact_inline_atoms)))]
#[test]
fn faces_need_a_host_that_draws_them() {
    let error = boot(SOURCE).err().unwrap();
    assert!(error.contains("exact_inline_atoms"), "{error}");
}

#[cfg(all(
    not(exact_core_product),
    exact_native,
    exact_inline_atoms,
    exact_markdown_field
))]
#[test]
fn a_dynamic_host_refuses_the_atoms_of_a_markdown_field() {
    let source = r#"atom who link="who:"
component App:
  view:
    textarea value="[Sam](who:1)" markup="markdown" atoms="who" atomFaces=[] aria-label="To"
"#;
    let error = boot(source).err().unwrap();
    assert!(error.contains("prop.markup"), "{error}");
}

#[cfg(all(
    not(exact_core_product),
    exact_native,
    exact_inline_atoms,
    exact_atom_press
))]
#[test]
fn a_dynamic_host_refuses_atompress_on_a_plain_field() {
    let source = r#"atom at prefix="@"
component App:
  state said = ""
  action pressed(e: AtomEvent):
    said = e.source
  view:
    textarea value="@sam" atoms="at" atomFaces=[] atompress=pressed aria-label="To"
"#;
    let error = boot(source)
        .err()
        .expect("accepted a press on a field atom");
    assert!(
        error.contains("prop.atomFaces") && error.contains("`atompress`"),
        "{error}"
    );
}

#[cfg(all(exact_native, exact_markdown_labels, exact_android_canvas))]
mod wire;

/// Without pills, the host still receives a style for each run of the text.
#[cfg(all(exact_native, exact_markdown_labels, exact_android_canvas))]
#[test]
fn emphasis_needs_no_inline_atoms() {
    let source = r#"component App:
  state bold = true
  action move:
    bold = false
  view:
    column:
      text `${bold ? "**Café** au *lait*" : "Café au **lait**"}` markup="markdown" testId="label"
      button "Move" press=move testId="move"
"#;
    let mut session = boot(source).unwrap();
    let mut mirror = wire::Mirror::default();
    for expected in [
        vec![(4, 700, 0), (4, 400, 0), (4, 400, 1)],
        vec![(8, 400, 0), (4, 700, 0)],
    ] {
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        let find = |id: &str| mirror.nodes.iter().find(|(_, node)| node.test_id == id);
        let (label, node) = find("label").unwrap();
        let (_, rows) = mirror.atoms.clone().expect("the runs of the label");
        let [(id, false, wire)] = &rows[..] else {
            panic!("{rows:?}");
        };
        assert_eq!(id, label);
        assert_eq!(node.text, "Café au lait");
        // Length, size, weight, family, slope, figures and decoration of each run.
        let bytes: Vec<u8> = expected
            .iter()
            .flat_map(|&(length, weight, italic)| {
                [length, 16f32.to_bits(), weight, 0, italic, 0, 0]
            })
            .flat_map(u32::to_le_bytes)
            .collect();
        let runs = wire.lines().next().unwrap();
        assert_eq!(runs, exact_scene::exgl::encode_base64(&bytes));
        let (&button, node) = find("move").unwrap();
        session.press(mirror.revision, button, node.generation, 16);
    }
}

#[cfg(all(
    exact_native,
    exact_inline_atoms,
    exact_atom_press,
    exact_android_canvas
))]
#[test]
fn a_pill_follows_its_face_its_scheme_and_its_text() {
    const ATOM_PRESS: u32 = 62;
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
        (id, node.generation, node.text.clone())
    };
    let row = |mirror: &wire::Mirror, dark: bool| {
        let (removals, rows) = mirror.atoms.clone().expect("a table of pills");
        assert!(removals.is_empty());
        let [(node, scheme, wire)] = &rows[..] else {
            panic!("{rows:?}");
        };
        assert_eq!((*node, *scheme), (find(mirror, "ask").0, dark));
        wire.split_once('\n').unwrap().1.to_owned()
    };

    let first = next(&mut session);
    let (ask, generation, text) = find(&first, "ask");
    assert_eq!(text, "A&k Sam Lee now");
    let check = row(&first, false);
    let start = r#"[[4,7,"4.8 -1 4 "#;
    assert!(check.starts_with(start), "{check}");
    let paths = |name| exact_android::symbols::encode_symbol(name).unwrap();
    let drawn = |name| format!(r#",2,"{}","[Sam](who:1)","#, paths(name));
    assert!(check.contains(&drawn("checkmark")), "{check}");

    let value = "8 20 0\n[Sam](who:1)".to_owned();
    assert!(session.native_event(first.revision, ask, generation, ATOM_PRESS, value, 16));
    let said = next(&mut session);
    assert_eq!(find(&said, "said").2, "who who:1 8 20");
    assert_eq!(said.atoms, None);

    // Only the icon changes. The text and its box stay as they are.
    let (change, generation, _) = find(&said, "change");
    assert!(session.press(said.revision, change, generation, 32));
    let changed = next(&mut session);
    let search = row(&changed, false);
    assert_eq!(search, check.replace(&drawn("checkmark"), &drawn("search")));

    assert!(session.set_dark(true));
    let dark = next(&mut session);
    assert_eq!(row(&dark, true), search);

    let (hide, generation, _) = find(&dark, "hide");
    assert!(session.press(dark.revision, hide, generation, 48));
    assert_eq!(next(&mut session).atoms, Some((vec![ask], vec![])));
}

/// The editor of a plain field finds its own tokens, so it receives its tables and what each look
/// draws, with the room beside a label at two font sizes.
#[cfg(all(
    exact_native,
    exact_inline_atoms,
    exact_atom_press,
    exact_android_canvas
))]
#[test]
fn a_plain_field_sends_the_looks_of_its_pills() {
    let source = r##"atom mention prefix="@"
component App:
  state note = "hi @sam now"
  action typed(value: string):
    note = value
  view:
    textarea value=note input=typed atoms="mention" atomFaces=[AtomFace(source="@sam", label="Sam Lee", icon="symbol:checkmark", title="", color="", backgroundColor="", direction="", ariaLabel="")] aria-label="To" testId="to"
"##;
    let mut session = boot(source).unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let to = mirror.by_test_id("to").unwrap();
    assert_eq!(mirror.nodes[&to].text, "hi @sam now");
    let (_, rows) = mirror.atoms.clone().expect("a table of looks");
    let [(node, false, wire)] = &rows[..] else {
        panic!("{rows:?}");
    };
    assert_eq!(*node, to);
    let table: serde_json::Value = serde_json::from_str(wire).unwrap();
    let looks = table[2].as_array().unwrap();
    // The kind itself, then the face.
    assert_eq!(looks.len(), 2);
    let paths = exact_android::symbols::encode_symbol("checkmark").unwrap();
    assert_eq!(
        (&looks[1][4], &looks[1][5]),
        (&paths.into(), &"@sam".into())
    );
    let gap = |at: usize| {
        looks[1][at]
            .as_str()
            .unwrap()
            .split(' ')
            .nth(2)
            .unwrap()
            .parse()
    };
    assert_eq!((gap(2), gap(13)), (Ok(0f32), Ok(0.25f32)));

    let tables = [0, 1].map(|at| table[at].as_str().unwrap());
    let sam = r#"[[3,7,1,"Sam Lee","Sam Lee"]]"#;
    let whole: Vec<u16> = "hi @sam now".encode_utf16().collect();
    let mut half = whole.clone();
    // Half of an emoji takes the place of the `h`.
    half[0] = 0xD83D;
    for source in [whole, half] {
        assert_eq!(
            exact_android::fields::atoms(&source, tables[0], tables[1]),
            sam
        );
    }
}

#[cfg(all(
    exact_native,
    exact_inline_atoms,
    exact_atom_press,
    exact_android_canvas
))]
#[test]
fn a_pill_inside_a_paragraph_and_a_button_belongs_to_its_own_text() {
    const ATOM_PRESS: u32 = 62;
    let source = r#"atom who link="who:"
component App:
  state said = "nothing"
  action pressed(e: AtomEvent):
    said = e.href
  action outside:
    said = "button"
  view:
    column:
      text:
        text "By "
        text "[Sam](who:1)" markup="markdown" atoms="who" atomFaces=[] atompress=pressed testId="inner"
      button press=outside:
        text "[Lee](who:2)" markup="markdown" atoms="who" atomFaces=[] atompress=pressed testId="label"
      text said testId="said"
"#;
    let mut session = boot(source).unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let find = |mirror: &wire::Mirror, id: &str| {
        let (&id, node) = mirror
            .nodes
            .iter()
            .find(|(_, node)| node.test_id == id)
            .unwrap();
        (id, node.generation, node.text.clone())
    };
    let (_, rows) = mirror.atoms.clone().expect("a table of pills");
    let holders: Vec<u32> = rows.iter().map(|row| row.0).collect();
    assert_eq!(
        holders,
        [find(&mirror, "inner").0, find(&mirror, "label").0]
    );
    for (id, value, said) in [
        ("inner", "0 12 0\n[Sam](who:1)", "who:1"),
        ("label", "0 12 0\n[Lee](who:2)", "who:2"),
    ] {
        let (node, generation, _) = find(&mirror, id);
        let value = value.to_owned();
        assert!(session.native_event(mirror.revision, node, generation, ATOM_PRESS, value, 16));
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(find(&mirror, "said").2, said);
    }
}
