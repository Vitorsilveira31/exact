use super::*;

#[test]
fn a_provider_that_starts_live_activities_needs_the_grant_and_gets_the_key() {
    use exact_apple_stamp::plist::{render_info_plist, PlistOptions};
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let dir = root.join("modules/reading");
    fs::create_dir_all(dir.join("ios")).unwrap();
    fs::write(dir.join("ios/Provider.swift"), "").unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        r#"use start from "local/reading"
component App:
  mutation answer as shape string
  action read:
    send answer = start()
  view:
    button "Read" press=read
"#,
    )
    .unwrap();
    let grant = "device.live-activities";
    for (requires, grants, key) in [
        ("", vec![], Some(false)),
        ("  requires device.live-activities\n", vec![], None),
        (
            "  requires device.live-activities\n",
            vec![grant],
            Some(true),
        ),
    ] {
        fs::write(
            dir.join("module.contract"),
            format!("module:\n{requires}  async start() -> string\n"),
        )
        .unwrap();
        let manifest = serde_json::json!({
            "app": {"name": "Reading", "id": "test.reading"},
            "packages": ["local/reading"],
            "grants": grants,
        });
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        let plan = contract::compile_path(&entry).unwrap();
        let built = resolve(&plan, root, Target::Ios);
        let Some(key) = key else {
            assert!(built.err().unwrap().contains(grant));
            continue;
        };
        let mut opts = PlistOptions::minimal("test.reading", "Reading");
        built.unwrap().apply_plist(&mut opts);
        let xml = render_info_plist(&opts);
        assert_eq!(
            xml.contains("<key>NSSupportsLiveActivities</key><true/>"),
            key
        );
    }
}

#[test]
fn seeded_device_grants_reach_the_bundle_of_each_apple_host() {
    use exact_apple_stamp::plist::{render_info_plist, PlistOptions};
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let dir = root.join("modules/strap");
    for host in ["ios", "macos"] {
        fs::create_dir_all(dir.join(host)).unwrap();
        fs::write(dir.join(host).join("Provider.swift"), "").unwrap();
    }
    fs::write(
        dir.join("module.contract"),
        "module:\n  requires device.bluetooth\n  requires device.bluetooth-background\n  requires device.photos\n  requires device.local-network\n  requires device.motion\n  async rate() -> string\n",
    )
    .unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        "use rate from \"local/strap\"\ncomponent App:\n  mutation answer as shape string\n  action read:\n    send answer = rate()\n  view:\n    button \"Read\" press=read\n",
    )
    .unwrap();
    let texts = [
        ("NSBluetoothAlwaysUsageDescription", "Read your heart rate."),
        ("NSLocalNetworkUsageDescription", "Find the base station."),
        ("NSMotionUsageDescription", "Count your steps."),
        ("NSPhotoLibraryUsageDescription", "Pick a cover."),
    ];
    let manifest = serde_json::json!({
        "app": {"name": "Strap", "id": "test.strap"},
        "packages": ["local/strap"],
        "grants": ["device.bluetooth", "device.bluetooth-background", "device.photos", "device.local-network", "device.motion"],
        "apple": {"permissions": std::collections::BTreeMap::from(texts)},
    });
    fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let plan = contract::compile_path(&entry).unwrap();

    let mut opts = PlistOptions::minimal("test.strap", "Strap");
    // The app's own text for the same prompt.
    opts.local_network_usage = Some("Load pages from this network.".into());
    resolve(&plan, root, Target::Ios)
        .unwrap()
        .apply_plist(&mut opts);
    let xml = render_info_plist(&opts);
    for (key, text) in texts {
        assert_eq!(xml.matches(key).count(), 1, "{key}");
        assert!(xml.contains(text), "{key}");
    }
    assert!(xml.contains("<string>bluetooth-central</string>"));
    assert!(xml.contains("<key>PHPhotoLibraryPreventAutomaticLimitedAccessAlert</key><true/>"));

    let mac = resolve(&plan, root, Target::Macos).unwrap();
    assert!(mac.purposes.keys().eq(texts.map(|(key, _)| key).iter()));
    assert!(mac.entitlements.iter().eq(&[
        "com.apple.security.device.bluetooth",
        "com.apple.security.personal-information.photos-library",
    ]));
}

