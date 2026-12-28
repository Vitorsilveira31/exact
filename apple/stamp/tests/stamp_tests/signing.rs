use super::admission::{executable, universal};
use super::*;

#[test]
fn seeded_module_link_publishes_signing_inputs_with_the_binary_and_ipa() {
    use exact_apple_stamp::stamp::{assemble, Tools};
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({"app":{"id":"com.example.scan","name":"Scan"},"packages":["local/barcode"],
            "grants":["signin.apple"], "background_color":"#1a1040",
            "host":{"ios":{"associatedDomains":["applinks:example.org"]}},
            "protocol_handlers":[{"protocol":"scan","url":"/open?source=%s"}]}),
    );
    let module = app.path().join("modules/barcode");
    fs::create_dir_all(module.join("ios")).unwrap();
    fs::write(module.join("ios/Barcode.swift"), "// provider").unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires signin.apple\n  async read() -> string\n",
    )
    .unwrap();
    fs::write(
        app.path().join("app.contract"),
        r#"use read from "local/barcode"
routes nav:
  home "/"
  open "/open" ?source: string = ""
component App:
  mutation answer as shape string
  action start:
    send answer = read()
  view:
    button "Start" press=start
"#,
    )
    .unwrap();
    let path = app.path().join("app.json");
    let original = fs::read(&path).unwrap();
    let mut manifest: serde_json::Value = serde_json::from_slice(&original).unwrap();
    for (modes, supported) in [
        (serde_json::json!(["audio", "voip"]), false),
        (serde_json::json!(["audio"]), true),
    ] {
        manifest["host"]["ios"]["backgroundModes"] = modes;
        fs::write(&path, manifest.to_string()).unwrap();
        for sdk in [SdkTarget::Simulator, SdkTarget::Device] {
            let plan = classify_template(app.path(), sdk, &HostPackManifest::default_for(sdk));
            assert!(!plan.stampable);
            assert_eq!(plan.module_link, supported, "{plan:?}");
        }
    }
    fs::write(&path, original).unwrap();
    build_host_pack(pack.path(), SdkTarget::Device, COMMIT_A, "core");
    let req = StampRequest {
        app_dir: app.path(),
        out_dir: out.path(),
        host_pack_dir: pack.path(),
        sdk: SdkTarget::Device,
        host_target: Target::MacArm64,
        host_env: HostEnvironment {
            has_xcode: true,
            ..Default::default()
        },
        expected_commit: Some(COMMIT_A),
        allow_unpinned_host_pack: false,
        bundle_id_override: Some("org.example.override"),
        version_override: None,
        build_number_override: None,
        part_pin: None,
    };
    assert_eq!(stamp(&req, |_| {}).unwrap_err().code, "stamp.not-stampable");
    let run = || {
        assemble(
            &req,
            |_| {},
            Tools {
                link: Some(&|input| {
                    assert_eq!(input.plan.modules.len(), 1);
                    input.plist.launch_colour = true;
                    assert!(!input.bundle.join("Hello").exists());
                    fs::write(input.bundle.join(&input.plist.executable_name), b"linked").unwrap();
                    fs::write(input.bundle.join("ExactModules.json"), b"receipt").unwrap();
                    for name in ["Z", "A"] {
                        fs::create_dir_all(
                            input.bundle.join(format!("Frameworks/{name}.framework")),
                        )
                        .unwrap();
                    }
                    Ok(())
                }),
                icons: Some(|_, _, _, _| panic!("the link compiled the launch colour")),
                prepare_signer: None,
                archive: true,
            },
        )
    };
    let result = run().unwrap();
    assert_eq!(
        fs::read(result.bundle_path.join("vectors.bin")).unwrap(),
        0u32.to_le_bytes()
    );
    assert_eq!(
        result.cohort.executable_sha256,
        format!("{:x}", Sha256::digest(b"linked"))
    );
    assert!(!result.classification.stampable);
    let group = "$(AppIdentifierPrefix)org.example.override";
    let xml = fs::read_to_string(result.entitlements_path).unwrap();
    assert!(
        xml.contains(
            "<key>com.apple.developer.applesignin</key><array><string>Default</string></array>"
        ),
        "{xml}"
    );
    assert!(
        xml.contains("keychain-access-groups") && xml.contains(group),
        "{xml}"
    );
    let product: serde_json::Value =
        serde_json::from_slice(&fs::read(result.product_path).unwrap()).unwrap();
    assert_eq!(product["signed"], false);
    assert_eq!(
        product["signing_inputs"],
        serde_json::json!({
            "entitlements": {
                "get-task-allow": true,
                "com.apple.developer.associated-domains": ["applinks:example.org"],
                "com.apple.developer.applesignin": ["Default"],
                "application-identifier": group,
                "com.apple.developer.team-identifier": "$(TeamIdentifier)",
                "keychain-access-groups": [group]
            },
            "nested_code": ["Frameworks/A.framework", "Frameworks/Z.framework"]
        })
    );
    fs::write(result.product.bundle.join("Frameworks/unlisted.dylib"), b"").unwrap();
    assert_eq!(
        exact_apple_stamp::stamp::nested_code(&result.product.bundle)
            .unwrap_err()
            .code,
        "stamp.unexpected-code"
    );
    let path = result.product.ipa.unwrap();
    let ipa = fs::read(&path).unwrap();
    for name in ["exact-cohort.json", "ExactModules.json", "vectors.bin"] {
        let name = format!("Payload/Scan.app/{name}");
        assert!(ipa.windows(name.len()).any(|w| w == name.as_bytes()));
    }
    fs::write(
        module.join("module.contract"),
        "module:\n  async read() -> string\n",
    )
    .unwrap();
    let plain = run().unwrap();
    assert!(!plain.classification.entitlements.contains("applesignin"));
    let key = "com.apple.developer.healthkit";
    let cloud = "com.apple.developer.private-cloud-compute";
    manifest["grants"] = serde_json::json!([
        "device.private-cloud-compute",
        "device.health-read",
        "device.health-write",
        "device.health-background",
        "device.photos-add",
        // No module requires it, so its container is not read.
        "device.cloudkit purpose.sync"
    ]);
    manifest["apple"] = serde_json::json!({"permissions":{
        "NSHealthShareUsageDescription":"Read workouts.",
        "NSHealthUpdateUsageDescription":"Save workouts.",
        "NSPhotoLibraryAddUsageDescription":"Save a photo."
    }});
    fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    for (required, health) in [
        ("device.health-read", true),
        ("device.health-write", true),
        ("device.health-read\n  requires device.health-write", true),
        (
            "device.health-read\n  requires device.health-background",
            true,
        ),
        ("device.photos-add", false),
        ("device.private-cloud-compute", false),
    ] {
        fs::write(
            module.join("module.contract"),
            format!("module:\n  requires {required}\n  async read() -> string\n"),
        )
        .unwrap();
        let result = run().unwrap();
        let xml = fs::read_to_string(result.entitlements_path).unwrap();
        let product: serde_json::Value =
            serde_json::from_slice(&fs::read(result.product_path).unwrap()).unwrap();
        assert_eq!(
            xml.contains(&format!("<key>{key}</key><true/>")),
            health,
            "{required}"
        );
        assert_eq!(
            product["signing_inputs"]["entitlements"].get(key),
            health.then_some(&serde_json::Value::Bool(true))
        );
        assert_eq!(
            xml.contains(&format!("<key>{key}.background-delivery</key><true/>")),
            required.ends_with("background"),
            "{required}"
        );
        let requests_cloud = required == "device.private-cloud-compute";
        assert_eq!(
            xml.contains(&format!("<key>{cloud}</key><true/>")),
            requests_cloud,
            "{required}"
        );
        assert_eq!(
            product["signing_inputs"]["entitlements"].get(cloud),
            requests_cloud.then_some(&serde_json::Value::Bool(true))
        );
    }
    manifest["grants"] = serde_json::json!(["device.cloudkit iCloud.org.example.shared"]);
    fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires device.cloudkit\n  async read() -> string\n",
    )
    .unwrap();
    let product: serde_json::Value =
        serde_json::from_slice(&fs::read(run().unwrap().product_path).unwrap()).unwrap();
    let signed = &product["signing_inputs"]["entitlements"];
    for (key, value) in [
        ("services", serde_json::json!(["CloudKit"])),
        (
            "container-identifiers",
            serde_json::json!(["iCloud.org.example.shared"]),
        ),
        ("container-environment", "Development".into()),
    ] {
        assert_eq!(signed[format!("com.apple.developer.icloud-{key}")], value);
    }
    // A second grant adds to the lists that both sign.
    manifest["grants"] = serde_json::json!([
        "device.cloudkit iCloud.org.example.shared",
        "device.icloud-documents iCloud.org.example.books"
    ]);
    fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires device.cloudkit\n  requires device.icloud-documents\n  async read() -> string\n",
    )
    .unwrap();
    let product: serde_json::Value =
        serde_json::from_slice(&fs::read(run().unwrap().product_path).unwrap()).unwrap();
    let signed = &product["signing_inputs"]["entitlements"];
    let (books, shared) = ("iCloud.org.example.books", "iCloud.org.example.shared");
    for (key, value) in [
        (
            "icloud-services",
            serde_json::json!(["CloudDocuments", "CloudKit"]),
        ),
        (
            "icloud-container-identifiers",
            serde_json::json!([books, shared]),
        ),
        ("icloud-container-environment", "Development".into()),
        ("ubiquity-container-identifiers", serde_json::json!([books])),
    ] {
        assert_eq!(signed[format!("com.apple.developer.{key}")], value);
    }
    fs::create_dir(app.path().join("worlds")).unwrap();
    let ipa = fs::read(&path).unwrap();
    assert!(run().is_err());
    assert_eq!(fs::read(&path).unwrap(), ipa);
}

