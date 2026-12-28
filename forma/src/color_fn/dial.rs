//! The colours that may follow a run-time dial (LLP 1172.020 E3), read from
//! CSS values whose constant parts fold as everywhere else.

use super::*;
use crate::fold::{Follow, RuntimeDial};
use exact_color::dial::{Colour, Formula, Hue, Mix, MixSide};

/// The run-time dial an item names, at any depth.
pub(super) fn named(item: &Item, names: &mut dyn Names) -> Option<RuntimeDial> {
    match item {
        Item::Ident(word) => names.runtime(word),
        Item::Func(_, args, _) => args.iter().flatten().find_map(|i| named(i, names)),
        _ => None,
    }
}

/// A form's reader: `None` where the text is not of the form, which the
/// caller refuses as one; an error a constant part earns by itself.
struct Form<'n> {
    dial: RuntimeDial,
    names: &'n mut dyn Names,
}

type Read<T> = Result<Option<T>, FoldError>;

/// `$read`'s value, or no form.
macro_rules! some {
    ($read:expr) => {
        match $read {
            Some(value) => value,
            None => return Ok(None),
        }
    };
}

impl Form<'_> {
    fn is_dial(&mut self, item: &Item) -> bool {
        matches!(item, Item::Ident(word) if self.names.runtime(word).is_some_and(|d| d.index == self.dial.index))
    }

    fn follows(&mut self, items: &[Item]) -> bool {
        items.iter().any(|i| named(i, self.names).is_some())
    }

    /// A sum of constants, as a number.
    fn constant(&mut self, items: &[Item]) -> Read<f64> {
        if self.follows(items) {
            return Ok(None);
        }
        let Num::N(n) = sum(items, &NO_CHANNELS, self.names)? else {
            return Ok(None);
        };
        finite_components(&[n])?;
        Ok(Some(n))
    }

    /// The constant beside an operator that binds it to what follows the
    /// dial. A further term would be of the whole sum, not of this constant.
    fn term(&mut self, items: &[Item]) -> Read<f64> {
        if items.iter().any(|i| matches!(i, Item::Op('+' | '-'))) {
            return Ok(None);
        }
        self.constant(items)
    }

    /// `hue + 60` or `hue - 60`: what is added to the dial.
    fn moved(&mut self, items: &[Item]) -> Read<f64> {
        let [dial, Item::Op(sign @ ('+' | '-')), by @ ..] = items else {
            return Ok(None);
        };
        if !self.is_dial(dial) {
            return Ok(None);
        }
        let by = some!(self.term(by)?);
        Ok(Some(if *sign == '-' { 0.0 - by } else { by }))
    }

    /// `hue`, `calc(hue + 60)` or `calc(hue - 60)`.
    fn hue(&mut self, item: &Item) -> Read<f64> {
        match item {
            Item::Func(f, args, _) if f == "calc" && args.len() == 1 => self.moved(&args[0]),
            item => Ok(self.is_dial(item).then_some(0.0)),
        }
    }

    /// `calc(c0 + c1 * pow(max(0, cos((hue - peak) * 1deg)), n))`, as `c0`,
    /// `c1`, `peak` and `n`; `pow(…, 1)` may be left out.
    fn lobe(&mut self, item: &Item) -> Read<(f64, f64, f64, u8)> {
        let calc = some!(one(item, "calc"));
        let plus = some!(calc.iter().rposition(|i| *i == Item::Op('+')));
        let [by @ .., Item::Op('*'), lobe] = &calc[plus + 1..] else {
            return Ok(None);
        };
        let (c0, c1) = (some!(self.constant(&calc[..plus])?), some!(self.term(by)?));
        let (max, n) = match lobe {
            Item::Func(f, args, _) if f == "pow" => {
                let [base, n] = args.as_slice() else {
                    return Ok(None);
                };
                let [base] = base.as_slice() else {
                    return Ok(None);
                };
                (base, some!(self.constant(n)?))
            }
            max => (max, 1.0),
        };
        let Item::Func(f, args, _) = max else {
            return Ok(None);
        };
        let [zero, cos] = args.as_slice() else {
            return Ok(None);
        };
        let [cos] = cos.as_slice() else {
            return Ok(None);
        };
        let [turned, Item::Op('*'), Item::Dim(1.0, unit)] = some!(one(cos, "cos")) else {
            return Ok(None);
        };
        let from = some!(one(turned, ""));
        let minus = matches!(from.get(1), Some(Item::Op('-')));
        let peak = 0.0 - some!(self.moved(from)?);
        let whole = (1.0..=8.0).contains(&n) && n.fract() == 0.0;
        let zero = self.constant(zero)? == Some(0.0);
        Ok((f == "max" && zero && unit == "deg" && minus && whole)
            .then_some((c0, c1, peak, n as u8)))
    }

    /// `oklch(L C H)` or `oklch(L C H / A)`.
    fn oklch(&mut self, args: &[Vec<Item>], text: &str) -> Read<Formula> {
        let [arg] = args else {
            return Ok(None);
        };
        let (main, alpha) = channels(arg, text)?;
        if self.follows(&main[..1]) || self.follows(alpha.map_or(&[], std::slice::from_ref)) {
            return Ok(None);
        }
        let l = component(&main[0], Slot::Channel(1.0), &NO_CHANNELS, self.names)?;
        let a = match alpha {
            Some(a) => component(a, Slot::Channel(1.0), &NO_CHANNELS, self.names)?,
            None => 1.0,
        };
        let k = some!(self.hue(&main[2])?);
        let chroma = if named(&main[1], self.names).is_some() {
            some!(self.lobe(&main[1])?)
        } else {
            // As CSS reads a constant chroma, a negative one is 0.
            let c = component(&main[1], Slot::Channel(0.4), &NO_CHANNELS, self.names)?;
            (c.max(0.0), 0.0, 0.0, 1)
        };
        Ok(formula(l, a, chroma, k))
    }
}

