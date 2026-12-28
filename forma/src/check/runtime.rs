//! A dial that changes while the app runs (`runtime`, LLP 1172.020 E3): what
//! its line needs, what may read it, and the values it can have.

use super::*;
use crate::fold::RuntimeDial;
use crate::syntax::Dial;

/// The refusal of all of it.
pub(crate) const ID: &str = "forma-dial-runtime";

/// The most values a dial that changes while the app runs may have: the
/// contrast check looks at each.
const MAX_VALUES: usize = 1000;

/// The values of a run-time dial: `low + k * step` for `k` below `count`.
#[derive(Debug, Clone, Copy)]
pub(crate) struct Steps {
    low: f64,
    step: f64,
    count: usize,
}

impl Steps {
    /// Those of a dial the checker passed.
    pub(crate) fn of(d: &Dial) -> Option<Steps> {
        let (low, high) = d.range.as_ref()?;
        let (low, high) = (number(low, d.kind)?, number(high, d.kind)?);
        let step = step(d)?;
        Some(Steps {
            low,
            step,
            count: (whole((high - low) / step)? as usize).saturating_add(1),
        })
    }

    pub(crate) fn iter(self) -> impl Iterator<Item = f64> {
        (0..self.count).map(move |k| self.low + k as f64 * self.step)
    }
}

impl Dial {
    /// The default, the range and the step of a dial that changes while the
    /// app runs; none where the checker refuses its line.
    pub fn while_running(&self) -> Option<RunningDial> {
        if !self.runtime || refusal(self).is_some() {
            return None;
        }
        let (low, high) = self.range.as_ref()?;
        let [initial, low, high] =
            [self.value.value.trim(), low, high].map(|text| number(text, self.kind));
        let (initial, low, high) = (initial?, low?, high?);
        (low <= initial && initial <= high).then_some(())?;
        Some(RunningDial {
            initial,
            low,
            high,
            step: step(self)?,
        })
    }
}

/// The numbers of a run-time dial's line.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct RunningDial {
    /// The default.
    pub initial: f64,
    /// The least value.
    pub low: f64,
    /// The greatest value.
    pub high: f64,
    /// The distance between two values.
    pub step: f64,
}

fn step(d: &Dial) -> Option<f64> {
    let (_, text) = d.meta.iter().find(|(k, _)| k == "step")?;
    number(text, DialKind::Number)
}

/// `steps` as a count, when it is one but for a decimal step's rounding.
fn whole(steps: f64) -> Option<f64> {
    let n = steps.round();
    ((steps - n).abs() <= 1e-9 * n.max(1.0)).then_some(n)
}

/// Why `d`'s line cannot be a run-time dial's, if it cannot.
pub(super) fn refusal(d: &Dial) -> Option<Diagnostic> {
    let (name, value) = (&d.name.value, d.value.value.trim());
    let (line, col) = (d.name.line, d.name.col);
    if !d.runtime {
        return d.persist.then(|| {
            Diagnostic::new(ID, format!("`{name}` has `persist` without `runtime`: only a dial that changes while the app runs has a value to keep"), line, col)
        });
    }
    if d.kind != DialKind::Number {
        return Some(Diagnostic::new(
            ID,
            format!(
                "`{name}` is a {}: only a `number` dial can change while the app runs",
                d.kind.name()
            ),
            line,
            col,
        ));
    }
    let written = d.meta.iter().find(|(k, _)| k == "step").map(|(_, v)| v);
    let (Some((low, high)), Some(written)) = (&d.range, written) else {
        let range = match &d.range {
            Some((low, high)) => format!("{low}..{high}"),
            None => "0..360".into(),
        };
        return Some(Diagnostic::new(ID, format!("`{name}` changes while the app runs, so its line needs a range and a step: `{name}: number = {value}  in {range}  step={}  runtime`", written.map_or("1", String::as_str)), line, col));
    };
    let Some(step) = step(d).filter(|s| *s > 0.0) else {
        return Some(Diagnostic::new(ID, format!("`step={written}`: the step of `{name}`, which changes while the app runs, is a number above 0"), line, col));
    };
    // A range or a default that is no number, or outside, is refused as any dial's.
    let (lo, hi) = (number(low, d.kind)?, number(high, d.kind)?);
    if lo > hi {
        return None;
    }
    let Some(steps) = whole((hi - lo) / step) else {
        return Some(Diagnostic::new(ID, format!("`in {low}..{high}` does not end on a step of `{name}`, which changes while the app runs: from {low}, each step adds {written}"), line, col));
    };
    if steps >= MAX_VALUES as f64 {
        return Some(Diagnostic::new(ID, format!("`{name}` has {} values: a dial that changes while the app runs has at most {MAX_VALUES}, so that the check looks at each; use a larger step", exact_num::js(steps + 1.0)), line, col));
    }
    let on_step = match number(value, d.kind) {
        Some(v) => !(lo..=hi).contains(&v) || whole((v - lo) / step).is_some(),
        None => value != "inherit",
    };
    (!on_step).then(|| {
        Diagnostic::new(
            ID,
            format!(
            "`{name}`'s default `{value}` is not on a step: from {low}, each step adds {written}"
        ),
            line,
            col,
        )
    })
}

