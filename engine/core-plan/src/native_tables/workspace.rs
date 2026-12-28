//! The shape of a table that a workspace page can show.
use super::*;
use exact_core::SmallSort;

/// A rectangular workspace page (LLP 1115.002). A scroll keeps the button-list
/// projection. A table has a fixed header and one keyed row template.
#[derive(Default)]
pub struct WorkspaceTable {
    pub columns: alloc::vec::Vec<alloc::string::String>,
    button: Option<NodesId>,
}

impl WorkspaceTable {
    pub fn unsupported_type_select(&self, p: &Plan, enabled: bool) -> Option<NodesId> {
        p.nodes.iter().enumerate().find_map(|(i, node)| {
            let id = NodesId(i as u32);
            ((!enabled || Some(id) != self.button)
                && node_bindings(p, &node).any(|b| b.is_prop(PropId::TypeSelect)))
            .then_some(id)
        })
    }

    pub fn unsupported_double_click(&self, p: &Plan, enabled: bool) -> Option<NodesId> {
        listeners(p, EventKind::Dblclick)
            .find(|(id, _)| !enabled || Some(*id) != self.button)
            .map(|(id, _)| id)
    }
}

fn may_hide(p: &Plan, id: NodesId) -> bool {
    node_bindings(p, &p.node(id)).any(|b| {
        let mut hides = false;
        b.is_style(exact_schema::StyleId::Display)
            && (!crate::code::closed_words(p, &b, |word| hides |= word == "none") || hides)
    })
}

pub fn workspace_table(
    p: &Plan,
    table: NodesId,
) -> Result<WorkspaceTable, (NodesId, &'static str)> {
    use crate::sites::{enclosing_row, literal_text};
    use alloc::vec::Vec;
    let root = p.node(table);
    if root.node_type == NodeType::ScrollView as u8 {
        return Ok(WorkspaceTable::default());
    }
    let tag = |id| literal_text(p, &p.node(id), PropId::SemanticTag);
    let mut children = alloc::vec![Vec::new(); p.nodes.len()];
    for (index, node) in p.nodes.iter().enumerate() {
        if let Some(parent) = enclosing_row(p, &node) {
            children[parent.0 as usize].push(NodesId(index as u32));
        }
    }
    for siblings in &mut children {
        siblings.small_sort_by_key(|&id| p.node(id).order);
    }
    let children = |parent: NodesId| children[parent.0 as usize].as_slice();
    let Some(scroll) = root
        .parent
        .filter(|&id| p.node(id).node_type == NodeType::ScrollView as u8)
    else {
        return Err((table, "name a scroll or a table directly inside a scroll"));
    };
    if tag(table) != Some("table") || children(scroll) != [table] {
        return Err((table, "give the workspace table its own scroll"));
    }
    let &[head, body] = children(table) else {
        return Err((table, "supply one thead and one tbody"));
    };
    let &[header] = children(head) else {
        return Err((head, "supply one header row in thead"));
    };
    let &[row] = children(body) else {
        return Err((body, "supply one keyed row template in tbody"));
    };
    if tag(head) != Some("thead")
        || tag(body) != Some("tbody")
        || tag(header) != Some("tr")
        || tag(row) != Some("tr")
        || [table, head, body, header, row]
            .iter()
            .any(|&id| crate::has_press_action(p, &p.node(id)))
        || [head, body, header]
            .iter()
            .any(|&id| p.node(id).arm != root.arm)
        || !p.node(row).arm.is_some_and(|a| {
            let region = p.region(p.arm(a).region);
            region.kind == exact_plan::RegionKind::Each
                && region.parent == Some(body)
                && region.key.len != 0
        })
    {
        return Err((
            table,
            "use a fixed thead and a keyed for directly inside tbody",
        ));
    }
    let headers = children(header);
    let cells = children(row);
    if headers.is_empty() || cells.len() != headers.len() {
        return Err((row, "give each header one matching body cell"));
    }
    let mut button = None;
    let mut buttons = |cell, body| {
        let mut count = 0;
        let mut pending = children(cell).to_vec();
        while let Some(child) = pending.pop() {
            let node = p.node(child);
            if crate::has_press_action(p, &node) {
                if node.parent != Some(cell) || !crate::sites::press_handler(p, &node) {
                    return Err((child, "put each button directly inside its cell"));
                }
                if body
                    && (crate::sites::button(p, &node)
                        || node.node_type == NodeType::Pressable as u8
                            && !node_bindings(p, &node).any(|b| b.is_prop(PropId::Href)))
                {
                    button = Some(child);
                }
                count += 1;
            }
            pending.extend_from_slice(children(child));
        }
        Ok(count)
    };
    let mut ids = Vec::new();
    let mut actions = 0;
    for (&th, &td) in headers.iter().zip(cells) {
        for (id, parent, kind) in [(th, header, "th"), (td, row, "td")] {
            let cell = p.node(id);
            if cell.parent != Some(parent)
                || tag(id) != Some(kind)
                || crate::has_press_action(p, &cell)
                || node_bindings(p, &cell)
                    .any(|b| b.is_prop(PropId::ColSpan) || b.is_prop(PropId::RowSpan))
            {
                return Err((id, "use fixed th and td cells without spans"));
            }
        }
        let name = literal_text(p, &p.node(th), PropId::Id)
            .filter(|s| !s.trim().is_empty() && !s.contains(char::is_control) && !ids.contains(s))
            .ok_or((th, "give each th a distinct, nonempty literal id"))?;
        ids.push(name);
        if buttons(th, false)? > 1 {
            return Err((th, "give a sortable th a single button"));
        }
        let selects = buttons(td, true)?;
        if may_hide(p, th) && !may_hide(p, td) {
            return Err((td, "give the td the `display` of its th"));
        }
        // AppKit takes the rows of the page from the buttons that show.
        if let Some(&id) = [th, td].iter().find(|&&id| selects > 0 && may_hide(p, id)) {
            return Err((id, "keep the column with the selection button displayed"));
        }
        actions += selects;
    }
    if actions != 1 {
        return Err((row, "put one selection button in a body cell"));
    }
    Ok(WorkspaceTable {
        columns: ids.into_iter().map(alloc::string::String::from).collect(),
        button,
    })
}