#[test]
fn seeded_account_origin_and_hello_request_only_their_own_groups() {
    let manifest = HostPackManifest::default_for(SdkTarget::Device);
    for (app, keychain) in [("hello", false), ("notes/release", true)] {
        let root = Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../apps")
            .join(app);
        let classified = classify(&ClassifyRequest {
            app_dir: &root,
            sdk: SdkTarget::Device,
            overrides: Default::default(),
            host_target: Target::LinuxX64,
            host_env: HostEnvironment::default(),
            development_host: Some(DevelopmentHost {
                manifest: &manifest,
                part_pin: None,
            }),
            keeps_secrets: false,
        })
        .unwrap();
        let xml = classified.entitlements;
        assert!(xml.contains("<key>get-task-allow</key>"));
        assert_eq!(
            xml.contains("<key>keychain-access-groups</key>"),
            keychain,
            "{app}: {xml}"
        );
        assert_eq!(
            xml.contains("$(AppIdentifierPrefix)com.exact.notebookauth"),
            keychain,
            "{app}: {xml}"
        );
        assert_eq!(xml.matches("<key>").count(), 1 + usize::from(keychain));
    }
}

fn development_plan(
    app: &Path,
    sdk: SdkTarget,
    manifest: serde_json::Value,
) -> exact_apple_stamp::classify::PlanClassification {
    fs::write(app.join("app.json"), manifest.to_string()).unwrap();
    fs::write(
        app.join("app.contract"),
        r#"routes nav:
  home "/"
  open "/open" ?source: string = ""
component App:
  view:
    text top(nav).name
"#,
    )
    .unwrap();
    classify(&ClassifyRequest {
        app_dir: app,
        sdk,
        overrides: Default::default(),
        host_target: Target::MacArm64,
        host_env: HostEnvironment::default(),
        development_host: Some(DevelopmentHost {
            manifest: &HostPackManifest::default_for(sdk),
            part_pin: None,
        }),
        keeps_secrets: false,
    })
    .unwrap()
}

