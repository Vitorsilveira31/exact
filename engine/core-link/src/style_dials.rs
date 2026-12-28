//! Which colours of a declaration follow a dial (LLP 1172.020 E10). A colour is known by the
//! token that it comes from, never by its value: the declaration is parsed twice, with a mark
//! for each such token in place of its colour. The two sets of marks share no colour, so only
//! a place that a token fills differs between the answers.
use super::theme_batch::{self, Read};
use super::{set, set_binding_style, Roles};
use crate::Declaration;
use exact_color::dial::{replaced, resolved, Colour, Formula, Hue, Mix, MixSide};
use exact_color::{Interpolation, Wide};
use exact_core_plan::dials::{colours, Dial, Dialed, Ramp, Stop, MAX_RAMP};
use exact_core_plan::{modes, BindingKey};
use exact_kernel_style::{gradient::BackgroundImage, StyleId, StyleProps};
use exact_plan::{BindingsRow, Plan, Value};

const _: () = {
    use exact_scene::{GradientRamp, GradientStop};
    let stops = core::mem::size_of::<GradientRamp>() - core::mem::offset_of!(GradientRamp, stops);
    assert!(MAX_RAMP * core::mem::size_of::<GradientStop>() == stops);
};

/// Whether a dial changes one of the tokens `read`.
pub(super) fn any(plan: &Plan, read: &[Box<str>]) -> bool {
    let rows = read.iter().filter_map(|name| modes::token(plan, name));
    let mut rows = rows.map(|row| &plan.theme[usize::from(row) - 1]);
    plan.has_dials() && rows.any(|row| modes::slices(plan, row).any(exact_color::dial::follows))
}

/// `text`, which row `index` of the theme has in some mode, as the kernel reads it. None where
/// no side of it follows a dial.
pub(super) fn read(plan: &Plan, index: usize, text: &str, read: Read) -> Option<String> {
    match read {
        Read::Default => resolved(text, |dial| plan.dial_default(dial)),
        Read::Mark(second) => replaced(text, |side, colour, _| {
            Some(mark(index, side, second, colour))
        }),
    }
}

/// The design's accent as the kernel reads it now. None where no dial changes it. The kernel's
/// table leaves the accent out, so the read is recorded here.
pub(super) fn accent(plan: &Plan) -> Option<String> {
    let mut rows = plan.theme.iter();
    let index = rows.position(|row| plan.str(row.role).eq_ignore_ascii_case("AccentColor"))?;
    let row = &plan.theme[index];
    let (tuple, how) = theme_batch::now(plan);
    let text = read(plan, index, modes::slice(plan, row, tuple), how)?;
    exact_kernel_style::style::theme::note(plan.str(row.name));
    Some(text)
}

/// The 24 bits of the red, green and blue hold the token's row, the side and the set. The
/// syntax is a modern one, as that of the formula is, and the alpha is the formula's, which no
/// dial changes.
fn mark(index: usize, side: usize, second: bool, colour: Colour) -> String {
    let id = (index << 2 | side << 1 | usize::from(second)) as u32;
    let [_, r, g, b] = id.to_be_bytes().map(|byte| f64::from(byte) / 255.);
    format!("color(srgb {r} {g} {b} / {})", colour.at(0.).alpha)
}

/// The row and the side that a place holds, whose colours in the two answers differ.
fn marked([first, second]: [u32; 2]) -> Option<(usize, usize)> {
    let id = (first >> 8) as usize;
    (id & 1 == 0 && second == first + (1 << 8)).then_some((id >> 2, id >> 1 & 1))
}

/// The formula at one side of `text`.
fn dial(plan: &Plan, text: &str, at: usize) -> Option<Dial> {
    let mut found = None;
    replaced(text, |side, colour, name| {
        if side == at {
            let mut dials = plan.dials.iter();
            let row = dials.position(|row| plan.str(row.name) == name);
            found = row.and_then(|row| Some(Dial(u8::try_from(row).ok()?, colour)));
        }
        Some(String::new())
    });
    found
}

