//! Bounded frame-to-audio `Batch` handoff queue and opt-in `EXM1` pre-clamp
//! music mix bridge (`LLP 1183 D10`, `LLP 1226.002 D4`, `P9`, `P12`).

use crate::Player;
use std::collections::VecDeque;
use std::sync::{Arc, Mutex};

/// Maximum queued encoded `exact_game_audio::Batch` packets in a [`BatchQueue`].
pub const MAX_HANDOFF_BATCHES: usize = 32;
/// Maximum byte size of a single encoded `Batch` packet accepted by [`BatchQueue`].
pub const MAX_BATCH_BYTES: usize = 64 * 1024;

/// Failure returned by [`BatchQueue::try_push`] without blocking the frame thread.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HandoffError {
    /// The packet had zero bytes and carries no batch.
    Empty,
    /// The queue reached its bounded capacity; the batch was dropped and counted.
    Full,
    /// The encoded batch exceeded [`MAX_BATCH_BYTES`].
    Oversized { bytes: usize, max: usize },
}

/// One encoded `exact_game_audio::Batch` stamped with the simulation tick it completes.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BatchPacket {
    pub arrived: u64,
    pub bytes: Vec<u8>,
}

struct QueueState {
    capacity: usize,
    packets: VecDeque<BatchPacket>,
    dropped: u64,
}

/// Bounded, session-owned frame-to-audio batch handoff queue (`P12`: zero globals).
///
/// The frame thread pushes encoded `exact_game_audio::Batch` packets produced by
/// `exact-game-sound::Sound`; the audio thread drains them into [`Player::push`].
#[derive(Clone)]
pub struct BatchQueue(Arc<Mutex<QueueState>>);

impl BatchQueue {
    /// Creates a bounded queue holding at least 1 and at most [`MAX_HANDOFF_BATCHES`] packets.
    pub fn new(capacity: usize) -> Self {
        let cap = capacity.clamp(1, MAX_HANDOFF_BATCHES);
        Self(Arc::new(Mutex::new(QueueState {
            capacity: cap,
            packets: VecDeque::with_capacity(cap),
            dropped: 0,
        })))
    }

    /// Enqueues one encoded batch without blocking the frame thread.
    pub fn try_push(&self, arrived: u64, bytes: &[u8]) -> Result<(), HandoffError> {
        if bytes.is_empty() {
            return Err(HandoffError::Empty);
        }
        if bytes.len() > MAX_BATCH_BYTES {
            return Err(HandoffError::Oversized {
                bytes: bytes.len(),
                max: MAX_BATCH_BYTES,
            });
        }
        let mut state = self.0.lock().unwrap_or_else(|e| e.into_inner());
        if state.packets.len() >= state.capacity {
            state.dropped = state.dropped.saturating_add(1);
            return Err(HandoffError::Full);
        }
        state.packets.push_back(BatchPacket {
            arrived,
            bytes: bytes.to_vec(),
        });
        Ok(())
    }

    /// Drains all waiting batches on the audio thread into `player`, returning the count applied.
    pub fn drain_into(&self, player: &mut Player) -> usize {
        let drained: Vec<BatchPacket> = {
            let mut state = self.0.lock().unwrap_or_else(|e| e.into_inner());
            state.packets.drain(..).collect()
        };
        let mut applied = 0usize;
        for packet in drained {
            player.input.clear();
            player.input.extend_from_slice(&packet.bytes);
            if player.push(packet.arrived) == 0 {
                applied += 1;
            }
        }
        applied
    }

    /// Number of waiting packets currently queued.
    pub fn len(&self) -> usize {
        self.0
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .packets
            .len()
    }

    /// Whether no packets are queued.
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// Total batches dropped because the bounded queue was full.
    pub fn dropped(&self) -> u64 {
        self.0.lock().unwrap_or_else(|e| e.into_inner()).dropped
    }
}

/// Opt-in `EXM1` pre-clamp music bridge mixing [`exact_game_music::MusicScheduler`]
/// beside [`Player`] (`LLP 1226.002 D4`, `P9`: compiled only when feature `music` is enabled).
#[cfg(feature = "music")]
pub struct MusicBridge {
    scheduler: exact_game_music::MusicScheduler,
    music_bus_gain: f32,
    master_gain: f32,
    converter: exact_game_music::Resampler,
}

