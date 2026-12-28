//! The first stereo frame of each packet and the corresponding video frame
//! use the same performance counter in 100 ns ticks.
pub struct Sample<'a> {
    pub capture_time: i64,
    pub frames: Frames<'a>,
    pub discontinuity: bool,
}

pub enum Frames<'a> {
    Pcm(&'a [[i16; 2]]),
    Silence(u32),
}

pub(super) struct Packets<F> {
    receive: F,
    gap: bool,
}

impl<F: FnMut(Sample<'_>)> Packets<F> {
    pub(super) fn new(receive: F) -> Self {
        Self {
            receive,
            gap: false,
        }
    }

    pub(super) fn lend(
        &mut self,
        qpc: Option<u64>,
        frames: Frames<'_>,
        discontinuity: bool,
        stopped: bool,
    ) {
        // WASAPI already reports the first frame in 100 ns ticks. If its
        // timestamp is unreliable, leave the gap for the app to handle.
        let Some(capture_time) = qpc.and_then(|t| i64::try_from(t).ok()) else {
            self.gap = true;
            return;
        };
        if !stopped {
            (self.receive)(Sample {
                capture_time,
                frames,
                discontinuity: discontinuity || self.gap,
            });
            self.gap = false;
        }
    }
}

pub(super) fn audio_error(window_open: bool) -> &'static str {
    if window_open {
        "audio-unavailable"
    } else {
        "window-closed"
    }
}
