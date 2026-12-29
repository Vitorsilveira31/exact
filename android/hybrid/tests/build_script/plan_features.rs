//! The flags that the build script takes from what a plan uses.

/// The script asks about the plan once and reads the answers in the same order.
#[test]
fn a_plan_with_sizing_titles_selects_their_layout() {
    let script = super::BUILD;
    assert!(script.contains("\n. \"$root/android/hybrid/plan-features.sh\"\n"));
    let questions = include_str!("../../plan-features.sh");
    let flags = &script[script.find("for option in").unwrap()..];
    let flags = &flags[..flags.find("\ndone").unwrap()];
    let stage = std::env::temp_dir().join(format!("exact-plan-flags-{}", std::process::id()));
    std::fs::create_dir(&stage).unwrap();
    let build = |asked: &str| {
        let probe = format!(
            r#"set -eu
plan_answers() {{
    for question in "$@"; do
        case "$question" in --*) [ "$question" = "{asked}" ] && printf '1 ' || printf '0 ' ;; esac
    done
    echo
}}
rustflags= app_dir=app has_collection=0 has_audio_level=0 has_event_streams=0 has_socket_streams=0 has_canvas_capture=0 has_show_file=0 has_live_updates=0
{questions}
{flags}
done
printf '%s' "$rustflags""#
        );
        let out = std::process::Command::new("/bin/sh")
            .args(["-c", &probe])
            .env("stage", &stage)
            .output()
            .unwrap();
        assert!(out.status.success(), "{out:?}");
        String::from_utf8(out.stdout).unwrap()
    };
    let built = [
        "--has-sizing-titles",
        "--has-select",
        "--has-live-options",
        "--has-option-groups",
        "--has-option-lines",
        "--has-toggles",
        "--has-slider",
        "--has-pull-refresh",
        "--has-scroll-zoom",
        "--has-image-fade",
        "--has-source-pictures",
        "--has-reveal-results",
        "--has-scroll-metrics",
        "--has-point-reads",
        "--has-pointers",
        "--has-page-scroll",
        "--has-own-spinbutton",
        "--has-text-selection",
        "--has-selection-events",
        "--has-text-groups",
        "--has-resize",
        "--has-load-sizes",
        "",
    ]
    .map(build);
    std::fs::remove_dir_all(&stage).unwrap();
    assert_eq!(
        built,
        [
            "--cfg exact_sizing_titles ",
            "--cfg exact_select_control ",
            "--cfg exact_live_options ",
            "--cfg exact_option_groups ",
            "--cfg exact_option_lines ",
            "--cfg exact_android_toggles --cfg exact_control_label ",
            "--cfg exact_android_slider --cfg exact_slider_text ",
            "--cfg exact_pull_refresh ",
            "--cfg exact_scroll_zoom ",
            "--cfg exact_image_fade ",
            "--cfg exact_source_pictures ",
            "--cfg exact_reveal_results ",
            "--cfg exact_scroll_metrics ",
            "--cfg exact_point_reads ",
            "--cfg exact_pointers ",
            "--cfg exact_page_scroll ",
            "--cfg exact_own_spinbutton --cfg exact_slider_text ",
            "--cfg exact_android_selection ",
            "--cfg exact_selection_events ",
            "--cfg exact_android_groups ",
            "--cfg exact_geometry_observers ",
            "--cfg exact_load_sizes ",
            ""
        ]
    );
}
