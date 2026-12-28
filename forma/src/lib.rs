//! Forma, Exact's design system (LLP 1121): the `.forma` grammar (§3),
//! its checker (D3–D5) and the build's one evaluator (D7), which folds a
//! design to the IR every generator and the editor read (D2).
//!
//! Stage 2 builds colour tokens and app axes, stage 6 length and number
//! tokens; every other kind is parsed where the grammar has it and refused
//! with the stage that brings it.

#![forbid(unsafe_code)]
#![deny(missing_docs)]

mod bound;
mod budget;
mod check;
mod checked;
mod color_fn;
mod component;
mod css;
mod edit;
pub mod export;
mod export_batch;
pub use export_batch::own_digest;
mod export_dials;
mod export_kinds;
mod fmt;
mod fold;
pub mod history;
mod icon;
pub mod import;
mod ir;
mod lex;
mod measure;
mod motion;
pub mod params;
mod residual;
mod selectors;
mod session;
mod shadow;
mod syntax;
pub mod tokens;
mod trace;
mod typeface;

pub use bound::{MAX_AXES, MAX_REFERENCE_DEPTH, MAX_WHENS};
use check::runtime::Steps;
pub use check::{runtime::RunningDial, Checked, MAX_TUPLES};
pub use component::{Component, Param};
pub use css::{MAX_VALUE_BYTES, MAX_VALUE_DEPTH};
mod file;
pub use edit::{
    apply, apply_all, apply_all_with, undo, Declaration, EditNames, Edited, Op, WhenLine,
};
pub use file::{
    set_token_file, set_token_file_with, set_token_text, write_file, FileEdit, FileError,
};
pub use fmt::format;
pub use fold::{FoldError, Folded, Follow, Half, Host};
pub use icon::Icon;
pub use ir::FORMAT;
pub use lex::is_name;
pub use measure::{Kind, Length, Value};
pub use residual::{Atom, Residual, MAX_RESIDUAL_ATOMS};
pub use session::{plan, Class, Planned, Refused, Retention, Synthetic};
pub use shadow::{Shadow, ShadowLength, Shadows};
pub use syntax::{parse, At, Axis, Design, Dial, DialKind, Token, When};
pub use trace::{traced, ByTuple};
pub use typeface::{family_names, Type};

/// A refusal, at a line and column of the source.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Diagnostic {
    /// Stable id (`forma-dial-inert`, `forma-under-light` …).
    pub id: &'static str,
    /// What and why.
    pub message: String,
    /// The line, 1-based.
    pub line: u32,
    /// The column, 1-based.
    pub col: u32,
}

impl Diagnostic {
    pub(crate) fn new(
        id: &'static str,
        message: impl Into<String>,
        line: u32,
        col: u32,
    ) -> Diagnostic {
        Diagnostic {
            id,
            message: bounded_words(message.into()),
            line,
            col,
        }
    }
}

/// The most a diagnostic's words may be, in bytes: a refusal quotes what it
/// refuses, and a design may hold text of any length a parser or a check
/// names before the checker's bounds see it (a malformed range, an unknown
/// kind), so past this the words keep their start and say their length.
const MAX_WORDS: usize = 1024;

/// `words` within [`MAX_WORDS`]: a diagnostic's, or a refusal's a caller
/// words itself (the wire's).
pub fn bounded_words(words: String) -> String {
    if words.len() <= MAX_WORDS {
        return words;
    }
    let mut cut = MAX_WORDS - 64;
    while !words.is_char_boundary(cut) {
        cut -= 1;
    }
    format!("{}… ({} bytes in all)", &words[..cut], words.len())
}

impl std::fmt::Display for Diagnostic {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(
            f,
            "{}:{}: {}: {}",
            self.line, self.col, self.id, self.message
        )
    }
}

