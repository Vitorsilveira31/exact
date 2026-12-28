//! @ref LLP 1116.021 D4 — a row whose tap area is a `button` or `link` holding its title,
//! with a later text beside it as the value (a checkbox, the item's name as the button that
//! toggles it, its quantity): the button is the title, as a hand-built cell's title label is.
//! It grows, its face is leading and centred in the row's height, and the later text is the
//! value at the far edge. Before, the first `text` straight in the row was the title, so the
//! quantity grew mid-row and the name sat centred at the top of its button. A lone button row
//! stays an action cell (`actions::action_cell`); a button that lays out as a column is a
//! stack of lines (`super::stacks`). Sheet rows, so an authored `text-align`, `align-items`
//! or `flex` wins. Where the platform's form shows the button at its own size (the Mac's push
//! button) it neither grows nor moves its face: the metrics say so.

use super::{attr, cell, column_row, hidden, m, mv, n, s, symbol, with, ClassRows};
use contract_syntax::{Expr, Node};

/// Where among `children` the row's title button stands, if it has one: the
/// first `button` or `link` with only symbols and inputs shown before it,
/// whose shown face is texts and symbols, one text at least, and with a
/// shown text after it among the row's parts. An `if` counts by its arms, as
/// `leading` has it: each arm passes, and the face has a text if one arm does.
pub(super) fn title_button(cx: Option<&crate::cx::LowerCx>, children: &[Node]) -> Option<usize> {
    let text = |n: &Node| matches!(n, Node::Element { tag, .. } if tag == "text") && !hidden(n);
    let at = children.iter().position(|c| {
        !hidden(c) && matches!(c, Node::Element { tag, .. } if tag == "button" || tag == "link")
    })?;
    let before = every_shown(&children[..at], &|c| {
        matches!(c, Node::Element { tag, .. } if tag == "input") || symbol(cx, c).is_some()
    });
    let Node::Element {
        tag,
        attrs,
        children: face,
        ..
    } = &children[at]
    else {
        return None;
    };
    let face_ok = any_shown(face, &text)
        && every_shown(face, &|c| text(c) || symbol(cx, c).is_some())
        && !column_row(tag, attrs)
        // A styled button (bordered, filled) beside a value is a control.
        && !attrs.iter().any(|a| a.name == "buttonStyle" || a.name == "appearance");
    let value = any_shown(&children[at + 1..], &text);
    (before && face_ok && value).then_some(at)
}

/// Whether every shown node of `nodes`, through each arm of an `if`, is `ok`.
fn every_shown(nodes: &[Node], ok: &dyn Fn(&Node) -> bool) -> bool {
    nodes.iter().filter(|c| !hidden(c)).all(|c| match c {
        Node::When {
            then, otherwise, ..
        } => every_shown(then, ok) && every_shown(otherwise, ok),
        other => ok(other),
    })
}

/// Whether some shown node of `nodes`, in some arm of an `if`, is `ok`.
fn any_shown(nodes: &[Node], ok: &dyn Fn(&Node) -> bool) -> bool {
    nodes.iter().filter(|c| !hidden(c)).any(|c| match c {
        Node::When {
            then, otherwise, ..
        } => any_shown(then, ok) || any_shown(otherwise, ok),
        other => ok(other),
    })
}

/// The title button's sheet: the list's press face, as a button row is,
/// so its words are the row's title in the label's colour rather than a
/// native button's tint; it grows as a title does (the Mac's push button
/// does not), and its face is at the leading edge and in the middle of the
/// row's height.
pub(super) fn title_face(node: &Node) -> Node {
    let Node::Element { span, .. } = node else {
        return node.clone();
    };
    let at = *span;
    with(
        node,
        vec![
            s("button-context", "grouped-list row title", at),
            super::attr("flex-grow", mv("button-title-grow", at), at),
            n("min-width", 0.0, at),
            s("align-items", "center", at),
            m("text-align", "title-button-align", at),
        ],
    )
}

/// The titles that the separators of a list start at, beyond a host's own rule.
#[derive(Clone, Copy, PartialEq)]
pub(crate) enum Follow {
    Never,
    /// The title after artwork. The host places the line after a leading symbol itself.
    Artwork,
    /// The title after artwork or a symbol.
    Leading,
}

