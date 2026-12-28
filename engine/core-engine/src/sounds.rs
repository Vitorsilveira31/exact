//! Committed short sounds (LLP 1096). Keep one voice table per session across reloads.
use super::*;
use exact_core::SmallSort;
use exact_plan::{Plan, Value};

#[derive(Debug, PartialEq)]
pub enum Op {
    Play {
        id: u64,
        src: String,
        at: f64,
        gain: f64,
        rate: f64,
        pan: f64,
        /// Repeat the clip without a gap until [`Op::End`].
        looped: bool,
    },
    Set {
        id: u64,
        gain: Option<f64>,
        rate: Option<f64>,
        pan: Option<f64>,
        ramp: f64,
    },
    End {
        id: u64,
        at: f64,
    },
    Dropped(&'static str),
}

#[derive(Default)]
pub struct Voices {
    next: u64,
    voices: Vec<Voice>,
}

struct Voice {
    id: u64,
    group: String,
    start: f64,
    cut: f64,
    anchor: f64,
    left: f64,
    from: f64,
    rate: f64,
    ramp: f64,
    /// The visit whose end is also the end of this loop.
    page: Option<u64>,
}

impl Voice {
    // The area under the rate curve is elapsed file time, including a partial glide.
    fn position(&self, t: f64) -> (f64, f64) {
        let elapsed = t - self.anchor;
        let linear = elapsed.min(self.ramp);
        let rate = if self.ramp > 0. {
            self.from + (self.rate - self.from) * (linear / self.ramp)
        } else {
            self.rate
        };
        let used = linear * (rate + self.from) / 2. + (elapsed - linear) * self.rate;
        (self.left - used, rate)
    }

    fn active(&self, t: f64) -> bool {
        self.start <= t && t < self.cut && self.position(t).0 > 0.
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Drain after commit. Keep the table through reload and call [Voices::end] at teardown.
    pub fn take_sounds(&mut self, voices: &mut Voices) -> Vec<Op> {
        let mut ops = Vec::new();
        if let Some(session) = self.session.as_mut() {
            let now = session.now();
            if ROUTES && voices.voices.iter().any(|v| v.page.is_some()) {
                if let Some((routes, value)) = session.route() {
                    let shown = routes.shown_visits(value, |v| session.presentation_request(v));
                    voices.leave(now, &shown, &mut ops);
                }
            }
            for (name, args) in
                session.drain_matching_commands(|name| exact_plan::SOUND_COMMANDS.contains(&name))
            {
                let route = ROUTES.then(|| session.route()).flatten();
                let page = route.and_then(|(routes, value)| routes.top_visit(value));
                voices.apply(&self.plan, now, page, &name, &args, &mut ops);
            }
        }
        ops
    }
}

impl Voices {
    pub fn end(&mut self, now: f64) -> Vec<Op> {
        self.voices
            .drain(..)
            .filter(|v| v.start > now || v.active(now))
            .map(|v| Op::End { id: v.id, at: now })
            .collect()
    }

    /// Ends the loops of the pages that a person has left.
    fn leave(&mut self, now: f64, shown: &[u64], ops: &mut Vec<Op>) {
        self.voices.retain(|v| {
            let stays = v.page.is_none_or(|page| shown.contains(&page));
            if !stays {
                ops.push(Op::End { id: v.id, at: now });
            }
            stays
        });
    }

    // Slowing a clip can fill a slot previously free at a scheduled start.
    fn check_waiting(&mut self, now: f64, ops: &mut Vec<Op>) {
        if self.voices.len() <= 32 {
            return;
        }
        let mut waiting: Vec<_> = self
            .voices
            .iter()
            .filter(|v| v.start > now)
            .map(|v| (v.start, v.id))
            .collect();
        waiting.small_sort_by(|a, b| a.partial_cmp(b).unwrap());
        for (at, id) in waiting {
            if self
                .voices
                .iter()
                .filter(|v| (v.start < at || v.id < id) && v.active(at))
                .count()
                >= 32
            {
                self.voices.retain(|v| v.id != id);
                ops.push(Op::End { id, at: now });
                ops.push(Op::Dropped("32 voices sounding"));
            }
        }
    }

