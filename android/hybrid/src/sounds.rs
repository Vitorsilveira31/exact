//! Hands the engine's sound operations to `libexact_sound.so` (LLP 1096 D9).

use exact_core_engine::sounds::{Op, Voices};
use exact_core_engine::CoreEngine;
use exact_plan::Plan;

/// What a turn asked for.
#[derive(Default)]
pub struct Turn {
    /// The records that `android/sound/src/mixer.rs` reads. The clip's index is its row in
    /// `plan.sounds`, and a time is in milliseconds of `CLOCK_MONOTONIC`.
    pub records: Vec<u8>,
    /// Why each dropped hit does not sound.
    pub dropped: Vec<&'static str>,
}

/// The voices of a session, which outlive its scenes and its reloads.
#[derive(Default)]
pub struct Sounds(Voices);

impl Sounds {
    /// Empties the engine's queue. `shift` turns the session's milliseconds, which count
    /// from the launch, into those of `CLOCK_MONOTONIC`. Without it the app is in the
    /// background, and its voices end. `ended` says that Android ended them since the last take.
    pub fn take<const D: bool, const E: bool, const R: bool, const S: u32>(
        &mut self,
        engine: &mut CoreEngine<D, E, R, S>,
        shift: Option<f64>,
        ended: bool,
    ) -> Turn {
        let now = engine.now_ms();
        if ended {
            self.0.end(now);
        }
        let ops = engine.take_sounds(&mut self.0);
        let Some(shift) = shift else {
            self.0.end(now);
            return Turn::default();
        };
        encode(engine.plan(), now, shift, ops)
    }
}

impl crate::Session {
    /// Takes what the last turns asked for. `monotonic` is the time of `CLOCK_MONOTONIC` in
    /// milliseconds, or `None` in the background.
    pub fn take_sounds(&mut self, monotonic: Option<f64>, ended: bool) -> Turn {
        let shift = monotonic.map(|now| now - self.deadline.clock.now_ms());
        self.sounds.take(&mut self.engine, shift, ended)
    }
}

/// The clips in the order that the records count them.
pub fn files(plan: &Plan) -> Vec<String> {
    let mut files = Vec::new();
    for row in plan.sounds.iter() {
        files.push(plan.str(row.src).to_owned());
    }
    files
}

fn encode(plan: &Plan, now: f64, shift: f64, ops: Vec<Op>) -> Turn {
    const PLAY: u64 = 1;
    const SET: u64 = 2;
    const END: u64 = 3;
    const LOOP: u64 = 4;
    let mut turn = Turn::default();
    for op in ops {
        let (kind, id, values) = match op {
            Op::Play {
                id,
                src,
                at,
                gain,
                rate,
                pan,
                looped,
            } => {
                let row = plan.sounds.iter().position(|row| plan.str(row.src) == src);
                let clip = row.expect("the engine plays declared sounds") as u64;
                // A hit for now is never late, however long the output takes to open.
                let at = if at > now {
                    at + shift
                } else {
                    f64::NEG_INFINITY
                };
                let kind = if looped { LOOP } else { PLAY };
                (kind | clip << 8, id, [at, gain, rate, pan, 0.])
            }
            Op::Set {
                id,
                gain,
                rate,
                pan,
                ramp,
            } => {
                let [gain, rate, pan] = [gain, rate, pan].map(|value| value.unwrap_or(f64::NAN));
                (SET, id, [0., gain, rate, pan, ramp])
            }
            Op::End { id, at } => (END, id, [at + shift, 0., 0., 0., 0.]),
            Op::Dropped(why) => {
                turn.dropped.push(why);
                continue;
            }
        };
        for word in [kind, id].into_iter().chain(values.map(f64::to_bits)) {
            turn.records.extend(word.to_ne_bytes());
        }
    }
    turn
}
