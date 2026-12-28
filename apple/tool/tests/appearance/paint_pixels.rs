use super::source;
use exact_apple_tool::{
    build::{self, Options, Product},
    root, run,
    simulator::{simctl, Simulator},
    strings, Result,
};
use serde_json::Value;
use std::{
    fs,
    io::BufReader,
    path::Path,
    time::{Duration, Instant},
};

const SCREENSHOT_ATTEMPTS: usize = 16;
const OLD_PAINT_CUTOFF: Duration = Duration::from_secs(5);

struct Pixels {
    width: usize,
    height: usize,
    channels: usize,
    bytes: Vec<u8>,
}

impl Pixels {
    fn read(path: &Path) -> Result<Self> {
        let file = fs::File::open(path).map_err(|e| e.to_string())?;
        let mut decoder = png::Decoder::new(BufReader::new(file));
        decoder.set_transformations(png::Transformations::EXPAND | png::Transformations::STRIP_16);
        let mut reader = decoder.read_info().map_err(|e| e.to_string())?;
        let mut bytes = vec![0; reader.output_buffer_size().unwrap()];
        let frame = reader.next_frame(&mut bytes).map_err(|e| e.to_string())?;
        let channels = match frame.color_type {
            png::ColorType::Rgb => 3,
            png::ColorType::Rgba => 4,
            other => return Err(format!("unexpected screenshot format {other:?}").into()),
        };
        Ok(Self {
            width: frame.width as usize,
            height: frame.height as usize,
            channels,
            bytes,
        })
    }

    fn rgb(&self, x: usize, y: usize) -> &[u8] {
        assert!(x < self.width && y < self.height);
        let offset = (y * self.width + x) * self.channels;
        &self.bytes[offset..offset + 3]
    }
}

// Without any styled views the product omits APPEARANCE. That must leave
// the clear half of a Metal surface showing the page behind it.
#[test]
#[ignore = "compares both halves of a GPU canvas against the Simulator window"]
fn a_surface_preserves_alpha_without_appearance_styles() -> Result<()> {
    let fixture = root().join("apps/surface-meter");
    let app = tempfile::tempdir()?;
    let dir = app.path();
    fs::copy(fixture.join("app.json"), dir.join("app.json"))?;
    let surface = root().join("gpu/surface");
    fs::write(
        dir.join("Cargo.toml"),
        format!(
            "[package]\nname = \"meter-view\"\nversion = \"0.1.0\"\nedition = \"2024\"\n\
             [dependencies]\nexact-gpu-surface = {{ path = {surface:?} }}\n"
        ),
    )?;
    fs::create_dir(dir.join("src"))?;
    fs::copy(fixture.join("src/bar.wgsl"), dir.join("src/bar.wgsl"))?;
    let meter = fs::read_to_string(fixture.join("src/lib.rs"))?;
    fs::write(
        dir.join("src/lib.rs"),
        meter.replace("gpu.pass([0.8, 0.8, 0.8, 1.0]", "gpu.pass([0.0; 4]"),
    )?;
    let source = dir.join("app.contract");
    fs::write(
        &source,
        r#"component App:
  view:
    column padding=24:
      canvas surface=meter(level=0.5) width="100%" height=80
"#,
    )?;
    let options = Options {
        simulator: true,
        development: true,
        reference: false,
    };
    let product = build::build_app_from(options, "surface-alpha", &source)?;
    let mut device = Simulator::named(&format!("surface-alpha-{}", std::process::id()))?;
    simctl(&["ui", &device.id, "appearance", "light"])?;
    device.install(&product)?;
    let capture = dir.join("surface-alpha.png");
    let file = capture.to_str().ok_or("screenshot path is not UTF-8")?;
    let pid = device.start(&product, &[])?;
    for _ in 0..SCREENSHOT_ATTEMPTS {
        simctl(&["io", &device.id, "screenshot", file])?;
        let screen = Pixels::read(&capture)?;
        let w = screen.width;
        // Wait for a row through the green bar, clear half and white padding.
        for y in screen.height / 10..screen.height / 3 {
            let bar = screen.rgb(w / 4, y);
            let padding = screen.rgb(w / 32, y);
            if bar[1] > 150 && bar[0] < 80 && bar[2] < 130 && padding == [255; 3] {
                let clear = screen.rgb(w * 3 / 4, y);
                assert_eq!(clear, padding, "solid {bar:?}, clear {clear:?}");
                device.stop(pid)?;
                return device.delete();
            }
        }
    }
    Err("The Simulator never presented the green half of the meter".into())
}

