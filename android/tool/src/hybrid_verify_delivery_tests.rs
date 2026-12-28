use crate::delivery::{apk_id, feature_host};
use crate::delivery_fixture::{app_with, key, now, signed_root, DAY};
use crate::hybrid_verify::delivery::{
    check, content, Apk, APPLICATION, BOOTSTRAP, EMBEDDED, LIB, METHODS, NATIVE, REFUSALS,
    REFUSAL_METHODS,
};
use crate::hybrid_verify::{parse_verify_hybrid_args, verify_hybrid_with};
use crate::hybrid_verify::{HybridExpectation, HybridVerifyOptions};
use crate::hybrid_verify_tests::{build_zip, minimal_dex, minimal_plan_bytes, MockTools};
use crate::verify::Entry;
use crate::Result;
use exact_delivery::{Blob, DeliveryBootstrap, ANDROID_COLLECTION, ANDROID_HOST};
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, HashMap, HashSet};
use std::io::Write;

const PLAN: &[u8] = b"plan";

/// An APK with all that signed updates add, which each test changes in one place.
struct Built {
    app: tempfile::TempDir,
    entries: BTreeMap<String, Vec<u8>>,
    dex: HashSet<String>,
    tools: MockTools,
    cleartext: bool,
    refusals: bool,
    all_features: bool,
}

impl Built {
    fn new() -> Self {
        Self::with_files(&[("app.plan", PLAN), ("app.ibc", b"code")])
    }

    fn with_files(files: &[(&str, &[u8])]) -> Self {
        let app = app_with(&signed_root(&key(), now() - DAY));
        let source = std::fs::read(app.path().join("delivery.json")).unwrap();
        let mut bootstrap: serde_json::Value = serde_json::from_slice(&source).unwrap();
        let blob = |bytes: &[u8]| Blob {
            sha256: Sha256::digest(bytes).into(),
            bytes: bytes.len() as u64,
        };
        let embedded = files
            .iter()
            .map(|&(name, bytes)| (name.to_owned(), blob(bytes)))
            .collect();
        let mut linked = feature_host().plan_files(&embedded);
        linked.insert(ANDROID_HOST.into());
        if embedded.contains_key(ANDROID_COLLECTION.asset) {
            linked.insert(ANDROID_COLLECTION.feature.into());
        }
        bootstrap["linked_capabilities"] = serde_json::json!(linked);
        let mut entries = BTreeMap::from([
            (BOOTSTRAP.to_owned(), bootstrap.to_string().into_bytes()),
            (EMBEDDED.to_owned(), serde_json::to_vec(&embedded).unwrap()),
            (LIB.to_owned(), b"library".to_vec()),
        ]);
        for &(name, bytes) in files {
            entries.insert(format!("assets/{name}"), bytes.to_vec());
        }
        let exports = METHODS.map(|m| format!("Java_exact_android_DeliveryNative_{m} T 0 1\n"));
        let mut tools = MockTools::plain("com.example", false);
        tools = tools.with_android_exports(&exports.concat());
        tools.tree = tools.tree.replace(
            "E: application (line=2)\n",
            &format!(
                "E: application (line=2)\n        A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"{APPLICATION}\"\n"
            ),
        );
        let mut built = Self {
            app,
            entries,
            dex: [NATIVE, APPLICATION].map(str::to_owned).into(),
            tools,
            cleartext: false,
            refusals: false,
            all_features: false,
        };
        built.identify();
        built
    }

    /// Writes the identity of the APK as it is now.
    fn identify(&mut self) {
        let mut bootstrap: DeliveryBootstrap =
            serde_json::from_slice(&self.entries[BOOTSTRAP]).unwrap();
        let files = self.contents().into_iter();
        bootstrap.embedded_bundle_id = Some(apk_id(&bootstrap, files));
        let bootstrap = serde_json::to_vec(&bootstrap).unwrap();
        self.entries.insert(BOOTSTRAP.into(), bootstrap);
    }

