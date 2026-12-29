//! Storage and files that apps of one group share.

use super::*;

#[test]
fn group_storage_needs_the_named_grant_and_the_matching_signature() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let manifest = app.join("app.json");
    let group = "group.org.example.shared";
    let grant = format!("group:{group}/");
    let mut doc = serde_json::json!({"app":{"id":"org.example.sleep","name":"Sleep"},
        "grants":[grant], "host":{"ios":{"appGroups":[group]}}});
    fs::write(&manifest, doc.to_string()).unwrap();
    let run = |args: &[&str]| {
        exact_cli::run(&args.iter().map(|s| s.to_string()).collect::<Vec<_>>(), app)
    };
    let out = run(&["module", "install", "group-storage"]);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    fs::write(
        app.join("app.contract"),
        r#"use writeText from "local/group-storage"

component App:
  resource goal = readGoal() as shape string
  mutation saved as shape bool
  action save:
    send saved = writeText(name="goal", value="405")
  view:
    column:
      text goal
      button "Save" press=save
"#,
    )
    .unwrap();
    fs::write(
        app.join("app.ts"),
        r#"import { readText } from "local/group-storage";
export async function readGoal(): Promise<string> {
  return await readText({name: "goal"});
}
"#,
    )
    .unwrap();
    let check = |host| run(&["check", host]);
    let out = check("ios");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    for host in ["macos", "web", "android", "linux", "windows"] {
        let out = check(host);
        let reason = format!("{:?}", out.findings);
        assert_ne!(out.verdict, Verdict::Pass, "{host}");
        assert!(reason.contains(group), "{host}: {reason}");
    }
    doc = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    let mut mac = doc.clone();
    mac["host"]["macos"] = serde_json::json!({"appGroups":[group]});
    fs::write(&manifest, mac.to_string()).unwrap();
    let out = check("macos");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let build = |extra: &[&str]| {
        let args = [&["build", "macos", "--release", "--plan"][..], extra].concat();
        let out = run(&args);
        assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
        out.result
    };
    let plan = build(&["--unsigned"]);
    assert_eq!(plan["state"], "prepared", "{plan}");
    assert!(plan["entitlements"].as_str().unwrap().contains(
        "<key>com.apple.security.application-groups</key><array><string>group.org.example.shared</string></array>"
    ), "{plan}");
    let blocked = build(&[]);
    assert_eq!(blocked["state"], "blocked");
    assert!(blocked["blockers"]
        .to_string()
        .contains("provisioning profile"));
    let team = "ABC1234567.org.example.shared";
    mac["host"]["macos"]["appGroups"][0] = team.into();
    fs::write(&manifest, mac.to_string()).unwrap();
    let why = format!("{:?}", check("macos").findings);
    assert!(
        why.contains(group) && why.contains("host.macos.appGroups"),
        "{why}"
    );
    for field in ["/host/ios/appGroups/0", "/grants/0"] {
        let mut wrong = doc.clone();
        *wrong.pointer_mut(field).unwrap() = serde_json::json!("group.org.example.other");
        fs::write(&manifest, wrong.to_string()).unwrap();
        let out = check("ios");
        let reason = format!("{:?}", out.findings);
        assert_ne!(out.verdict, Verdict::Pass, "{field}");
        assert!(
            reason.contains(group)
                && reason.contains(if field.starts_with("/host") {
                    "host.ios.appGroups"
                } else {
                    "grants"
                }),
            "{reason}"
        );
    }
    fs::rename(app.join("modules/group-storage"), app.join("original")).unwrap();
    mac.as_object_mut().unwrap().remove("packages");
    mac["grants"][0] = format!("group:{team}/").into();
    fs::write(&manifest, mac.to_string()).unwrap();
    let install = run(&["module", "install", "group-storage"]);
    assert_eq!(install.verdict, Verdict::Pass, "{:?}", install.findings);
    let out = check("macos");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let ios = format!("{:?}", check("ios").findings);
    assert!(ios.contains(team) && ios.contains("require macOS"), "{ios}");
    for flags in [&[][..], &["--unsigned"]] {
        let plan = build(flags);
        assert_eq!(plan["state"], "blocked");
        let why = plan["blockers"].to_string();
        assert!(
            why.contains(team) && why.contains("--sign-identity"),
            "{why}"
        );
    }
    #[cfg(target_os = "macos")]
    let signing_refusal = |args: &[&str], flag: &str| {
        let out = run(args);
        let finding = &out.findings[0];
        assert_eq!(finding.id, "build.signing-unavailable", "{finding:?}");
        let exact_diag::Action::Command { argv } = &finding.fixes[0].action else {
            panic!("{finding:?}");
        };
        assert!(argv.starts_with(&["exact".into(), "build".into(), "macos".into()]));
        assert!(argv.iter().any(|arg| arg == flag), "{argv:?}");
        finding.message.clone()
    };
    #[cfg(target_os = "macos")]
    for args in [["dev", "macos", "--once"], ["build", "macos", "--release"]] {
        assert!(signing_refusal(&args, "--sign-identity").contains(team));
    }
    let plan = build(&["--sign-identity", "Example"]);
    assert_eq!(plan["state"], "prepared", "{plan}");
    assert!(
        plan["entitlements"]
            .as_str()
            .unwrap()
            .contains(&format!("<string>{team}</string>")),
        "{plan}"
    );
    mac = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    mac["host"]["macos"]["appGroups"] = serde_json::json!([team, group]);
    fs::write(&manifest, mac.to_string()).unwrap();
    let blocked = build(&[]);
    assert!(
        blocked["blockers"][0].as_str().unwrap().contains(group),
        "{blocked}"
    );
    #[cfg(target_os = "macos")]
    assert_eq!(
        blocked["blockers"][0],
        signing_refusal(&["build", "macos", "--release"], "--unsigned")
    );
    mac["host"]["macos"]["appGroups"] = serde_json::json!([team, group, "XYZ1234567.other"]);
    fs::write(&manifest, mac.to_string()).unwrap();
    let blocked = build(&["--unsigned"]);
    assert!(blocked.get("steps").is_none(), "{blocked}");
    assert!(
        blocked["blockers"].to_string().contains("one signing team"),
        "{blocked}"
    );
}

