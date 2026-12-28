//! Everything `streams` has, with the client of WebSocket sources.
#![cfg_attr(windows, windows_subsystem = "windows")]

fn main() {
    exact_windows_app::main(exact_windows_api::Runner::Sockets);
}