    fn contents(&self) -> HashMap<&str, [u8; 32]> {
        let digest = |bytes: &Vec<u8>| Sha256::digest(bytes).into();
        let entries = self.entries.iter();
        entries.map(|(n, bytes)| (&**n, digest(bytes))).collect()
    }

    fn check(&self, expected: bool) -> Result<()> {
        let entries = self.entries.iter().map(|(n, bytes)| (&**n, &**bytes));
        let apk = Apk {
            expected,
            refusals: self.refusals,
            all_features: self.all_features,
            allow_cleartext: self.cleartext,
            entries: &entries.collect(),
            contents: &self.contents(),
            app_dir: Some(self.app.path()),
            dex: &self.dex,
            tree: &self.tools.tree,
        };
        check(&apk, &self.tools)
    }

    fn change(&mut self, name: &str, from: &str, to: &str) {
        let entry = self.entries.get_mut(name).unwrap();
        let text = String::from_utf8(entry.clone()).unwrap();
        assert!(text.contains(from), "{text}");
        *entry = text.replace(from, to).into_bytes();
        self.identify();
    }
}

#[test]
fn an_apk_with_signed_updates_needs_every_part_of_them() {
    Built::new().check(true).unwrap();
    let refused = |change: &dyn Fn(&mut Built), reason: &str| {
        let mut built = Built::new();
        change(&mut built);
        let error = built.check(true).expect_err(reason);
        assert!(error.contains(reason), "expected {reason:?}, got {error}");
    };
    for name in [BOOTSTRAP, EMBEDDED, LIB] {
        refused(&|apk| drop(apk.entries.remove(name)), name);
    }
    for class in [NATIVE, APPLICATION] {
        refused(&|apk| apk.dex.retain(|name| name != class), class);
    }
    refused(
        &|apk| apk.tools.tree = MockTools::plain("com.example", false).tree,
        "must name exact.android.ExactDeliveryApplication",
    );
    refused(
        &|apk| apk.tools.android_exports.push_str("JNI_OnLoad T 0 1\n"),
        "JNI_OnLoad",
    );
    refused(
        &|apk| apk.tools.android_exports = apk.tools.android_exports.replace("_shown", "_other"),
        "expected",
    );
    refused(
        &|apk| {
            apk.tools
                .android_needed
                .push_str("(NEEDED) Shared library: [libc++_shared.so]\n")
        },
        "libc++_shared.so",
    );
}

#[test]
fn an_apk_says_why_it_refused_an_update_only_if_its_plan_reads_it() {
    let exports =
        REFUSAL_METHODS.map(|m| format!("Java_exact_android_DeliveryRefusals_{m} T 0 1\n"));
    // A development build has the parts of every feature.
    for (all_features, reads, class, exported, fits) in [
        (false, false, false, false, true),
        (false, false, false, true, false),
        (false, false, true, false, false),
        (false, false, true, true, false),
        (false, true, false, false, false),
        (false, true, false, true, false),
        (false, true, true, false, false),
        (false, true, true, true, true),
        (true, false, true, true, true),
        (true, false, true, false, false),
        (true, false, false, true, false),
        (true, true, true, true, true),
        (true, true, false, false, false),
    ] {
        let mut built = Built::new();
        built.refusals = reads;
        built.all_features = all_features;
        if class {
            built.dex.insert(REFUSALS.into());
        }
        if exported {
            built.tools.android_exports.push_str(&exports.concat());
        }
        assert_eq!(
            built.check(true).is_ok(),
            fits,
            "{all_features}, {reads}, {class}, {exported}"
        );
    }
}

