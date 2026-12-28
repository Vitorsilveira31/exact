#[cfg(unix)]
#[test]
fn only_a_development_host_has_features_that_the_plan_does_not_use() {
    let build = super::BUILD;
    let (_, take) = build.split_once("app_ibc=$has_ibc").unwrap();
    let (take, _) = take
        .split_once(". \"$root/android/hybrid/sounds.sh\"")
        .unwrap();
    let probe = format!(
        r#"set -eu
all_features=$1 profile=$2 tier=$3 root=$4 installed=0 drawn= export_kit=
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
app_dir='app with spaces'
plan_answers() {{
    for arg do
        case "$arg" in
            --tier2-text) echo "$tier" ;;
            --*) printf '0 ' ;;
        esac
    done
}}
. "$root/android/hybrid/plan-features.sh"
app_ibc=$has_ibc{take}
set | sed -n 's/^\(has_[a-z_0-9]*\)=.*1.*/\1/p'"#
    );
    let taken = |all: &str, profile: &str, tier2: &str| {
        let root = concat!(env!("CARGO_MANIFEST_DIR"), "/../..");
        let output = std::process::Command::new("/bin/sh")
            .args(["-c", &probe, "sh", all, profile, tier2, root])
            .output()
            .unwrap();
        assert!(
            output.status.success() && output.stderr.is_empty(),
            "{output:?}"
        );
        String::from_utf8(output.stdout).unwrap()
    };
    let every = taken("1", "host-dev", "0");
    let has = |feature: &str| every.lines().any(|line| line == feature);
    for feature in ["has_haptics", "has_ibc", "has_keyboard", "has_transforms"] {
        assert!(has(feature), "{feature} is missing: {every}");
    }
    // These change the manifest, which the plan alone decides.
    assert!(!has("has_share") && !has("has_background_playback"));
    assert_eq!(taken("0", "host-dev", "0"), "");
    assert_eq!(taken("1", "release", "0"), "");
    assert_eq!(taken("1", "host-dev", "1"), "has_tier2\n");
}

#[cfg(unix)]
#[test]
fn apk_builds_one_library_per_abi_and_shares_the_dex() {
    let script = super::BUILD;
    let selection = include_str!("../../abis.sh");
    let icons = include_str!("../../icons.sh");
    let refusal = script
        .split_once("if [ \"$abis\" != arm64-v8a ]")
        .unwrap()
        .1
        .split_once("\nfi")
        .unwrap()
        .0;
    let builds = &script
        [script.find("common_flags=$rustflags").unwrap()..script.find("echo \"[3/6]").unwrap()];
    let package = include_str!("../../package-apk.sh");
    let package = &package[package.find("    cp dex/classes").unwrap()
        ..package
            .find("\n)\n\nhost_tool exact-android-tool check-hybrid-entries")
            .unwrap()];
    let probe = format!(
        r#"set -eu
exec 3>/dev/null
app_dir=$PWD root=$PWD installed=0 export_kit= play_input= all_features=0
profile=host-dev rust_queries=0 android_lock= links= jni_map_file= cargo_feature_flags= rustflags=
ndk=ndk ndk_host=host api_level=29 ar_bin=ar nv_stage=modules drawn= has_uniform=0 storage=$PWD compiled=compiled
require_ndk() {{ :; }}
run_locked_cdylib_build() {{
    case "$*" in
        *"--target aarch64-linux-android "*) test "$CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER" = ndk/toolchains/llvm/prebuilt/host/bin/aarch64-linux-android29-clang ;;
        *"--target armv7-linux-androideabi "*) test "$CARGO_TARGET_ARMV7_LINUX_ANDROIDEABI_LINKER" = ndk/toolchains/llvm/prebuilt/host/bin/armv7a-linux-androideabi29-clang ;;
        *) exit 1 ;;
    esac
    echo "$rust_target" > "$2"
}}
strip_library() {{ cp "$stage/unstripped/libexact_android.so" "$stage/lib/$abi/"; }}
delivery_library() {{ :; }}
sound_library() {{ :; }}
widget_library() {{ :; }}
build() (
    stage=$PWD/$1
    mkdir -p "$stage/unstripped" "$stage/dex"
    touch "$stage/features" "$stage/dex/classes.dex"
    {selection}
    host_tool() {{ test "$2" != record-icons || exit 1; }}
    {icons}
    if [ "$1" = device ]; then record_published_icons; fi
    {builds}
    cd "$stage"
    {package}
    unzip -Z1 unsigned.apk
)
mkdir -p "$nv_stage/src/jni"
if (abis=armeabi-v7a; if [ "$abis" != arm64-v8a ]{refusal}
fi) 2>error; then exit 1; fi
grep -qF host.android.abis error
grep -qF -- "--abis arm64-v8a" error
app_abis=arm64-v8a
test "$(build plain)" = "classes.dex
lib/arm64-v8a/libexact_android.so"
app_abis=armeabi-v7a,arm64-v8a
test "$(build both | sort)" = "classes.dex
lib/arm64-v8a/libexact_android.so
lib/armeabi-v7a/libexact_android.so"
test -f both/unstripped/armeabi-v7a/libexact_android.so
test "$(cat both/lib/armeabi-v7a/libexact_android.so)" = armv7-linux-androideabi
adb() {{ echo armeabi-v7a,armeabi; }}
all_features=1
test "$(build device)" = "classes.dex
lib/armeabi-v7a/libexact_android.so"
"#
    );
    let tmp = tempfile::tempdir().unwrap();
    assert!(std::process::Command::new("sh")
        .args(["-c", &probe])
        .env_remove("ANDROID_HOME")
        .env_remove("ANDROID_SDK_ROOT")
        .env_remove("abis")
        .current_dir(tmp.path())
        .status()
        .unwrap()
        .success());
}
