//! What the development build of the HTTP carrier remembers.
use std::{
    io::Write as _,
    process::{Command, Stdio},
};

#[test]
fn seeded_a_development_carrier_keeps_only_its_latest_records() {
    let carrier = include_str!("../../transport/Carrier.swift");
    for list in ["released", "answers", "deliveries"] {
        assert!(carrier.contains(&format!("{list}.keep(")), "{list}");
    }
    let (_, rest) = carrier.split_once("  extension Array {").unwrap();
    let (list, _) = rest.split_once("#endif").unwrap();
    let program = format!(
        "extension Array {{{list}
var records: [Int] = []
for i in 1...10_000 {{
  records.keep(i)
  precondition(records.count <= 512 && records.last == i)
}}
precondition(records.count >= 256 && records.first! + records.count == 10_001)
"
    );
    let mut swift = Command::new("xcrun")
        .args(["--sdk", "macosx", "swift", "-"])
        .stdin(Stdio::piped())
        .spawn()
        .unwrap();
    let mut input = swift.stdin.take().unwrap();
    input.write_all(program.as_bytes()).unwrap();
    drop(input);
    assert!(swift.wait().unwrap().success());
}