#[cfg(feature = "music")]
impl MusicBridge {
    pub fn new(
        scheduler: exact_game_music::MusicScheduler,
        music_bus_gain: f32,
        master_gain: f32,
    ) -> Self {
        Self {
            scheduler,
            music_bus_gain,
            master_gain,
            converter: Default::default(),
        }
    }

    pub fn scheduler_mut(&mut self) -> &mut exact_game_music::MusicScheduler {
        &mut self.scheduler
    }

    pub fn set_gains(&mut self, music_bus_gain: f32, master_gain: f32) {
        self.music_bus_gain = music_bus_gain;
        self.master_gain = master_gain;
    }

    /// Renders `frames` stereo frames from `player`, advances the `EXM1` music
    /// scheduler across exact tick boundaries, and combines both through
    /// [`exact_game_music::mix_sample`]. Returns clipped sample count.
    ///
    /// When the player pauses or refuses, music fades out with its effects and holds
    /// its place; it continues, faded in, when the player resumes.
    pub fn render_mixed(
        &mut self,
        player: &mut Player,
        frames: usize,
        mut make_queue: impl FnMut(usize) -> exact_game_music::StreamQueue,
        out_clamped: &mut Vec<f32>,
    ) -> u64 {
        let rate = self.scheduler.sample_rate();
        out_clamped.clear();
        out_clamped.reserve(frames * 2);
        mix(
            player,
            frames,
            self.music_bus_gain,
            self.master_gain,
            Some(out_clamped),
            |output| {
                self.converter
                    .frame(rate, output, || self.scheduler.next_frame(&mut make_queue))
            },
        )
    }
}

#[cfg(feature = "music")]
fn mix(
    player: &mut Player,
    frames: usize,
    gain: f32,
    master: f32,
    mut interleaved: Option<&mut Vec<f32>>,
    mut read: impl FnMut(u32) -> [f32; 2],
) -> u64 {
    let mut clipped = 0;
    let rate = player.rate;
    if !player.started() && (player.paused != 0 || player.refused.is_some()) {
        player.level = 0.0;
    }
    let mut started = false;
    player.mix_with(frames, |level, effects, padding| {
        if padding && interleaved.is_none() {
            return None;
        }
        let music = if level == 0.0 {
            [0.0; 2]
        } else {
            started = true;
            read(rate)
        };
        let frame = std::array::from_fn(|i| {
            exact_game_music::mix_sample(effects[i], music[i] * level, gain, master, &mut clipped)
        });
        if let Some(out) = &mut interleaved {
            out.extend(frame);
            None
        } else {
            Some(frame)
        }
    });
    player.music_started |= started;
    if let Some(out) = interleaved {
        for frame in out.as_chunks_mut::<2>().0 {
            let gain = player.gain();
            *frame = frame.map(|x| x * gain);
        }
    } else {
        player.apply_volume(frames);
    }
    clipped
}

/// A looping EXM1 track. Only one decoded block is resident.
#[cfg(feature = "music")]
pub struct MusicStream {
    bytes: Vec<u8>,
    queue: exact_game_music::StreamQueue,
    converter: exact_game_music::Resampler,
    gain: f32,
}

#[cfg(feature = "music")]
impl MusicStream {
    pub fn new(
        bytes: Vec<u8>,
        gain: exact_game_audio::Gain,
    ) -> Result<Self, exact_game_music::BlockError> {
        use exact_game_music::{parse_exm1_header, BlockError, StreamQueue};
        let header = parse_exm1_header(&bytes)?;
        if header.sample_rate > exact_game_host::MAX_AUDIO_SAMPLE_RATE {
            return Err(BlockError::InvalidRate);
        }
        header.validate_blocks(&bytes)?;
        let mut queue = StreamQueue::new(header, 1);
        queue.feed_from_blob(&bytes)?;
        Ok(Self {
            bytes,
            queue,
            converter: Default::default(),
            gain: gain.to_f32(),
        })
    }

    /// Writes planar stereo to the player's reserved output.
    pub fn render(&mut self, player: &mut Player, frames: usize) {
        let rate = self.queue.header().sample_rate;
        mix(player, frames, self.gain, 1.0, None, |output| {
            self.converter.frame(rate, output, || {
                if self.queue.buffered_blocks() == 0 {
                    self.queue
                        .feed_from_blob(&self.bytes)
                        .expect("validated EXM1 blocks");
                }
                let mut frame = [0.0; 2];
                self.queue.render_add(1, 1.0, &mut frame);
                frame
            })
        });
    }
}
