#![forbid(unsafe_code)]
#[path = "../tests/support/greeting.rs"]
mod greeting;
use core::hint::black_box;
use exact_core::CoreSession;
use greeting::greeting;
use std::process::ExitCode;

fn main() -> ExitCode {
    let mut session = CoreSession::new(1);
    if session.turn(greeting).is_err() || black_box(session.take_revision()).is_none() {
        return ExitCode::FAILURE;
    }
    ExitCode::SUCCESS
}
