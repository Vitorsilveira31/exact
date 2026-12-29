//! The number on the app's icon on a simulated Home Screen, with and without the permission.
#![cfg(target_os = "macos")]

#[path = "navigation_forms/observer.rs"]
mod observer;

use exact_apple_tool::{
    build, root,
    simulator::{pin, simctl},
    Result,
};
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::sync::{Arc, Mutex};

struct Phone(String);

impl Drop for Phone {
    fn drop(&mut self) {
        let _ = simctl(&["shutdown", &self.0]);
        let _ = simctl(&["delete", &self.0]);
    }
}

#[test]
#[ignore = "answers the system's permission request on an owned iOS simulator"]
fn the_icon_shows_the_number_only_with_the_permission() -> Result<()> {
    let app = root().join("modules/packages/notifications/tests/badge/app.contract");
    let product = build::build_simulator_app("app-badge", &app)?;
    let out = build::product_directory("ui-tests").join("app-badge");
    let pin = pin();
    let phone = Phone(simctl(&[
        "create",
        "exact3-app-badge",
        pin.device_type,
        pin.runtime,
    ])?);
    simctl(&["bootstatus", &phone.0, "-b"])?;
    // Each case answers the request of a new installation.
    for case in ["granted", "afterReminder", "beforeReminder", "refused"] {
        let _ = simctl(&["uninstall", &phone.0, &product.identifier]);
        observer::install(&phone.0, &product.bundle)?;
        let source = include_str!("app_badge/Home.swift")
            .replace("BUNDLE_ID", &product.identifier)
            .replace(&format!("func {case}"), &format!("func test_{case}"));
        let log = observer::observe(&phone.0, &out, &source, "Test Case")?;
        assert!(
            log.lines()
                .any(|line| line.contains(case) && line.contains("passed")),
            "{case}"
        );
    }
    Ok(())
}

#[test]
#[ignore = "taps a local reminder on an owned iOS simulator"]
fn reminder_opens_the_import() -> Result<()> {
    let app = root().join("modules/packages/notifications/tests/route/app.contract");
    let product = build::build_simulator_app("reminder-route", &app)?;
    let out = build::product_directory("ui-tests").join("reminder-route");
    let pin = pin();
    let phone = Phone(simctl(&[
        "create",
        "exact3-g-notif-route",
        pin.device_type,
        pin.runtime,
    ])?);
    simctl(&["bootstatus", &phone.0, "-b"])?;
    observer::install(&phone.0, &product.bundle)?;
    let source = include_str!("app_badge/Home.swift")
        .replace("BUNDLE_ID", &product.identifier)
        .replace("func reminderRoute", "func test_reminderRoute");
    let log = observer::observe(&phone.0, &out, &source, "Test Case")?;
    assert!(
        log.lines()
            .any(|line| line.contains("reminderRoute") && line.contains("passed")),
        "{log}"
    );
    Ok(())
}

#[test]
#[ignore = "sends pushes to an owned iOS simulator"]
fn foreground_push_and_cold_tap() -> Result<()> {
    let app = root().join("modules/packages/notifications/tests/push-route/app.contract");
    let product = build::build_simulator_app("push-route", &app)?;
    let out = build::product_directory("ui-tests").join("push-route");
    let pin = pin();
    let phone = Phone(simctl(&[
        "create",
        "d2b-push-front",
        pin.device_type,
        pin.runtime,
    ])?);
    simctl(&["bootstatus", &phone.0, "-b"])?;
    observer::install(&phone.0, &product.bundle)?;
    let signal = tempfile::tempdir().map_err(|e| e.to_string())?;
    let source = include_str!("app_badge/Home.swift")
        .replace("BUNDLE_ID", &product.identifier)
        .replace("SIGNALS", signal.path().to_str().unwrap())
        .replace("func pushRoute", "func test_pushRoute");
    std::thread::scope(|scope| -> Result<()> {
        let ui = scope.spawn(|| observer::observe(&phone.0, &out, &source, "Test Case"));
        for (title, path) in [("Here", "/"), ("Elsewhere", "/imports/42")] {
            let ready = signal.path().join(title);
            while !ready.exists() && !ui.is_finished() {
                std::thread::sleep(std::time::Duration::from_millis(100));
            }
            if ui.is_finished() {
                break;
            }
            let file = ready.with_extension("apns");
            let payload = serde_json::json!({"aps":{"alert":title},"navigate":path});
            std::fs::write(&file, payload.to_string()).map_err(|e| e.to_string())?;
            simctl(&[
                "push",
                &phone.0,
                &product.identifier,
                file.to_str().unwrap(),
            ])?;
        }
        let log = ui.join().unwrap()?;
        assert!(log
            .lines()
            .any(|l| l.contains("pushRoute") && l.contains("passed")));
        Ok(())
    })
}

