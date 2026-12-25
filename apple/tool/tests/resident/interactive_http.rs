use exact_apple_stamp::{
    classify::Target,
    stamp::{assemble, StampRequest, StampResult, Tools},
    SdkTarget,
};
use exact_apple_tool::{
    build::{dev_host, module_pack, resident},
    interactive::{self, HumanSimulator},
    root, sign,
    simulator::{self, Simulator},
};
use resident::Resident;
use std::io::{BufRead, BufReader, Read, Write};
use std::net::TcpListener;
use std::path::Path;
use std::sync::mpsc::{self, Receiver};
use std::time::Duration;

const APP: &str = r#"type Word = {
  word: string,
}
type Saved = {
  saved: string,
}
api desk:
  url "ORIGIN"
  source ask() -> Word:
    get "/word"
  source save(word: string) -> Saved:
    post "/save"
    body json
component App:
  resource answer = desk.ask() as shape Word
  resource loud = shout(answer.word) when answer.word != "" as shape string
  mutation saved as shape Saved
  task record when loud != "":
    after(1, keep)
  action keep:
    send saved = desk.save(loud)
  view:
    text loud
"#;

const SHOUT: &str = "export const shout = (word: string): string => word.toUpperCase();\n";

/// A function that awaits the module, up to the text it answers.
const METER: &str = "import { read } from \"local/meter\";
export const shout = async (word: string): Promise<string> => `";

/// Write the app and answer its two requests.
fn serve(app: &Path, code: &str) -> Receiver<(String, String)> {
    std::fs::create_dir_all(app).unwrap();
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    std::fs::write(app.join("app.contract"), APP.replace("ORIGIN", &origin)).unwrap();
    std::fs::write(app.join("app.ts"), code).unwrap();
    let manifest = r#"{"app":{"id":"org.example.interactive","name":"Interactive"}}"#;
    std::fs::write(app.join("app.json"), manifest).unwrap();
    let (sent, received) = mpsc::channel();
    std::thread::spawn(move || {
        for stream in listener.incoming() {
            let mut stream = BufReader::new(stream.unwrap());
            let (mut head, mut length) = (String::new(), 0);
            loop {
                let mut line = String::new();
                stream.read_line(&mut line).unwrap();
                if line.trim().is_empty() {
                    break;
                }
                if let Some(value) = line.to_ascii_lowercase().strip_prefix("content-length:") {
                    length = value.trim().parse().unwrap();
                }
                head += &line;
            }
            let mut body = vec![0; length];
            stream.read_exact(&mut body).unwrap();
            let answer = if head.starts_with("GET /word ") {
                r#"{"word":"tea"}"#
            } else {
                r#"{"saved":"yes"}"#
            };
            write!(
                stream.get_mut(),
                "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{answer}",
                answer.len()
            )
            .unwrap();
            let request = head.lines().next().unwrap().to_string();
            if sent
                .send((request, String::from_utf8(body).unwrap()))
                .is_err()
            {
                return;
            }
        }
    });
    received
}

/// Launch the bundle on a simulator of its own. Answer the body of its write.
fn written(bundle: &Path, identifier: &str, received: &Receiver<(String, String)>) -> String {
    let mut device = Simulator::named(&format!("interactive-http-{}", std::process::id())).unwrap();
    let pin = simulator::pin();
    let sim = HumanSimulator {
        udid: device.id.clone(),
        name: "Interactive fixture".into(),
        runtime: pin.runtime.into(),
        state: "Booted".into(),
        device_type: pin.device_type.into(),
    };
    interactive::launch_bundle(&sim, bundle, identifier, "exact3:///")
        .unwrap()
        .expect("interactive launch returned a PID");
    let limit = Duration::from_secs(20);
    let requests = [received.recv_timeout(limit), received.recv_timeout(limit)];
    simulator::simctl(&["terminate", &sim.udid, identifier]).unwrap();
    device.delete().unwrap();
    let [read, write] = requests.map(|request| request.expect("the app sent no request"));
    assert_eq!(read.0, "GET /word HTTP/1.1");
    assert_eq!(write.0, "POST /save HTTP/1.1");
    let body: serde_json::Value = serde_json::from_str(&write.1).unwrap();
    body["word"].as_str().unwrap().into()
}

/// The write carries the read's answer after `app.ts` changes it, so its body shows that
/// the host sent a request, delivered the answer and ran the code without a session's client.
#[test]
#[ignore = "launches the interactive iOS host on a simulator against a local server"]
fn prebuilt_interactive_host_sends_requests_and_runs_app_code() {
    let dir = root().join(format!("target/interactive-http-{}", std::process::id()));
    let app = dir.join("app");
    let received = serve(&app, SHOUT);
    Resident::preflight_interactive("dev-interactive", &app).unwrap();
    let publication = Resident::launch_live("dev-interactive", &dir.join("out"), &app).unwrap();
    let word = written(&publication.bundle, &publication.identifier, &received);
    drop(publication);
    std::fs::remove_dir_all(&dir).unwrap();
    assert_eq!(word, "TEA");
}

/// The body also carries an answer that `app.ts` awaits from the app's own Swift. An edit
/// to `app.ts` changes it without changing the executable.
#[test]
#[ignore = "packs the simulator module SDK and launches an app linked with it"]
fn prebuilt_module_host_sends_requests_and_runs_app_code_beside_swift() {
    let dir = root().join(format!("target/module-http-{}", std::process::id()));
    let (app, pack) = (dir.join("app"), dir.join("pack"));
    let received = serve(&app, &format!("{METER}${{await read()}}`;\n"));
    let manifest =
        r#"{"app":{"id":"org.example.modules","name":"Modules"},"packages":["local/meter"]}"#;
    std::fs::write(app.join("app.json"), manifest).unwrap();
    for (name, text) in exact_module_schema::local::install::starter("meter") {
        let path = app.join("modules/meter").join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    }
    dev_host::pack_dev_sim(&pack, &"a".repeat(40)).unwrap();
    let executable = module_pack::SimulatorLink::default();
    let build = |out: &str| -> StampResult {
        assemble(
            &StampRequest {
                app_dir: &app,
                host_pack_dir: &pack,
                out_dir: &dir.join(out),
                sdk: SdkTarget::Simulator,
                host_target: Target::MacArm64,
                host_env: resident::simulator_environment(),
                expected_commit: None,
                allow_unpinned_host_pack: false,
                bundle_id_override: None,
                version_override: None,
                build_number_override: None,
                part_pin: None,
            },
            |_| {},
            Tools {
                link: Some(&|input| executable.link(input)),
                prepare_signer: Some(&|_| sign::simulator(true)),
                ..Default::default()
            },
        )
        .unwrap()
    };
    let first = build("first");
    std::fs::write(
        app.join("app.ts"),
        format!("{METER}${{word}} ${{await read()}}`;\n"),
    )
    .unwrap();
    let second = build("second");
    let product = &second.product;
    let word = written(&product.bundle, &product.identifier, &received);
    std::fs::remove_dir_all(&dir).unwrap();
    let digest = |built: &StampResult| built.cohort.executable_sha256.clone();
    assert_eq!(digest(&first), digest(&second));
    assert_eq!(word, "tea ready");
}