/// A colour role, as the kernel's schema lists it (LLP 1095 D2).
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Role {
    /// The schema's name: CSS's (`Canvas`) or Exact's (`secondary-label`).
    pub name: String,
    /// A CSS system colour, written by its CSS name; else `-exact-<name>`.
    pub system: bool,
    /// The light and dark pair every host shows until it reports its own.
    pub fallback: [String; 2],
    /// The web draws it in the nearest accent (`--exact-accent`): a token
    /// whose value is it is written so on the JS target.
    pub accent: bool,
}

fn exact_role(row: &str) -> Option<&str> {
    let (prefix, name) = row.split_at_checked(7)?;
    prefix.eq_ignore_ascii_case("-exact-").then_some(name)
}

impl Role {
    fn matches_row(&self, row: &str) -> bool {
        if self.system {
            self.name.eq_ignore_ascii_case(row)
        } else {
            exact_role(row).is_some_and(|name| self.name.eq_ignore_ascii_case(name))
        }
    }
}

/// What a design is checked against: the schema's vocabulary, which the
/// caller reads from `kernel/tables/schema.json`.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Vocab {
    /// The colour roles, in the schema's order.
    pub roles: Vec<Role>,
    /// The named lengths the kernel reads, as a row writes them (a text
    /// style, `-exact-body` or its WebKit alias; `-exact-hairline`); matched
    /// without case, as CSS matches keywords.
    pub named_lengths: Vec<String>,
    /// Each named length's px at the default root size (16), as text: what
    /// the DTCG export writes a text style or the hairline as (and a base
    /// name, the caller's chosen column's: Exact gives the neutral one's).
    pub sizes: Vec<(String, String)>,
    /// The base names the host resolves per platform (Exact's base scale,
    /// `space.md`; LLP 1121 stage 11 B), matched exactly. One the design
    /// leaves unset: a value naming it bare is a named length, kept as
    /// written and never folded, so each host reads its own; a length's
    /// `calc()`, `min()`, `max()` or `clamp()` over it is kept too, folded
    /// as far as it goes ([`Residual`], stage 12 B2), and so is a shadow's
    /// length over it ([`ShadowLength`], stage 12 B3); any other value over
    /// it is refused (`forma-base-expression`). One the design sets is its
    /// token, as any.
    pub bases: Vec<String>,
}

impl Vocab {
    /// [`Vocab::named_lengths`] from the schema's text styles (each name and
    /// its WebKit alias, `title-1` for `title1` too, as the kernel reads
    /// them) and its named lengths (`hairline`), each `-exact-<name>`.
    pub fn named_lengths<'a>(
        text_styles: impl IntoIterator<Item = (&'a str, &'a str)>,
        lengths: impl IntoIterator<Item = &'a str>,
    ) -> Vec<String> {
        let mut out = Vec::new();
        for (name, alias) in text_styles {
            out.push(format!("-exact-{name}"));
            if let Some(d) = name.chars().last().filter(char::is_ascii_digit) {
                out.push(format!("-exact-{}-{d}", &name[..name.len() - 1]));
            }
            if !alias.is_empty() {
                out.push(alias.to_string());
            }
        }
        out.extend(lengths.into_iter().map(|n| format!("-exact-{n}")));
        out
    }
}

/// A checked, folded design.
#[derive(Debug, Clone, PartialEq)]
pub struct Folding {
    /// The design as parsed, but an icon naming another holds that one's
    /// `icon(…)` (a written alias is the source's to say).
    pub design: Design,
    /// Its tokens, in declaration order.
    pub tokens: Vec<Checked>,
    /// Its icon tokens, in declaration order (D10).
    pub icons: Vec<Icon>,
    /// How many full app tuples its axes make.
    pub tuples: usize,
    /// What the author should know and the build does not refuse: a pair
    /// below WCAG's text contrast (`forma-contrast`, D3); a type token in
    /// px (`forma-type-fixed`, D6).
    pub warnings: Vec<Diagnostic>,
    fallbacks: Vec<Option<[String; 2]>>,
    dials: Vec<String>,
}

