use std::fs;

#[test]
#[ignore = "drops files from a private pasteboard on a scrolled target of a release app"]
fn finder_files_on_a_scrolled_target_on_appkit() {
    let app = tempfile::tempdir().unwrap();
    let dir = app.path();
    let reader = dir.join("modules/reader");
    fs::create_dir_all(reader.join("macos")).unwrap();
    fs::write(dir.join("app.contract"), include_str!("file-drop.contract")).unwrap();
    fs::write(
        reader.join("module.contract"),
        "module:\n  requires fs.read\n  async read(path: string) -> string\n",
    )
    .unwrap();
    fs::write(
        reader.join("macos/Reader.swift"),
        r#"import ExactAppModules
import ExactModules

final class ReaderModule: ExactModule {
  func read(context call: CallContext, args: LocalReader_ReadArgs) async throws -> String {
    String(decoding: try await context.readFile(args.path, for: call), as: UTF8.self)
  }
}
"#,
    )
    .unwrap();
    for worker in [false, true] {
        let manifest = serde_json::json!({
            "app": {"name": "ListFileDrop", "id": "org.example.listfiledrop"},
            "packages": ["local/reader"], "grants": ["fs.read app:/tmp"],
            "host": {"macos": {"workerEngine": worker}}
        });
        fs::write(dir.join("app.json"), manifest.to_string()).unwrap();
        let suffix = if worker { "" } else { "-direct" };
        let out = format!("target/macos-filedrop{suffix}");
        crate::exercise_window(
            dir,
            &crate::workspace_root().join(out),
            "ListFileDrop",
            &format!(
                "private let expectsWorker = {worker}\n{}\n{}",
                include_str!("../FileDrag.swift"),
                include_str!("FileDropWindow.swift")
            ),
            false,
        );
    }
}
