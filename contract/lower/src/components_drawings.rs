//! Icons whose shapes an `if` chooses (LLP 1243.002 D4).
//!
//! Lowering draws a whole `<svg>` for each arm ([`crate::svg::hoist`]). A call with literal
//! arguments keeps one of them when it expands, and a shared body has them all, so a body is
//! shared only if its calls would otherwise hold more drawings than it does.

use contract_syntax::{Attr, Component, Expr, Node, Span};
use std::collections::BTreeSet;

/// The most arms that lowering draws apart.
const MAX_ARMS: usize = 32;

pub(crate) struct Drawings<'a> {
    arms: usize,
    /// The props that choose the arm.
    chosen_by: BTreeSet<&'a str>,
}

/// The drawings of a component that is one `<svg>` with an `if` directly in it. The caller
/// can set only the size of the box: the vector compiler bakes the rest into each drawing.
pub(crate) fn drawings(c: &Component) -> Option<Drawings<'_>> {
    let [Node::Element {
        tag,
        attrs,
        children,
        ..
    }] = c.view.as_slice()
    else {
        return None;
    };
    let sized = |a: &Attr| matches!(a.name.as_str(), "width" | "height") || fixed(a);
    let mut chosen_by = BTreeSet::new();
    let arms = arms(children, &mut chosen_by)?;
    let props_only = chosen_by
        .iter()
        .all(|name| c.props.iter().any(|p| p.name == *name));
    (tag == "svg"
        && (2..=MAX_ARMS).contains(&arms)
        && attrs.iter().all(sized)
        && c.states.is_empty()
        && c.actions.is_empty()
        && props_only)
        .then_some(Drawings { arms, chosen_by })
}

fn fixed(a: &Attr) -> bool {
    matches!(a.value, Expr::Str(..) | Expr::Number(..) | Expr::Bool(..))
}

fn arms<'a>(nodes: &'a [Node], read: &mut BTreeSet<&'a str>) -> Option<usize> {
    let mut found = None;
    for node in nodes {
        match node {
            Node::When {
                cond,
                then,
                otherwise,
                ..
            } if found.is_none() => {
                read.extend(cond.walk().filter_map(|e| match e {
                    Expr::Ident(name, _) => Some(name.as_str()),
                    _ => None,
                }));
                found = Some(arms(then, read)? + arms(otherwise, read)?);
            }
            Node::Element { .. } if Node::walk(std::slice::from_ref(node)).all(shape) => {}
            _ => return None,
        }
    }
    Some(found.unwrap_or(1))
}

fn shape(node: &Node) -> bool {
    matches!(node, Node::Element { tag, attrs, .. }
        if crate::components_frames::SVG_INNER_TAGS.contains(&tag.as_str()) && attrs.iter().all(fixed))
}

impl Drawings<'_> {
    /// Whether the calls at `sites` hold more bytes of drawings than one shared body. In a plan,
    /// an arm of a shared body costs a region beside its drawing, and a call costs its rows. A
    /// web page also pays for the function that builds the body, about ten drawings.
    pub(crate) fn repay<'n>(
        &self,
        name: &str,
        sites: &[Span],
        nodes: impl Iterator<Item = &'n Node>,
        web: bool,
    ) -> bool {
        let expanded: usize = nodes
            .filter_map(|node| match node {
                Node::Use {
                    name: called,
                    args,
                    span,
                    ..
                } if called == name && sites.contains(span) => Some(args),
                _ => None,
            })
            .map(|args| {
                let settled = args
                    .iter()
                    .all(|a| fixed(a) || !self.chosen_by.contains(a.name.as_str()));
                if settled {
                    1
                } else {
                    self.arms
                }
            })
            .sum();
        if web {
            expanded >= self.arms * 2 + 10
        } else {
            expanded * 4 > self.arms * 5 + sites.len()
        }
    }
}
