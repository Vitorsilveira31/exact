//! A simulator link: its entitlements, its objects and what a stopped build leaves.
use super::*;

#[test]
fn simulator_embeds_one_keychain_group_for_modules_and_account_origins() {
    for (views, calls, account) in [
        (true, false, false),
        (false, true, false),
        (true, true, false),
        (false, false, true),
        (true, true, true),
    ] {
        let mut packages = local::Packages::default();
        packages.views = views;
        packages.calls = calls;
        let required = requirements(&packages, account);
        assert_eq!(required.keychain_access_groups, ["dev.exact.vault"]);
        if !Path::new("/usr/bin/derq").exists() {
            eprintln!("skipped: /usr/bin/derq not present on this host");
            continue;
        }
        let out = tempfile::tempdir().unwrap();
        let bundle = out.path().join("Hello.app");
        let mut args = Vec::new();
        let entitlements = entitle_simulator(&mut args, &bundle, true, &required).unwrap();
        assert!(args.iter().any(|a| a == "__entitlements"), "{args:?}");
        assert!(args.iter().any(|a| a == "__ents_der"), "{args:?}");
        let xml = out.path().join("Keychain.entitlements");
        let der = out.path().join("Keychain.entitlements.der");
        assert!(xml.is_file());
        assert!(der.is_file());
        entitlements.remove().unwrap();
        assert!(!xml.exists());
        assert!(!der.exists());
    }
}

#[test]
fn simulator_embeds_push_mail_or_health_alone_without_modules() {
    if !Path::new("/usr/bin/derq").exists() {
        eprintln!("skipped: /usr/bin/derq not present on this host");
        return;
    }
    let mut packages = local::Packages::default();
    packages.show_activities(true, false);
    let push = requirements(&packages, false);
    let mut mail = requirements(&local::Packages::default(), false);
    mail.mail_client = true;
    let mut health = requirements(&local::Packages::default(), false);
    health.enable_device("device.health-write", None, false);
    let out = tempfile::tempdir().unwrap();
    let bundle = out.path().join("Fast.app");
    for (required, entry) in [
        (
            push,
            "<key>aps-environment</key><string>development</string>",
        ),
        (mail, "<key>com.apple.developer.mail-client</key><true/>"),
        (health, "<key>com.apple.developer.healthkit</key><true/>"),
    ] {
        let mut args = Vec::new();
        let files = entitle_simulator(&mut args, &bundle, true, &required).unwrap();
        for section in ["__entitlements", "__ents_der"] {
            assert!(args.iter().any(|a| a == section), "{section} for {entry}");
        }
        let xml = fs::read_to_string(out.path().join("Keychain.entitlements")).unwrap();
        assert!(xml.contains(entry), "{xml}");
        files.remove().unwrap();
    }
}

#[test]
fn call_only_swift_module_embeds_and_cleans_simulator_keychain_entitlements() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module_dir = root.join("modules/vault");
    fs::create_dir_all(module_dir.join("ios")).unwrap();
    fs::write(module_dir.join("ios/Vault.swift"), "").unwrap();
    fs::write(
        module_dir.join("module.contract"),
        "module:\n  requires signin.apple\n  requires device.icloud-documents\n  async probe() -> string\n",
    )
    .unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"name":"Vault","app":{"name":"Vault","id":"dev.exact.vault"},"packages":["local/vault"],"grants":["signin.apple","device.icloud-documents iCloud.org.example.books"]}"#,
    )
    .unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        r#"use probe from "local/vault"

component App:
  mutation answer as shape string
  action check:
    send answer = probe()
  view:
    button "Check" press=check