/// The formulas of the two marked answers for one declaration, whose token `text` gives by its
/// row, and the first answer with its marks computed at the dials' defaults.
fn dialed(
    plan: &Plan,
    [mut first, mut second]: [Declaration; 2],
    ramps: Box<[Ramp]>,
    text: impl Fn(usize) -> String,
) -> Option<(Declaration, Option<Dialed>)> {
    let mut places = [Vec::new(), Vec::new()];
    for (declaration, places) in [&mut first, &mut second].into_iter().zip(&mut places) {
        colours(declaration, &mut |colour| places.push(*colour));
    }
    let [ours, theirs] = places;
    let mut found = Vec::new();
    for (at, pair) in ours.into_iter().zip(theirs).enumerate() {
        if let Some((row, side)) = marked(pair.into()) {
            found.push((u8::try_from(at).ok()?, dial(plan, &text(row), side)?));
        }
    }
    if found.is_empty() && ramps.is_empty() {
        return Some((first, None));
    }
    let dialed = Dialed {
        value: 0,
        colours: found.into(),
        ramps,
    };
    let defaults: Vec<_> = plan.dials.iter().map(|d| d.initial.to_bits()).collect();
    Some((dialed.fill(&first, &defaults), Some(dialed)))
}

/// The appearances of a `background-image` that have a stop which follows a dial.
fn ramps(
    plan: &Plan,
    [first, second]: [BackgroundImage; 2],
    text: impl Fn(usize) -> String,
) -> Option<Box<[Ramp]>> {
    let mut ramps = Vec::new();
    let layers = first.layers().iter().zip(second.layers()).rev();
    for (layer, (first, second)) in layers.enumerate() {
        let [first, second] = [first.spaced(), second.spaced()];
        for dark in [false, true] {
            let Some(((how, ours), (_, theirs))) = first.mixed(dark).zip(second.mixed(dark)) else {
                continue;
            };
            let stops = ours.iter().zip(&theirs).map(|(ours, theirs)| {
                let pair = [ours.1, theirs.1].map(|c| c.srgb8().packed());
                let stop = match marked(pair) {
                    Some((row, side)) => Stop::Dial(dial(plan, &text(row), side)?),
                    None => Stop::Fixed(ours.1),
                };
                Some((ours.0.to_bits(), stop))
            });
            let stops: Box<[_]> = stops.collect::<Option<_>>()?;
            if stops.iter().any(|(_, stop)| matches!(stop, Stop::Dial(_))) {
                ramps.push(Ramp {
                    layer: u8::try_from(layer).ok()?,
                    dark,
                    how,
                    stops,
                });
            }
        }
    }
    Some(ramps.into())
}

/// The declaration in the modes of `tuple`, at the dials' defaults, with its formulas.
pub(super) fn vary(
    plan: &Plan,
    binding: &BindingsRow,
    value: &Value,
    tuple: usize,
    parse: impl Fn() -> Option<Declaration>,
) -> Option<(Declaration, Option<Dialed>)> {
    let at = |second| theme_batch::at(plan, tuple, Read::Mark(second), &parse);
    let text = |row: usize| modes::slice(plan, &plan.theme[row], tuple).to_owned();
    let image = |second| {
        theme_batch::at(plan, tuple, Read::Mark(second), || {
            let mut patch = StyleProps::default();
            set_binding_style(&mut patch, binding, value, plan).ok()?;
            Some(patch.background_image.clone())
        })
    };
    let ramps = match binding.is_style(StyleId::BackgroundImage) {
        true => ramps(plan, [image(false)?, image(true)?], text)?,
        false => Box::default(),
    };
    dialed(plan, [at(false)?, at(true)?], ramps, text)
}

/// What a text takes from a token with this `value`, where that follows a dial. None for a
/// value that has no formula of its own.
pub(super) fn ink(
    plan: &Plan,
    binding: &BindingsRow,
    value: &Value,
    allow_roles: Roles,
) -> Option<Declaration> {
    let raw = value
        .as_str()
        .filter(|_| binding.is_style(StyleId::TextColor))?;
    let at = |second| {
        let text = replaced(raw, |side, colour, _| Some(mark(0, side, second, colour)))?;
        set(plan, binding, &Value::str(&text), allow_roles)
    };
    let answers = [at(false)?, at(true)?];
    let (declaration, dial) = dialed(plan, answers, Box::default(), |_| raw.to_owned())?;
    Some(modes::Moded::dialed(&[0], vec![declaration], vec![dial?]))
}

fn formula(formula: &Formula) -> String {
    let Formula {
        l,
        a,
        c0,
        c1,
        peak,
        n,
        hue: Hue::Own(k),
    } = formula;
    format!("Formula {{ l: {l:?}, a: {a:?}, c0: {c0:?}, c1: {c1:?}, peak: {peak:?}, n: {n}, hue: Hue::Own({k:?}) }}")
}

