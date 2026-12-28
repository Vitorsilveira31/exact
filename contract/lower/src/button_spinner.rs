//! The system's spinner in a native button: a `progress` in the place of the image
//! (LLP 1069.011.001).

use crate::{err, LowerError};
use contract_syntax::{Attr, Expr, Node, TemplatePart};
use exact_kernel_style::BUTTON_SPINNER;

/// Whether a button asks for the platform's look. A button that leaves its look to the compiler
/// keeps a `progress` as a box of its own in a custom button.
pub(crate) fn takes_spinner<'a>(attrs: impl IntoIterator<Item = &'a Attr>) -> bool {
    attrs
        .into_iter()
        .any(|a| a.name == "buttonStyle" || crate::components_frames::native_look(a))
}

/// A native button's children with each `progress` as the image that iOS and macOS replace with
/// the system's spinner. Its words follow the source, so the button keeps its own name.
pub(crate) fn spinner_as_image(children: &[Node]) -> Result<Option<Vec<Node>>, LowerError> {
    if !Node::walk(children).any(is_progress) {
        return Ok(None);
    }
    let mut children = children.to_vec();
    children.iter_mut().try_for_each(replace)?;
    Ok(Some(children))
}

/// A native button's children for a browser, whose own indeterminate `progress` is a bar ten times
/// as wide as a symbol.
pub(crate) fn narrow_progress(children: &[Node]) -> Option<Vec<Node>> {
    fn narrow(node: &mut Node) {
        if let Node::Element {
            tag, attrs, span, ..
        } = node
        {
            if tag == "progress" {
                attrs.push(Attr {
                    name: "width".into(),
                    value: Expr::Str("3rem".into(), *span),
                    span: *span,
                    written: false,
                });
            }
        }
        let lists = node.child_lists_mut();
        lists.into_iter().flatten().for_each(narrow);
    }
    Node::walk(children).any(is_progress).then(|| {
        let mut children = children.to_vec();
        children.iter_mut().for_each(narrow);
        children
    })
}

/// Whether iOS shows the buttons of this row as its bottom toolbar.
pub(crate) fn bottom_toolbar(node: &Node) -> bool {
    matches!(node, Node::Element { attrs, .. } if attrs.iter().any(|a| {
        a.name == "toolbarPlacement" && matches!(&a.value, Expr::Str(s, _) if s == "bottom")
    }))
}

pub(crate) fn is_progress(node: &Node) -> bool {
    matches!(node, Node::Element { tag, .. } if tag == "progress")
}

fn replace(node: &mut Node) -> Result<(), LowerError> {
    let Node::Element {
        tag,
        positional,
        attrs,
        span,
        ..
    } = node
    else {
        return replace_within(node);
    };
    if tag != "progress" {
        return replace_within(node);
    }
    if let Some(a) = attrs
        .iter()
        .find(|a| !matches!(a.name.as_str(), "aria-label" | "testId"))
    {
        return err(
            "lower-button-style-attr",
            format!("a native button shows a `progress` as the system's spinner, which takes an `aria-label` and no `{}`; write a custom `button` for other progress", a.name),
            a.span,
        );
    }
    let words = attrs.iter().rposition(|a| a.name == "aria-label");
    let source = match words.map(|at| attrs.remove(at).value) {
        None => Expr::Str(BUTTON_SPINNER.into(), *span),
        Some(Expr::Str(words, at)) => Expr::Str(format!("{BUTTON_SPINNER}|{words}").into(), at),
        Some(words) => {
            let at = words.span();
            let prefix = TemplatePart::Text(format!("{BUTTON_SPINNER}|"));
            Expr::Template(vec![prefix, TemplatePart::Expr(words)], at)
        }
    };
    *tag = "image".into();
    *positional = vec![source];
    Ok(())
}

fn replace_within(node: &mut Node) -> Result<(), LowerError> {
    // An arm that a constant excludes is never drawn, so it may hold any `progress`.
    if let Node::When {
        cond,
        then,
        otherwise,
        ..
    } = node
    {
        if let Some(taken) = contract_syntax::inline::settled(cond) {
            let arm = if taken { then } else { otherwise };
            return arm.iter_mut().try_for_each(replace);
        }
    }
    let mut lists = node.child_lists_mut().into_iter();
    lists.try_for_each(|list| list.iter_mut().try_for_each(replace))
}
