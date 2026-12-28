//! One frame in the consumer, one waiting, and one being filled by Windows.
use std::sync::Arc;
use std::time::{Duration, Instant};

pub type Size = (i32, i32);
const IDLE: Duration = Duration::from_secs(1);

pub enum Next<T> {
    Frame(T),
    Resize(Size),
    Pause,
    Wait(Duration),
    End,
}

pub struct Queue<T> {
    pending: Option<T>,
    size: Size,
    resize: Option<(Size, Instant)>,
    idle: Instant,
    end: Option<&'static str>,
    pub skipped: u64,
}

impl<T> Default for Queue<T> {
    fn default() -> Self {
        Self {
            pending: None,
            size: (0, 0),
            resize: None,
            idle: Instant::now() + IDLE,
            end: None,
            skipped: 0,
        }
    }
}

impl<T> Queue<T> {
    pub fn start(&mut self, size: Size, now: Instant) {
        self.size = size;
        self.idle = now + IDLE;
    }

    pub fn ended(&self) -> Option<&'static str> {
        self.end
    }

    pub fn offer(&mut self, frame: T, size: Size, now: Instant) {
        if self.end.is_some() {
            return;
        }
        if self.pending.take().is_some() {
            self.skipped += 1;
        }
        if size.0 <= 0 || size.1 <= 0 {
            self.resize = None;
            self.idle = now;
            return;
        }
        if size == self.size {
            self.resize = None;
        } else if self.resize.map(|r| r.0) != Some(size) {
            self.resize = Some((size, now + Duration::from_millis(100)));
        }
        self.pending = Some(frame);
        self.idle = now + IDLE;
    }

    pub fn stop(&mut self, reason: &'static str) {
        // The consumer can still fail while draining after a window closes.
        if self.end.is_none() || reason == "failed" {
            self.end = Some(reason);
        }
        self.pending = None;
    }

    pub fn next(&mut self, now: Instant) -> Next<T> {
        if self.end.is_some() {
            return Next::End;
        }
        if let Some((size, at)) = self.resize {
            if now >= at {
                self.resize = None;
                self.size = size;
                if self.pending.take().is_some() {
                    self.skipped += 1;
                }
                return Next::Resize(size);
            }
        }
        if let Some(frame) = self.pending.take() {
            return Next::Frame(frame);
        }
        if now >= self.idle {
            self.idle = now + IDLE;
            return Next::Pause;
        }
        let deadline = self.resize.map_or(self.idle, |r| r.1);
        Next::Wait(deadline.saturating_duration_since(now))
    }
}

pub fn available<T>(slots: &mut [Option<Arc<T>>; 2]) -> Option<&mut Option<Arc<T>>> {
    slots
        .iter_mut()
        .find(|s| s.as_ref().is_none_or(|t| Arc::strong_count(t) == 1))
}

pub enum Failure {
    Capture,
    Consumer,
}

pub fn finish<E>(
    result: Result<(), Failure>,
    interruption: impl FnOnce() -> Option<&'static str>,
    stop: impl FnOnce(&'static str),
    close_and_drain: impl FnOnce() -> Result<(), E>,
) -> Result<(), E> {
    if let Err(failure) = result {
        stop(match failure {
            Failure::Capture => interruption().unwrap_or("failed"),
            Failure::Consumer => "failed",
        });
    }
    close_and_drain()
}
