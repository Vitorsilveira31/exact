//! What each host can drag from the `files` of a link (LLP 1263.003).
use std::path::Path;

fn refusals(files: &str, host: &str) -> Vec<String> {
    let source = format!(
        r#"enum Kind = Pdf | Photo
component App:
  view:
    column:
      Report()
      Report()
component Report:
  state name = "report.pdf"
  state saved = true
  state kind: Kind = Kind.Pdf
  state rows = ["a.pdf"]
  view:
    link href="/" draggable=true dataTransfer=DataTransfer(
      files={files}, names=["Report.pdf"]):
      text "Report"
"#
    );
    let path = Path::new("app.contract");
    contract::compile(&source).unwrap_or_else(|e| panic!("{files}: {e:?}"));
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source.as_str());
    let checked = session.check_target(path, Some(host), &mut Default::default());
    let errors = checked.err().unwrap_or_default();
    let ours = errors.iter().filter(|e| e.message.contains("drag"));
    ours.map(|e| {
        assert_eq!(e.span.line, 14, "{e:?}");
        e.message.clone()
    })
    .collect()
}

#[test]
fn a_host_names_the_files_that_it_cannot_drag() {
    // The file, and the hosts that drag it.
    for (files, named, hosts) in [
        (r#"["assets/a.JPG"]"#, "", &["ios", "macos", "linux"][..]),
        ("[`assets/${name}`]", "", &["ios", "macos", "linux"]),
        ("[name]", "", &["ios", "macos", "linux"]),
        ("[`app:/${name}`]", "`app:/…`", &["ios", "macos", "linux"]),
        (
            r#"["app:/data/report.pdf"]"#,
            "`app:/data/report.pdf`",
            &["ios", "macos", "linux"],
        ),
        (
            "[`app:/data/${name}`]",
            "`app:/data/…`",
            &["ios", "macos", "linux"],
        ),
        (
            r#"saved ? ["app:/data/a.pdf"] : ["assets/a.png"]"#,
            "`app:/data/a.pdf`",
            &["ios", "macos", "linux"],
        ),
        (
            "rows.map(row => `app:/data/${row}`)",
            "`app:/data/…`",
            &["ios", "macos", "linux"],
        ),
        (
            r#"["app:/data/" + name]"#,
            "`app:/data/…`",
            &["ios", "macos", "linux"],
        ),
        (
            r#"match rows.at(0) { case some(row) => [row], case none => ["app:/data/a.pdf"] }"#,
            "`app:/data/a.pdf`",
            &["ios", "macos", "linux"],
        ),
        (
            r#"match kind { case Pdf => ["app:/data/a.pdf"], case Photo => ["assets/a.png"] }"#,
            "`app:/data/a.pdf`",
            &["ios", "macos", "linux"],
        ),
        (
            r#"["app:/data/a.pdf"].filter(path => path != name)"#,
            "`app:/data/a.pdf`",
            &["ios", "macos", "linux"],
        ),
        (r#"["app:/data/"]"#, "`app:/data/`", &[]),
        (r#"["app:/data/../a.pdf"]"#, "`app:/data/../a.pdf`", &[]),
        (r#"["app:/data/50%.pdf"]"#, "`app:/data/50%.pdf`", &[]),
        ("[`app:/data/../${name}`]", "`app:/data/../…`", &[]),
        (
            r#"["app:/tmp/a.pdf"]"#,
            "`app:/tmp/a.pdf`",
            &["ios", "macos"],
        ),
        (r#"["assets/a.pdf"]"#, "`assets/a.pdf`", &[]),
        (r#"["https://a.test/b.png"]"#, "`https://a.test/b.png`", &[]),
    ] {
        for host in ["ios", "macos", "linux"] {
            let refused = refusals(files, host);
            if hosts.contains(&host) {
                assert!(refused.is_empty(), "{host} {files}: {refused:?}");
                continue;
            }
            let [message] = &refused[..] else {
                panic!("{host} {files}: {refused:?}");
            };
            for part in [&format!("`{host}`"), named, "below `assets/`"] {
                assert!(message.contains(part), "{message}");
            }
        }
        let [message] = &refusals(files, "android")[..] else {
            panic!("android {files}");
        };
        assert!(message.contains("`android` does not start drags"));
    }
}
