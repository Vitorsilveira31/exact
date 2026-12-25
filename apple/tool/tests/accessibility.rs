//! The product screen's roles and states, read through UIKit's accessibility on a simulator,
//! equal a hand-built UIKit screen of the same content before and after each state change.
#[path = "accessibility/duplicate.rs"]
mod duplicate;
#[path = "hourly/mod.rs"]
mod hourly;
#[path = "accessibility/status.rs"]
mod status;
#[path = "accessibility/switch_touch.rs"]
mod switch_touch;
use exact_apple_tool::{
    build::{self, Options},
    root, run,
    simulator::Simulator,
    strings, Result,
};
use std::fs;

#[path = "navigation_forms/observer.rs"]
mod inline_observer;
#[path = "accessibility/press_point.rs"]
mod press_point;
#[path = "accessibility/reused_modals.rs"]
mod reused_modals;

#[test]
#[ignore = "checks the ink and touch target of a standalone text button on the simulator"]
fn text_buttons_draw_and_press_with_and_without_inline_links() -> Result<()> {
    let out = tempfile::tempdir().map_err(|e| e.to_string())?;
    let source = out.path().join("app.contract");
    let mut observe = include_str!("accessibility/TextButton.swift").to_owned();
    let mut device =
        Simulator::named_for_automation(&format!("text-button-{}", std::process::id()))?;
    let body = r##"component App:
  state count = 0
  action increment:
    count = count + 1
  view:
    column padding=32 gap=24 background-color="#FFFFFF" font-size=20:
      text `Press ${count}` role="button" press=increment color="#C2185B" testId="action"
"##;
    let linked = r#"      text:
        text "Or "
        text "read" href="https://example.com/""#;
    for (app, sentence) in [("plain-text-button", ""), ("linked-text-button", linked)] {
        fs::write(&source, format!("{body}{sentence}\n")).map_err(|e| e.to_string())?;
        let product = build::build_app_core_from(
            Options {
                simulator: true,
                development: false,
                reference: false,
            },
            app,
            &source,
        )?;
        inline_observer::install(&device.id, &product.bundle)?;
        observe = observe.replace(app, &product.identifier);
    }
    inline_observer::observe(&device.id, out.path(), &observe, "TextButton")?;
    device.delete()
}

#[test]
#[ignore = "toggles button titles in two languages and text sizes on a simulator"]
fn a_button_keeps_the_width_of_the_longest_title_it_names() -> Result<()> {
    let out = tempfile::tempdir().map_err(|e| e.to_string())?;
    let source = root().join("apple/tool/tests/accessibility/sizing-titles.contract");
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let product = build::build_app_core_from(options, "sizing-titles", &source)?;
    let mut device =
        Simulator::named_for_automation(&format!("sizing-titles-{}", std::process::id()))?;
    inline_observer::install(&device.id, &product.bundle)?;
    let observe = include_str!("accessibility/SizingTitles.swift")
        .replace("sizing-titles", &product.identifier);
    inline_observer::observe(&device.id, out.path(), &observe, "SizingTitles")?;
    device.delete()
}

#[test]
#[ignore = "samples UIKit controls in light and dark appearances on a simulator"]
fn forma_accent_tints_native_controls() -> Result<()> {
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "control-tint",
        &root().join("apple/tool/tests/accessibility/tint/app.contract"),
    )?;
    let out = tempfile::tempdir().map_err(|error| error.to_string())?;
    let mut device =
        Simulator::named_for_automation(&format!("control-tint-{}", std::process::id()))?;
    inline_observer::install(&device.id, &product.bundle)?;
    let observe =
        include_str!("accessibility/tint/Observe.swift").replace("BUNDLE_ID", &product.identifier);
    inline_observer::observe(&device.id, out.path(), &observe, "Tint")?;
    device.delete()
}

