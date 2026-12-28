use crate::hybrid_verify::app_manifest;
use crate::hybrid_verify::uniform::{check, CLASS, LIB, METHODS};
use crate::hybrid_verify_tests::MockTools;
use std::collections::HashMap;

#[test]
fn an_apk_has_the_uniform_renderer_exactly_when_the_app_chooses_it() {
    let folder = tempfile::tempdir().unwrap();
    let app = |json: &str| {
        std::fs::write(folder.path().join("app.json"), json).unwrap();
        app_manifest(folder.path()).unwrap()
    };
    let chosen = app(r#"{"app": {"id": "org.exact.pad", "name": "Pad"}, "renderer": "uniform"}"#);
    let plain = app(r#"{"app": {"id": "org.exact.pad", "name": "Pad"}}"#);
    let names = METHODS.map(|method| format!("Java_exact_android_{CLASS}_{method} T 1000 10\n"));
    let all = MockTools::world("org.exact.pad", false).with_android_exports(&names.concat());
    let some = MockTools::world("org.exact.pad", false).with_android_exports(&names[1..].concat());
    let without = HashMap::new();
    let with = HashMap::from([(LIB, &b"library"[..])]);
    assert!(check(Some(&chosen), &with, &all).is_ok());
    assert!(check(Some(&chosen), &with, &some).is_err());
    assert!(check(Some(&chosen), &without, &all).is_err());
    assert!(check(Some(&plain), &with, &all).is_err());
    assert!(check(Some(&plain), &without, &all).is_ok());
}
