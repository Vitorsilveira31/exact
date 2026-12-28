use super::*;

#[test]
fn seeded_resource_inventory_refuses_replaced_files_and_unrelated_providers() {
    use verify::Entry;
    let record = |table: &'static [u8], value: Option<&'static [u8]>| {
        let mut receipt = Receipt::default();
        for (name, data) in [
            ("resources.arsc", Some(table)),
            ("res/layout/card.xml", value),
        ] {
            if let Some(data) = data {
                receipt
                    .record(&Entry {
                        name,
                        data,
                        uncompressed_len: data.len(),
                        method: 0,
                        crc: 0,
                    })
                    .unwrap();
            }
        }
        receipt
    };
    let modules = b"local/card";
    let mut reference = record(b"table", Some(b"view"));
    reference.modules = digest(modules);
    let receipt = serde_json::to_vec(&reference).unwrap();
    let verify = |r: Receipt| r.verify(Some(&receipt), Some(modules));
    verify(record(b"table", Some(b"view"))).unwrap();
    assert!(verify(record(b"other", Some(b"view"))).is_err());
    assert!(verify(record(b"table", Some(b"edit"))).is_err());
    assert!(verify(record(b"table", None)).is_err());
    assert!(record(b"table", Some(b"view"))
        .verify(Some(&receipt), Some(b"other"))
        .is_err());
    assert!(record(b"table", Some(b"view")).verify(None, None).is_err());
}

#[test]
fn an_app_icon_needs_no_library_inventory() {
    let verify = |names: &[&str]| {
        let mut receipt = Receipt::default();
        for &name in names {
            receipt.files.insert(name.into(), String::new());
        }
        receipt.verify(None, None)
    };
    let icon = [
        "resources.arsc",
        "res/drawable-nodpi-v4/exact_app_icon.png",
        "res/mipmap-anydpi-v26/exact_app_icon.xml",
        "res/drawable-nodpi-v4/exact_app_icon_paper.png",
        "res/mipmap-anydpi-v26/exact_app_icon_paper.xml",
        "res/drawable/exact_notification_icon.xml",
        "res/drawable/$exact_notification_icon__0.xml",
        "res/drawable-xhdpi-v4/exact_tv_banner.png",
        "res/raw/exact_sound_0123456789abcdef.wav",
        "res/xml/exact_network.xml",
    ];
    verify(&icon).unwrap();
    for other in [
        "res/layout/card.xml",
        "res/layout/exact_app_icon_paper.xml",
        "res/layout/exact_tv_banner.xml",
        "res/raw/exact_tv_banner.mp3",
    ] {
        assert!(verify(&[&icon[..], &[other]].concat()).is_err(), "{other}");
    }
}

#[test]
fn seeded_only_raw_resources_go_without_a_known_extension() {
    for (name, admitted) in [
        ("res/raw/registration", true),
        ("res/raw-pt/registration.binarypb", true),
        ("res/raw/vertex_shader.glsl", true),
        ("res/raw-v26/fragment_shader.glsl", true),
        ("res/raw/shader.other.glsl", false),
        ("res/layout/shader.glsl", false),
        ("res/raw/classes.dex", false),
        ("res/raw/info.other.binarypb", false),
        ("res/raw-/info", false),
        ("res/layout/card", false),
        ("res/layout/xml", false),
        ("res/layout/card.binarypb", false),
    ] {
        let entry = verify::Entry {
            name,
            data: b"value",
            uncompressed_len: 5,
            method: 0,
            crc: 0,
        };
        let recorded = Receipt::default().record(&entry);
        assert_eq!(recorded.is_ok(), admitted, "{name}: {recorded:?}");
    }
}

#[test]
fn preview_reads_only_the_declared_entries() {
    let mut apk = crate::hybrid_fixture::build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"table", 0),
            ("res/layout/card.xml", b"view", 0),
        ],
        false,
    );
    let counts = apk.len() - 14;
    apk[counts..counts + 4].copy_from_slice(&[2, 0, 2, 0]);
    let receipt = Receipt::preview(&apk, b"modules").unwrap();
    assert_eq!(receipt.files.len(), 1);
    assert!(receipt.files.contains_key("resources.arsc"));
}