#[test]
#[ignore = "taps a grouped setting through its label and its UIKit control"]
fn setting_labels_activate_native_controls() -> Result<()> {
    observe_controls(
        "setting-labels",
        "apps/navigation-forms/app.contract",
        false,
        include_str!("accessibility/SettingLabels.swift"),
        "Settings",
    )
}

#[test]
#[ignore = "focuses an unstyled field from its title through XCTest"]
fn a_plain_label_focuses_its_field() -> Result<()> {
    observe_controls(
        "plain-label",
        "apple/tool/tests/accessibility/plain-label.contract",
        false,
        include_str!("accessibility/PlainLabel.swift"),
        "PlainLabel",
    )
}

#[test]
#[ignore = "reads list rows whose source label is drawn above the title through XCTest"]
fn a_row_reads_its_title_before_the_label_drawn_above_it() -> Result<()> {
    observe_controls(
        "title-first",
        "apple/tool/tests/accessibility/title-first.contract",
        false,
        include_str!("accessibility/TitleFirst.swift"),
        "TitleFirst",
    )
}

#[test]
#[ignore = "taps around the bounds of UIKit switches through XCTest"]
fn a_switch_takes_a_tap_in_its_44_points() -> Result<()> {
    observe_controls(
        "switch-target",
        "apple/tool/tests/accessibility/switch-target.contract",
        false,
        include_str!("accessibility/SwitchTarget.swift"),
        "SwitchTarget",
    )
}

#[test]
#[ignore = "taps around a UIKit switch in an app without appearance styles through XCTest"]
fn a_plain_app_gives_its_switch_the_same_target() -> Result<()> {
    observe_controls(
        "plain-switch",
        "apple/tool/tests/accessibility/plain-switch.contract",
        false,
        include_str!("accessibility/PlainSwitch.swift"),
        "PlainSwitch",
    )
}

#[test]
#[ignore = "scrolls from the title of a grouped control through XCTest"]
fn scrolling_a_label_cancels_its_press() -> Result<()> {
    observe_controls(
        "label-scroll",
        "apple/tool/tests/accessibility/label-scroll.contract",
        false,
        include_str!("accessibility/LabelScroll.swift"),
        "LabelScroll",
    )
}

#[test]
#[ignore = "drags a UIKit radio group and reads its buttons through XCTest"]
fn radio_segments_follow_their_buttons_across_rotation_and_remount() -> Result<()> {
    observe_controls(
        "radio-access",
        "apple/tool/tests/accessibility/radio.contract",
        true,
        include_str!("accessibility/RadioSnapshot.swift"),
        "Radio",
    )
}

fn observe_controls(
    name: &str,
    entry: &str,
    development: bool,
    observer: &str,
    prefix: &str,
) -> Result<()> {
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development,
            reference: false,
        },
        name,
        &root().join(entry),
    )?;
    let out = tempfile::tempdir().map_err(|error| error.to_string())?;
    let mut device = Simulator::named_for_automation(&format!("{name}-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        inline_observer::install(&device.id, &product.bundle)?;
        let observe = observer.replace("BUNDLE_ID", &product.identifier);
        inline_observer::observe(&device.id, out.path(), &observe, prefix)?;
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}

#[test]
#[ignore = "reads the fields owned by a search bar and an alert on a simulator"]
fn native_editors_keep_their_descriptions() -> Result<()> {
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: true,
            reference: false,
        },
        "editor-hints",
        &root().join("apple/tool/tests/accessibility/editor-hints.contract"),
    )?;
    let mut device =
        Simulator::named_for_automation(&format!("editor-hints-{}", std::process::id()))?;
    device.install(&product)?;
    let report = device.launch_once(
        &product,
        "accessibility.json",
        &["--accessibility-suite", "--editor-hints"],
    )?;
    eprintln!("{report}");
    assert_eq!(report["failures"], serde_json::json!([]), "{report}");
    assert_eq!(
        report["steps"],
        serde_json::json!([
            {"text": "Bags", "hint": "Find products"},
            {"text": "Blue", "hint": "Enter a color"}
        ])
    );
    device.delete()
}

