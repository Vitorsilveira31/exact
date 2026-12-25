//! When a frame of the stream reaches the speaker.

/// A stamp moves the clock only if it differs by more than this, so that two hits keep their
/// distance to the sample.
const STEADY_MS: f64 = 2.;
/// No device plays a frame later than this. A larger answer is a stamp that means nothing, and
/// a scheduled hit would wait for it in silence.
const LONGEST_MS: f64 = 2000.;

/// Follows AAudio's stamps. A device can take a while to give the first one.
#[derive(Default)]
pub struct Speaker {
    /// A frame and its time in milliseconds.
    anchor: Option<(i64, f64)>,
}

impl Speaker {
    /// The time of frame `first`, the next one to write at time `now`. `buffered` frames are
    /// ahead of it, and `stamp` is a frame with the time at which it was heard.
    pub fn time_of(
        &mut self,
        first: i64,
        sample_rate: u32,
        now: f64,
        buffered: i32,
        stamp: Option<(i64, f64)>,
    ) -> f64 {
        let ms = |frames: i64| frames as f64 * 1000. / f64::from(sample_rate);
        let possible = |at: &f64| (now..now + LONGEST_MS).contains(at);
        let steady = self
            .anchor
            .map(|(frame, at)| at + ms(first - frame))
            .filter(possible);
        let read = stamp
            .map(|(frame, at)| at + ms(first - frame))
            .filter(possible);
        let time = match (steady, read) {
            (Some(steady), Some(read)) if (steady - read).abs() > STEADY_MS => read,
            (Some(steady), _) => steady,
            (None, Some(read)) => read,
            (None, None) => now + ms(buffered.into()),
        };
        if steady != Some(time) {
            self.anchor = Some((first, time));
        }
        time
    }
}
