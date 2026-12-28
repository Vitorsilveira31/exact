//! A colour that follows a dial while the app runs (LLP 1172.020 E3): the
//! numbers left when a design folds, the colour they give at a value of the
//! dial, and their one CSS text.

use crate::{mix::interpolate, wrap, Interpolation, MixSpace, Parsed, Space, Wide};
use alloc::{borrow::ToOwned, format, string::String, vec::Vec};
use exact_num::{css_f64, js, push_js};

/// A colour that follows a dial.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Colour {
    /// An `oklch()` colour.
    One(Formula),
    /// A `color-mix()` with one or two of those.
    Mix(Mix),
}

/// A `color-mix()` of two colours, at least one of which follows the dial.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Mix {
    /// The space and the way round the hues.
    pub how: Interpolation,
    /// The two colours. Both follow the same dial, where both do.
    pub sides: [MixSide; 2],
    /// The percentage of each, 0–100. Their sum is above 0, and below 100 it
    /// is also an opacity (CSS Color 5 §2.1).
    pub shares: [f64; 2],
}

/// One colour of a [`Mix`].
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum MixSide {
    /// A colour that no dial changes, with no missing component.
    Fixed(Wide),
    /// A colour that follows the dial.
    Dial(Formula),
}

/// An `oklch()` colour whose hue, and perhaps chroma, follow a dial.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Formula {
    /// The lightness, 0–1.
    pub l: f64,
    /// The alpha, 0–1.
    pub a: f64,
    /// The chroma where the lobe is 0. Neither it nor `c0 + c1` is negative.
    pub c0: f64,
    /// What the lobe adds to the chroma at its peak. A chroma that does not
    /// follow the dial has 0 here, a `peak` of 0 and an `n` of 1.
    pub c1: f64,
    /// The dial's value at the lobe's peak, in degrees.
    pub peak: f64,
    /// The lobe's power, 1–8.
    pub n: u8,
    /// The hue.
    pub hue: Hue,
}

/// How a [`Formula`]'s hue follows the dial, in degrees.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Hue {
    /// The dial's value plus this.
    Own(f64),
}

/// The custom property that holds a dial's value, before the dial's name. A
/// dial's name is a letter or `_`, then letters, digits, `_` and `-`, which
/// CSS needs no escape for here.
const PROPERTY: &str = "var(--exact-dial-";

impl Colour {
    /// The colour where the dial is `v`.
    pub fn at(&self, v: f64) -> Wide {
        match self {
            Colour::One(formula) => formula.at(v),
            Colour::Mix(mix) => mix.of(mix.sides.map(|side| match side {
                MixSide::Fixed(colour) => colour,
                MixSide::Dial(formula) => formula.at(v),
            })),
        }
    }

    /// The canonical CSS text, which [`Colour::parse`] reads back to the
    /// same bits: the dial `hue` is written `var(--exact-dial-hue)`.
    pub fn css(&self, dial: &str) -> String {
        match self {
            Colour::One(formula) => formula.css(dial),
            Colour::Mix(mix) => {
                let mut out = format!("color-mix({}", mix.how.css());
                for (side, share) in mix.sides.iter().zip(mix.shares) {
                    let colour = match side {
                        MixSide::Fixed(colour) => colour.css(),
                        MixSide::Dial(formula) => formula.css(dial),
                    };
                    out += &format!(", {colour} {}%", js(share));
                }
                out.push(')');
                out
            }
        }
    }

    /// The colour and the dial's name in a text [`Colour::css`] wrote of a
    /// colour within its fields' bounds; no other text is read.
    pub fn parse(text: &str) -> Option<(Colour, &str)> {
        if !text.starts_with("color-mix(") {
            let (formula, dial) = Formula::parse(text)?;
            return Some((Colour::One(formula), dial));
        }
        let (mix, dial) = mix(text)?;
        let colour = Colour::Mix(mix);
        (mix.bounded() && colour.css(dial) == text).then_some((colour, dial))
    }
}

impl Mix {
    /// The mix where its two colours are these.
    pub fn of(&self, [a, b]: [Wide; 2]) -> Wide {
        let [p, q] = self.shares;
        let mixed = interpolate(&a, &b, q / (p + q), self.how);
        let (space, c) = match self.how.space {
            // A colour is not kept in these two, so it leaves as `srgb`.
            space @ (MixSpace::Hsl | MixSpace::Hwb) => (
                Space::Srgb,
                MixSpace::Srgb.from_linear_srgb(space.to_linear_srgb(mixed.c)),
            ),
            space => (space.own(), mixed.c),
        };
        let opacity = ((p + q) / 100.0).min(1.0);
        Wide::new(space, c, (mixed.alpha * opacity).clamp(0.0, 1.0))
    }