#[test]
fn the_packaged_lists_describe_the_packaged_plan() {
    let mut plain = Built::new();
    plain.change(
        BOOTSTRAP,
        r#""host.android.v1""#,
        r#""host.android.v1","host.android.v1.collection""#,
    );
    let error = plain.check(true).unwrap_err();
    assert!(
        error.contains("does not match the packaged collection"),
        "{error}"
    );
    for (name, reason) in [("assets/app.plan", EMBEDDED), ("assets/app.ibc", EMBEDDED)] {
        let mut built = Built::new();
        built.entries.insert(name.into(), b"changed".to_vec());
        let error = built.check(true).unwrap_err();
        assert!(error.contains(reason), "{error}");
        built.entries.remove(name);
        assert!(built.check(true).unwrap_err().contains(reason));
    }
    for binding in ["v1.plan:app.ibc#", "v1.plan:"] {
        let mut built = Built::new();
        built.change(BOOTSTRAP, binding, &format!("{binding}0"));
        let error = built.check(true).unwrap_err();
        assert!(error.contains("features of the packaged plan"), "{error}");
    }
    let mut built = Built::new();
    built
        .entries
        .insert(LIB.into(), b"another library".to_vec());
    let error = built.check(true).unwrap_err();
    assert!(
        error.contains("does not identify the packaged APK"),
        "{error}"
    );
}

fn expected_app() -> HybridExpectation {
    HybridExpectation {
        manifest: None,
        package: "com.example".into(),
        world: None,
        surfaces: false,
        min_sdk: 29,
        allow_cleartext: false,
    }
}

#[test]
fn a_signed_apk_binds_the_inflated_collection_and_its_update_library() {
    let folder = tempfile::tempdir().unwrap();
    let path = folder.path().join("app.contract");
    std::fs::write(
        &path,
        include_str!("../../../contract/corpus/origin-collection.contract"),
    )
    .unwrap();
    let app = contract::compile_path_collection_mapped(&path).unwrap();
    let plan = app.plan.plan().encode();
    let mut built = Built::with_files(&[("app.plan", &plan), ("app.collection", &app.envelope)]);
    let library = crate::tests::elf(crate::PAGE);
    for (name, data) in [
        ("AndroidManifest.xml", b"manifest".to_vec()),
        ("resources.arsc", b"res".to_vec()),
        ("lib/arm64-v8a/libexact_android.so", library.clone()),
        (
            "classes.dex",
            minimal_dex("Lexact/android/ExactDeliveryApplication;"),
        ),
        (
            "classes2.dex",
            minimal_dex("Lexact/android/DeliveryNative;"),
        ),
        ("classes3.dex", minimal_dex("Lexact/android/ExactDelivery;")),
        (
            "classes4.dex",
            minimal_dex("Lexact/android/CollectionNative;"),
        ),
        (
            "classes5.dex",
            minimal_dex("Lexact/android/SceneOverflowIndex;"),
        ),
        (
            "classes6.dex",
            minimal_dex("Lexact/android/PlacementNative;"),
        ),
    ] {
        built.entries.insert(name.to_owned(), data);
    }
    for method in [
        "ExactDelivery_bindRelease",
        "CollectionNative_bind",
        "PlacementNative_scale",
        "PlacementNative_answer",
        "PlacementNative_scroll",
    ] {
        built
            .tools
            .android_symbols
            .push_str(&format!("1000 T Java_exact_android_{method}\n"));
    }
    let verify = |built: &mut Built, library: Vec<u8>| {
        built.entries.insert(LIB.to_owned(), library);
        built.identify();
        let entries: Vec<_> = built
            .entries
            .iter()
            .map(|(name, data)| {
                let method = if name == "assets/app.collection" {
                    8
                } else {
                    0
                };
                (name.as_str(), data.as_slice(), method)
            })
            .collect();
        let apk = crate::hybrid_fixture::zip(&entries, true, None);
        let options = HybridVerifyOptions {
            expect_delivery: true,
            ..Default::default()
        };
        verify_hybrid_with(&apk, &options, &expected_app(), &built.tools)
    };
    let mut collection = library.clone();
    collection.extend_from_slice(ANDROID_COLLECTION.feature.as_bytes());
    verify(&mut built, collection.clone()).unwrap();
    let error = verify(&mut built, library).unwrap_err();
    assert!(
        error.contains(LIB) && error.contains("collection"),
        "{error}"
    );

    let mut plain = Built::new();
    plain.entries.insert(LIB.into(), collection);
    plain.identify();
    let error = plain.check(true).unwrap_err();
    assert!(
        error.contains(LIB) && error.contains("collection"),
        "{error}"
    );
}