/// Whether `text` is within the design checker's bounds on a value (its
/// bytes and nesting): a caller that rewrites values before the check (the
/// compiler's profile colours) leaves one past them as written, so the
/// check refuses it in the same words the design server's does.
pub fn within_bounds(text: &str) -> bool {
    css::over_limit(text).is_none()
}

/// A name past the checker's bound (`forma-value-size`), in the words a
/// design's or an edit's name is refused in: for a caller that reads a name
/// before the checker does (the wire's param names).
pub fn over_name(name: &str) -> Option<(&'static str, String)> {
    css::over_bytes("a name", name)
}

/// Parse, check and fold a `.forma` source.
pub fn check(src: &str, vocab: &Vocab) -> Result<Folding, Vec<Diagnostic>> {
    check_design(parse(src)?, vocab)
}

/// Check and fold a design already parsed, or built by a caller: the
/// compiler's inline `theme` (LLP 1095 D4) and its synthetic tokens (D3).
pub fn check_design(design: Design, vocab: &Vocab) -> Result<Folding, Vec<Diagnostic>> {
    check_uncached(design, vocab)
}

/// [`check_design`], answered from the last few designs checked when this one
/// is among them unchanged: for a server's reads (`describe`, `resolve`, a
/// scrub's frame), so a client asking can't make it fold the same design,
/// dial influence and all, again and again (`checked`).
pub fn check_design_cached(design: Design, vocab: &Vocab) -> Result<Folding, Vec<Diagnostic>> {
    checked::cached(design, vocab, check_uncached)
}

fn check_uncached(mut design: Design, vocab: &Vocab) -> Result<Folding, Vec<Diagnostic>> {
    // The checker's own bounds first: a value past them is refused where it
    // is written, before anything reads it (`bound::preflight`).
    let over = bound::preflight(&design);
    if !over.is_empty() {
        return Err(over);
    }
    // An icon naming another is read as that one, whoever folds the design
    // (`params::laid` did this alone, so `check` and an export refused it).
    icon::aliased(&mut design.icons);
    let (icons, mut refused) = icon::check(&design.icons, &design.tokens);
    // A base name is the scale's length: an icon is never one (a dial's
    // name is an identifier, so no dial is one).
    for name in design.icons.iter().map(|t| &t.name) {
        if vocab.bases.contains(&name.value) {
            refused.push(Diagnostic::new("forma-base-kind", format!("`{}` is a base length (the scale's): an app sets it as a length token, not an icon", name.value), name.line, name.col));
        }
    }
    // An icon under `theme` is refused by the icons check alone.
    let stripped;
    let colours = if design.tokens.iter().any(icon::misplaced) {
        let mut d = design.clone();
        // Kept as a colour no one sees, so a value naming it is not
        // refused a second time.
        for t in d.tokens.iter_mut().filter(|t| icon::misplaced(t)) {
            t.kind = None;
            t.value.value = "transparent".into();
            t.whens.clear();
        }
        stripped = d;
        &stripped
    } else {
        &design
    };
    let (tokens, tuples, dials) = match check::check(colours, vocab) {
        Ok(checked) => {
            let bad = misnamed(&design, checked.0.iter().map(|t| t.kind), vocab);
            if refused.is_empty() && bad.is_empty() {
                checked
            } else if refused.is_empty() {
                return Err(bad);
            } else {
                // Each refusal at once: a base name misdeclared beside another refusal is said too.
                refused.extend(bad);
                refused.sort_by_key(|d| (d.line, d.col));
                return Err(refused);
            }
        }
        Err((mut errors, inferred)) => {
            // The checker refused: each token's kind, written or inferred.
            errors.extend(misnamed(&design, inferred, vocab));
            errors.append(&mut refused);
            errors.sort_by_key(|d| (d.line, d.col));
            return Err(errors);
        }
    };
    let fallbacks = tokens
        .iter()
        .map(|t| match t.values.first()? {
            Value::Color(f) => fallback(f, vocab),
            other => {
                let c = other.css();
                Some([c.clone(), c])
            }
        })
        .collect();
    let mut warnings = contrast(&design, &tokens, tuples, vocab);
    warnings.extend(type_fixed(&design, &tokens));
    Ok(Folding {
        design,
        tokens,
        icons,
        tuples,
        warnings,
        fallbacks,
        dials: dials.iter().map(ir::dial_text).collect(),
    })
}

