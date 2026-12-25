#![cfg(target_os = "macos")]

use super::*;
use crate::build::native_views::calls;

pub(super) fn rebuild_provider(app: &Path) {
    let dir = app.join("adapter");
    fs::create_dir_all(dir.join("modules/words")).unwrap();
    let swift = |args: &[&str]| {
        let mut flags = strings(&[
            "swiftc",
            "-swift-version",
            "6",
            "-target",
            "arm64-apple-macos14",
        ]);
        flags.extend(strings(args));
        crate::run_swift_in(&dir, &flags, app)
    };
    let library = r#"public struct WordSummary {
  public let id: Int64
  public let spelling = "oak"
  public let reading: String? = nil
  private let note = "private"
}
public func words(_ id: Int64) -> [WordSummary] { [WordSummary(id: id)] }
"#;
    fs::write(dir.join("Lexicon.swift"), library).unwrap();
    swift(&["-emit-library", "-static", "-emit-module", "Lexicon.swift"]).unwrap();
    fs::write(dir.join("app.json"), r#"{"packages":["local/words"]}"#).unwrap();
    fs::write(
        dir.join("modules/words/module.contract"),
        "type WordReply = { id: int, spelling: string, reading: string? }
type LeftResult = { items: WordReply[], tag: string }
module:
  async left(id: int) -> LeftResult
",
    )
    .unwrap();
    let mut schema = local::interface(&dir, "local/words").unwrap();
    let result = schema
        .shapes
        .iter()
        .position(|s| s.name == "LeftResult")
        .unwrap();
    let mut tag = schema.shapes[result].fields.pop().unwrap();
    assert_eq!(tag.name, "tag");
    // The package schema marks an omittable field separately from a nullable value.
    tag.optional = true;
    fs::write(
        dir.join("Adapter.swift"),
        include_str!("../../../tests/native_views/Adapter.swift"),
    )
    .unwrap();
    let inputs = ["-I", ".", "-I", "..", "Bindings.swift", "Adapter.swift"];
    let mut expected = serde_json::json!({"items":[{"id":7,"spelling":"oak","reading":null}]});
    for version in ["original", "extended"] {
        if version == "extended" {
            schema.shapes[result].fields.push(tag.clone());
            expected["tag"] = serde_json::Value::Null;
        }
        let mut bindings = codegen::generate_swift6(&schema, "core", "ExactModules")
            .unwrap()
            .content;
        bindings.push_str("import Foundation\nimport ExactAppModules\n");
        calls::adapter(&schema, "LocalWords", "WordsModule", &mut bindings);
        fs::write(dir.join("Bindings.swift"), bindings).unwrap();
        let mut args = inputs.to_vec();
        args.extend([
            "-L",
            ".",
            "-L",
            "..",
            "-lLexicon",
            "-lExactModules",
            "-lExactAppModules",
            "-o",
            version,
        ]);
        swift(&args).unwrap();
        let output = crate::run_in(&dir, &format!("./{version}"), &[]).unwrap();
        assert_eq!(
            serde_json::from_str::<serde_json::Value>(&output).unwrap(),
            expected
        );
    }

    fs::write(
        dir.join("Lexicon.swift"),
        library.replace("spelling", "headword"),
    )
    .unwrap();
    swift(&["-emit-module", "Lexicon.swift"]).unwrap();
    let mut args = inputs.to_vec();
    args.push("-typecheck");
    let error = swift(&args).unwrap_err().to_string();
    assert!(error.contains("has no member 'spelling'"), "{error}");
}

#[test]
fn a_provider_error_reads_as_places_in_the_app() {
    let cwd = std::env::current_dir().unwrap();
    let app = cwd.join("out/inputs");
    let lock = app.join("modules/Package.resolved");
    let far = app
        .join("modules/dial/ios/Dial.swift")
        .display()
        .to_string();
    let output = format!(
        r#"compile Swift package LocalDial: xcrun swiftc -module-name LocalDial {far} refused (exit status: 1):

{far}:3:9: warning: variable 'x' was never used
{far}:7:14: error: cannot find 'nope' in scope
 5 |
 7 | print("a: error: b", nope)
   |                      `- error: cannot find 'nope' in scope
out/inputs/modules/dial/ios/Dial.swift:9:1: error: missing return
/sdk/UIKit.swiftinterface:4:2: note: 'tint' declared here
{far}:7:14: error: cannot find 'nope' in scope
error: fatalError
"#
    );
    assert_eq!(
        swift_errors(output, &lock),
        "modules/dial/ios/Dial.swift:7:14: error: cannot find 'nope' in scope\n\
         modules/dial/ios/Dial.swift:9:1: error: missing return\n\
         /sdk/UIKit.swiftinterface:4:2: note: 'tint' declared here"
    );
    let crash = "compile Swift package LocalDial: xcrun swiftc refused (signal: 11):\n";
    assert_eq!(swift_errors(crash.into(), &lock), crash);
}