fn wide(colour: &Wide) -> String {
    let Wide {
        space,
        c,
        alpha,
        missing,
    } = colour;
    format!("Wide {{ space: Space::{space:?}, c: {c:?}, alpha: {alpha:?}, missing: {missing:?} }}")
}

fn interpolation(how: &Interpolation) -> String {
    let Interpolation { space, hue } = how;
    format!("Interpolation {{ space: MixSpace::{space:?}, hue: HueMethod::{hue:?} }}")
}

/// The Rust source of the formulas, where `exact_core_plan::dials` is in scope, and a comma.
pub(crate) fn emit(dialed: &Dialed) -> String {
    let dial = |Dial(row, colour): &Dial| match colour {
        Colour::One(one) => format!("Dial({row}, Colour::One({}))", formula(one)),
        Colour::Mix(Mix { how, sides, shares }) => {
            let sides = sides.each_ref().map(|side| match side {
                MixSide::Fixed(colour) => format!("MixSide::Fixed({})", wide(colour)),
                MixSide::Dial(one) => format!("MixSide::Dial({})", formula(one)),
            });
            format!(
                "Dial({row}, Colour::Mix(Mix {{ how: {}, sides: [{}], shares: {shares:?} }}))",
                interpolation(how),
                sides.join(", ")
            )
        }
    };
    let colours = dialed
        .colours
        .iter()
        .map(|(at, d)| format!("({at}, {}),", dial(d)));
    let ramps = dialed.ramps.iter().map(|ramp| {
        let Ramp {
            layer,
            dark,
            how,
            stops,
        } = ramp;
        let stops = stops.iter().map(|(at, stop)| match stop {
            Stop::Dial(d) => format!("({at}, Stop::Dial({})),", dial(d)),
            Stop::Fixed(colour) => format!("({at}, Stop::Fixed({})),", wide(colour)),
        });
        format!(
            "Ramp {{ layer: {layer}, dark: {dark}, how: {}, stops: Box::new([{}]) }},",
            interpolation(how),
            stops.collect::<String>()
        )
    });
    format!(
        "Dialed {{ value: {}, colours: Box::new([{}]), ramps: Box::new([{}]) }},",
        dialed.value,
        colours.collect::<String>(),
        ramps.collect::<String>()
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    use exact_color::{HueMethod, MixSpace, Space};

    /// An expression and its source without the spaces, which the two write differently.
    macro_rules! source {
        ($value:expr) => {
            ($value, stringify!($value))
        };
    }

    /// The hosts that paint a gradient refuse a dial, so no product compiles this yet.
    #[test]
    fn the_source_of_a_gradient_makes_the_same_formulas() {
        let (dialed, source) = source!(Dialed {
            value: 1,
            colours: Box::new([(
                3,
                Dial(
                    0,
                    Colour::One(Formula {
                        l: 0.54,
                        a: 0.5,
                        c0: 0.11,
                        c1: 0.1,
                        peak: 295.0,
                        n: 3,
                        hue: Hue::Own(-60.0)
                    })
                )
            ),]),
            ramps: Box::new([Ramp {
                layer: 2,
                dark: true,
                how: Interpolation {
                    space: MixSpace::Oklab,
                    hue: HueMethod::Shorter
                },
                stops: Box::new([
                    (
                        0,
                        Stop::Dial(Dial(
                            1,
                            Colour::Mix(Mix {
                                how: Interpolation {
                                    space: MixSpace::Oklch,
                                    hue: HueMethod::Longer
                                },
                                sides: [
                                    MixSide::Fixed(Wide {
                                        space: Space::Oklch,
                                        c: [0.5, 0.1, 240.0],
                                        alpha: 1.0,
                                        missing: [false, false, false, false]
                                    }),
                                    MixSide::Dial(Formula {
                                        l: 1.0,
                                        a: 1.0,
                                        c0: 0.0,
                                        c1: 0.0,
                                        peak: 0.0,
                                        n: 1,
                                        hue: Hue::Own(0.0)
                                    })
                                ],
                                shares: [85.0, 15.0]
                            })
                        ))
                    ),
                    (
                        1065353216,
                        Stop::Fixed(Wide {
                            space: Space::Srgb,
                            c: [1.0, 0.0, 0.25],
                            alpha: 1.0,
                            missing: [false, false, false, true]
                        })
                    ),
                ]),
            },])
        });
        let bare = |text: &str| {
            text.replace([' ', '\n'], "")
                .replace(",)", ")")
                .replace(",]", "]")
                .replace(",}", "}")
        };
        assert_eq!(bare(emit(&dialed).trim_end_matches(',')), bare(source));
    }
}