/// `forma-base-kind`: a base name the design declares as anything but a length, which every
/// reader of the design refuses (the build, a write's plan), not the lowering alone.
fn misnamed(
    design: &Design,
    kinds: impl IntoIterator<Item = Kind>,
    vocab: &Vocab,
) -> Vec<Diagnostic> {
    if vocab.bases.is_empty() {
        return Vec::new();
    }
    kinds
        .into_iter()
        .zip(&design.tokens)
        .filter(|(k, d)| *k != Kind::Length && vocab.bases.contains(&d.name.value))
        .map(|(k, d)| {
            let name = &d.name;
            Diagnostic::new("forma-base-kind", format!("`{0}` is a base length (the scale's `{0}`): an app sets it to a length (`{0} = 12px`), not a {1}", name.value, k.name()), name.line, name.col)
        })
        .collect()
}

/// Each type token whose size is px in some tuple (`forma-type-fixed`,
/// D6): the author's choice not to scale with the person's text size,
/// which the build does not refuse.
fn type_fixed(design: &Design, tokens: &[Checked]) -> Vec<Diagnostic> {
    tokens
        .iter()
        .zip(&design.tokens)
        .filter(|(t, _)| {
            t.values
                .iter()
                .any(|v| matches!(v, Value::Type(t) if matches!(t.size, Length::Px(_))))
        })
        .map(|(t, declared)| {
            Diagnostic::new(
                "forma-type-fixed",
                format!("`{}`'s size is px, so it does not follow the person's text size (Dynamic Type, the browser's setting): a text style or `rem` does", t.name),
                declared.name.line,
                declared.name.col,
            )
        })
        .collect()
}

/// WCAG 2's text ratio, below which a declared pair is warned of.
pub const TEXT_CONTRAST: f64 = 4.5;

fn half_rgba(h: &Half) -> [f64; 4] {
    rgba(h.clipped())
}

fn rgba(c: exact_color::Rgba8) -> [f64; 4] {
    [
        f64::from(c.r) / 255.0,
        f64::from(c.g) / 255.0,
        f64::from(c.b) / 255.0,
        f64::from((c.a * 255.0).round() as u8) / 255.0,
    ]
}

fn hex_rgba(hex: &str) -> Option<[f64; 4]> {
    let h = hex.strip_prefix('#')?.as_bytes();
    if h.len() != 6 && h.len() != 8 {
        return None;
    }
    let nib = |b: u8| match b {
        b'0'..=b'9' => Some(b - b'0'),
        b'a'..=b'f' => Some(b - b'a' + 10),
        b'A'..=b'F' => Some(b - b'A' + 10),
        _ => None,
    };
    let byte = |i: usize| Some(f64::from((nib(h[i])? << 4) | nib(h[i + 1])?) / 255.0);
    Some([
        byte(0)?,
        byte(2)?,
        byte(4)?,
        if h.len() == 8 { byte(6)? } else { 1.0 },
    ])
}

