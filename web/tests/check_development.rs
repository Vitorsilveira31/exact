//! `exact check web` gives the refusals of the development page as well as those of a release.
use std::{fs, path::Path};

#[test]
fn the_check_gives_a_refusal_that_only_the_development_page_has() {
    let data = Path::new(env!("CARGO_MANIFEST_DIR")).join("../apps/web-fixture/data");
    let temp = tempfile::tempdir().unwrap();
    for file in ["app.json", "app.ts"] {
        fs::copy(data.join(file), temp.path().join(file)).unwrap();
    }
    let plain = fs::read_to_string(data.join("app.contract")).unwrap();
    // A release turns the media rule into CSS. The development page reads the viewport for it.
    let wide = plain
        .replace(
            "component App:",
            "style Wrap:\n  @media (max-width: 480px):\n    padding=12\n\ncomponent App:",
        )
        .replace("    main:\n", "    main class=Wrap:\n");
    let entry = temp.path().join("app.contract");
    fs::write(&entry, &wide).unwrap();
    assert!(exact_static_web::check_source(&entry, &plain).is_empty());
    let findings = exact_static_web::check_source(&entry, &wide);
    let messages: Vec<_> = findings.iter().map(|f| f.message.as_str()).collect();
    assert!(
        messages.iter().any(|m| m.contains("needs a carrier")),
        "{messages:?}"
    );
}