#[test]
fn seeded_protocol_handler_selects_a_link_without_a_provider_or_clipboard() {
    let app = TempDir::new().unwrap();
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        for (scheme, distribution_only, link) in [
            ("diary", false, true),
            ("diary", true, false),
            ("https", false, false),
        ] {
            let plan = development_plan(
                app.path(),
                sdk,
                serde_json::json!({
                    "app": {"id": "org.example.diary", "name": "Diary"},
                    "protocol_handlers": [{
                        "protocol": scheme,
                        "url": if link { "/open?source=%s" } else { "/unstaged?url=%s" },
                        "distribution_only": distribution_only
                    }]
                }),
            );
            assert_eq!(
                (plan.stampable, plan.module_link),
                (false, link),
                "{plan:?}"
            );
        }
    }
}

#[test]
fn seeded_shared_keychain_groups_keep_each_bundles_default_first() {
    use exact_apple_stamp::plist::Entitlements;
    use serde_json::json;

    let app = TempDir::new().unwrap();
    let manifest = |groups| {
        json!({"app":{"id":"org.example.test","name":"Test"},
        "host":{"ios":{"bundleId":"org.example.store","keychainGroups":groups}}})
    };
    for groups in [
        json!("org.example.signin"),
        json!([""]),
        json!(["org..signin"]),
        json!(["org.*"]),
        json!(["$(AppIdentifierPrefix)org.example.signin"]),
        json!(["org.example.signin", "org.example.signin"]),
    ] {
        write_hello_app(app.path(), manifest(groups));
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(error.contains("/host/ios/keychainGroups"), "{error}");
    }
    for host in [
        "android", "macos", "linux", "windows", "tvos", "watchos", "web",
    ] {
        let mut config = manifest(json!(["org.example.signin"]));
        config["host"] = json!({(host):config["host"]["ios"]});
        write_hello_app(app.path(), config);
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(
            error.contains(&format!("/host/{host}/keychainGroups")),
            "{error}"
        );
        assert!(error.contains("host.ios.keychainGroups"), "{error}");
    }
    for (sdk, prefix) in [
        (SdkTarget::Device, "$(AppIdentifierPrefix)"),
        (SdkTarget::Simulator, ""),
    ] {
        let plain = development_plan(app.path(), sdk, manifest(json!([])));
        assert!(plain.stampable && !plain.entitlements.contains("keychain-access-groups"));
        let own = "org.example.store";
        let shared = "org.example.signin";
        let files = "org.example.files";
        let source = contract::Manifest::read(app.path()).unwrap();
        let grants = Entitlements::new(&source, own, sdk, true, false, false);
        let mut reader = grants.share_extension(&source);
        reader.read_keychain_of(&grants);
        let id = format!("{prefix}{own}");
        assert_eq!(reader.keychain_access_groups, [format!("{id}.share"), id]);
        for declared in [vec![shared, files], vec![own], vec![shared, own, files]] {
            let plan = development_plan(app.path(), sdk, manifest(json!(declared)));
            assert_eq!(plan.stampable, sdk == SdkTarget::Device);
            assert_eq!(plan.module_link, sdk == SdkTarget::Simulator);
            let source = contract::Manifest::read(app.path()).unwrap();
            let grants = Entitlements::new(&source, own, sdk, true, false, false);
            assert_eq!(plan.entitlements, grants.plist(false));
            for (target, suffix) in [
                (grants.share_extension(&source), ".share"),
                (grants.widget_extension(&source), ".widgets"),
                (grants, ""),
            ] {
                let id = format!("{own}{suffix}");
                let mut expected = vec![format!("{prefix}{id}")];
                for group in &declared {
                    if *group != id {
                        expected.push(format!("{prefix}{group}"));
                    }
                }
                assert_eq!(target.keychain_access_groups, expected);
            }
        }
    }
}

