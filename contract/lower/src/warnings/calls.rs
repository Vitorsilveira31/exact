//! The calls that the type pass left unexpanded, for the checks that read an element with what
//! stands around it. The root of a body stands where its call does, and the fill of the call
//! stands at each `children` of the body.

use contract_syntax::{Component, Expanded, File, Node};
use std::collections::{BTreeMap, BTreeSet};

/// The components such a call can name, or none if every call is expanded.
#[derive(Default)]
pub(super) struct Calls<'a> {
    components: BTreeMap<&'a str, &'a Component>,
    copies: Option<&'a BTreeSet<u32>>,
}

impl<'a> Calls<'a> {
    pub(super) fn new(file: &'a File, expanded: &'a Expanded) -> Self {
        if expanded.unexpanded.is_empty() {
            return Self::default();
        }
        // The first component of a name is the one that a call means.
        let components = file.components.iter().rev();
        Self {
            components: components.map(|c| (c.name.as_str(), c)).collect(),
            copies: Some(&expanded.bodies),
        }
    }

    /// The component that `node` calls and the children it passes.
    pub(super) fn read(&self, node: &'a Node) -> Option<(&'a Component, &'a [Node])> {
        let Node::Use { name, children, .. } = node else {
            return None;
        };
        let component = *self.components.get(name.as_str())?;
        // The children of one call can end in a copy of the body.
        let copied = |instance: &u32| self.copies.is_some_and(|copies| copies.contains(instance));
        let fill = match children.split_last() {
            Some((Node::Element { instance, .. }, fill)) if copied(instance) => fill,
            _ => children,
        };
        Some((component, fill))
    }
}
