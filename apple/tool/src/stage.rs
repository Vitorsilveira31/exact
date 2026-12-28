//! What a build says while a compiler or the Simulator works (LLP 1172.010 E5).
use std::{sync::mpsc, thread, time::Duration, time::Instant};

/// Do `work`. If it is still running after three seconds, name it on standard error, then say
/// every ten seconds how long it has run, and its time at the end. A shorter stage prints
/// nothing, so a rebuild stays quiet. Each line is whole, for a log.
pub fn stage<T>(name: &str, work: impl FnOnce() -> T) -> T {
    let waits = [3, 10].map(Duration::from_secs);
    stage_with(waits, name, |line| eprintln!("exact: {line}"), work)
}

fn stage_with<T>(
    [quiet, every]: [Duration; 2],
    name: &str,
    say: impl Fn(String) + Sync,
    work: impl FnOnce() -> T,
) -> T {
    let (started, say) = (Instant::now(), &say);
    let (ended, end) = mpsc::channel::<()>();
    thread::scope(|scope| {
        scope.spawn(move || {
            let runs = |wait| end.recv_timeout(wait) == Err(mpsc::RecvTimeoutError::Timeout);
            return_if!(!runs(quiet) => ());
            say(format!("{name}..."));
            while runs(every) {
                say(format!("{name}: {} s", started.elapsed().as_secs()));
            }
            say(format!("{name} took {} s", started.elapsed().as_secs()));
        });
        let _ended = ended;
        work()
    })
}

/// Say what the first build for the Simulator does, before it is silent.
pub fn first_build() {
    eprintln!("exact: The first build compiles Exact for the Simulator: its engine, then its Swift host. This takes several minutes, and later builds reuse it.");
}

#[cfg(test)]
#[path = "stage_tests.rs"]
mod tests;
