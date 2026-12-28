use super::signing::signed_stamp;
use super::*;
use std::os::unix::fs::PermissionsExt;

fn files(root: &Path, dir: &Path, out: &mut Vec<(String, bool, Vec<u8>)>) {
    for entry in fs::read_dir(dir).unwrap() {
        let path = entry.unwrap().path();
        if path.is_dir() {
            files(root, &path, out);
        } else {
            let name = path.strip_prefix(root).unwrap().display().to_string();
            let mode = path.metadata().unwrap().permissions().mode();
            out.push((name, mode & 0o111 != 0, fs::read(&path).unwrap()));
        }
    }
    out.sort();
}

fn build(app: &Path, pack: &Path, out: &Path) -> serde_json::Value {
    let output = signed_stamp(app, pack, out)
        .args(["--profile", "app-drop", "--unsigned"])
        .output()
        .unwrap();
    serde_json::from_slice(&output.stdout).unwrap()
}

#[test]
fn seeded_app_drop_writes_a_reproducible_ipa_without_apple_tools() {
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let dir = TempDir::new().unwrap();
    make_app(app.path());
    fs::create_dir_all(app.path().join("assets/sounds")).unwrap();
    fs::write(app.path().join("assets/sounds/tap.wav"), [0; 4096]).unwrap();
    make_host_pack(pack.path(), SdkTarget::Device);

    let [first, second] = ["first", "second"].map(|out| {
        let report = build(app.path(), pack.path(), &dir.path().join(out));
        assert_eq!(report["verdict"], "pass", "{report}");
        assert_eq!(report["result"]["signed"], false);
        assert_eq!(report["result"]["distributable"], false);
        fs::read(report["result"]["ipa"].as_str().unwrap()).unwrap()
    });
    assert_eq!(first, second);

    let opened = dir.path().join("opened");
    let unzip = Command::new("unzip")
        .arg("-q")
        .arg(dir.path().join("first/Hello.ipa"))
        .arg("-d")
        .arg(&opened)
        .output()
        .unwrap();
    assert!(unzip.status.success(), "{unzip:?}");
    let [mut staged, mut unzipped] = [Vec::new(), Vec::new()];
    let bundle = dir.path().join("first/Hello.app");
    files(&bundle, &bundle, &mut staged);
    let payload = opened.join("Payload/Hello.app");
    files(&payload, &payload, &mut unzipped);
    assert!(staged
        .iter()
        .any(|(name, executable, _)| name == "Hello" && *executable));
    assert!(staged == unzipped);

    #[cfg(target_os = "macos")]
    for args in [
        &["--force", "--sign", "-"][..],
        &["--verify", "--deep", "--strict"],
    ] {
        let signed = Command::new("/usr/bin/codesign")
            .args(args)
            .arg(&payload)
            .output()
            .unwrap();
        assert!(signed.status.success(), "{signed:?}");
    }
}

#[cfg(target_os = "linux")]
#[test]
fn app_drop_on_linux_refuses_only_an_app_that_needs_a_link() {
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    make_app(app.path());
    fs::write(
        app.path().join("app.contract"),
        "routes nav:\n  home \"/\"\n  open \"/open\" ?source: string = \"\"\ncomponent App:\n  view:\n    text \"Hi\"\n",
    )
    .unwrap();
    let path = app.path().join("app.json");
    let mut manifest: serde_json::Value =
        serde_json::from_slice(&fs::read(&path).unwrap()).unwrap();
    manifest["protocol_handlers"] =
        serde_json::json!([{"protocol": "hello", "url": "/open?source=%s"}]);
    fs::write(&path, manifest.to_string()).unwrap();
    make_host_pack(pack.path(), SdkTarget::Device);
    let report = build(app.path(), pack.path(), out.path());
    let finding = &report["findings"][0];
    assert_eq!(finding["id"], "build.host-unavailable", "{report}");
    let message = finding["message"].as_str().unwrap();
    assert!(message.contains("custom URL scheme"), "{message}");
    assert!(fs::read_dir(out.path()).unwrap().next().is_none());
}
