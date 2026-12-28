//! Test-only linked app sources. The unmodified Rust Android host requires
//! the exact source names in plan order, even for a pending request.
use exact_android::{SourceSession, SourceWake};
use exact_plan::Value;
use std::collections::BTreeMap;

#[cfg(files)]
mod files;
#[cfg(files)]
use files::answer;
#[cfg(files)]
const NAMES: [&str; 5] = [
    "filePicture",
    "fileText",
    "folder",
    "folderNames",
    "thumbnails",
];

#[cfg(koma)]
const NAMES: [&str; 1] = ["captureScreens"];

#[cfg(koma)]
fn answer(source: &str, args: &[u8]) -> Option<Value> {
    // Only report the test window's metrics. Never capture a real display.
    (source == "captureScreens" && args == Value::list(vec![]).to_bytes())
        .then(|| Value::str("App window: 402 × 920 px, 160 DPI."))
}

exact_android::register_rust_sources!(NAMES, |wake: SourceWake| {
    let mut pending = BTreeMap::new();
    move |session: &mut dyn SourceSession, now: u64| {
        for ticket in session.take_source_cancels() {
            pending.remove(&ticket);
        }
        // RustRender advances the owner after capturing the pending state.
        for (_, (cap, bytes)) in std::mem::take(&mut pending) {
            session.complete_source(&cap, Ok(bytes), now);
        }
        for call in session.take_source_calls(now) {
            let Some(value) = answer(&call.source, &call.args) else {
                eprintln!(
                    "Unexpected app call {}: {:?}",
                    call.source,
                    Value::from_bytes(&call.args)
                );
                continue;
            };
            pending.insert(
                call.capability.ticket(),
                (call.capability, value.to_bytes()),
            );
            wake();
        }
    }
});