#[cfg(target_os = "macos")]
#[test]
fn group_files_replace_whole_values_and_refuse_links() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"grants":["group:group.org.example.shared/"]}"#,
    )
    .unwrap();
    let out = exact_cli::run(
        &["module".into(), "install".into(), "group-storage".into()],
        app,
    );
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let source = app.join("test.swift");
    let mut code = fs::read_to_string(app.join("modules/group-storage/macos/Files.swift")).unwrap();
    code.push_str(
        r#"
let teamGroup = "ABC1234567.shared"
let registered = "group.org.example.shared"
let groups = [teamGroup, registered]
precondition(allowsGroup(teamGroup, "ABC1234567", groups, false))
precondition(!allowsGroup(teamGroup, "XYZ1234567", groups, true))
precondition(!allowsGroup(teamGroup, nil, groups, true))
precondition(!allowsGroup(teamGroup, "ABC1234567", [], true))
precondition(!allowsGroup(registered, "", groups, true))
precondition(!allowsGroup(registered, "ABC1234567", groups, false))
precondition(allowsGroup(registered, "ABC1234567", groups, true))
do {
  _ = try GroupFiles.shared()
  fatalError("An unsigned provider opened an App Group")
} catch {
  precondition(error.localizedDescription.contains("Sign the Mac app"), error.localizedDescription)
}
let root = URL(fileURLWithPath: CommandLine.arguments[1])
let files = try GroupFiles(root)
let a = Data(repeating: 0, count: 65536)
let b = Data(repeating: 255, count: 65537)
try files.write("goal", a)
DispatchQueue.concurrentPerform(iterations: 24) { i in
  try! files.write("goal", i.isMultiple(of: 2) ? a : b)
  let value = try! files.read("goal")
  precondition(value == a || value == b)
}
try files.write("goal", b)
precondition((try? files.readText("goal")) == nil)
try files.write("goal", Data("café".utf8))
precondition((try? files.readText("goal")) == "café")
let dir = root.appendingPathComponent("ExactFiles")
let outside = root.appendingPathComponent("outside")
try a.write(to: outside)
let fm = FileManager.default
try fm.createSymbolicLink(at: dir.appendingPathComponent("link"), withDestinationURL: outside)
try fm.linkItem(at: outside, to: dir.appendingPathComponent("hard"))
for name in ["link", "hard", "..", "", "a/b", "../outside", "/outside", "x\0y", ".hidden", "a\\b"] {
  precondition((try? files.read(name)) == nil)
  precondition((try? files.write(name, b)) == nil)
  precondition((try? files.remove(name)) == nil)
}
precondition((try? files.list()) == ["goal"])
precondition((try? files.remove("goal")) == true)
precondition((try? files.remove("goal")) == false)
try fm.moveItem(at: dir, to: root.appendingPathComponent("moved"))
try fm.createSymbolicLink(at: dir, withDestinationURL: root)
precondition((try? GroupFiles(root)) == nil)
"#,
    );
    fs::write(&source, code).unwrap();
    let result = std::process::Command::new("xcrun")
        .arg("swift")
        .arg(source)
        .arg(app)
        .output()
        .unwrap();
    assert!(
        result.status.success(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}