fn capture(
    simulator: &mut Simulator,
    product: &Product,
    label: &str,
    args: &[&str],
) -> Result<(Value, Pixels)> {
    let docs = simulator.documents(product)?;
    let delayed = args
        .iter()
        .any(|arg| matches!(*arg, "delays-paint-frame" | "releases-paint-early"));
    let release_frame = docs.join("release-paint-frame");
    for name in [
        "appearance.json",
        "paint-committed.json",
        "release-paint-frame",
    ] {
        let file = docs.join(name);
        if file.exists() {
            fs::remove_file(file).map_err(|e| e.to_string())?;
        }
    }
    let pid = simulator.start(
        product,
        &[
            &[
                "--appearance-suite",
                "--paint-census",
                "--tree",
                "paint-committed.json",
            ],
            args,
        ]
        .concat(),
    )?;
    let result = (|| -> Result<_> {
        let row = simulator.tree_in(&docs, "appearance.json", pid)?;
        if !row["kinds"]["Plain"]["frame"].is_array() {
            return Err(format!("expected the paint fixture's Plain frame, read {row}").into());
        }
        // The tree records the commit. The screenshot confirms the paint.
        simulator.tree_in(&docs, "paint-committed.json", pid)?;
        let plain = Region::read(&row, "Plain");
        let path = root()
            .join("target/skelios/evidence")
            .join(format!("paint-{label}.png"));
        let path_arg = path.to_str().ok_or("paint screenshot path is not UTF-8")?;
        let start = Instant::now();
        let mut slowest = Duration::ZERO;
        let mut blank_capture = None;
        for attempt in 1..=SCREENSHOT_ATTEMPTS {
            let before = Instant::now();
            simctl(&["io", &simulator.id, "screenshot", path_arg])
                .map_err(|error| format!("{label}: screenshot {attempt} failed: {error}"))?;
            slowest = slowest.max(before.elapsed());
            let pixels = Pixels::read(&path)?;
            if plain.is_presented(&pixels) {
                if delayed && blank_capture.is_none() {
                    return Err(format!("{label}: paint appeared before a completed blank capture beyond the old cutoff").into());
                }
                eprintln!(
                    "{label}: Plain paint in {attempt} screenshots after {:?}, slowest {slowest:?}",
                    start.elapsed()
                );
                return Ok((row, pixels));
            }
            let elapsed = start.elapsed();
            if delayed && blank_capture.is_none() && elapsed >= OLD_PAINT_CUTOFF {
                fs::write(&release_frame, []).map_err(|error| error.to_string())?;
                blank_capture = Some(attempt);
                eprintln!(
                    "{label}: capture {attempt} was blank at {elapsed:?}; released the frame"
                );
            }
            if attempt < SCREENSHOT_ATTEMPTS {
                std::thread::sleep(Duration::from_millis(500));
            }
        }
        Err(format!(
            "{label}: screenshot never showed the Plain fixture paint after {SCREENSHOT_ATTEMPTS} completed captures in {:?}, slowest {slowest:?}",
            start.elapsed()
        ).into())
    })();
    simulator.stop(pid)?;
    result
}

struct Region {
    x: usize,
    y: usize,
    w: usize,
    h: usize,
}

impl Region {
    fn is_presented(&self, pixels: &Pixels) -> bool {
        pixels.rgb(self.x + self.w / 2, self.y + self.h / 2) == [0x15, 0x3f, 0x6a]
    }

    fn read(record: &Value, label: &str) -> Self {
        let scale = record["scale"]
            .as_f64()
            .expect("no screen scale from fixture");
        let points = &record["kinds"][label]["frame"];
        let [x, y, w, h] = [0, 1, 2, 3].map(|i| {
            let p = points[i].as_f64().expect("no frame coordinate") * scale;
            assert!(
                p >= 1.0 && (p - p.round()).abs() < 0.001,
                "{label}: {points}"
            );
            p.round() as usize
        });
        Self { x, y, w, h }
    }
}

#[test]
fn a_blank_capture_has_no_plain_paint() {
    let plain = Region {
        x: 0,
        y: 0,
        w: 1,
        h: 1,
    };
    let mut pixels = Pixels {
        width: 1,
        height: 1,
        channels: 3,
        bytes: vec![0; 3],
    };
    assert!(
        !plain.is_presented(&pixels),
        "the blank launch frame escaped"
    );
    pixels.bytes.copy_from_slice(&[0x15, 0x3f, 0x6a]);
    assert!(plain.is_presented(&pixels));
}

fn on_corner_aa(
    x: f64,
    y: f64,
    region: &Region,
    radius: f64,
    border: f64,
    corner_bits: u8,
) -> bool {
    if radius == 0.0 {
        return false;
    }
    let right = x > region.w as f64 / 2.0;
    let bottom = y > region.h as f64 / 2.0;
    let bit = u8::from(right) + 2 * u8::from(bottom);
    if corner_bits & (1 << bit) == 0 {
        return false;
    }
    let x = if right { region.w as f64 - x } else { x };
    let y = if bottom { region.h as f64 - y } else { y };
    let curve = (x - radius).hypot(y - radius);
    // The masked border antialiases each side's diagonal cut separately.
    let join = border > 0.0
        && (radius - border..radius).contains(&curve)
        && (x - y).abs() <= std::f64::consts::FRAC_1_SQRT_2;
    x <= radius
        && y <= radius
        && (join
            || (curve - radius).abs() <= 1.0
            || (border > 0.0 && (curve - (radius - border)).abs() <= 1.0))
}