fn ratio_rgba(f: [f64; 4], b: [f64; 4]) -> Option<f64> {
    if b[3] < 1.0 {
        return None;
    }
    let over = [0, 1, 2].map(|i| f[i] * f[3] + b[i] * (1.0 - f[3]));
    let lum = |c: [f64; 3]| {
        let l = c.map(|v| {
            if v <= 0.04045 {
                v / 12.92
            } else {
                ((v + 0.055) / 1.055).powf(2.4)
            }
        });
        0.2126 * l[0] + 0.7152 * l[1] + 0.0722 * l[2]
    };
    let (x, y) = (lum(over), lum([b[0], b[1], b[2]]));
    Some((x.max(y) + 0.05) / (x.min(y) + 0.05))
}

/// Each declared pair (`pair=`, D3) whose colours, in some tuple and scheme,
/// fall below 4.5:1: one warning a pair, at its lowest, naming the tuple,
/// the scheme and the ratio. A residual side (a role, a platform colour) is
/// read at its fallback, and the warning says so; a background that is not
/// opaque has no one ratio, and is passed over. A pair that follows a run-time
/// dial is read at each of the dial's values, and the warning names the one
/// where it is lowest.
fn contrast(design: &Design, tokens: &[Checked], tuples: usize, vocab: &Vocab) -> Vec<Diagnostic> {
    if !tokens.iter().any(|t| !t.pairs.is_empty()) {
        return Vec::new();
    }
    let sides = |v: &Folded| -> Option<([Option<Shown>; 2], bool)> {
        match v {
            Folded::One(h) => Some(([Some(Shown::of(h)); 2], false)),
            Folded::Pair(l, d) => Some(([Some(Shown::of(l)), Some(Shown::of(d))], false)),
            Folded::Host(_) => fallback(v, vocab)
                .map(|f| ([&f[0], &f[1]].map(|c| hex_rgba(c).map(Shown::Fixed)), true)),
        }
    };
    let steps: Vec<_> = design
        .dials
        .iter()
        .map(|d| Steps::of(d).filter(|_| d.runtime))
        .collect();
    let mut out = Vec::new();
    // The checked tokens by name, the first of each.
    let mut by_name = std::collections::HashMap::with_capacity(tokens.len());
    for u in tokens.iter().rev() {
        by_name.insert(u.name.as_str(), u);
    }
    for (t, declared) in tokens.iter().zip(&design.tokens) {
        if t.pairs.is_empty() {
            continue;
        }
        for pair in &t.pairs {
            let under = by_name.get(pair.as_str()).copied();
            let role_bg = if under.is_none() {
                sides(&Folded::Host(Host::Role(pair.clone())))
            } else {
                None
            };
            let mut lowest: Option<Lowest> = None;
            // What earlier tuples showed over a dial's range.
            let mut seen: Vec<[Shown; 2]> = Vec::new();
            for tuple in 0..tuples {
                let Some((fg, a)) = t.values.get(tuple).and_then(Value::color).and_then(sides)
                else {
                    continue;
                };
                let bg = match under {
                    Some(u) => u.values.get(tuple).and_then(Value::color).and_then(sides),
                    None => role_bg,
                };
                let Some((bg, b)) = bg else { continue };
                for side in 0..2 {
                    let (Some(f), Some(bg_c)) = (fg[side], bg[side]) else {
                        continue;
                    };
                    let dial = f.dial().or(bg_c.dial());
                    let found = match dial.and_then(|d| Some((d, steps[d]?))) {
                        None => shown_ratio(f, bg_c, 0.0)
                            .filter(|r| *r < TEXT_CONTRAST)
                            .map(|r| (r, None)),
                        Some(_) if seen.contains(&[f, bg_c]) => None,
                        Some((dial, steps)) => {
                            seen.push([f, bg_c]);
                            over_range(f, bg_c, dial, steps)
                        }
                    };
                    let Some((ratio, range)) = found else {
                        continue;
                    };
                    if lowest.as_ref().is_none_or(|l| ratio < l.ratio) {
                        lowest = Some(Lowest {
                            ratio,
                            tuple,
                            side,
                            residual: a || b,
                            range,
                        });
                    }
                }
            }
            if let Some(low) = lowest {
                let modes = modes_of(design, low.tuple);
                let at = if modes.is_empty() {
                    String::new()
                } else {
                    format!(" {modes},")
                };
                let (value, share) = low.range.map_or_else(Default::default, |r| {
                    let dial = &design.dials[r.dial].name.value;
                    (
                        format!(" at {dial}={}", exact_num::js(r.value)),
                        format!(", at {} of {} values", r.below, r.count),
                    )
                });
                let fell = if low.residual {
                    "; a role or platform colour is read at its fallback"
                } else {
                    ""
                };
                out.push(Diagnostic::new(
                    "forma-contrast",
                    format!(
                        "`{}` on `{pair}` is {:.2}:1 in{at} {}{value}: below {TEXT_CONTRAST}:1, WCAG's ratio for text{share}{fell}",
                        t.name,
                        low.ratio,
                        if low.side == 0 { "light" } else { "dark" }
                    ),
                    declared.name.line,
                    declared.name.col,
                ));
            }
        }
    }
    out
}

