//! Engine timer deadline scheduling and wake dispatch for `android/hybrid`.
//!
//! Mirrors Apple's `Wake.swift` / `exact_session_deadline` / `exact_session_wake` model:
//! lends `CoreEngine` a monotonic live clock, queries `Deadlines::armed_deadline()` after each
//! turn, holds the single live `ArmedDeadline` token on [`Session`] (`P12`), and dispatches due
//! wakes through `Deadlines::post_deadline` so `every(...)` / `after(...)` timers tick without
//! starvation or stall catch-up bursts.

use crate::Session;
use exact_engine_api::{ArmedDeadline, Deadlines, Engine, Verdict};
use std::cell::Cell;
use std::rc::Rc;
use std::time::Duration;

/// A clock that counts the time that the device sleeps, as `SystemClock.elapsedRealtime()` does.
fn running() -> Duration {
    #[cfg(target_os = "android")]
    {
        let mut time = libc::timespec {
            tv_sec: 0,
            tv_nsec: 0,
        };
        // SAFETY: the call writes `time`, and every Android kernel has this clock.
        unsafe { libc::clock_gettime(libc::CLOCK_BOOTTIME, &mut time) };
        Duration::new(time.tv_sec as u64, time.tv_nsec as u32)
    }
    #[cfg(not(target_os = "android"))]
    std::time::UNIX_EPOCH.elapsed().unwrap_or_default()
}

/// The session's milliseconds since launch. They go on while the Activity is paused and while
/// the device sleeps, so `epochAtZero + performanceNow()` stays the wall time. A test can set
/// the time by hand.
pub(crate) struct SessionClock {
    origin: Duration,
    manual_ms: Cell<Option<f64>>,
}

impl SessionClock {
    pub(crate) fn new() -> Rc<Self> {
        Rc::new(Self {
            origin: running(),
            manual_ms: Cell::new(None),
        })
    }

    pub(crate) fn now_ms(&self) -> f64 {
        self.manual_ms
            .get()
            .unwrap_or_else(|| running().saturating_sub(self.origin).as_secs_f64() * 1000.0)
    }
}

/// Per-session deadline state owned by [`Session`] (`P12`).
pub(crate) struct DeadlineState {
    pub(crate) clock: Rc<SessionClock>,
    pub(crate) arm: Option<ArmedDeadline>,
    pub(crate) live_installed: bool,
}

impl Default for DeadlineState {
    fn default() -> Self {
        Self {
            clock: SessionClock::new(),
            arm: None,
            live_installed: false,
        }
    }
}

/// Snapshot returned to the host after arming a deadline.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ScheduledDeadline {
    /// Engine target deadline timestamp in session-clock milliseconds (`at_ms`).
    pub at_ms: f64,
    /// Relative delay to sleep in milliseconds (`(at_ms - current_live_ms).max(0.0)`).
    pub delay_ms: f64,
    /// Monotonic token identity (`ArmedDeadline.owner`) for deduplicating host callbacks.
    pub token: u64,
    /// The display's frame for a frame timer, which wakes on the first one from `at_ms` on.
    /// Zero for any other deadline, and for a frame timer whose beat has passed: waiting for a
    /// frame would turn a turn that ran slightly long into a whole frame lost.
    pub frame_ms: f64,
}

/// Outcome of [`Session::wake_deadline`].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum WakeOutcome {
    /// Token was absent, stale, or retired; no turns were recorded.
    Ignored,
    /// At least one turn was recorded (caller must drain deltas, HTTP work, and errors).
    Ran,
    /// Refused before any turn was recorded (caller should log error / avoid tight spin).
    Refused,
}

impl Session {
    /// Install the session's live monotonic clock on `CoreEngine` (idempotent).
    ///
    /// Called at session boot for Android hosts so `CoreEngine` advances `session.now()`
    /// across intervening inputs, skips missed repeating beats via `beat_after` on stalls,
    /// and reports real `performanceNow()`.
    pub fn install_live_clock(&mut self) {
        if self.deadline.live_installed {
            return;
        }
        let clock = Rc::clone(&self.deadline.clock);
        if self.engine.live_clock(Box::new(move || clock.now_ms())) == Verdict::Accepted {
            self.deadline.live_installed = true;
        }
    }

    /// Pace `every(frame)` by the display, whose frames are `interval_ms` apart.
    pub fn present_frames(&mut self, interval_ms: f64) -> bool {
        self.engine.present_frames(interval_ms) == Verdict::Accepted
    }

