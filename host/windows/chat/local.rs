#![cfg_attr(all(windows, not(test)), windows_subsystem = "windows")]

#[cfg(any(windows, test))]
mod service;

#[cfg(any(windows, test))]
fn app() -> Result<(exact_plan::Plan, service::Session), String> {
    let plan =
        exact_plan::Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/local-chat.plan")))
            .map_err(|e| format!("Cannot load Local Chat: {e:?}"))?;
    let read = exact_windows::LocalGet {
        url: "http://127.0.0.1:11434/api/tags".into(),
        manifest: include_str!("../../../apps/local-chat/app.json").into(),
    };
    let form = exact_windows::LocalForm {
        read,
        post: "http://127.0.0.1:11434/api/chat".into(),
    };
    let endpoint = service::Session::new(&plan, form)?;
    Ok((plan, endpoint))
}

#[cfg(windows)]
fn main() -> Result<(), String> {
    let (plan, endpoint) = app()?;
    exact_windows::run_with_calls(plan, endpoint)
}

#[cfg(not(windows))]
fn main() -> Result<(), String> {
    Err("Run Local Chat on Windows.".into())
}

#[test]
fn packaged_catalogue_starts_offline() {
    use exact_windows::{Display, Input};
    let (plan, endpoint) = app().unwrap();
    let mut window = Display::with_calls(plan, endpoint, (640, 480), 96, || {}).unwrap();
    window.dispatch(Input::Expose, |f, _| Ok(f)).unwrap();
    assert!(window.host.find("offline").is_some());
    assert!(window.host.find("connect").is_some());
}
