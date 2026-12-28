#![cfg(target_os = "macos")]
//! A sent operation uses the app worker. The carrier must admit each redirect, and
//! headers and a binary body cross URLSession unchanged both ways. An app file goes out in part.
use exact_apple_tool::{build, simulator::Simulator, Result};
use serde_json::{json, Value};
use std::{fs, io::Write, time::Duration};

#[path = "carrier/http_symbols.rs"]
mod http_symbols;

#[allow(dead_code)]
#[path = "carrier/server.rs"]
mod server;

const CONTRACT: &str = r#"component App:
  mutation granted as shape string
  mutation redirected as shape string
  mutation other as shape string
  mutation filed as shape string
  mutation echoed as shape string
  action go:
    send granted = fetchText("granted")
    send redirected = fetchText("redirected")
    send other = fetchText("other")
    send filed = sendFile("clip")
    send echoed = upload("echo")
  task start mount:
    after(100, go)
  view:
    column:
      text match granted { case some(t) => t, case none => "pending" }
      text match redirected { case some(t) => t, case none => "pending" }
      text match other { case some(t) => t, case none => "pending" }
      text match filed { case some(t) => t, case none => "pending" }
      text match echoed { case some(t) => t, case none => "pending" }
"#;

#[test]
#[ignore = "builds an app.ts app and opens it on the iOS simulator"]
fn app_logic_fetches_a_granted_origin_through_url_session() -> Result<()> {
    let mut server = server::Server::new();
    let mut other = server::Server::new();
    let app = tempfile::tempdir().unwrap();
    let source = app.path().join("app.contract");
    fs::write(&source, CONTRACT).unwrap();
    fs::write(
        app.path().join("app.ts"),
        format!(
            r#"export const grants = "net.fetch {origin}\nfs.read app:/tmp";
import {{ fetch }} from "exact:http";
export function fetchText(which: string): string {{
  const origin = which === "other" ? "{other}" : "{origin}";
  try {{ return fetch(origin + "/" + which); }}
  catch (e) {{ return which + "-" + (e as {{reason: string}}).reason; }}
}}
export function sendFile(name: string): string {{
  const exactBodyFrom = {{ path: "app:/tmp/" + name, start: 3, end: 4099 }};
  return fetch("{origin}/" + name, {{ method: "PUT", exactBodyFrom }}).status + " filed";
}}
export function upload(path: string): string {{
  const bytes = Uint8Array.from({{ length: 4098 }}, (_, i) => ((i - 1) * 31) & 255);
  const sent = bytes.subarray(1, 4097);
  const body = new DataView(sent.buffer, sent.byteOffset, sent.byteLength);
  const headers = {{ authorization: "Bearer t", "x-trace": "abc" }};
  const r = fetch("{origin}/" + path, {{ method: "PUT", headers, body }});
  const got = new Uint8Array(r.body);
  const same = got.length === sent.length && got.every((b, i) => b === sent.at(i));
  return `${{r.status}} ${{r.headers["content-type"]}} ${{same}}`;
}}"#,
            origin = server.origin,
            other = other.origin,
        ),
    )
    .unwrap();
    let name = &format!("http-carrier-{}", std::process::id());
    let product = build::build_app_core_from(
        build::Options {
            simulator: true,
            development: false,
            reference: false,
        },
        name,
        &source,
    )?;
    http_symbols::check(&product, true)?;
    let mut device = Simulator::named(name)?;
    let echoed = "201 application/octet-stream true";
    let result = (|| -> Result<_> {
        device.install(&product)?;
        let clip: Vec<u8> = (0..5000u32).map(|i| (i * 7) as u8).collect();
        let container = device.documents(&product)?.join("../tmp");
        fs::write(container.join("clip"), &clip)?;
        let file = &format!("{name}.json");
        let pid = device.start(&product, &["--tree", file, "--main-stall-probe", echoed])?;
        let mut request = server.accept("/granted");
        assert_eq!(server.received[0]["method"], "GET");
        // The delay is the workload for the display-link probe (LLP 1266.000 D2).
        std::thread::sleep(Duration::from_millis(1500));
        server::Server::answer(&mut request, 200, b"fetched");
        let mut redirect = server.accept("/redirected");
        write!(
            redirect,
            "HTTP/1.1 302 Found\r\nLocation: {}/denied\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
            other.origin
        ).unwrap();
        let mut filed = server.accept("/clip");
        let part = &server.received[2]["body"];
        assert!(*part == json!(clip[3..4099]), "the part arrived changed");
        server::Server::answer(&mut filed, 200, b"");
        let mut echo = server.accept("/echo");
        let body: Vec<u8> = serde_json::from_value(server.received[3]["body"].clone()).unwrap();
        let head = "HTTP/1.1 201 Created\r\nContent-Type: application/octet-stream";
        write!(echo, "{head}\r\nContent-Length: {}\r\n\r\n", body.len()).unwrap();
        echo.write_all(&body).unwrap();
        let tree = device.tree(&product, file, pid)?;
        device.stop(pid)?;
        Ok(tree)
    })();
    device.delete()?;
    let tree = result?;
    assert_eq!(tree["sessions"][0]["refusal"], "");
    assert!(tree["pendingFrames"].as_u64().unwrap() >= 2, "{tree}");
    assert!(tree["mainStallMs"].as_f64().unwrap() < 500., "{tree}");
    let nodes = tree["sessions"][0]["nodes"].as_array().unwrap();
    for text in [
        "fetched",
        "redirected-outside_grant",
        "other-outside_grant",
        "200 filed",
        echoed,
    ] {
        assert!(nodes.iter().any(|node| node["text"] == text), "{tree}");
    }
    let put = &server.received[3];
    assert_eq!(put["method"], "PUT");
    for header in [["authorization", "Bearer t"], ["x-trace", "abc"]] {
        assert!(
            put["headers"].as_array().unwrap().contains(&json!(header)),
            "{put}"
        );
    }
    let sent: Vec<u8> = (0..4096u32).map(|i| (i * 31) as u8).collect();
    assert_eq!(put["body"], json!(sent));
    assert!(other.next_within(Duration::ZERO).is_none());
    assert!(server.next_within(Duration::ZERO).is_none());
    Ok(())
}