/// One side of a pair as a host shows it: its 8-bit sRGB clip, or the formula
/// that gives one at each value of a run-time dial.
#[derive(Clone, Copy, PartialEq)]
enum Shown {
    Fixed([f64; 4]),
    Dial(Follow),
}

impl Shown {
    fn of(h: &Half) -> Shown {
        match h {
            Half::Dial(f) => Shown::Dial(**f),
            h => Shown::Fixed(half_rgba(h)),
        }
    }

    fn dial(self) -> Option<usize> {
        match self {
            Shown::Fixed(_) => None,
            Shown::Dial(f) => Some(f.dial),
        }
    }

    fn at(self, v: f64) -> [f64; 4] {
        match self {
            Shown::Fixed(c) => c,
            Shown::Dial(f) => rgba(f.formula.at(v).srgb8()),
        }
    }
}

/// Where a pair is at its lowest, below the text ratio.
struct Lowest {
    ratio: f64,
    tuple: usize,
    side: usize,
    residual: bool,
    range: Option<OverRange>,
}

/// The value of a run-time dial where a pair is at its lowest, and at how
/// many of its values the pair is below the text ratio.
struct OverRange {
    dial: usize,
    value: f64,
    below: usize,
    count: usize,
}

/// A pair's ratio where the dial is `v`, as the badges show it, two places
/// cut, never rounded up past the line: 4.499 is 4.49, below 4.5.
fn shown_ratio(f: Shown, b: Shown, v: f64) -> Option<f64> {
    ratio_rgba(f.at(v), b.at(v)).map(|r| (r * 100.0).floor() / 100.0)
}

/// A pair's lowest ratio over a run-time dial's values, if any is below the
/// text ratio.
fn over_range(f: Shown, b: Shown, dial: usize, steps: Steps) -> Option<(f64, Option<OverRange>)> {
    let mut lowest = TEXT_CONTRAST;
    let mut range = OverRange {
        dial,
        value: 0.0,
        below: 0,
        count: 0,
    };
    for v in steps.iter() {
        let r = shown_ratio(f, b, v)?;
        range.count += 1;
        range.below += usize::from(r < TEXT_CONTRAST);
        if r < lowest {
            (lowest, range.value) = (r, v);
        }
    }
    (range.below > 0).then_some((lowest, Some(range)))
}

/// Tuple `tuple`'s modes off their defaults, `axis=value`, the first axis
/// most significant.
fn modes_of(design: &Design, tuple: usize) -> String {
    let mut rest = tuple;
    let mut picks = Vec::with_capacity(design.axes.len());
    for a in design.axes.iter().rev() {
        let n = a.values.len().max(1);
        let v = rest % n;
        rest /= n;
        if v != 0 {
            picks.push((a.name.value.as_str(), a.values[v].as_str()));
        }
    }
    let mut out = String::with_capacity(picks.len() * 16);
    for (i, (axis, val)) in picks.into_iter().rev().enumerate() {
        if i > 0 {
            out.push(' ');
        }
        out.push_str(axis);
        out.push('=');
        out.push_str(val);
    }
    out
}

