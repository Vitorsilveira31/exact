use crate::{
    hybrid_verify::{verify_hybrid_with, HybridExpectation, HybridVerifyOptions},
    hybrid_verify_tests::MockTools,
    native_views::{
        check_manifests,
        library::{build_modules, check_libraries, check_stage},
        release_class, stage_android_native_views, Services,
    },
    native_views_tests::multi_class_dex,
    tests::{elf, zip},
    PAGE,
};
use sha2::{Digest, Sha256};
use std::{collections::HashSet, fs, path::Path, process::Command};

#[path = "../../../modules/registry/tests/betapkg_s1/artifact.rs"]
mod artifact;

const LIBRARY: &str = "lib/arm64-v8a/libexact_module_my_notes.so";

/// An app with one module, whose provider is in Rust.
fn app(root: &Path, declaration: &str) -> exact_plan::Plan {
    fs::create_dir_all(root.join("modules/my-notes/rust")).unwrap();
    let config = r#"{"app":{"id":"example.notes","name":"Notes"},"packages":["local/my-notes"],"link":["local/my-notes"]}"#;
    for (path, text) in [
        ("app.json", config),
        (
            "app.contract",
            "component App:\n  view:\n    text \"Notes\"\n",
        ),
        ("modules/my-notes/module.contract", declaration),
        ("modules/my-notes/rust/lib.rs", "pub struct Provider;\n"),
    ] {
        fs::write(root.join(path), text).unwrap();
    }
    contract::compile_path(&root.join("app.contract")).unwrap()
}

/// Builds an app's modules in Rust for the Java VM of this computer.
pub(crate) fn build_for_java(plan: &exact_plan::Plan, app: &Path, dir: &Path) {
    let libraries = dir.join("libraries");
    fs::create_dir(&libraries).unwrap();
    let mut rustc = Command::new("rustc");
    let host = rustc.args(["--print", "host-tuple"]).output().unwrap();
    let host = String::from_utf8(host.stdout).unwrap();
    build_modules(plan, app, &dir.join("cache"), host.trim(), &libraries).unwrap();
    let sanitizes = |call| exact_module_schema::local::sanitizes_clipboard(plan, call);
    if sanitizes(exact_pkg_clipboard::WRITE_HTML) || sanitizes(exact_pkg_clipboard::WRITE_PNG) {
        let library = artifact::reported_artifact(
            Command::new(env!("CARGO"))
                .args(["rustc", "--locked", "--lib", "-p", "exact-pkg-clipboard"])
                .args(["--features", "jni", "--crate-type", "cdylib"])
                .arg("--message-format=json-render-diagnostics"),
            "exact_pkg_clipboard",
            std::env::consts::DLL_EXTENSION,
        )
        .unwrap();
        fs::copy(&library, libraries.join(library.file_name().unwrap())).unwrap();
    }
}

#[test]
fn a_provider_in_rust_is_staged_beside_one_in_kotlin() {
    let dir = tempfile::tempdir().unwrap();
    let app =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/android-runtime/tests/notes");
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    check_manifests(&plan, &app, 29).unwrap();
    let out = dir.path().join("staged");
    stage_android_native_views(&plan, &app, &out).unwrap();

    let read = |name: &str| fs::read_to_string(out.join(name)).unwrap();
    let calls = read("calls.kt");
    for (id, package) in [
        ("clock", "clock"),
        ("feed", "feed"),
        ("my-notes", "my_notes"),
    ] {
        let call = format!("\"local/{id}\" -> exact.local.{package}.invokeExact(");
        assert!(calls.contains(&call), "{calls}");
    }
    assert!(read("provider_clock/Clock.kt").contains("suspend fun now("));
    let class = r#"class RustProvider : exact.android.app.RustModule("my-notes")"#;
    let notes = read("bindings_2.kt");
    assert!(notes.contains(class));
    assert!(!notes.contains("RustStream"), "a module without a stream");
    let feed = read("bindings_1.kt");
    for call in [
        "\"messages\" -> RustStream(2, true)",
        "\"recent\" -> RustStream(2, false)",
        "\"newest\" -> RustStream(1, false)",
        "emit(it, true)",
    ] {
        assert!(feed.contains(call), "{feed}");
    }
    // Kotlin compiles each of these folders, and a source in Rust is not for it.
    let rust = fs::read_dir(out.join("provider_my-notes")).unwrap();
    assert_eq!(rust.count(), 0);
}

/// The declaration holds a capacity that is too large for an `Int`, and no page lets so many wait.
#[test]
fn a_capacity_fits_the_kotlin_that_passes_it() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path().join("app");
    let plan = app(
        &root,
        "module:\n  stream all: string lossless(4294967295)\n",
    );
    let out = dir.path().join("staged");
    stage_android_native_views(&plan, &root, &out).unwrap();
    let kotlin = fs::read_to_string(out.join("bindings_0.kt")).unwrap();
    assert!(kotlin.contains("RustStream(2147483647, true)"), "{kotlin}");
}