#[test]
fn a_preview_holds_as_many_files_as_an_apk() {
    let names: Vec<_> = (0..8192)
        .map(|n| format!("res/layout/card_{n}.xml"))
        .collect();
    let mut entries = vec![("AndroidManifest.xml", &b"manifest"[..], 0)];
    entries.extend(names.iter().map(|name| (name.as_str(), &b"view"[..], 0)));
    let preview = |count| {
        let apk = crate::hybrid_fixture::build_zip(&entries[..count], false);
        Receipt::preview(&apk, b"modules")
    };
    assert_eq!(preview(8192).unwrap().files.len(), 8191);
    let error = preview(8193).err().unwrap();
    assert!(error.contains("The limit is 8192"), "{error}");
}

#[test]
fn only_a_nested_xml_resource_starts_with_a_dollar_sign() {
    for (name, admitted) in [
        ("res/drawable/$password__0.xml", true),
        ("res/animator-v21/$password__0.xml", true),
        ("res/drawable/$password__0.png", false),
        ("res/drawable/pass$word.xml", false),
        ("res/drawable/$$password.xml", false),
        ("res/drawable/$.xml", false),
        ("res/$drawable/password.xml", false),
    ] {
        let entry = verify::Entry {
            name,
            data: b"value",
            uncompressed_len: 5,
            method: 0,
            crc: 0,
        };
        let recorded = Receipt::default().record(&entry);
        assert_eq!(recorded.is_ok(), admitted, "{name}: {recorded:?}");
    }
}

#[test]
fn libraries_can_declare_a_styleable_of_the_same_name() {
    let values = tempfile::tempdir().unwrap();
    let file = |name: &str| values.path().join(name);
    let card = r#"<declare-styleable name="Card"><attr name="tint"/></declare-styleable>"#;
    let first = format!(
        r#"<resources><!-- Bar --><declare-styleable name="Bar">
  <attr name="android:text"/><attr name="hint" format="string"/>
</declare-styleable>{card}<string name="a">A</string></resources>"#
    );
    fs::write(file("aar_0_values.xml"), &first).unwrap();
    join_styleables(values.path()).unwrap();
    assert_eq!(fs::read_to_string(file("aar_0_values.xml")).unwrap(), first);
    assert!(!file("joined_styleables.xml").exists());

    let side = r#"<attr name="side"><enum name="left" value="0"/></attr>"#;
    let second = format!(
        r#"<resources><color name="b">#fff</color><declare-styleable name="Bar">{side}<attr
  name="hint"><!-- Shown first --></attr><attr name="android:text" format="string"/><attr name="tint"/><eat-comment/></declare-styleable></resources>"#
    );
    fs::write(file("aar_1_values.xml"), second).unwrap();
    // aapt2 reports a file that is not XML.
    fs::write(file("aar_2_values.xml"), "<resources>").unwrap();
    join_styleables(values.path()).unwrap();
    for (name, expected) in [
        (
            "aar_0_values.xml",
            format!(
                r#"<resources><!-- Bar --><attr name="hint" format="string"/>{card}<string name="a">A</string></resources>"#
            ),
        ),
        (
            "aar_1_values.xml",
            format!(r#"<resources><color name="b">#fff</color>{side}</resources>"#),
        ),
        ("aar_2_values.xml", "<resources>".into()),
        (
            "joined_styleables.xml",
            r#"<resources><declare-styleable name="Bar"><attr name="android:text"/><attr name="hint"/><attr name="side"/><attr name="tint"/></declare-styleable></resources>"#
                .into(),
        ),
    ] {
        assert_eq!(fs::read_to_string(file(name)).unwrap(), expected, "{name}");
    }
}
