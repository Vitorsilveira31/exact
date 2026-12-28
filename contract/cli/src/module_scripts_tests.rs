use super::{check, findings};
use std::path::Path;

/// The line and message of each finding in a module's script.
fn said(file: &str, text: &str) -> Vec<(u32, String)> {
    let found = findings(Path::new(file), text).into_iter();
    found.map(|(_, message, at)| (at.line, message)).collect()
}

const WEB: &str = "modules/ledger/web/index.mjs";

/// `name` is a helper of another function, and the window has a `name` too.
const HIDDEN: &str = "function parse() {
  const name = row => row.name;
  return name;
}
function save(row) {
  return name(row) + event.id;
}
";

#[test]
fn a_global_that_hides_a_name_out_of_scope_is_reported() {
    for file in [WEB, "modules/ledger/apple/engine.js"] {
        let found = said(file, HIDDEN);
        let [(6, event), (6, name)] = &found[..] else {
            panic!("{found:?}");
        };
        assert!(event.contains("`globalThis.event`"), "{event}");
        assert!(
            name.contains("the `name` that line 2 declares is out of scope here"),
            "{name}"
        );
    }
}

#[test]
fn a_script_held_as_text_is_read_too() {
    let string = format!("\nexport const source = {:?};", HIDDEN);
    let found = said(WEB, &string);
    assert_eq!(found.len(), 2, "{found:?}");
    assert_eq!(found[1].0, 2);
    assert!(
        found[1].1.starts_with("in line 6 of the script"),
        "{found:?}"
    );

    let template = format!("\nconst worker = `\n{HIDDEN}`;");
    let found = said(WEB, &template);
    let [(8, _), (8, name)] = &found[..] else {
        panic!("{found:?}");
    };
    assert!(name.contains("line 4 declares"), "{name}");

    // Text is not a script, and one part of a script can use what another part declares.
    let kept = "const a = `name\nevent`; const b = `const f = () => helper;\n${a}`;
const c = `const f = () =>\nhelper();`; console.log(a, b, c);";
    assert_eq!(said(WEB, kept), []);
}

#[test]
fn a_name_that_a_browser_lacks_is_reported_in_web_scripts() {
    let text = "export const read = () => formatt(document.title);";
    let found = said(WEB, text);
    assert_eq!(found.len(), 1, "{found:?}");
    assert!(found[0].1.contains("`formatt`") && found[0].1.contains("ReferenceError"));
    // A native engine's host can define it.
    assert_eq!(said("modules/ledger/apple/engine.js", text), []);
}

#[test]
fn what_a_script_expects_is_not_reported() {
    for text in [
        "import fs from \"node:fs\"; fs.x(anything);",
        "if (typeof gtag === \"function\") gtag(\"event\");",
        "globalThis.cache ??= new Map(); cache.clear();",
        "self.onmessage = ({data}) => postMessage(data, self.name); onmessage(arguments);",
        "const {name, length} = globalThis; console.log(name, length, undefined, NaN);",
        "try { registerProcessor(\"a\", class extends AudioWorkletProcessor {}); } catch (status) { console.log(status); }",
    ] {
        assert_eq!(said(WEB, text), [], "{text}");
    }
    let typed = "interface Row { status: Status } type Status = Missing; export const f = (row: Row & Other) => row.status;";
    assert_eq!(said("modules/ledger/web/index.ts", typed), []);
}

/// The check of the app reaches its modules' scripts, and leaves out libraries and tests.
#[test]
fn an_app_reports_the_file_and_line_as_a_warning() {
    let root = std::env::temp_dir().join(format!("exact-module-scripts-{}", std::process::id()));
    let app = root.join("web");
    let write = |file: &str, text: &str| {
        let path = app.join(file);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    };
    write("modules/ledger/web/index.mjs", HIDDEN);
    write("modules/ledger/web/index.test.mjs", HIDDEN);
    write("modules/ledger/web/library.min.js", HIDDEN);
    write("modules/ledger/apple/engine.js", "save(1);");
    write("modules/ledger/web/node_modules/kit/index.js", HIDDEN);
    assert_eq!(check(&app).len(), 2);

    let entry = app.join("app.contract");
    let source = "component App:\n  view:\n    text \"Hello\"\n";
    write("app.contract", source);
    let report = crate::check_path(&entry);
    std::fs::remove_dir_all(&root).unwrap();
    let found: Vec<_> = report.diagnostics.iter().map(|d| &d.error).collect();
    let [_, name] = found[..] else {
        panic!("{found:?}");
    };
    assert!(report.ok && name.is_warning(), "{found:?}");
    assert_eq!(
        (name.id.as_str(), name.span.line),
        ("module-name-global", 6)
    );
    assert!(name
        .file
        .as_deref()
        .unwrap()
        .ends_with("modules/ledger/web/index.mjs"));
}
