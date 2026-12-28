//! The options of a `select`: where they stand, their headings, and the two lines one can have.
use crate::{err, LowerError};
use contract_syntax::{Attr, Expr, Node, Span, TemplatePart};

/// A wheel has one column of single-line choices and stays on screen.
pub(crate) fn wheel(
    tag: &str,
    attrs: &[Attr],
    children: &[Node],
) -> Result<Option<(Vec<Attr>, Span)>, LowerError> {
    let Some(a) = attrs.iter().rev().find(|a| a.name == "appearance") else {
        return Ok(None);
    };
    match &a.value {
        Expr::Str(word, _) if word == "-exact-wheel" => {}
        Expr::Str(word, _) if tag == "select" && word == "wheel" => {
            return err(
                "lower-appearance",
                r#"Write `appearance="-exact-wheel"` for an iOS wheel or omit `appearance` for the menu"#,
                a.span,
            );
        }
        _ => return Ok(None),
    }
    let refuse = |why: &str| {
        err(
            "lower-appearance",
            format!("{why}. Remove `appearance=\"-exact-wheel\"` to keep the usual control"),
            a.span,
        )
    };
    if tag != "select" || contract_syntax::select_multiple(tag, attrs) {
        return refuse("A wheel needs a single-choice `select`");
    }
    if let Some(other) = attrs.iter().find(|a| {
        matches!(
            a.name.as_str(),
            "navigationPresentation" | "toolbarPlacement"
        )
    }) {
        return refuse(&format!("An inline wheel cannot use `{}`", other.name));
    }
    for node in Node::walk(children) {
        if let Node::Element { tag, children, .. } = node {
            if tag == "optgroup" {
                return refuse("A wheel has no headings for `optgroup`");
            }
            if tag == "option" && children.len() > 1 {
                return refuse("Each option on a wheel has one line");
            }
        }
    }
    Ok(Some((
        attrs
            .iter()
            .filter(|a| a.name != "appearance")
            .cloned()
            .collect(),
        a.span,
    )))
}

/// HTML's content model for a menu, which every host reads: a `select` holds `option`s and
/// `optgroup`s, and an `optgroup` holds `option`s. Each holds them directly, or through `for`,
/// `if` and `match`, which are not elements.
pub(crate) fn check_nesting(tag: &str, parent: Option<&str>, span: Span) -> Result<(), LowerError> {
    let message = match (tag, parent) {
        ("option", Some("select" | "optgroup" | "datalist")) | ("optgroup", Some("select")) => {
            return Ok(())
        }
        ("optgroup", Some("optgroup")) => {
            "an `optgroup` holds no other `optgroup`: put both directly in the `select`".into()
        }
        ("option", _) => "`option` belongs in a `select` or a `datalist`".into(),
        ("optgroup", _) => "`optgroup` belongs in a `select`".into(),
        (_, Some("datalist")) => format!("a `datalist` holds `option`s, not `{tag}`"),
        (_, Some("select")) => format!("a `select` holds `option`s and `optgroup`s, not `{tag}`"),
        (_, Some("optgroup")) => format!("an `optgroup` holds `option`s, not `{tag}`"),
        _ => return Ok(()),
    };
    err("lower-option-parent", message, span)
}

/// An `optgroup` has a `label` and no look of its own: the platform draws the heading.
pub(crate) fn check_optgroup(
    tag: &str,
    attrs: &[contract_syntax::Attr],
    span: Span,
) -> Result<(), LowerError> {
    if tag != "optgroup" {
        return Ok(());
    }
    if let Some(a) = attrs.iter().find(|a| {
        !matches!(a.name.as_str(), "label" | "disabled" | "id" | "testId")
            && !a.name.starts_with("data-")
    }) {
        return err(
            "lower-attr-tag",
            format!(
                "`optgroup` takes no `{}`: the platform draws its heading. It takes `label`, `disabled`, `id`, `testId` and `data-*`",
                a.name
            ),
            a.span,
        );
    }
    if !attrs.iter().any(|a| a.name == "label") {
        return err(
            "lower-attr-value",
            "`optgroup` needs a `label`, the heading over its options: `optgroup label=\"Installed\":`",
            span,
        );
    }
    Ok(())
}

