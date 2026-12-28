//! Compiled-plan and real `.ibc` bytecode verification tests for `assets/app.ibc`.

use crate::hybrid_verify::{verify_hybrid_with, HybridExpectation, HybridVerifyOptions};
use crate::hybrid_verify_tests::{
    build_zip, compile_android_plan_bytes, minimal_dex, minimal_plan_bytes, MockTools,
};
use crate::tests::elf;
use crate::PAGE;

fn app_source_plan_and_ibc() -> (Vec<u8>, Vec<u8>) {
    let plan = compile_android_plan_bytes(
        "type Greeting = { message: string }\ncomponent App:\n  resource greeting = greet(\"world\") as shape Greeting else empty()\n  view:\n    main:\n      text(greeting.message)\n",
    );
    let ibc = exact_js_ibex_compile::compile_module(
        "app.ts",
        "export function greet(name: string): { message: string } { return { message: `hi ${name}` }; }",
    )
    .expect("compile app.ts to .ibc");
    (plan, ibc.bytes)
}

fn sending_ibc() -> Vec<u8> {
    let source = "import { fetch } from \"exact:http\";\nfunction greet(name) { return { message: String(fetch(name).status) }; }\nexport { greet };";
    let exports = source.rfind("export {").unwrap()..source.len();
    let greet = [("greet".into(), "greet".into())];
    let input = exact_js_ibex_compile::BundleInput::admit(source, exports.clone(), &greet)
        .expect("admit app.ts")
        .with_http();
    exact_js_ibex_compile::compile_bundle("app.bundle.mjs", &input, Some(exports))
        .expect("compile app.ts to .ibc")
        .with_fetch_grants(&["net.fetch https://api.example.com".into()])
        .bytes
}

fn other_plan() -> Vec<u8> {
    compile_android_plan_bytes(
        "component App:\n  resource greeting = other(\"world\") as shape string else empty()\n  view:\n    main:\n      text(greeting)\n",
    )
}

