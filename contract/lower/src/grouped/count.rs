//! `Count` of `exact:content` (LLP 1084 D4): how many wait behind a link in a grouped list.
//! It is an accessory of the row, before the chevron. It is never the row's value, so the row
//! keeps its implied chevron, and the title is cut before the count loses a digit.

use super::{actions, cell, hidden, s};
use crate::{row_look::ROW_LOOK, swipe_rows, warnings::class_rows, LowerError};
use contract_syntax::{platform_view, Attr, Expanded, Expr, File, Node, Span, StyleDecl};
use exact_plan::page::PLATFORMS;
use std::cell::RefCell;
use std::collections::BTreeMap;

/// The hosts whose rows place a count.
const HOSTS: [&str; 4] = ["web", "android", "ios", "macos"];

/// The text that `Count` draws.
pub(crate) fn text(node: &Node) -> bool {
    matches!(node, Node::Element { attrs, .. } if attrs.iter().any(|a| a.name == ROW_LOOK
        && matches!(&a.value, Expr::Str(look, _) if look == "count")))
}

/// Whether `node` is a count, or a condition or `match` between one and nothing.
pub(super) fn is(node: &Node) -> bool {
    if !matches!(
        node,
        Node::When { .. } | Node::Match { .. } | Node::MatchArms { .. }
    ) {
        return text(node);
    }
    let arms = node.child_lists().map(|arm| {
        let mut shown = arm.iter().filter(|c| !hidden(c));
        let first = shown.next();
        (first, first.is_none_or(is) && shown.next().is_none())
    });
    let arms: Vec<_> = arms.collect();
    arms.iter().all(|arm| arm.1) && arms.iter().any(|arm| arm.0.is_some())
}

/// Keeps a title on one line, cut where the count needs the room.
pub(super) fn cut(span: Span) -> [Attr; 3] {
    [
        s("white-space", "nowrap", span),
        s("overflow", "hidden", span),
        s("text-overflow", "ellipsis", span),
    ]
}

/// Each `Count` that `host` does not place, or that is not the last part of a link's row, at
/// its call. An arm of `exactPage().platform` counts only on the hosts that show it. Without a
/// host the place must be right on each of them.
pub(crate) fn refusals(ex: &Expanded, file: &File, host: Option<&str>) -> Vec<LowerError> {
    if !Node::walk(&ex.root.view).any(text) {
        return Vec::new();
    }
    let elsewhere = host.is_some_and(|host| !HOSTS.contains(&host));
    let hosts = host.as_ref().map_or(&PLATFORMS[..], std::slice::from_ref);
    let mut out: Vec<LowerError> = Vec::new();
    for host in hosts {
        let view = platform_view(file, &ex.root, host, &PLATFORMS);
        let mut found = BTreeMap::new();
        walk(&view, At::Page, &file.styles, &mut found);
        for (instance, placed) in found {
            let span = ex.instances[instance as usize].call;
            if placed && !elsewhere || out.iter().any(|refused| refused.span == span) {
                continue;
            }
            let message = if placed {
                "`Count` works on the web, Android, iOS and macOS. For this host write the number as a `text` in the `link`, inside `if unread > 0:`, and `image \"symbol:forward-chevron\" alt=\"\"` after it."
            } else {
                "Put `Count` directly in a `link` that is a row of a `list` with a grouped `listStyle`, after the title. Only `image \"symbol:forward-chevron\"` can follow it. Elsewhere write a `text`."
            };
            out.push(LowerError {
                id: "lower-count",
                message: message.into(),
                span,
            });
        }
    }
    out
}

#[derive(Clone, Copy, PartialEq)]
enum At {
    Page,
    Sections,
    Rows,
}

/// Collects each count's instance, and whether its place is right.
fn walk(nodes: &[Node], at: At, styles: &[StyleDecl], found: &mut BTreeMap<u32, bool>) {
    for node in nodes {
        let Node::Element {
            tag,
            attrs,
            children,
            instance,
            ..
        } = node
        else {
            for list in node.child_lists() {
                walk(list, at, styles, found);
            }
            continue;
        };
        if text(node) {
            found.entry(*instance).or_insert(false);
        }
        let rows = || class_rows(attrs, styles);
        let inside = match tag.as_str() {
            "list" if matches!(super::style(tag, &rows()), Ok(Some(_))) => At::Sections,
            "section" if at == At::Sections => At::Rows,
            _ => At::Page,
        };
        let row = at == At::Rows && tag == "link" && cell::own_layout(&rows()).is_none();
        match placed(children).filter(|_| row) {
            Some(count) => {
                let counts = Node::walk(std::slice::from_ref(count)).filter(|n| text(n));
                found.extend(counts.filter_map(|n| match n {
                    Node::Element { instance, .. } => Some((*instance, true)),
                    _ => None,
                }));
                let others = children.iter().filter(|c| !std::ptr::eq(*c, count));
                others.for_each(|c| walk(std::slice::from_ref(c), inside, styles, found));
            }
            None => walk(children, inside, styles, found),
        }
        if at == At::Rows {
            // The link that a hand-written swipe holds is the row.
            let content = RefCell::new(Vec::new());
            swipe_rows::written(node, &|row| {
                content.borrow_mut().push(row.clone());
                row.clone()
            });
            walk(&content.into_inner(), at, styles, found);
        }
    }
}

/// The count after the title in a link's row, where only a chevron follows it.
fn placed(children: &[Node]) -> Option<&Node> {
    let shown: Vec<&Node> = children.iter().filter(|c| !hidden(c)).collect();
    match shown.as_slice() {
        [_, .., count, last] if is(count) && actions::ends_in(last, &actions::chevron(None)) => {
            Some(count)
        }
        [_, .., count] if is(count) => Some(count),
        _ => None,
    }
}
