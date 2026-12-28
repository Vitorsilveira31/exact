use crate::hybrid_verify::{verify_hybrid_with, HybridExpectation, HybridVerifyOptions};
use crate::hybrid_verify_tests::{minimal_dex, minimal_plan_bytes, MockTools};
use sha2::Digest;

#[test]
fn seeded_an_apk_holds_exactly_the_assets_of_its_libraries() {
    let expected = HybridExpectation {
        manifest: None,
        package: "com.exact.hello".into(),
        world: None,
        surfaces: false,
        min_sdk: 29,
        allow_cleartext: false,
    };
    let page = "assets/sign.html";
    let files = serde_json::json!({ page: format!("{:x}", sha2::Sha256::digest(b"page")) });
    let keep = serde_json::to_vec(&serde_json::json!(["digest", [], [], files])).unwrap();
    let verify = |assets: &[(&str, &[u8], u16)]| {
        let dex = minimal_dex("Lexact/android/ExactActivity;");
        let library = crate::tests::elf(crate::PAGE);
        let mut entries: Vec<(&str, &[u8], u16)> = vec![
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &dex, 0),
            ("assets/app.plan", minimal_plan_bytes(), 0),
            ("assets/ExactKeep.json", &keep, 0),
            ("lib/arm64-v8a/libexact_android.so", &library, 0),
        ];
        entries.extend_from_slice(assets);
        verify_hybrid_with(
            &crate::tests::zip(&entries, true, None),
            &HybridVerifyOptions::default(),
            &expected,
            &MockTools::plain("com.exact.hello", false),
        )
        .unwrap_err()
    };
    // The files are right, compressed or not. This APK only lacks the modules that brought them.
    for method in [0, 8] {
        let error = verify(&[(page, b"page", method)]);
        assert!(
            error.contains("ExactKeep.json without Android providers"),
            "{error}"
        );
    }
    assert!(verify(&[]).contains("assets/sign.html is missing"));
    for (name, data) in [(page, b"other"), ("assets/other", b"other")] {
        let error = verify(&[(name, data, 0)]);
        assert!(
            error.contains(&format!("unexpected hybrid APK entry {name}")),
            "{error}"
        );
    }
}