#[test]
fn seeded_app_groups_reach_the_app_and_its_extensions() {
    use exact_apple_stamp::plist::Entitlements;
    use serde_json::json;

    let app = TempDir::new().unwrap();
    let id = "org.example.store";
    let manifest = |host: &str, groups| json!({"app":{"id":id,"name":"Test"},"host":{(host):{"appGroups":groups}}});
    let shared = "group.org.example.shared";
    for groups in [
        json!(shared),
        json!(["org.example.shared"]),
        json!(["group."]),
        json!(["group.*"]),
        json!([shared, shared]),
    ] {
        write_hello_app(app.path(), manifest("ios", groups.clone()));
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(error.contains("/host/ios/appGroups"), "{error}");
        write_hello_app(app.path(), manifest("macos", groups));
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(error.contains("/host/macos/appGroups"), "{error}");
    }
    for host in ["android", "linux", "windows", "tvos", "watchos", "web"] {
        write_hello_app(app.path(), manifest(host, json!([shared])));
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(
            error.contains(&format!("/host/{host}/appGroups"))
                && error.contains("host.ios.appGroups"),
            "{error}"
        );
    }
    let entitlement = "com.apple.security.application-groups";
    let inbox = format!("group.{id}.share");
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let plain = development_plan(app.path(), sdk, manifest("ios", json!([])));
        assert!(plain.stampable && !plain.entitlements.contains(entitlement));
        let plan = development_plan(app.path(), sdk, manifest("ios", json!([shared])));
        assert!(plan.entitlements.contains(&format!(
            "<key>{entitlement}</key><array><string>{shared}</string></array>"
        )));
        // A Simulator template cannot gain the entitlement sections.
        assert_eq!(plan.stampable, sdk == SdkTarget::Device);
        assert_eq!(plan.module_link, sdk == SdkTarget::Simulator);

        let mut source = contract::Manifest::read(app.path()).unwrap();
        source.json["share_target"] = json!({"action":"/"});
        source.json["host"]["ios"]["appGroups"] = json!([shared, inbox]);
        let grants = Entitlements::new(&source, id, sdk, true, false, false);
        assert_eq!(grants.application_groups, [inbox.as_str(), shared]);
        let share = grants.share_extension(&source);
        assert_eq!(share.application_groups, grants.application_groups);
        let widget = grants.widget_extension(&source);
        assert_eq!(widget.application_groups, [shared, inbox.as_str()]);
        assert!(grants.watch_app(&source).application_groups.is_empty());

        // The widgets and the app share the saved values, and no other extension reads them.
        let values = format!("group.{id}.widgets");
        source.json["widgets"] = json!([{}]);
        source.json["host"]["ios"]["appGroups"] = json!([shared]);
        let grants = Entitlements::new(&source, id, sdk, true, false, false);
        assert_eq!(
            grants.application_groups,
            [inbox.as_str(), values.as_str(), shared]
        );
        let widget = grants.widget_extension(&source);
        assert_eq!(widget.application_groups, [values.as_str(), shared]);
        let share = grants.share_extension(&source);
        assert_eq!(share.application_groups, [inbox.as_str(), shared]);
    }
}

#[test]
fn seeded_a_mail_app_registers_mailto_and_requests_the_entitlement() {
    use exact_apple_stamp::plist::Entitlements;
    use serde_json::json;

    let app = TempDir::new().unwrap();
    let id = "org.example.mail";
    let manifest = |host: &str, value: bool, protocol: &str| {
        json!({"app":{"id":id,"name":"Mail"},"host":{(host):{"mailClient":value}},
            "protocol_handlers":[{"protocol":protocol,"url":"/compose?to=%s"}]})
    };
    let mut archived = manifest("ios", true, "mailto");
    archived["protocol_handlers"][0]["distribution_only"] = true.into();
    for invalid in [manifest("ios", true, "mail"), archived] {
        write_hello_app(app.path(), invalid);
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(error.contains("/host/ios/mailClient"), "{error}");
        assert!(error.contains("needs the mailto scheme"), "{error}");
    }
    write_hello_app(app.path(), manifest("ios", true, "mailto"));
    contract::Manifest::read(app.path()).unwrap();
    for host in [
        "android", "macos", "linux", "windows", "tvos", "watchos", "web",
    ] {
        write_hello_app(app.path(), manifest(host, true, "mailto"));
        let error = contract::Manifest::read(app.path()).unwrap_err();
        assert!(
            error.contains(&format!("/host/{host}/mailClient"))
                && error.contains("host.ios.mailClient"),
            "{error}"
        );
    }
    write_hello_app(app.path(), manifest("ios", false, "mail"));
    contract::Manifest::read(app.path()).unwrap();

    let entitlement = "<key>com.apple.developer.mail-client</key><true/>";
    let schemes = |value| {
        json!({"app":{"id":id,"name":"Mail"},
            "host":{"ios":{"mailClient":value,"urlSchemes":["MailTo"]}}})
    };
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let plain = development_plan(app.path(), sdk, schemes(false));
        assert!(plain.stampable && !plain.entitlements.contains("mail-client"));
        let plan = development_plan(app.path(), sdk, schemes(true));
        assert!(plan.entitlements.contains(entitlement), "{plan:?}");
        assert_eq!(plan.stampable, sdk == SdkTarget::Device);
        assert_eq!(plan.module_link, sdk == SdkTarget::Simulator);

        let source = contract::Manifest::read(app.path()).unwrap();
        let grants = Entitlements::new(&source, id, sdk, true, false, false);
        for bundle in [
            grants.share_extension(&source),
            grants.widget_extension(&source),
            grants.watch_app(&source),
        ] {
            assert!(!bundle.plist(false).contains("mail-client"));
        }
    }
}