#[test]
fn a_declaration_that_rust_cannot_serve_is_refused_before_a_build() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path().join("app");
    let plan = app(
        &root,
        "module:\n  read count() -> number\n  value live: string\n",
    );
    let out = dir.path().join("staged");
    for refusal in [
        check_manifests(&plan, &root, 29).unwrap_err(),
        stage_android_native_views(&plan, &root, &out).unwrap_err(),
    ] {
        let expected =
            "android refuses `value live` of local/my-notes. Declare it as a `latest-value` stream";
        assert!(refusal.contains(expected), "{refusal}");
    }
    assert!(!out.exists());
}

#[test]
fn a_provider_in_rust_and_its_library_are_packaged_together() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path().join("app");
    let plan = app(&root, "module:\n  read count() -> number\n");
    let out = dir.path().join("staged");
    stage_android_native_views(&plan, &root, &out).unwrap();
    let release = fs::read_to_string(out.join("release.kt")).unwrap();
    let release = format!(
        "Lexact/android/app/{};",
        release.split_whitespace().last().unwrap()
    );
    let record = fs::read(out.join("ExactModules.json")).unwrap();
    let (plan, elf) = (plan.encode(), elf(PAGE));

    let expected = HybridExpectation {
        manifest: None,
        package: "example.notes".into(),
        world: None,
        surfaces: false,
        min_sdk: 29,
        allow_cleartext: false,
    };
    // The last exports of the built library, and the library that it needs.
    let tools = |exports: &str, needed: &str| {
        let mut tools = MockTools::plain(&expected.package, false);
        for call in ["take", "complete", "sample"] {
            let name = format!("Java_exact_android_LocalCalls_{call}");
            tools.android_symbols += &format!("0000000000001100 T {name}\n");
        }
        let class = "Java_exact_local_my_1notes_RustProvider";
        let exports = format!("{class}_open {class}_invoke {class}_cancel {class}_{exports}");
        tools.module = [
            format!(" 0x01 (NEEDED) Shared library: [{needed}]\n"),
            exports
                .split(' ')
                .map(|name| format!("{name} T 00001000 00000010\n"))
                .collect(),
        ];
        tools
    };
    let package = |tools: MockTools, class: &str, libraries: &[(&str, u16)], keep: Option<&str>| {
        let keep = keep.map(str::as_bytes);
        let release = keep.map_or(release.clone(), |_| {
            let class = release_class(&record, None, None, None, &Services::new(), keep);
            format!("Lexact/android/app/{class};")
        });
        let dex = multi_class_dex(&[
            &release,
            "Lexact/android/app/GeneratedLocalCalls;",
            "Lexact/android/LocalCalls;",
            class,
        ]);
        let mut entries = vec![
            ("AndroidManifest.xml", &b"manifest"[..], 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &dex, 0),
            ("assets/app.plan", &plan, 0),
            ("assets/ExactModules.json", &record, 0),
            ("lib/arm64-v8a/libexact_android.so", &elf, 0),
        ];
        entries.extend(
            libraries
                .iter()
                .map(|(name, method)| (*name, &elf[..], *method)),
        );
        entries.extend(keep.map(|keep| ("assets/ExactKeep.json", keep, 0)));
        let apk = zip(&entries, true, None);
        verify_hybrid_with(&apk, &HybridVerifyOptions::default(), &expected, &tools)
    };
    let verify = |tools, class: &str, libraries: &[_]| package(tools, class, libraries, None);

    let (class, library) = ("Lexact/local/my_notes/RustProvider;", (LIBRARY, 0));
    let exported = "free cxxbridge1$string$new";
    let sizes = verify(tools(exported, "libz.so"), class, &[library]).unwrap();
    assert_eq!(sizes.android_library, 2 * elf.len() as u64);

    // An approved library of an Android archive lies in the same folder and has a check of its own.
    let render = ("lib/arm64-v8a/librender.so", 0);
    let digest = format!("{:x}", Sha256::digest(&elf));
    let keep = serde_json::json!(["", [], [], { "librender.so": digest }]).to_string();
    let both = |libraries: &[_]| {
        let tools = tools("free", "liblog.so");
        package(tools, class, libraries, Some(&keep))
    };
    let sizes = both(&[library, render]).unwrap();
    assert_eq!(sizes.archive_libraries, elf.len() as u64);
    for (libraries, expected) in [
        (&[library][..], "librender.so is missing"),
        (&[render], "disagrees with the provider in the DEX"),
        (
            &[library, render, ("lib/arm64-v8a/libother.so", 0)],
            "libother.so is not a native library that the app approved",
        ),
    ] {
        let refusal = both(libraries).unwrap_err();
        assert!(refusal.contains(expected), "{refusal}");
    }

    let other = "lib/arm64-v8a/libexact_module_other.so";
    for (exports, needed, class, libraries, expected) in [
        (
            "free",
            "liblog.so",
            class,
            &[][..],
            "disagrees with the provider in the DEX",
        ),
        (
            "free",
            "liblog.so",
            "LOther;",
            &[library],
            "disagrees with the provider in the DEX",
        ),
        (
            "free",
            "liblog.so",
            class,
            &[library, (other, 0)],
            "belongs to no module of the app",
        ),
        (
            "free",
            "liblog.so",
            class,
            &[(LIBRARY, 8)],
            "must be stored uncompressed",
        ),
        (
            "drop",
            "liblog.so",
            class,
            &[library],
            "does not export Java_exact_local_my_1notes_RustProvider_free",
        ),
        ("free", "libssl.so", class, &[library], "needs libssl.so"),
        (
            "free JNI_OnLoad",
            "liblog.so",
            class,
            &[library],
            "exports JNI_OnLoad",
        ),
        (
            "free Java_exact_local_other_RustProvider_open",
            "liblog.so",
            class,
            &[library],
            "exports Java_exact_local_other_RustProvider_open",
        ),
    ] {
        let refusal = verify(tools(exports, needed), class, libraries).unwrap_err();
        assert!(
            refusal.starts_with("lib/arm64-v8a/libexact_module_"),
            "{refusal}"
        );
        assert!(refusal.contains(expected), "{refusal}");
    }
}