"#,
    )
    .unwrap();

    let plan = contract::compile_path(&entry).unwrap();
    let mut sources = Vec::new();
    let mut own = super::super::core_product::Selected::of(&super::super::BuildAction::Link);
    own.select_plan_providers(&plan, &serde_json::Value::Null, root, (false, false, false))
        .unwrap();
    let hosts = select_opt_in_hosts(&plan, root, false, false, false, &mut sources, &own).unwrap();
    assert!(!hosts.native_views);
    assert!(!own.packages.views);
    assert!(own.packages.calls);
    let packed = local::ios(&plan, root).unwrap();
    assert!(!packed.views);
    assert!(packed.calls);
    assert_eq!(
        requirements(&packed, false),
        requirements(&own.packages, false)
    );
    let entitlements = requirements(&own.packages, false);
    assert_eq!(
        serde_json::to_value(&entitlements).unwrap()["com.apple.developer.applesignin"],
        serde_json::json!(["Default"])
    );
    assert!(entitlements
        .plist(true)
        .contains("com.apple.developer.applesignin"));

    if !Path::new("/usr/bin/derq").exists() {
        eprintln!("skipped: /usr/bin/derq not present on this host");
        return;
    }

    // Both standalone (`own.packages`) and installed module-pack (`packed`) paths embed
    // Keychain XML + DER entitlements and remove temp files after linking.
    for packages in [&own.packages, &packed] {
        let out = tempfile::tempdir().unwrap();
        let bundle = out.path().join("Vault.app");
        let xml = out.path().join("Keychain.entitlements");
        let der = out.path().join("Keychain.entitlements.der");
        let mut args = Vec::new();
        let entitlements =
            entitle_simulator(&mut args, &bundle, true, &requirements(packages, false)).unwrap();
        assert!(args.iter().any(|a| a == "__entitlements"), "{args:?}");
        assert!(args.iter().any(|a| a == "__ents_der"), "{args:?}");
        let signed = fs::read_to_string(&xml).unwrap();
        assert!(signed.contains("com.apple.developer.ubiquity-container-identifiers"));
        assert!(signed.contains("<string>CloudDocuments</string>"));
        assert_eq!(signed.matches("iCloud.org.example.books").count(), 2);
        assert!(der.is_file());
        entitlements.remove().unwrap();
        assert!(!xml.exists());
        assert!(!der.exists());
    }

    // Dropping the guard on a failed link also removes temp entitlement files.
    let out = tempfile::tempdir().unwrap();
    let bundle = out.path().join("Vault.app");
    let xml = out.path().join("Keychain.entitlements");
    let der = out.path().join("Keychain.entitlements.der");
    {
        let mut args = Vec::new();
        let _guard =
            entitle_simulator(&mut args, &bundle, true, &requirements(&packed, false)).unwrap();
        assert!(xml.is_file());
        assert!(der.is_file());
    }
    assert!(!xml.exists());
    assert!(!der.exists());
}

#[test]
fn simulator_sections_skip_plain_hello_and_device_builds() {
    let hello_dir = super::super::root().join("apps/hello");
    let hello_plan = contract::compile_path(&hello_dir.join("app.contract")).unwrap();
    let mut sources = Vec::new();
    let mut own = super::super::core_product::Selected::of(&super::super::BuildAction::Link);
    own.select_plan_providers(
        &hello_plan,
        &serde_json::Value::Null,
        &hello_dir,
        (false, false, false),
    )
    .unwrap();
    let hosts = select_opt_in_hosts(
        &hello_plan,
        &hello_dir,
        false,
        false,
        false,
        &mut sources,
        &own,
    )
    .unwrap();
    assert!(!hosts.native_views);
    assert!(!own.packages.views);
    assert!(!own.packages.calls);
    let hello_packed = local::ios(&hello_plan, &hello_dir).unwrap();
    assert!(!hello_packed.views);
    assert!(!hello_packed.calls);

    let out = tempfile::tempdir().unwrap();
    let bundle = out.path().join("Hello.app");
    for packages in [&own.packages, &hello_packed] {
        let mut args = Vec::new();
        let files =
            entitle_simulator(&mut args, &bundle, true, &requirements(packages, false)).unwrap();
        assert!(
            args.is_empty(),
            "apps/hello must add 0 entitlement args: {args:?}"
        );
        files.remove().unwrap();
    }
    let mut args = Vec::new();
    let device = Entitlements::new(
        &Default::default(),
        "org.exact.native",
        SdkTarget::Device,
        true,
        true,
        true,
    );
    entitle_simulator(&mut args, &bundle, false, &device)
        .unwrap()
        .remove()
        .unwrap();
    assert!(args.is_empty());
    assert!(!out.path().join("Keychain.entitlements").exists());
    assert!(!out.path().join("Keychain.entitlements.der").exists());
}

