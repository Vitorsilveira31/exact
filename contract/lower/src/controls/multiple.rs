//! `select multiple`: its attributes, and what each option says.

use crate::{err, LowerError};
use contract_syntax::{select_multiple, Attr, Expr, Node, Span};
use std::collections::HashSet;

pub(super) const MULTIPLE_OWNER: &str =
    "`multiple` belongs to `select`, `input type=\"file\"`, `input type=\"date\"` or `input type=\"email\"`";

/// A `select multiple` has no one value: each option says whether it is chosen, and `change`
/// reports them all.
pub(super) fn check_multiple(attrs: &[Attr]) -> Result<(), LowerError> {
    let find = |name| attrs.iter().find(|a| a.name == name);
    let word = find("multiple").expect("a multiple select");
    if !matches!(word.value, Expr::Bool(true, _)) {
        return err(
            "lower-attr-value",
            "`multiple` on a `select` is the bare word: it decides what `change` carries when the view compiles. Leave it out for a select of one value",
            word.span,
        );
    }
    if let Some(a) = find("value") {
        return err(
            "lower-attr-tag",
            "`select multiple` takes no `value`. Write `selected=` on each `option`",
            a.span,
        );
    }
    if let Some(a) = find("input") {
        return err(
            "lower-attr-tag",
            "`select multiple` takes no `input`. Write `change=`, which hands its action the chosen values as a `string[]`",
            a.span,
        );
    }
    if find("change").is_none() {
        return err(
            "lower-attr-tag",
            "`select multiple` needs `change=` with an action that takes the chosen values, a `string[]`",
            word.span,
        );
    }
    Ok(())
}

/// The options of a `select`, written out or inside `optgroup`, `for`, `if` and `match`. Each
/// option of a `select multiple` says whether it is chosen, and has no literal value of an option
/// beside it or around its condition, which `change` could not tell apart. An option of any other
/// `select` has no `selected`.
pub(crate) fn check_options(
    tag: &str,
    attrs: &[Attr],
    children: &[Node],
) -> Result<(), LowerError> {
    if tag != "select" {
        return Ok(());
    }
    check_list(select_multiple(tag, attrs), children, &HashSet::new())
}

/// `around` holds the values that show beside this list.
fn check_list(
    multiple: bool,
    siblings: &[Node],
    around: &HashSet<String>,
) -> Result<(), LowerError> {
    let mut values = around.clone();
    let mut arms = Vec::new();
    let mut nodes: Vec<_> = siblings.iter().rev().collect();
    while let Some(node) = nodes.pop() {
        match node {
            Node::Element { tag, children, .. } if tag == "optgroup" => {
                nodes.extend(children.iter().rev());
            }
            Node::Element {
                tag,
                positional,
                attrs,
                span,
                ..
            } if tag == "option" => check_option(multiple, positional, attrs, *span, &mut values)?,
            _ => arms.extend(node.child_lists()),
        }
    }
    // Two arms may never show together, so each is held only against what is around it.
    for arm in arms {
        check_list(multiple, arm, &values)?;
    }
    Ok(())
}

fn check_option(
    multiple: bool,
    positional: &[Expr],
    attrs: &[Attr],
    span: Span,
    values: &mut HashSet<String>,
) -> Result<(), LowerError> {
    let find = |name| attrs.iter().find(|a| a.name == name);
    match (multiple, find("selected")) {
        (false, None) => return Ok(()),
        (false, Some(a)) => {
            return err(
                "lower-attr-tag",
                "`selected` belongs to an `option` of `select multiple`. This `select` names its chosen option in `value=`",
                a.span,
            )
        }
        (true, None) => {
            return err(
                "lower-attr-tag",
                "an `option` of `select multiple` needs `selected=`, a bool that says whether it is chosen",
                span,
            )
        }
        (true, Some(_)) => {}
    }
    // Without a `value`, an option's value is its text, whose runs of spaces HTML reads as one.
    let (value, at) = match (find("value").map(|a| &a.value), positional.first()) {
        (Some(Expr::Str(value, at)), _) => (value.clone(), at),
        (None, Some(Expr::Str(text, at))) => {
            let words: Vec<_> = text.split_ascii_whitespace().collect();
            (words.join(" "), at)
        }
        _ => return Ok(()),
    };
    if values.contains(&value) {
        return err(
            "lower-attr-value",
            format!("two options of this `select multiple` have the value \"{value}\". Give each its own `value`; their labels can be the same"),
            *at,
        );
    }
    values.insert(value);
    Ok(())
}