#[test]
fn background_health_signs_its_own_entitlement_beside_healthkit() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let dir = root.join("modules/sleep");
    fs::create_dir_all(dir.join("ios")).unwrap();
    fs::write(dir.join("ios/Provider.swift"), "").unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        "use nights from \"local/sleep\"\ncomponent App:\n  resource kept = nights() as shape string\n  view:\n    text kept\n",
    )
    .unwrap();
    let health = "com.apple.developer.healthkit";
    let read = "device.health-read";
    for grants in [vec![read], vec![read, "device.health-background"]] {
        let requires: String = (grants.iter())
            .map(|grant| format!("  requires {grant}\n"))
            .collect();
        let module = format!("module:\n{requires}  read nights() -> string\n");
        fs::write(dir.join("module.contract"), module).unwrap();
        let manifest = serde_json::json!({
            "app": {"name": "Sleep", "id": "org.example.sleep"},
            "packages": ["local/sleep"],
            "grants": grants,
            "apple": {"permissions": {"NSHealthShareUsageDescription": "Read your sleep."}},
        });
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        let packages = ios(&contract::compile_path(&entry).unwrap(), root).unwrap();
        for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
            let app = packages.ios_entitlements(
                &Default::default(),
                "org.example.sleep",
                sdk,
                false,
                false,
            );
            let mut signed = serde_json::json!({ health: true });
            if grants.len() == 2 {
                signed[format!("{health}.background-delivery")] = true.into();
            }
            assert_eq!(serde_json::to_value(&app.devices).unwrap(), signed);
        }
    }
}

/// App Store Connect refuses a CloudKit app without the Production environment (90046).
#[test]
fn seeded_cloudkit_signs_its_container_and_the_environment_of_the_signature() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let dir = root.join("modules/cloud");
    fs::create_dir_all(dir.join("ios")).unwrap();
    fs::write(dir.join("ios/Provider.swift"), "").unwrap();
    fs::write(
        dir.join("module.contract"),
        "module:\n  requires device.cloudkit\n  async sync() -> string\n",
    )
    .unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        "use sync from \"local/cloud\"\ncomponent App:\n  mutation answer as shape string\n  action start:\n    send answer = sync()\n  view:\n    button \"Sync\" press=start\n",
    )
    .unwrap();
    let build = |grants: &[&str]| {
        let manifest = serde_json::json!({
            "app": {"name": "Notes", "id": "org.example.notes"},
            "packages": ["local/cloud"],
            "grants": grants,
        });
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        ios(&contract::compile_path(&entry).unwrap(), root)
    };
    let shared = "device.cloudkit iCloud.org.example.shared";
    for (grant, container) in [
        ("device.cloudkit", "iCloud.org.example.notes"),
        (shared, "iCloud.org.example.shared"),
    ] {
        let packages = build(&[grant]).unwrap();
        for (sdk, development, environment) in [
            (SdkTarget::Device, true, "Development"),
            (SdkTarget::Device, false, "Production"),
            (SdkTarget::Simulator, false, "Development"),
        ] {
            let app = packages.ios_entitlements(
                &Default::default(),
                "org.example.notes",
                sdk,
                development,
                false,
            );
            assert_eq!(
                serde_json::to_value(&app.devices).unwrap(),
                serde_json::json!({
                    "com.apple.developer.icloud-container-environment": environment,
                    "com.apple.developer.icloud-container-identifiers": [container],
                    "com.apple.developer.icloud-services": ["CloudKit"],
                })
            );
            let xml = app.plist(false);
            assert!(xml.contains(&format!(
                "<key>com.apple.developer.icloud-container-environment</key><string>{environment}</string>"
            )));
            assert!(app.widget_extension(&Default::default()).devices.is_empty());
        }
    }
    for (grants, says) in [
        (vec![], "Add device.cloudkit to app.json grants"),
        (vec!["device.cloudkit", shared], "keep one line"),
        (vec!["device.cloudkit purpose.sync"], "iCloud.<name>"),
    ] {
        let error = build(&grants).err().unwrap();
        assert!(error.contains(says), "{error}");
    }
}