/// The items of `f(…)` with one argument.
fn one<'i>(item: &'i Item, f: &str) -> Option<&'i [Item]> {
    match item {
        Item::Func(name, args, _) if name == f && args.len() == 1 => Some(&args[0]),
        _ => None,
    }
}

/// The formula of these numbers, clamped as CSS clamps them; none when its
/// chroma would go below 0.
fn formula(l: f64, a: f64, (c0, c1, peak, n): (f64, f64, f64, u8), k: f64) -> Option<Formula> {
    let (peak, n) = if c1 == 0.0 { (0.0, 1) } else { (peak, n) };
    // CSS text has no -0, and adding 0 makes one 0.
    (c0 >= 0.0 && c0 + c1 >= 0.0).then(|| Formula {
        l: l.clamp(0.0, 1.0) + 0.0,
        a: a.clamp(0.0, 1.0) + 0.0,
        c0: c0 + 0.0,
        c1: c1 + 0.0,
        peak: peak + 0.0,
        n,
        hue: Hue::Own(k + 0.0),
    })
}

/// An `oklch()` over run-time dial `dial`.
pub(super) fn oklch(
    dial: RuntimeDial,
    args: &[Vec<Item>],
    text: &str,
    names: &mut dyn Names,
) -> Result<Folded, FoldError> {
    let index = dial.index;
    let read = Form {
        dial,
        names: &mut *names,
    }
    .oklch(args, text)?;
    match read {
        Some(formula) => Ok(Folded::One(Half::Dial(
            Follow::new(Colour::One(formula), dial).into(),
        ))),
        None => Err(names.runtime_use(index, false)),
    }
}

/// One scheme's `color-mix()` where a run-time dial changes one of `sides`.
/// `shares` are the percentages, each given or taken from what is left.
pub(super) fn mix(
    how: Interpolation,
    sides: &[Half],
    shares: &[f64],
    names: &dyn Names,
) -> Result<Half, FoldError> {
    let mut dials = sides.iter().filter_map(|side| match side {
        Half::Dial(follow) => Some(follow.dial),
        _ => None,
    });
    let dial = dials.next().expect("a side follows a dial");
    let refused = || names.runtime_use(dial, true);
    let side = |half: &Half| match half {
        Half::Dial(follow) => match follow.formula {
            Colour::One(formula) if follow.dial == dial => {
                Some((MixSide::Dial(formula), follow.now))
            }
            _ => None,
        },
        fixed => MixSide::fixed(fixed.wide()).map(|kept| (MixSide::Fixed(kept), kept)),
    };
    let ([a, b], &[p, q]) = (sides, shares) else {
        return Err(refused());
    };
    let (Some((first, a)), Some((second, b))) = (side(a), side(b)) else {
        return Err(refused());
    };
    if p + q <= 0.0 {
        return Err(refused());
    }
    let mix = Mix {
        how,
        sides: [first, second],
        shares: [p, q],
    };
    let now = mix.of([a, b]);
    finite_components(&now.c)?;
    let formula = Colour::Mix(mix);
    Ok(Half::Dial(Follow { formula, dial, now }.into()))
}
