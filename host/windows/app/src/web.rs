//! Everything `script` has, with a WebView2 for each `iframe`.
#![cfg_attr(windows, windows_subsystem = "windows")]

fn main() {
    exact_windows_app::main(exact_windows_api::Runner::Web);
}