fn compare(masked: &(Value, Pixels), actual: &(Value, Pixels), publication: &str) -> Vec<String> {
    let mut failures = Vec::new();
    assert_eq!(masked.0["scale"], actual.0["scale"]);
    let scale = masked.0["scale"].as_f64().unwrap();
    for (label, radius, border, corners) in [
        ("Plain", 0.0, 0.0, 0),
        ("Circular", 12.0, 0.0, 15),
        ("Uniform border", 12.0, 2.0, 15),
        ("Two corners", 12.0, 0.0, 9),
        ("Separator", 0.0, 0.0, 0),
        ("Scaled radius", 24.0, 0.0, 15),
        ("Scaled uneven ring", 24.0, 0.0, 15),
        ("Rounded pill", 25.0, 0.0, 15),
        ("Bordered rounded pill", 25.0, 2.0, 15),
        ("Short pill", 16.0, 0.0, 15),
        ("Bordered short pill", 16.0, 2.0, 15),
        ("Circle", 22.0, 0.0, 15),
        ("Bordered circle", 22.0, 2.0, 15),
        ("Scaled circle", 22.0, 0.0, 15),
        ("Bordered scaled circle", 22.0, 2.0, 15),
        ("Overlapping square bands", 0.0, 0.0, 0),
    ] {
        let record = &masked.0["kinds"][label]["frame"];
        assert_eq!(record, &actual.0["kinds"][label]["frame"], "{label}");
        let region = Region::read(&masked.0, label);
        if label == "Overlapping square bands" {
            assert_eq!(region.h, (10.0 * scale) as usize, "{record}");
        }
        let centre = masked
            .1
            .rgb(region.x + region.w / 2, region.y + region.h / 2);
        assert_ne!(
            centre,
            masked.1.rgb(region.x - 1, region.y + region.h / 2),
            "{label} paint missing"
        );
        let mut max = 0;
        let mut different = 0;
        let mut defect = 0;
        // The short pill's outer curve meets the flat border nearly tangent to a pixel row.
        // UIKit and the masked path use different coverage there.
        let corner_delta = match (label, border > 0.0) {
            ("Bordered short pill", _) => 88,
            (_, true) => 80,
            (_, false) => 64,
        };
        for y in region.y - 1..=region.y + region.h {
            for x in region.x - 1..=region.x + region.w {
                let delta = masked
                    .1
                    .rgb(x, y)
                    .iter()
                    .zip(actual.1.rgb(x, y))
                    .map(|(a, b)| a.abs_diff(*b))
                    .max()
                    .unwrap();
                if delta == 0 {
                    continue;
                }
                max = max.max(delta);
                different += 1;
                let local_x = x as f64 + 0.5 - region.x as f64;
                let local_y = y as f64 + 0.5 - region.y as f64;
                if !on_corner_aa(
                    local_x,
                    local_y,
                    &region,
                    radius * scale,
                    border * scale,
                    corners,
                ) || delta > corner_delta
                {
                    defect += 1;
                }
            }
        }
        let result = format!("{publication} {label}: max channel delta {max}, {different} differing pixels, {defect} outside corner anti-aliasing tolerance");
        eprintln!("{result}");
        if defect > 0 {
            failures.push(result);
        }
    }
    failures
}

#[test]
#[ignore = "compares rendered native and masked box pixels on an owned simulator"]
fn simple_box_pixels_match_the_masked_path() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    super::super::hourly::catalogue(true)?;
    let mut device =
        Simulator::named_for_automation(&format!("paint-pixels-{}", std::process::id()))?;
    run(
        "xcrun",
        &strings(&["simctl", "ui", &device.id, "appearance", "light"]),
    )?;
    let source = source()?;
    let development = Options {
        simulator: true,
        development: true,
        reference: false,
    };
    let dev = build::build_app_from(development, "apple-appearance", &source)?;
    device.install(&dev)?;
    // A fresh simulator cannot show pixels from an earlier launch of this app.
    let Err(refusal) = capture(
        &mut device,
        &dev,
        "withheld-frame",
        &["--applier-seed", "withholds-paint-frame"],
    ) else {
        panic!("the withheld-frame fixture supplied Plain paint");
    };
    let refusal = refusal.to_string();
    assert!(
        refusal.starts_with(&format!(
            "withheld-frame: screenshot never showed the Plain fixture paint after {SCREENSHOT_ATTEMPTS} completed captures"
        )),
        "{refusal}"
    );
    eprintln!("{refusal}");
    let Err(refusal) = capture(
        &mut device,
        &dev,
        "early-frame",
        &["--applier-seed", "releases-paint-early"],
    ) else {
        panic!("the early frame escaped the completed-blank assertion");
    };
    assert!(
        refusal
            .to_string()
            .starts_with("early-frame: paint appeared before a completed blank capture"),
        "{refusal}"
    );
    eprintln!("{refusal}");
    capture(
        &mut device,
        &dev,
        "delayed-frame",
        &["--applier-seed", "delays-paint-frame"],
    )?;
    let masked = capture(
        &mut device,
        &dev,
        "masked",
        &["--applier-seed", "always-masks-paint"],
    )?;
    let actual = capture(&mut device, &dev, "development", &[])?;
    let flattened = capture(
        &mut device,
        &dev,
        "flattened",
        &["--applier-seed", "flattens-corners"],
    )?;
    let rejected = compare(&masked, &flattened, "flattened");
    let escaped_ring = capture(
        &mut device,
        &dev,
        "unmasked-scaled-ring",
        &["--applier-seed", "unmasks-scaled-ring"],
    )?;
    let overlapping_bands = capture(
        &mut device,
        &dev,
        "overlapping-bands",
        &["--applier-seed", "overlaps-opposite-border"],
    )?;
    let release = build::build_app_from(
        Options {
            development: false,
            ..development
        },
        "apple-appearance",
        &source,
    )?;
    device.install(&release)?;
    let published = capture(&mut device, &release, "release", &[])?;
    // Overwrite the paint product as a competing build could without the lease.
    let hover = build::build_app_from(
        development,
        "apple-appearance",
        &super::super::hover::styled_hover_source()?,
    )?;
    assert_eq!(dev.bundle, hover.bundle);
    device.install(&dev)?;
    let Err(refusal) = capture(&mut device, &dev, "overwritten", &[]) else {
        panic!("the overwritten paint product supplied a paint census");
    };
    let refusal = refusal.to_string();
    assert!(
        refusal.contains("expected the paint fixture's Plain frame")
            && refusal.contains(r#""kinds":{}"#),
        "{refusal}"
    );
    eprintln!("hover overwrote the paint bundle: {refusal}");
    let mut failures = compare(&masked, &actual, "development");
    failures.extend(compare(&masked, &published, "release"));
    device.delete()?;
    assert!(failures.is_empty(), "{}", failures.join("\n"));
    assert_eq!(rejected.len(), 13, "{rejected:?}");
    let rejected = compare(&masked, &escaped_ring, "unmasked ring");
    assert_eq!(rejected.len(), 1, "{rejected:?}");
    assert!(rejected[0].starts_with("unmasked ring Scaled uneven ring:"));
    let rejected = compare(&masked, &overlapping_bands, "overlapping bands");
    assert_eq!(rejected.len(), 1, "{rejected:?}");
    assert!(rejected[0].starts_with("overlapping bands Overlapping square bands:"));
    Ok(())
}

