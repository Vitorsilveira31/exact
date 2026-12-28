//! The guide's document preview on an owned simulator.
#![cfg(target_os = "macos")]

#[path = "../../../host/macos/tests/guides/files.rs"]
mod files;
#[path = "navigation_forms/observer.rs"]
mod observer;

use exact_apple_tool::{build, root, simulator::Simulator, Result};
use std::fs;

#[test]
#[ignore = "builds a UIKit product and opens Quick Look on a fresh simulator"]
fn seeded_a_preview_shows_the_document_and_answers_when_it_closes() -> Result<()> {
    let fixture = tempfile::tempdir().unwrap();
    let app = fixture.path().join("app");
    for guide in ["macos", "ios"] {
        files::write(
            &root().join(format!("docs/site/pages/platforms/{guide}.md")),
            "## Preview a document",
            &app,
        );
    }
    // The third document of the page has no file.
    let documents = app.join("assets/documents");
    fs::create_dir_all(&documents).unwrap();
    for name in ["budget", "minutes"] {
        fs::write(
            documents.join(name).with_extension("txt"),
            "Seen in Quick Look",
        )
        .unwrap();
    }
    let entry = app.join("app.contract");
    let page = fs::read_to_string(&entry).unwrap();
    let alert = "      if failed(opened)";
    assert_eq!(page.matches(alert).count(), 1);
    let answer = "      if opened ?? false:\n        text \"Closed\"\n";
    fs::write(&entry, page.replace(alert, &format!("{answer}{alert}"))).unwrap();

    let provider = app.join("modules/preview/ios/Preview.swift");
    let source = fs::read_to_string(&provider).unwrap();
    let keeps = "document.close(controller)";
    assert_eq!(source.matches(keeps).count(), 1);
    let released = source.replace(keeps, "controller.dismiss(animated: true)");
    let device = Simulator::fresh_named("preview")?;
    for (name, source, answers) in [("guide", &source, "true"), ("released", &released, "false")] {
        fs::write(&provider, source).unwrap();
        let options = build::Options {
            simulator: true,
            development: true,
            reference: false,
        };
        let product = build::build_app_from(options, "preview", &entry)?;
        observer::install(&device.id, &product.bundle)?;
        let out = fixture.path().join(name);
        fs::create_dir(&out).unwrap();
        let test = include_str!("preview/Preview.swift")
            .replace("BUNDLE_ID", &product.identifier)
            .replace("ANSWERS", answers);
        observer::observe(&device.id, &out, &test, "PreviewTests")?;
    }
    Ok(())
}