#[test]
fn simulator_edits_keep_one_object_per_source_and_reset_on_replacement() {
    let dir = tempfile::tempdir().unwrap();
    let out = dir.path();
    let mut sources = vec![out.join("A.swift"), out.join("B.swift"), out.join("Core.a")];
    let prepare = |sources: &[std::path::PathBuf]| {
        let mut args = vec!["-Osize".into(), "-whole-module-optimization".into()];
        args.extend(sources.iter().map(|s| s.display().to_string()));
        super::super::incremental_jobs(out, out, 2..args.len(), &mut args).unwrap();
        assert!(args.iter().any(|a| a == "-Osize"));
        assert!(!args.iter().any(|a| a == "-whole-module-optimization"));
        let map = args.iter().position(|a| a == "-output-file-map").unwrap();
        serde_json::from_slice::<serde_json::Value>(&fs::read(&args[map + 1]).unwrap()).unwrap()
    };
    for source in &sources {
        fs::write(source, "first").unwrap();
    }
    let first = prepare(&sources);
    assert_eq!(first.as_object().unwrap().len(), 3);
    let object = first[sources[0].to_str().unwrap()]["object"]
        .as_str()
        .unwrap();
    fs::write(object, "old").unwrap();
    assert_eq!(prepare(&sources), first);
    assert!(Path::new(object).exists());
    let other = first[sources[1].to_str().unwrap()]["object"]
        .as_str()
        .unwrap();
    fs::write(other, "unchanged").unwrap();
    let original = fs::metadata(&sources[0]).unwrap().modified().unwrap();
    fs::write(&sources[0], "other").unwrap();
    fs::File::open(&sources[0])
        .unwrap()
        .set_modified(original)
        .unwrap();
    prepare(&sources);
    assert!(!Path::new(object).exists());
    assert!(Path::new(other).exists());
    fs::write(object, "second").unwrap();
    fs::write(out.join("Bridge.h"), "#define KEY 45").unwrap();
    prepare(&sources);
    fs::write(object, "second").unwrap();
    let header = out.join("Bridge.h");
    let time = fs::metadata(&header).unwrap().modified().unwrap();
    fs::write(&header, "#define KEY 42").unwrap();
    fs::File::open(&header).unwrap().set_modified(time).unwrap();
    prepare(&sources);
    assert!(!Path::new(object).exists());
    fs::write(object, "second").unwrap();
    sources[0] = out.join("Other.swift");
    fs::write(&sources[0], "other").unwrap();
    assert_ne!(prepare(&sources), first);
    assert!(!Path::new(object).exists());
}

