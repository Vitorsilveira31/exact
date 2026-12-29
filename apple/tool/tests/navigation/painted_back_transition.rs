use super::super::checkpoint::walk_publications;
use super::{
    build, fixture, json, last, painted_backing::appearance, prepare_native, walk, Options, Result,
    Simulator, Value,
};

#[path = "../support/ui.rs"]
mod ui;

#[test]
#[ignore = "reads the entering controller's backing at the start of a native Back transition"]
fn back_starts_with_an_opaque_entering_controller() -> Result<()> {
    prepare_native()?;
    let source = fixture(
        "painted-back-transition",
        include_str!("painted_back_transition.contract"),
    );
    let mut device = Simulator::create()?;
    let steps = [json!({"press":"Show detail"}), json!({"back":"true"})];
    let mut mismatches = Vec::new();
    for development in [true, false] {
        let product = build::build_app_from(
            Options {
                simulator: true,
                development,
                reference: false,
            },
            "painted-back-transition",
            &source,
        )?;
        for style in ["light", "dark"] {
            appearance(&device, style)?;
            let record = walk(&mut device, &product, "/", &steps, "")?;
            let states = record["walk"].as_array().unwrap();
            assert_eq!(states.len(), 3, "{record}");
            assert_eq!(
                states[1]["stack"]["entryBackings"]
                    .as_array()
                    .unwrap()
                    .len(),
                2
            );
            assert_eq!(last(&record)["refusal"], "");
            assert_eq!(
                last(&record)["stack"]["entryBackings"]
                    .as_array()
                    .unwrap()
                    .len(),
                1
            );
            eprintln!(
                "Back dev={development} {style}: initial {}, pushed {}, entering={}, last {}",
                states[0]["stack"]["entryBackings"],
                states[1]["stack"]["entryBackings"],
                states[1]["enteringBacking"],
                last(&record)["stack"]["entryBackings"]
            );
            if states[1]["enteringBacking"] != 1 {
                mismatches.push(format!("development={development} {style}: Back starts with {} backing, expected system backing", states[1]["enteringBacking"]));
            }
            if development && style == "light" {
                let seeded = walk(&mut device, &product, "/", &steps, "keeps-covered-backing")?;
                assert_eq!(last(&seeded)["refusal"], "");
                assert_eq!(seeded["walk"][1]["enteringBacking"], 0);
                assert_eq!(seeded["walk"][1]["stack"]["backing"], 1);
                eprintln!("keeps-covered-backing: refused at the start of Back");
            }
        }
    }
    assert!(mismatches.is_empty(), "{}", mismatches.join("\n"));
    device.delete()
}

fn visits(record: &Value) -> Vec<(&str, usize)> {
    let detail = &record["walk"][1];
    let content_top = detail["stack"]["contentFrame"][1].as_f64().unwrap();
    assert!(
        detail["labels"].as_array().unwrap().iter().any(|label| {
            label["text"] == "Detail screen"
                && label["shown"] == true
                && label["frame"][1].as_f64().unwrap() >= content_top
                && label["ink"].as_u64().unwrap() > 0
        }),
        "Detail screen must paint below the navigation bar: {detail}"
    );
    record["walk"]
        .as_array()
        .expect("history checkpoints")
        .iter()
        .map(|state| {
            let url = state["url"].as_str().expect("session URL");
            let stack = state["stack"]["entryBackings"]
                .as_array()
                .expect("UIKit stack");
            (url, stack.len())
        })
        .collect()
}

fn history_errors(states: &[(&str, usize)]) -> Vec<String> {
    let expected = [
        ("launch", "/", 1),
        ("Show detail", "/detail", 2),
        ("Back", "/", 1),
    ];
    assert_eq!(states.len(), expected.len());
    let mut errors = Vec::new();
    for ((step, url, depth), &(actual, count)) in expected.into_iter().zip(states) {
        if (actual, count) != (url, depth) {
            errors.push(format!(
                "after {step} expected {url} at depth {depth}, saw {actual} at depth {count}"
            ));
        }
    }
    errors
}