#[test]
fn compression_does_not_change_what_identifies_an_apk() {
    let text = b"The license text of a bundled library, a library, a library.";
    let mut deflated = flate2::write::DeflateEncoder::new(vec![], flate2::Compression::best());
    deflated.write_all(text).unwrap();
    let deflated = deflated.finish().unwrap();
    assert!(deflated.len() < text.len());
    let mut crc = flate2::Crc::new();
    crc.update(text);
    let mut entry = Entry {
        name: "assets/ExactNotices.txt",
        method: 8,
        crc: crc.sum(),
        uncompressed_len: text.len(),
        data: &deflated,
    };
    assert_eq!(content(&entry), Ok(Sha256::digest(text).into()));
    entry.crc ^= 1;
    assert!(content(&entry).unwrap_err().contains("CRC-32"));
}

#[test]
fn the_packaged_bootstrap_is_the_apps_own() {
    let mut built = Built::new();
    built.change(BOOTSTRAP, "updates.example/app", "updates.example/other");
    let error = built.check(true).unwrap_err();
    assert!(error.contains("is not the app's delivery.json"), "{error}");

    let built = Built::new();
    let path = built.app.path().join("delivery.json");
    let source = std::fs::read(&path).unwrap();
    let mut source: serde_json::Value = serde_json::from_slice(&source).unwrap();
    source["linked_capabilities"] = serde_json::json!(["scanner"]);
    std::fs::write(&path, source.to_string()).unwrap();
    let error = built.check(true).unwrap_err();
    assert!(error.contains("lacks a capability"), "{error}");
}

#[test]
fn a_release_takes_updates_over_https_from_a_signed_root() {
    let mut built = Built::new();
    built.change(
        BOOTSTRAP,
        "https://updates.example",
        "http://127.0.0.1:8787",
    );
    let error = built.check(true).unwrap_err();
    assert!(error.contains("use https"), "{error}");
    built.cleartext = true;
    let app = built.app.path().join("delivery.json");
    let source = std::fs::read_to_string(&app).unwrap();
    let source = source.replace("https://updates.example", "http://127.0.0.1:8787");
    std::fs::write(app, source).unwrap();
    built.check(true).unwrap();

    let mut built = Built::new();
    built.change(BOOTSTRAP, "channel prod", "channel beta");
    let error = built.check(true).unwrap_err();
    assert!(error.contains(BOOTSTRAP), "{error}");
}

#[test]
fn an_apk_without_delivery_json_holds_nothing_of_updates() {
    let mut built = Built::new();
    assert!(built.check(false).unwrap_err().contains("P9"));
    built.dex.clear();
    assert!(built.check(false).unwrap_err().contains(APPLICATION));
    built.tools = MockTools::plain("com.example", false);
    built.check(false).unwrap();

    let library = crate::tests::elf(crate::PAGE);
    let expected = expected_app();
    for name in [BOOTSTRAP, EMBEDDED, LIB] {
        let apk = build_zip(
            &[
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                ("classes.dex", &minimal_dex("Lcom/example/App;"), 0),
                ("assets/app.plan", minimal_plan_bytes(), 0),
                ("lib/arm64-v8a/libexact_android.so", &library, 0),
                (name, &library, 0),
            ],
            true,
        );
        let options = HybridVerifyOptions::default();
        let error = verify_hybrid_with(&apk, &options, &expected, &built.tools).unwrap_err();
        assert!(error.contains(name) && error.contains("P9"), "{error}");
    }
    let args = ["app.apk", "--expect-delivery"].map(Into::into);
    assert!(parse_verify_hybrid_args(&args, "").unwrap().expect_delivery);
}
