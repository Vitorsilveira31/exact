//! The elements that one page shares with the page beneath it (LLP 1013.000).
use super::*;

/// The mounted elements by the name that `sharedElement` gives them.
#[derive(Clone, Default)]
pub(super) struct SharedNames {
    by_node: BTreeMap<u32, String>,
    nodes: NamedNodes,
}

pub(super) fn name(row: &TextNode) -> Option<String> {
    crate::carried::owned_text(&row.properties, PropId::SharedElement)
        .filter(|name| !name.is_empty())
}

impl SharedNames {
    pub(super) fn set(&mut self, node: u32, name: Option<String>) {
        if self.by_node.get(&node) == name.as_ref() {
            return;
        }
        remove_named_node(&mut self.nodes, self.by_node.remove(&node), node);
        if let Some(name) = name {
            self.nodes.entry(name.clone()).or_default().insert(node);
            self.by_node.insert(node, name);
        }
    }

    /// Give each element the one of the same name on the page beneath. A name that a page has
    /// twice pairs nothing (D1).
    pub(super) fn publish(
        &self,
        reader: &ReaderProjection,
        numbers: &NodeNumbers,
        sides: &mut Sides,
    ) {
        let page = |node| {
            let mut slot = numbers.resolve(reader, node);
            while let Some(id) = slot {
                let layout = reader.get(id)?.layout?;
                if layout.display == exact_core::style_ir::Display::None {
                    return None;
                }
                let held = numbers.held(id);
                let mut entries = sides.entries.values().map(|(entry, _)| entry);
                if let Some(entry) = entries.find(|entry| Some(entry.node) == held) {
                    return Some(entry.visit);
                }
                slot = layout.parent;
            }
            None
        };
        let mut rows = Vec::new();
        for nodes in self.nodes.values().filter(|nodes| nodes.len() > 1) {
            let mut holders = BTreeMap::new();
            for &node in nodes {
                if let Some(visit) = page(node) {
                    let holder = holders.entry(visit).or_insert(Some(node));
                    *holder = holder.filter(|&held| held == node);
                }
            }
            for (&visit, &holder) in &holders {
                let beneath = Navigation::beneath(visit, sides).map(|entry| entry.visit);
                let source = beneath.and_then(|visit| holders.get(&visit).copied()?);
                if let Some((node, source)) = holder.zip(source) {
                    rows.push(RouteSource::new(node, source));
                }
            }
        }
        for row in rows {
            insert(sides, row, String::new());
        }
    }
}

impl Navigation {
    pub(crate) fn shared_name(&self, node: u32) -> Option<&str> {
        self.shared.by_node.get(&node).map(String::as_str)
    }
}
