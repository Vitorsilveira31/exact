use super::*;

#[test]
fn a_template_runs_an_app_that_sets_its_first_page_audio_session_and_permissions() {
    let app = TempDir::new().unwrap();
    let sdk = SdkTarget::Device;
    let manifest = HostPackManifest::default_for(sdk);
    write_hello_app(
        app.path(),
        serde_json::json!({
            "app":{"id":"com.example.entry","name":"Entry"},
            "start_url":"/gallery", "audio_session":"playback",
            "permissions":{"android.permission.CAMERA":"Scan a page."}
        }),
    );
    fs::write(
        app.path().join("app.contract"),
        r#"routes nav:
  home "/"
  gallery "/gallery"
component App:
  view:
    text "Entry"
"#,
    )
    .unwrap();
    let result = classify_template(app.path(), sdk, &manifest);
    assert!(result.stampable, "{:?}", result.native_reasons);
}

#[test]
fn the_plist_carries_a_first_page_other_than_the_root() {
    let plist = |start: &str| {
        let app = contract::Manifest {
            json: serde_json::json!({"start_url":start}),
            ..contract::Manifest::default()
        };
        PlistOptions::minimal("com.example.entry", "Entry")
            .with_manifest(&app)
            .map(|options| render_info_plist(&options))
    };
    assert!(plist("/gallery?a=1&b=2")
        .unwrap()
        .contains("<key>ExactStartLocation</key><string>/gallery?a=1&amp;b=2</string>"));
    for root in ["", "/"] {
        assert!(!plist(root).unwrap().contains("ExactStartLocation"));
    }
    assert!(plist("/gallery\u{1}").is_err());
}

/// Every prebuilt host opens the location it reads, and an app without routes has only the root.
#[test]
fn a_stamped_app_selects_its_start_url_and_scenes_from_its_routes() {
    let sdk = SdkTarget::Simulator;
    let pack = TempDir::new().unwrap();
    let mut host = build_host_pack(pack.path(), sdk, COMMIT_A, "core");
    host.hosts[0].plan_readers = true;
    fs::write(
        pack.path().join(HOST_MANIFEST_REL_PATH),
        serde_json::to_vec(&host).unwrap(),
    )
    .unwrap();
    let routes = "routes nav:\n  home \"/\"\n  gallery \"/gallery\"\n";
    let link = r#"component App:
  action follow(url: string):
    openWindow(url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      link "Gallery" href="/gallery"
"#;
    let plain = "component App:\n  view:\n    text \"Entry\"\n";
    for (routes, body, scenes) in [
        ("", plain, false),
        (routes, plain, false),
        (routes, link, true),
    ] {
        let app = TempDir::new().unwrap();
        write_hello_app(
            app.path(),
            serde_json::json!({
                "app":{"id":"com.example.entry","name":"Entry"}, "start_url":"/gallery"
            }),
        );
        let source = format!("{routes}{body}");
        fs::write(app.path().join("app.contract"), &source).unwrap();
        let out = TempDir::new().unwrap();
        let request = StampRequest {
            app_dir: app.path(),
            host_pack_dir: pack.path(),
            out_dir: out.path(),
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
        let bundle = stamp(&request, |_| {}).unwrap().bundle_path;
        let plist = fs::read_to_string(bundle.join("Info.plist")).unwrap();
        let starts = plist.contains("<key>ExactStartLocation</key><string>/gallery</string>");
        assert_eq!(starts, !routes.is_empty(), "{plist}");
        assert!(
            plist.contains(&format!(
                "<key>UIApplicationSupportsMultipleScenes</key><{scenes}/>"
            )),
            "{source}"
        );
    }
}

#[test]
fn stamped_drag_files_need_the_same_read_grant_as_linked_files() {
    use exact_module_schema::closure::SurfaceEntry;
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    let sdk = SdkTarget::Simulator;
    let mut host = build_host_pack(pack.path(), sdk, COMMIT_A, "interim");
    host.hosts[0].surface_set.entries.insert(SurfaceEntry {
        package_id: "runtime/ibex3".into(),
        provider: "ios".into(),
        slice: "default".into(),
        symbol_kind: "view".into(),
        symbol_name: "runtime".into(),
        view_commands: vec![],
        target_schema_digest: "0".repeat(64),
    });
    fs::write(
        pack.path().join(HOST_MANIFEST_REL_PATH),
        serde_json::to_vec(&host).unwrap(),
    )
    .unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({"app":{"id":"com.example.mail","name":"Mail"}}),
    );
    fs::write(
        app.path().join("app.contract"),
        r#"component App:
  view:
    link href="/" draggable=true dataTransfer=DataTransfer(files=["app:/data/mail/a"], names=["A"]):
      text "Drag"
"#,
    )
    .unwrap();
    let req = StampRequest {
        app_dir: app.path(),
        host_pack_dir: pack.path(),
        out_dir: out.path(),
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

    let entry = app.path().join("app.ts");
    fs::write(&entry, r#"export const grants = "fs.read app:/data/mail";"#).unwrap();
    let linked = TempDir::new().unwrap();
    let (plan, map) = contract::compile_path_mapped(&app.path().join("app.contract")).unwrap();
    let stage =
        || exact_apple_stamp::drag_files::stage_file_reads(linked.path(), &plan, &map, None);
    stage().unwrap();
    let bundle = stamp(&req, |_| {}).unwrap().bundle_path;
    for dir in [linked.path(), bundle.as_path()] {
        assert_eq!(
            fs::read_to_string(dir.join("ExactDragReads.json")).unwrap(),
            r#"["app:/data/mail"]"#
        );
    }
    fs::write(
        entry,
        r#"export const grants = "fs.read app:/data/mailbox";"#,
    )
    .unwrap();
    assert!(stage().unwrap_err().contains("fs.read app:/data"));
    assert!(stamp(&req, |_| {})
        .unwrap_err()
        .to_string()
        .contains("fs.read app:/data"));
}
