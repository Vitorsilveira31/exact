//! The modes of a design: the values its axes take, and the colours that follow them or a
//! dial that changes while the app runs. A
//! colour is found by its token's name, so a literal that spells the default of a token, or
//! another token with that default, keeps its own.
use crate::{Declaration, StyleLink};
use alloc::{boxed::Box, format, string::String, vec::Vec};
use exact_core::{layout_seam::Modes, style_ir::StyleValue, CoreFault, Turn};
use exact_plan::{BindingKind, BindingsRow, Code, Plan, ThemeRow, Value};

/// A declaration for each mode, each distinct one held once.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Moded {
    /// The declaration of each mode, as [`Modes`] packs one.
    pub by: Box<[u8]>,
    pub values: Box<[Declaration]>,
    /// The formulas of the values that follow a dial.
    #[cfg(exact_dials)]
    pub dials: Box<[crate::dials::Dialed]>,
}

impl Moded {
    pub fn declare(by: &[u8], values: Vec<Declaration>) -> Declaration {
        Declaration::Moded(Box::new(Self {
            by: by.into(),
            values: values.into(),
            #[cfg(exact_dials)]
            dials: Box::default(),
        }))
    }

    /// [`Moded::declare`] where a value follows a dial.
    #[cfg(exact_dials)]
    pub fn dialed(
        by: &[u8],
        values: Vec<Declaration>,
        dials: Vec<crate::dials::Dialed>,
    ) -> Declaration {
        Declaration::Moded(Box::new(Self {
            by: by.into(),
            values: values.into(),
            dials: dials.into(),
        }))
    }
}

struct Axis<'p> {
    name: &'p str,
    values: &'p str,
    count: usize,
    shift: u32,
    mask: u8,
}

/// The axes in declared order. The design holds at most 64 modes, so the bits of all its
/// axes fit in a byte.
fn axes(p: &Plan) -> impl Iterator<Item = Axis<'_>> {
    let mut end = 0;
    p.axes.iter().map(move |row| {
        let values = p.str(row.values);
        let count = values.split('|').count();
        let width = usize::BITS - (count - 1).leading_zeros();
        let shift = end;
        end += width;
        Axis {
            name: p.str(row.name),
            values,
            count,
            shift,
            mask: (((1u32 << width) - 1) << shift) as u8,
        }
    })
}

fn bits(p: &Plan) -> u32 {
    axes(p).map(|axis| axis.mask.count_ones()).sum()
}

/// The tuple of each packed mode, in the order of a token's slices. A pattern no value of an
/// axis has stands for the default.
pub fn tuples(p: &Plan) -> impl Iterator<Item = usize> + '_ {
    (0..1u32 << bits(p)).map(move |mode| {
        axes(p)
            .try_fold(0, |tuple, axis| {
                let value = (mode as usize & usize::from(axis.mask)) >> axis.shift;
                (value < axis.count).then_some(tuple * axis.count + value)
            })
            .unwrap_or(0)
    })
}

/// The tuple of the packed `mode`.
pub(crate) fn tuple(p: &Plan, mode: u8) -> u32 {
    tuples(p).nth(usize::from(mode)).unwrap_or_default() as u32
}

/// `mode` with `value` on the axis `name`.
fn set(p: &Plan, mode: u8, name: &str, value: &str) -> Option<u8> {
    let axis = axes(p).find(|axis| axis.name == name)?;
    let at = axis.values.split('|').position(|v| v == value)?;
    Some(mode & !axis.mask | (at << axis.shift) as u8)
}

/// `mode` of the plan `old` as `p` packs it. An axis or a value that `p` lacks takes the default.
pub(crate) fn carried(old: &Plan, mode: u8, p: &Plan) -> u8 {
    axes(old).fold(0, |window, axis| {
        let at = usize::from(mode & axis.mask) >> axis.shift;
        let value = axis.values.split('|').nth(at);
        let next = value.and_then(|value| set(p, window, axis.name, value));
        next.unwrap_or(window)
    })
}

/// The modes that `-exact-mode` pins, `axis=value` for each axis it names. A pin the design
/// does not declare pins nothing, as on the web.
pub fn pin(p: &Plan, text: &str) -> StyleValue {
    let mut words = text.split([' ', ',']).filter(|word| !word.is_empty());
    let pinned = words.try_fold((0, 0), |(mask, mode), word| {
        let (name, value) = word.split_once('=')?;
        let axis = axes(p).find(|axis| axis.name == name && mask & axis.mask == 0)?;
        Some((mask | axis.mask, set(p, mode, name, value)?))
    });
    let (mask, mode) = pinned.unwrap_or_default();
    Modes::pin(mask, mode)
}

/// Whether a mode or a dial changes this token, and the engine can follow it.
pub fn follows(p: &Plan, row: &ThemeRow) -> bool {
    row.kind == 0 && (row.slices.len != 0 || dials(p, row))
}

fn dials(p: &Plan, row: &ThemeRow) -> bool {
    #[cfg(exact_dials)]
    return p.has_dials() && exact_color::dial::follows(p.str(row.value));
    #[cfg(not(exact_dials))]
    {
        let _ = (p, row);
        false
    }
}

/// The one-based row of the colour token `name` that a mode or a dial changes.
pub fn token(p: &Plan, name: &str) -> Option<u16> {
    let at = (p.theme.iter()).position(|row| follows(p, &row) && p.str(row.name) == name)?;
    u16::try_from(at + 1).ok()
}

/// The token's value in the modes of `tuple`. One that no axis changes has the same in all.
pub fn slice<'p>(p: &'p Plan, row: &ThemeRow, tuple: usize) -> &'p str {
    p.str(match row.slices.len {
        0 => row.value,
        _ => p.theme_slices[row.slices.start as usize + tuple].value,
    })
}

