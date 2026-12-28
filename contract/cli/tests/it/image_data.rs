//! Which sources link the reader of raster data URLs (LLP 1240.003).

/// `VIEW` stands in a list of rows from a reply.
const APP: &str = r##"atom user link="user:"

type Photo = {
  id: string,
  at: number,
  url: string,
  faces: AtomFace[],
}

component App:
  state body = ""
  state dark = false
  state saved = []
  state kept = [AtomFace(source="", label="", icon="", title="", color="", backgroundColor="", direction="", ariaLabel="")]
  resource photos = loadPhotos() as shape Photo[] else empty()
  derive shown = photos.filter(p => p.at > 0)
  derive folder = dark ? "assets/dark" : "assets/light"
  derive chosen = dark ? body : "assets/a.png"
  derive faces = shown.map(p => FACE(p.url))
  action edit(v: string):
    kept = [FACE(v)]
    body = v
    dark = v == ""
    saved = [v]
  view:
    column:
      input value=body input=edit aria-label="Image URL"
      for p in shown key=p.id:
        VIEW

component Note(id: string, faces: AtomFace[] = []):
  state wide = false
  action resize:
    wide = !wide
  view:
    column:
      text id markup="markdown" atoms="user" atomFaces=faces
      button (wide ? "Smaller" : "Larger") press=resize
"##;

fn compile(view: &str) -> exact_plan::Plan {
    // `FACE(icon)` is an `AtomFace` with that icon.
    let face = |text: &str| {
        text.replace("FACE(", "AtomFace(source=\"[1](user:1)\", label=chosen, title=\"\", color=\"\", backgroundColor=\"\", direction=\"\", ariaLabel=\"\", icon=")
    };
    let app = face(&APP.replace("VIEW", view));
    let plan = contract::compile_at_tier(&app, contract::ComponentTier::Frames);
    plan.unwrap_or_else(|e| panic!("{view}: {e}"))
}

#[test]
fn a_source_links_the_data_url_reader_if_it_can_start_with_one() {
    for (source, linked) in [
        ("(p.url)", true),
        ("(chosen)", true),
        ("(`${chosen}/a.png`)", true),
        (r#"(dark ? "assets/a.png" : `da${p.id}`)"#, true),
        (r#"(dark ? "assets/a.png" : p.url)"#, true),
        // The condition reads the row, and neither result can be a data URL.
        (
            r#"(saved.includes(p.id) ? "symbol:bookmark-fill" : "symbol:bookmark")"#,
            false,
        ),
        (r#"(dark ? "assets/a.png" : `assets/${p.id}.png`)"#, false),
        ("(`assets/${p.at}.png`)", false),
        ("(`${p.at}.png`)", false),
        ("(`${folder}/${p.id}.png`)", false),
        ("(`data:image/svg+xml;base64,${p.id}`)", false),
    ] {
        for start in ["image ", r#"video "assets/a.mp4" poster="#] {
            let view = format!("{start}{source}");
            assert_eq!(contract::uses_image_data(&compile(&view)), linked, "{view}");
        }
    }
}

#[test]
fn an_atoms_icon_links_the_data_url_reader_if_it_can_start_with_one() {
    for (faces, linked) in [
        ("faces", true),
        ("kept", true),
        ("p.faces", true),
        ("(dark ? [] : p.faces)", true),
        (
            "shown.map(p => FACE(dark ? \"symbol:person\" : p.url))",
            true,
        ),
        ("shown.map(p => FACE(chosen))", true),
        ("[]", false),
        ("shown.map(p => FACE(`${folder}/${p.id}.png`))", false),
        ("shown.map(p => FACE(\"symbol:person\"))", false),
        (
            "shown.map(p => FACE(`https://cdn.example/${p.url}`))",
            false,
        ),
    ] {
        let view = format!("text p.id markup=\"markdown\" atoms=\"user\" atomFaces={faces}");
        assert_eq!(
            contract::uses_image_data(&compile(&view)),
            linked,
            "{faces}"
        );
    }
    // A component's prop takes its value from each use.
    for (faces, linked) in [("faces", true), (r#"[FACE("symbol:person")]"#, false)] {
        let closed = r#"Note(id=p.id, faces=[FACE("symbol:person")])"#;
        let plan = compile(&format!("{closed}\n        Note(id=p.id, faces={faces})"));
        assert_eq!(plan.component_defs.len(), 1);
        assert_eq!(contract::uses_image_data(&plan), linked, "a prop: {faces}");
    }
}
