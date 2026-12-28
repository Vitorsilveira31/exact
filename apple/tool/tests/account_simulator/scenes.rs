//! The windows of a signed-in iPad app share its sign-in, its rows and its persisted state (LLP
//! 1172.009.001).
use super::*;
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};

/// The signed-in Notes with buttons that open another window and close their own, a persisted
/// state, and a request that a server of the test holds.
fn windowed(port: u16, held: u16) -> build::Product {
    product_of(port, OPTIONS, |text| {
        let mut text = text.to_owned();
        for (at, more) in [
            (
                "collection notes",
                "source ask() -> Profile:\n  url \"http://127.0.0.1:HELD/late\"\n\n",
            ),
            (
                "  state draftText",
                "  state tips = true persist\n  state asks = false\n",
            ),
            (
                "  resource wall",
                "  resource late = ask() when asks as shape Profile else empty(subject=\"\")\n",
            ),
            (
                "  action home:\n",
                "  action another:\n    openWindow(path(\"note\", \"other\"))\n  action done:\n    close()\n  action hideTips:\n    tips = false\n  action begin:\n    asks = true\n",
            ),
            (
                "      if !signedIn && !pending(signInAttempt):\n",
                "      button \"Close window\" press=done\n      if late.subject != \"\":\n        text `Late ${late.subject}`\n",
            ),
            (
                "        button \"Sign out\" press=signOut testId=\"sign-out\"\n",
                "        button \"Open another\" press=another\n        button \"Ask\" press=begin\n        if tips:\n          button \"Hide tips\" press=hideTips\n        if editing:\n          text `Editing ${title}`\n",
            ),
        ] {
            assert_eq!(text.matches(at).count(), 1, "{at}");
            text = text.replacen(at, &format!("{more}{at}"), 1);
        }
        text.replace("HELD", &held.to_string())
    })
}

/// The request that the app sent to `server` before now, kept until the test answers it.
fn request(server: &TcpListener) -> TcpStream {
    server.set_nonblocking(true).unwrap();
    let (mut stream, _) = server.accept().expect("the app sent its request");
    // Its bytes are here. The app may have closed the connection since, when it signed out.
    stream.set_nonblocking(true).unwrap();
    let mut head = Vec::new();
    while !head.ends_with(b"\r\n\r\n") {
        let mut byte = [0];
        assert_eq!(stream.read(&mut byte).unwrap(), 1, "the request ended");
        head.push(byte[0]);
    }
    stream
}

#[test]
#[ignore = "drives Notebook signed in on an iPad Simulator the test creates"]
fn the_windows_of_a_signed_in_app_share_its_notes_and_its_sign_out() {
    let idp = provider(0, "acct-a");
    let at = port(&idp);
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let app = windowed(at, server.local_addr().unwrap().port());
    let device = simulator::Simulator::pad("account-scenes").unwrap();
    device.install(&app).unwrap();
    let driver = Driver::build();
    let drive = |script: &[&str]| driver.drive(&device, &app.identifier, script);
    let other = "Choose a note from this account to edit it.";
    let place = format!("wait {other}");
    let mut seen = drive(&[
        "launch",
        "tap Sign in",
        "sheet required",
        "wait Signed in as acct-a",
        "type New note=alpha-note",
        "tap Add note",
        "wait alpha-note",
        // The first window edits a note and waits for an answer.
        "tap alpha-note",
        "wait Editing alpha-note",
        "tap Ask",
        // The second window opens at its own place and has the rows of the first.
        "tap Open another",
        &place,
        "wait alpha-note",
        "see second",
        "tap alpha-note",
        "type Title=-2",
        "tap Save",
        "wait alpha-note-2",
        "tap Hide tips",
        "gone Hide tips",
        "tap Close window",
        "away",
        // The first keeps its place and its text, and has the row and the setting of the second.
        "activate",
        "wait alpha-note-2",
        "see first",
        // A sign-out in the second window reaches the first while it is in the background.
        "tap Open another",
        &place,
        "tap Sign out",
        "wait Sign in",
        "see out",
    ]);
    let mut late = request(&server);
    drop(idp);
    let _idp = provider(at, "acct-b");
    seen.extend(drive(&[
        "activate",
        "tap Sign in",
        "sheet",
        "wait Signed in as acct-b",
    ]));
    // The answer to the first account's request comes after the second account signed in.
    let _ = late.write_all(
        b"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 20\r\n\r\n{\"subject\":\"answer\"}",
    );
    seen.extend(drive(&[
        "activate",
        "tap Close window",
        "away",
        "activate",
        "frames back=Signed in as acct-b",
        "menu Notes",
    ]));
    let shows = |name: &str, label: &str| seen[name].last().unwrap().iter().any(|l| l == label);
    let signed_in = signed_in_as("acct-a");
    assert!(shows("second", &signed_in), "{seen:?}");
    assert!(shows("second", "Hide tips"), "{seen:?}");
    assert!(shows("first", "Editing alpha-note"), "{seen:?}");
    assert!(!shows("first", ALPHA) && !shows("first", other), "{seen:?}");
    assert!(!shows("first", "Hide tips"), "{seen:?}");
    for frame in seen["out"].iter().chain(&seen["back"]) {
        let kept = |label: &String| {
            label.contains(ALPHA) || label.starts_with("Late ") || *label == signed_in
        };
        assert!(!frame.iter().any(kept), "{frame:?}");
    }
    assert!(shows("back", "Hide tips"), "{seen:?}");
    assert!(shows("menu", "New Window"), "{seen:?}");
}