/// The token's distinct places for a value: one for each tuple, or a single one.
pub fn slices<'p>(p: &'p Plan, row: &ThemeRow) -> impl Iterator<Item = &'p str> {
    let row = row.clone();
    (0..row.slices.len.max(1) as usize).map(move |tuple| slice(p, &row, tuple))
}

/// Whether the token still has the values that a product was built with.
pub fn has_values(p: &Plan, name: &str, values: &[&str]) -> bool {
    p.theme
        .iter()
        .any(|row| p.str(row.name) == name && slices(p, &row).eq(values.iter().copied()))
}

/// The role that this token is in some mode, where a platform draws that role in the tint
/// around it. A fixed token that names one is refused too.
#[cfg(not(exact_core_no_std))]
pub fn tint<'p>(p: &'p Plan, row: &ThemeRow) -> Option<&'p str> {
    let tinted = |text: &str| {
        let name = text.strip_prefix("-exact-").unwrap_or(text);
        exact_schema::COLOR_ROLES.iter().any(|role| {
            role.name.eq_ignore_ascii_case(name) && [role.ios, role.macos].contains(&"@tint")
        })
    };
    slices(p, row).find(|text| tinted(text))
}

/// Why a native host refuses the design: a mode changes a token other than a colour, or makes
/// one the tint.
#[cfg(not(exact_core_no_std))]
pub fn refusal(p: &Plan) -> Option<String> {
    let mut why = Vec::new();
    let tokens = (p.theme.iter())
        .filter(|row| row.slices.len != 0 && !follows(p, row))
        .map(|row| format!("`{}`", p.str(row.name)))
        .collect::<Vec<_>>();
    if !tokens.is_empty() {
        why.push(format!(
            "In a native app, a mode changes only colours. Remove the `when` lines of {}, or target the web.",
            tokens.join(", ")
        ));
    }
    for row in p.theme.iter().filter(|row| follows(p, row)) {
        if let Some(role) = tint(p, &row) {
            why.push(format!(
                "In a native app, a token that a mode changes needs its own colour in every mode. Replace `{role}` in `{}` with a colour such as `light-dark(#007aff, #0a84ff)`, or target the web.",
                p.str(row.name)
            ));
        }
    }
    (!why.is_empty()).then(|| why.join(" "))
}

/// The declaration that a text reads a token's value through.
pub const INK: BindingsRow = BindingsRow {
    kind: BindingKind::Style,
    id: crate::vocab::StyleId::TextColor as u16,
    expr: Code { offset: 0, len: 0 },
    written: true,
};

/// The design's modes with `window` in force, and what a text takes from each token there.
/// A token no text reads has no value in a product.
pub(crate) fn open(p: &Plan, parse: Option<StyleLink>, window: u8) -> Modes {
    let mut inks = Vec::new();
    if let Some(parse) = parse.filter(|_| p.theme.iter().any(|row| follows(p, &row))) {
        inks.extend(ink_texts(p).map(|text| {
            let declared = text.and_then(|text| parse(p, &INK, &Value::str(text)));
            match declared.as_ref().map(|declared| &declared.in_modes()[0]) {
                Some(Declaration::Set(value)) => *value,
                _ => StyleValue::Auto,
            }
        }));
    }
    #[allow(unused_mut)]
    let mut modes = Modes::new(window, bits(p), inks);
    #[cfg(exact_dials)]
    if p.has_dials() {
        modes.dials = crate::dials::initial(p);
        modes.dialled = (p.theme.iter()).map(|row| dialled(p, &row)).collect();
    }
    modes
}

/// The dials that the colour of a token follows in some mode.
#[cfg(exact_dials)]
pub(crate) fn dialled(p: &Plan, row: &exact_plan::ThemeRow) -> exact_core::layout_seam::DialSet {
    let mut dials = 0;
    for text in slices(p, row).filter(|_| row.kind == 0) {
        exact_color::dial::replaced(text, |_, _, name| {
            let dial = p.dials.iter().position(|dial| p.str(dial.name) == name);
            let dial = dial.and_then(|dial| u8::try_from(dial).ok());
            dials |= dial.map_or(0, exact_core::layout_seam::dial_set);
            None
        });
    }
    dials
}

/// What a text reads for each token in each packed mode, in the order of [`Modes::inks`].
/// None for a token that nothing changes.
pub(crate) fn ink_texts(p: &Plan) -> impl Iterator<Item = Option<&str>> {
    p.theme.iter().flat_map(move |row| {
        let follows = follows(p, row);
        tuples(p).map(move |tuple| follows.then(|| slice(p, row, tuple)))
    })
}

/// Take each `setMode` from a turn's commands. The last one on an axis stands, and one the
/// design does not declare changes nothing.
pub(crate) fn stage(
    p: &Plan,
    turn: &mut Turn<'_>,
    commands: &mut Vec<(String, Vec<Value>)>,
    journal: &mut Vec<String>,
) -> Result<(), CoreFault> {
    let before = turn.modes().window;
    let mut window = before;
    commands.retain(|(name, args)| {
        if name != "setMode" {
            return true;
        }
        let [axis, value] = args.as_slice() else {
            return false;
        };
        let (axis, value) = (axis.as_str(), value.as_str());
        match (axis.zip(value)).and_then(|(axis, value)| set(p, window, axis, value)) {
            Some(mode) => window = mode,
            None => journal.push(format!(
                "setMode requires a declared axis and value: {}, {}",
                axis.unwrap_or_default(),
                value.unwrap_or_default(),
            )),
        }
        false
    });
    if window == before {
        return Ok(());
    }
    let modes = Modes {
        window,
        ..turn.modes().clone()
    };
    turn.set_modes(modes)
}