pub(crate) fn datalist_attr(name: &str) -> bool {
    matches!(name, "id" | "testId") || name.starts_with("data-")
}

/// A `datalist` shows nothing itself, so it has the `id` that an `input` names and no look. An
/// `option` in one is a suggestion: its field holds the value, and it has one line.
pub(crate) fn check_datalist(
    tag: &str,
    parent: Option<&str>,
    positional: &[Expr],
    attrs: &[Attr],
    children: &[Node],
    span: Span,
) -> Result<(), LowerError> {
    if (tag, parent) == ("option", Some("datalist")) {
        if positional.is_empty() && children.is_empty() && !attrs.iter().any(|a| a.name == "value")
        {
            return err(
                "lower-option-value",
                "an `option` of a `datalist` needs a `value` or a text: `option value=\"5\"`",
                span,
            );
        }
        if let Some(a) = attrs.iter().find(|a| a.name == "selected") {
            return err(
                "lower-attr-tag",
                "an `option` of a `datalist` takes no `selected`: the `input` that names the list holds the value",
                a.span,
            );
        }
        if children.len() > 1 {
            return err(
                "lower-option-text",
                "an `option` of a `datalist` has one line: a string or one `text`",
                span,
            );
        }
    }
    if tag != "datalist" {
        return Ok(());
    }
    if let Some(a) = attrs.iter().find(|a| !datalist_attr(&a.name)) {
        return err(
            "lower-attr-tag",
            format!(
                "`datalist` takes no `{}`: it shows nothing itself. It takes `id`, `testId` and `data-*`",
                a.name
            ),
            a.span,
        );
    }
    let named = |a: &Attr| a.name == "id" && matches!(&a.value, Expr::Str(id, _) if !id.is_empty());
    if !attrs.iter().any(named) {
        return err(
            "lower-attr-value",
            "a `datalist` needs a literal `id`, which an `input` names with `list`: `datalist id=\"goals\"` and `list=\"goals\"`",
            span,
        );
    }
    Ok(())
}

/// HTML shows these two characters as one space, and a title of an app does not hold them.
const LINE: &str = "\t\n";

/// The text of an `option` that holds one `text` or two, and whether it has two. `LINE` between
/// them tells a native menu where the second line begins.
pub(crate) fn held_text(
    tag: &str,
    positional: &[Expr],
    attrs: &[Attr],
    children: &[Node],
    span: Span,
) -> Result<Option<(Expr, bool)>, LowerError> {
    if tag != "option" {
        return Ok(None);
    }
    if let Some(a) = attrs.iter().find(|a| a.name == "rows") {
        return err("lower-attr-tag", "`rows` belongs on a `textarea`", a.span);
    }
    if children.is_empty() {
        return Ok(None);
    }
    let plain = |n: &Node| match n {
        Node::Element {
            tag,
            positional,
            attrs,
            children,
            ..
        } if tag == "text" && positional.len() == 1 && attrs.is_empty() && children.is_empty() => {
            Some(positional[0].clone())
        }
        _ => None,
    };
    let lines: Option<Vec<_>> = children.iter().map(plain).collect();
    let (title, line) = match lines.as_deref() {
        Some([text]) if positional.is_empty() => return Ok(Some((text.clone(), false))),
        Some([title, line]) if positional.is_empty() => (title, line),
        _ => {
            return err(
                "lower-option-text",
                "an `option` holds a string, one `text`, or two: its title and the line under it. The menu draws them, so they take no attributes, and an `option` holds nothing else",
                span,
            )
        }
    };
    if !attrs.iter().any(|a| a.name == "value") {
        return err(
            "lower-option-value",
            "an `option` with two `text`s needs a `value`: without one HTML takes both texts as its value",
            span,
        );
    }
    if let (Expr::Str(title, _), Expr::Str(line, _)) = (title, line) {
        return Ok(Some((Expr::Str([title, LINE, line].concat(), span), true)));
    }
    let parts = vec![
        TemplatePart::Expr(title.clone()),
        TemplatePart::Text(LINE.into()),
        TemplatePart::Expr(line.clone()),
    ];
    Ok(Some((Expr::Template(parts, span), true)))
}
