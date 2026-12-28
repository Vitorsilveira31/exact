//! Seeded defect witness for `asymmetric-throttling-and-quiet-scroll-wake-android` (`LLP 1207` D7):
//! builds a real Android hybrid ARM64 APK (`org.exact.scrollprobe`) with a quiet scrollable
//! container (`scroll_quiet_interval == (-Inf, +Inf)`), installs and launches it on an attached
//! Android emulator, drives real multi-frame touch drags via `adb shell input swipe`, verifies
//! outside-process via `uiautomator dump` that the content genuinely scrolled on screen, and
//! reads the live session's counted `Native.scroll` wakes via `dumpsys activity org.exact.scrollprobe`
//! (`ExactSession: scrollWakes=...`), asserting zero wakes during and after a quiet scroll.
//!
//! It also verifies bounded virtualized-list quiet intervals via `Session::quiet_interval`, then
//! builds a second APK from the same sources, except that its copy of `CanvasTouchMath.kt` bypasses
//! quiet scroll suppression, runs the exact same live touch swipe on the emulator, and asserts the
//! counted-wake check refuses the spurious engine wakes.

mod device;
#[path = "device/seeded.rs"]
mod seeded;
use device::{adb, pick_available_device, InstalledApk, TempStage};
use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};
use exact_scene::flag;
use std::collections::BTreeMap;
use std::fs;
use std::path::Path;
use std::thread;
use std::time::{Duration, Instant};

const PKG: &str = "org.exact.scrollprobe";
const DUMP_PATH: &str = "/sdcard/exact-scroll-probe.xml";
const SEED_NAME: &str = "android-quiet-scroll-wake";

const SCROLL_PROBE_APP: &str = r##"
component App:
  view:
    column width="100%" height="100%" box-sizing="border-box" background-color="-exact-background" padding=16 gap=12:
      text "Quiet Scroll Probe" role="heading" aria-level=1 font-size=22 testId="scroll-hdr"
      scroll width="100%" flex=1 min-height=0 testId="quiet-scroll":
        column width="100%" gap=12:
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-01":
            text "Quiet Row 01" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-02":
            text "Quiet Row 02" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-03":
            text "Quiet Row 03" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-04":
            text "Quiet Row 04" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-05":
            text "Quiet Row 05" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-06":
            text "Quiet Row 06" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-07":
            text "Quiet Row 07" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-08":
            text "Quiet Row 08" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-09":
            text "Quiet Row 09" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-10":
            text "Quiet Row 10" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-11":
            text "Quiet Row 11" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-12":
            text "Quiet Row 12" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-13":
            text "Quiet Row 13" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-14":
            text "Quiet Row 14" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-15":
            text "Quiet Row 15" font-size=18
          column width="100%" height=96 padding=12 box-sizing="border-box" background-color="-exact-secondary-grouped-background" testId="row-16":
            text "Quiet Row 16" font-size=18
"##;

const VIRTUAL_LIST_APP: &str = r##"
type Row = {
  id: string,
  title: string,
}

source fetchRows() -> Row[200]:
  url "https://scrollprobe.example/rows"

component App:
  resource rows = fetchRows() as shape Row[200] else empty()
  view:
    column width="100%" height="100%":
      list virtualized=true flex=1 min-height=0 width="100%" estimated-item-height=48:
        for row in rows key=row.id:
          column width="100%" height=48:
            text row.title
"##;

#[derive(Clone, Debug)]
struct AxNode {
    resource_id: String,
    bounds: (i32, i32, i32, i32),
}

fn decode_xml_entities(s: &str) -> String {
    s.replace("&quot;", "\"")
        .replace("&apos;", "'")
        .replace("&lt;", "<")
        .replace("&gt;", ">")
        .replace("&amp;", "&")
}

fn parse_bounds(raw: &str) -> Option<(i32, i32, i32, i32)> {
    let trimmed = raw.strip_prefix('[')?.strip_suffix(']')?;
    let (a, b) = trimmed.split_once("][")?;
    let (x1, y1) = a.split_once(',')?;
    let (x2, y2) = b.split_once(',')?;
    Some((
        x1.parse().ok()?,
        y1.parse().ok()?,
        x2.parse().ok()?,
        y2.parse().ok()?,
    ))
}

