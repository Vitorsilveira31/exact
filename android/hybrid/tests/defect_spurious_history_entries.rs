//! Check history depth in the session and the effect of Back in a release APK (LLP 1207 D7).
//! Opening an extra route at startup must fail the same journey on the first screen.

mod device;
#[path = "device/seeded.rs"]
mod seeded;
use device::{adb, pick_available_device, InstalledApk, TempStage};
use exact_android::entries_delta::{
    decode_entries_tail, encode_entries_tail, extract_entries_with, predictive_back_enabled,
};
use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};
use std::collections::BTreeMap;
use std::fs;
use std::path::Path;
use std::thread;
use std::time::{Duration, Instant};

const PKG: &str = "org.exact.historyprobe";
const DUMP_PATH: &str = "/sdcard/exact-history-probe.xml";
const SEED_NAME: &str = "android-spurious-history-entries";

const HISTORY_PROBE_APP: &str = r##"
routes nav:
  home "/" HomePage:
    step1 "/step1" Step1Page
    step2 "/step2" Step2Page
  notfound NotFound

component App:
  view:
    main width="100%" height="100%" navigationBack="back":
      outlet

component HomePage:
  action pushStep1:
    nav = push(nav, "/step1")

  view:
    column position="absolute" inset=0 box-sizing="border-box" padding=24 gap=16:
      text "Home /" role="heading" aria-level=1 font-size=22 testId="home-hdr"
      text `Route | name=${top(nav).name}` font-size=16 testId="route-state"
      button press=pushStep1 width="14rem" height=52 testId="btn-push-step1":
        text "Push Step 1"

component Step1Page:
  action replaceStep2:
    nav = replace(nav, "/step2")

  view:
    column position="absolute" inset=0 box-sizing="border-box" padding=24 gap=16:
      text "Step 1 /step1" role="heading" aria-level=1 font-size=22 testId="step1-hdr"
      text `Route | name=${top(nav).name}` font-size=16 testId="route-state"
      button press=replaceStep2 width="14rem" height=52 testId="btn-replace-step2":
        text "Replace Step 2"

component Step2Page:
  view:
    column position="absolute" inset=0 box-sizing="border-box" padding=24 gap=16:
      text "Step 2 /step2" role="heading" aria-level=1 font-size=22 testId="step2-hdr"
      text `Route | name=${top(nav).name}` font-size=16 testId="route-state"

component NotFound:
  view:
    text "Not Found" testId="not-found"
"##;

#[derive(Clone, Debug)]
struct AxNode {
    resource_id: String,
    text: String,
    bounds: (i32, i32, i32, i32),
}

