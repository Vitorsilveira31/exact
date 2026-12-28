use super::*;
use serde_json::json;

fn sample_inventory() -> String {
    json!({
        "devices": {
            "com.apple.CoreSimulator.SimRuntime.iOS-15-5": [
                {"udid": "OLD-15", "name": "iPhone 13", "state": "Shutdown", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-13"}
            ],
            "com.apple.CoreSimulator.SimRuntime.iOS-17-9": [
                {"udid": "U-17-9", "name": "iPhone 16 Pro", "state": "Shutdown", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-16-Pro"}
            ],
            "com.apple.CoreSimulator.SimRuntime.iOS-17-10": [
                {"udid": "U-17-10", "name": "iPhone 16 Pro", "state": "Shutdown", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-16-Pro"}
            ],
            "com.apple.CoreSimulator.SimRuntime.iOS-26-5": [
                {"udid": "POOL-1", "name": "exact3-session-pool-v1-a", "state": "Booted", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-17-Pro"},
                {"udid": "TOOL-1", "name": "exact3-applier-42", "state": "Booted", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-17-Pro"},
                {"udid": "OWNED-RENAMED", "name": "Custom Name", "state": "Booted", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-17-Pro"},
                {"udid": "U-PRO", "name": "iPhone 17 Pro", "state": "Booted", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-17-Pro"},
                {"udid": "U-AIR", "name": "iPhone 17 Air", "state": "Shutdown", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-17-Air"}
            ],
            "com.apple.CoreSimulator.SimRuntime.tvOS-26-5": [
                {"udid": "TV-1", "name": "Apple TV 4K", "state": "Booted", "isAvailable": true, "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.Apple-TV-4K"}
            ]
        }
    })
    .to_string()
}

#[test]
fn interactive_filters_out_pool_exact3_old_ios_and_non_ios_devices() {
    let mut pool_ids = BTreeSet::new();
    pool_ids.insert("OWNED-RENAMED".to_string());
    let sims = parse_available_simulators(&sample_inventory(), &pool_ids).unwrap();
    let ids: Vec<&str> = sims.iter().map(|d| d.udid.as_str()).collect();
    assert_eq!(ids, vec!["U-PRO", "U-AIR", "U-17-10", "U-17-9"]);
}

#[test]
fn interactive_selects_exact_substring_and_refuses_ambiguity() {
    let pool_ids = BTreeSet::from(["OWNED-RENAMED".to_string()]);
    let sims = parse_available_simulators(&sample_inventory(), &pool_ids).unwrap();
    let none = BTreeSet::new();
    let select = |query| select_simulator(&sims, query, &none, None);
    let chosen = |udid: &str, matched_by_substring| Selection::Chosen {
        device: sims.iter().find(|d| d.udid == udid).unwrap().clone(),
        matched_by_substring,
    };

    // Exact UDID wins.
    assert_eq!(select(Some("U-17-9")), chosen("U-17-9", false));
    // Substring unique match.
    assert_eq!(select(Some("air")), chosen("U-AIR", true));
    // Same-name duplicate across 17.9 and 17.10 picks 17.10 (tuple ordering).
    assert_eq!(select(Some("16 pro")), chosen("U-17-10", true));
    // Distinct names matching substring return Ambiguous.
    match select(Some("17")) {
        Selection::Ambiguous(list) => assert_eq!(list.len(), 2),
        other => panic!("expected Ambiguous, got {other:?}"),
    }
    // Single booted iPhone chosen by default.
    assert_eq!(select(None), chosen("U-PRO", false));
}

#[test]
fn interactive_multi_booted_breaks_ties_by_install_then_remembered_else_ambiguous() {
    let booted = |udid: &str, model: &str| HumanSimulator {
        udid: udid.into(),
        name: format!("iPhone 17 {model}"),
        runtime: "com.apple.CoreSimulator.SimRuntime.iOS-26-5".into(),
        state: "Booted".into(),
        device_type: format!("com.apple.CoreSimulator.SimDeviceType.iPhone-17-{model}"),
    };
    let sims = [booted("A", "Pro"), booted("B", "Air")];
    let empty = BTreeSet::new();
    let select = |installed, remembered| select_simulator(&sims, None, installed, remembered);
    let chosen = |device: &HumanSimulator| Selection::Chosen {
        device: device.clone(),
        matched_by_substring: false,
    };
    assert!(matches!(select(&empty, None), Selection::Ambiguous(_)));
    assert_eq!(select(&empty, Some("B")), chosen(&sims[1]));
    let on_a = BTreeSet::from(["A".to_string()]);
    assert_eq!(select(&on_a, Some("B")), chosen(&sims[0]));
}

#[test]
fn interactive_persists_remembered_and_parses_launch_pid() {
    let dir = tempfile::tempdir().unwrap();
    assert_eq!(read_remembered(dir.path()), None);
    write_remembered(dir.path(), "UDID-42").unwrap();
    assert_eq!(read_remembered(dir.path()).as_deref(), Some("UDID-42"));

    assert_eq!(
        parse_launch_pid("org.exact.skeleton.demo.development.dev-interactive: 9876\n"),
        Some(9876)
    );
    assert_eq!(parse_launch_pid("no pid"), None);
    assert_eq!(
        log_predicate(Some(9876)),
        "processID == 9876 OR eventMessage BEGINSWITH \"Exact refused\""
    );
}
