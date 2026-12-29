use super::*;
use serde_json::{json, Value};
use std::fs;
use std::io::{BufRead, BufReader, Write};
use std::net::TcpListener;
use std::process::Command;
use std::time::{Duration, Instant};

#[test]
#[ignore = "builds Mac releases and runs the installed app against a loopback origin"]
fn mac_push() {
    let app = Scratch::new(&[]);
    let dir = &app.0;
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let id = format!("org.example.push{}", std::process::id());
    let config = json!({
        "domain":id, "channel":"direct", "target":"macos-arm64",
        "origin": format!("http://{}/update.json", listener.local_addr().unwrap()),
        "runtime_abi":1, "plan_format":7, "schema_version":1, "targets_seq_floor":1
    });
    fs::write(dir.join("config.json"), config.to_string()).unwrap();
    let manifest = json!({"app":{"id":id, "name":"Reader"},
        "host":{"macos":{"updates":{"expressions":"any"}}}});
    fs::write(dir.join("app.json"), manifest.to_string()).unwrap();
    let edit = |label: &str, value: u32, attribute: &str| {
        fs::write(
            dir.join("app.ts"),
            format!("export function answer(): number {{ return {value}; }}"),
        )
        .unwrap();
        fs::write(
            dir.join("app.contract"),
            format!(
                r#"component App:
  resource reply = answer() as shape number
  view:
    column:
      if current(reply):
        text `{label} ${{reply}}` testId="answer"{attribute}
"#
            ),
        )
        .unwrap();
    };
    let run = |line: &str, pass: bool| {
        let args = line
            .split_whitespace()
            .map(String::from)
            .collect::<Vec<_>>();
        let out = exact_cli::run(&args, dir);
        assert_eq!(
            out.verdict == Verdict::Pass,
            pass,
            "{line}: {:?}",
            out.findings
        );
        if pass {
            let op = exact_cli::operation(out.verb.as_deref().unwrap()).unwrap();
            let errors = validate(&exact_cli::schema::output(op), &json!(out));
            assert!(errors.is_empty(), "{errors:?}");
        }
        out
    };
    run("keys config.json --out private", true);
    fs::copy(dir.join("private/delivery.json"), dir.join("delivery.json")).unwrap();
    edit("Before", 1, "");
    run("build macos --release --out installed", true);
    let bundle = dir.join("installed/Reader.app");
    let resources = bundle.join("Contents/Resources");
    let installed = fs::read(resources.join("delivery.json")).unwrap();
    let mut incomplete: Value = serde_json::from_slice(&installed).unwrap();
    incomplete
        .as_object_mut()
        .unwrap()
        .remove("linked_capabilities");
    fs::write(dir.join("missing.json"), incomplete.to_string()).unwrap();
    let refusal = run("push macos --against missing.json --check", false);
    assert!(
        format!("{:?}", refusal.findings).contains("linked_capabilities"),
        "{refusal:?}"
    );

    edit("After", 2, "");
    let args = "--keys private/release --commit second --sequence 2 --out origin";
    run(
        &format!("push macos --against installed/Reader.app {args}"),
        true,
    );
    let head = dir.join("origin/update.json");
    let published = fs::read(&head).unwrap();
    let update: Value = serde_json::from_slice(&published).unwrap();
    let release: exact_delivery::BundleManifest =
        serde_json::from_str(update["manifest"].as_str().unwrap()).unwrap();
    let mut files =
        std::collections::BTreeMap::from([("/update.json".to_owned(), published.clone())]);
    for name in ["app.ibc", "vectors.bin", "plan.bin"] {
        let blob = release.assets[name];
        let file = format!("blobs/{}", exact_delivery::encode_hex(blob.sha256));
        let bytes = fs::read(dir.join("origin").join(&file)).unwrap();
        exact_delivery::verify_blob(&bytes[..], blob).unwrap();
        files.insert(format!("/{file}"), bytes);
    }
    assert_eq!(
        fs::read(resources.join("delivery.json")).unwrap(),
        installed
    );
    let launch = |name: &str| {
        let mut cmd = Command::new(bundle.join("Contents/MacOS/Reader"));
        cmd.env("HOME", dir)
            .env("CFFIXED_USER_HOME", dir)
            .args([
                "--exact-background",
                "--exact-script",
                "wait-for:answer:10000",
                "--exact-probe",
            ])
            .arg(dir.join(name));
        cmd
    };
    let read = |name: &str| {
        fs::read(dir.join(name))
            .ok()
            .and_then(|b| serde_json::from_slice::<Value>(&b).ok())
    };
    struct Running(std::process::Child);
    impl Drop for Running {
        fn drop(&mut self) {
            let _ = self.0.kill();
            let _ = self.0.wait();
        }
    }
    let mut app = Running(launch("first").spawn().unwrap());
    listener.set_nonblocking(true).unwrap();
    let record = format!("Library/Application Support/{id}/ExactDelivery/record.json");
    let deadline = Instant::now() + Duration::from_secs(30);
    while read("first").is_none() || !read(&record).is_some_and(|v| v["a"]["i"] == 2) {
        assert!(
            app.0.try_wait().unwrap().is_none(),
            "the app exited before staging"
        );
        assert!(
            Instant::now() < deadline,
            "staging timed out: {:?}",
            read(&record)
        );
        if let Ok((mut stream, _)) = listener.accept() {
            stream
                .set_read_timeout(Some(Duration::from_secs(5)))
                .unwrap();
            let mut line = String::new();
            BufReader::new(&stream).read_line(&mut line).unwrap();
            let data = &files[line.split_whitespace().nth(1).unwrap()];
            write!(
                stream,
                "HTTP/1.1 200 OK\r\nContent-Length: {}\r\nConnection: close\r\n\r\n",
                data.len()
            )
            .unwrap();
            stream.write_all(data).unwrap();
        } else {
            std::thread::sleep(Duration::from_millis(50));
        }
    }
    drop(listener);
    drop(app);
    assert!(read("first").unwrap()["texts"]
        .as_array()
        .unwrap()
        .contains(&json!("Before 1")));
    for name in ["second", "third"] {
        assert!(launch(name)
            .arg("--exact-exit-after-probe")
            .status()
            .unwrap()
            .success());
        let probe = read(name).unwrap();
        assert!(
            probe["texts"]
                .as_array()
                .unwrap()
                .contains(&json!("After 2")),
            "{probe}"
        );
    }

    edit("Later", 3, r#" title="Tip""#);
    let refused = run(
        "push --against installed/Reader.app/Contents/Resources/delivery.json \
         --keys private/release --commit third --sequence 3 --out origin",
        false,
    );
    let reason = format!("{:?}", refused.findings);
    assert!(
        reason.contains("tooltips") && reason.contains("ship a new executable"),
        "{reason}"
    );
    assert_eq!(fs::read(head).unwrap(), published);
    assert_eq!(
        fs::read_to_string(dir.join("private/release/sequence")).unwrap(),
        "2"
    );
}
