use super::*;

/// An exFAT volume, as on a memory stick. It refuses an exclusive rename.
pub(super) struct Stick(tempfile::TempDir);

impl Stick {
    pub(super) fn insert() -> Self {
        let stick = Self(tempfile::tempdir().unwrap());
        let image = stick.0.path().join("stick.dmg");
        hdiutil(&[
            "create",
            "-size",
            "8m",
            "-fs",
            "ExFAT",
            "-volname",
            "Stick",
            image.to_str().unwrap(),
        ]);
        let volume = stick.volume();
        hdiutil(&[
            "attach",
            "-nobrowse",
            "-mountpoint",
            volume.to_str().unwrap(),
            image.to_str().unwrap(),
        ]);
        stick
    }

    pub(super) fn volume(&self) -> PathBuf {
        self.0.path().canonicalize().unwrap().join("volume")
    }
}

impl Drop for Stick {
    fn drop(&mut self) {
        let _ = Command::new("hdiutil")
            .args(["detach", "-force"])
            .arg(self.volume())
            .output();
    }
}

fn hdiutil(args: &[&str]) {
    let out = Command::new("hdiutil").args(args).output().unwrap();
    assert!(out.status.success(), "{args:?}: {out:?}");
}

// A background-only test cannot make the app active or its window key. Confine the real panel
// to a fresh folder and supply the two foreground observations at the AppKit boundary.
pub(super) fn isolated_panel(links: &Path, root: &Path) -> PathBuf {
    let mut source = fs::read_to_string(links).unwrap();
    for (original, fixture) in [
        (
            "NSApp.isActive, window.isVisible, window.isKeyWindow",
            "fixtureActive, window.isVisible, host.isWindowKey",
        ),
        ("let panel = NSSavePanel()", "let panel = fixturePanel()"),
        // AppKit restores the folder of the last run with the identifier.
        (
            "panel.message = \"Choose a new file for this copy.\"",
            "panel.directoryURL = exportFolder",
        ),
    ] {
        assert_eq!(source.matches(original).count(), 1);
        source = source.replace(original, fixture);
    }
    let path = root.join("Links.swift");
    fs::write(&path, source).unwrap();
    path
}

#[test]
#[ignore = "opens native save sheets in isolated direct and worker windows"]
fn export_edited_text_without_replacing_a_file_or_losing_edits() {
    let app = tempfile::tempdir().unwrap();
    fs::write(
        app.path().join("app.contract"),
        r#"component App:
  state draft = ""
  state attempts = 0
  action edit(value: string):
    draft = value
    saveFile("unsolicited", text=value, suggestedName="Unsolicited.txt")
  action save:
    attempts = attempts + 1
    saveFile("export", text=draft, suggestedName="Table.tsv")
    saveFile("duplicate", text="wrong", suggestedName="Duplicate.txt")
  action retry:
    saveFile("export", text=draft, suggestedName="Retry.tsv")
  view:
    column:
      textarea aria-label="Draft" value=draft input=edit testId="draft" width=240 height=80
      button "Save a copy" press=save aria-keyshortcuts="Control+Shift+S" testId="export"
      button "Retry" press=retry testId="retry"
      text `${attempts}` testId="attempts"
      list virtualized=true listStyle="none" width=200 height=100 estimated-item-height=40:
        for i in range(20) key=i:
          row height=40:
            text `Row ${i}`
"#,
    )
    .unwrap();
    let stick = Stick::insert();
    for worker in [false, true] {
        let manifest = serde_json::json!({
            "app":{"id":"org.example.export","name":"TextExport"}, "grants":["fs.write doc:/"],
            "host":{"macos":{"workerEngine":worker}}
        });
        fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
        let out = workspace_root().join(format!("target/macos-text-export-{worker}"));
        let exercise = format!(
            "private let expectsWorker = {worker}\nprivate let stick = {:?}\n{}",
            stick.volume(),
            include_str!("Window.swift")
        );
        exercise_window(app.path(), &out, "TextExport", &exercise, false);
    }
}
