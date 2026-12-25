//! A world's sound through a low-latency AAudio stream (`minSdk = 33`, LLP 1227 D3).
use crate::stream::{AAudioStream, Output, Stream};
use exact_game_host::{AudioPull, MobileAudioStream, Refusal};
use std::sync::Arc;

const AAUDIO_USAGE_GAME: i32 = 14;

struct World(Arc<dyn AudioPull>);

impl Output for World {
    fn render(&mut self, out: &mut [f32], sample_rate: u32, _stream: *mut AAudioStream) -> bool {
        self.0.render_interleaved_realtime(out, sample_rate) == 0
    }
}

pub struct AAudioOutputStream(Stream<World>);

impl MobileAudioStream for AAudioOutputStream {
    fn sample_rate_hz(&self) -> u32 {
        self.0.sample_rate()
    }

    fn request_start(&mut self) -> Result<(), Refusal> {
        self.0.start().map_err(Refusal)
    }

    fn request_pause(&mut self) -> Result<(), Refusal> {
        self.0.pause().map_err(Refusal)
    }

    fn request_stop(&mut self) -> Result<(), Refusal> {
        self.0.stop().map_err(Refusal)
    }

    fn is_disconnected(&self) -> bool {
        self.0.failed()
    }
}

/// Opens a paused stream. The caller configures `pull` at the stream's sample rate and then
/// calls `request_start`.
pub fn open_aaudio_stream(
    pull: Arc<dyn AudioPull>,
    wake: Arc<dyn Fn() + Send + Sync>,
) -> Result<Box<dyn MobileAudioStream>, Refusal> {
    match Stream::open(World(pull), AAUDIO_USAGE_GAME, Box::new(move || wake())) {
        Ok(stream) => Ok(Box::new(AAudioOutputStream(stream))),
        Err((_, why)) => Err(Refusal(why)),
    }
}