#[test]
fn the_libraries_for_play_are_checked_as_in_an_apk() {
    let dir = tempfile::tempdir().unwrap();
    let plan = app(
        &dir.path().join("app"),
        "module:\n  read count() -> number\n",
    );
    let stage = dir.path().join("play");
    let folder = stage.join("lib/arm64-v8a");
    let classes = HashSet::from(["exact.local.my_notes.RustProvider".to_owned()]);
    let check = |needed: &str| {
        check_stage(&stage, &plan, &classes, |entry| {
            assert_eq!(entry, LIBRARY);
            let exports = ["open", "invoke", "cancel", "free"].map(|call| {
                format!("Java_exact_local_my_1notes_RustProvider_{call} T 00001000 00000010\n")
            });
            Ok([
                format!(" 0x01 (NEEDED) Shared library: [{needed}]\n"),
                exports.concat(),
            ])
        })
    };
    let refused = |needed: &str, expected: &str| {
        let refusal = check(needed).unwrap_err();
        assert!(refusal.contains(expected), "{refusal}");
    };

    fs::create_dir_all(&folder).unwrap();
    fs::write(folder.join("libexact_android.so"), "core").unwrap();
    refused("liblog.so", "disagrees with the provider in the DEX");
    fs::write(stage.join(LIBRARY), elf(4096)).unwrap();
    refused("liblog.so", LIBRARY);
    fs::write(stage.join(LIBRARY), elf(PAGE)).unwrap();
    check("libmediandk.so").unwrap();
    refused("libc++_shared.so", "needs libc++_shared.so");
    fs::write(folder.join("libexact_module_other.so"), elf(PAGE)).unwrap();
    refused("liblog.so", "belongs to no module of the app");
}

#[test]
fn a_stream_and_its_functions_are_packaged_together() {
    let class = "exact.local.my_notes.RustProvider";
    let streams = "exact.local.my_notes.RustStream";
    let exports = |stream: &[&str]| {
        let provider = ["open", "invoke", "cancel", "free"].map(|call| ("RustProvider", call));
        let stream = stream.iter().map(|call| ("RustStream", *call));
        let calls = provider.into_iter().chain(stream);
        calls
            .map(|(class, call)| format!("Java_exact_local_my_1notes_{class}_{call} T 1000 10\n"))
            .collect::<String>()
    };
    let check = |classes: &[&str], stream: &[&str]| {
        let classes = classes.iter().map(|name| name.to_string()).collect();
        check_libraries(
            &["local/my-notes"].into(),
            [LIBRARY].into_iter(),
            &classes,
            |_| {
                Ok([
                    " 0x01 (NEEDED) Shared library: [libc.so]\n".into(),
                    exports(stream),
                ])
            },
        )
    };
    let whole = ["open", "next", "close", "free"];
    check(&[class, streams], &whole).unwrap();
    check(&[class], &[]).unwrap();
    let missing = check(&[class, streams], &whole[1..]).unwrap_err();
    assert!(missing.contains("does not export Java_exact_local_my_1notes_RustStream_open"));
    let unused = check(&[class], &whole).unwrap_err();
    assert!(unused.contains("exports Java_exact_local_my_1notes_RustStream_"));
}