#[test]
fn seeded_associated_domains_require_a_simulator_link_even_without_keychain() {
    let app = TempDir::new().unwrap();
    let domain = "applinks:example.org";
    for (value, link) in [
        (serde_json::json!([domain]), true),
        (serde_json::json!([]), false),
        (serde_json::json!(false), false),
        (serde_json::json!(true), false),
    ] {
        let plan = development_plan(
            app.path(),
            SdkTarget::Simulator,
            serde_json::json!({"app":{"id":"org.example.test","name":"Test"},
                "host":{"ios":{"associatedDomains":value}}}),
        );
        assert_eq!(plan.entitlements.contains(domain), link);
        assert_eq!(
            (plan.stampable, plan.module_link),
            (!link, link),
            "{plan:?}"
        );
        if link {
            assert!(plan
                .native_reasons
                .iter()
                .any(|r| r.detail.contains("associatedDomains")));
        }
    }
}

fn with_template(sdk: SdkTarget, check: impl FnOnce(&StampRequest<'_>, HostPackManifest)) {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/hello");
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    let manifest = build_host_pack(pack.path(), sdk, COMMIT_A, "core");
    let req = StampRequest {
        app_dir: &app,
        out_dir: out.path(),
        host_pack_dir: pack.path(),
        sdk,
        host_target: Target::LinuxX64,
        host_env: HostEnvironment::default(),
        expected_commit: Some(COMMIT_A),
        allow_unpinned_host_pack: false,
        bundle_id_override: None,
        version_override: None,
        build_number_override: None,
        part_pin: None,
    };
    check(&req, manifest);
}

fn replace_host(req: &StampRequest<'_>, m: &mut HostPackManifest, bytes: &[u8]) {
    let host = &mut m.hosts[0];
    let dir = req.host_pack_dir.join(&host.bundle_dir);
    fs::write(dir.join(&host.executable_name), bytes).unwrap();
    host.executable_sha256 = format!("{:x}", Sha256::digest(bytes));
    host.host_bytes = bytes.len() as u64;
    fs::write(
        req.host_pack_dir.join(HOST_MANIFEST_REL_PATH),
        serde_json::to_vec(m).unwrap(),
    )
    .unwrap();
}

#[test]
fn seeded_device_vector_reader_gets_a_record_count_even_for_hello() {
    with_template(SdkTarget::Device, |req, mut manifest| {
        manifest.hosts[0].svg_vectors = true;
        fs::write(
            req.host_pack_dir.join(HOST_MANIFEST_REL_PATH),
            serde_json::to_vec(&manifest).unwrap(),
        )
        .unwrap();
        let hello = stamp(req, |_| {}).unwrap();
        assert_eq!(
            fs::read(hello.bundle_path.join("vectors.bin")).unwrap(),
            0u32.to_le_bytes()
        );
    });
}

#[test]
fn seeded_device_template_cannot_carry_a_signature_without_a_resource_seal() {
    with_template(SdkTarget::Device, |req, mut m| {
        replace_host(req, &mut m, &executable(req.sdk, &["__text"], true));
        let err = stamp(req, |_| {}).unwrap_err();
        assert!(err.message.contains("unsigned"), "{err}");
        assert!(!req.out_dir.join("Hello.app").exists());
    });
}

#[test]
fn seeded_simulator_template_must_leave_both_entitlement_sections_to_the_app() {
    with_template(SdkTarget::Simulator, |req, mut m| {
        let plain = stamp(req, |_| {}).unwrap();
        let original = fs::read(&plain.executable_path).unwrap();
        for sections in [
            &["__text", "__entitlements", "__ents_der"][..],
            &["__entitlements"],
            &["__ents_der"],
        ] {
            replace_host(req, &mut m, &executable(req.sdk, sections, false));
            let err = stamp(req, |_| {}).unwrap_err();
            assert!(
                err.message.contains("without embedded entitlements"),
                "{err}"
            );
            assert_eq!(fs::read(&plain.executable_path).unwrap(), original);
        }

        let mut clean = m.hosts[0].clone();
        clean.id = "plain".into();
        clean.bundle_dir = "apple/plain/Hello.app".into();
        clean.executable_sha256 = plain.cohort.executable_sha256;
        clean.host_bytes = original.len() as u64;
        let dir = req.host_pack_dir.join(&clean.bundle_dir);
        fs::create_dir_all(&dir).unwrap();
        fs::copy(plain.executable_path, dir.join("Hello")).unwrap();
        m.hosts.push(clean);
        replace_host(req, &mut m, &executable(req.sdk, &["__ents_der"], false));
        let result = stamp(req, |_| {}).unwrap();
        assert_eq!(result.cohort.host_id, "plain");
        assert_eq!(result.classification.host.unwrap().host_id, "plain");
        assert_eq!(fs::read(result.executable_path).unwrap(), original);

        let preferred = universal(original.clone(), &original, false, false);
        replace_host(req, &mut m, &preferred);
        let result = stamp(req, |_| {}).unwrap();
        assert_eq!(result.cohort.host_id, "dev-sim");
        assert_eq!(fs::read(result.executable_path).unwrap(), preferred);
    });
}

#[test]
fn seeded_stamping_uses_the_executable_checked_before_compilation() {
    with_template(SdkTarget::Simulator, |req, m| {
        let host = &m.hosts[0];
        let path = req
            .host_pack_dir
            .join(&host.bundle_dir)
            .join(&host.executable_name);
        let result = stamp(req, |event| {
            if event.step == "verify-host" && event.phase == StepPhase::Done {
                fs::write(&path, executable(req.sdk, &["__entitlements"], false)).unwrap();
            }
        })
        .unwrap();
        let bytes = fs::read(result.executable_path).unwrap();
        assert_eq!(
            format!("{:x}", Sha256::digest(bytes)),
            host.executable_sha256
        );
    });
}

#[test]
fn seeded_malformed_load_commands_do_not_hide_a_device_signature() {
    with_template(SdkTarget::Device, |req, mut m| {
        let mut bytes = executable(req.sdk, &["__text"], true);
        bytes[16..20].copy_from_slice(&1u32.to_le_bytes());
        replace_host(req, &mut m, &bytes);
        assert_eq!(
            stamp(req, |_| {}).unwrap_err().code,
            "stamp.invalid-template"
        );
        bytes[36..40].copy_from_slice(&u32::MAX.to_le_bytes());
        replace_host(req, &mut m, &bytes);
        assert_eq!(
            stamp(req, |_| {}).unwrap_err().code,
            "stamp.invalid-template"
        );
    });
}

#[test]
fn seeded_universal_host_requires_a_clean_executable_in_every_slice() {
    with_template(SdkTarget::Simulator, |req, mut m| {
        let arm = executable(req.sdk, &["__text"], false);
        for wide in [false, true] {
            for little in [false, true] {
                let bytes = universal(arm.clone(), &arm, wide, little);
                replace_host(req, &mut m, &bytes);
                let result = stamp(req, |_| {}).unwrap();
                assert_eq!(fs::read(result.executable_path).unwrap(), bytes);
            }
        }
        let mut intel = arm.clone();
        intel[4..8].copy_from_slice(&0x0100_0007u32.to_le_bytes());
        let mut no_arm = universal(intel.clone(), &arm, false, false);
        no_arm[4..8].copy_from_slice(&1u32.to_be_bytes());
        let mut truncated = universal(intel.clone(), &arm, true, false);
        truncated.pop();
        for invalid in [
            intel,
            no_arm,
            truncated,
            universal(executable(req.sdk, &[], true), &arm, false, false),
            universal(
                executable(req.sdk, &["__ents_der"], false),
                &arm,
                true,
                false,
            ),
            universal(
                arm.clone(),
                &executable(req.sdk, &["__entitlements"], false),
                false,
                true,
            ),
        ] {
            replace_host(req, &mut m, &invalid);
            assert_eq!(
                stamp(req, |_| {}).unwrap_err().code,
                "stamp.invalid-template"
            );
        }
    });
}

// These rows cover each rule. The CLI suite checks every row.
const ROWS: &[&str] = &[
    "clean",
    "granted",
    "plist_code",
    "disguised",
    "signed",
    "empty",
    "script",
    "execute",
    "symlink",
    "resources_file",
    "empty_resources",
    "resource_collision",
    "resource_case",
    "resource_plan",
    "resource_nested",
    "resources",
    "swift",
    "fw_png",
    "fw_empty",
    "info_dir",
    "main_entitlements",
    "main_der_intel",
    "main_signed_intel",
    "main_dylib",
    "wrong_platform",
    "bundle_case",
    "parent_case",
    "ledger_missing",
    "ledger_digest",
    "stale_digest",
    "shared_digest",
    "double_separator",
    "exe_resources",
    "single_separator",
    "exe_nfc",
    "exe_overlay",
    "todhri",
    "exe_nfd",
    "leaf_limit",
    "leaf_over",
    "leaf_nfd_limit",
    "leaf_nfd_over",
    "leaf_nfc_limit",
    "parent_limit",
    "parent_nfd_limit",
    "parent_nfd_over",
    "parent_nfc_limit",
    "resource_nfd_limit",
    "resource_nfc_limit",
    "mixed_exclusions",
    #[cfg(target_os = "macos")]
    "angstrom",
    #[cfg(target_os = "macos")]
    "long_nfd",
    #[cfg(target_os = "macos")]
    "ring",
    #[cfg(target_os = "macos")]
    "parent_ring",
    #[cfg(target_os = "macos")]
    "resource_ring",
    "ledger_shared",
    "ledger_case",
    "ledger_nfc",
    "spare_ledger_case",
    "spare_ledger_nfc",
    "ledger_escape",
    "ledger_directory",
    "slash",
    "slashdot",
    "sidecar_signed_intel",
    "sidecar_library",
    "dotbundle",
    "sidecar_mode",
    "sidecar_signed",
    "sibling",
    "overlap",
    "nohosts",
    "emptyhosts",
];

#[test]
fn seeded_template_refuses_unlisted_code_before_publication() {
    assert_eq!(admission::check(|name| ROWS.contains(&name)), ROWS.len());
}

#[test]
fn restamping_publishes_bundle_and_receipts_after_signing_succeeds() {
    use exact_apple_stamp::stamp::{assemble, Tools};
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({"app":{"id":"com.example.test","name":"Test"}}),
    );
    build_host_pack(pack.path(), SdkTarget::Simulator, COMMIT_A, "interim");
    let req = StampRequest {
        app_dir: app.path(),
        out_dir: out.path(),
        host_pack_dir: pack.path(),
        sdk: SdkTarget::Simulator,
        host_target: Target::MacArm64,
        host_env: HostEnvironment::default(),
        expected_commit: Some(COMMIT_A),
        allow_unpinned_host_pack: false,
        bundle_id_override: None,
        version_override: None,
        build_number_override: None,
        part_pin: None,
    };
    let previous = stamp(&req, |_| {}).unwrap();
    assert_eq!(previous.product.identifier, "com.example.test");
    let record = fs::read(&previous.build_record_path).unwrap();
    let before = fs::read(&previous.product_path).unwrap();
    let failed = assemble(
        &req,
        |_| {},
        Tools {
            prepare_signer: Some(&|_| {
                Ok(Box::new(|bundle, _| {
                    let entitlements = bundle.parent().unwrap().join("entitlements.plist");
                    assert!(entitlements.is_file());
                    fs::remove_file(bundle.join("hello.plan")).unwrap();
                    Err(exact_apple_stamp::StampError::new(
                        "stamp.signing",
                        "signer refused",
                    ))
                }))
            }),
            ..Tools::default()
        },
    );
    assert_eq!(failed.unwrap_err().code, "stamp.signing");
    assert!(previous.bundle_path.join("hello.plan").is_file());
    assert_eq!(fs::read(&previous.product_path).unwrap(), before);
    assert_eq!(fs::read(&previous.build_record_path).unwrap(), record);
    write_hello_app(
        app.path(),
        serde_json::json!({
            "app":{"id":"com.example.test","name":"Test"},
            "host":{"ios":{"bundleId":"org.example.2048-ios"},
                    "android":{"applicationId":"org.example.play_app"}}
        }),
    );
    let signed = assemble(
        &req,
        |_| {},
        Tools {
            prepare_signer: Some(&|_| {
                Ok(Box::new(|bundle, _| {
                    let plist = fs::read_to_string(bundle.join("Info.plist")).unwrap();
                    assert!(plist.contains(
                        "<key>CFBundleIdentifier</key><string>org.example.2048-ios</string>"
                    ));
                    fs::write(bundle.join("signature"), b"ad hoc").unwrap();
                    Ok(())
                }))
            }),
            ..Tools::default()
        },
    )
    .unwrap();
    assert!(signed.product.signed);
    assert_eq!(signed.product.identifier, "org.example.2048-ios");
    assert_eq!(signed.cohort.bundle_id, signed.product.identifier);
    assert_eq!(signed.cohort.plan_digest, previous.cohort.plan_digest);
    assert!(signed.bundle_path.join("signature").is_file());
    assert!(signed.product.bundle_bytes > previous.product.bundle_bytes);
    assert_eq!(
        signed.build_record.publication.unwrap().bundle_bytes,
        signed.product.bundle_bytes
    );
    let receipt: serde_json::Value =
        serde_json::from_slice(&fs::read(signed.product_path).unwrap()).unwrap();
    assert_eq!(receipt["signed"], true);
}

