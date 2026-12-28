use super::*;

pub(super) fn catalogue() -> Store {
    let plan = contract::compile(
        r#"component App:
  view:
    link href="/" draggable=true dataTransfer=DataTransfer(files=["assets/a.png"], names=["First"]):
      text "Album"
"#,
    )
    .unwrap();
    let root = tempfile::tempdir().unwrap();
    let assets = root.path().join("assets");
    std::fs::create_dir(&assets).unwrap();
    for name in ["a.png", "b & c.png"] {
        std::fs::write(
            assets.join(name),
            include_bytes!("../../../../../apps/apple-images/assets/sample.png"),
        )
        .unwrap();
    }
    Store::new(&exact_linux_api::describe(root.path(), &plan, false).unwrap())
}

#[gtk4::test]
#[ignore = "needs an isolated GTK display"]
fn seeded_rich_advertises_only_the_public_formats() {
    let photos = catalogue();
    let offer = prepare(
        Some(PublicOffer::Card {
            text: "Card",
            html: "<img src='assets/a.png'>",
            pictures: Some("assets%2Fa.png\n"),
        }),
        &photos,
    )
    .unwrap();
    let formats = offer.formats().union_serialize_mime_types();
    assert!(formats.contain_mime_type("text/html"));
    assert!(formats.contain_mime_type("text/plain;charset=utf-8"));
    assert!(!formats.contain_mime_type("image/png"));
    let files = prepare(
        Some(PublicOffer::Files {
            paths: "assets%2Fa.png\n",
            names: "Photo\n",
        }),
        &photos,
    )
    .unwrap();
    let types = files.formats();
    assert!(types.contain_mime_type("text/uri-list"));
    assert!(!types.contain_mime_type("text/plain;charset=utf-8"));
    assert!(!types.contain_mime_type("text/html"));
    assert!(prepare(
        Some(PublicOffer::Card {
            text: "",
            html: "<img src='assets/a.png'>",
            pictures: Some("")
        }),
        &photos
    )
    .is_none());
}

#[gtk4::test]
#[ignore = "needs an isolated GTK display"]
fn seeded_private_offers_no_format_to_another_application() {
    let offer = prepare(None, &Store::default()).unwrap();
    let formats = offer.formats().union_serialize_mime_types();
    assert!(formats.mime_types().is_empty());
    assert!(formats.types().is_empty());
    for mime in ["text/plain", "text/plain;charset=utf-8", "x-exact/card"] {
        let stream = gio::MemoryOutputStream::new_resizable();
        let read = offer.write_mime_type_future(mime, &stream, glib::Priority::DEFAULT);
        assert!(glib::MainContext::default().block_on(read).is_err());
        assert_eq!(stream.data_size(), 0);
    }
}
