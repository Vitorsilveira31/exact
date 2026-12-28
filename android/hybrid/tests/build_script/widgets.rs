/// The tool decides from app.json, or from its absence, and does not check the widgets that it has a
/// reason to leave out.
#[test]
fn a_build_without_a_widget_library_gives_the_tool_its_reason() {
    let app = tempfile::tempdir().unwrap();
    let build = |set: &str| {
        let script = format!(
            "set -eu; app_dir=$1 stage=$1 nv_stage=$1 installed=0 export_kit= has_delivery=0
host_tool() {{ echo \"$2 reason=$6\" >&2; echo has_widgets=0 widget_pictures=0; }}
{set}
. \"$2\"
echo \"$has_widgets$widget_pictures\""
        );
        let output = std::process::Command::new("/bin/sh")
            .args(["-c", &script, "sh"])
            .arg(app.path())
            .arg(concat!(env!("CARGO_MANIFEST_DIR"), "/widgets.sh"))
            .output()
            .unwrap();
        let text = |bytes| String::from_utf8(bytes).unwrap();
        (text(output.stdout), text(output.stderr))
    };
    for (set, why) in [
        ("", ""),
        ("installed=1", "no widget library"),
        ("export_kit=kit", "no widget library"),
        ("has_delivery=1", "a signed update"),
    ] {
        let (facts, call) = build(set);
        assert_eq!(facts, "00\n", "{set}: {call}");
        let reason = call.strip_prefix("stage-widgets reason=").unwrap();
        assert!(reason.contains(why), "{set}: {call}");
        assert_eq!(reason.trim().is_empty(), why.is_empty(), "{set}: {call}");
    }
}

/// The markers of a map, the widgets and `writeImage` take their pictures from the APK, also in an
/// app without an `image`.
#[test]
fn an_app_packages_the_pictures_that_it_uses_without_an_image() {
    let script = include_str!("../../package-apk.sh");
    let (_, pictures) = script.split_once("has_pictures=$has_images\n").unwrap();
    let (pictures, _) = pictures
        .split_once("# The files that `assets` in app.json lists")
        .unwrap();
    let root = tempfile::tempdir().unwrap();
    let probe = format!(
        r#"set -eu
app_dir=$1/app stage=$1/stage nv_stage=$1/nv
has_images=0 has_video=0 has_audio=0 has_fonts=0 has_sounds=0 has_background_playback=0 has_media_artwork=0 widget_pictures=0
mkdir -p "$app_dir/assets" "$nv_stage/src"
touch "$app_dir/assets/shop.png" "$app_dir/assets/notes.txt"
has_pictures=$has_images
{pictures}
test ! -e "$stage"
for user in MapLayers WriteImage; do
touch "$nv_stage/src/$user.kt"
{pictures}
test "$(ls "$stage/assets/app_assets")" = shop.png
rm -r "$stage" "$nv_stage/src/$user.kt"
has_pictures=$has_images
done
widget_pictures=1
{pictures}
test "$(ls "$stage/assets/app_assets")" = shop.png
"#
    );
    let status = std::process::Command::new("/bin/sh")
        .args(["-c", &probe, "sh"])
        .arg(root.path())
        .status()
        .unwrap();
    assert!(status.success());
}