#[test]
fn alternate_icons_need_xcode_and_a_catalog_compiler() {
    with_template(SdkTarget::Device, |template, _| {
        let app = TempDir::new().unwrap();
        let mut image = resvg::tiny_skia::Pixmap::new(1024, 1024).unwrap();
        image.fill(resvg::tiny_skia::Color::WHITE);
        image.save_png(app.path().join("icon.png")).unwrap();
        write_hello_app(
            app.path(),
            serde_json::json!({
                "app":{"id":"org.example.icons","name":"Food"},
                "icons":[{"src":"icon.png"}],
                "alternate_icons":[{"name":"Alt","icons":[{"src":"icon.png"}]}]
            }),
        );
        for (host_target, has_xcode) in [
            (Target::LinuxX64, true),
            (Target::MacArm64, true),
            (Target::MacArm64, false),
        ] {
            let req = StampRequest {
                app_dir: app.path(),
                host_target,
                host_env: HostEnvironment {
                    has_xcode,
                    ..Default::default()
                },
                ..*template
            };
            let err = stamp(&req, |_| {}).unwrap_err();
            assert_eq!(err.code, "stamp.not-stampable");
            assert!(err.message.contains("alternate_icons") && err.message.contains("Xcode"));
            assert_eq!(
                err.message.contains("icon_compiler_required"),
                host_target != Target::MacArm64 || !has_xcode,
                "{err}"
            );
        }
    });
}

