use crate::hybrid_verify::jni;
use crate::hybrid_verify::sounds::{check, CLASS, LIB, METHODS};
use crate::hybrid_verify_tests::MockTools;
use std::collections::HashMap;

#[test]
fn an_apk_has_the_sound_output_exactly_when_the_app_has_a_sound() {
    // A stop alone needs the output too, because the engine hands every sound command to it.
    let app = |command: &str| {
        contract::compile(&format!(
            "component App:\n  action go:\n    {command}\n  view:\n    button \"Go\" press=go\n"
        ))
        .unwrap()
    };
    let (sounds, silent) = (app("stopSounds()"), app("haptic(\"success\")"));
    let names = METHODS.map(|method| format!("Java_exact_android_{CLASS}_{method} T 1000 10\n"));
    let all = MockTools::world("org.exact.pad", false).with_android_exports(&names.concat());
    let some = MockTools::world("org.exact.pad", false).with_android_exports(&names[1..].concat());
    let without = HashMap::new();
    let with = HashMap::from([(LIB, &b"library"[..])]);
    assert!(check(&sounds, &with, &all).is_ok());
    assert!(check(&sounds, &with, &some).is_err());
    assert!(check(&sounds, &without, &all).is_err());
    assert!(check(&silent, &without, &all).is_ok());
    assert!(check(&silent, &with, &all).is_err());

    let classes = |names: &[&str]| {
        let names = names.iter().map(|name| format!("exact.android.{name}"));
        names.collect()
    };
    let exports = "00000100 T Java_exact_android_SoundNative_take\n\
                   00000200 T Java_exact_android_SoundNative_files\n";
    let both = classes(&["SoundNative", "SoundOutput"]);
    assert!(jni::verify(&sounds, false, &both, exports).is_ok());
    assert!(jni::verify(&sounds, false, &both, "").is_err());
    assert!(jni::verify(&sounds, false, &classes(&["SoundNative"]), exports).is_err());
}

#[test]
fn a_declared_sound_must_be_in_the_apk() {
    let mut plan = exact_plan::builder::PlanBuilder::new(0, 0);
    plan.sound("assets/drums/kick.wav", 480, 48_000, 1, "");
    let names = METHODS.map(|method| format!("Java_exact_android_{CLASS}_{method} T 1000 10\n"));
    let tools = MockTools::world("org.exact.pad", false).with_android_exports(&names.concat());
    let mut entries = HashMap::from([(LIB, &b"library"[..])]);
    let error = check(plan.plan(), &entries, &tools).unwrap_err();
    assert_eq!(error, "sound assets/drums/kick.wav is not in the APK");
    entries.insert("assets/app_assets/drums/kick.wav", b"RIFF");
    check(plan.plan(), &entries, &tools).unwrap();
}