#[test]
#[ignore = "runs a data actor against a local server on the iOS simulator"]
fn actor_reads_before_eof_and_cancels_a_silent_response() -> Result<()> {
    use server::Server;
    let mut server = Server::new();
    let app = tempfile::tempdir().unwrap();
    let source = app.path().join("app.contract");
    fs::write(
        &source,
        "component App:\n  resource report = run() as shape string\n  view:\n    text report\n",
    )?;
    fs::write(
        app.path().join("app.json"),
        r#"{"app":{"id":"test.exact.reader","name":"Reader"},"dataActor":{"scope":"session-reset","sources":["run"]}}"#,
    )?;
    fs::write(
        app.path().join("app.ts"),
        r#"
import { fetch } from "exact:fetch"
export const grants = "net.fetch ORIGIN"
async function ack(path: string) {
  const response = await fetch("ORIGIN/" + path)
  await response.body.cancel()
}
export async function run(): Promise<string> {
  const first = await fetch("ORIGIN/pieces")
  const decoder = new TextDecoder()
  let text = ""
  let received = 0
  for await (const chunk of first.body) {
    text += decoder.decode(chunk, {stream:true})
    received += chunk.length
    if (received === 2) await ack("first")
  }
  text += decoder.decode()
  const silent = (await fetch("ORIGIN/silent")).body
  const reader = silent.getReader()
  try { silent.getReader(); return "two readers" } catch {}
  if ((await reader.read()).value?.[0] !== 120) return "missing first byte"
  const reading = reader.read()
  await ack("waiting")
  await reader.cancel()
  if (!(await reading).done || !(await reader.read()).done) return "late bytes"
  for await (const chunk of (await fetch("ORIGIN/break")).body) {
    if (chunk.length) break
  }
  try {
    for await (const chunk of (await fetch("ORIGIN/drop")).body) {
      await ack("partial")
    }
    return "unexpected EOF"
  } catch { return first.status + " " + text + " dropped" }
}
"#
        .replace("ORIGIN", &server.origin),
    )?;
    let name = &format!("http-reader-{}", std::process::id());
    let product = build::build_path(
        build::Options {
            simulator: true,
            development: true,
            reference: false,
        },
        name,
        &source,
        true,
    )?;
    let mut device = Simulator::named(name)?;
    device.install(&product)?;
    let expected = "200 A€B dropped";
    let file = &format!("{name}.json");
    let pid = device.start(&product, &["--tree", file, "--main-stall-probe", expected])?;
    let mut start = |path, len, bytes: &[u8]| {
        eprintln!("waiting for {path}");
        let mut socket = server.accept(path);
        write!(socket, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: {len}\r\n\r\n").unwrap();
        socket.write_all(bytes).unwrap();
        socket
    };
    let mut pieces = start("/pieces", 5, b"A\xe2");
    start("/first", 0, b"");
    pieces.write_all(b"\x82\xacB").unwrap();
    let mut silent = start("/silent", 8, b"x");
    start("/waiting", 0, b"");
    Server::aborted(&mut silent);
    Server::aborted(&mut start("/break", 8, b"x"));
    let cut = start("/drop", 8, b"x");
    start("/partial", 0, b"");
    Server::reset(cut);
    let tree = device.tree(&product, file, pid)?;
    device.stop(pid)?;
    device.delete()?;
    let nodes = tree["sessions"][0]["nodes"].as_array().unwrap();
    assert!(nodes.iter().any(|n| n["text"] == expected), "{tree}");
    Ok(())
}
