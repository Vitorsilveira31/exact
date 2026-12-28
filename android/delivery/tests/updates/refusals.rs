//! What an app can read of the last refused update (LLP 1172.014 E8).
use super::*;
use exact_delivery::RefusedReason;

#[test]
fn a_refused_update_is_described_until_one_is_selected() {
    let mut app = App::new();
    let host = ANDROID_HOST.to_owned();
    app.fixture.envelope.linked_capabilities.insert(host);
    let updates = app.launch();
    assert_eq!(updates.refused(), " 0");
    app.update(&updates, 2, ONE);
    assert_eq!(updates.refused(), " 0");

    let mut forged = app.signed(3, TWO);
    let text = String::from_utf8(forged.targets).unwrap();
    forged.targets = text.replace("sequence 3", "sequence 4").into_bytes();
    updates.stage(&metadata(&forged)).unwrap_err();
    assert_eq!(updates.refused(), "signature 0");
    updates.stage(b"not metadata").unwrap_err();
    assert_eq!(updates.refused(), "signature 0");

    updates.stage(&metadata(&app.signed(1, ONE))).unwrap_err();
    assert_eq!(updates.refused(), "sequence 1");

    let mut unfit = app.fixture.manifest(TWO);
    let missing = format!("{ANDROID_HOST}.box-shadows");
    unfit.linked_capabilities.insert(missing);
    updates.stage(&metadata(&app.sign(3, &unfit))).unwrap_err();
    assert_eq!(updates.refused(), "incompatible 3");

    updates.stage(&metadata(&app.signed(4, TWO))).unwrap();
    app.hand_over(&updates, TWO[0].1, b"plan 2wo").unwrap_err();
    assert_eq!(updates.refused(), "content 4");
    let missing = app.fixture.dir.path().join("missing");
    let digest = encode_hex(blob(TWO[0].1).sha256);
    updates.blob(&digest, &missing).unwrap_err();
    assert_eq!(updates.refused(), "storage 4");

    // The refusal stays through a restart, and while the origin has nothing newer.
    drop(updates);
    let updates = app.launch();
    assert_eq!(updates.refused(), "storage 4");

    app.update(&updates, 5, TWO);
    assert_eq!(updates.refused(), " 0");
}

#[test]
fn the_release_that_runs_clears_no_refusal() {
    let app = App::new();
    let updates = app.launch();
    app.update(&updates, 1, ONE);
    updates.report(RefusedReason::Network);
    app.update(&updates, 1, ONE);
    assert_eq!(updates.refused(), "network 0");
}

#[test]
fn a_failure_of_the_host_names_the_release_it_was_taking() {
    let app = App::new();
    let updates = app.launch();
    updates.report(RefusedReason::Network);
    assert_eq!(updates.refused(), "network 0");
    updates.report(RefusedReason::Content);
    assert_eq!(updates.refused(), "signature 0");
    updates.stage(&metadata(&app.signed(7, ONE))).unwrap();
    for (reason, refused) in [
        (RefusedReason::Network, "network 7"),
        (RefusedReason::Content, "content 7"),
        (RefusedReason::Storage, "storage 7"),
    ] {
        updates.report(reason);
        assert_eq!(updates.refused(), refused);
    }
}

#[test]
fn a_rolled_back_update_is_named_after_the_restart() {
    let app = App::new();
    app.update(&app.launch(), 1, ONE);
    let updates = app.launch();
    updates.refuse().unwrap();
    assert_eq!(updates.refused(), "boot 1");
    drop(updates);
    let updates = app.launch_after(PriorTermination::Unknown);
    assert_eq!(updates.refused(), "boot 1");
    app.update(&updates, 2, TWO);
    assert_eq!(updates.refused(), " 0");
}

#[test]
fn a_refusal_that_the_disk_cannot_keep_is_read_in_this_launch() {
    let app = App::new();
    let updates = app.launch();
    let root = app.fixture.dir.path().join("updates");
    let store = std::fs::read_dir(&root).unwrap();
    let mut stores = store.map(|entry| entry.unwrap().path());
    let store = stores.find(|path| !path.ends_with("apk")).unwrap();
    // The record cannot replace a folder.
    std::fs::create_dir_all(store.join("refused.json/held")).unwrap();
    updates.report(RefusedReason::Storage);
    assert_eq!(updates.refused(), "storage 0");
}