#[test]
fn seeded_icloud_documents_sign_four_keys_and_share_two_with_cloudkit() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let dir = root.join("modules/books");
    fs::create_dir_all(dir.join("ios")).unwrap();
    fs::write(dir.join("ios/Provider.swift"), "").unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        "use list from \"local/books\"\ncomponent App:\n  mutation answer as shape string\n  action start:\n    send answer = list()\n  view:\n    button \"List\" press=start\n",
    )
    .unwrap();
    let build = |requires: &[&str], grants: &[&str]| {
        let requires: String = (requires.iter())
            .map(|name| format!("  requires {name}\n"))
            .collect();
        fs::write(
            dir.join("module.contract"),
            format!("module:\n{requires}  async list() -> string\n"),
        )
        .unwrap();
        let manifest = serde_json::json!({
            "app": {"name": "Reader", "id": "org.example.reader"},
            "packages": ["local/books"],
            "grants": grants,
        });
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        ios(&contract::compile_path(&entry).unwrap(), root)
    };
    let signed = |packages: &Packages, development| {
        let app = packages.ios_entitlements(
            &Default::default(),
            "org.example.reader",
            SdkTarget::Device,
            development,
            false,
        );
        serde_json::to_value(&app.devices).unwrap()
    };
    let documents = "device.icloud-documents";
    let cloudkit = "device.cloudkit";
    let (own, shared) = ("iCloud.org.example.reader", "iCloud.org.example.shared");
    let line = format!("{documents} {shared}");
    for (requires, grants, services, containers, ubiquity) in [
        (
            vec![documents],
            vec![documents],
            vec!["CloudDocuments"],
            vec![own],
            own,
        ),
        (
            vec![documents],
            vec![&*line],
            vec!["CloudDocuments"],
            vec![shared],
            shared,
        ),
        // Both grants: each service, and each container once.
        (
            vec![documents, cloudkit],
            vec![documents, cloudkit],
            vec!["CloudDocuments", "CloudKit"],
            vec![own],
            own,
        ),
        (
            vec![documents, cloudkit],
            vec![&*line, cloudkit],
            vec!["CloudDocuments", "CloudKit"],
            vec![own, shared],
            shared,
        ),
    ] {
        let packages = build(&requires, &grants).unwrap();
        for (development, environment) in [(true, "Development"), (false, "Production")] {
            assert_eq!(
                signed(&packages, development),
                serde_json::json!({
                    "com.apple.developer.icloud-container-environment": environment,
                    "com.apple.developer.icloud-container-identifiers": containers,
                    "com.apple.developer.icloud-services": services,
                    "com.apple.developer.ubiquity-container-identifiers": [ubiquity],
                })
            );
        }
    }
    let error = build(&[documents], &[]).err().unwrap();
    assert!(
        error.contains("Add device.icloud-documents to app.json grants"),
        "{error}"
    );
    // The grant alone signs nothing.
    let plain = build(&[], &[documents]).unwrap();
    assert_eq!(signed(&plain, false), serde_json::json!({}));
}

#[test]
fn permission_requires_an_app_declared_purpose_for_the_selected_grant() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let dir = root.join("modules/camera");
    fs::create_dir_all(dir.join("ios")).unwrap();
    fs::write(dir.join("ios/Provider.swift"), "").unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        r#"use scan from "local/camera"
routes nav:
  home "/"
  scanLink "/p" ?source: string = ""
component App:
  mutation answer as shape string
  action capture:
    send answer = scan()
  view:
    button "Scan" press=capture
