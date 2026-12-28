//! What `hybrid verify` asks of an APK with and without native views.

use super::*;

#[test]
fn seeded_parse_verify_hybrid_args_refuses_conflicting_native_view_flags() {
    let args = |xs: &[&str]| xs.iter().map(OsString::from).collect::<Vec<_>>();
    let err = parse_verify_hybrid_args(
        &args(&["app.apk", "--expect-native-views", "--no-native-views"]),
        "usage",
    )
    .unwrap_err();
    assert!(err.contains("conflicting"), "{err}");
    let err = parse_verify_hybrid_args(
        &args(&["app.apk", "--no-native-views", "--expect-native-views"]),
        "usage",
    )
    .unwrap_err();
    assert!(err.contains("conflicting"), "{err}");
    assert_eq!(
        parse_verify_hybrid_args(&args(&["app.apk", "--expect-native-views"]), "usage")
            .unwrap()
            .expect_native_views,
        Some(true)
    );
}

#[test]
fn seeded_hybrid_verify_enforces_native_view_p9_isolation_and_presence() {
    let so = elf(PAGE);
    let exp = HybridExpectation {
        manifest: None,
        package: "dev.exact.mapapp".into(),
        world: None,
        surfaces: false,
        min_sdk: 29,
        allow_cleartext: false,
    };

    let (_, _, plain_plan_bytes) = compile_app(
        r#"{"name":"Plain","app":{"id":"dev.exact.mapapp","name":"Plain"}}"#,
        "component App:\n  view:\n    text \"Hello\"\n",
    );
    let map_manifest = r#"{"name":"MapApp","app":{"id":"dev.exact.mapapp","name":"MapApp"},"modules":["map-box"]}"#;
    let (map, nv_plan, nv_plan_bytes) = compile_app(
        map_manifest,
        "component App:\n  view:\n    map-box city=\"sf\" width=200 height=120\n",
    );

    // The APK below supplies synthetic provider DEX. A bare tag by itself supplies no Kotlin.
    let err =
        stage_android_native_views(&nv_plan, &map.path().join("app"), &map.path().join("stage"))
            .unwrap_err();
    assert!(err.contains("local/<slug>"), "{err}");

    let mut nv_so_tools = MockTools::plain("dev.exact.mapapp", false);
    nv_so_tools.android_dynamic_symbols = Some(format!(
        "{}0000000000001100 T Java_exact_android_ExactNativeViewHost_nativeCapability\n",
        nv_so_tools.android_symbols
    ));
    nv_so_tools
        .android_symbols
        .push_str("0000000000002000 t exact_android::native_views::encode_native_views_tail\n");

    // Seed 1: Non-native-view APK leaking any native-view class in DEX refused (P9).
    for leaked_desc in [
        "Lexact/android/ExactModule;",
        "Lexact/android/ExactNativeInstance;",
        "Lexact/android/ExactNativeEvents;",
        "Lexact/android/ExactNativeContainer;",
        "Lexact/android/ExactNativeViewHost$NativeBinding;",
        "Lexact/android/app/GeneratedExactModuleEntry;",
    ] {
        let leaked_dex = minimal_dex(leaked_desc);
        let apk = build_zip(
            &[
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                ("classes.dex", &leaked_dex, 0),
                ("assets/app.plan", &plain_plan_bytes, 0),
                ("lib/arm64-v8a/libexact_android.so", &so, 0),
            ],
            true,
        );
        let err = verify_hybrid_with(
            &apk,
            &HybridVerifyOptions::default(),
            &exp,
            &MockTools::plain("dev.exact.mapapp", false),
        )
        .unwrap_err();
        assert!(
            err.contains("zero-native-view isolation"),
            "expected P9 refusal for {leaked_desc}, got: {err}"
        );
    }

    // Seed 2: Non-native-view APK leaking capability export in shipped .so refused even without --unstripped-android.
    let plain_dex = minimal_dex("Lexact/android/ExactActivity;");
    let plain_apk = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &plain_dex, 0),
            ("assets/app.plan", &plain_plan_bytes, 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    let err = verify_hybrid_with(
        &plain_apk,
        &HybridVerifyOptions::default(),
        &exp,
        &nv_so_tools,
    )
    .unwrap_err();
    assert!(err.contains("zero-native-view isolation"), "{err}");

    // Seed 3: Non-native-view APK leaking exact_android::native_views symbols in unstripped .so refused.
    let mut leaked_unstripped_only = MockTools::plain("dev.exact.mapapp", false);
    leaked_unstripped_only
        .android_symbols
        .push_str("0000000000002000 t exact_android::native_views::encode_native_views_tail\n");
    let err = verify_hybrid_with(
        &plain_apk,
        &HybridVerifyOptions {
            unstripped_android: Some("android.so".into()),
            ..Default::default()
        },
        &exp,
        &leaked_unstripped_only,
    )
    .unwrap_err();
    assert!(err.contains("zero-native-view isolation"), "{err}");

    // Seed 4: Corrupt assets/app.plan fails closed (P13).
    let corrupt_plan_apk = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &plain_dex, 0),
            ("assets/app.plan", b"NOT-A-VALID-PLAN", 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    let err = verify_hybrid_with(
        &corrupt_plan_apk,
        &HybridVerifyOptions::default(),
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .unwrap_err();
    assert!(err.contains("assets/app.plan decode failed"), "{err}");

    // Seed 5: Malformed DEX header, unsupported version, trailing bytes, non-descriptor class,
    // missing primary classes.dex, and numbering gap all fail closed (P13).
    let mut bad_header_dex = plain_dex.clone();
    bad_header_dex[0x24..0x28].copy_from_slice(&0x50u32.to_le_bytes());
    let mut bad_version_dex = plain_dex.clone();
    bad_version_dex[4..7].copy_from_slice(b"099");
    let mut v041_legacy_dex = plain_dex.clone();
    v041_legacy_dex[4..7].copy_from_slice(b"041");
    let mut trailing_dex = plain_dex.clone();
    trailing_dex.extend_from_slice(&[0u8; 4]);
    let bad_desc_dex = minimal_dex("NOT_A_DESCRIPTOR");
    for bad_dex in [
        b"NOT-A-DEX".as_slice(),
        &bad_header_dex,
        &bad_version_dex,
        &v041_legacy_dex,
        &trailing_dex,
        &bad_desc_dex,
    ] {
        let apk = build_zip(
            &[
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                ("classes.dex", bad_dex, 0),
                ("assets/app.plan", &plain_plan_bytes, 0),
                ("lib/arm64-v8a/libexact_android.so", &so, 0),
            ],
            true,
        );
        let err = verify_hybrid_with(
            &apk,
            &HybridVerifyOptions::default(),
            &exp,
            &MockTools::plain("dev.exact.mapapp", false),
        )
        .unwrap_err();
        assert!(err.contains("malformed DEX"), "{err}");
    }
    let only_classes2 = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes2.dex", &plain_dex, 0),
            ("assets/app.plan", &plain_plan_bytes, 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    let err = verify_hybrid_with(
        &only_classes2,
        &HybridVerifyOptions::default(),
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .unwrap_err();
    assert!(err.contains("canonical contiguous"), "{err}");

    let gap_dex_apk = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &plain_dex, 0),
            ("classes3.dex", &plain_dex, 0),
            ("assets/app.plan", &plain_plan_bytes, 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    let err = verify_hybrid_with(
        &gap_dex_apk,
        &HybridVerifyOptions::default(),
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .unwrap_err();
    assert!(err.contains("canonical contiguous"), "{err}");

    // Seed 5b: Duplicate class definitions across DEX files are refused (P13).
    let dup_dex_apk = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &plain_dex, 0),
            ("classes2.dex", &plain_dex, 0),
            ("assets/app.plan", &plain_plan_bytes, 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    let err = verify_hybrid_with(
        &dup_dex_apk,
        &HybridVerifyOptions::default(),
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .unwrap_err();
    assert!(err.contains("duplicate DEX class definitions"), "{err}");

    // Seed 6: Omit one required class at a time from an otherwise valid APK.
    let all_nv_descs = [
        ("Lexact/android/SceneOverflowIndex;", "SceneOverflowIndex"),
        ("Lexact/android/ExactNativeViewHost;", "ExactNativeViewHost"),
        ("Lexact/android/ExactModule;", "ExactModule"),
        ("Lexact/android/ExactNativeInstance;", "ExactNativeInstance"),
        ("Lexact/android/ExactNativeEvents;", "ExactNativeEvents"),
        (
            "Lexact/android/ExactNativeContainer;",
            "ExactNativeContainer",
        ),
        ("Lexact/android/ExactModuleEntry;", "ExactModuleEntry"),
        (
            "Lexact/android/app/GeneratedExactModuleEntry;",
            "GeneratedExactModuleEntry",
        ),
    ];
    let nv_apk = |plan: &[u8], omit: Option<&str>| {
        let mut descs = vec!["Lexact/android/ExactActivity;"];
        for (desc, name) in all_nv_descs {
            if Some(name) != omit {
                descs.push(desc);
            }
        }
        build_zip(
            &[
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                ("classes.dex", &multi_class_dex(&descs), 0),
                ("assets/app.plan", plan, 0),
                ("lib/arm64-v8a/libexact_android.so", &so, 0),
            ],
            true,
        )
    };
    let verify =
        |apk: &[u8]| verify_hybrid_with(apk, &HybridVerifyOptions::default(), &exp, &nv_so_tools);
    let (_, _, mixed) = compile_app(
        map_manifest,
        r#"component App:
  view:
    column:
      scroll overflow-x="auto" overflow-y="hidden":
        row:
          for label in ["One", "Two", "Three", "Four"] key=label:
            text label width=240 flex-shrink=0
      map-box city="sf" width=200 height=120
"#,
    );
    verify(&nv_apk(&mixed, None)).unwrap();
    let err = verify(&nv_apk(&mixed, Some("SceneOverflowIndex"))).unwrap_err();
    assert!(err.contains("SceneOverflowIndex"), "{err}");
    for (_, expected_name) in all_nv_descs {
        let err = verify(&nv_apk(&nv_plan_bytes, Some(expected_name))).unwrap_err();
        assert!(
            err.contains(expected_name),
            "omitting {expected_name} must fail closed, got: {err}"
        );
    }

    // Seed 7: Native-view APK whose shipped .so lacks dynamic capability export refused even without --unstripped-android.
    let valid_nv_apk = nv_apk(&nv_plan_bytes, None);
    let err = verify_hybrid_with(
        &valid_nv_apk,
        &HybridVerifyOptions {
            expect_native_views: Some(true),
            ..Default::default()
        },
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .unwrap_err();
    assert!(
        err.contains("Java_exact_android_ExactNativeViewHost_nativeCapability"),
        "{err}"
    );

    // Seed 8: Expectation flag mismatch against assets/app.plan refused (P13).
    let err = verify_hybrid_with(
        &valid_nv_apk,
        &HybridVerifyOptions {
            expect_native_views: Some(false),
            ..Default::default()
        },
        &exp,
        &nv_so_tools,
    )
    .unwrap_err();
    assert!(err.contains("disagrees"), "{err}");

    // Seed 9: DEX MUTF-8 decodes supplementary Unicode surrogate pairs and rejects wrong utf16_size.
    let mut mutf8_dex = vec![0u8; 256];
    mutf8_dex[..8].copy_from_slice(b"dex\n039\0");
    let mutf8_len = mutf8_dex.len() as u32;
    mutf8_dex[0x20..0x24].copy_from_slice(&mutf8_len.to_le_bytes());
    mutf8_dex[0x24..0x28].copy_from_slice(&0x70u32.to_le_bytes());
    mutf8_dex[0x28..0x2c].copy_from_slice(&0x1234_5678u32.to_le_bytes());
    mutf8_dex[0x38..0x3c].copy_from_slice(&1u32.to_le_bytes());
    mutf8_dex[0x3c..0x40].copy_from_slice(&0x70u32.to_le_bytes());
    mutf8_dex[0x40..0x44].copy_from_slice(&1u32.to_le_bytes());
    mutf8_dex[0x44..0x48].copy_from_slice(&0x74u32.to_le_bytes());
    mutf8_dex[0x60..0x64].copy_from_slice(&1u32.to_le_bytes());
    mutf8_dex[0x64..0x68].copy_from_slice(&0x80u32.to_le_bytes());
    mutf8_dex[0x70..0x74].copy_from_slice(&0xa0u32.to_le_bytes());
    mutf8_dex[0x74..0x78].copy_from_slice(&0u32.to_le_bytes());
    // "Lmyapp/V" (8) + U+1F600 as MUTF-8 surrogate pair (2 UTF-16 units, 6 bytes) + ";" (1) = 11 UTF-16 units.
    let mutf8_bytes: &[u8] = &[
        b'L', b'm', b'y', b'a', b'p', b'p', b'/', b'V', 0xED, 0xA0, 0xBD, 0xED, 0xB8, 0x80, b';',
    ];
    mutf8_dex[0xa0] = 11;
    mutf8_dex[0xa1..0xa1 + mutf8_bytes.len()].copy_from_slice(mutf8_bytes);
    mutf8_dex[0xa1 + mutf8_bytes.len()] = 0;
    let mutf8_ok_apk = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &mutf8_dex, 0),
            ("assets/app.plan", &plain_plan_bytes, 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    verify_hybrid_with(
        &mutf8_ok_apk,
        &HybridVerifyOptions::default(),
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .expect("valid MUTF-8 supplementary Unicode DEX class descriptor must pass");

    mutf8_dex[0xa0] = 10; // wrong declared UTF-16 code-unit length
    let mutf8_bad_apk = build_zip(
        &[
            ("AndroidManifest.xml", b"manifest", 0),
            ("resources.arsc", b"res", 0),
            ("classes.dex", &mutf8_dex, 0),
            ("assets/app.plan", &plain_plan_bytes, 0),
            ("lib/arm64-v8a/libexact_android.so", &so, 0),
        ],
        true,
    );
    let err = verify_hybrid_with(
        &mutf8_bad_apk,
        &HybridVerifyOptions::default(),
        &exp,
        &MockTools::plain("dev.exact.mapapp", false),
    )
    .unwrap_err();
    assert!(err.contains("malformed DEX"), "{err}");

    // Seed 10: Plain APK DEX leaking optional OcclusionSyncCache classes (e.g. D8 build) refused (P9).
    for leaked_desc in [
        "Lexact/android/OcclusionSyncCache;",
        "Lexact/android/OcclusionSyncCache$ParentIndex;",
        "Lexact/android/OcclusionSyncCacheKt;",
    ] {
        let leaked_cache_dex = multi_class_dex(&["Lexact/android/ExactActivity;", leaked_desc]);
        let leaked_cache_apk = build_zip(
            &[
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                ("classes.dex", &leaked_cache_dex, 0),
                ("assets/app.plan", &plain_plan_bytes, 0),
                ("lib/arm64-v8a/libexact_android.so", &so, 0),
            ],
            true,
        );
        let err = verify_hybrid_with(
            &leaked_cache_apk,
            &HybridVerifyOptions {
                expect_native_views: Some(false),
                ..Default::default()
            },
            &exp,
            &MockTools::plain("dev.exact.mapapp", false),
        )
        .unwrap_err();
        assert!(
            err.contains("OcclusionSyncCache") && err.contains("P9"),
            "leaked {leaked_desc} must fail closed, got: {err}"
        );
    }

    // Valid native-view APK passes when the plan, DEX and both libraries agree.
    verify_hybrid_with(
        &valid_nv_apk,
        &HybridVerifyOptions {
            expect_native_views: Some(true),
            unstripped_android: Some("android.so".into()),
            ..Default::default()
        },
        &exp,
        &nv_so_tools,
    )
    .expect("valid native-view APK must pass");
}
