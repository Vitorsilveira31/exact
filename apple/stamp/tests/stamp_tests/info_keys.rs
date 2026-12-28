//! Literal `Info.plist` keys of an app.
use super::*;

#[test]
fn a_stamped_app_carries_its_literal_info_plist_keys() {
    let manifest = HostPackManifest::default_for(SdkTarget::Device);
    let app = |keys: serde_json::Value| {
        let tmp = TempDir::new().unwrap();
        write_hello_app(
            tmp.path(),
            serde_json::json!({
                "name": "Hello",
                "app": { "id": "com.exact.hello", "name": "Hello" },
                "host": { "ios": { "infoPlist": keys } }
            }),
        );
        tmp
    };
    let good = app(serde_json::json!({ "SKIncludeConsumableInAppPurchaseHistory": true }));
    let result = classify_template(good.path(), SdkTarget::Device, &manifest);
    assert!(result.stampable, "{:?}", result.native_reasons);

    let keys = serde_json::json!({
        "Sdk": { "Name": "a & b", "On": true, "Off": false, "Items": [1, 2.5, "x"] }
    });
    let options = |keys| {
        let manifest = contract::Manifest {
            json: serde_json::json!({ "host": { "ios": { "infoPlist": keys } } }),
            ..contract::Manifest::default()
        };
        PlistOptions::minimal("com.example.shop", "Shop").with_manifest(&manifest)
    };
    let xml = render_info_plist(&options(keys).unwrap());
    let expected = "<key>Sdk</key><dict><key>Items</key><array><integer>1</integer>\
        <real>2.5</real><string>x</string></array><key>Name</key><string>a &amp; b</string>\
        <key>Off</key><false/><key>On</key><true/></dict>\n</dict></plist>";
    assert!(xml.contains(expected), "{xml}");
    let error = options(serde_json::json!({ "CFBundleIdentifier": "other" })).unwrap_err();
    assert!(error.message.contains("Set app.id"), "{error}");
}

/// The keys of the outermost dictionary of a generated property list.
fn top_level_keys(xml: &str) -> Vec<String> {
    let (mut depth, mut keys) = (0, Vec::new());
    for tag in xml.split('<').skip(1) {
        match tag.split('>').next().unwrap() {
            "dict" | "array" => depth += 1,
            "/dict" | "/array" => depth -= 1,
            "key" if depth == 1 => keys.push(tag["key>".len()..].to_owned()),
            _ => {}
        }
    }
    keys
}

#[test]
fn seeded_an_app_cannot_replace_a_key_that_the_ios_build_writes() {
    let text = || "x".to_owned();
    let mut most = PlistOptions::minimal("com.example.shop", "Shop");
    most.display_name = Some(text());
    most.alternative_names = vec![exact_apple_stamp::plist::AlternativeName {
        name: text(),
        pronunciation: None,
    }];
    most.device_family = vec![1, 2];
    most.orientations = vec![text()];
    most.user_interface_style = Some(text());
    most.app_accent = Some([1, 2]);
    most.accent_follows_dial = true;
    most.category = Some(text());
    most.query_schemes = vec![text()];
    most.url_schemes = vec![text()];
    most.protocol_routes = BTreeMap::from([(text(), text())]);
    most.authentication_schemes = vec![text()];
    most.allows_local_networking = true;
    most.local_network_usage = Some(text());
    most.high_refresh = true;
    most.game_mode = true;
    most.status_bar_hidden = true;
    most.asset_icon = Some(text());
    most.alternate_icons = vec![text()];
    most.app_fonts = vec![text()];
    most.live_activities = true;
    most.background_modes = vec![text()];
    most.background_task_identifiers = vec![text()];
    most.languages = vec![text()];
    most.sdk = Some(HostPackManifest::default_for(SdkTarget::Device).sdk);
    let written = top_level_keys(&render_info_plist(&most));
    assert!(written.len() > 40, "{written:?}");
    // An app's own list of languages replaces the derived one before rendering.
    let replaced = |key: &String| key != exact_module_schema::local::LOCALIZATIONS;
    for key in written.into_iter().filter(replaced) {
        let doc =
            serde_json::json!({ "host": { "ios": { "infoPlist": { (key.clone()): true } } } });
        let refused = exact_module_schema::local::info_keys(&doc, exact_module_schema::Target::Ios);
        assert!(refused.is_err(), "an app can replace {key}");
    }
}

#[test]
fn seeded_an_apple_bundle_declares_the_languages_of_the_app() {
    let app = TempDir::new().unwrap();
    let manifest = |extra: serde_json::Value| {
        let mut json = serde_json::json!({"app": {"id": "org.example.words", "name": "Words"}});
        json.as_object_mut()
            .unwrap()
            .extend(extra.as_object().unwrap().clone());
        write_hello_app(app.path(), json);
        contract::Manifest::read(app.path()).unwrap()
    };
    let plist = |manifest: &contract::Manifest| {
        PlistOptions::minimal("org.example.words", "Words")
            .with_manifest(manifest)
            .and_then(|opts| opts.with_languages(app.path(), manifest))
            .map(|opts| render_info_plist(&opts))
    };
    let declared = |tags: &[&str]| {
        let list: String = (tags.iter().map(|tag| format!("<string>{tag}</string>"))).collect();
        format!(
            "<key>CFBundleDevelopmentRegion</key><string>{}</string>\n\
             <key>CFBundleLocalizations</key><array>{list}</array>\n",
            tags[0]
        )
    };
    let own = |tags| serde_json::json!({"lang": "de", "host": {"ios": {"infoPlist": {"CFBundleLocalizations": tags}}}});

    let plain = plist(&manifest(serde_json::json!({}))).unwrap();
    assert!(!plain.contains("CFBundleDevelopmentRegion"), "{plain}");
    assert!(!plain.contains("CFBundleLocalizations"), "{plain}");
    let japanese = plist(&manifest(serde_json::json!({"lang": "ja"}))).unwrap();
    assert!(japanese.contains(&declared(&["ja"])), "{japanese}");
    let listed = plist(&manifest(own(["ja", "en"]))).unwrap();
    assert!(listed.contains(&declared(&["ja", "en"])), "{listed}");
    assert_eq!(listed.matches("CFBundleLocalizations").count(), 1);

    let strings = app.path().join("strings");
    fs::create_dir(&strings).unwrap();
    for name in ["ar", "en", "pt-BR"] {
        fs::write(strings.join(format!("{name}.json")), "{}").unwrap();
    }
    let tables = manifest(serde_json::json!({"lang": "de"}));
    let xml = plist(&tables).unwrap();
    assert!(xml.contains(&declared(&["en", "ar", "pt-BR"])), "{xml}");
    let based = plist(&manifest(serde_json::json!({"strings": {"base": "pt-BR"}}))).unwrap();
    assert!(based.contains(&declared(&["pt-BR", "ar", "en"])), "{based}");

    fs::write(strings.join("japanese language.json"), "{}").unwrap();
    let error = plist(&tables).unwrap_err();
    assert!(error.message.contains("BCP 47"), "{error}");
}

#[test]
fn only_an_accent_that_follows_a_dial_has_its_plist_key() {
    for follows in [true, false] {
        let options = exact_apple_stamp::plist::PlistOptions {
            accent_follows_dial: follows,
            ..Default::default()
        };
        let plist = exact_apple_stamp::plist::render_info_plist(&options);
        assert_eq!(
            plist.contains("<key>ExactAccentFollowsDial</key><true/>"),
            follows
        );
    }
}