/// The lowest contrast of a design's accent.
#[derive(Debug, Clone, PartialEq)]
pub struct AccentContrast {
    /// WCAG's ratio, truncated to the same two places as a pair's.
    pub ratio: f64,
    /// Whether it falls in dark.
    pub dark: bool,
    /// The run-time dial that the accent follows there, and its value.
    pub at: Option<(String, f64)>,
}

impl AccentContrast {
    /// Keep the lowest of `lowest` and what `ink` has over `under`, at each value of a dial.
    fn lower(
        lowest: &mut Option<AccentContrast>,
        design: &Design,
        [ink, under]: [Shown; 2],
        dark: bool,
    ) {
        let dial = ink.dial().or(under.dial()).map(|d| &design.dials[d]);
        let range = dial.and_then(|d| Some((d, Steps::of(d)?)));
        let mut keep = |v: f64, at: Option<&str>| {
            let Some(ratio) = shown_ratio(ink, under, v) else {
                return;
            };
            if lowest.as_ref().is_none_or(|l| ratio < l.ratio) {
                let at = at.map(|name| (name.to_owned(), v));
                *lowest = Some(AccentContrast { ratio, dark, at });
            }
        };
        match range {
            Some((dial, steps)) => steps.iter().for_each(|v| keep(v, Some(&dial.name.value))),
            None => keep(0.0, None),
        }
    }

    /// The scheme it falls in, and the dial's value there: `dark at hue=187`.
    pub fn place(&self) -> String {
        let scheme = if self.dark { "dark" } else { "light" };
        match &self.at {
            Some((dial, v)) => format!("{scheme} at {dial}={}", exact_num::js(*v)),
            None => scheme.to_owned(),
        }
    }
}

/// The lowest contrast white text has over the colour of the token that
/// overrides `role` (by the schema's name), over the tuples, both schemes
/// and the values of a run-time dial: what a filled button's white
/// label reads at on `AccentColor` (LLP 1116.019 D3). None when no token
/// overrides the role or its colour is the host's.
pub fn white_over(folding: &Folding, role: &str) -> Option<AccentContrast> {
    let mut tokens = folding.tokens.iter();
    let t = tokens.find(|t| t.role.as_deref() == Some(role))?;
    white_over_token(&folding.design, t)
}

/// Minimum contrast for a prominent control's white label (LLP 1116.019 D3).
pub const LABEL_CONTRAST: f64 = 3.0;

fn white_over_token(design: &Design, t: &Checked) -> Option<AccentContrast> {
    const WHITE: Shown = Shown::Fixed([1.0, 1.0, 1.0, 1.0]);
    let mut lowest = None;
    for v in t.values.iter().filter_map(Value::color) {
        let sides = match v {
            Folded::One(h) => [h, h],
            Folded::Pair(l, d) => [l, d],
            Folded::Host(_) => continue,
        };
        for (dark, h) in [false, true].into_iter().zip(sides) {
            AccentContrast::lower(&mut lowest, design, [WHITE, Shown::of(h)], dark);
        }
    }
    lowest
}