    fn bounded(&self) -> bool {
        let share = |share: &f64| (0.0..=100.0).contains(share);
        self.shares.iter().all(share) && self.shares.iter().sum::<f64>() > 0.0
    }
}

impl MixSide {
    /// The colour of a fixed side, as the CSS text of `colour` reads; none
    /// for a colour that no text gives back.
    pub fn fixed(colour: Wide) -> Option<Wide> {
        MixSide::read(&colour.css())
    }

    fn read(text: &str) -> Option<Wide> {
        match crate::parse(text)? {
            // `hsl()` and `hwb()` are legacy forms, read in their own components.
            Parsed::Wide(read) | Parsed::Legacy(_, read) => {
                (read.missing == [false; 4]).then_some(read)
            }
            Parsed::Current => None,
        }
    }
}

impl Formula {
    /// The colour where the dial is `v`.
    pub fn at(&self, v: f64) -> Wide {
        let mut c = self.c0;
        if self.c1 != 0.0 {
            let lobe = libm::cos((v - self.peak).to_radians()).max(0.0);
            c += self.c1 * (0..self.n).fold(1.0, |p, _| p * lobe);
        }
        let Hue::Own(k) = self.hue;
        Wide::new(Space::Oklch, [self.l, c, wrap(v + k, 360.0)], self.a)
    }

    /// The canonical CSS text, which [`Formula::parse`] reads back to the
    /// same bits: the dial `hue` is written `var(--exact-dial-hue)`.
    pub fn css(&self, dial: &str) -> String {
        let value = format!("{PROPERTY}{dial})");
        let mut out = String::from("oklch(");
        push_js(self.l, &mut out);
        out.push(' ');
        if self.c1 == 0.0 {
            push_js(self.c0, &mut out);
        } else {
            let mut lobe = format!("max(0, cos(({value} - {}) * 1deg))", js(self.peak));
            if self.n != 1 {
                lobe = format!("pow({lobe}, {})", self.n);
            }
            out += &format!("calc({} + {} * {lobe})", js(self.c0), js(self.c1));
        }
        out.push(' ');
        match self.hue {
            Hue::Own(0.0) => out += &value,
            Hue::Own(k) if k < 0.0 => out += &format!("calc({value} - {})", js(-k)),
            Hue::Own(k) => out += &format!("calc({value} + {})", js(k)),
        }
        if self.a < 1.0 {
            out.push_str(" / ");
            push_js(self.a, &mut out);
        }
        out.push(')');
        out
    }

    /// The formula and the dial's name in a text [`Formula::css`] wrote of a
    /// formula within its fields' bounds; no other text is read.
    pub fn parse(text: &str) -> Option<(Formula, &str)> {
        let mut rest = text;
        let (formula, dial) = oklch(&mut rest)?;
        // Whatever the reading above passed over makes the text another's.
        (formula.bounded() && is_name(dial) && formula.css(dial) == text).then_some((formula, dial))
    }

    fn bounded(&self) -> bool {
        let unit = 0.0..=1.0;
        unit.contains(&self.l)
            && unit.contains(&self.a)
            && self.c0 >= 0.0
            && self.c0 + self.c1 >= 0.0
            && (1..=8).contains(&self.n)
    }
}

/// Whether a side of `text` follows a dial.
pub fn follows(text: &str) -> bool {
    text.contains(PROPERTY)
}

/// `text`, a colour or a `light-dark()` pair, with each side that follows a
/// dial replaced by its colour where the dial has the value `at` gives. None
/// when no side follows a dial.
pub fn resolved(text: &str, at: impl Fn(&str) -> Option<f64>) -> Option<String> {
    replaced(text, |_, colour, dial| Some(colour.at(at(dial)?).css()))
}

/// [`resolved`] with what `side` gives for each colour that follows a dial,
/// whose name it is told. A colour that is no pair, and the light one of a
/// pair, is side 0.
pub fn replaced(
    text: &str,
    mut side: impl FnMut(usize, Colour, &str) -> Option<String>,
) -> Option<String> {
    if !follows(text) {
        return None;
    }
    let Some(pair) = text
        .strip_prefix("light-dark(")
        .and_then(|t| t.strip_suffix(')'))
    else {
        let (colour, dial) = Colour::parse(text)?;
        return side(0, colour, dial);
    };
    let mut depth = 0;
    let comma = pair.find(|c| {
        depth += i32::from(c == '(') - i32::from(c == ')');
        c == ',' && depth == 0
    })?;
    let mut half = |index, text: &str| {
        let text = text.trim();
        Colour::parse(text)
            .and_then(|(colour, dial)| side(index, colour, dial))
            .unwrap_or_else(|| text.to_owned())
    };
    let (light, dark) = (half(0, &pair[..comma]), half(1, &pair[comma + 1..]));
    Some(format!("light-dark({light}, {dark})"))
}

