use crate::tests::addressed;

#[test]
fn a_module_file_beyond_the_split_policy_is_named() {
    for (path, js, beyond) in [
        ("a.js", "export const twice=n=>n*2", false),
        ("a.js", "const evaluate=1,functional=2,Workers=3", false),
        ("a.js", "new Worker(url)", true),
        ("a.js", "navigator.serviceWorker.register(url)", true),
        ("a.js", "await WebAssembly.instantiate(bytes)", true),
        ("a.js", "new Function('return 1')", true),
        ("a.js", "document.createElement('script')", true),
        ("a.js", "document.createElement('SCRIPT')", true),
        ("a.js", "import x from 'https://cdn.example/x.js'", true),
        ("a.js", "await import(`https://cdn.example/x.js`)", true),
        ("a.js", "await import('//cdn.example/x.js')", true),
        ("a.js", "import x from 'HTTPS://cdn.example/x.js'", true),
        ("a.js", "await fetch('https://api.example/x')", false),
        ("a.js", "import x from './x.js' // the local one", false),
        ("a.wasm", "", true),
    ] {
        let named = |workers| super::beyond_policy(path, js.as_bytes(), workers);
        assert_eq!(named(false), beyond, "{path} {js}");
        // The policy of an app with workers of its own admits them.
        let worker = js.contains("Worker(") || js.contains("serviceWorker");
        assert_eq!(named(true), beyond && !worker, "{path} {js}");
    }
}

#[test]
fn beta_package_keyboard_and_clipboard_bundle_pay_for_use() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    std::fs::create_dir(&app).unwrap();
    let (kb_pkg, clip_pkg) = (
        format!("{}/keyboard", "@exact"),
        format!("{}/clipboard", "@exact"),
    );
    std::fs::write(
        app.join("app.json"),
        format!(
            r#"{{"app":{{"id":"dev.exact.modtest","name":"ModTest"}},"packages":["{kb_pkg}","{clip_pkg}"],"grants":["clipboard.write"]}}"#
        ),
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        format!(
            r#"use dismiss from "{kb_pkg}"
use writeText from "{clip_pkg}"

component App
  state copied = false
  action copy
    writeText(text="hello")
    dismiss()
    copied = true
  view
    column
      button press=copy testId="copy"
        text (copied ? "Copied" : "Copy")
"#
        ),
    )
    .unwrap();
    let out = temp.path().join("out");
    let html = crate::tests::publish(&app, &out);
    let scripts = [
        "exact-modules.*.mjs",
        "exact-pkg/keyboard/*/keyboard.mjs",
        "exact-pkg/clipboard/*/clipboard.mjs",
    ];
    // Pay-for-use: unused calls, packages and auth callback are not emitted.
    assert!(!out.join("exact-pkg/oauth").exists());
    assert!(!out.join(".exact/auth/callback").exists());
    for script in scripts {
        let file = addressed(&out, script).expect(script);
        let url = file.strip_prefix(&out).unwrap().to_str().unwrap();
        let load = format!("import(\"./{url}\")");
        assert!(html.contains(&load), "{load}: {html}");
    }
    let clipboard = std::fs::read_to_string(addressed(&out, scripts[2]).unwrap()).unwrap();
    assert!(clipboard.contains("writeText"));
    for unused in [
        "sanitizeHtml",
        "writeHtml",
        "writeUrl",
        "text/html",
        "blockquote",
        "mailto:",
    ] {
        assert!(!clipboard.contains(unused), "{unused}: {clipboard}");
    }
}

#[test]
fn app_owned_native_view_bundles_modules_web_and_refuses_missing_module() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    std::fs::create_dir_all(app.join("modules/web")).unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"name":"MapApp","app":{"id":"dev.exact.mapapp","name":"MapApp"},"modules":["map-view"]}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("modules/web/index.js"),
        "export const abi = 1;\nexport const roster = { 'map-view': {} };\nexport function create(tag, el, props, emit) { el.textContent = props; return { el }; }\nexport function setProps(h, props) { h.el.textContent = props; }\nexport function destroy(h) { h.el.textContent = ''; }\n",
    )
    .unwrap();
    std::fs::write(
        app.join("modules/web/helper.js"),
        "export const version = 1;\n",
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        r#"component App
  state zoom = 12
  state last = ""
  action onMsg(msg: string)
    last = msg
  action zoomIn
    zoom = zoom + 1
  view
    column
      map-view city="sf" level=zoom message=onMsg width=300 height=200 testId="map"
      button press=zoomIn testId="zoom"
        text "Zoom"
      text last testId="last"
"#,
    )
    .unwrap();
    let out = temp.path().join("site");
    let html = crate::tests::publish(&app, &out);
    let host = addressed(&out, "exact-modules.*.mjs").unwrap();
    let host = std::fs::read_to_string(host).unwrap();
    for helper in [
        "function pinned",
        "function latestValues",
        "function localCall",
        "function convert",
    ] {
        assert!(!host.contains(helper), "legacy view loaded {helper}");
    }
    assert!(host.len() < 13_000, "legacy host: {} bytes", host.len());
    let entry = addressed(&out, "exact-app-modules/*/index.js").unwrap();
    assert!(entry.with_file_name("helper.js").is_file());
    assert!(html.contains("<map-view"), "{html}");
    assert!(html.contains("$modMountView("), "{html}");
    assert!(html.contains("$modUnmountView("), "{html}");
    let url = entry.strip_prefix(&out).unwrap().to_str().unwrap();
    assert!(html.contains(&format!("import(\"./{url}\")")), "{html}");

    // W1 negative control: removing modules/web/index.js causes build refusal for NativeView.
    std::fs::remove_file(app.join("modules/web/index.js")).unwrap();
    let missing = crate::build(&crate::tests::options(
        &app,
        &temp.path().join("site-missing"),
    ));
    assert_ne!(
        missing.exit_code, 0,
        "NativeView without modules/web/index.js must refuse"
    );
}

#[test]
fn passkeys_link_only_the_requested_operations() {
    let apps =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../modules/packages/passkeys/tests");
    for (name, probe) in [
        ("signing", false),
        ("probe", true),
        ("details", false),
        ("support", false),
    ] {
        let out = tempfile::tempdir().unwrap();
        crate::tests::publish(&apps.join(name), out.path());
        let path = addressed(out.path(), "exact-pkg/passkeys/*/passkeys.mjs").unwrap();
        let script = std::fs::read_to_string(path).unwrap();
        assert_eq!(script.contains("getClientCapabilities"), probe);
        assert_eq!(script.contains("ceremony"), name == "signing");
        assert_eq!(script.contains("isSupported"), name == "support");
        assert_eq!(script.contains("NotAllowedError"), name == "signing");
        assert!(!script.contains("immediateGet"));
        assert_eq!(
            script.contains("signalCurrentUserDetails"),
            name == "details"
        );
    }
}