#[derive(Clone, Copy, Debug, Default)]
struct GlyphInk {
    dark: usize,
    edge: usize,
    total: usize,
}

fn check_blurred_glyphs(image: &Pixels) -> std::result::Result<(), String> {
    let mut samples = [GlyphInk::default(); 8];
    let mut fills = [[0usize; 2]; 2];
    let edges = [image.height / 3, image.height / 2, image.height * 2 / 3];
    for y in image.height / 10..image.height * 19 / 20 {
        let row = edges.partition_point(|&edge| y >= edge);
        for x in 0..image.width {
            let half = usize::from(x >= image.width / 2);
            let ink = &mut samples[2 * row + half];
            let rgb = image.rgb(x, y);
            let shade = rgb[0];
            // The red indicators leave the red channel white for the glyph comparison.
            if shade >= 224 && rgb[1] < 224 {
                fills[half][usize::from(rgb[1] >= 32)] += 1;
            }
            ink.total += usize::from(255 - shade);
            ink.dark += usize::from(shade < 32);
            ink.edge += usize::from((32..224).contains(&shade));
        }
    }
    if fills[1][0] <= 100 || fills[0][1] <= 100 || fills[0][1] <= 2 * fills[1][1] {
        return Err(format!("expected blurred and sharp fills: {fills:?}"));
    }
    let [tight, regular, blur, sharp, filled, cleared, reset, plain] = samples;
    let blurred = |ink: GlyphInk, reference: GlyphInk| {
        reference.dark > 100 && ink.edge > 100 && ink.edge > 2 * reference.edge
    };
    // Blur redistributes the ink. Cropping to a tight line loses accents and descenders.
    if !blurred(tight, regular) || tight.total.abs_diff(regular.total) >= regular.total / 20 {
        return Err(format!(
            "expected the full line blurred: {tight:?}, {regular:?}"
        ));
    }
    // A label that stayed blurred can have the same total ink as the sharp reference.
    if plain.dark < 100
        || reset.dark.abs_diff(plain.dark) > plain.dark / 5
        || reset.edge.abs_diff(plain.edge) > plain.edge / 5
        || reset.total.abs_diff(plain.total) >= plain.total / 50
    {
        return Err(format!(
            "clearing blur changed the line: {reset:?}, {plain:?}"
        ));
    }
    if !blurred(blur, sharp) || !blurred(filled, sharp) || cleared.dark + cleared.edge != 0 {
        return Err(format!(
            "expected blurred, sharp, filled and cleared labels: {samples:?}"
        ));
    }
    Ok(())
}

#[test]
#[ignore = "compares blurred and sharp glyphs and fills on an owned simulator"]
fn foreground_blur_reaches_the_core_text_renderer() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    let glyph = include_str!("blur.contract");
    // Justifying one paragraph selects Core Text for the whole product.
    let plain = glyph.replace(" text-align=\"justify\"", "");
    let mut device =
        Simulator::named_for_automation(&format!("glyph-blur-{}", std::process::id()))?;
    let capture = tempfile::tempdir().map_err(|err| err.to_string())?;
    let path = capture.path().join("screen.png");
    for (tier2, fixture) in [(false, plain.as_str()), (true, glyph)] {
        let plan = contract::compile(fixture).unwrap();
        assert_eq!(exact_apple_tool::selection::needs_tier2_text(&plan), tier2);
        let source = super::paint_source(fixture)?;
        let options = Options {
            simulator: true,
            development: false,
            reference: false,
        };
        let product = build::build_app_from(options, "glyph-blur", &source)?;
        device.install(&product)?;
        let pid = device.start(&product, &[])?;
        let mut result = Err("no screenshot".to_owned());
        for _ in 0..SCREENSHOT_ATTEMPTS {
            simctl(&["io", &device.id, "screenshot", &path.to_string_lossy()])?;
            result = check_blurred_glyphs(&Pixels::read(&path)?);
            if result.is_ok() {
                break;
            }
        }
        device.stop(pid)?;
        result.map_err(|why| format!("Tier 2 = {tier2}: {why}"))?;
    }
    device.delete()
}

