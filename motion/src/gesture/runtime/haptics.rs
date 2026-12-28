//! The cues of a drag, and a swipe that takes another choice of cues while it is held.
use super::{GestureRuntime, RegisteredProgram, SwipeHaptic};
use crate::gesture::dsl::{parse_clauses, GestureClause, GestureDsl};
use crate::gesture::program::{
    CrossingDirection, GestureProgram, GestureProgramEvent, HapticCue, HapticThreshold, ReleaseRule,
};
use crate::gesture::types::MAX_HAPTIC_THRESHOLDS;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum HapticSide {
    Below,
    /// Within the hysteresis since the drag began.
    Neutral,
    /// Within the hysteresis after an upward crossing.
    Rose,
    /// Within the hysteresis after a downward crossing.
    Fell,
    Above,
}

#[derive(Debug, Clone)]
pub(super) struct SchmittTracker {
    sides: [HapticSide; MAX_HAPTIC_THRESHOLDS],
}

impl SchmittTracker {
    pub(super) fn new(thresholds: &[HapticThreshold], start: f64) -> Self {
        let mut sides = [HapticSide::Neutral; MAX_HAPTIC_THRESHOLDS];
        for (side, t) in sides.iter_mut().zip(thresholds) {
            if start < t.value - t.hysteresis {
                *side = HapticSide::Below;
            } else if start > t.value + t.hysteresis {
                *side = HapticSide::Above;
            }
        }
        Self { sides }
    }

    pub(super) fn update(
        &mut self,
        thresholds: &[HapticThreshold],
        prev: f64,
        x: f64,
        node: u64,
        out: &mut Vec<GestureProgramEvent>,
    ) {
        if thresholds.is_empty() {
            return;
        }
        // Registration bounds the threshold count. Sort indices so ties keep declaration order.
        let mut crossed = [0usize; MAX_HAPTIC_THRESHOLDS];
        let mut len = 0;
        for (i, (t, side)) in thresholds.iter().zip(&mut self.sides).enumerate() {
            use CrossingDirection::{Both, Falling, Paired, Rising};
            let h = t.hysteresis;
            let was = *side;
            let below = x < t.value - h;
            let above = x > t.value + h;
            let cue = match was {
                HapticSide::Below if x >= t.value => {
                    *side = if above {
                        HapticSide::Above
                    } else {
                        HapticSide::Rose
                    };
                    matches!(t.direction, Rising | Both | Paired)
                }
                HapticSide::Above if x <= t.value => {
                    *side = if below {
                        HapticSide::Below
                    } else {
                        HapticSide::Fell
                    };
                    matches!(t.direction, Falling | Both | Paired)
                }
                HapticSide::Neutral | HapticSide::Rose | HapticSide::Fell if below => {
                    *side = HapticSide::Below;
                    was == HapticSide::Rose && t.direction == Paired
                }
                HapticSide::Neutral | HapticSide::Rose | HapticSide::Fell if above => {
                    *side = HapticSide::Above;
                    was == HapticSide::Fell && t.direction == Paired
                }
                _ => false,
            };
            if cue {
                crossed[len] = i;
                len += 1;
            }
        }
        if len != 0 {
            let crossed = &mut crossed[..len];
            let distance = |i: usize| (thresholds[i].value - prev).abs();
            crossed.sort_by(|&a, &b| distance(a).total_cmp(&distance(b)));
            // The lifecycle and presentation events follow the haptics.
            out.reserve(len + 2);
            for &i in crossed.iter() {
                out.push(GestureProgramEvent::Haptic(HapticCue {
                    node,
                    kind: thresholds[i].kind,
                }));
            }
        }
    }
}

impl GestureRuntime {
    /// Give the swipes of `node`, registered from `from`, the cues of `to`. Returns `false` and
    /// changes nothing when the two declarations differ in more than the cues of a swipe.
    ///
    /// A held swipe goes on, and only what it crosses from here on plays a cue.
    pub fn retune(&mut self, node: u64, from: &str, to: &str) -> bool {
        self.retune_with_default(node, from, to, SwipeHaptic::Outward)
    }

    /// Use the same default for omitted cues as at registration.
    pub fn retune_with_default(
        &mut self,
        node: u64,
        from: &str,
        to: &str,
        default: SwipeHaptic,
    ) -> bool {
        let (Ok(from), Ok(to)) = (parse_clauses(from, default), parse_clauses(to, default)) else {
            return false;
        };
        if without_swipe_cues(from) != without_swipe_cues(to.clone()) {
            return false;
        }
        let mut cues = to.clauses.into_iter().filter_map(|clause| match clause {
            GestureClause::Program(program) => swipe_cues(program),
            GestureClause::Recognizer { .. } => None,
        });
        // Programs stand in the order of their clauses.
        for registered in self.programs.values_mut() {
            let RegisteredProgram::Single { program, .. } = registered else {
                continue;
            };
            if program.node != node
                || !matches!(program.release, ReleaseRule::CommitThreshold { .. })
            {
                continue;
            }
            // The distance stays: a knee in percent has measured its element.
            for (kept, new) in program
                .haptics
                .iter_mut()
                .zip(cues.next().into_iter().flatten())
            {
                (kept.kind, kept.direction) = (new.kind, new.direction);
            }
        }
        true
    }
}

fn swipe_cues(program: GestureProgram) -> Option<Vec<HapticThreshold>> {
    match program {
        GestureProgram::Single(p) if matches!(p.release, ReleaseRule::CommitThreshold { .. }) => {
            Some(p.haptics)
        }
        _ => None,
    }
}

fn without_swipe_cues(mut dsl: GestureDsl) -> GestureDsl {
    for clause in &mut dsl.clauses {
        if let GestureClause::Program(GestureProgram::Single(p)) = clause {
            if matches!(p.release, ReleaseRule::CommitThreshold { .. }) {
                p.haptics.clear();
            }
        }
    }
    dsl
}
