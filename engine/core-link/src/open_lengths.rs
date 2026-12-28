use super::lengths::{open_results, Source, Text};
use super::{
    calc, in_column, is_length, math, needs_link, BindingKey, BindingsRow, Column, Declaration,
    Plan, StyleId, StyleValue, Value,
};
use exact_plan::ActionsId;
use std::borrow::Cow;

#[derive(Default)]
pub(crate) struct OpenLengths<'a> {
    pub fixed: Vec<(Value, Declaration)>,
    pub terms: Vec<Term>,
    pub unread: Vec<(Cow<'a, str>, Missing<'a>)>,
    /// The calculations without a reader that an action returns from a picker.
    pub returned: Vec<(String, ActionsId)>,
}

/// A calculation around one or two live numbers.
pub(crate) struct Term {
    /// The text before, between and after the numbers.
    pub pieces: Vec<String>,
    /// The sum that holds two numbers, for `exact_core_plan::math_px_sum`.
    pub sum: Vec<(f64, bool)>,
    pub source: math::Source,
}

pub(crate) enum Missing<'a> {
    Invalid,
    Whole,
    Part,
    Partial(&'a str),
    Template(&'a str),
}

/// Whether a text that can reach the `translate` of `binding` holds a percentage. `unknown` is the
/// answer for a text that the plan does not write.
pub(crate) fn moves_by_percent(
    plan: &Plan,
    index: usize,
    binding: &BindingsRow,
    unknown: bool,
) -> bool {
    let id = StyleId::TranslatePercent;
    if !binding.is_style(id) {
        return false;
    }
    let mut percent = false;
    let closed = exact_core_plan::binding_closed_values(plan, binding, |value| {
        percent |= value.as_str().is_some_and(|text| text.contains('%'));
        Some(())
    });
    if closed.is_some() {
        return percent;
    }
    open_results(plan, binding.expr, index, id, |_, _| false)
        .into_iter()
        .any(|(source, _)| match source {
            Source::Literal(id) | Source::Part(id) => plan.str(id).contains('%'),
            Source::Other => unknown,
            _ => false,
        })
}

/// A choice can return a complete literal on one arm and a live calculation
/// on another. Check and emit both with the same readers.
pub(crate) fn open_lengths<'a>(
    plan: &'a Plan,
    binding: &BindingsRow,
    index: usize,
    parse: exact_core_plan::StyleLink,
) -> OpenLengths<'a> {
    let mut out = OpenLengths::default();
    let Some(id) = binding.style_id().filter(|&id| is_length(id)) else {
        return out;
    };
    if let Some(pair) = fixed_length(plan, binding, parse) {
        out.fixed.push(pair);
        return out;
    }
    let live = crate::style_operand(id).is_some_and(|p| p.accepts_math_input());
    let whole = |text: &str| {
        let value = Value::str(text);
        let decl = parse(plan, binding, &value).filter(lowers)?;
        matches!(decl, Declaration::Set(_)).then_some((value, decl))
    };
    let term = |pieces: &[&str]| {
        if id != StyleId::FontSize {
            math::link_segments();
        }
        let (tree, sum) = calc::length_template(id, pieces).filter(|_| live)?;
        let source = math::Source::Template(tree);
        source.lower(&mut Vec::new())?;
        Some(Term {
            pieces: pieces.iter().map(|piece| piece.to_string()).collect(),
            sum,
            source,
        })
    };
    let sources = open_results(plan, binding.expr, index, id, |texts, kept| {
        let found = (out.fixed.len(), out.terms.len());
        let mut read = std::collections::BTreeSet::new();
        let mut missed = Vec::new();
        let mut function = false;
        for text in texts {
            let Text {
                head, tails, form, ..
            } = text;
            let pieces = |head| -> Vec<&str> {
                std::iter::once(head)
                    .chain(tails.iter().map(String::as_str))
                    .collect()
            };
            let sample = pieces(head).join("1");
            let before = (out.fixed.len(), out.terms.len());
            let needed = needs_link(plan, binding, &Value::str(&sample));
            if needed && tails.is_empty() {
                out.fixed.extend(whole(head));
            } else if needed {
                // A live number can bring the sign that stands before it.
                let signed = || term(&pieces(head.strip_suffix('-')?));
                out.terms.extend(term(&pieces(head)).or_else(signed));
            }
            if !needed || before != (out.fixed.len(), out.terms.len()) {
                read.insert(form);
            } else if !text.returned {
                function |= names_function(&sample);
                missed.push(text);
            }
        }
        if !missed.is_empty() && !function {
            // The readers of the parts answer instead.
            out.fixed.truncate(found.0);
            out.terms.truncate(found.1);
            return false;
        }
        if missed.iter().any(|text| text.picked) {
            return false;
        }
        // A guard excuses a calculation that it supplies, or one with another text to choose.
        let refused =
            |text: &&Text| !kept && names_function(&text.form) && !read.contains(&text.form);
        if let Some(Text { head, .. }) = missed.into_iter().find(refused) {
            out.unread
                .push((Cow::Owned(head.to_string()), Missing::Invalid));
        }
        true
    });
    for (source, kept) in sources {
        let (text, suffix) = match source {
            Source::Literal(id) => {
                let text = plan.str(id);
                let value = Value::str(text);
                if !needs_link(plan, binding, &value) {
                    continue;
                }
                if let Some(pair) = whole(text) {
                    out.fixed.push(pair);
                    continue;
                }
                if !names_function(text) && in_column(plan, binding, &value, Column::Web).is_none()
                {
                    continue;
                }
                (text, Missing::Whole)
            }
            Source::Template(head, tail) => {
                let (prefix, suffix) = (plan.str(head), plan.str(tail));
                if let Some(term) = term(&[prefix, suffix]) {
                    out.terms.push(term);
                    continue;
                }
                (prefix, Missing::Template(suffix))
            }
            // The rest of a shared numeric reader's template must be fixed.
            Source::Partial(head, _, true) if live => (plan.str(head), Missing::Invalid),
            Source::Partial(head, tail, _) => (plan.str(head), Missing::Partial(plan.str(tail))),
            Source::Invalid(head) => (plan.str(head), Missing::Invalid),
            Source::Part(id) => {
                let text = plan.str(id);
                if !names_function(text) {
                    let value = Value::str(&format!("1{text}"));
                    if !needs_link(plan, binding, &value)
                        || !matches!(parse(plan, binding, &value), Some(Declaration::Set(_)))
                    {
                        continue;
                    }
                }
                (text, Missing::Part)
            }
            _ => continue,
        };
        if !kept {
            out.unread.push((Cow::Borrowed(text), suffix));
        }
    }
    #[cfg(exact_route_results)]
    for (value, action, applied) in super::returned_lengths::returned_values(plan, index) {
        let Some(text) = value.as_str() else { continue };
        if !needs_link(plan, binding, &value) {
            continue;
        }
        if let Some(pair) = whole(text) {
            out.fixed.push(pair);
        } else if applied && id != StyleId::LineHeight && names_function(text) && css_length(text) {
            out.returned.push((text.into(), action));
        }
    }
    out
}

