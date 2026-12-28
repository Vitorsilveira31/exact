use super::{check_native_fixture, fs, repo_root, Path, Simulator};
use exact_apple_tool::{build::native_views::local, run, run_swift, strings, Result};

#[test]
#[ignore = "answers the camera prompt on an owned iOS simulator"]
fn scanner_asks_when_active_and_reports_a_refusal() -> Result<()> {
    check_native_fixture(
        "barcode-scanner",
        "../../../modules/packages/barcode-scanner/tests/ticket/app.contract",
        "testScannerPermission",
        include_str!("../../../../modules/packages/barcode-scanner/tests/ticket/Observe.swift"),
    )
}

fn plan(app: &Path) -> exact_plan::Plan {
    plan_for(app, "ios")
}

fn plan_for(app: &Path, target: &str) -> exact_plan::Plan {
    let source = app.join("app.contract");
    let built = contract::compile_path_for_build(&source, Default::default(), Some(target));
    built.unwrap().compiled.0.unwrap().0
}

#[test]
fn barcode_scanner_links_its_provider_and_purpose_only_when_placed() {
    let tests = repo_root().join("modules/packages/barcode-scanner/tests");
    let dir = tests.join("ticket");
    let mut placed = plan(&dir);
    let packages = local::ios(&placed, &dir).unwrap();
    assert!(packages.views && packages.selected() && packages.calls);
    assert_eq!(
        packages.purposes.into_iter().collect::<Vec<_>>(),
        [(
            "NSCameraUsageDescription".into(),
            "Scan the code on a ticket.".into()
        )]
    );
    let listing = tests.join("formats");
    let packages = local::ios(&plan(&listing), &listing).unwrap();
    assert!(packages.calls && !packages.views && packages.purposes.is_empty());
    let hello = contract::compile("component App:\n  view:\n    text \"Hello\"\n").unwrap();
    assert!(!local::ios(&hello, &dir).unwrap().selected());
    let mac = |app: &Path| local::macos(&plan_for(app, "macos"), app).unwrap();
    let scanner = mac(&dir);
    assert!(scanner.calls && scanner.views);
    assert_eq!(
        scanner.purposes["NSCameraUsageDescription"],
        "Scan the code on a ticket."
    );
    assert!(scanner
        .entitlements
        .contains("com.apple.security.device.camera"));
    let names = mac(&listing);
    assert!(
        names.calls && !names.views && names.purposes.is_empty() && names.entitlements.is_empty()
    );
    placed.views[0].extension = placed.views[0].tag;
    assert!(local::ios(&placed, &dir)
        .err()
        .unwrap()
        .contains("Recompile"));
}

/// Each edit removes one rule of the provider; the probe refuses it with the message.
const SEEDS: &[(&str, &str, &str, &str)] = &[
    (
        "BarcodeScanner.swift",
        "active && picture.onScreen ?",
        "active ?",
        "the camera ran outside a window",
    ),
    (
        "BarcodeScanner.swift",
        "else { return camera.stop() }",
        "else { return }",
        "the camera ran while the view was not active",
    ),
    (
        "BarcodeScanner.swift",
        "picture.bounds.contains(",
        "picture.bounds.insetBy(dx: -999, dy: 0).contains(",
        "a code outside the view was reported",
    ),
    (
        "BarcodeScanner.swift",
        "guard allowed else",
        "guard allowed || true else",
        "a refused permission was silent",
    ),
    (
        "BarcodeScanner.swift",
        "facing = props.facing ?? .environment",
        "facing = .environment",
        "the switch asked something of the camera that goes",
    ),
    (
        "BarcodeScanner.swift",
        "if current != nil { camera.set(formats: sightings.formats, torch: torch) }\n      return\n    }",
        "return\n    }\n    camera.set(formats: sightings.formats, torch: torch)",
        "the switch asked something of the camera that goes",
    ),
    (
        "BarcodeScanner.swift",
        "    current = nil\n    failed = false",
        "    failed = false",
        "the camera that goes reported a code",
    ),
    (
        "BarcodeScanner.swift",
        "guard id == current else",
        "guard current != nil else",
        "a late report of the earlier camera counted",
    ),
    (
        "BarcodeScanner.swift",
        "([wanted] + FacingMode.allCases)",
        "[wanted]",
        "a device with one camera did not use it",
    ),
    (
        "BarcodeScanner.swift",
        "    camera.stop()\n    try?",
        "    try?",
        "the camera ran on after it failed",
    ),
    (
        "BarcodeScanner.swift",
        "failed = true",
        "failed = false",
        "other formats did not start a camera that failed",
    ),
    (
        "Sightings.swift",
        "guard corners.count == 4 else { return corners }",
        "",
        "an outline without four corners was turned",
    ),
    (
        "Sightings.swift",
        "area > 0",
        "area > .infinity",
        "the corners of a mirrored code do not run clockwise from the top left",
    ),
    (
        "Formats.swift",
        ".codabar: .codabar, ",
        "",
        "the list of formats is wrong",
    ),
    (
        "Formats.swift",
        "available.filter {",
        "names.keys.filter {",
        "a format that the camera cannot read was searched",
    ),
    (
        "Sightings.swift",
        ".dropFirst().reversed()",
        ".dropFirst().map(\\.self)",
        "the corners do not run clockwise from the top left",
    ),
    (
        "Sightings.swift",
        "$0.value <= Self.absence",
        "$0.value <= Self.absence / 4",
        "a code that stayed in the picture was reported again",
    ),
    (
        "Sightings.swift",
        "$0.value <= Self.absence",
        "$0.value <= Self.absence * 100",
        "a code that came back was not reported",
    ),
    (
        "Sightings.swift",
        "formats.contains(.upcA)",
        "formats.isEmpty",
        "UPC-A did not arrive alone with its 12 digits",
    ),
];

