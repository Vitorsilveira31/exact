//! What the Kotlin host, its build script and an app without native views promise.

use super::compile_module_app;

#[test]
fn kotlin_native_event_wire_ordinals_and_kind_match_scene_schema_p3_p11() {
    let root = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let api_kt = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/nativeviews/ExactNativeApi.kt"),
    )
    .expect("read ExactNativeApi.kt");
    let scene_kt = std::fs::read_to_string(root.join("app/src/main/java/exact/android/Scene.kt"))
        .expect("read Scene.kt");
    assert!(
        scene_kt
            .lines()
            .any(|line| line.trim() == "const val KIND_NATIVE_VIEW = 9"),
        "Scene.kt must keep KIND_NATIVE_VIEW == 9"
    );
    let schema_raw = std::fs::read_to_string(root.join("../../scene/tables/scene.json"))
        .expect("read scene/tables/scene.json");
    let schema: serde_json::Value =
        serde_json::from_str(&schema_raw).expect("parse scene/tables/scene.json");
    let entries = schema["native_events"]
        .as_array()
        .expect("scene.json native_events array");
    let mut ordinals = std::collections::BTreeMap::<String, u64>::new();
    for pair in entries {
        let arr = pair.as_array().expect("native_events [name, id] pair");
        let name = arr[0].as_str().expect("event name").to_owned();
        let id = arr[1].as_u64().expect("event ordinal");
        ordinals.insert(name, id);
    }
    for (kt_const, schema_key) in [
        ("WIRE_ACTIVATE", "activate"),
        ("WIRE_FOCUS", "focus"),
        ("WIRE_BLUR", "blur"),
        ("WIRE_KEY", "key"),
        ("WIRE_HOVER_ENTER", "hover-enter"),
        ("WIRE_HOVER_LEAVE", "hover-leave"),
        ("WIRE_CONTROL_CHANGE", "control-change"),
        ("WIRE_LOAD", "load"),
        ("WIRE_MESSAGE", "message"),
        ("WIRE_SUBMIT", "submit"),
    ] {
        let expected = *ordinals
            .get(schema_key)
            .unwrap_or_else(|| panic!("scene.json missing native_events.{schema_key}"));
        let decl = format!("const val {kt_const} = {expected}");
        assert!(
            api_kt.lines().any(|line| line.trim() == decl),
            "ExactNativeApi.kt missing exact line `{decl}` matching scene/tables/scene.json"
        );
    }
    #[cfg(exact_native)]
    {
        assert_eq!(
            ordinals["activate"],
            exact_scene::NativeEvent::Activate as u64
        );
        assert_eq!(ordinals["focus"], exact_scene::NativeEvent::Focus as u64);
        assert_eq!(ordinals["blur"], exact_scene::NativeEvent::Blur as u64);
        assert_eq!(ordinals["key"], exact_scene::NativeEvent::Key as u64);
        assert_eq!(
            ordinals["hover-enter"],
            exact_scene::NativeEvent::HoverEnter as u64
        );
        assert_eq!(
            ordinals["hover-leave"],
            exact_scene::NativeEvent::HoverLeave as u64
        );
        assert_eq!(
            ordinals["control-change"],
            exact_scene::NativeEvent::ControlChange as u64
        );
        assert_eq!(ordinals["load"], exact_scene::NativeEvent::Load as u64);
        assert_eq!(
            ordinals["message"],
            exact_scene::NativeEvent::Message as u64
        );
        assert_eq!(ordinals["submit"], exact_scene::NativeEvent::Submit as u64);
    }
}

#[cfg(not(all(exact_native, exact_native_views)))]
#[test]
fn seeded_unlinked_native_view_plan_fails_closed_without_exact_native_views_cfg() {
    let manifest = r#"{"name":"MapDemo","app":{"id":"dev.exact.mapdemo","name":"MapDemo"},"modules":["map-box"]}"#;
    let source = r#"component App:
  view:
    column width="100%" height="100%":
      map-box city="sf" width=240 height=160
"#;
    let plan = compile_module_app(manifest, source);
    let err = exact_android::Session::boot(
        &plan,
        1,
        exact_engine_api::Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        exact_engine_api::SafeAreaInsets::default(),
        exact_android::FixedMeasure,
    )
    .err()
    .expect("plan with NativeView must fail closed without --cfg exact_native_views");
    assert!(err.contains("exact_native_views"), "{err}");
}

#[test]
fn plain_plan_does_not_enable_native_views() {
    let plain = contract::compile(
        r#"component App:
  view:
    column width="100%" height="100%":
      text "Hello"
"#,
    )
    .unwrap();
    assert!(!exact_core_link::plan_uses_native_views(&plain));
}

#[test]
fn build_script_uses_positional_args_for_all_optional_kotlin_sources_and_stub_omits_companion() {
    let root = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let build_sh = std::fs::read_to_string(root.join("build.sh")).unwrap();
    let sources = std::fs::read_to_string(root.join("host-sources.sh")).unwrap();
    assert!(
        !build_sh.contains("kt_sources") && !sources.contains("kt_sources"),
        "build.sh must append every optional Kotlin source via `set -- \"$@\"`, never dead $kt_sources"
    );
    for required in [
        "ibex/ExactIbexBoot.kt",
        "links/ExactExternalLink.kt",
        "colours/ExactDynamicPalette.kt",
        "vectors/ExactVectorRenderer.kt",
    ] {
        let needle = format!(
            "set -- \"$@\" \"$root/android/hybrid/app/src/main/java/exact/android/{required}\""
        );
        assert!(
            build_sh.contains(&needle),
            "build.sh missing positional append for {required}"
        );
    }
    // These replace their stubs in place.
    for (flag, source) in [
        ("transforms", "transforms/ExactTransforms.kt"),
        ("gradients", "gradients/ExactGradients.kt"),
        ("backdrop_blur", "backdrop/ExactBackdropBlur.kt"),
    ] {
        let entry = format!("\"$has_{flag}:{source}\"");
        assert!(sources.contains(&entry), "host-sources.sh misses {source}");
    }
    let activity =
        std::fs::read_to_string(root.join("app/src/main/java/exact/android/ExactActivity.kt"))
            .unwrap();
    let (_, acknowledged) = activity.split_once("Native.acknowledgeDelta(").unwrap();
    let (before_the_next_update, _) = acknowledged.split_once("drainOwner(").unwrap();
    assert!(
        before_the_next_update.contains("nativeViewHost?.sendWaitingSizes(cur, rev)"),
        "a size that waited goes to the engine before the next update starts"
    );
    let stub = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/ExactNativeViewHostStub.kt"),
    )
    .unwrap();
    assert!(
        !stub.contains("class ") && !stub.contains("object ") && !stub.contains("= {"),
        "ExactNativeViewHostStub.kt must declare only inline functions (zero stub classes or lambdas) so D8 fallback builds emit zero native-view classes"
    );
}