#[test]
fn app_ibc_verified_against_compiled_plan_and_dex_p9_isolation() {
    let so = elf(PAGE);
    let dex_plain = minimal_dex("Lexact/android/ExactActivity;");
    let dex_ibex = minimal_dex("Lexact/android/IbexNative;");
    let exp = HybridExpectation {
        manifest: None,
        package: "com.exact.ibc".into(),
        min_sdk: 29,
        world: None,
        surfaces: false,
        allow_cleartext: false,
    };
    let plain_tools = MockTools::plain("com.exact.ibc", false);
    let standalone_ibex_tools = MockTools::plain("com.exact.ibc", false).with_android_exports(
        "Java_exact_android_Native_sessionCreate T 00001000 00000010\n\
         Java_exact_android_IbexNative_createWithKeptAndIbc T 00001100 00000010\n",
    );
    let core_ibex_tools = MockTools::plain("com.exact.ibc", false).with_android_exports(
        "Java_exact_android_Native_sessionCreate T 00001000 00000010\n\
         Java_exact_android_Native_createInApp T 00001080 00000010\n\
         Java_exact_android_IbexNative_createWithKeptAndIbc T 00001100 00000010\n\
         Java_exact_android_IbexNative_createInAppWithIbc T 00001200 00000010\n",
    );
    let partial_core_ibex_tools = MockTools::plain("com.exact.ibc", false).with_android_exports(
        "Java_exact_android_Native_sessionCreate T 00001000 00000010\n\
         Java_exact_android_Native_createInApp T 00001080 00000010\n\
         Java_exact_android_IbexNative_createWithKeptAndIbc T 00001100 00000010\n",
    );
    let check_with = |apk: &[u8], tools: &MockTools| {
        verify_hybrid_with(apk, &HybridVerifyOptions::default(), &exp, tools)
    };
    let native = minimal_dex("Lexact/android/KeptSecretsNative;");
    let cipher = minimal_dex("Lexact/android/KeptSecretsCipher;");
    let package =
        |plan: &[u8], ibc: Option<(&[u8], u16)>, include_ibex_dex: bool, classes: &[&[u8]]| {
            let mut entries: Vec<(&str, &[u8], u16)> = vec![
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                ("classes.dex", &dex_plain, 0),
                ("assets/app.plan", plan, 0),
                ("lib/arm64-v8a/libexact_android.so", &so, 0),
            ];
            if include_ibex_dex {
                entries.push(("classes2.dex", &dex_ibex, 0));
            }
            if let Some((data, method)) = ibc {
                entries.push(("assets/app.ibc", data, method));
            }
            let extra = ["classes2.dex", "classes3.dex", "classes4.dex"];
            for (&file, class) in extra[usize::from(include_ibex_dex)..].iter().zip(classes) {
                entries.push((file, class, 0));
            }
            build_zip(&entries, true)
        };

    let make = |plan: &[u8], ibc: Option<(&[u8], u16)>, ibex| package(plan, ibc, ibex, &[]);
    let plain_plan = minimal_plan_bytes();
    let (src_plan, valid_ibc) = app_source_plan_and_ibc();

    let rust = minimal_dex("Lexact/android/RustSources;");
    let linked = MockTools::plain("com.exact.ibc", false).with_android_exports(
        "Java_exact_android_Native_sessionCreate T 00001000 00000010\n\
         Java_exact_android_RustSources_createStandalone T 00001100 00000010\n\
         Java_exact_android_RustSources_wake T 00001200 00000010\n",
    );
    let queries = package(&src_plan, None, false, &[&rust]);
    check_with(&queries, &linked).expect("the linked worker answers the app sources");
    let unlinked = make(&src_plan, None, false);
    for (present, missing) in [("createStandalone", "wake"), ("wake", "createStandalone")] {
        let partial = MockTools::plain("com.exact.ibc", false).with_android_exports(&format!(
            "Java_exact_android_Native_sessionCreate T 00001000 00000010\n\
             Java_exact_android_RustSources_{present} T 00001100 00000010\n"
        ));
        for (apk, method) in [(&queries, missing), (&unlinked, present)] {
            let error = check_with(apk, &partial).unwrap_err();
            assert!(error.contains(&format!("RustSources_{method}")), "{error}");
        }
    }
    for (apk, tools) in [
        (queries, &plain_tools),
        (unlinked, &linked),
        (package(plain_plan, None, false, &[&rust]), &linked),
        (
            package(&src_plan, Some((&valid_ibc, 0)), true, &[&rust]),
            &linked,
        ),
    ] {
        assert!(check_with(&apk, tools).unwrap_err().contains("RustSources"));
    }

    // 1. Plain plan without app.ibc, IbexNative DEX, or IbexNative ELF exports passes.
    check_with(&make(plain_plan, None, false), &plain_tools)
        .expect("plain plan without app.ibc must pass");

    // 2. Plain plan with app.ibc fails (P9).
    let err = check_with(
        &make(plain_plan, Some((&valid_ibc, 0)), true),
        &core_ibex_tools,
    )
    .unwrap_err();
    assert!(err.contains("no app sources"), "{err}");

    // 3. Plain plan with leaked IbexNative DEX fails (P9).
    let err = check_with(&make(plain_plan, None, true), &plain_tools).unwrap_err();
    assert!(err.contains("IbexNative"), "{err}");

    // 3b. Plain plan with leaked IbexNative ELF export fails (P9).
    let err = check_with(&make(plain_plan, None, false), &standalone_ibex_tools).unwrap_err();
    assert!(err.contains("leaked JNI export"), "{err}");

    let with_store = |tools: &MockTools| {
        MockTools::plain("com.exact.ibc", false).with_android_exports(&format!(
            "{}Java_exact_android_KeptSecretsNative_install T 00001300 00000010\n",
            tools.android_exports
        ))
    };
    for (apk, tools) in [
        (make(plain_plan, None, false), with_store(&plain_tools)),
        (
            make(&src_plan, Some((&valid_ibc, 0)), true),
            with_store(&core_ibex_tools),
        ),
    ] {
        let err = check_with(&apk, &tools).unwrap_err();
        assert!(err.contains("KeptSecretsNative_install"), "{err}");
    }

    let stub = minimal_dex("Lexact/android/KeptSecretsStubKt;");
    let apk = package(&src_plan, Some((&valid_ibc, 0)), true, &[&stub]);
    assert!(check_with(&apk, &core_ibex_tools)
        .unwrap_err()
        .contains("KeptSecretsStubKt"));

    let source = r#"import { read } from "exact:secrets";
async function greet(name) { return { message: await read("entry") ?? name }; }
export { greet };"#;
    let exports = source.rfind("export {").unwrap()..source.len();
    let greet = [("greet".into(), "greet".into())];
    let input = exact_js_ibex_compile::BundleInput::admit(source, exports.clone(), &greet)
        .unwrap()
        .with_secrets();
    let kept = exact_js_ibex_compile::compile_bundle("app.bundle.mjs", &input, Some(exports))
        .unwrap()
        .with_secret_grants(&["secret.keep entry".into()]);
    for (class, missing) in [
        (&native, "KeptSecretsCipher"),
        (&cipher, "KeptSecretsNative"),
    ] {
        let apk = package(&src_plan, Some((&kept.bytes, 0)), true, &[class]);
        let error = check_with(&apk, &with_store(&core_ibex_tools)).unwrap_err();
        assert!(error.contains(missing), "{error}");
        let apk = package(&src_plan, Some((&valid_ibc, 0)), true, &[class]);
        assert!(check_with(&apk, &core_ibex_tools)
            .unwrap_err()
            .contains("KeptSecrets"));
    }
    let apk = package(&src_plan, Some((&kept.bytes, 0)), true, &[&native, &cipher]);
    check_with(&apk, &with_store(&core_ibex_tools)).unwrap();
    let err = check_with(&apk, &core_ibex_tools).unwrap_err();
    assert!(err.contains("KeptSecretsNative_install"), "{err}");

    // 4. App-source plan passes in BOTH default standalone builds and --core multi-window builds.
    assert!(
        check_with(
            &make(&src_plan, Some((&valid_ibc, 0)), true),
            &standalone_ibex_tools,
        )
        .expect("standalone build with createWithKeptAndIbc must pass")
        .plan
            >= valid_ibc.len() as u64
    );
    assert!(
        check_with(
            &make(&src_plan, Some((&valid_ibc, 0)), true),
            &core_ibex_tools,
        )
        .expect("--core build with both IbexNative exports must pass")
        .plan
            >= valid_ibc.len() as u64
    );

    // An app that imports `exact:http` passes, with the same check of its exports.
    for (plan, passes) in [(&src_plan, true), (&other_plan(), false)] {
        let checked = check_with(
            &make(plan, Some((&sending_ibc(), 0)), true),
            &core_ibex_tools,
        );
        match checked {
            Ok(_) => assert!(passes, "an app without `other` must fail"),
            Err(why) => assert!(!passes && why.contains("`other`"), "{why}"),
        }
    }

    // 4b. Missing standalone export or missing multi-window export in --core build fails closed.
    let err = check_with(&make(&src_plan, Some((&valid_ibc, 0)), true), &plain_tools).unwrap_err();
    assert!(err.contains("missing JNI export"), "{err}");
    let err = check_with(
        &make(&src_plan, Some((&valid_ibc, 0)), true),
        &partial_core_ibex_tools,
    )
    .unwrap_err();
    assert!(
        err.contains("Java_exact_android_IbexNative_createInAppWithIbc"),
        "{err}"
    );

    // 5. App-source plan missing app.ibc fails closed.
    let err = check_with(&make(&src_plan, None, true), &core_ibex_tools).unwrap_err();
    assert!(err.contains("app.ibc is missing"), "{err}");

    // 6. App-source plan with app.ibc but missing IbexNative DEX fails closed.
    let err = check_with(
        &make(&src_plan, Some((&valid_ibc, 0)), false),
        &core_ibex_tools,
    )
    .unwrap_err();
    assert!(err.contains("missing exact.android.IbexNative"), "{err}");

    // 7. Truncated 4-byte IBC0, compressed, empty, and corrupt bytecode fail closed.
    let err = check_with(&make(&src_plan, Some((b"IBC0", 0)), true), &core_ibex_tools).unwrap_err();
    assert!(err.contains("verification failed"), "{err}");
    let err = check_with(
        &make(&src_plan, Some((&valid_ibc, 8)), true),
        &core_ibex_tools,
    )
    .unwrap_err();
    assert!(
        err.contains("app.ibc") && err.contains("uncompressed"),
        "{err}"
    );
    let err = check_with(&make(&src_plan, Some((b"", 0)), true), &core_ibex_tools).unwrap_err();
    assert!(err.contains("app.ibc") && err.contains("empty"), "{err}");
    let err = check_with(&make(&src_plan, Some((b"NOPE", 0)), true), &core_ibex_tools).unwrap_err();
    assert!(err.contains("verification failed"), "{err}");

    // 8. Valid .ibc missing required plan source export fails closed.
    let wrong_ibc = exact_js_ibex_compile::compile_module(
        "app.ts",
        "export function unrelated(): string { return \"nope\"; }",
    )
    .expect("compile mismatched app.ts")
    .bytes;
    let err = check_with(
        &make(&src_plan, Some((&wrong_ibc, 0)), true),
        &core_ibex_tools,
    )
    .unwrap_err();
    assert!(
        err.contains("export parity failed") && err.contains("greet"),
        "{err}"
    );

    // 9. Malformed app.plan fails closed.
    let err = check_with(&make(b"NOT-A-PLAN", None, false), &plain_tools).unwrap_err();
    assert!(err.contains("decode failed"), "{err}");
}
