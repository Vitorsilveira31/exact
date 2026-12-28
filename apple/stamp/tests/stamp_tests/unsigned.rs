use super::*;

#[test]
fn checkout_free_unsigned_stamp_emits_bundle_receipts_and_live_step_events() {
    let app = TempDir::new().unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({
            "name": "Alder & Spindle",
            "short_name": "Alder & Spindle",
            "orientation": "portrait",
            "userInterfaceStyle": "dark",
            "categories": ["productivity"],
            "open_url": { "schemes": ["sms"] },
            "app": {
                "id": "com.example.alder",
                "name": "Alder & Spindle",
                "version": "2.4.0",
                "buildNumber": "17"
            },
            "host": {
                "ios": {
                    "bundleId": "com.example.alder.ios",
                    "alternativeNames": [
                        { "name": "Alder & Ink", "pronunciationHint": "all-der" },
                        { "name": "Notebook" }
                    ],
                    "minimumOS": "17.0",
                    "deviceFamily": ["iphone"],
                    "statusBarHidden": true,
                    "localNetworking": "Sync with a server at home.",
                    "appTransportSecurity": { "allowsLocalNetworking": true }
                }
            },
            "deploy": { "store": { "ios": "0" } }
        }),
    );
    fs::write(
        app.path().join("app.forma"),
        "forma probe\n\ntheme\n  AccentColor = light-dark(#c8102e, #ff453a)\n",
    )
    .unwrap();
    fs::create_dir_all(app.path().join("assets")).unwrap();
    fs::write(app.path().join("assets/readme.txt"), b"bundled").unwrap();

    let pack = TempDir::new().unwrap();
    build_host_pack(pack.path(), SdkTarget::Device, COMMIT_A, "core");
    let out = TempDir::new().unwrap();

    let mut events = Vec::new();
    let res = stamp(
        &StampRequest {
            app_dir: app.path(),
            host_pack_dir: pack.path(),
            out_dir: out.path(),
            sdk: SdkTarget::Device,
            host_target: Target::LinuxX64,
            host_env: HostEnvironment::default(),
            expected_commit: Some(COMMIT_A),
            allow_unpinned_host_pack: false,
            bundle_id_override: Some("com.example.alder.preview"),
            version_override: Some("2.5.0"),
            build_number_override: Some("42"),
            part_pin: None,
        },
        |ev| events.push(ev),
    )
    .unwrap();

    assert_eq!(res.bundle_path.file_name().unwrap(), "AlderSpindle.app");
    assert!(!res.bundle_path.join("_CodeSignature").exists());
    assert!(!res.product.signed);
    assert!(!res.product.distributable);
    assert_eq!(res.product.flavor, "development");
    assert_eq!(res.cohort.flavor, "development");
    assert!(!res.cohort.distributable);
    assert_eq!(res.product.identifier, "com.example.alder.preview");
    assert_eq!(res.product.version, "2.5.0");
    assert_eq!(res.product.build_number, "42");
    assert!(res.bundle_path.join("hello.plan").is_file());
    assert!(res.bundle_path.join("hello.sites").is_file());
    assert!(res.bundle_path.join("assets/readme.txt").is_file());
    assert!(res.bundle_path.join("PrivacyInfo.xcprivacy").is_file());
    assert!(res.bundle_path.join("exact-cohort.json").is_file());
    assert!(fs::read_to_string(&res.entitlements_path)
        .unwrap()
        .contains("<key>get-task-allow</key>"));
    assert!(res.product_path.is_file());
    assert!(res.build_record_path.is_file());

    let plist = fs::read_to_string(res.bundle_path.join("Info.plist")).unwrap();
    assert!(plist.contains(&format!(
        "<key>ExactAccentColor</key><array><integer>{}</integer><integer>{}</integer></array>",
        0xc8102eff_u32, 0xff453aff_u32
    )));
    assert!(plist
        .contains("<key>CFBundleSupportedPlatforms</key><array><string>iPhoneOS</string></array>"));
    assert!(
        plist.contains("<key>CFBundleIdentifier</key><string>com.example.alder.preview</string>")
    );
    assert!(plist.contains("<key>CFBundleShortVersionString</key><string>2.5.0</string>"));
    assert!(plist.contains("<key>CFBundleVersion</key><string>42</string>"));
    assert!(plist.contains("<key>CFBundleDisplayName</key><string>Alder &amp; Spindle</string>"));
    assert!(plist.contains("<key>UIDeviceFamily</key><array><integer>1</integer></array>"));
    assert!(plist.contains(
        "<key>NSLocalNetworkUsageDescription</key><string>Sync with a server at home.</string>"
    ));
    assert!(plist.contains("<key>NSAllowsLocalNetworking</key><true/>"));
    assert!(plist.contains(concat!(
        "<key>UISupportedInterfaceOrientations</key><array>",
        "<string>UIInterfaceOrientationPortrait</string>",
        "<string>UIInterfaceOrientationPortraitUpsideDown</string></array>"
    )));
    let expected_names = concat!(
        "<key>INAlternativeAppNames</key><array>",
        "<dict><key>INAlternativeAppName</key><string>Alder &amp; Ink</string>",
        "<key>INAlternativeAppNamePronunciationHint</key><string>all-der</string></dict>",
        "<dict><key>INAlternativeAppName</key><string>Notebook</string></dict></array>"
    );
    assert!(plist.contains(expected_names));
    assert!(plist.contains("<key>UIStatusBarHidden</key><true/>"));
    assert!(plist.contains("<key>LSRequiresIPhoneOS</key><true/>"));
    assert!(plist.contains("<key>DTSDKName</key><string>iphoneos18.0</string>"));
    assert!(plist.contains("<key>UIUserInterfaceStyle</key><string>Dark</string>"));
    assert!(plist.contains(
        "<key>LSApplicationCategoryType</key><string>public.app-category.productivity</string>"
    ));
    assert!(
        plist.contains("<key>LSApplicationQueriesSchemes</key><array><string>sms</string></array>")
    );
    assert!(!plist.contains("ExactTestIdentifiers"));
    assert!(!plist.contains("ExactDialogFeatures"));
    assert!(!plist.contains("ExactAuthoredInert"));
    assert!(!plist.contains("ExactFieldSubmit"));

    let privacy = fs::read_to_string(res.bundle_path.join("PrivacyInfo.xcprivacy")).unwrap();
    assert!(privacy.contains("NSPrivacyAccessedAPICategorySystemBootTime"));
    assert!(privacy.contains("35F9.1"));

    // Verify per-step timings and start/done progress events.
    assert_eq!(res.build_record.steps.len(), 4);
    for step in &res.build_record.steps {
        assert!(
            step.elapsed_ms().is_some(),
            "step {} missing elapsed_ms",
            step.name
        );
    }
    let starts = events
        .iter()
        .filter(|e| e.phase == StepPhase::Start)
        .count();
    let dones = events.iter().filter(|e| e.phase == StepPhase::Done).count();
    assert_eq!(starts, 4);
    assert_eq!(dones, 4);
    assert!(!res.bundle_path.join("vectors.bin").exists());

    // On dev-sim (interim host with VectorCatalogue), a zero-SVG plan writes the valid
    // 4-byte little-endian count=0 header (`[0, 0, 0, 0]`) instead of a 0-byte truncated file.
    let sim_pack = TempDir::new().unwrap();
    let sim_out = TempDir::new().unwrap();
    build_host_pack(sim_pack.path(), SdkTarget::Simulator, COMMIT_A, "interim");
    let sim_res = stamp(
        &StampRequest {
            app_dir: app.path(),
            host_pack_dir: sim_pack.path(),
            out_dir: sim_out.path(),
            sdk: SdkTarget::Simulator,
            host_target: Target::LinuxX64,
            host_env: HostEnvironment::default(),
            expected_commit: Some(COMMIT_A),
            allow_unpinned_host_pack: false,
            bundle_id_override: None,
            version_override: None,
            build_number_override: None,
            part_pin: None,
        },
        |_| {},
    )
    .unwrap();
    assert_eq!(
        fs::read(sim_res.bundle_path.join("vectors.bin")).unwrap(),
        0u32.to_le_bytes()
    );
    let plist = fs::read_to_string(sim_res.bundle_path.join("Info.plist")).unwrap();
    assert_eq!(sim_res.product.identifier, "com.example.alder.ios");
    assert!(plist.contains(
        "<key>CFBundleSupportedPlatforms</key><array><string>iPhoneSimulator</string></array>"
    ));
    assert!(!fs::read_to_string(&sim_res.entitlements_path)
        .unwrap()
        .contains("get-task-allow"));
}
