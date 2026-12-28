//! Literal `Info.plist` keys that an app sets for a native SDK.
use super::*;

const CONSUMABLES: &str = "SKIncludeConsumableInAppPurchaseHistory";

fn keys(host: &str, keys: Value) -> Result<BTreeMap<String, Value>, String> {
    let target = if host == "ios" {
        Target::Ios
    } else {
        Target::Macos
    };
    info_keys(
        &serde_json::json!({"host":{(host):{"infoPlist":keys}}}),
        target,
    )
}

#[test]
fn an_app_sets_the_keys_that_the_build_does_not_write() {
    for host in ["ios", "macos"] {
        let all = serde_json::json!({
            (CONSUMABLES):true, "Sdk~ipad":"a", "Limit":3, "Ratio":0.5,
            // The system knows no platform of this name, so this is a key of its own.
            "CFBundleName-acme":"a",
            "Servers":[{"name":"one","ports":[1, 2]}],
            // No grant writes this text, so apple.permissions has no use for it.
            "NSAppleMusicUsageDescription":"Plays your library."
        });
        assert_eq!(serde_json::json!(keys(host, all.clone()).unwrap()), all);
        for (value, message) in [
            (serde_json::json!([]), "must be an object"),
            (
                serde_json::json!({"Key":null}),
                "infoPlist.Key: use a string",
            ),
            (
                serde_json::json!({"Key":[{"a":null}]}),
                "infoPlist.Key: use a string",
            ),
            (serde_json::json!({"":true}), "use a string"),
            (serde_json::json!({"Key":"a\u{0}"}), "control characters"),
            (
                serde_json::json!({"Key":{"a\u{FFFF}":1}}),
                "control characters",
            ),
            (
                serde_json::json!({(LOCALIZATIONS):["en", "Japanese language"]}),
                "BCP 47 language tags",
            ),
            (serde_json::json!({(LOCALIZATIONS):"ja"}), "BCP 47"),
            (serde_json::json!({(LOCALIZATIONS):[]}), "BCP 47"),
            (serde_json::json!({"CFBundleLocalizations~ipad":"bad"}), "BCP 47"),
            (serde_json::json!({"CFBundleLocalizations-iphoneos":[]}), "BCP 47"),
            (
                serde_json::json!({"CFBundleDevelopmentRegion":"ja"}),
                "Set strings.base or lang",
            ),
            (
                serde_json::json!({"CFBundleIdentifier":"other"}),
                "Set app.id",
            ),
            (
                serde_json::json!({"CFBundleDisplayName~ipad":"Other"}),
                "Set app.name",
            ),
            (
                serde_json::json!({"CFBundleVersion-iphoneos":"2"}),
                "Set app.buildNumber",
            ),
            (
                serde_json::json!({"NSCameraUsageDescription":"Scan"}),
                "Grant device.camera and write the text in apple.permissions.NSCameraUsageDescription",
            ),
            (serde_json::json!({"ExactStartURL":"/"}), "Exact writes it"),
        ] {
            let error = keys(host, value).unwrap_err();
            assert!(error.contains(message), "{host}: {error}");
        }
    }
    let modes = serde_json::json!({"UIBackgroundModes":["fetch"]});
    let error = keys("ios", modes).unwrap_err();
    assert!(error.contains("device.bluetooth-background"), "{error}");
    let always = serde_json::json!({"NSLocationAlwaysAndWhenInUseUsageDescription":"Maps."});
    let error = keys("ios", always).unwrap_err();
    assert!(
        error.contains("Set geolocation in grants and apple.permissions.NSLocationWhenInUse"),
        "{error}"
    );
    let live = serde_json::json!({"NSSupportsLiveActivities":true});
    let error = keys("ios", live).unwrap_err();
    assert!(error.contains("Grant device.live-activities"), "{error}");
}

