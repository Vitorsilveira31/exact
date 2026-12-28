//! Authored HTML image hints; values and native dispositions come from the schema.
use crate::{err, LowerError};
use contract_syntax::{Attr, Expr, Span};
use exact_kernel_style::PropId;

// The build visits each prop declaration once to emit the H image hint rows.
// Each lookup compares at most H names. Tag validation on a node with A
// expanded attributes compares at most A × H names, independent of other props.
pub(crate) fn hint(name: &str) -> Option<PropId> {
    #[cfg(test)]
    tests::record(|work| work.lookups += 1);
    for &(candidate, id) in crate::vocab::IMAGE_HINTS {
        #[cfg(test)]
        tests::record(|work| work.comparisons += 1);
        if candidate == name {
            let prop = PropId::from_wire(id).expect("image hint id comes from the prop schema");
            return prop.image_hint().map(|_| prop);
        }
    }
    None
}

/// An image in a paragraph's text takes lengths alone, not the sizes it would
/// resolve against a containing block (LLP 1011.002 §"Not built").
pub(crate) fn check_box_in_text(expanded: &[Attr]) -> Result<(), LowerError> {
    // A literal percentage, or one a choice may take.
    fn percent(e: &Expr) -> bool {
        match e {
            Expr::Str(t, _) => t.contains('%'),
            Expr::Ternary(_, yes, no, _) => percent(yes) || percent(no),
            Expr::Match { some, none, .. } => percent(some) || percent(none),
            Expr::Let { body, .. } => percent(body),
            _ => false,
        }
    }
    if let Some(a) = expanded.iter().find(|a| {
        matches!(
            a.name.as_str(),
            "min-width" | "max-width" | "min-height" | "max-height"
        ) || matches!(a.name.as_str(), "width" | "height") && percent(&a.value)
    }) {
        return err(
            "lower-attr-value",
            format!("`{}` on an `image` in a paragraph's text: its box takes a length `width` and `height`, no percentage and no min or max size", a.name),
            a.span,
        );
    }
    Ok(())
}

pub(crate) fn check_tag(tag: &str, attrs: &[Attr], host: Option<&str>) -> Result<(), LowerError> {
    if tag != "image" {
        #[cfg(test)]
        let hint = tests::lookup(tests::Caller::CheckTag, hint);
        for a in attrs {
            if a.name == "-exact-safe-area-extend" {
                if !matches!(tag, "column" | "row" | "view") {
                    return err(
                        "lower-attr-tag",
                        "Put `-exact-safe-area-extend` on an `image`, `column`, `row` or `view`.",
                        a.span,
                    );
                }
                if let Some(host) = host.filter(|h| !matches!(*h, "ios" | "macos")) {
                    return err("lower-attr-tag", format!("`-exact-safe-area-extend` on a container requires iOS or macOS. Remove it on {host}."), a.span);
                }
            } else if hint(&a.name).is_some() {
                return err(
                    "lower-attr-tag",
                    format!(
                        "`{}` belongs to `image`. Put the attribute on an image.",
                        a.name
                    ),
                    a.span,
                );
            }
        }
    }
    Ok(())
}

pub(crate) fn check_value(
    prop: PropId,
    allowed: &[&str],
    value: &Expr,
    span: Span,
) -> Result<(), LowerError> {
    fn valid(e: &Expr, allowed: &[&str]) -> bool {
        match e {
            Expr::Str(s, _) => allowed.iter().any(|v| s.eq_ignore_ascii_case(v)),
            Expr::Ternary(_, yes, no, _)
            | Expr::Match {
                some: yes,
                none: no,
                ..
            } => valid(yes, allowed) && valid(no, allowed),
            Expr::Typed(e, _, _) | Expr::Let { body: e, .. } => valid(e, allowed),
            _ => false,
        }
    }
    if !valid(value, allowed) {
        return err(
            "lower-attr-value",
            format!(
                "`{}` takes {}; author one of these image hints or a choice of them",
                prop.name(),
                allowed.join(", ")
            ),
            span,
        );
    }
    Ok(())
}

#[cfg(test)]
#[path = "images_tests.rs"]
pub(crate) mod tests;