#[test]
fn a_launch_colour_is_compiled_with_xcode_and_left_to_ios_without_it() {
    use exact_apple_stamp::stamp::{assemble, Tools};
    use exact_apple_stamp::StampError;
    fn compile(
        _: &StampRequest,
        manifest: &contract::Manifest,
        _: &Path,
        plist: &mut exact_apple_stamp::plist::PlistOptions,
    ) -> Result<(), StampError> {
        plist.launch_colour = exact_apple_stamp::icons::launch_colour(&manifest.json).is_some();
        Ok(())
    }
    with_template(SdkTarget::Simulator, |template, _| {
        for (colour, has_xcode, icons, named) in [
            ("#1a1040", true, true, true),
            ("#1a1040", false, true, false),
            ("#1a1040", true, false, false),
            ("#ffffff", true, true, false),
        ] {
            let app = TempDir::new().unwrap();
            write_hello_app(
                app.path(),
                serde_json::json!({
                    "app":{"id":"org.example.dusk","name":"Dusk"},
                    "background_color":colour,
                    "color_scheme_dark":{"theme_color":"#000000"}
                }),
            );
            let out = TempDir::new().unwrap();
            let req = StampRequest {
                app_dir: app.path(),
                out_dir: out.path(),
                host_target: Target::MacArm64,
                host_env: HostEnvironment {
                    has_xcode,
                    ..Default::default()
                },
                ..*template
            };
            let tools = Tools {
                icons: icons.then_some(compile as _),
                ..Default::default()
            };
            let built = assemble(&req, |_| {}, tools).unwrap();
            let plist = fs::read_to_string(built.bundle_path.join("Info.plist")).unwrap();
            assert_eq!(
                plist.contains("UIColorName"),
                named,
                "{colour} {has_xcode} {icons}"
            );
        }
        let app = TempDir::new().unwrap();
        write_hello_app(
            app.path(),
            serde_json::json!({
                "app":{"id":"org.example.dusk","name":"Dusk"},
                "color_scheme_dark":{"icons":[{"src":"night.png"}]}
            }),
        );
        let req = StampRequest {
            app_dir: app.path(),
            ..*template
        };
        let err = stamp(&req, |_| {}).unwrap_err();
        assert!(err.message.contains("color_scheme_dark"), "{err}");
    });
}