#[test]
fn seeded_ubiquitous_containers_name_only_the_container_of_the_grant() {
    let check = |host: &str, grants: &[&str], bundle: Option<&str>, value: Value| {
        let mut doc = serde_json::json!({
            "app": {"id": "org.example.reader"},
            "grants": grants,
            "host": {(host): {"infoPlist": {"NSUbiquitousContainers": value}}}
        });
        if let Some(id) = bundle {
            doc["host"]["ios"]["bundleId"] = id.into();
        }
        let target = if host == "ios" {
            Target::Ios
        } else {
            Target::Macos
        };
        info_keys(&doc, target)?;
        if host == "macos" {
            check_mac_containers(&doc, "org.example.reader")?;
        }
        Ok::<_, String>(())
    };
    let shows = |name: &str| serde_json::json!({(name): {"NSUbiquitousContainerName": "Books"}});
    let own = "device.icloud-documents";
    let shared = "device.icloud-documents iCloud.org.example.shared";
    for (grant, bundle, container) in [
        (own, None, "iCloud.org.example.reader"),
        (own, Some("org.example.phone"), "iCloud.org.example.phone"),
        (shared, None, "iCloud.org.example.shared"),
    ] {
        check("ios", &[grant], bundle, shows(container)).unwrap();
        let error = check("ios", &[grant], bundle, shows("iCloud.org.other")).unwrap_err();
        assert!(error.contains("names iCloud.org.other"), "{error}");
    }
    let raw = serde_json::json!({"host":{"macos":{"entitlements":{"com.apple.developer.icloud-services":["CloudDocuments"]}}}});
    let error = info_keys(&raw, Target::Macos).unwrap_err();
    assert!(error.contains("Remove host.macos.entitlements"), "{error}");
    // CloudKit alone gives the app no documents to show.
    for grants in [vec![], vec!["device.cloudkit iCloud.org.example.shared"]] {
        let error = check("ios", &grants, None, shows("iCloud.org.example.shared")).unwrap_err();
        assert!(error.contains(&format!("Add \"{shared}\"")), "{error}");
    }
    let error = check("ios", &[own], None, serde_json::json!("iCloud.a")).unwrap_err();
    assert!(error.contains("use an object"), "{error}");
    // Only a build knows the bundle ID that an unnamed grant stands for on the Mac.
    let doc = serde_json::json!({
        "app": {"id": "org.example.reader"}, "grants": [own],
        "host": {"macos": {"infoPlist": {"NSUbiquitousContainers": shows("iCloud.org.example.alt")}}}
    });
    info_keys(&doc, Target::Macos).unwrap();
    check_mac_containers(&doc, "org.example.alt").unwrap();
    assert!(check_mac_containers(&doc, "org.example.reader").is_err());
    check(
        "macos",
        &[own],
        Some("org.example.phone"),
        shows("iCloud.org.example.reader"),
    )
    .unwrap();
    check("macos", &[own], None, shows("iCloud.org.example.reader")).unwrap();
    check("macos", &[shared], None, shows("iCloud.org.example.shared")).unwrap();
    for grants in [vec![], vec![own]] {
        let error = check("macos", &grants, None, shows("iCloud.org.example.shared")).unwrap_err();
        assert!(
            error.contains("host.macos.infoPlist.NSUbiquitousContainers"),
            "{error}"
        );
    }
}

/// Keys that a build writes, or that decide what an app may do.
const GUARDED: &str = "\
    BGTaskSchedulerPermittedIdentifiers CADisableMinimumFrameDurationOnPhone \
    CFBundleDevelopmentRegion CFBundleDisplayName CFBundleDocumentTypes CFBundleExecutable \
    CFBundleIconFile CFBundleIconName CFBundleIcons CFBundleIcons~ipad CFBundleIdentifier \
    CFBundleIdentifier-iphoneos~ipad CFBundleIdentifier-macos CFBundleLocalizations CFBundleName \
    CFBundlePackageType CFBundleShortVersionString CFBundleSupportedPlatforms CFBundleURLTypes \
    CFBundleVersion DTPlatformName DTSDKName DTXcode ExactStartURL ITSAppUsesNonExemptEncryption \
    LSApplicationQueriesSchemes LSMinimumSystemVersion LSSupportsOpeningDocumentsInPlace \
    LSUIElement MinimumOSVersion NSAccentColorName NSAppClip NSAppTransportSecurity \
    NSBonjourServices NSExtension NSHighResolutionCapable NSSupportsLiveActivities \
    NSSupportsLiveActivitiesFrequentUpdates UIApplicationSceneManifest \
    UIApplicationShortcutItems UIBackgroundModes UIDeviceFamily UILaunchScreen \
    UIRequiredDeviceCapabilities UISupportedInterfaceOrientations \
    UISupportedInterfaceOrientations~ipad UTExportedTypeDeclarations UTImportedTypeDeclarations \
    com.apple.developer.nfc.readersession.felica.systemcodes \
    com.apple.developer.nfc.readersession.iso7816.select-identifiers";

/// The keys among them, and the usage texts, that an app sets itself: host, reason, keys.
const OPEN: &[(&str, &str, &str)] = &[
    (
        "ios macos",
        "no setting or grant decides it, or the app's value replaces the derived one",
        "CFBundleLocalizations ITSAppUsesNonExemptEncryption LSSupportsOpeningDocumentsInPlace \
         NSAccentColorName NSBonjourServices NSSupportsLiveActivitiesFrequentUpdates \
         UIApplicationShortcutItems UIRequiredDeviceCapabilities UTImportedTypeDeclarations \
         com.apple.developer.nfc.readersession.felica.systemcodes \
         com.apple.developer.nfc.readersession.iso7816.select-identifiers",
    ),
    (
        "ios",
        "only the Mac build writes it",
        "CFBundleDocumentTypes LSMinimumSystemVersion LSUIElement NSAudioCaptureUsageDescription NSHighResolutionCapable \
         NSLocationUsageDescription UTExportedTypeDeclarations",
    ),
    (
        "macos",
        "only the iOS build writes it",
        "CADisableMinimumFrameDurationOnPhone MinimumOSVersion NFCReaderUsageDescription \
         NSAlarmKitUsageDescription NSFaceIDUsageDescription \
         NSLocationAlwaysAndWhenInUseUsageDescription NSSupportsLiveActivities \
         NSUserTrackingMarkdownUsageDescription NSUserTrackingUsageDescription \
         UIApplicationSceneManifest UIDeviceFamily UILaunchScreen \
         UISupportedInterfaceOrientations UISupportedInterfaceOrientations~ipad",
    ),
];