impl Follow {
    /// UIKit's cells and the rows of the web and Linux start the line at the title. On the Mac a
    /// `List` does and a grouped `Form` does not: its line has the row's inset at both ends
    /// whatever leads the row, also under SwiftUI's `listRowSeparatorLeading` (macOS 27.3). The
    /// other hosts draw no separator.
    pub(super) fn on(platform: Option<&str>, style: &str) -> Self {
        match platform {
            None | Some("ios" | "linux" | "web") => Self::Artwork,
            Some("macos") if style == "plain" => Self::Leading,
            _ => Self::Never,
        }
    }
}

/// Where among `children` the title stands that the row's separator starts at: the first shown
/// part after the row's artwork, if that is a `text` or a column of texts. A control before the
/// title leaves the line where the host puts it.
pub(super) fn line_start(children: &[Node], class: ClassRows<'_>) -> Option<usize> {
    if class.follow == Follow::Never {
        return None;
    }
    let one = std::slice::from_ref::<Node>;
    let mut follows = false;
    for (k, child) in children.iter().enumerate().filter(|(_, c)| !hidden(c)) {
        if !every_shown(one(child), &|c| leads(c, class)) {
            return (follows && titles(child)).then_some(k);
        }
        follows |= class.follow == Follow::Leading
            || any_shown(one(child), &|c| symbol(class.cx, c).is_none());
    }
    None
}

/// Whether `node` is artwork before a title: a picture, a box of nothing but pictures, or a tile
/// with a width and a height and no control in it (an avatar's initials are not the title).
fn leads(node: &Node, class: ClassRows<'_>) -> bool {
    fn drawn(node: &Node) -> bool {
        match node {
            Node::Element { tag, children, .. } => match tag.as_str() {
                "image" | "svg" => true,
                "view" | "row" | "column" => every_shown(children, &drawn),
                _ => false,
            },
            _ => false,
        }
    }
    let Node::Element { tag, attrs, .. } = node else {
        return false;
    };
    let tile = || {
        let written = class.written(attrs);
        ["width", "height"]
            .iter()
            .all(|side| written.iter().any(|a| a.name == *side))
            && !Node::walk(std::slice::from_ref(node)).any(|n| {
                matches!(n, Node::Element { tag, .. } if tag == "link" || crate::fieldset::control(tag))
            })
    };
    drawn(node) || matches!(tag.as_str(), "view" | "row" | "column") && tile()
}

/// Whether `node` is a `text` or a column with a text of its own, in each arm of an `if`.
fn titles(node: &Node) -> bool {
    match node {
        Node::When {
            then, otherwise, ..
        } => [then, otherwise].iter().all(|arm| {
            let mut shown = arm.iter().filter(|c| !hidden(c));
            shown.next().is_some_and(titles) && shown.next().is_none()
        }),
        Node::Element {
            tag,
            attrs,
            children,
            ..
        } => {
            tag == "text"
                || column_row(tag, attrs)
                    && matches!(tag.as_str(), "view" | "row" | "column")
                    && children.iter().any(|c| {
                        cell::text_lines(std::slice::from_ref(c))
                            .is_some_and(|(least, _)| least > 0)
                    })
        }
        _ => false,
    }
}

/// `node`, or each arm's title in it, marked as the start of the row's separator.
pub(super) fn starts_line(node: &Node) -> Node {
    let mut out = node.clone();
    if let Node::Element { span, .. } = node {
        let mark = attr("grouped-row-separator", Expr::Bool(false, *span), *span);
        return with(node, vec![mark]);
    }
    for arm in out.child_lists_mut() {
        for part in arm.iter_mut().filter(|part| !hidden(part)) {
            *part = starts_line(part);
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::Follow;

    #[test]
    fn a_line_follows_the_title_where_the_platform_list_does() {
        for style in ["inset-grouped", "grouped", "plain"] {
            for host in [None, Some("ios"), Some("linux"), Some("web")] {
                assert!(Follow::on(host, style) == Follow::Artwork, "{host:?}");
            }
            for host in ["android", "windows"] {
                assert!(Follow::on(Some(host), style) == Follow::Never, "{host}");
            }
            let list = Follow::on(Some("macos"), style) == Follow::Leading;
            assert_eq!(list, style == "plain", "{style}");
        }
    }
}