"#,
    )
    .unwrap();
    let mut manifest =
        serde_json::json!({"app":{"name":"Scan","id":"test.scan"},"packages":["local/camera"]});
    for (grant, key, capture) in [
        ("media.camera", "NSCameraUsageDescription", true),
        ("media.microphone", "NSMicrophoneUsageDescription", true),
        ("geolocation", "NSLocationWhenInUseUsageDescription", false),
        ("local-auth", "NSFaceIDUsageDescription", false),
        ("device.health-read", "NSHealthShareUsageDescription", false),
        (
            "device.health-write",
            "NSHealthUpdateUsageDescription",
            false,
        ),
        (
            "device.photos-add",
            "NSPhotoLibraryAddUsageDescription",
            false,
        ),
    ] {
        fs::write(
            dir.join("module.contract"),
            format!("module:\n  requires {grant}\n  present scan() -> string\n"),
        )
        .unwrap();
        manifest["grants"] = serde_json::json!([grant]);
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        let plan = contract::compile_path(&entry).unwrap();
        let errors = crate::admit::admit_ios_plan(&plan, root, false).unwrap_err();
        let [refused] = errors.as_slice() else {
            panic!("expected a missing purpose for {grant}, got {errors:?}");
        };
        let field = format!("apple.permissions.{key}");
        assert_eq!(refused.key.as_deref(), Some(field.as_str()));
        assert!(refused.message.contains(grant), "{refused:?}");
        let hint = refused.guidance.as_deref().unwrap();
        assert!(hint.contains("app.json") && hint.contains(&field), "{hint}");
        manifest["apple"]["permissions"][key] = "Find an item.".into();
        fs::write(root.join("app.json"), manifest.to_string()).unwrap();
        let package = ios(&plan, root).unwrap();
        let short = package.short_purposes();
        let health = grant.starts_with("device.health-");
        assert_eq!(short.len(), usize::from(health), "{short:?}");
        assert!(short
            .iter()
            .all(|(at, text)| *at == field && text.contains(&field)));
        assert_eq!(package.purposes.len(), 1);
        assert_eq!(package.purposes[key], "Find an item.");
        assert_eq!(package.needs_capture_permission(), capture);
        let app = package.ios_entitlements(
            &Default::default(),
            "test.scan",
            SdkTarget::Device,
            false,
            false,
        );
        assert_eq!(
            app.devices.contains_key("com.apple.developer.healthkit"),
            grant.starts_with("device.health-")
        );
        assert!(app.share_extension(&Default::default()).devices.is_empty());
    }
    fs::write(
        dir.join("module.contract"),
        "module:\n  requires auth.redirect\n  present scan() -> string\n",
    )
    .unwrap();
    manifest["grants"] = serde_json::json!(["auth.redirect"]);
    fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let plan = contract::compile_path(&entry).unwrap();
    let refused = resolve(&plan, root, Target::Ios).err().unwrap();
    assert!(refused.contains("urlSchemes"), "{refused}");
    manifest["host"] = serde_json::json!({"ios":{"urlSchemes":["appauth"]}});
    fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let package = resolve(&plan, root, Target::Ios).unwrap();
    assert!(package.callbacks.contains("appauth") && package.purposes.is_empty());
    manifest["protocol_handlers"] = serde_json::json!([
        {"protocol":"sample","url":"/p?source=%s"},
        {"protocol":"appauth","url":"/unexpected/%s"}
    ]);
    fs::create_dir_all(dir.join("macos")).unwrap();
    fs::write(dir.join("macos/Provider.swift"), "").unwrap();
    fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let ios = resolve(&plan, root, Target::Ios).unwrap();
    assert_eq!(ios.url_schemes(), ["sample", "appauth"]);
    assert!(!ios.routes.contains_key("appauth"));
    let sdk = SdkTarget::Simulator;
    use exact_apple_stamp::{
        classify::{classify, ClassifyRequest, DevelopmentHost},
        host_manifest::HostPackManifest,
    };
    classify(&ClassifyRequest {
        app_dir: root,
        sdk,
        overrides: Default::default(),
        host_target: exact_apple_stamp::classify::Target::MacArm64,
        host_env: Default::default(),
        development_host: Some(DevelopmentHost {
            manifest: &HostPackManifest::default_for(sdk),
            part_pin: None,
        }),
        keeps_secrets: false,
    })
    .unwrap();
    let fallback = resolve(&plan, root, Target::Macos).unwrap();
    assert_eq!(fallback.callbacks.len(), 2);
    assert!(fallback.routes.is_empty());
    manifest["host"]["macos"] = serde_json::json!({"urlSchemes":["appauth"]});
    fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let mac = resolve(&plan, root, Target::Macos).unwrap();
    assert_eq!(mac.url_schemes(), ios.url_schemes());
    assert_eq!(mac.routes, ios.routes);
    manifest["host"]["macos"] =
        serde_json::json!({"urlSchemes":["appauth","exact3"], "widgetBundle":"modules"});
    fs::write(root.join("app.json"), manifest.to_string()).unwrap();
    let error = resolve(&plan, root, Target::Macos).unwrap_err();
    assert!(
        error.contains("widgetBundle") && error.contains("exact3"),
        "{error}"
    );
}