#[test]
fn seeded_a_key_that_exact_decides_is_refused_with_a_route() {
    let app = App::new();
    let rows = exact_plan_analysis::device::DEVICES.iter();
    let texts: BTreeSet<_> = rows
        .flat_map(|row| [row.ios, row.ios_optional, row.macos, row.macos_optional])
        .flatten()
        .copied()
        .collect();
    assert!(texts.len() > 20, "{texts:?}");
    let given: BTreeMap<_, _> = texts
        .iter()
        .filter(|key| !key.starts_with("NSLocationAlways"))
        .map(|key| (key, "Why."))
        .collect();
    for (host, target) in [("ios", Target::Ios), ("macos", Target::Macos)] {
        for key in GUARDED.split(' ').chain(texts.iter().copied()) {
            let open = OPEN.iter().any(|(hosts, _, keys)| {
                hosts.split(' ').any(|h| h == host) && keys.split(' ').any(|k| k == key)
            });
            let value = match key {
                LOCALIZATIONS => serde_json::json!(["en", "pt-BR"]),
                _ => serde_json::json!("x"),
            };
            let error = match keys(host, serde_json::json!({(key):value})) {
                Ok(_) => {
                    assert!(open, "{host} accepts {key}");
                    continue;
                }
                Err(error) => error,
            };
            assert!(!open, "{error}");
            // Follow the advice: the grant writes the text.
            let Some((grant, _)) = error
                .split_once("Grant ")
                .and_then(|(_, advice)| advice.split_once(" and write the text"))
            else {
                assert!(
                    !texts.contains(key) || key.starts_with("NSLocationAlways"),
                    "{error}"
                );
                continue;
            };
            let doc = serde_json::json!({"grants":[grant],"apple":{"permissions":given}});
            app.file("app.json", &doc.to_string());
            let required = [GrantSpec::Capability { name: grant.into() }];
            let access = apple_access(&app.0, "local/scanner", target, &required)
                .unwrap_or_else(|e| panic!("{host} {key}: {}", e.message));
            assert!(
                access.purposes.contains_key(key) || access.optional_purposes.contains_key(key),
                "{host}: {grant} does not write {key}"
            );
        }
        for (key, name) in [
            (
                "NSAppTransportSecurity",
                format!("host.{host}.appTransportSecurity"),
            ),
            ("NSMotionUsageDescription", "device.motion".into()),
            ("NSExtension", "no effect".into()),
            ("NSAppClip", "no effect".into()),
        ] {
            let error = keys(host, serde_json::json!({(key):"x"})).unwrap_err();
            assert!(error.contains(&name), "{error}");
        }
    }
    for key in [
        "UIBackgroundModes",
        "BGTaskSchedulerPermittedIdentifiers",
        "LSApplicationQueriesSchemes",
    ] {
        let error = keys("macos", serde_json::json!({(key):["x"]})).unwrap_err();
        assert!(
            error.contains("no effect") && error.contains("macOS"),
            "{error}"
        );
    }
}

#[test]
fn seeded_an_update_cannot_change_a_literal_key() {
    let app = App::new();
    app.file(
        "modules/scanner/module.contract",
        "module:\n  present start() -> bool\n",
    );
    let release = |keys: Value| {
        let doc =
            serde_json::json!({"packages":["local/scanner"],"host":{"ios":{"infoPlist":keys}}});
        app.file("app.json", &doc.to_string());
        release_for(&app.0, Target::Ios, "shop", &["local/scanner"]).unwrap()
    };
    let without = release(serde_json::json!({}));
    let with = release(serde_json::json!({(CONSUMABLES):true}));
    let off = release(serde_json::json!({(CONSUMABLES):false}));
    assert!(!serde_json::to_string(&without)
        .unwrap()
        .contains("info_keys"));
    with.check(&with).unwrap();
    with.check(&without).unwrap();
    assert!(with
        .delivery_capabilities()
        .is_superset(&without.delivery_capabilities()));
    for shipped in [&without, &off] {
        let error = shipped.check(&with).unwrap_err();
        assert!(
            error.contains(CONSUMABLES) && error.contains("requires a new binary"),
            "{error}"
        );
        assert!(!shipped
            .delivery_capabilities()
            .is_superset(&with.delivery_capabilities()));
    }
}