fn parse_uiautomator_nodes(xml: &str) -> Vec<AxNode> {
    let mut nodes = Vec::new();
    let mut cursor = xml;
    while let Some(pos) = cursor.find("<node ") {
        let rest = &cursor[pos + 6..];
        let Some(end) = rest.find('>') else { break };
        let tag = &rest[..end];
        cursor = &rest[end + 1..];

        let mut attrs: BTreeMap<String, String> = BTreeMap::new();
        let bytes = tag.as_bytes();
        let mut i = 0;
        while i < bytes.len() {
            while i < bytes.len() && (bytes[i].is_ascii_whitespace() || bytes[i] == b'/') {
                i += 1;
            }
            let key_start = i;
            while i < bytes.len() && bytes[i] != b'=' && !bytes[i].is_ascii_whitespace() {
                i += 1;
            }
            if i >= bytes.len() || bytes[i] != b'=' {
                break;
            }
            let key = &tag[key_start..i];
            i += 1;
            if i >= bytes.len() || bytes[i] != b'"' {
                break;
            }
            i += 1;
            let val_start = i;
            while i < bytes.len() && bytes[i] != b'"' {
                i += 1;
            }
            let val = decode_xml_entities(&tag[val_start..i]);
            if i < bytes.len() {
                i += 1;
            }
            attrs.insert(key.to_owned(), val);
        }

        let bounds = attrs
            .get("bounds")
            .and_then(|b| parse_bounds(b))
            .unwrap_or((0, 0, 0, 0));
        nodes.push(AxNode {
            resource_id: attrs.remove("resource-id").unwrap_or_default(),
            bounds,
        });
    }
    nodes
}

fn dump_tree(serial: &str) -> Vec<AxNode> {
    let (ok, out, err) = adb(serial, &["shell", "uiautomator", "dump", DUMP_PATH]);
    assert!(
        ok && (out.contains("UI hierchary dumped") || out.contains("dumped to")),
        "uiautomator dump failed on {serial}: stdout={out:?} stderr={err:?}"
    );
    let (ok, xml, err) = adb(serial, &["shell", "cat", DUMP_PATH]);
    assert!(ok, "cat {DUMP_PATH} failed: {err}");
    parse_uiautomator_nodes(&xml)
}

fn wait_for_tree(
    serial: &str,
    timeout: Duration,
    pred: impl Fn(&[AxNode]) -> bool,
) -> Result<Vec<AxNode>, Vec<AxNode>> {
    let deadline = Instant::now() + timeout;
    let mut last = Vec::new();
    while Instant::now() < deadline {
        let nodes = dump_tree(serial);
        if pred(&nodes) {
            return Ok(nodes);
        }
        last = nodes;
        thread::sleep(Duration::from_millis(200));
    }
    Err(last)
}

fn find_by_id<'a>(nodes: &'a [AxNode], id: &str) -> Option<&'a AxNode> {
    let full = format!("{PKG}:id/{id}");
    nodes.iter().find(|n| n.resource_id == full)
}

fn read_scroll_wake_count(serial: &str) -> Result<u64, String> {
    let (ok, out, err) = adb(serial, &["shell", "dumpsys", "activity", PKG]);
    if !ok {
        return Err(format!("dumpsys activity {PKG} failed: {err}"));
    }
    for line in out.lines() {
        if let Some(rest) = line.split("ExactSession: scrollWakes=").nth(1) {
            let num = rest.split_whitespace().next().unwrap_or("");
            return num
                .parse::<u64>()
                .map_err(|e| format!("parse scrollWakes from {line:?}: {e}"));
        }
    }
    Err(format!(
        "ExactSession: scrollWakes= missing from dumpsys activity {PKG}"
    ))
}

fn install_and_launch(serial: &str, apk: &Path) {
    let _ = adb(serial, &["shell", "am", "force-stop", PKG]);
    let (ok, out, err) = adb(serial, &["install", "-r", apk.to_str().unwrap()]);
    assert!(ok, "adb install failed on {serial}: {out} {err}");
    let (ok, out, err) = adb(
        serial,
        &[
            "shell",
            "am",
            "start",
            "-W",
            "-n",
            &format!("{PKG}/exact.android.ExactActivity"),
        ],
    );
    assert!(ok, "am start failed on {serial}: {out} {err}");
}

fn drive_quiet_scroll_journey(serial: &str, apk: &Path) -> Result<(), String> {
    install_and_launch(serial, apk);

    let initial = wait_for_tree(serial, Duration::from_secs(15), |nodes| {
        find_by_id(nodes, "scroll-hdr").is_some()
            && find_by_id(nodes, "quiet-scroll").is_some()
            && find_by_id(nodes, "row-01").is_some()
    })
    .map_err(|last| format!("initial quiet scroll screen did not mount: {last:#?}"))?;

    let scroller = find_by_id(&initial, "quiet-scroll").expect("quiet-scroll");
    let row01_top_before = find_by_id(&initial, "row-01").expect("row-01").bounds.1;
    let wakes_before = read_scroll_wake_count(serial)?;

    // Drive two smooth touch drags inside the quiet scroll viewport.
    let cx = (scroller.bounds.0 + scroller.bounds.2) / 2;
    let y_start = scroller.bounds.1 + ((scroller.bounds.3 - scroller.bounds.1) * 3) / 4;
    let y_end = scroller.bounds.1 + (scroller.bounds.3 - scroller.bounds.1) / 4;
    for _ in 0..2 {
        let (ok, out, err) = adb(
            serial,
            &[
                "shell",
                "input",
                "swipe",
                &cx.to_string(),
                &y_start.to_string(),
                &cx.to_string(),
                &y_end.to_string(),
                "600",
            ],
        );
        if !ok {
            return Err(format!("adb input swipe failed: {out} {err}"));
        }
        thread::sleep(Duration::from_millis(250));
    }

    // Confirm the HWUI scroller genuinely moved on screen.
    let after = wait_for_tree(serial, Duration::from_secs(8), |nodes| {
        match find_by_id(nodes, "row-01") {
            None => find_by_id(nodes, "row-10").is_some() || find_by_id(nodes, "row-12").is_some(),
            Some(r1) => r1.bounds.1 < row01_top_before - 200,
        }
    })
    .map_err(|last| format!("quiet scroll swipe did not move list rows: {last:#?}"))?;
    let _ = after;

    // Wait briefly after settle to catch any trailing post-settle engine wakes.
    thread::sleep(Duration::from_millis(350));
    let wakes_after = read_scroll_wake_count(serial)?;
    let delta_wakes = wakes_after.saturating_sub(wakes_before);
    if delta_wakes != 0 {
        return Err(format!(
            "quiet scroll woke the engine {delta_wakes} times instead of 0 (before={wakes_before}, after={wakes_after})"
        ));
    }

    Ok(())
}