    /// Query and arm the engine's next timer deadline, if any.
    ///
    /// Returns `None` when no timer is due (zero work on timer-free apps) and clears any
    /// stale cached arm. Computes `delay_ms` against the live monotonic clock so unrelated
    /// turns that retire `ClockArm` never reset remaining wait time.
    pub fn next_deadline(&mut self) -> Option<ScheduledDeadline> {
        let Some(arm) = self.engine.armed_deadline() else {
            self.deadline.arm = None;
            return None;
        };
        let now_ms = if self.deadline.live_installed {
            self.deadline.clock.now_ms().max(arm.time.now_ms)
        } else {
            arm.time.now_ms
        };
        let at_ms = arm.time.at_ms;
        let delay_ms = (at_ms - now_ms).max(0.0);
        let token = arm.owner;
        let frame_ms = Some(arm.time.tolerance_ms)
            .filter(|frame| now_ms < at_ms + frame / 2.0)
            .unwrap_or(0.0);
        self.deadline.arm = Some(arm);
        Some(ScheduledDeadline {
            at_ms,
            delay_ms,
            token,
            frame_ms,
        })
    }

    /// Fire the currently armed deadline, advancing the live session clock and pumping the loader.
    ///
    /// Tracks recorded engine turns independently of the final verdict so partial commits
    /// followed by a refusal still report [`WakeOutcome::Ran`] and trigger a full host drain (`P13`).
    pub fn wake_deadline(&mut self, token: u64, loader_now_ms: u64) -> WakeOutcome {
        let Some(arm) = self.deadline.arm.take() else {
            return WakeOutcome::Ignored;
        };
        if arm.owner != token {
            // Preserve the newer live arm if a stale callback arrives out of order.
            self.deadline.arm = Some(arm);
            return WakeOutcome::Ignored;
        }
        let before_turns = self.engine.next_turn_index();
        let mut refused = false;
        // Drain any pre-existing queued inputs first (matching Apple's `exact_canvas_wake`).
        loop {
            match self.engine.run() {
                Verdict::Idle => break,
                Verdict::Accepted
                | Verdict::Dropped
                | Verdict::WrongSession
                | Verdict::StaleGeneration
                | Verdict::OwnerGone => {}
                other => {
                    self.error = format!("pre-wake turn refused: {other:?}");
                    refused = true;
                    break;
                }
            }
        }
        let current_now = self.engine.deadline().map_or(arm.time.now_ms, |d| d.now_ms);
        let sample_ms = if self.deadline.live_installed {
            self.deadline.clock.now_ms()
        } else {
            arm.time.at_ms
        };
        let target_ms = if sample_ms.is_finite() {
            sample_ms.max(current_now).min(exact_core_plan::MAX_CLOCK)
        } else {
            arm.time
                .at_ms
                .max(current_now)
                .min(exact_core_plan::MAX_CLOCK)
        };
        if target_ms < arm.time.at_ms {
            // Woke slightly before the engine's due timestamp (e.g. looper jitter): restore the
            // arm so Kotlin re-arms for the remaining milliseconds instead of losing the timer or
            // fabricating a future clock sample.
            self.deadline.arm = Some(arm);
            return WakeOutcome::Ignored;
        }
        if !refused {
            let verdict = self.engine.post_deadline(arm, target_ms);
            match verdict {
                Verdict::Queued => loop {
                    match self.engine.run() {
                        Verdict::Idle => break,
                        Verdict::Accepted
                        | Verdict::Dropped
                        | Verdict::WrongSession
                        | Verdict::StaleGeneration
                        | Verdict::OwnerGone => {}
                        other => {
                            self.error = format!("deadline wake refused: {other:?}");
                            refused = true;
                            break;
                        }
                    }
                },
                Verdict::WrongSession | Verdict::StaleGeneration | Verdict::OwnerGone => {}
                other => {
                    self.error = format!("deadline post refused: {other:?}");
                    refused = true;
                }
            }
        }
        let recorded = self.engine.next_turn_index() != before_turns;
        self.pump_loader(loader_now_ms);
        if recorded {
            WakeOutcome::Ran
        } else if refused {
            WakeOutcome::Refused
        } else {
            WakeOutcome::Ignored
        }
    }

    /// Fire what is due now, without the host's timer. A task can make another due, so the bound
    /// ends only a chain that never settles.
    #[cfg(any(exact_clock, not(exact_core_product)))]
    pub(crate) fn run_due(&mut self, loader_now_ms: u64) {
        for _ in 0..16 {
            let due = self.next_deadline().filter(|due| due.delay_ms <= 0.0);
            let Some(due) = due else { break };
            if self.wake_deadline(due.token, loader_now_ms) != WakeOutcome::Ran {
                break;
            }
        }
    }

    #[doc(hidden)]
    pub fn set_test_clock_ms(&mut self, ms: f64) {
        self.install_live_clock();
        self.deadline.clock.manual_ms.set(Some(ms));
    }
}