#[test]
fn the_granted_service_types_reach_the_property_list_and_are_pinned() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let speakers = root().join("modules/packages/local-network/tests/speakers");
    let entry = app.join("app.contract");
    fs::copy(speakers.join("app.contract"), &entry).unwrap();
    let written = fs::read_to_string(speakers.join("app.json")).unwrap();
    let mut manifest: serde_json::Value = serde_json::from_str(&written).unwrap();
    fs::write(app.join("app.json"), &written).unwrap();
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&entry, "ios").unwrap()
    else {
        panic!()
    };
    let build = |manifest: &serde_json::Value| {
        fs::write(app.join("app.json"), manifest.to_string()).unwrap();
        ios(&plan, app).unwrap()
    };
    let mut keys = std::collections::BTreeMap::from([(
        "NSBonjourServices".to_string(),
        serde_json::json!(["_own._tcp", "_speaker._tcp"]),
    )]);
    let first = build(&manifest);
    first.list_service_types(&mut keys);
    let all = serde_json::json!(["_light._udp", "_own._tcp", "_speaker._tcp"]);
    assert_eq!(keys["NSBonjourServices"], all);
    let text = &first.purposes["NSLocalNetworkUsageDescription"];
    assert_eq!(text, "Finds the speakers in your home.");

    manifest["grants"].as_array_mut().unwrap().pop();
    let fewer = build(&manifest);
    assert!(
        first.receipt.is_some() && first.receipt != fewer.receipt,
        "an update could add a type"
    );
}

#[test]
fn passkeys_name_their_domain_in_the_entitlements_and_pin_it() {
    use exact_module_schema::local::passkeys;
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let account = root().join("modules/packages/passkeys/tests/account");
    let entry = app.join("app.contract");
    fs::copy(account.join("app.contract"), &entry).unwrap();
    let written = fs::read_to_string(account.join("app.json")).unwrap();
    let mut manifest: serde_json::Value = serde_json::from_str(&written).unwrap();
    fs::write(app.join("app.json"), &written).unwrap();
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&entry, "ios").unwrap()
    else {
        panic!()
    };
    let build = |manifest: &serde_json::Value| {
        fs::write(app.join("app.json"), manifest.to_string()).unwrap();
        ios(&plan, app)
    };
    let domains = |manifest: &serde_json::Value| {
        let packages = build(manifest).unwrap();
        let app = contract::Manifest::read(app).unwrap();
        [SdkTarget::Device, SdkTarget::Simulator].map(|sdk| {
            packages
                .ios_entitlements(&app, "test.account", sdk, true, false)
                .associated_domains
        })
    };
    let own = "webcredentials:example.org".to_string();
    assert_eq!(domains(&manifest), [[own.clone()], [own.clone()]]);
    let first = build(&manifest).unwrap().receipt;

    let link = "applinks:example.org".to_string();
    manifest["host"]["ios"]["associatedDomains"] = serde_json::json!([own, link]);
    assert_eq!(domains(&manifest)[0], [own, link]);

    let domain = |value: &str| {
        let mut manifest = manifest.clone();
        manifest["config"][passkeys::PACKAGE_ID][passkeys::RP_ID] = value.into();
        manifest
    };
    let moved = build(&domain("example.com")).unwrap().receipt;
    assert!(first.is_some() && first != moved, "an update could move it");
    let refusal = build(&domain("https://example.org")).err().unwrap();
    assert!(refusal.contains("passkeys.rpId"));
}

