//! `lower-row-motion`: a layout transition on the row of a virtualized list. The list places a
//! box of its own around each row, so the row keeps its place in that box when the rows change
//! order. Animating the list's box would also animate each correction of an estimated height.

use super::width;
use crate::LowerError;
use contract_syntax::{Attr, Expr, Node, StyleDecl};

pub(super) fn check(nodes: &[Node], styles: &[StyleDecl], out: &mut Vec<LowerError>) {
    for node in nodes {
        match node {
            Node::Element {
                tag,
                attrs,
                children,
                ..
            } if crate::collection::is_virtual_list(tag, attrs) => {
                children.iter().for_each(|row| warn(row, styles, out));
            }
            _ => {}
        }
        node.child_lists().for_each(|list| check(list, styles, out));
    }
}

/// `node` stands between the list and the outermost element of its rows, or is that element.
fn warn(node: &Node, styles: &[StyleDecl], out: &mut Vec<LowerError>) {
    let Node::Element { attrs, .. } = node else {
        return node.children().for_each(|n| warn(n, styles, out));
    };
    let rows = width::rows(attrs, styles).unwrap_or_default();
    let Some(Attr { value, span, .. }) = width::last(&rows, "-exact-layout-transition") else {
        return;
    };
    if matches!(value, Expr::None(_)) || matches!(value, Expr::Str(v, _) if v.trim() == "none") {
        return;
    }
    out.push(LowerError {
        id: "lower-row-motion",
        message: "this is the outermost element of a row in a `list virtualized=true`, and such a row does not slide: when the rows change order, it stands in its new place at once. To slide the rows, put the `for` in a `column` inside a `scroll`, which keeps every row mounted. For many rows, let the `for` read only the rows near the screen. To animate a part inside the row, put `-exact-layout-transition` on that part".into(),
        span: *span,
    });
}
