//! The types a host admits as a reply and as an argument of a request.

use super::run;

const HOSTS: [&str; 6] = ["ios", "macos", "android", "linux", "windows", "web"];

const SOURCE: &str = r#"enum Kind = "saved" | "kept"
source store(id: string) -> Kind:
  url "https://notes.example/store"
  method "POST"
  body json
component App:
  state last = ""
  mutation saved as shape Kind then landed
  action go:
    send saved = store("a")
  action landed:
    last = "saved"
  view:
    column:
      button "Go" press=go
      text last
"#;

#[test]
fn every_host_admits_an_enum_as_a_reply_and_as_an_argument() {
    let resource = |shape: &str, shown: &str| {
        format!(
            r#"enum Kind = "saved" | "kept"
source store(kind: Kind) -> {shape}:
  url "https://notes.example/{{kind}}"
component App:
  state kind: Kind = "kept"
  resource got = store(kind) as shape {shape}
  view:
    text {shown}
"#
        )
    };
    let record = SOURCE
        .replace("source store", "type Reply = { kind: Kind }\nsource store")
        .replace("-> Kind", "-> Reply")
        .replace("shape Kind", "shape Reply");
    let argument = SOURCE
        .replace("id: string", "kind: Kind")
        .replace("state last", "state kind: Kind = \"kept\"\n  state last")
        .replace("store(\"a\")", "store(kind)");
    let parallel = SOURCE
        .replace("shape Kind then", "shape Kind parallel then")
        .replace("action landed:", "action landed(reply: Kind):")
        .replace("last = \"saved\"", "last = reply");
    let start = SOURCE.find("source store").unwrap();
    let end = SOURCE.find("component App").unwrap();
    let undeclared = [&SOURCE[..start], &SOURCE[end..]].concat();
    let code = r#"export function store(id: string): "saved" | "kept" { return "saved"; }"#;
    let manifest = br#"{"app":{"id":"test.replies","name":"Replies"}}"#;
    let mut refused = Vec::new();
    for (name, source) in [
        ("a mutation", SOURCE.to_owned()),
        (
            "a list",
            SOURCE
                .replace("Kind:", "Kind[]:")
                .replace("shape Kind", "shape Kind[]"),
        ),
        ("a record", record),
        ("an argument", argument),
        ("a parallel mutation", parallel),
        ("a resource", resource("Kind", "got")),
        ("a list resource", resource("Kind[]", "`${got.length}`")),
        (
            "an optional resource",
            resource("Kind?", "(got ?? \"none\")"),
        ),
        ("app code", undeclared),
    ] {
        let mut files: Vec<(&str, &[u8])> =
            vec![("app.json", manifest), ("app.contract", source.as_bytes())];
        if name == "app code" {
            files.push(("app.ts", code.as_bytes()));
        }
        for host in HOSTS {
            let (out, _) = run(&format!("exact check {host}"), &files);
            if out.exit_code != 0 {
                refused.push(format!("{name} on {host}: {:?}", out.findings));
            }
        }
    }
    assert!(refused.is_empty(), "{}", refused.join("\n"));
}