#[test]
fn passkeys_link_only_the_requested_operations() {
    let apps = root().join("modules/packages/passkeys/tests");
    for name in ["signing", "probe", "account", "support"] {
        let app = apps.join(name);
        for host in ["ios", "macos"] {
            let contract::PortCompiled::Ordinary(plan, _) =
                contract::compile_path_ported_for_target(&app.join("app.contract"), host).unwrap()
            else {
                panic!()
            };
            let packages = if host == "ios" {
                ios(&plan, &app)
            } else {
                macos(&plan, &app)
            }
            .unwrap();
            let sources = &packages.providers[0].sources;
            let links = |file: &str| sources.iter().any(|path| path.ends_with(file));
            assert_eq!(
                links("Capabilities.swift"),
                matches!(name, "probe" | "account")
            );
            assert_eq!(
                links("Support.swift"),
                matches!(name, "support" | "account")
            );
            let ceremony = matches!(name, "signing" | "account");
            assert_eq!(links("Passkeys.swift"), ceremony);
            assert_eq!(links("PasskeyOptions.swift"), ceremony);
            assert_eq!(links("Immediate.swift"), name == "account");
            assert_eq!(links("Standard.swift"), name == "signing");
            assert!(!links("Details.swift"));
        }
    }
}

#[test]
fn spotlight_links_one_swift_mapper_only_in_the_app_that_requests_it() {
    let dir = root().join("apple/tool/tests/fixtures/spotlight");
    let mut plan = contract::compile_path(&dir.join("app.contract")).unwrap();
    for (target, sdk, delegate) in [
        (Target::Ios, "iphonesimulator", "SceneSpotlight.swift"),
        (Target::Macos, "macosx", "MacSpotlight.swift"),
    ] {
        let packages = resolve(&plan, &dir, target).unwrap();
        assert!(!packages.can_reuse_host());
        assert!(packages.url_schemes().is_empty());
        assert!(packages.opens_window_routes());
        let mut sources = vec![];
        packages.add_host_sources(sdk, &mut sources);
        for file in ["Spotlight.swift", delegate] {
            assert!(sources.iter().any(|p| p.ends_with(file)));
        }
        let mut plain = vec![];
        Packages::default().add_host_sources(sdk, &mut plain);
        assert!(!plain
            .iter()
            .any(|p| p.starts_with(root().join("apple/spotlight"))));
    }
    let errors = crate::admit::check_ios_plan(&plan, &dir, true, false).unwrap_err();
    assert!(errors.iter().any(|e| e
        .message
        .contains("app.spotlight needs a standalone iOS app")));
    plan.router = None;
    let error = ios(&plan, &dir).unwrap_err();
    assert!(error.contains("Declare routes"), "{error}");
}

#[test]
fn two_providers_cannot_both_receive_a_spotlight_selection() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let mut plan = contract::compile(
        "routes nav:\n  home \"/\"\ncomponent App:\n  view:\n    text top(nav).name\n",
    )
    .unwrap();
    for slug in ["books", "articles"] {
        let package = format!("local/{slug}");
        let tag = local::view_tag(&package, "library-shelf");
        plan.add_view(&tag, (&package, &package), false, &[], "");
        let folder = root.join("modules").join(slug);
        fs::create_dir_all(folder.join("apple")).unwrap();
        fs::write(folder.join("apple/Provider.swift"), "").unwrap();
        fs::write(
            folder.join("module.contract"),
            "module:\n  requires app.spotlight\n  view library-shelf:\n    prop label: string\n",
        )
        .unwrap();
    }
    fs::write(
        root.join("app.json"),
        r#"{"packages":["local/books","local/articles"],"grants":["app.spotlight"]}"#,
    )
    .unwrap();
    let error = macos(&plan, root).unwrap_err();
    assert!(
        error.contains("Only one module can require app.spotlight"),
        "{error}"
    );
}
