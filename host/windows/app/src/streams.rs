//! Everything `web` has, with the reader of declared streams.
#![cfg_attr(windows, windows_subsystem = "windows")]

fn main() {
    exact_windows_app::main(exact_windows_api::Runner::Streams);
}