/// `` `accent.fill` reads `hue` and `tint` ``, and why it may not.
fn two(token: &str, a: &str, b: &str) -> String {
    format!("`{token}` reads `{a}` and `{b}`. A token, and a token with its `pair`, can follow one run-time dial")
}

impl Checker<'_> {
    /// `name` as a run-time dial, noted as read by the token folding.
    pub(super) fn runtime_dial(&mut self, name: &str) -> Option<RuntimeDial> {
        if !self.runtime || self.names.contains_key(name) {
            return None;
        }
        let &(index, DialValue::Number(now)) = self.dials.get(name)? else {
            return None;
        };
        if !self.design.dials[index].runtime {
            return None;
        }
        if let Some(&i) = self.stack.last() {
            self.reads[i].insert(index);
        }
        Some(RuntimeDial { index, now })
    }

    /// The refusal of what the token folding does with run-time dial `dial`:
    /// a `color-mix()` where `mixed`.
    pub(super) fn runtime_use(&self, dial: usize, mixed: bool) -> FoldError {
        let name = |d: usize| self.design.dials[d].name.value.as_str();
        let token = self.stack.last().copied();
        let (kind, reader) = token.map_or((Kind::Color, ""), |i| {
            (self.kinds[i], self.design.tokens[i].name.value.as_str())
        });
        let other = token.and_then(|i| {
            // Read by name, or through a token it names.
            let named = self.refs[i]
                .iter()
                .flat_map(|j| &self.memo[j * self.tuples..(j + 1) * self.tuples])
                .flatten()
                .flatten()
                .filter_map(Value::color)
                .flat_map(Folded::follows);
            let mut all = self.reads[i].iter().copied().chain(named);
            all.find(|&d| d != dial && self.design.dials[d].runtime)
        });
        let hue = name(dial);
        let message = match other {
            _ if kind != Kind::Color => {
                format!("`{reader}` reads `{hue}`, which changes while the app runs. Only a colour can follow it")
            }
            Some(other) => two(reader, name(dial.min(other)), name(dial.max(other))),
            None if mixed => format!("`{reader}` mixes `{hue}` in with `color-mix()`, in a form that the hosts do not compute. Mix two colours that are each fixed or `oklch(L C {hue})`, with a share above 0%"),
            None => format!("`{reader}` uses `{hue}` in a form that the hosts do not compute. Write `oklch(L C {hue})`, with `calc(c0 + c1 * pow(max(0, cos(({hue} - peak) * 1deg)), n))` for a chroma that depends on it"),
        };
        FoldError { id: ID, message }
    }

    /// Note the run-time dials `value` of token `i` follows.
    pub(super) fn follow(&mut self, i: usize, value: &Value) {
        if let (true, Some(colour)) = (self.runtime, value.color()) {
            self.follows[i].extend(colour.follows());
        }
    }

    /// A token follows one run-time dial, and none when it replaces a role other than the accent.
    pub(super) fn followed(&mut self, i: usize, role: Option<&str>) {
        let dials: Vec<&str> = self.follows[i]
            .iter()
            .map(|&d| self.design.dials[d].name.value.as_str())
            .collect();
        let token = &self.design.tokens[i].name;
        match (dials.as_slice(), role) {
            ([hue, ..], Some(role)) if role != "AccentColor" => {
                let message = format!("`{}` replaces a colour role and cannot follow `{hue}` yet. Give the colour a name of its own, such as `accent.fill`", token.value);
                self.at(token, ID, message);
            }
            ([a, b, ..], _) => {
                let message = two(&token.value, a, b);
                self.at(token, ID, message);
            }
            _ => {}
        }
    }

    /// A token and what it is drawn on follow one run-time dial between them.
    pub(super) fn paired(&mut self, tokens: &[(usize, Checked)]) {
        if !self.runtime {
            return;
        }
        let index: HashMap<&str, usize> =
            tokens.iter().map(|(i, t)| (t.name.as_str(), *i)).collect();
        for (i, t) in tokens {
            for &under in t.pairs.iter().filter_map(|p| index.get(p.as_str())) {
                let (own, below) = (self.follows[*i].first(), self.follows[under].first());
                if let (Some(a), Some(b)) = (own, below) {
                    if a != b {
                        let name = |d: usize| self.design.dials[d].name.value.as_str();
                        let message = two(&t.name, name(*a.min(b)), name(*a.max(b)));
                        self.at(&self.design.tokens[*i].name, ID, message);
                    }
                }
            }
        }
    }
}
