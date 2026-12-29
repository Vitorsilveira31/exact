//! The root tab bar's warnings: one tab (LLP 1116 D6), the search tab's
//! place (LLP 1141.002 D1), and what stands between the pages and the tabs.

use super::{computed, has, kids, literal, styled_attrs};
use crate::LowerError;
use contract_syntax::{Node, StyleDecl};

/// `lower-single-tab`: a root tab bar (a `role="tablist"` whose tabs name
/// their panels with `aria-controls`) with fewer than two tabs (LLP 1116
/// D6): a bar of one tab under a single screen offers no navigation.
pub(super) fn single_tab(tablist: &Node, out: &mut Vec<LowerError>) {
    let (mut tabs, mut controls, mut doubt) = (0, false, false);
    let mut stack: Vec<&Node> = kids(tablist).iter().collect();
    while let Some(node) = stack.pop() {
        match node {
            Node::Element {
                attrs, children, ..
            } => {
                if computed(attrs, "role") {
                    doubt = true;
                } else if literal(attrs, "role") == Some("tab") {
                    tabs += 1;
                    controls |= has(attrs, "aria-controls");
                } else {
                    stack.extend(children);
                }
            }
            _ => doubt = true,
        }
    }
    if controls && !doubt && tabs < 2 {
        out.push(LowerError {
            id: "lower-single-tab",
            message: format!(
                "this tab bar has {} tab{}: a tab bar is for moving between two or more sections, and one tab is a bar that does nothing. For a single screen, drop the `role=\"tablist\"` and the `tabpanel` around the routes, so the routes are the navigation root's children (one stack); add the other tabs if the app has them (docs/site/pages/navigation.md)",
                tabs,
                if tabs == 1 { "" } else { "s" }
            ),
            span: tablist.span(),
        });
    }
}

/// @ref LLP 1141.002 D1 — a root tablist's search tab: the first tab whose
/// `rel` holds `search`. `lower-search-tab-second`: another one is an
/// ordinary tab on every host. `lower-search-tab-last`: iOS 26 draws the
/// search tab at the trailing end, so the hosts that keep the author's
/// order agree with it only when it is written last.
pub(super) fn search_tab(tablist: &Node, out: &mut Vec<LowerError>) {
    let mut tabs: Vec<(&[contract_syntax::Attr], contract_syntax::Span)> = Vec::new();
    let mut stack: Vec<&Node> = kids(tablist).iter().rev().collect();
    while let Some(node) = stack.pop() {
        match node {
            Node::Element {
                attrs, children, ..
            } => {
                if literal(attrs, "role") == Some("tab") {
                    tabs.push((attrs, node.span()));
                } else {
                    stack.extend(children.iter().rev());
                }
            }
            // A computed tab list is not judged.
            _ => return,
        }
    }
    let search: Vec<usize> = tabs
        .iter()
        .enumerate()
        .filter(|(_, (attrs, _))| {
            literal(attrs, "rel")
                .is_some_and(|rel| exact_kernel_style::bars::rel_has(rel, "search"))
        })
        .map(|(i, _)| i)
        .collect();
    if let Some(&second) = search.get(1) {
        out.push(LowerError {
            id: "lower-search-tab-second",
            message: "this tablist already has a search tab (the first tab with `rel=\"search\"`); this one is an ordinary tab on every host. Drop its `rel`, or move the word to the tab that is the app's search".into(),
            span: tabs[second].1,
        });
    }
    if let Some(&first) = search.first() {
        if first + 1 != tabs.len() {
            out.push(LowerError {
                id: "lower-search-tab-last",
                message: "write the search tab last: iOS 26 draws it at the trailing end of the tab bar, and the hosts that keep the written order (the web, the Mac's sidebar, Android) then agree with it".into(),
                span: tabs[first].1,
            });
        }
    }
}

/// `lower-row-above-tabs`: a box between the pages and a tab bar that iOS draws. UIKit's tab bar
/// controller fills the screen, so it covers the box, whose space stays empty.
pub(super) fn above_tabs(level: &[Node], styles: &[StyleDecl], out: &mut Vec<LowerError>) {
    let Some(bar) = level.iter().position(native_bar) else {
        return;
    };
    let Some(pages) = level[..bar]
        .iter()
        .rposition(|n| any(n, &|n| attrs(n).is_some_and(|a| has(a, "navigationKey"))))
    else {
        return;
    };
    let mut stack: Vec<&Node> = level[pages + 1..bar].iter().rev().collect();
    while let Some(node) = stack.pop() {
        let Node::Element {
            tag,
            positional,
            attrs,
            children,
            span,
            ..
        } = node
        else {
            stack.extend(node.child_lists().rev().flat_map(|l| l.iter().rev()));
            continue;
        };
        let empty = positional.is_empty() && children.is_empty();
        let styled = styled_attrs(tag, attrs, styles);
        let styled = styled.as_deref().unwrap_or(attrs);
        // A box that floats over the pages takes no space of its own, nor does a popover.
        let floats = has(attrs, "popover")
            || tag == "column"
                && literal(attrs, "toolbarPlacement") == Some("sidebar")
                && !has(attrs, "position")
            || computed(styled, "position")
            || matches!(literal(styled, "position"), Some("absolute" | "fixed"));
        if empty || floats || super::metadata(node) || has(attrs, "navigationTabAccessory") {
            continue;
        }
        out.push(LowerError {
            id: "lower-row-above-tabs",
            message: "iOS does not show this between the pages and the tab bar: its space stays empty, because the system's tab bar covers it. Add `navigationTabAccessory=true` here, and iOS 26 and later show it in a capsule above the tabs; or put it inside each page, or write `appearance=\"none\"` on the tablist to draw your own bar".into(),
            span: *span,
        });
    }
}

fn attrs(node: &Node) -> Option<&[contract_syntax::Attr]> {
    match node {
        Node::Element { attrs, .. } => Some(attrs),
        _ => None,
    }
}

fn any(node: &Node, test: &dyn Fn(&Node) -> bool) -> bool {
    test(node) || node.children().any(|n| any(n, test))
}

/// A horizontal tablist whose tabs have pictures: the shape of UIKit's tab bar.
fn native_bar(node: &Node) -> bool {
    let has_role = |n: &Node, role| attrs(n).is_some_and(|a| literal(a, "role") == Some(role));
    let own = attrs(node).is_some_and(|a| {
        has(a, "appearance") || literal(a, "aria-orientation") == Some("vertical")
    });
    let picture = |n: &Node| matches!(n, Node::Element { tag, .. } if tag == "image");
    has_role(node, "tablist") && !own && any(node, &|n| has_role(n, "tab") && any(n, &picture))
}