const MAC_SEEDS: &[(&str, &str, &str, &str)] = &[
    (
        "Camera.swift",
        "devices.first(where:",
        "devices.prefix(1).first(where:",
        "the scanner missed a non-default back camera",
    ),
    (
        "BarcodeScanner.swift",
        "guard !available.devices.isEmpty else",
        "guard true else",
        "a missing camera had the wrong reason",
    ),
    (
        "BarcodeScanner.swift",
        "mirrored = direction == .user",
        "mirrored = direction == .environment",
        "a late report of the earlier camera counted",
    ),
    (
        "BarcodeScanner.swift",
        "&& !isHiddenOrHasHiddenAncestor",
        "",
        "a hidden view kept scanning",
    ),
    (
        "BarcodeScanner.swift",
        "visibility = watch(\\.isVisible)",
        "visibility = nil",
        "a hidden window kept scanning",
    ),
    (
        "BarcodeScanner.swift",
        "picture.convertFromLayer(code.box)",
        "code.box.offsetBy(dx: 0, dy: picture.bounds.height - 2 * code.box.midY)",
        "wrong preview bounds",
    ),
    (
        "BarcodeScanner.swift",
        "picture.convertFromLayer($0)",
        "CGPoint(x: $0.x, y: $0.y + 1)",
        "wrong preview corners",
    ),
];

/// The Simulator has no camera, so `FileCamera` reads pictures from a file.
#[test]
#[ignore = "runs the scanner view on an owned iOS simulator"]
fn scanner_reports_the_codes_of_a_picture_once() -> Result<()> {
    scan_picture(false)
}

#[test]
#[ignore = "runs an AppKit camera over a file"]
fn mac_scanner_stops_delivering_codes_when_the_window_closes() -> Result<()> {
    scan_picture(true)
}

fn scan_picture(mac: bool) -> Result<()> {
    let (sdk_name, triple) = if mac {
        ("macosx", "arm64-apple-macos14")
    } else {
        ("iphonesimulator", "arm64-apple-ios17.0-simulator")
    };
    let package = repo_root().join("modules/packages/barcode-scanner");
    let temp = tempfile::tempdir()?;
    let out = temp.path();
    let sdk = run("xcrun", &strings(&["--sdk", sdk_name, "--show-sdk-path"]))?;
    let attach = |app: &str, out: &Path| -> Result<()> {
        let app = package.join("tests").join(app);
        let provider = if mac {
            local::macos(&plan_for(&app, "macos"), &app)?
        } else {
            local::ios(&plan(&app), &app)?
        };
        provider.attach(
            &local::Build {
                out,
                cache: out,
                resources: out,
                sdk: &sdk,
                sdk_name,
                triple,
                has_exact_modules: false,
            },
            &mut vec![],
        )?;
        Ok(())
    };
    // An app that only lists the formats compiles without the view.
    let listing = out.join("formats");
    fs::create_dir(&listing)?;
    attach("formats", &listing)?;
    attach("ticket", out)?;
    let compile = |name: &str, seed: Option<(&str, &str, &str)>| -> Result<std::path::PathBuf> {
        let dir = out.join(name);
        fs::create_dir(&dir)?;
        let mut sources = vec![
            out.join("ExactBarcodeScannerBindings.swift"),
            package.join("tests/FileCamera.swift"),
            package.join("tests/Scanning.swift"),
        ];
        for file in [
            "Camera.swift",
            "BarcodeScanner.swift",
            "Sightings.swift",
            "Formats.swift",
            "SupportedFormats.swift",
        ] {
            let mut text = fs::read_to_string(package.join("swift").join(file))?;
            if file == "BarcodeScanner.swift" {
                text = text.replace("ScannerCamera", "FileCamera");
            }
            if let Some((_, from, to)) = seed.filter(|s| s.0 == file) {
                assert_eq!(text.matches(from).count(), 1, "{from}");
                text = text.replace(from, to);
            }
            sources.push(dir.join(file));
            fs::write(dir.join(file), text)?;
        }
        let probe = dir.join("probe");
        let mut args = strings(&["--sdk", sdk_name, "swiftc", "-parse-as-library"]);
        args.extend(strings(&["-swift-version", "6", "-target"]));
        args.extend(strings(&[triple, "-lExactAppModules"]));
        args.push("-lExactModules".into());
        let text = |path: &Path| path.display().to_string();
        args.extend(["-I".into(), text(out), "-L".into(), text(out)]);
        args.extend(sources.iter().map(|path| text(path)));
        args.extend(["-o".into(), text(&probe)]);
        run_swift(&args, out)?;
        Ok(probe)
    };
    let mut simulator = if mac {
        None
    } else {
        Some(Simulator::named(&format!(
            "barcode-scanner-{}",
            std::process::id()
        ))?)
    };
    let result = (|| -> Result<()> {
        let answer = |probe: &Path| -> Result<std::process::Output> {
            match &simulator {
                Some(device) => device.run_probe(probe),
                None => Ok(std::process::Command::new(probe).output()?),
            }
        };
        let report = answer(&compile("pass", None)?)?;
        assert!(
            report.status.success() && report.stdout.starts_with(b"passed"),
            "{report:?}"
        );
        let extra = if mac { MAC_SEEDS } else { &[] };
        for (index, &(file, from, to, message)) in SEEDS.iter().chain(extra).enumerate() {
            let report = answer(&compile(&index.to_string(), Some((file, from, to)))?)?;
            assert!(
                !report.status.success()
                    && report
                        .stdout
                        .starts_with(format!("FAIL {message}").as_bytes()),
                "{message}: {report:?}"
            );
        }
        Ok(())
    })();
    if let Some(device) = &mut simulator {
        device.delete()?;
    }
    result
}
