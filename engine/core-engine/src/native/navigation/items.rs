use super::{
    encode_chrome_spec, fact, insert, side, ChromeItem, Navigation, NodeNumbers, ReaderProjection,
    Sides,
};

const TOOL: u32 = 1 << 6;
const SPACE: u32 = 1 << 7;
const READOUT: u32 = 1 << 5;
const SELECTED: u32 = 1 << 9;
const SEGMENT: u32 = 1 << 17;

impl Navigation {
    pub(super) fn find_back_control(&self, route: u32, back_name: &str, sides: &Sides) -> u32 {
        if !self.names.contains_key(back_name) {
            return 0;
        }
        let mut stack = vec![route];
        while let Some(cur) = stack.pop() {
            let Some(node) = self.nodes.get(&cur) else {
                continue;
            };
            if cur != route
                && (self.routes.contains_key(&cur) || node.props.facts & fact::HIDDEN != 0)
            {
                continue;
            }
            if node.props.name.as_deref() == Some(back_name)
                && (node.props.facts & fact::PRESS != 0
                    || (cfg!(exact_invokers)
                        && self.modal_back
                        && super::modal_target(&sides.invocations, cur).is_some()))
            {
                return cur;
            }
            stack.extend(node.children.iter().rev().copied());
        }
        0
    }

    /// `search` says that the page's navigation item has room for a search controller.
    pub(super) fn publish_toolbar(
        &self,
        reader: &ReaderProjection,
        numbers: &NodeNumbers,
        sides: &mut Sides,
        route: u32,
        mut search: bool,
    ) {
        let Some(&bar) = self.nodes[&route].children.last() else {
            return;
        };
        let row = &self.nodes[&bar];
        if !row.props.bottom_toolbar || row.props.facts & (fact::HIDDEN | fact::AUTHORED) != 0 {
            return;
        }
        // Cover the row only when UIKit can represent every visible child.
        let mut items = Vec::new();
        for (ordinal, &id) in row.children.iter().enumerate() {
            let props = &self.nodes[&id].props;
            if props.facts & fact::HIDDEN != 0 {
                continue;
            }
            let item = if props.facts & fact::SEARCH != 0 {
                std::mem::take(&mut search).then(|| {
                    let (flags, ..) = self.search_item(reader, numbers, id, route, bar);
                    let flags = TOOL | flags | (u32::from(props.disabled) << 1);
                    (
                        ChromeItem::new(id, route, bar, ordinal as u32, flags, 0),
                        encode_chrome_spec("", "", ""),
                    )
                })
            } else {
                self.bar_item(sides, id, route, bar, ordinal, TOOL)
            };
            let Some(item) = item else { return };
            items.push(item);
        }
        if items.iter().any(|(item, _)| item.flags & SPACE == 0) {
            side(sides, exact_scene::Covered::new(bar, 1));
            for (item, spec) in items {
                insert(sides, item, spec);
            }
        }
    }

    /// The tabs of the header's tab list, each with the list it belongs to.
    pub(super) fn publish_segments(&self, sides: &mut Sides, list: u32, route: u32, header: u32) {
        let mut ordinal = 0;
        let mut stack = vec![list];
        while let Some(id) = stack.pop() {
            let Some(node) = self.nodes.get(&id) else {
                continue;
            };
            if node.props.facts & (fact::HIDDEN | fact::LAYER) != 0 {
                continue;
            }
            let item = (id != list)
                .then(|| self.bar_item(sides, id, route, header, ordinal, SEGMENT))
                .flatten()
                .filter(|(item, _)| item.flags & READOUT == 0);
            let Some((mut item, spec)) = item else {
                stack.extend(node.children.iter().rev().copied());
                continue;
            };
            let selected = sides
                .roles
                .get(&u64::from(id))
                .is_some_and(|(a, _)| a.state & exact_scene::state::SELECTED != 0);
            item.flags |= if selected { SELECTED } else { 0 };
            item.results = list;
            insert(sides, item, spec);
            ordinal += 1;
        }
    }

    pub(super) fn bar_item(
        &self,
        sides: &Sides,
        id: u32,
        route: u32,
        bar: u32,
        ordinal: usize,
        flags: u32,
    ) -> Option<(ChromeItem, String)> {
        let node = self.nodes.get(&id)?;
        let facts = node.props.facts;
        let item = |bits| ChromeItem::new(id, route, bar, ordinal as u32, flags | bits, 0);
        let action = facts & (fact::PRESS | fact::OPENS | fact::DISABLED | fact::LINK) != 0;
        let readout = flags != TOOL
            && node.props.readout_kind
            && node.children.is_empty()
            && facts & fact::STATUS != 0
            && !action;
        if !action && !readout {
            return (flags == TOOL && facts == fact::BOX && node.children.is_empty())
                .then(|| (item(SPACE), String::new()));
        }
        let (title, symbol, label) = self.chrome_item_spec(id, sides);
        let bar_flags = node.props.bar_flags;
        if !readout
            && bar_flags & (3 << 13) == 0
            && title.is_empty()
            && symbol.is_empty()
            && label.is_empty()
        {
            return None;
        }
        let disabled = node.props.disabled
            || (!readout
                && facts & (fact::PRESS | fact::OPENS) == 0
                && !sides.hrefs.contains_key(&u64::from(id)));
        let mut row =
            item((u32::from(disabled) << 1) | if readout { READOUT } else { 0 } | bar_flags);
        if node.props.search_control {
            let pressed = sides
                .roles
                .get(&u64::from(id))
                .is_some_and(|(a, _)| a.state & exact_scene::state::PRESSED != 0);
            let selector = facts & fact::PRESS == 0;
            row.flags |= (1 << 11)
                | (u32::from(pressed) << 9)
                | (u32::from(selector) << 10)
                | (u32::from(node.props.scopes_on_entry) << 15);
        }
        Some((row, encode_chrome_spec(&title, &symbol, &label)))
    }
}
