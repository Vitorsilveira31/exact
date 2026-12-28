//! SVG length values and the spellings of an element's own props (LLP 1055.000 D4).

use super::{is_element, is_length_prop, FE};
use crate::{err, LowerError};
use contract_syntax::{Attr, BinOp, Expr, Span, TemplatePart};
use std::cell::Cell;

/// Each string literal `value` can be: through a ternary's or a `match`'s
/// arms, a type ascription, and a `let`'s body, where a read of the bound
/// name is its value. Like the length checks, the visits are bounded, as
/// shared derives can expand exponentially; past the bound the rest is the
/// runtime's.
pub(crate) fn each_literal(
    value: &Expr,
    check: &mut dyn FnMut(&str, Span) -> Result<(), LowerError>,
) -> Result<(), LowerError> {
    /// `bindings`: each `let` name in scope with its value; `None` for a
    /// `match` arm's binding, which shadows it.
    fn visit<'a>(
        value: &'a Expr,
        bindings: &mut Vec<(&'a str, Option<&'a Expr>)>,
        budget: &mut usize,
        check: &mut dyn FnMut(&str, Span) -> Result<(), LowerError>,
    ) -> Result<(), LowerError> {
        if *budget == 0 {
            return Ok(());
        }
        *budget -= 1;
        match value {
            Expr::Str(text, span) => check(text, *span),
            Expr::Ternary(_, yes, no, _) => {
                visit(yes, bindings, budget, check)?;
                visit(no, bindings, budget, check)
            }
            Expr::Match {
                var, some, none, ..
            } => {
                bindings.push((var, None));
                let some = visit(some, bindings, budget, check);
                bindings.pop();
                some?;
                visit(none, bindings, budget, check)
            }
            Expr::Typed(inner, ..) => visit(inner, bindings, budget, check),
            Expr::Let {
                name,
                value: bound,
                body,
                ..
            } => {
                bindings.push((name, Some(bound)));
                let body = visit(body, bindings, budget, check);
                bindings.pop();
                body
            }
            Expr::Ident(name, _) => {
                let Some(i) = bindings.iter().rposition(|(bound, _)| bound == name) else {
                    return Ok(());
                };
                let Some(bound) = bindings[i].1 else {
                    return Ok(());
                };
                visit(bound, &mut bindings[..i].to_vec(), budget, check)
            }
            _ => Ok(()),
        }
    }
    visit(value, &mut Vec::new(), &mut 4096, check)
}

// These props bypass CSS length resolution. NUL represents only unknown text;
// literal neighbors, including empty strings and separators, stay intact.
fn length_text(value: &Expr, bindings: &[(&str, &Expr)], budget: &Cell<usize>) -> String {
    if budget.get() == 0 {
        return "\0".into();
    }
    budget.set(budget.get() - 1);
    match value {
        Expr::Str(text, _) => text.clone(),
        Expr::Number(n, _) => exact_num::Shortest(*n).to_string(),
        Expr::Ident(name, _) => bindings
            .iter()
            .rposition(|(bound, _)| *bound == name)
            .map(|i| length_text(bindings[i].1, &bindings[..i], budget))
            .unwrap_or_else(|| "\0".into()),
        Expr::Template(parts, _) => parts
            .iter()
            .map(|part| match part {
                TemplatePart::Text(text) => text.clone(),
                TemplatePart::Expr(value) => length_text(value, bindings, budget),
            })
            .collect(),
        Expr::Binary(BinOp::Add, a, b, _) => {
            crate::keyframes::constant(value, &[]).unwrap_or_else(|| {
                length_text(a, bindings, budget) + &length_text(b, bindings, budget)
            })
        }
        Expr::Let {
            name, value, body, ..
        } => {
            let mut bindings = bindings.to_vec();
            bindings.push((name, value));
            length_text(body, &bindings, budget)
        }
        Expr::Typed(body, ..) => length_text(body, bindings, budget),
        _ => "\0".into(),
    }
}

pub(super) fn check_length(name: &str, value: &Expr) -> Result<(), LowerError> {
    // Shared derives can expand exponentially. Stop static inspection after a
    // bounded number of visits; larger expressions stay unchecked like dynamic inputs.
    check_length_fragment(name, value, "", "", &[], &Cell::new(4096))
}

fn check_length_fragment(
    name: &str,
    value: &Expr,
    prefix: &str,
    suffix: &str,
    bindings: &[(&str, &Expr)],
    budget: &Cell<usize>,
) -> Result<(), LowerError> {
    check_length_choices(name, value, prefix, suffix, bindings, budget)?;
    let text = format!("{prefix}{}{suffix}", length_text(value, bindings, budget));
    if budget.get() == 0 {
        return Ok(());
    }
    check_length_text(name, &text, value.span())
}