#[test]
#[ignore = "checks the presented alpha of a label and a filtered subtree on an iOS simulator"]
fn alpha_shadows_follow_glyphs_and_filtered_children() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    let source = super::paint_source(
        r##"component App:
  view:
    column height="100%" justify-content="center" align-items="center" gap=48 background-color="#ffffff":
      column width=120 height=60 filter="drop-shadow(0 36px blue)":
        column width=60 height=20 filter="drop-shadow(36px 0 red)":
          view width=20 height=20 background-color="#000000"
      text "88" href="/next" font-size=40 color="#ffffff" background-color="#ffffff" text-shadow="0 4px #00ff00"
      text "7" width=60 height=32 color="#ffffff" background-color="#ffffff" border-radius=4 filter="drop-shadow(72px 0 #ff00ff)"
"##,
    )?;
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "alpha-shadows",
        &source,
    )?;
    let mut device =
        Simulator::named_for_automation(&format!("alpha-shadows-{}", std::process::id()))?;
    device.install(&product)?;
    let pid = device.start(&product, &[])?;
    let path = source.with_extension("png");
    let mut counts = [0usize; 4];
    for _ in 0..SCREENSHOT_ATTEMPTS {
        simctl(&["io", &device.id, "screenshot", &path.to_string_lossy()])?;
        let image = Pixels::read(&path)?;
        counts.fill(0);
        let mut green = (image.height, 0);
        for y in (image.height / 4..image.height * 3 / 4).step_by(3) {
            for x in (image.width / 8..image.width * 7 / 8).step_by(3) {
                let rgb = image.rgb(x, y);
                if rgb[0] > 200 && rgb[1] < 100 && rgb[2] > 200 {
                    counts[3] += 1;
                }
                for i in 0..3 {
                    if rgb[i] > 200 && rgb[(i + 1) % 3] < 100 && rgb[(i + 2) % 3] < 100 {
                        counts[i] += 1;
                        if i == 1 {
                            green = (green.0.min(y), y);
                        }
                    }
                }
            }
        }
        // The second filter casts both the child and its red shadow.
        // The green shadow must extend through the digits, beyond a four-point stripe.
        // The last filter must see the whole rounded background of the label.
        if counts[3] > 1500
            && (100..600).contains(&counts[0])
            && counts[1] > 40
            && green.1 > green.0 + 20
            && counts[2] > counts[0] * 3 / 2
        {
            eprintln!("Red, green, blue and magenta pixel samples {counts:?}");
            device.stop(pid)?;
            return device.delete();
        }
    }
    Err(
        format!("expected one red child, green glyphs, two blue children and a magenta label, got {counts:?}")
            .into(),
    )
}

/// The share of its bounding box that a colour covers. A faded colour is at most half as bright.
fn coverage(image: &Pixels, lit: [bool; 3], faded: bool) -> f64 {
    let (mut count, mut low, mut high) = (0, (usize::MAX, usize::MAX), (0, 0));
    for y in image.height / 8..image.height * 7 / 8 {
        for x in 0..image.width {
            let rgb = image.rgb(x, y);
            if (0..3).all(|i| (rgb[i] > 40) == lit[i] && (!faded || rgb[i] < 160)) {
                count += 1;
                low = (low.0.min(x), low.1.min(y));
                high = (high.0.max(x), high.1.max(y));
            }
        }
    }
    if count == 0 {
        return 0.0;
    }
    count as f64 / ((high.0 - low.0 + 1) * (high.1 - low.1 + 1)) as f64
}

#[test]
#[ignore = "measures the rendered rings of see-through boxes on an iOS simulator"]
fn outer_shadows_stop_at_the_border_of_their_box() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    let source = super::paint_source(
        r##"keyframes dim:
  from opacity=0.5
  to opacity=0.5

component App:
  state taps = 0
  action tap:
    taps = taps + 1
  view:
    column height="100%" justify-content="center" align-items="center" gap=48 background-color="#000000":
      view width=100 height=60 box-shadow="0 0 0 10px #ff0000"
      view width=100 height=60 opacity=0.5 background-color="#000000" box-shadow="0 0 0 10px #00ff00"
      view width=100 height=60 background-color="#000000" box-shadow="0 0 0 10px #0000ff" animation="dim 100ms linear forwards"
      button width=100 height=60 aria-label="Off" press=tap disabled=true background-color="#000000" box-shadow="0 0 0 10px #ffff00"
"##,
    )?;
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "outer-shadows",
        &source,
    )?;
    let mut device =
        Simulator::named_for_automation(&format!("outer-shadows-{}", std::process::id()))?;
    device.install(&product)?;
    let pid = device.start(&product, &[])?;
    let path = source.with_extension("png");
    let mut rings = [0.0; 4];
    for _ in 0..SCREENSHOT_ATTEMPTS {
        simctl(&["io", &device.id, "screenshot", &path.to_string_lossy()])?;
        let image = Pixels::read(&path)?;
        // A disabled button that draws its own box fades like the two boxes before it.
        rings = [
            ([true, false, false], false),
            ([false, true, false], true),
            ([false, false, true], true),
            ([true, true, false], true),
        ]
        .map(|(lit, faded)| coverage(&image, lit, faded));
        // A 10-point ring covers 3,600 of the 120 by 80 points that it spans.
        if rings.iter().all(|ring| (ring - 0.375).abs() < 0.01) {
            eprintln!("Red, green, blue and yellow rings cover {rings:?}");
            device.stop(pid)?;
            return device.delete();
        }
        std::thread::sleep(Duration::from_millis(500));
    }
    Err(format!("expected four hollow rings, their colours cover {rings:?}").into())
}