/// Reads one request, notes its login and body, and answers by the request that the body names.
fn answer(mut stream: TcpStream, seen: &Mutex<Vec<String>>) -> std::io::Result<()> {
    let mut bytes = Vec::new();
    let mut chunk = [0; 4096];
    let request = loop {
        let n = stream.read(&mut chunk)?;
        bytes.extend_from_slice(&chunk[..n]);
        let text = String::from_utf8_lossy(&bytes).into_owned();
        // The body is one JSON object.
        if n == 0 || text.ends_with('}') {
            break text;
        }
    };
    let login = request
        .lines()
        .find(|line| line.to_ascii_lowercase().starts_with("authorization:"));
    let body: serde_json::Value =
        serde_json::from_str(request.lines().last().unwrap_or_default()).unwrap_or_default();
    let id = body["answer"].as_str().unwrap_or_default();
    seen.lock().unwrap().push(format!(
        "{} {} {id}",
        login
            .and_then(|line| line.split_once(": "))
            .map_or("", |(_, value)| value),
        body["action"].as_str().unwrap_or_default(),
    ));
    let (status, reply) = match id {
        // The answer is stored, and its reply never comes.
        "lost" => {
            let _ = stream.read(&mut chunk);
            return Ok(());
        }
        "taken" => ("409 Conflict", "Someone else was faster.".to_owned()),
        _ => ("200 OK", format!("You have the {id} shift.")),
    };
    let reply = serde_json::json!({ "body": reply }).to_string();
    let length = reply.len();
    write!(
        stream,
        "HTTP/1.1 {status}\r\ncontent-length: {length}\r\nconnection: close\r\n\r\n{reply}"
    )
}

#[test]
#[ignore = "answers pushes on an owned iOS simulator, against a server on this Mac"]
fn a_button_answers_a_push_with_the_app_ended() -> Result<()> {
    let fixture = root().join("modules/packages/notifications/tests/push-answer");
    let server = TcpListener::bind("127.0.0.1:0")?;
    let port = server.local_addr()?.port().to_string();
    let app = tempfile::tempdir()?;
    for file in ["app.contract", "app.ts", "app.json"] {
        let text = std::fs::read_to_string(fixture.join(file))?.replace("8787", &port);
        std::fs::write(app.path().join(file), text)?;
    }
    let product = build::build_simulator_app("push-answer", &app.path().join("app.contract"))?;
    let seen = Arc::new(Mutex::new(Vec::new()));
    let log = seen.clone();
    std::thread::spawn(move || {
        for stream in server.incoming().flatten() {
            let log = log.clone();
            std::thread::spawn(move || answer(stream, &log));
        }
    });
    let out = build::product_directory("ui-tests").join("push-answer");
    let pin = pin();
    let phone = Phone(simctl(&[
        "create",
        "exact3-push-answer",
        pin.device_type,
        pin.runtime,
    ])?);
    simctl(&["bootstatus", &phone.0, "-b"])?;
    observer::install(&phone.0, &product.bundle)?;
    let signal = tempfile::tempdir()?;
    let source = include_str!("app_badge/Answer.swift")
        .replace("BUNDLE_ID", &product.identifier)
        .replace("SIGNALS", signal.path().to_str().unwrap());
    std::thread::scope(|scope| -> Result<()> {
        let ui = scope.spawn(|| observer::observe(&phone.0, &out, &source, "Test Case"));
        for id in ["signed-out", "open", "ended", "taken", "lost"] {
            let ready = signal.path().join(id);
            while !ready.exists() && !ui.is_finished() {
                std::thread::sleep(std::time::Duration::from_millis(100));
            }
            if ui.is_finished() {
                break;
            }
            let payload = serde_json::json!({
                "aps": {"alert": {"title": format!("Swap {id}"), "body": "Fri 15 Jan"}, "category": "swap"},
                "navigate": format!("/requests/{id}"),
                "answer": id,
            });
            let file = ready.with_extension("apns");
            std::fs::write(&file, payload.to_string())?;
            simctl(&[
                "push",
                &phone.0,
                &product.identifier,
                file.to_str().unwrap(),
            ])?;
        }
        let log = ui.join().unwrap()?;
        assert!(log
            .lines()
            .any(|l| l.contains("answers") && l.contains("passed")));
        Ok(())
    })?;
    assert_eq!(
        *seen.lock().unwrap(),
        [
            "Bearer nurse-7 accept open",
            "Bearer nurse-7 accept ended",
            "Bearer nurse-7 refuse taken",
            "Bearer nurse-7 accept lost",
        ]
    );
    Ok(())
}