// Splice one choice at a time into its literal neighbors. Other independent
// choices remain unknown, so the work does not enumerate their combinations.
fn check_length_choices(
    name: &str,
    value: &Expr,
    prefix: &str,
    suffix: &str,
    bindings: &[(&str, &Expr)],
    budget: &Cell<usize>,
) -> Result<(), LowerError> {
    if budget.get() == 0 {
        return Ok(());
    }
    budget.set(budget.get() - 1);
    match value {
        Expr::Ternary(_, yes, no, _)
        | Expr::Match {
            some: yes,
            none: no,
            ..
        } => {
            check_length_fragment(name, yes, prefix, suffix, bindings, budget)?;
            check_length_fragment(name, no, prefix, suffix, bindings, budget)
        }
        Expr::Ident(bound, _) => {
            if let Some(i) = bindings.iter().rposition(|(name, _)| *name == bound) {
                check_length_choices(name, bindings[i].1, prefix, suffix, &bindings[..i], budget)?;
            }
            Ok(())
        }
        Expr::Let {
            name: bound,
            value,
            body,
            ..
        } => {
            let mut bindings = bindings.to_vec();
            bindings.push((bound, value));
            check_length_choices(name, body, prefix, suffix, &bindings, budget)
        }
        Expr::Typed(body, ..) => check_length_choices(name, body, prefix, suffix, bindings, budget),
        Expr::Template(parts, _) => {
            let text: Vec<_> = parts
                .iter()
                .map(|part| match part {
                    TemplatePart::Text(text) => text.clone(),
                    TemplatePart::Expr(value) => length_text(value, bindings, budget),
                })
                .collect();
            for (i, part) in parts.iter().enumerate() {
                if let TemplatePart::Expr(value) = part {
                    check_length_choices(
                        name,
                        value,
                        &format!("{prefix}{}", text[..i].concat()),
                        &format!("{}{suffix}", text[i + 1..].concat()),
                        bindings,
                        budget,
                    )?;
                }
            }
            Ok(())
        }
        Expr::Binary(BinOp::Add, a, b, _) => {
            check_length_choices(
                name,
                a,
                prefix,
                &format!("{}{suffix}", length_text(b, bindings, budget)),
                bindings,
                budget,
            )?;
            check_length_choices(
                name,
                b,
                &format!("{prefix}{}", length_text(a, bindings, budget)),
                suffix,
                bindings,
                budget,
            )
        }
        _ => Ok(()),
    }
}

fn check_length_text(name: &str, text: &str, span: Span) -> Result<(), LowerError> {
    use exact_kernel_style::svg::Length;

    let keywords = exact_kernel_style::PropId::from_name(name)
        .and_then(exact_kernel_style::svg::length::AttributeLength::of)
        .map_or(&[][..], |grammar| grammar.keywords);
    if keywords.contains(&text.trim_matches(|c: char| c == '\0' || c.is_whitespace())) {
        return Ok(());
    }
    let refuse = |value: &str| {
        err(
            "lower-svg-length",
            format!("`{value}` on SVG `{name}` is refused: use user units (unitless), px, in, cm, mm, Q, pt, pc or %, with no space before the unit"),
            span,
        )
    };
    if let Some((before, _)) = text.split_once('(') {
        let before = before.trim_end();
        let start = before
            .trim_end_matches(|c: char| c.is_ascii_alphabetic() || c == '-')
            .len();
        return refuse(&format!("{}()", &before[start..]));
    }
    for word in text.split(|c: char| c == ',' || c.is_ascii_whitespace()) {
        // Apart from its number a unit is no length (CSS Values 4 §6), and draws at 0.
        let alone = |(unit, _): &(&str, f64)| word.eq_ignore_ascii_case(unit);
        if word == "%" || Length::ABSOLUTE_UNITS.iter().any(alone) {
            return refuse(&format!(" {word}"));
        }
        let mut fragments = word.split('\0').peekable();
        let mut after_unknown = false;
        while let Some(fragment) = fragments.next() {
            let start = fragment
                .trim_end_matches(|c: char| c.is_ascii_alphabetic())
                .len();
            let unit = &fragment[start..];
            let open_start = after_unknown && start == 0;
            let open_end = fragments.peek().is_some();
            after_unknown = true;
            if unit.is_empty() || Length::parse(&format!("1{unit}")).is_some() {
                continue;
            }
            // A trailing e can become an exponent only across unknown text.
            if open_end
                && matches!(unit, "e" | "E")
                && (open_start || exact_num::parse_f64(&fragment[..start]).is_ok())
            {
                continue;
            }
            let unit = unit.to_ascii_lowercase();
            let completes = |known: &str| match (open_start, open_end) {
                (true, true) => known.contains(&unit),
                (true, false) => known.ends_with(&unit),
                (false, true) => known.starts_with(&unit),
                (false, false) => false,
            };
            if Length::ABSOLUTE_UNITS
                .iter()
                .any(|(known, _)| completes(known))
                || keywords.iter().any(|known| completes(known))
            {
                continue;
            }
            return refuse(&fragment[start..]);
        }
    }
    Ok(())
}