#[cfg(unix)]
#[test]
fn simulator_worktrees_share_identical_inputs_and_link_into_the_active_product() {
    let tmp = tempfile::tempdir().unwrap();
    let root = tmp.path();
    let prepare = |name: &str, value: &str| {
        let out = root.join("build").join(name);
        fs::create_dir_all(&out).unwrap();
        let modules = root.join(name).join("modules/apple");
        fs::create_dir_all(&modules).unwrap();
        let modules = modules.canonicalize().unwrap();
        let host = out.join("Host.swift");
        let app = modules.join("Provider.swift");
        fs::write(&host, "let host = true").unwrap();
        fs::write(&app, value).unwrap();
        let mut args = [host, app, out.join("Hello.app/Hello")]
            .map(|p| p.display().to_string())
            .to_vec();
        fs::write(out.join("Scene.h"), "#pragma once").unwrap();
        let lease =
            super::super::SimulatorJobs::share(root, "dev.exact.test", &modules, &out).unwrap();
        lease.remap(&mut args);
        super::super::incremental_jobs(&lease.dir, &out, 0..2, &mut args).unwrap();
        let map: serde_json::Value =
            serde_json::from_slice(&fs::read(lease.dir.join("swift-jobs/outputs.json")).unwrap())
                .unwrap();
        assert_eq!(fs::read_link(lease.dir.join("product")).unwrap(), out);
        assert_eq!(
            fs::canonicalize(&args[1]).unwrap(),
            modules.join("Provider.swift").canonicalize().unwrap()
        );
        assert_eq!(
            Path::new(&args[2]),
            lease.dir.join("product/Hello.app/Hello")
        );
        [0, 1].map(|i| std::path::PathBuf::from(map[&args[i]]["object"].as_str().unwrap()))
    };
    let objects = prepare("one", "let value = 1");
    for path in &objects {
        fs::write(path, "compiled").unwrap();
    }
    assert_eq!(objects, prepare("one", "let value = 1"));
    assert!(objects.iter().all(|p| p.exists()));
    assert_eq!(objects, prepare("two", "let value = 1"));
    assert!(objects.iter().all(|p| p.exists()));
    assert_eq!(objects, prepare("two", "let value = 2"));
    assert!(objects[0].exists());
    assert!(!objects[1].exists());
    assert!(!objects[0]
        .parent()
        .unwrap()
        .parent()
        .unwrap()
        .join("product")
        .is_symlink());
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs a Swift source location probe"]
fn simulator_provider_retains_file_id_and_line() {
    let tmp = tempfile::tempdir().unwrap();
    let root = tmp.path().canonicalize().unwrap();
    let modules = root.join("modules/apple");
    fs::create_dir_all(&modules).unwrap();
    let source = modules.join("Widget.swift");
    fs::write(&source, "print(#fileID, #line)").unwrap();
    let output = root.join("probe");
    let mut args = vec![
        "swiftc".into(),
        "-module-name".into(),
        "Fixture".into(),
        source.display().to_string(),
        "-o".into(),
        output.display().to_string(),
    ];
    let product = root.join("out");
    fs::create_dir(&product).unwrap();
    fs::write(product.join("Scene.h"), "").unwrap();
    let lease =
        super::super::SimulatorJobs::share(&root, "dev.exact.fixture", &modules, &product).unwrap();
    lease.remap(&mut args);
    crate::run("xcrun", &args).unwrap();
    let actual = crate::run(output.to_str().unwrap(), &[]).unwrap();
    assert_eq!(actual.trim(), "Fixture/Widget.swift 1");
    fs::write(&source, "let value = ?").unwrap();
    let error = super::super::diagnostic(&lease, crate::run("xcrun", &args).unwrap_err());
    assert!(error
        .to_string()
        .contains(&format!("{}:1:", source.display())));
}

#[test]
fn abandoned_simulator_build_preserves_the_previous_icon_catalog_and_executable() {
    use super::super::publication::{Output, ProductNames};

    let dir = tempfile::tempdir().unwrap();
    let out = Output::claim(dir.path()).unwrap();
    let app = dir.path().join("Hello.app");
    std::fs::create_dir(&app).unwrap();
    std::fs::write(app.join("Assets.car"), b"icons").unwrap();
    std::fs::write(app.join("Hello"), b"signed").unwrap();
    let manifest = contract::Manifest::default();
    let (_, staged, executable, stage) =
        ProductNames::prepare(dir.path(), &manifest, false, Some(&out)).unwrap();
    assert!(!staged.join("Assets.car").exists());
    std::fs::write(executable, b"incomplete").unwrap();
    drop(stage);
    assert_eq!(std::fs::read(app.join("Hello")).unwrap(), b"signed");
    assert_eq!(std::fs::read(app.join("Assets.car")).unwrap(), b"icons");
    assert!(!staged.exists());
}