impl AxNode {
    fn center(&self) -> (i32, i32) {
        (
            (self.bounds.0 + self.bounds.2) / 2,
            (self.bounds.1 + self.bounds.3) / 2,
        )
    }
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
            text: attrs.remove("text").unwrap_or_default(),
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

fn tap(serial: &str, x: i32, y: i32) {
    let xs = x.to_string();
    let ys = y.to_string();
    let (ok, out, err) = adb(serial, &["shell", "input", "tap", &xs, &ys]);
    assert!(ok, "adb input tap {x} {y} failed: {out} {err}");
}

fn press_back(serial: &str) {
    let (ok, out, err) = adb(serial, &["shell", "input", "keyevent", "4"]);
    assert!(ok, "adb KEYCODE_BACK failed: {out} {err}");
}

fn window_displays(serial: &str) -> String {
    let (ok, out, err) = adb(serial, &["shell", "dumpsys", "window", "displays"]);
    assert!(ok, "read focused activity: {err}");
    out
}

fn focused_apps(report: &str) -> BTreeMap<u32, &str> {
    report
        .split("Display: mDisplayId=")
        .skip(1)
        .filter_map(|display| {
            let id = display.split_whitespace().next()?.parse().ok()?;
            let activity = display.lines().find_map(|line| {
                line.trim_start()
                    .strip_prefix("mFocusedApp=ActivityRecord{")
            })?;
            let package = activity
                .split_whitespace()
                .find_map(|word| word.split_once('/'))?
                .0;
            Some((id, package))
        })
        .collect()
}

#[test]
fn focus_on_another_display_cannot_confirm_back() {
    let report = "Display: mDisplayId=3 (organized)
  mFocusedApp=null
Display: mDisplayId=0 (organized)
  mFocusedApp=ActivityRecord{123 u0 other.app/.Main t1}";
    let apps = focused_apps(report);
    assert_eq!(apps.get(&3), None);
    assert_eq!(apps[&0], "other.app");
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

fn drive_history_journey(serial: &str, apk: &Path) -> Result<(), String> {
    install_and_launch(serial, apk);

    wait_for_tree(serial, Duration::from_secs(15), |nodes| {
        find_by_id(nodes, "route-state").is_some()
    })
    .map_err(|last| format!("initial route did not mount: {last:#?}"))?;
    // Read the settled address again after the first route has mounted.
    let settled_open = dump_tree(serial);
    let open_state = &find_by_id(&settled_open, "route-state")
        .ok_or("lost the route on open")?
        .text;
    if open_state != "Route | name=home" || find_by_id(&settled_open, "home-hdr").is_none() {
        return Err(format!(
            "opening / added an extra native history entry: landed at {open_state:?} instead of home (/)"
        ));
    }

    // Replacing step1 leaves only the root below step2.
    let (px, py) = find_by_id(&settled_open, "btn-push-step1")
        .expect("btn-push-step1")
        .center();
    tap(serial, px, py);
    let step1_tree = wait_for_tree(serial, Duration::from_secs(10), |nodes| {
        find_by_id(nodes, "step1-hdr").is_some()
            && find_by_id(nodes, "route-state").is_some_and(|n| n.text == "Route | name=step1")
    })
    .map_err(|last| format!("push /step1 did not mount: {last:#?}"))?;

    let (rx, ry) = find_by_id(&step1_tree, "btn-replace-step2")
        .expect("btn-replace-step2")
        .center();
    tap(serial, rx, ry);
    wait_for_tree(serial, Duration::from_secs(10), |nodes| {
        find_by_id(nodes, "step2-hdr").is_some()
            && find_by_id(nodes, "step1-hdr").is_none()
            && find_by_id(nodes, "route-state").is_some_and(|n| n.text == "Route | name=step2")
    })
    .map_err(|last| format!("replace /step2 did not mount: {last:#?}"))?;

    press_back(serial);
    let after_back = wait_for_tree(serial, Duration::from_secs(10), |nodes| {
        find_by_id(nodes, "step2-hdr").is_none() && find_by_id(nodes, "route-state").is_some()
    })
    .map_err(|last| format!("Back from /step2 did not leave /step2: {last:#?}"))?;
    let back_state = find_by_id(&after_back, "route-state")
        .map(|n| n.text.clone())
        .unwrap_or_default();
    if back_state != "Route | name=home" || find_by_id(&after_back, "home-hdr").is_none() {
        return Err(format!(
            "spurious history entry after replace: single Back landed at {back_state:?} instead of home (/)"
        ));
    }

    let before = window_displays(serial);
    let display = focused_apps(&before)
        .into_iter()
        .find_map(|(id, package)| (package == PKG).then_some(id))
        .expect("home must have focus before Back");
    press_back(serial);
    let deadline = Instant::now() + Duration::from_secs(10);
    loop {
        let after = window_displays(serial);
        let focused = focused_apps(&after).get(&display).copied();
        if focused.is_some_and(|package| package != PKG) {
            return Ok(());
        }
        if Instant::now() >= deadline {
            return Err(format!("Back at the root did not return focus to another app on display {display}: {focused:?}"));
        }
        thread::sleep(Duration::from_millis(100));
    }
}

fn verify_hostless_history_entries() {
    let plan = contract::compile(HISTORY_PROBE_APP)
        .expect("compile history probe")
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
    .expect("boot history probe");
    let _ = session.take_and_acknowledge_delta();

    let entries0 = extract_entries_with(session.snapshot(), &[], None, session.back_top_visit());
    assert_eq!(entries0.len(), 1, "cold open / must emit exactly 1 entry");
    assert!(
        !predictive_back_enabled(&entries0),
        "root depth 1 must keep Predictive Back disabled"
    );

    let mut tail = Vec::new();
    encode_entries_tail(&mut tail, &entries0);
    assert_eq!(decode_entries_tail(&tail), Some(entries0));

    // Push /step1 via button press -> depth 2, Predictive Back enabled.
    let push_id = session
        .snapshot()
        .all_reading_order()
        .into_iter()
        .find(|&id| {
            session
                .snapshot()
                .item(id)
                .is_some_and(|i| i.node.flags & exact_scene::flag::PRESSABLE != 0)
        })
        .expect("push button");
    let push_gen = session.snapshot().item(push_id).unwrap().node.generation;
    let rev = session.snapshot().header.revision;
    assert!(session.press(rev, push_id, push_gen, 10));
    let _ = session.take_and_acknowledge_delta();

    let entries1 = extract_entries_with(session.snapshot(), &[], None, session.back_top_visit());
    assert_eq!(entries1.len(), 2, "push /step1 must yield depth 2");
    assert!(
        predictive_back_enabled(&entries1),
        "depth 2 must enable Predictive Back"
    );

    // Back returns to depth 1 and disables Predictive Back.
    assert!(session.back(20));
    let _ = session.take_and_acknowledge_delta();
    let entries2 = extract_entries_with(session.snapshot(), &[], None, session.back_top_visit());
    assert_eq!(entries2.len(), 1, "Back must return to depth 1");
    assert!(
        !predictive_back_enabled(&entries2),
        "returned root depth 1 must disable Predictive Back"
    );
}

#[test]
#[ignore = "builds and drives unseeded and seeded Android hybrid APKs on an attached Android emulator to verify exact history depth and refuse spurious native history entries"]
fn android_spurious_history_entries_and_seeded_regression() {
    verify_hostless_history_entries();

    let serial = pick_available_device();
    let stage = TempStage::new("exact-android-history-probe");
    let app_dir = stage.path().join("history-probe-app");
    fs::create_dir_all(&app_dir).expect("create probe app dir");
    fs::write(
        app_dir.join("app.json"),
        format!(
            "{{\n  \"app\": {{\n    \"id\": \"{PKG}\",\n    \"name\": \"History Probe\"\n  }}\n}}\n"
        ),
    )
    .expect("write app.json");
    fs::write(app_dir.join("app.contract"), HISTORY_PROBE_APP).expect("write app.contract");

    let [unseeded_apk, seeded_apk] = seeded::build_apks(
        &app_dir,
        "ExactActivity.kt",
        &[(
            "sessionHandle = h",
            "sessionHandle = h\n                Native.open(h, \"/step1\", nowMs())",
        )],
        &["--core"],
    )
    .try_into()
    .unwrap();

    let _installed = InstalledApk {
        serial: &serial,
        pkg: PKG,
        dump: Some(DUMP_PATH),
    };

    drive_history_journey(&serial, &unseeded_apk).expect(
        "unseeded Android APK must preserve exact history depth on open, replace, and Back",
    );

    let seed_err = drive_history_journey(&serial, &seeded_apk)
        .expect_err("seeded APK adding an extra native history entry on load must be refused");
    assert_eq!(
        seed_err,
        r#"opening / added an extra native history entry: landed at "Route | name=step1" instead of home (/)"#
    );
    eprintln!();
    eprintln!("seed refused: android-spurious-history-entries :: {seed_err}");
    assert_eq!(SEED_NAME, "android-spurious-history-entries");
}
