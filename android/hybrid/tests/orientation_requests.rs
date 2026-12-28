//! The orientation that a running activity asks of the window manager after each page change
//! (LLP 1172.008.001 D3). A page that no longer shows must not hold the window.

mod device;
#[path = "device/seeded.rs"]
mod seeded;
use device::{adb, pick_available_device, repo_root, InstalledApk, TempStage};
use std::fs;
use std::path::Path;
use std::thread;
use std::time::{Duration, Instant};

const PKG: &str = "dev.exact.orientationlock";
const DUMP_PATH: &str = "/sdcard/exact-orientation.xml";

/// The element to tap, an element of the page that then shows, and the request of that page.
const JOURNEY: [(Option<&str>, &str, &str); 6] = [
    (None, "film", "UNSPECIFIED"),
    (Some("film"), "back", "SENSOR_LANDSCAPE"),
    (Some("back"), "film", "UNSPECIFIED"),
    (Some("portrait"), "film", "SENSOR_PORTRAIT"),
    (Some("film"), "back", "SENSOR_LANDSCAPE"),
    (Some("back"), "film", "SENSOR_PORTRAIT"),
];

#[test]
#[ignore = "builds APKs and drives them on the device in EXACT_ANDROID_SERIAL"]
fn seeded_each_page_asks_for_its_own_orientation() {
    let serial = pick_available_device();
    refuse_large_display(&serial);
    let stage = TempStage::new("exact-orientation-requests");
    let app = stage.path().join("app");
    fs::create_dir(&app).unwrap();
    for file in ["app.contract", "app.json"] {
        let fixture = repo_root().join("android/hybrid/tests/fixtures/orientation-lock");
        fs::copy(fixture.join(file), app.join(file)).unwrap();
    }
    let [host, no_restore, hidden_lock] = seeded::build_apks(
        &app,
        "orientation/OrientationActivity.kt",
        &[
            ("REQUESTS[mask] ?: declared", "REQUESTS[mask] ?: return"),
            (
                "if (next == 0 || next == mask) return",
                "if (next == 0 || next == mask || mask == 0b0011) return",
            ),
        ],
        &[],
    )
    .try_into()
    .unwrap();
    let _installed = InstalledApk {
        serial: &serial,
        pkg: PKG,
        dump: Some(DUMP_PATH),
    };
    let requests = |count: usize, last: &str| {
        let mut requests: Vec<_> = JOURNEY[..count].iter().map(|step| step.2).collect();
        requests.push(last);
        requests.join(", ")
    };
    assert_eq!(drive(&serial, &host), requests(5, "SENSOR_PORTRAIT"));
    // Without the restoring request, Home keeps the direction of the closed Film page.
    assert_eq!(drive(&serial, &no_restore), requests(2, "SENSOR_LANDSCAPE"));
    // With a lasting portrait lock, the covered Home page holds the Film page.
    assert_eq!(drive(&serial, &hidden_lock), requests(4, "SENSOR_PORTRAIT"));
}

/// From Android 16 the system ignores the requests of an app on a display this wide.
fn refuse_large_display(serial: &str) {
    let (_, config, _) = adb(serial, &["shell", "am", "get-config"]);
    let width = config
        .split('-')
        .find_map(|part| part.strip_prefix("sw")?.strip_suffix("dp"))
        .and_then(|width| width.parse::<u32>().ok())
        .unwrap_or_else(|| panic!("no smallest width in {config}"));
    if width >= 600 {
        eprintln!("orientation requests need a phone (exit 77): {serial} is {width}dp wide");
        std::process::exit(77);
    }
}

/// The requests along the journey, up to the first one that is wrong.
fn drive(serial: &str, apk: &Path) -> String {
    run(serial, &["install", "-r", apk.to_str().unwrap()]);
    run(serial, &["shell", "input", "keyevent", "KEYCODE_WAKEUP"]);
    run(serial, &["shell", "wm", "dismiss-keyguard"]);
    let activity = format!("{PKG}/exact.android.ExactActivity");
    run(
        serial,
        &["shell", "am", "start", "-S", "-W", "-n", &activity],
    );
    let mut requests = Vec::new();
    for (tap, shown, expected) in JOURNEY {
        if let Some(name) = tap {
            let (x, y) = resting_center(serial, name);
            run(serial, &["shell", "input", "tap", &x, &y]);
        }
        resting_center(serial, shown);
        // The activity asks after the page has changed.
        let request = poll(|| Some(request(serial)).filter(|request| request == expected))
            .unwrap_or_else(|| request(serial));
        let wrong = request != expected;
        requests.push(request);
        if wrong {
            break;
        }
    }
    requests.join(", ")
}

/// What the window manager last heard from the app in front, as `ActivityInfo` names it.
fn request(serial: &str) -> String {
    let windows = run(serial, &["shell", "dumpsys", "window", "displays"]);
    let (_, value) = windows
        .split_once("mCurrentAppOrientation=SCREEN_ORIENTATION_")
        .unwrap_or_else(|| panic!("no orientation in {windows}"));
    value.lines().next().unwrap().trim().to_owned()
}

/// The middle of an element, once two readings agree: the window can still be turning.
fn resting_center(serial: &str, name: &str) -> (String, String) {
    let mut last = None;
    poll(|| {
        let now = center(serial, name);
        let rests = now.is_some() && now == last;
        last = now;
        last.clone().filter(|_| rests)
    })
    .unwrap_or_else(|| panic!("{name} does not show"))
}

fn center(serial: &str, name: &str) -> Option<(String, String)> {
    // The command fails while the window is changing.
    if !adb(serial, &["shell", "uiautomator", "dump", DUMP_PATH]).0 {
        return None;
    }
    let tree = run(serial, &["shell", "cat", DUMP_PATH]);
    let (_, node) = tree.split_once(&format!("resource-id=\"{PKG}:id/{name}\""))?;
    let (_, bounds) = node.split_once("bounds=\"[")?;
    let edges: Vec<i32> = bounds
        .split('"')
        .next()?
        .split(|c: char| !c.is_ascii_digit())
        .filter_map(|edge| edge.parse().ok())
        .collect();
    let [left, top, right, bottom] = edges[..] else {
        return None;
    };
    Some((
        ((left + right) / 2).to_string(),
        ((top + bottom) / 2).to_string(),
    ))
}

fn poll<T>(mut read: impl FnMut() -> Option<T>) -> Option<T> {
    let deadline = Instant::now() + Duration::from_secs(20);
    loop {
        let found = read();
        if found.is_some() || Instant::now() > deadline {
            return found;
        }
        thread::sleep(Duration::from_millis(100));
    }
}

fn run(serial: &str, args: &[&str]) -> String {
    let (ok, out, err) = adb(serial, args);
    assert!(ok, "adb {args:?}: {out}{err}");
    out
}