#[test]
#[ignore = "activates inline controls in UIKit and taps the displayed words through XCTest"]
fn inline_controls_follow_their_words_across_reflow() -> Result<()> {
    let fixture = root().join("apple/tool/tests/accessibility/inline.contract");
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: true,
            reference: false,
        },
        "inline-access",
        &fixture,
    )?;
    let out = tempfile::tempdir().map_err(|error| error.to_string())?;
    let mut device =
        Simulator::named_for_automation(&format!("inline-access-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        inline_observer::install(&device.id, &product.bundle)?;
        let path = device.documents(&product)?.join("accessibility.json");
        let _ = fs::remove_file(path);
        let pid = device.start(&product, &["--accessibility-suite", "--inline-controls"])?;
        let report = device.tree(&product, "accessibility.json", pid);
        device.stop(pid)?;
        let report = report?;
        eprintln!("{report}");
        assert_eq!(report["failures"], serde_json::json!([]), "{report}");
        assert_eq!(report["steps"].as_array().unwrap().len(), 3, "{report}");
        let observe = include_str!("accessibility/InlineSnapshot.swift")
            .replace("BUNDLE_ID", &product.identifier);
        inline_observer::observe(&device.id, out.path(), &observe, "Inline")?;
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}

#[test]
#[ignore = "builds the product screen and presents it on a dedicated simulator"]
fn the_product_screen_reads_as_a_hand_built_uikit_screen_through_each_state_change() -> Result<()> {
    hourly::catalogue(true)?;
    let options = Options {
        simulator: true,
        development: true,
        reference: false,
    };
    let product = build::build_app(options, "product-tabs")?;
    let resident = build::build_resident_from(
        "accessibility",
        &root().join("target/accessibility-resident"),
        &root().join("apps/product-tabs/app.contract"),
    )?;
    let mut device = Simulator::named(&format!("accessibility-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        for (kind, product) in [("app", &product), ("resident", &*resident)] {
            device.install(product)?;
            let out = root().join("target/accessibility");
            fs::create_dir_all(&out).map_err(|e| e.to_string())?;
            // Each seed mutates one behaviour the presenter claims; the check must name it.
            for (seed, refusal) in [
                ("control", ""),
                ("steals-inline-dialog", "tree after Delete item"),
                ("modal-without-name", "announcements:"),
                ("tab-without-selected", "tree first revision"),
                ("recreates-on-state", "identity after Reviews"),
                ("hidden-reachable", "tree after Hide promo"),
                ("dialog-behind-reachable", "tree after Delete item"),
                ("container-swallows", "tree first revision"),
                ("progress-keeps-value", "tree after Upload more"),
            ] {
                let report = device.documents(product)?.join("accessibility.json");
                let _ = fs::remove_file(&report);
                let socket = socket_path("product");
                let witness = root().join("target/accessibility-witness");
                let _ = fs::remove_file(&socket);
                let pid = device.start(
                    product,
                    &[
                        "--accessibility-suite",
                        "--applier-seed",
                        seed,
                        "--host-socket",
                        socket.to_str().unwrap(),
                        "--host-witness",
                        witness.to_str().unwrap(),
                    ],
                )?;
                let _stream = if kind == "resident" {
                    Some(open_resident(pid, "product")?)
                } else {
                    None
                };
                let row = device.tree(product, "accessibility.json", pid)?;
                device.stop(pid)?;
                fs::write(
                    out.join(format!("{kind}-{seed}.json")),
                    serde_json::to_vec_pretty(&row).unwrap(),
                )
                .map_err(|e| e.to_string())?;
                let failures: Vec<String> = row["failures"]
                    .as_array()
                    .ok_or("the report has no failures")?
                    .iter()
                    .map(|f| f.as_str().unwrap_or_default().to_string())
                    .collect();
                eprintln!("{kind} {seed}: {failures:?}");
                if refusal.is_empty() {
                    assert!(failures.is_empty(), "control: {failures:#?}");
                    assert_eq!(
                        row["steps"].as_array().map(Vec::len),
                        Some(11),
                        "every state compared"
                    );
                } else {
                    assert!(
                        failures.iter().any(|f| f.starts_with(refusal)),
                        "seed {seed} escaped: {failures:#?}"
                    );
                }
            }
        }
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}

/// Selection by use, read from the device link maps: the fixture links the reader of state and its publisher; hello links neither
/// (the device ratchet holds hello's bytes).
#[test]
#[ignore = "links the product screen's device product from the prepared catalogue"]
fn the_product_screen_links_the_reader_of_state_and_hello_does_not() -> Result<()> {
    hourly::catalogue(false)?;
    let live = |map: &str, symbol: &str| {
        map.lines()
            .any(|l| l.ends_with(symbol) && !l.starts_with("<<dead>>"))
    };
    let options = Options {
        simulator: false,
        development: false,
        reference: false,
    };
    let hello = build::build(options)?;
    let product = build::build_app(options, "product-tabs")?;
    let map = |p: &build::Product| {
        String::from_utf8_lossy(&fs::read(p.bundle.parent().unwrap().join("link.map")).unwrap())
            .into_owned()
    };
    for symbol in ["_exact_links_accessibility_walk"] {
        assert!(live(&map(&product), symbol), "the fixture links {symbol}");
        assert!(!live(&map(&hello), symbol), "hello links {symbol}");
    }
    let source = mixed_source()?;
    let mixed = build::build_app_from(options, "image-accessibility", &source)?;
    let images = build::build_app(options, "apple-images")?;
    for (product, expected) in [(&mixed, true), (&images, false), (&hello, false)] {
        assert_eq!(
            live(&map(product), "_exact_images_clock_shown_take_accessible"),
            expected
        );
    }
    eprintln!(
        "mixed device: executable {} bytes, bundle {} bytes; state reader selected by use",
        mixed.executable_bytes, mixed.bundle_bytes
    );
    eprintln!(
        "product-tabs: executable {} bytes, bundle {} bytes",
        product.executable_bytes, product.bundle_bytes
    );
    eprintln!(
        "hello: executable {} bytes, bundle {} bytes",
        hello.executable_bytes, hello.bundle_bytes
    );
    Ok(())
}

fn socket_path(fixture: &str) -> std::path::PathBuf {
    std::env::temp_dir().join(format!(
        "accessibility-{fixture}-{}.sock",
        std::process::id()
    ))
}

#[test]
fn the_resident_accessibility_socket_names_its_fixture() {
    let expected = format!("accessibility-products-{}.sock", std::process::id());
    let path = socket_path("products");
    assert_eq!(
        path.file_name().and_then(|name| name.to_str()),
        Some(expected.as_str())
    );
}

fn open_resident(_pid: i32, fixture: &str) -> Result<std::os::unix::net::UnixStream> {
    use std::{
        io::{BufRead, BufReader, Write},
        os::unix::net::UnixStream,
        time::{Duration, Instant},
    };
    let until = Instant::now() + Duration::from_secs(30);
    let mut stream = loop {
        match UnixStream::connect(socket_path(fixture)) {
            Ok(s) => break s,
            Err(e) if Instant::now() >= until => return Err(e.to_string().into()),
            Err(_) => std::thread::sleep(Duration::from_millis(20)),
        }
    };
    stream
        .set_read_timeout(Some(Duration::from_secs(30)))
        .map_err(|e| e.to_string())?;
    stream
        .write_all(b"{\"open\":\"/\"}\n")
        .map_err(|e| e.to_string())?;
    let mut reply = String::new();
    BufReader::new(&mut stream)
        .read_line(&mut reply)
        .map_err(|e| e.to_string())?;
    let value: serde_json::Value = serde_json::from_str(&reply).map_err(|e| e.to_string())?;
    assert!(value.get("error").is_none(), "{value}");
    Ok(stream)
}

#[test]
#[ignore = "presents an image inside a tab panel in release and in the shared development host"]
fn images_and_accessibility_share_the_published_state() -> Result<()> {
    let source = mixed_source()?;
    let release = build::build_app_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "image-accessibility",
        &source,
    )?;
    let resident = build::build_resident_from(
        "mixed",
        &root().join("target/image-accessibility-resident"),
        &source,
    )?;
    let mut device = Simulator::named(&format!("image-accessibility-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        for (kind, product) in [("release", &release), ("resident", &*resident)] {
            device.install(product)?;
            for seed in if kind == "release" {
                vec!["control"]
            } else {
                vec!["control", "tab-without-selected"]
            } {
                let report = device.documents(product)?.join("image-accessibility.json");
                let _ = fs::remove_file(&report);
                let socket = socket_path("images");
                let _ = fs::remove_file(&socket);
                let witness = root().join("target/mixed-witness");
                let pid = device.start(
                    product,
                    &[
                        "--image-accessibility-suite",
                        "--applier-seed",
                        seed,
                        "--host-socket",
                        socket.to_str().unwrap(),
                        "--host-witness",
                        witness.to_str().unwrap(),
                    ],
                )?;
                let _stream = if kind == "resident" {
                    Some(open_resident(pid, "images")?)
                } else {
                    None
                };
                let row = device.tree(product, "image-accessibility.json", pid)?;
                device.stop(pid)?;
                eprintln!("mixed {kind} {seed}: {row}");
                if seed == "control" {
                    assert_eq!(row["failures"], serde_json::json!([]));
                    assert_eq!(row["steps"].as_array().unwrap().len(), 2);
                } else {
                    assert!(row["failures"]
                        .as_array()
                        .unwrap()
                        .iter()
                        .any(|s| s.as_str().unwrap().contains("tab selected")));
                }
                // Created here: no other test may be assumed to have run first.
                fs::create_dir_all(root().join("target/lane")).map_err(|e| e.to_string())?;
                fs::write(
                    root().join(format!("target/lane/mixed-{kind}-{seed}.json")),
                    serde_json::to_vec_pretty(&row).unwrap(),
                )
                .map_err(|e| e.to_string())?;
            }
        }
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}

fn mixed_source() -> Result<std::path::PathBuf> {
    let source = root().join("target/image-accessibility-source");
    fs::create_dir_all(&source).map_err(|e| e.to_string())?;
    fs::copy(
        root().join("apple/tool/tests/images/accessibility.contract"),
        source.join("app.contract"),
    )
    .map_err(|e| e.to_string())?;
    fs::copy(root().join("apps/hello/app.json"), source.join("app.json"))
        .map_err(|e| e.to_string())?;
    Ok(source.join("app.contract"))
}

#[test]
#[ignore = "XCTest reads the mounted leaves of a hidden row from outside both publications"]
fn a_hidden_viewless_row_keeps_its_leaves_out_of_automation() -> Result<()> {
    hourly::catalogue(true)?;
    let tests = root().join("apple/tool/tests");
    let fixture = tests.join("accessibility");
    let temp = root()
        .join("target/hidden-row-xctest")
        .join(std::process::id().to_string());
    let project = temp.join("Observe.xcodeproj");
    let scheme = "xcshareddata/xcschemes/Observe.xcscheme";
    fs::create_dir_all(project.join(scheme).parent().unwrap()).map_err(|e| e.to_string())?;
    let template = tests.join("dialog_access/Observe.xcodeproj");
    for path in ["project.pbxproj", scheme] {
        fs::copy(template.join(path), project.join(path)).map_err(|e| e.to_string())?;
    }
    fs::copy(fixture.join("Observe.swift"), temp.join("Observe.swift"))
        .map_err(|e| e.to_string())?;
    let products = [true, false].map(|development| {
        build::build_app_from(
            Options {
                simulator: true,
                development,
                reference: false,
            },
            "hidden-row-access",
            &fixture.join("hidden-row.contract"),
        )
    });
    let derived = temp.join("build");
    let common = strings(&[
        "-project",
        project.to_str().unwrap(),
        "-scheme",
        "Observe",
        "-derivedDataPath",
        derived.to_str().unwrap(),
        "-jobs",
        "6",
        "-parallel-testing-enabled",
        "NO",
        "ARCHS=arm64",
        "CODE_SIGNING_ALLOWED=NO",
    ]);
    let mut command = common.clone();
    command.extend(strings(&[
        "-destination",
        "generic/platform=iOS Simulator",
        "-quiet",
        "build-for-testing",
    ]));
    run("xcodebuild", &command)?;
    let mut device =
        Simulator::named_for_automation(&format!("hidden-row-{}", std::process::id()))?;
    let [development, release] = products;
    let development = development?;
    device.install(&development)?;
    device.install(&release?)?;
    for (name, contract) in [
        ("hidden-region-access", "hidden-region.contract"),
        ("hidden-prompt-access", "hidden-prompt.contract"),
        ("self-hidden-prompt-access", "self-hidden-prompt.contract"),
    ] {
        for development in [true, false] {
            device.install(&build::build_app_from(
                Options {
                    simulator: true,
                    development,
                    reference: false,
                },
                name,
                &fixture.join(contract),
            )?)?;
        }
    }
    for (seed, resize) in [
        ("control", false),
        ("hidden-visits-retained", false),
        ("control", true),
        ("hidden-rewalks-mounted", true),
    ] {
        let path = device.documents(&development)?.join("accessibility.json");
        let _ = fs::remove_file(path);
        let mut args = vec![
            "--accessibility-suite",
            "--visibility-work",
            "--applier-seed",
            seed,
        ];
        if resize {
            args.push("--visibility-resize");
        }
        let pid = device.start(&development, &args)?;
        let result = device.tree(&development, "accessibility.json", pid);
        device.stop(pid)?;
        let result = result?;
        let failures = result["failures"]
            .as_array()
            .expect("visibility work findings");
        eprintln!(
            "hidden work {seed}, resize={resize}: {}, failures {failures:?}",
            result["steps"]
        );
        let steps = result["steps"]
            .as_array()
            .expect("visibility work readings");
        assert_eq!(steps.len(), 2, "{result}");
        for (step, retained) in steps.iter().zip([8, 64]) {
            assert_eq!(step["retained"], retained, "{result}");
            assert_eq!(step["publications"], 1, "{result}");
        }
        if resize {
            for (step, retained) in steps.iter().zip([8, 64]) {
                assert_eq!(
                    step["visits"],
                    retained * if seed == "control" { 1 } else { 2 },
                    "{result}"
                );
            }
        }
        if seed == "control" {
            assert!(failures.is_empty(), "{result}");
        } else if resize {
            assert_eq!(failures.len(), 2, "{result}");
            assert!(failures.iter().all(|failure| failure
                .as_str()
                .unwrap()
                .starts_with("combined resize and hide")));
        } else {
            assert!(
                steps[1]["reads"].as_u64().is_some_and(|reads| reads > 42),
                "{result}"
            );
            assert!(
                failures.iter().any(|failure| {
                    failure
                        .as_str()
                        .is_some_and(|text| text.starts_with("hidden work with 64 retained"))
                }),
                "{result}"
            );
        }
    }
    let mut command = common;
    command.extend(strings(&[
        "-destination",
        &format!("id={}", device.id),
        "test-without-building",
    ]));
    let report = run("xcodebuild", &command);
    let report = report?;
    for line in report.lines().filter(|line| line.contains("Test Case")) {
        eprintln!("{line}");
    }
    assert!(
        report.contains("Executed 12 tests, with 0 failures"),
        "{report}"
    );
    device.delete()
}