#[test]
#[ignore = "reads the session URL and UIKit stack on an owned simulator"]
fn one_push_and_back_visit_exactly_two_screens() -> Result<()> {
    let checkout = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
    assert_eq!(
        exact_apple_tool::root(),
        checkout.canonicalize().expect("workspace exists"),
        "unset EXACT_TOOLCHAIN_ROOT to check the simulator host from this checkout"
    );
    prepare_native()?;
    // Pushing the top URL again coalesces. A detour adds a visit without changing the destination.
    let contract = include_str!("native_history.contract");
    let push = r#"nav = push(nav, "/detail")"#;
    assert_eq!(contract.matches(push).count(), 1);
    let extra = contract.replace(push, r#"nav = push(push(nav, "/detour"), "/detail")"#);
    let build = |name: &str, development, source: &str| {
        build::build_app_from(
            Options {
                simulator: true,
                development,
                reference: false,
            },
            name,
            &fixture(name, source),
        )
    };
    let release = build("native-history", false, contract)?;
    let development = build("native-history", true, contract)?;
    let detour = build("native-history-detour", true, &extra)?;
    let steps = [json!({"press":"Show detail"}), json!({"back":"true"})];
    let records = walk_publications(
        "history",
        &steps,
        &release,
        &development,
        (&detour, ""),
        None,
        |index| index == 1,
    )?;
    for (mode, record) in ["release", "development"].into_iter().zip(&records) {
        let states = visits(record);
        eprintln!("history {mode} {states:?}");
        let errors = history_errors(&states);
        assert!(
            errors.is_empty(),
            "{mode} history diverged {}",
            errors.join(", ")
        );
    }
    let states = visits(&records[2]);
    eprintln!("history detour {states:?}");
    let errors = history_errors(&states);
    assert_eq!(
        errors,
        [
            "after Show detail expected /detail at depth 2, saw /detail at depth 3",
            "after Back expected / at depth 1, saw /detour at depth 2",
        ]
    );
    eprintln!("seed refused: ios-extra-native-visit :: {}", errors[0]);

    let menu = build("back-history", false, include_str!("back_history.contract"))?;
    let test = include_str!("BackHistory.swift").replace("PRODUCT_IDENTIFIER", &menu.identifier);
    let mut device =
        Simulator::named_for_automation(&format!("back-history-{}", std::process::id()))?;
    let outcome = device
        .install(&menu)
        .and_then(|_| ui::run_xctest(&device, "testBackHistory", &test));
    let deleted = device.delete();
    outcome?;
    deleted
}

#[test]
#[ignore = "swipes back over title segments on an owned simulator"]
fn title_segments_keep_their_selection_through_a_push() -> Result<()> {
    observe(
        "title-segments",
        include_str!("title_segments.contract"),
        "testTitleSegments",
        include_str!("TitleSegments.swift"),
    )
}

#[test]
#[ignore = "presses the menu and dialog of a header on an owned simulator"]
fn a_layer_written_in_a_header_takes_the_taps_on_its_buttons() -> Result<()> {
    observe(
        "header-layers",
        include_str!("header_layers.contract"),
        "testHeaderLayers",
        include_str!("HeaderLayers.swift"),
    )
}

/// Run one XCTest over a release app on a simulator of its own.
fn observe(name: &str, contract: &str, test: &str, swift: &str) -> Result<()> {
    prepare_native()?;
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let app = build::build_app_from(options, name, &fixture(name, contract))?;
    let swift = swift.replace("PRODUCT_IDENTIFIER", &app.identifier);
    let mut device = Simulator::named_for_automation(&format!("{name}-{}", std::process::id()))?;
    let outcome = device
        .install(&app)
        .and_then(|_| ui::run_xctest(&device, test, &swift));
    let deleted = device.delete();
    outcome?;
    deleted
}

#[test]
#[ignore = "zooms pages out of their sources on an owned simulator"]
fn a_page_zooms_out_of_its_source_and_a_drag_down_closes_it() -> Result<()> {
    prepare_native()?;
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let source = fixture("route-zoom", include_str!("route_zoom.contract"));
    let product = build::build_app_from(options, "route-zoom", &source)?;
    let test = include_str!("RouteZoom.swift").replace("PRODUCT_IDENTIFIER", &product.identifier);
    let mut device =
        Simulator::named_for_automation(&format!("route-zoom-{}", std::process::id()))?;
    let outcome = device
        .install(&product)
        .and_then(|()| ui::run_xctest(&device, "testRouteZoom", &test));
    let deleted = device.delete();
    outcome?;
    deleted
}

#[test]
#[ignore = "opens the options of a select as a page on an owned simulator"]
fn a_select_opens_its_options_as_a_page_and_back_closes_it() -> Result<()> {
    prepare_native()?;
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let source = fixture("pushed-select", include_str!("pushed_select.contract"));
    let product = build::build_app_from(options, "pushed-select", &source)?;
    let source = fixture(
        "pushed-select-tabs",
        include_str!("pushed_select_tabs.contract"),
    );
    let tabs = build::build_app_from(options, "pushed-select-tabs", &source)?;
    let steps = include_str!("PushedSelect.swift");
    let test = steps.replace("PRODUCT_IDENTIFIER", &product.identifier);
    let mut device =
        Simulator::named_for_automation(&format!("pushed-select-{}", std::process::id()))?;
    let outcome = device
        .install(&product)
        .and_then(|()| ui::run_xctest(&device, "testPushedSelect", &test))
        .and_then(|()| device.install(&tabs))
        .and_then(|()| {
            let test = steps.replace("PRODUCT_IDENTIFIER", &tabs.identifier);
            ui::run_xctest(&device, "testPushedSelectInATab", &test)
        })
        .and_then(|()| {
            let domain = "com.apple.Accessibility";
            let setting = [domain, "ReduceMotionEnabled", "-bool", "YES"];
            exact_apple_tool::simulator::simctl(
                &[&["spawn", &device.id, "defaults", "write"], &setting[..]].concat(),
            )?;
            ui::run_xctest(&device, "testPushedSelectWithoutMotion", &test)
        });
    let deleted = device.delete();
    outcome?;
    deleted
}

#[test]
#[ignore = "opens and closes photos that fly between two pages on an owned simulator"]
fn a_photo_flies_between_its_two_places_with_the_page() -> Result<()> {
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let source = fixture("shared-elements", include_str!("shared_elements.contract"));
    // Only the translucent image over its dark red background passes the colour test.
    let assets = source.parent().unwrap().join("assets");
    std::fs::create_dir_all(&assets).unwrap();
    let file = std::fs::File::create(assets.join("mark.png")).unwrap();
    // A fine line makes a blurred image after a cancelled swipe visible.
    let mut row = [240, 0, 0, 144].repeat(100);
    row[200..204].copy_from_slice(&[0, 0, 0, 255]);
    let mut mark = png::Encoder::new(file, 100, 100);
    mark.set_color(png::ColorType::Rgba);
    mark.write_header()
        .unwrap()
        .write_image_data(&row.repeat(100))
        .unwrap();
    let product = build::build_app_core_from(options, "shared-elements", &source)?;
    let test = [
        include_str!("SharedElements.swift").replace("PRODUCT_IDENTIFIER", &product.identifier),
        include_str!("FlightChecks.swift").to_owned(),
        include_str!("../../../motion/SharedElements.swift").to_owned(),
    ]
    .join("\n");
    let mut device =
        Simulator::named_for_automation(&format!("shared-elements-{}", std::process::id()))?;
    let outcome = device
        .install(&product)
        .and_then(|()| ui::run_xctest(&device, "testSharedElements", &test));
    let deleted = device.delete();
    outcome?;
    deleted
}

#[test]
#[ignore = "edits the navigation title on an owned simulator"]
fn rename_inline_title_keeps_the_deck_across_a_push() -> Result<()> {
    let name = "b-rename";
    let source = fixture(
        name,
        include_str!("../../../../apps/apple-navigation/title-editor/app.contract"),
    );
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let app = build::build_app_core_from(options, name, &source)?;
    let swift = include_str!("TitleRename.swift").replace("PRODUCT_IDENTIFIER", &app.identifier);
    let mut device = Simulator::named_for_automation(&format!("{name}-{}", std::process::id()))?;
    let outcome = device
        .install(&app)
        .and_then(|_| ui::run_xctest(&device, "testTitleRename", &swift));
    let deleted = device.delete();
    outcome?;
    deleted
}