/// Whether CSS reads the text as a calculation. The parser takes `rem` in the place of the font
/// units that it does not have.
#[cfg(exact_route_results)]
fn css_length(text: &str) -> bool {
    let mut known = text.to_ascii_lowercase();
    for unit in ["em", "ex", "cap", "ic"] {
        for digit in '0'..='9' {
            known = known.replace(&format!("{digit}{unit}"), &format!("{digit}rem"));
        }
    }
    calc::parse(&known).is_ok_and(|length| length.is_some())
}

/// Whether the math table of a product can hold the value.
pub(crate) fn lowers(value: &Declaration) -> bool {
    let Declaration::Set(StyleValue::Math(id)) = value else {
        return true;
    };
    let source = math::Source::Dimension(*id);
    source.lower(&mut Vec::new()).is_some()
}

/// The calculation a helper returns for constant arguments, when a product links it whole.
fn fixed_length(
    plan: &Plan,
    binding: &BindingsRow,
    parse: exact_core_plan::StyleLink,
) -> Option<(Value, Declaration)> {
    let value = exact_core_plan::fixed_template(plan, binding)?;
    let decl = parse(plan, binding, &value).filter(lowers)?;
    let whole = matches!(
        decl,
        Declaration::Set(StyleValue::Math(_) | StyleValue::Inset(_))
    );
    (whole
        || binding.is_style(StyleId::LineHeight)
        || value.as_str().and_then(calc::math_function).is_some())
    .then_some((value, decl))
}

/// Whether the first parenthesis in `text` opens a CSS length function.
fn names_function(text: &str) -> bool {
    let name = text
        .split_once('(')
        .and_then(|(before, _)| before.rsplit(|c: char| !c.is_ascii_alphanumeric()).next());
    name.is_some_and(|name| {
        ["calc", "min", "max", "clamp", "env", "var"]
            .iter()
            .any(|function| function.eq_ignore_ascii_case(name))
    })
}
