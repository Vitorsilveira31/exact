//! Authored alpha, inherited pointer gates, disabled ink and content-position snapping.
#[path = "appearance/bounds_clip.rs"]
mod bounds_clip;
#[path = "hourly/mod.rs"]
mod hourly;
#[path = "appearance/progressive_blur.rs"]
mod progressive_blur;
#[path = "appearance/solid_direct_corner_radius.rs"]
mod solid_direct_corner_radius;
#[path = "appearance/system_background.rs"]
mod system_background;
use exact_apple_tool::{
    build::{self, Options},
    root,
    simulator::Simulator,
    Result,
};
use std::{fs, path::PathBuf};

fn appearance_lease() -> Result<fs::File> {
    let directory = build::product_directory("appearance");
    fs::create_dir_all(&directory).map_err(|error| error.to_string())?;
    let file = fs::OpenOptions::new()
        .create(true)
        .truncate(false)
        .write(true)
        .open(directory.join("fixture.lock"))
        .map_err(|error| error.to_string())?;
    file.lock().map_err(|error| error.to_string())?;
    Ok(file)
}

// The shared fixture also runs on hosts that refuse scroll-snap-stop.
const PAGING_FIXTURE: &str = concat!(
    include_str!("../../../apps/apple-appearance/app.contract"),
    r#"      scroll width=100 height=40 flex-shrink=0 scroll-snap-type="x mandatory" overflow-x="auto" overflow-y="hidden":
        row width=500 height=40:
          for i in range(5) key=i:
            column width=100 height=40 flex-shrink=0 scroll-snap-align="start" scroll-snap-stop=(stage == 0 || (stage == 1 && (i == 1 || i == 3)) ? "always" : "normal")
"#
);

#[test]
fn appearance_fixture_retires_the_four_style_refusals() {
    for plan in [
        contract::compile_path(&root().join("apps/apple-appearance/app.contract")).unwrap(),
        contract::compile(PAGING_FIXTURE).unwrap(),
    ] {
        assert!(exact_apple_tool::selection::appearance_effects(&plan));
        assert!(exact_apple_tool::selection::style_refusals(&plan).is_empty());
    }
}
#[test]
#[ignore = "compares UIKit appearance and snap delegates on an owned simulator"]
fn authored_appearance_matches_native_controls_and_refuses_mutations() -> Result<()> {
    let _lease = appearance_lease()?;
    hourly::catalogue(true)?;
    let path = appearance_source(PAGING_FIXTURE)?;
    let cases = [
        ("control", ""),
        ("css-alpha", "stage 0 alpha"),
        ("css-alpha-hit", "stage 0 opacity changes hit testing"),
        ("css-pointer", "stage 0 parent pointer gate"),
        ("css-pointer-auto", "stage 0 auto restores interaction"),
        ("css-disabled-dims", "stage 0 disabled alpha"),
        (
            "css-disabled-requires-button",
            "stage 0 disabled control missing",
        ),
        ("css-snap", "stage 0 snap at"),
    ];
    let mut device = Simulator::named(&format!("native-appearance-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        for (development, flavor, cases) in [
            (false, "release", &cases[..1]),
            (true, "development", &cases[..]),
        ] {
            let product = build::build_app_from(
                Options {
                    simulator: true,
                    development,
                    reference: false,
                },
                "apple-appearance",
                &path,
            )?;
            device.install(&product)?;
            for &(seed, expected) in cases {
                let path = device.documents(&product)?.join("appearance.json");
                let _ = fs::remove_file(path);
                let pid =
                    device.start(&product, &["--appearance-suite", "--applier-seed", seed])?;
                let row = device.tree(&product, "appearance.json", pid);
                device.stop(pid)?;
                let row = row?;
                let failures = row["failures"].as_array().ok_or("missing failures")?;
                eprintln!(
                    "{flavor} {seed}: {} comparisons; {} refusals: {failures:?}",
                    row["comparisons"],
                    failures.len()
                );
                if seed == "css-snap" {
                    for destination in [100, 300] {
                        let wrong = format!("stage 0 page at {destination}.0 expected 200.0");
                        assert!(failures.iter().any(|failure| failure == &wrong), "{row}");
                    }
                    for stop in [100, 200] {
                        let wrong = format!("stage 0 interrupted flick advances past {stop}.0");
                        assert!(failures.iter().any(|failure| failure == &wrong), "{row}");
                    }
                }
                if expected.is_empty() {
                    assert_eq!(row["comparisons"], 165, "{row}");
                    assert!(failures.is_empty(), "{row}");
                } else {
                    assert!(
                        failures
                            .iter()
                            .filter_map(serde_json::Value::as_str)
                            .any(|failure| failure.starts_with(expected)),
                        "{seed} escaped {row}"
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

fn appearance_source(fixture: &str) -> Result<PathBuf> {
    let source = root().join("target/lane/appearance");
    fs::create_dir_all(&source).map_err(|error| error.to_string())?;
    fs::copy(
        root().join("apps/apple-appearance/app.json"),
        source.join("app.json"),
    )
    .map_err(|error| error.to_string())?;
    let path = source.join("app.contract");
    fs::write(&path, fixture).map_err(|error| error.to_string())?;
    Ok(path)
}

#[path = "appearance/paint.rs"]
mod paint;

#[path = "appearance/glass_buttons.rs"]
mod glass_buttons;

#[path = "appearance/hover.rs"]
mod hover;