/// The lowest contrast of `AccentColor` as a link's text on the page. The page is the design's
/// `Canvas` or `-exact-background`, else the web's own. An accent of one colour on a page the
/// design gives no second side is read in light alone, since its app may have no dark page. None
/// when no token overrides the accent.
pub fn accent_as_text(Folding { design, tokens, .. }: &Folding) -> Option<AccentContrast> {
    const NIGHT: f64 = 18.0 / 255.0;
    const PAGE: [Shown; 2] = [
        Shown::Fixed([1.0; 4]),
        Shown::Fixed([NIGHT, NIGHT, NIGHT, 1.0]),
    ];
    let role = |name: &str| tokens.iter().find(|t| t.role.as_deref() == Some(name));
    let page = role("Canvas").or_else(|| role("background"));
    let sides = |value: Option<&Value>| match value.and_then(Value::color) {
        Some(Folded::One(h)) => Some([Shown::of(h); 2]),
        Some(Folded::Pair(l, d)) => Some([Shown::of(l), Shown::of(d)]),
        _ => None,
    };
    let mut lowest = None;
    for (tuple, value) in role("AccentColor")?.values.iter().enumerate() {
        let Some(ink) = sides(Some(value)) else {
            continue;
        };
        let ground = page.map(|t| t.values.get(tuple));
        let Some(under) = ground.map_or(Some(PAGE), &sides) else {
            continue;
        };
        let pair = |v: Option<&Value>| matches!(v.and_then(Value::color), Some(Folded::Pair(..)));
        let paired = pair(Some(value)) || pair(ground.flatten());
        for side in 0..=usize::from(paired) {
            AccentContrast::lower(&mut lowest, design, [ink[side], under[side]], side == 1);
        }
    }
    lowest
}

/// WCAG 2's contrast ratio of a text colour over a background, each
/// `#rrggbb[aa]`, the text composited over the background; none when the
/// background is not opaque or either is no such colour.
pub fn ratio(fg: &str, bg: &str) -> Option<f64> {
    ratio_rgba(hex_rgba(fg)?, hex_rgba(bg)?)
}

/// Whether an `exports` line (D7) names token `name`, which overrides `role`
/// if it does: its name, or the role in any spelling a row may write
/// (`canvastext`, `secondary-label` for `-exact-secondary-label`).
pub fn exports_names(line: &str, name: &str, role: Option<&str>) -> bool {
    let spelled = |a: &str, b: &str| {
        a.eq_ignore_ascii_case(b) || a.eq_ignore_ascii_case(b.trim_start_matches("-exact-"))
    };
    line == name || role.is_some_and(|r| spelled(line, r) || spelled(line, name))
}

/// A value's fallback pair (D7): light and dark, roles at theirs.
pub fn fallback(value: &Folded, vocab: &Vocab) -> Option<[String; 2]> {
    match value {
        Folded::One(h) => {
            let c = h.clip();
            Some([c.clone(), c])
        }
        Folded::Pair(l, d) => Some([l.clip(), d.clip()]),
        Folded::Host(Host::Role(row)) => vocab.roles.iter().find(|r| r.matches_row(row)).map(|r| {
            r.fallback.clone().map(|c| match exact_color::parse(&c) {
                Some(exact_color::Parsed::Legacy(c, _)) => Half::legacy(c).clip(),
                _ => c,
            })
        }),
        Folded::Host(Host::Platform(_, pair)) => Some(pair.clone()),
    }
}

impl Folding {
    /// The IR, `forma.json` (D2): generated, never committed.
    pub fn ir(&self) -> String {
        ir::write(self)
    }

    /// A token's value for one tuple, by name.
    pub fn value(&self, name: &str, tuple: usize) -> Option<&Value> {
        self.tokens
            .iter()
            .find(|t| t.name == name)
            .and_then(|t| t.values.get(tuple))
    }

    /// The tuple for `axis=value` pairs, the rest at their defaults.
    pub fn tuple(&self, modes: &[(&str, &str)]) -> Option<usize> {
        let mut tuple = 0;
        for axis in &self.design.axes {
            let chosen = modes
                .iter()
                .find(|(a, _)| *a == axis.name.value)
                .map_or(Some(0), |(_, v)| axis.values.iter().position(|x| x == v))?;
            tuple = tuple * axis.values.len() + chosen;
        }
        modes
            .iter()
            .all(|(a, _)| self.design.axes.iter().any(|x| x.name.value == *a))
            .then_some(tuple)
    }
}
