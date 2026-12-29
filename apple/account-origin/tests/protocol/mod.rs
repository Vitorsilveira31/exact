//! What an app that signs in and has a `live` read tells the engine of a reply's protocol
//! (LLP 1016.004 D8).
use super::{manifest, swiftc, Command};
use std::io::{Read, Write};

const ASK: &str = r#"
import Foundation

let ended = DispatchSemaphore(value: 0)
var answer = (Int32(0), Data(), Data())
let tasks = AccountOriginTasks(
  answered: { _, status, headers, body in answer = (status, headers, body); ended.signal() },
  ceiling: 64)
let session = URLSession(configuration: .ephemeral, delegate: tasks, delegateQueue: nil)
let url = URL(string: CommandLine.arguments[1])!
tasks.admit(1, nil) { session.dataTask(with: url) }!.resume()
precondition(ended.wait(timeout: .now() + 30) == .success, "no answer")
for (name, value) in AccountOriginHeaders.decode(answer.1)!.sorted(by: { $0.0 < $1.0 }) {
  print("\(name)=\(value)")
}
print(answer.0, String(decoding: answer.2, as: UTF8.self))
"#;

#[test]
#[ignore = "compiles the Swift account delegate with swiftc and answers it on a loopback socket"]
fn a_live_app_names_the_protocol_of_each_reply() {
    let dir = tempfile::tempdir().unwrap();
    let main = dir.path().join("main.swift");
    std::fs::write(&main, ASK).unwrap();
    let listener = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    let url = format!("http://{}/", listener.local_addr().unwrap());
    std::thread::spawn(move || {
        for stream in listener.incoming() {
            let mut stream = stream.unwrap();
            let _ = stream.read(&mut [0; 1024]);
            let reply = "HTTP/1.1 200 OK\r\nETag: \"1\"\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
            stream.write_all(reply.as_bytes()).unwrap();
        }
    });
    let host = manifest().join("swift/AccountOriginHost.swift");
    let live = [
        manifest().join("swift/AccountOriginProtocol.swift"),
        manifest().join("../transport/ReplyProtocol.swift"),
    ];
    let plain = "Connection=close\nContent-Length=2\nEtag=\"1\"\n200 ok\n";
    for (name, linked, expected) in [
        ("plain", &live[..0], plain.to_owned()),
        ("live", &live[..], format!(":protocol=http/1.1\n{plain}")),
    ] {
        let program = dir.path().join(name);
        let sources = [&[host.clone(), main.clone()], linked].concat();
        let out = ["-o", program.to_str().unwrap()];
        swiftc(dir.path(), &["swiftc"], &sources, &out);
        let run = Command::new(&program).arg(&url).output().unwrap();
        assert_eq!(String::from_utf8_lossy(&run.stdout), expected, "{name}");
    }
}