/// `color-mix(in <space>, <colour> P%, <colour> Q%)` and the name of the dial
/// that one of its colours reads.
fn mix(text: &str) -> Option<(Mix, &str)> {
    let inner = text.strip_prefix("color-mix(")?.strip_suffix(')')?;
    let (how, mut rest) = inner.split_once(", ")?;
    let words: Vec<_> = how.split(' ').collect();
    let (how, _) = Interpolation::parse(&words)?;
    let mut name = None;
    let mut next = || {
        let mut depth = 0;
        let end = rest.find(|c| {
            depth += i32::from(c == '(') - i32::from(c == ')');
            c == ')' && depth == 0
        })?;
        let (colour, tail) = rest.split_at(end + 1);
        let (share, tail) = tail.strip_prefix(' ')?.split_once('%')?;
        rest = tail.strip_prefix(", ").unwrap_or(tail);
        let side = if follows(colour) {
            let (formula, dial) = Formula::parse(colour)?;
            name = Some(dial);
            MixSide::Dial(formula)
        } else {
            MixSide::Fixed(MixSide::read(colour)?)
        };
        Some((side, css_f64(share)?))
    };
    let ((a, p), (b, q)) = (next()?, next()?);
    let (sides, shares) = ([a, b], [p, q]);
    Some((Mix { how, sides, shares }, name?))
}

fn is_name(dial: &str) -> bool {
    dial.starts_with(|c: char| c.is_ascii_alphabetic() || c == '_')
        && dial
            .chars()
            .all(|c| c.is_ascii_alphanumeric() || matches!(c, '_' | '-'))
}

fn eat(rest: &mut &str, token: &str) -> Option<()> {
    *rest = rest.strip_prefix(token)?;
    Some(())
}

fn number(rest: &mut &str) -> Option<f64> {
    let (word, tail) = rest.split_at(rest.find([' ', ')'])?);
    *rest = tail;
    css_f64(word)
}

fn dial<'a>(rest: &mut &'a str) -> Option<&'a str> {
    eat(rest, PROPERTY)?;
    let (name, tail) = rest.split_once(')')?;
    *rest = tail;
    Some(name)
}

/// `oklch(L C H[ / A])` and the name of the dial its hue reads.
fn oklch<'a>(rest: &mut &'a str) -> Option<(Formula, &'a str)> {
    eat(rest, "oklch(")?;
    let l = number(rest)?;
    eat(rest, " ")?;
    let (c0, c1, peak, n);
    if eat(rest, "calc(").is_some() {
        c0 = number(rest)?;
        eat(rest, " + ")?;
        c1 = number(rest)?;
        eat(rest, " * ")?;
        let power = eat(rest, "pow(").is_some();
        eat(rest, "max(0, cos((")?;
        dial(rest)?;
        eat(rest, " - ")?;
        peak = number(rest)?;
        eat(rest, ") * 1deg))")?;
        n = if power {
            eat(rest, ", ")?;
            // A power that is no such number prints otherwise, so is refused.
            let n = number(rest)? as u8;
            eat(rest, ")")?;
            n
        } else {
            1
        };
        eat(rest, ")")?;
    } else {
        c0 = number(rest)?;
        (c1, peak, n) = (0.0, 0.0, 1);
    }
    eat(rest, " ")?;
    let (k, name) = if eat(rest, "calc(").is_some() {
        let name = dial(rest)?;
        let sign = if eat(rest, " - ").is_some() {
            -1.0
        } else {
            eat(rest, " + ")?;
            1.0
        };
        let k = sign * number(rest)?;
        eat(rest, ")")?;
        (k, name)
    } else {
        (0.0, dial(rest)?)
    };
    let a = match eat(rest, " / ") {
        Some(()) => number(rest)?,
        None => 1.0,
    };
    eat(rest, ")")?;
    let formula = Formula {
        l,
        a,
        c0,
        c1,
        peak,
        n,
        hue: Hue::Own(k),
    };
    Some((formula, name))
}