fn find_scroll_node(snap: &exact_scene::Snapshot, id: u32) -> Option<u32> {
    let item = snap.item(id)?;
    if item.node.flags & flag::SCROLLS != 0 {
        return Some(id);
    }
    for &c in &item.children {
        if let Some(found) = find_scroll_node(snap, c) {
            return Some(found);
        }
    }
    None
}

fn verify_virtualized_quiet_band() {
    let plan = contract::compile(VIRTUAL_LIST_APP)
        .expect("compile virtualized list")
        .encode();
    let mut session = Session::boot(
        &plan,
        1,
        Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .expect("boot virtualized list");
    let _ = session.take_and_acknowledge_delta();
    let reqs = session.take_http_requests();
    let rows: Vec<String> = (1..=120)
        .map(|i| format!(r#"{{"id":"r-{i}","title":"Item #{i}"}}"#))
        .collect();
    let body = format!("[{}]", rows.join(",")).into_bytes();
    assert!(session.complete_http(
        reqs[0].id,
        200,
        vec![("content-type".into(), "application/json".into())],
        body,
        10,
    ));
    let _ = session.take_and_acknowledge_delta();
    let list_id = session
        .roots()
        .iter()
        .copied()
        .find_map(|root| find_scroll_node(session.snapshot(), root))
        .expect("virtualized list scroll node");
    assert!(session.scroll(list_id, 1.0, 15));
    let _ = session.take_and_acknowledge_delta();
    let (lo, hi) = session
        .quiet_interval(list_id)
        .expect("virtualized list exposes bounded quiet scroll interval");
    assert!(
        lo <= 1.0 && hi > 100.0 && hi.is_finite(),
        "expected finite upper quiet bound > 100dp, got ({lo}, {hi})"
    );
}

#[test]
#[ignore = "builds and drives unseeded and seeded Android hybrid APKs on an attached Android emulator to verify zero quiet-scroll engine wakes"]
fn android_quiet_scroll_wake_and_seeded_regression() {
    verify_virtualized_quiet_band();

    let serial = pick_available_device();
    let stage = TempStage::new("exact-android-scroll-probe");
    let app_dir = stage.path().join("scroll-probe-app");
    fs::create_dir_all(&app_dir).expect("create probe app dir");
    fs::write(
        app_dir.join("app.json"),
        format!(
            "{{\n  \"app\": {{\n    \"id\": \"{PKG}\",\n    \"name\": \"Scroll Probe\"\n  }}\n}}\n"
        ),
    )
    .expect("write app.json");
    fs::write(app_dir.join("app.contract"), SCROLL_PROBE_APP).expect("write app.contract");

    // 1. Build two release APKs. Only the second one ignores the unbounded quiet interval.
    let [unseeded_apk, seeded_apk] = seeded::build_apks(
        &app_dir,
        "CanvasTouchMath.kt",
        &[(
            "quietLo == Float.NEGATIVE_INFINITY && quietHi == Float.POSITIVE_INFINITY",
            "false",
        )],
        &[],
    )
    .try_into()
    .unwrap();

    let _installed = InstalledApk {
        serial: &serial,
        pkg: PKG,
        dump: Some(DUMP_PATH),
    };

    // 2. Drive the unseeded APK live on the emulator and confirm 0 engine wakes on quiet scroll.
    drive_quiet_scroll_journey(&serial, &unseeded_apk)
        .expect("unseeded Android APK must emit 0 engine wakes during and after a quiet scroll");

    // 3. Drive the seeded APK live on the emulator and assert the counted-wake check refuses it.
    let seed_err = drive_quiet_scroll_journey(&serial, &seeded_apk)
        .expect_err("seeded APK bypassing quiet-scroll suppression must be refused");
    assert!(
        seed_err.contains("quiet scroll woke the engine"),
        "unexpected seeded refusal diagnostic: {seed_err}"
    );
    eprintln!();
    eprintln!("seed refused: android-quiet-scroll-wake :: {seed_err}");
    assert_eq!(SEED_NAME, "android-quiet-scroll-wake");
}