    /// `page` is the visit in front.
    fn apply(
        &mut self,
        plan: &Plan,
        now: f64,
        page: Option<u64>,
        name: &str,
        args: &[Value],
        ops: &mut Vec<Op>,
    ) {
        if let ("playSounds", [Value::List(hits)]) = (name, args) {
            for hit in hits.as_slice() {
                if let Value::Record(fields) = hit {
                    self.apply(plan, now, page, "playSound", fields.as_slice(), ops);
                }
            }
            return;
        }
        if args
            .iter()
            .any(|v| matches!(v, Value::Number(n) if !n.is_finite()))
        {
            ops.push(Op::Dropped("Nonfinite sound parameter"));
            return;
        }
        let number = |i: usize| args.get(i).and_then(Value::as_number);
        let text = |i: usize| args.get(i).and_then(Value::as_str);
        let play = name == "playSound";
        let group = text(if play { 3 } else { 0 });
        let gain = number(if play { 2 } else { 1 }).map(|n| n.clamp(0., 1.));
        let rate = number(if play { 4 } else { 2 }).map(|n| n.clamp(0.25, 4.));
        let pan = number(if play { 5 } else { 3 }).map(|n| n.clamp(-1., 1.));
        self.voices.retain(|v| v.start > now || v.active(now));
        if !play {
            self.voices.retain_mut(|v| {
                if group.is_some_and(|g| g != v.group) {
                    return true;
                }
                let id = v.id;
                if name == "stopSounds" {
                    ops.push(Op::End { id, at: now });
                    return false;
                }
                let ramp = if v.start > now {
                    0.
                } else {
                    number(4).unwrap_or(20.).max(0.)
                };
                if let Some(target) = rate {
                    let t = now.max(v.start);
                    (v.left, v.from) = v.position(t);
                    v.anchor = t;
                    v.rate = target;
                    v.ramp = ramp;
                }
                ops.push(Op::Set {
                    id,
                    gain,
                    rate,
                    pan,
                    ramp,
                });
                true
            });
            if rate.is_some() {
                self.check_waiting(now, ops);
            }
            return;
        }
        let src = text(0).unwrap_or_default();
        let Some(file) = plan.sounds.iter().find(|row| plan.str(row.src) == src) else {
            ops.push(Op::Dropped("Undeclared sound"));
            return;
        };
        let at = number(1).unwrap_or(now).max(now);
        let group = group.unwrap_or_default();
        let same = |w: &Voice| !group.is_empty() && w.group == group;
        if at > now && self.voices.iter().filter(|w| w.start > now).count() >= 256 {
            ops.push(Op::Dropped("256 voices waiting"));
            return;
        }
        let cut = self
            .voices
            .iter()
            .filter(|w| same(w) && w.start > at)
            .map(|w| w.start)
            .fold(f64::INFINITY, f64::min);
        let looped = matches!(args.get(6), Some(Value::Bool(true)));
        let id = self.next + 1;
        let rate = rate.unwrap_or(1.);
        let v = Voice {
            id,
            group: group.into(),
            start: at,
            cut,
            anchor: at,
            // A loop never runs out, so it keeps its place until it is ended.
            left: if looped {
                f64::INFINITY
            } else {
                1000. * file.frames as f64 / file.rate as f64
            },
            from: rate,
            rate,
            ramp: 0.,
            page: page.filter(|_| looped),
        };
        // Check every start the new clip spans before committing any group cuts.
        for t in core::iter::once(at).chain(self.voices.iter().map(|w| w.start)) {
            if v.active(t)
                && self
                    .voices
                    .iter()
                    .filter(|w| !same(w) && w.active(t))
                    .count()
                    >= 32
            {
                ops.push(Op::Dropped("32 voices sounding"));
                return;
            }
        }
        self.voices.retain_mut(|w| {
            if same(w) && w.start <= at && at < w.cut {
                w.cut = at;
                ops.push(Op::End { id: w.id, at });
                return w.start < at;
            }
            true
        });
        self.next = id;
        ops.push(Op::Play {
            id,
            src: src.into(),
            at,
            gain: gain.unwrap_or(1.),
            rate,
            pan: pan.unwrap_or(0.),
            looped,
        });
        if cut.is_finite() {
            ops.push(Op::End { id, at: cut });
        }
        self.voices.push(v);
    }
}

#[cfg(test)]
#[path = "sounds_tests.rs"]
mod tests;