/// The left, top, right and bottom edge of the blue box in one fifth of the screen, and the red
/// pixels beyond each edge on the two lines through its centre.
fn box_and_ring(image: &Pixels, lane: usize) -> Option<([usize; 4], [usize; 4])> {
    let width = image.width / 5;
    let (xs, ys) = (
        lane * width..(lane + 1) * width,
        image.height / 8..image.height * 7 / 8,
    );
    let lit = |x, y, channel| (0..3).all(|i| (image.rgb(x, y)[i] > 128) == (i == channel));
    let mut found: Option<[usize; 4]> = None;
    for y in ys.clone() {
        for x in xs.clone().filter(|&x| lit(x, y, 2)) {
            let e = found.get_or_insert([x, y, x, y]);
            *e = [e[0].min(x), e[1].min(y), e[2].max(x), e[3].max(y)];
        }
    }
    let edges = found?;
    let (x, y) = ((edges[0] + edges[2]) / 2, (edges[1] + edges[3]) / 2);
    let row = |side: std::ops::Range<usize>| side.filter(|&x| lit(x, y, 0)).count();
    let column = |side: std::ops::Range<usize>| side.filter(|&y| lit(x, y, 0)).count();
    let ring = [
        row(xs.start..edges[0]),
        column(ys.start..edges[1]),
        row(edges[2] + 1..xs.end),
        column(edges[3] + 1..ys.end),
    ];
    Some((edges, ring))
}

/// A negative delay starts each transition halfway, and its length holds it there for a capture.
/// The fourth shadow gets wider while its box grows, and the last box is see-through. The boxes
/// scroll while they are held. With Reduce Motion each box and its shadow are at the end at once.
#[test]
#[ignore = "measures the rendered shadows of moving boxes on an iOS simulator"]
fn outer_shadows_follow_a_box_in_transition() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    let source = super::paint_source(
        r##"component App:
  state moved = false
  state wide = false
  task start mount:
    after(300, move)
  task later mount:
    after(600, widen)
  action move:
    moved = true
  action widen:
    wide = true
  view:
    scroll height="100%" background-color="#000000" scrollTop=(wide ? 60 : 0):
      row height=1400 padding-top=200:
        column width="20%" height=400 align-items="center":
          view width=20 height=20 background-color="#0000ff" box-shadow="0 0 0 6px #ff0000" translate=(moved ? "0px 200px" : "0px 0px") transition="translate 2000s linear -1000s"
        column width="20%" height=400 align-items="center":
          view width=20 height=20 background-color="#0000ff" box-shadow="0 0 0 6px #ff0000" scale=(moved ? 2 : 1) transition="scale 2000s linear -1000s"
        column width="20%" height=400 align-items="center":
          view width=20 height=20 background-color="#0000ff" box-shadow="0 0 0 6px #ff0000" rotate=(moved ? "90deg" : "0deg") transition="rotate 2000s linear -1000s"
        column width="20%" height=400 align-items="center":
          view width=20 height=(moved ? 300 : 20) background-color="#0000ff" box-shadow=(wide ? "0 0 0 12px #ff0000" : "0 0 0 6px #ff0000") transition="height 2000s linear -1000s"
        column width="20%" height=400 align-items="center" padding-top=(moved ? 200 : 0):
          view width=(moved ? 40 : 20) height=(moved ? 100 : 20) background-color="#0000fffe" box-shadow="0 0 0 6px #ff0000" -exact-layout-transition="2000s linear -1000s"
"##,
    )?;
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "moving-shadows",
        &source,
    )?;
    let mut device =
        Simulator::named_for_automation(&format!("moving-shadows-{}", std::process::id()))?;
    device.install(&product)?;
    let path = source.with_extension("png");
    // The width of each ring and the height of its box. Halfway, the third box stands on a corner.
    let corner = 2f64.sqrt();
    let held = [
        (6.0, 20.0),
        (9.0, 30.0),
        (6.0 * corner, 20.0 * corner),
        (12.0, 160.0),
        (6.0, 60.0),
    ];
    let ended = [
        (6.0, 20.0),
        (12.0, 40.0),
        (6.0, 20.0),
        (12.0, 300.0),
        (6.0, 100.0),
    ];
    for (reduced, due) in [("NO", held), ("YES", ended)] {
        let domain = "com.apple.Accessibility";
        let setting = [domain, "ReduceMotionEnabled", "-bool", reduced];
        simctl(&[&["spawn", &device.id, "defaults", "write"], &setting[..]].concat())?;
        let pid = device.start(&product, &[])?;
        let (mut seen, mut follows) = ([None; 5], false);
        for _ in 0..SCREENSHOT_ATTEMPTS {
            simctl(&["io", &device.id, "screenshot", &path.to_string_lossy()])?;
            let image = Pixels::read(&path)?;
            seen = [0, 1, 2, 3, 4].map(|lane| box_and_ring(&image, lane));
            let point = seen[0].map_or(1.0, |(first, _)| (first[2] - first[0] + 1) as f64 / 20.0);
            follows = (0..5).all(|lane| {
                let (width, height) = due[lane];
                // A slow machine captures late. Allow a twentieth of the remaining growth.
                let late = (ended[lane].1 - height) / 20.0;
                seen[lane].is_some_and(|(edges, ring)| {
                    let tall = (edges[3] - edges[1] + 1) as f64 / point;
                    (tall - height).abs() < 1.0 + late.abs()
                        && ring
                            .iter()
                            .all(|&side| (side as f64 / point - width).abs() < 1.0)
                })
            });
            if follows {
                break;
            }
            std::thread::sleep(Duration::from_millis(500));
        }
        eprintln!("Reduce Motion {reduced}, edges of each box and width of its ring: {seen:?}");
        if !follows {
            return Err("a shadow left its box".into());
        }
        device.stop(pid)?;
    }
    device.delete()
}