#[test]
fn seeded_memory_switches_sign_only_the_device_app() {
    use exact_apple_stamp::plist::Entitlements;
    use serde_json::json;
    let app = TempDir::new().unwrap();
    let id = "org.example.buffers";
    for (field, suffix) in [
        ("extendedVirtualAddressing", "extended-virtual-addressing"),
        ("increasedMemoryLimit", "increased-memory-limit"),
    ] {
        let key = format!("com.apple.developer.kernel.{suffix}");
        let config = |host: &str, value| json!({"app":{"id":id,"name":"Buffers"},"host":{(host):{(field):value}}});
        for (host, value) in [("ios", json!(1)), ("macos", json!(true))] {
            write_hello_app(app.path(), config(host, value));
            let error = contract::Manifest::read(app.path()).unwrap_err();
            assert!(error.contains(field), "{error}");
        }
        for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
            for enabled in [false, true] {
                let plan = development_plan(app.path(), sdk, config("ios", json!(enabled)));
                assert!(plan.stampable, "{plan:?}");
                let signed = enabled && sdk == SdkTarget::Device;
                assert_eq!(
                    plan.entitlements
                        .matches("com.apple.developer.kernel.")
                        .count(),
                    usize::from(signed)
                );
                assert_eq!(
                    plan.entitlements
                        .contains(&format!("<key>{key}</key><true/>")),
                    signed
                );
            }
        }
        let source = contract::Manifest::read(app.path()).unwrap();
        let grants = Entitlements::new(&source, id, SdkTarget::Device, false, false, false);
        assert_eq!(grants.devices[&key], true);
        for bundle in [
            grants.share_extension(&source),
            grants.widget_extension(&source),
            grants.watch_app(&source),
        ] {
            assert!(!bundle.plist(false).contains(&key));
        }
    }
}

#[test]
fn apple_sign_in_uses_the_signed_identifier_only_when_called() {
    use exact_module_schema::local::SIGN_IN;
    let dir = TempDir::new().unwrap();
    let app = dir.path();
    let fixture =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages/sign-in/tests/apple");
    let mut json: serde_json::Value =
        serde_json::from_slice(&fs::read(fixture.join("app.json")).unwrap()).unwrap();
    let run = |manifest: &serde_json::Value, id: Option<&str>| {
        fs::write(app.join("app.json"), manifest.to_string()).unwrap();
        let mut request = ClassifyRequest {
            app_dir: app,
            overrides: Default::default(),
            sdk: SdkTarget::Device,
            host_target: Target::MacArm64,
            host_env: HostEnvironment::default(),
            development_host: None,
            keeps_secrets: false,
        };
        request.overrides.bundle_id = id;
        classify(&request).map(|c| c.entitlements.contains("com.apple.developer.applesignin"))
    };
    let entry = app.join("app.contract");
    let unused = format!(
        r#"use {{ SignInCredential }} from "{SIGN_IN}"

component App:
  mutation cred as shape SignInCredential
  view:
    text "Hello"
"#
    );
    fs::write(&entry, unused).unwrap();
    assert!(!run(&json, None).unwrap());
    fs::copy(fixture.join("app.contract"), &entry).unwrap();
    assert!(run(&json, None).unwrap());
    json["host"]["ios"]["bundleId"] = "org.example.store".into();
    let mismatch = run(&json, None).unwrap_err().message;
    assert!(
        mismatch.contains("dev.example.preview") && mismatch.contains("org.example.store"),
        "{mismatch}"
    );
    json["config"][SIGN_IN]["apple.clientId"] = "org.example.store".into();
    assert!(run(&json, None).unwrap());
    let dev = "org.example.dev";
    let mismatch = run(&json, Some(dev)).unwrap_err().message;
    assert!(
        mismatch.contains("org.example.store") && mismatch.contains("org.example.dev"),
        "{mismatch}"
    );
    json["config"][SIGN_IN]["apple.clientId"] = dev.into();
    assert!(run(&json, Some(dev)).unwrap());
}
