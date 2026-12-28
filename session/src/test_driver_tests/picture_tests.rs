use super::*;

/// A source that answers an `Image` takes a packaged picture as its reply (LLP 1162.003 D5).
#[test]
fn a_picture_answers_a_source() {
    let fixture = Path::new(env!("CARGO_MANIFEST_DIR")).join("../web/tests/pictures");
    let read = |name| std::fs::read_to_string(fixture.join(name)).unwrap();
    let app = Dir::fresh().unwrap();
    let picture = "assets/thumb.png";
    std::fs::create_dir(app.0.join("assets")).unwrap();
    std::fs::copy(fixture.join(picture), app.0.join(picture)).unwrap();
    std::fs::write(app.0.join("app.contract"), read("app.contract")).unwrap();
    let run = |steps: &str| {
        std::fs::write(app.0.join("app.test.contract"), steps).unwrap();
        exact_test(&app.0, "app.test.contract")
    };
    let steps = read("app.test.contract");
    let out = run(&steps);
    assert_eq!(out.text, "2 tests, 0 failed", "{:?}", out.findings);

    // A misspelt path fails its line, and not the resource.
    let found = format!(
        "{:?}",
        run(&steps.replace("thumb.png", "thumbs.png")).findings
    );
    assert!(found.contains("assets/thumbs.png: "), "{found}");

    // A PSD has a size, but no browser shows one.
    let psd = b"8BPS\0\x01\0\0\0\0\0\0\0\x03\0\0\0\x10\0\0\0\x10\0\x08\0\x03";
    std::fs::write(app.0.join("assets/thumb.psd"), psd).unwrap();
    let found = format!(
        "{:?}",
        run(&steps.replace("thumb.png", "thumb.psd")).findings
    );
    assert!(
        found.contains("Use a PNG, JPEG, GIF or WebP file"),
        "{found}"
    );
}