/// Each box is held halfway through a transition, above a still box of the size it has then. The
/// fourth one closes, and its transition is the only one that also changes the width. The fifth and sixth
/// change their opacity on the way, so the paint of one leaves the view and that of the other joins.
#[test]
#[ignore = "measures gradients and inset shadows in moving boxes on an iOS simulator"]
fn gradients_and_inset_shadows_follow_a_box_in_transition() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    let lines = "linear-gradient(45deg, rgba(255,0,0,0.6), rgba(0,0,255,0.6)), radial-gradient(circle, #ffff00, #0000ff)";
    let turned = "repeating-linear-gradient(45deg, rgba(255,0,0,0.6) 5px, rgba(0,0,255,0.6) 25px, rgba(255,0,0,0.6) 45px), conic-gradient(from 30deg at 50% 40%, #ffff00, #0000ff, #ffff00)";
    let ring = "box-shadow=\"inset 0 0 0 8px #00ff00\"";
    let height = "transition=\"height 2000s linear -1000s\"";
    // The first and the last size of each box, its paint and its transition.
    let boxes = [
        (
            [40, 60],
            [40, 240],
            format!("background-image=\"{lines}\""),
            height,
        ),
        (
            [40, 240],
            [40, 60],
            format!("background-color=\"#404040\" border-radius=12 {ring}"),
            height,
        ),
        // The nested layers must cover the larger box until the shrink finishes.
        (
            [40, 240],
            [40, 60],
            format!("border-width=2 border-style=\"solid\" border-color=\"#ffffff\" opacity=0.5 background-image=\"{turned}\""),
            height,
        ),
        (
            [60, 240],
            [20, 0],
            "background-image=\"linear-gradient(#ff0000, #0000ff)\"".to_owned(),
            "-exact-layout-transition=\"2000s linear -1000s\"",
        ),
        (
            [40, 60],
            [40, 240],
            "border-width=2 border-style=\"solid\" border-color=\"#ffffff\" opacity=(later ? 1 : 0.5) background-color=\"#0000ff\"".to_owned(),
            height,
        ),
        (
            [40, 60],
            [40, 240],
            "border-width=2 border-style=\"solid\" border-color=\"#ffffff\" opacity=(later ? 0.5 : 1) background-color=\"#0000ff\"".to_owned(),
            height,
        ),
        // A 48px stop moves from 80% to 20%. Halfway through the transition it is at 50%.
        (
            [40, 60],
            [40, 240],
            r#"background-image="linear-gradient(red 48px, blue 48px)""#.to_owned(),
            height,
        ),
        // A new declaration takes effect at once, even if both declarations use px.
        (
            [40, 60],
            [40, 240],
            r#"background-image=(moved ? "linear-gradient(red 180px, blue 180px)" : "linear-gradient(red 15px, blue 15px)")"#.to_owned(),
            height,
        ),
    ];
    let row = |moves: bool| {
        let mut lanes = String::from("      row height=250:\n");
        for (from, to, paint, motion) in &boxes {
            let size = [0, 1].map(|axis| match (from[axis], to[axis]) {
                (from, to) if moves && from != to => format!("(moved ? {to} : {from})"),
                (from, to) => ((from + to) / 2).to_string(),
            });
            let motion = if moves { motion } else { "" };
            let paint = if moves {
                paint.clone()
            } else {
                paint.replace("48px", "50%").replace("180px", "75%")
            };
            lanes += &format!("        column width=\"12.5%\" height=250 align-items=\"center\" justify-content=\"{}\":\n          view width={} height={} box-sizing=\"border-box\" {paint} {motion}:\n            box width=1 height=1\n", if paint.contains("later") { "center" } else { "flex-start" }, size[0], size[1]);
        }
        lanes
    };
    let source = super::paint_source(&format!(
        "component App:\n  state moved = false\n  state later = false\n  task start mount:\n    after(300, move)\n  task next mount:\n    after(900, change)\n  action move:\n    moved = true\n  action change:\n    later = true\n  view:\n    column height=\"100%\" background-color=\"#000000\" padding-top=100:\n{}{}",
        row(true),
        row(false),
    ))?;
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "moving-gradients",
        &source,
    )?;
    let mut device =
        Simulator::named_for_automation(&format!("moving-gradients-{}", std::process::id()))?;
    device.install(&product)?;
    let pid = device.start(&product, &[])?;
    let path = source.with_extension("png");
    let mut differs = [0; 8];
    for _ in 0..SCREENSHOT_ATTEMPTS {
        simctl(&["io", &device.id, "screenshot", &path.to_string_lossy()])?;
        let image = Pixels::read(&path)?;
        let lit = |x, y| image.rgb(x, y).iter().any(|&channel| channel > 40);
        // The app fades in at launch, and the opacity changes after the resize starts. The fourth
        // box then has pure red, and the fifth one is opaque blue.
        let full = |lane: usize, channel: usize| {
            let x = image.width * (2 * lane + 1) / 16;
            (0..image.height).any(|y| image.rgb(x, y)[channel] > 240)
        };
        if !full(3, 0) || !full(4, 2) {
            std::thread::sleep(Duration::from_millis(250));
            continue;
        }
        // The still boxes stand in the lower half, below the first black row above them.
        let x = image.width / 16;
        let Some(low) = (0..image.height * 3 / 4).rev().find(|&y| lit(x, y)) else {
            continue;
        };
        let Some(gap) = (0..low).rev().find(|&y| !lit(x, y)) else {
            continue;
        };
        let (still, tall) = (gap + 1, low - gap);
        // A row is 250 points high, and the first box 150.
        let Some(live) = still.checked_sub((tall * 250 + 75) / 150) else {
            continue;
        };
        differs = std::array::from_fn(|lane| {
            let xs = lane * image.width / 8..(lane + 1) * image.width / 8;
            (0..tall * 240 / 150)
                .flat_map(|y| xs.clone().map(move |x| (x, y)))
                .filter(|&(x, y)| {
                    let (a, b) = (image.rgb(x, live + y), image.rgb(x, still + y));
                    a.iter().zip(b).any(|(a, b)| a.abs_diff(*b) > 40)
                })
                .count()
        });
        // Halfway is a moment, so an edge can be a pixel off. The smallest box has 43,200 pixels.
        if differs.iter().all(|&count| count < 1500) {
            eprintln!("Pixels of each moving box that differ from the still one: {differs:?}");
            device.stop(pid)?;
            return device.delete();
        }
        std::thread::sleep(Duration::from_millis(500));
    }
    Err(format!("a gradient or an inset shadow left its box, wrong pixels: {differs:?}").into())
}

