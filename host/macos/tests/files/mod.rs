use super::*;

/// Answers the open panel without a person at the screen.
#[test]
#[ignore = "opens the file panel on an AppKit window"]
fn a_file_input_hands_over_copies_of_the_chosen_files() {
    let ws = workspace_root();
    for (name, worker) in [("Files", true), ("FilesDirect", false)] {
        let app = tempfile::tempdir().unwrap();
        fs::write(
            app.path().join("app.contract"),
            include_str!("files.contract"),
        )
        .unwrap();
        fs::write(
            app.path().join("app.json"),
            serde_json::json!({
                "app": {"name": name, "id": format!("org.example.{}", name.to_lowercase())},
                "host": {"macos": {"workerEngine": worker}}
            })
            .to_string(),
        )
        .unwrap();
        exercise_window(
            app.path(),
            &ws.join(format!("target/macos-{}", name.to_lowercase())),
            name,
            &format!(
                "private let expectsWorker = {worker}\n{}",
                include_str!("FilesWindow.swift")
            ),
            false,
        );
    }
}