/// SVG length props take text (LLP 1055.000 D4): a number literal becomes
/// its text and any other expression is interpolated, so `x1=10`,
/// `x1="50%"` and `x1=gridX` all lower. `None` when nothing changes.
pub(crate) fn coerce_lengths(tag: &str, in_svg: bool, attrs: &[Attr]) -> Option<Vec<Attr>> {
    // Only an SVG element's attributes are SVG lengths: on a box or a
    // native module's tag (LLP 1024 D8) a same-named attribute is left as
    // written (`mode=` on `exact-fixture` is the module's, not feBlend's).
    if !(is_element(tag) || tag == "svg" || (tag == "text" && in_svg)) {
        return None;
    }
    coerce(tag, in_svg, attrs)
}

/// Spellings that select the same prop on this element. A light's `x`
/// and a filter primitive's `x` outside a light select different rows.
fn authored_names(
    tag: &str,
    in_svg: bool,
) -> impl Iterator<Item = (&'static str, &'static str)> + Clone {
    let names: &[(&str, &str)] = if tag == "tspan" || (tag == "text" && in_svg) {
        &[
            ("textX", "x"),
            ("textY", "y"),
            ("textDx", "dx"),
            ("textDy", "dy"),
        ]
    } else if FE.contains(&tag) {
        &[
            ("feDx", "dx"),
            ("feDy", "dy"),
            ("feScale", "scale"),
            ("feRadius", "radius"),
            ("feOrder", "order"),
        ]
    } else {
        &[]
    };
    let light: &[(&str, &str)] = if FE.contains(&tag) && tag.ends_with("Light") {
        &[("lightX", "x"), ("lightY", "y"), ("lightZ", "z")]
    } else {
        &[]
    };
    names.iter().chain(light).copied()
}

pub(crate) fn check_authored_names(
    tag: &str,
    in_svg: bool,
    attrs: &[Attr],
) -> Result<(), LowerError> {
    for (old, new) in authored_names(tag, in_svg) {
        if let Some(a) = attrs.iter().find(|a| a.name == old) {
            return Err(crate::lint::attr_refusal(tag, a, Some(new)));
        }
    }
    Ok(())
}

fn coerce(tag: &str, in_svg: bool, attrs: &[Attr]) -> Option<Vec<Attr>> {
    let names = authored_names(tag, in_svg);
    if names.clone().next().is_some() {
        let renamed = attrs
            .iter()
            .map(|a| match names.clone().find(|(_, new)| *new == a.name) {
                Some((internal, _)) => Attr {
                    name: internal.into(),
                    ..a.clone()
                },
                None => a.clone(),
            })
            .collect::<Vec<_>>();
        let coerced = if FE.contains(&tag) {
            coerce("g", in_svg, &renamed)
        } else {
            coerce("", false, &renamed)
        };
        return Some(coerced.unwrap_or(renamed));
    }
    let svg = is_element(tag) || tag == "svg";
    // A geometry property's presentation attribute is a unitless number
    // (`y="46"`), which CSS's grammar for the row would refuse.
    let unitless = |a: &Attr| {
        svg && matches!(
            a.name.as_str(),
            "x" | "y" | "rx" | "ry" | "cx" | "cy" | "r" | "width" | "height"
        ) && matches!(&a.value, Expr::Str(t, _) if exact_num::css_f64(t.trim()).is_some())
    };
    if !attrs
        .iter()
        .any(|a| unitless(a) || (is_length_prop(&a.name) && !matches!(a.value, Expr::Str(..))))
    {
        return None;
    }
    Some(
        attrs
            .iter()
            .map(|a| {
                if unitless(a) {
                    let Expr::Str(t, span) = &a.value else {
                        unreachable!("unitless is a string")
                    };
                    return Attr {
                        value: Expr::Number(exact_num::css_f64(t.trim()).unwrap_or(0.0), *span),
                        ..a.clone()
                    };
                }
                if !is_length_prop(&a.name) {
                    return a.clone();
                }
                let value = match &a.value {
                    Expr::Str(..) => a.value.clone(),
                    Expr::Number(n, span) => Expr::Str(exact_num::Shortest(*n).to_string(), *span),
                    other => Expr::Template(vec![TemplatePart::Expr(other.clone())], a.span),
                };
                Attr { value, ..a.clone() }
            })
            .collect(),
    )
}