#[test]
#[ignore = "samples the label in a simulator window"]
fn shared_label_moves_between_rows() -> Result<()> {
    let _lease = super::super::appearance_lease()?;
    let source = super::paint_source(
        r##"style Move:
  -exact-layout-transition="2000s linear -1000s"
  color="#ff0000"
  font-size=32
component Search:
  state editing = false
  state restored = false
  task start mount:
    after(300, restore)
  task move mount:
    after(1200, toggle)
  action restore:
    motion(transition="none")
    restored = true
  action toggle:
    editing = true
  view:
    scroll height="100%" background-color="#000000":
      column padding-top=160:
        if restored:
          row:
            text "Find" color="#0000ff" sharedElement="still" -exact-layout-transition="2000s linear -1000s"
        else:
          row justify-content="center":
            text "Find" color="#0000ff" sharedElement="still" -exact-layout-transition="2000s linear -1000s"
        if editing:
          row:
            text "Step" color="#00ff00" sharedElement="step" -exact-layout-transition="0s 2000s"
          row gap=8:
            text "Find" sharedElement="label" class=Move
            input aria-label="Query"
          row justify-content="center":
            text "Find" sharedElement="back" class=Move
        else:
          row justify-content="center":
            text "Step" color="#00ff00" sharedElement="step" -exact-layout-transition="0s 2000s"
          row justify-content="center":
            text "Find" sharedElement="label" class=Move
          row:
            text "Find" sharedElement="back" class=Move
"##,
    )?;
    let product = build::build_app_core_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "shared-label",
        &source,
    )?;
    let mut device =
        Simulator::named_for_automation(&format!("mo-shared-label-rest-{}", std::process::id()))?;
    device.install(&product)?;
    let path = source.with_extension("png");
    for reduced in ["NO", "YES"] {
        simctl(&[
            "spawn",
            &device.id,
            "defaults",
            "write",
            "com.apple.Accessibility",
            "ReduceMotionEnabled",
            "-bool",
            reduced,
        ])?;
        let pid = device.start(&product, &[])?;
        let mut edges = [(usize::MAX, 0); 2];
        let mut ok = false;
        for _ in 0..SCREENSHOT_ATTEMPTS {
            simctl(&["io", &device.id, "screenshot", &path.to_string_lossy()])?;
            let image = Pixels::read(&path)?;
            let mut rows = Vec::new();
            let mut still = image.width;
            let mut step = image.width;
            for y in 0..image.height {
                let mut red = (0..image.width).filter(|&x| {
                    match image.rgb(x, y) {
                        [0..=50, 0..=50, 200..=255] => still = still.min(x),
                        [0..=50, 200..=255, 0..=50] => step = step.min(x),
                        [200..=255, 0..=50, 0..=50] => return true,
                        _ => {}
                    }
                    false
                });
                if let Some(x) = red.next() {
                    rows.push((y, x, red.next_back().unwrap_or(x)));
                }
            }
            let (Some(&(top, _, _)), Some(&(bottom, _, _))) = (rows.first(), rows.last()) else {
                continue;
            };
            edges = [(usize::MAX, 0); 2];
            for (y, left, right) in rows {
                let (start, end) = &mut edges[usize::from(y > (top + bottom) / 2)];
                *start = (*start).min(left);
                *end = (*end).max(right);
            }
            let [(a, b), (c, d)] = edges;
            if b <= a || d <= c {
                continue;
            }
            let near = |x: usize, ratio: f64| (x as f64 / image.width as f64 - ratio).abs() < 0.05;
            ok = near(still, 0.0)
                && (b - a).abs_diff(d - c) <= 3
                && if reduced == "YES" {
                    near(a, 0.0) && near(c, 0.4) && near(step, 0.0)
                } else {
                    near(a, 0.2) && near(c, 0.2) && near(step, 0.45)
                };
            if ok {
                break;
            }
        }
        device.stop(pid)?;
        eprintln!("Reduce Motion {reduced} {edges:?}");
        if !ok {
            return Err("labels outside expected positions".into());
        }
    }
    device.delete()
}
