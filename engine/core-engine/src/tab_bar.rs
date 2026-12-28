//! Native root tab bar projection (`LLP 1059`, `LLP 1212`).
//!
//! Projects a horizontal root `role="tablist"` (without `appearance="none"`) inside a
//! tabbed `routes` application onto `Table::TabBar`, `Table::TabBarItem`, and optional
//! `Table::TabBarAccessory` rows when every visible child is a `role="tab"` carrying the
//! `LLP 1059` tab-bar shape (icon + label), preserving text-only `role="tablist"`
//! fixtures, mixed/non-tab bars, vertical rails, and `appearance="none"` hand-drawn tab
//! bars unchanged.

use super::native::{NavUpdate, Navigation};
use super::publication::{insert, side, Projection, Sites};
use exact_core::{
    scene_delta::{columns::Value, ReaderProjection, StringProperty, TextNode},
    scene_names::NodeNumbers,
    style_ir::Display,
};
use exact_core_plan::paint::Reader;
use exact_scene::{
    flag::AUTHOREDINERT, Covered, Sides, Snapshot, TabBar, TabBarAccessory, TabBarItem, Tables,
};
use exact_schema::PropId;
use std::collections::{BTreeMap, BTreeSet};

impl<const SELECT: u32> Sites<SELECT> {
    pub(super) fn publish_tab_bars(
        &self,
        reader: &ReaderProjection,
        numbers: &NodeNumbers,
        tables: &mut Tables,
        tabbed: bool,
    ) {
        publish(tabbed, reader, numbers, tables, !self.drawn_bars);
    }

    /// Whether rows edited in place leave every native bar as `last` published it.
    pub(super) fn keeps_bars(
        &self,
        core: &Reader<'_>,
        numbers: &NodeNumbers,
        last: &Projection,
        updates: &[TextNode],
        pushed: &BTreeSet<u64>,
        scene: &Snapshot,
    ) -> bool {
        if const { SELECT & exact_core_plan::NATIVE_BAR == 0 } {
            return true;
        }
        let Some(nav) = &last.nav else {
            return !self.navigation;
        };
        if nav.last_pushed != *pushed {
            return false;
        }
        let reads = BarReads::new(nav, &last.tables.sides, scene);
        let away = |row: &TextNode| numbers.held(row.id).is_some_and(|n| !reads.touch(n));
        let same = |row: &TextNode| {
            let (node, (_, site)) = (numbers.held(row.id)?, self.site(core, row.id)?);
            let update = Navigation::extract(node, row, site, &self.plan, None).ok()?;
            Some(nav.same_row(node, &update))
        };
        updates.iter().all(away) && updates.iter().all(|row| same(row) == Some(true))
    }
}

impl Navigation {
    /// True when a delta cannot alter `chrome`, `chrome_items`, `covered`,
    /// `tab_bars`, or navigation coverage, allowing direct delta publication without cloning
    /// the whole projection.
    pub(super) fn unchanged(
        &self,
        removed: &[(usize, u32, u64)],
        rebuilt: &[u32],
        nav_updates: &[(u32, NavUpdate)],
        pushed: &BTreeSet<u64>,
        sides: &Sides,
        scene: &Snapshot,
    ) -> bool {
        #[cfg(exact_route_flights)]
        if removed
            .iter()
            .any(|&(_, node, _)| self.shared_name(node).is_some())
        {
            return false;
        }
        if self.last_pushed != *pushed
            || removed.iter().any(|&(_, node, _)| {
                self.routes.contains_key(&node)
                    || self.watches(self.nodes.get(&node).and_then(|n| n.props.name.as_deref()))
            })
            || !nav_updates
                .iter()
                .all(|(n, update)| self.same_row(*n, update))
        {
            return false;
        }
        let reads = BarReads::new(self, sides, scene);
        !rebuilt.iter().any(|&node| reads.touch(node))
    }

    fn watches(&self, name: Option<&str>) -> bool {
        name.is_some_and(|n| self.watched_names.contains(n))
    }

    /// Whether a row says what it said when the bars were published, or is new and not named.
    fn same_row(&self, node: u32, update: &NavUpdate) -> bool {
        // An edit can give a row the name a later push will look for.
        #[cfg(exact_route_flights)]
        if self.shared_name(node) != update.shared.as_deref() {
            return false;
        }
        update.route.is_none()
            && !self.routes.contains_key(&node)
            && self.nodes.get(&node).map_or_else(
                || !self.watches(update.props.name.as_deref()),
                |old| old.props == update.props,
            )
    }
}

/// Where native bars read the published scene, found once for all rows of a change.
pub(super) struct BarReads<'a> {
    nav: &'a Navigation,
    sides: &'a Sides,
    scene: &'a Snapshot,
    /// The visits, the back actions and every node above one.
    above: BTreeSet<u32>,
    /// The nodes of the entries. A tab bar reads only outside them.
    entries: BTreeSet<u32>,
}

impl<'a> BarReads<'a> {
    pub(super) fn new(nav: &'a Navigation, sides: &'a Sides, scene: &'a Snapshot) -> Self {
        let mut above = BTreeSet::new();
        let backs = sides.chrome.values().map(|(c, _)| c.back);
        for tip in backs.filter(|&n| n != 0).chain(nav.routes.keys().copied()) {
            let mut next = Some(tip);
            while let Some(node) = next.filter(|&n| above.insert(n)) {
                next = scene.parent(node);
            }
        }
        let entries = match nav.tabbed {
            true => sides.entries.values().map(|(e, _)| e.node).collect(),
            false => BTreeSet::new(),
        };
        Self {
            nav,
            sides,
            scene,
            above,
            entries,
        }
    }

    /// Whether a bar reads `node`, a node inside it or a node around it.
    pub(super) fn touch(&self, node: u32) -> bool {
        if self.above.contains(&node) {
            return true;
        }
        let (mut cur, mut in_entry) = (node, false);
        loop {
            if self.nav.nodes.get(&cur).is_some_and(|n| {
                n.props.bottom_toolbar || n.props.facts & exact_schema::bars::fact::HEADER != 0
            }) || self.sides.covered.contains_key(&u64::from(cur))
                || self.sides.chrome_items.contains_key(&u64::from(cur))
            {
                return true;
            }
            in_entry |= cur != node && self.entries.contains(&cur);
            let Some(p) = self.scene.parent(cur) else {
                return self.nav.tabbed && !in_entry;
            };
            cur = p;
        }
    }
}

/// Publish `Table::TabBar`, `Table::TabBarItem`, `Table::TabBarAccessory`, and `Table::Covered`
/// for a qualifying horizontal root `role="tablist"` in a tabbed router plan.
fn publish(
    tabbed: bool,
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    tables: &mut Tables,
    emit_covered: bool,
) {
    tables.sides.tab_bars.clear();
    tables.sides.tab_bar_items.clear();
    tables.sides.tab_bar_accessories.clear();

    // Only project native tab bar chrome for plans declaring >= 2 `tab` routes (`LLP 1212`).
    if !tabbed {
        return;
    }

    // Collect every route entry node and find the currently presented non-modal outlet
    // (`presented_stack != 0` when tabbed, falling back to the first non-modal outlet).
    let mut route_nodes = BTreeSet::new();
    let mut presented_outlet = 0u32;
    let mut fallback_outlet = 0u32;
    for (entry, _) in tables.sides.entries.values() {
        if entry.node != 0 {
            route_nodes.insert(entry.node);
        }
        if entry.modal_group == 0 && entry.outlet != 0 {
            if entry.presented_stack != 0 && presented_outlet == 0 {
                presented_outlet = entry.outlet;
            }
            if fallback_outlet == 0 {
                fallback_outlet = entry.outlet;
            }
        }
    }
    let primary_outlet = if presented_outlet != 0 {
        presented_outlet
    } else {
        fallback_outlet
    };
    if primary_outlet == 0 {
        return;
    }

    let item_index: BTreeMap<u32, usize> = tables
        .items
        .iter()
        .enumerate()
        .map(|(i, item)| (item.node.node, i))
        .collect();

    // Walk root subtrees outside route content tracking ancestor `display: none`. The first
    // shown list is the native bar. With none shown, the first list stays published as hidden.
    let mut unshown = None;
    let mut stack: Vec<(u32, Option<u32>, bool, bool)> = tables
        .roots
        .iter()
        .rev()
        .map(|&r| (r, None, false, false))
        .collect();
    let (tablist_node, tablist_parent, tablist_ancestor_hidden, hidden, tabs, [minimize, adaptive]) = loop {
        let Some((node_id, parent_id, ancestor_hidden, inert)) = stack.pop() else {
            match unshown {
                Some(bar) => break bar,
                None => return,
            }
        };
        if route_nodes.contains(&node_id) {
            continue;
        }
        let Some(&idx) = item_index.get(&node_id) else {
            continue;
        };
        let Some(slot) = numbers.resolve(reader, node_id) else {
            continue;
        };
        let Some(row) = reader.get(slot) else {
            continue;
        };
        let self_hidden = row.layout.is_some_and(|l| l.display == Display::None);
        let hidden = ancestor_hidden || self_hidden;
        let inert = inert || tables.items[idx].node.flags & AUTHOREDINERT != 0;
        let role = row
            .properties
            .owned(StringProperty::RoleTokens)
            .ok()
            .flatten();
        if role.as_deref().is_some_and(|r| {
            r.split_ascii_whitespace()
                .any(|t| t.eq_ignore_ascii_case("tablist"))
        }) {
            let authored_none = row.layout.is_some_and(|l| l.appearance & 0x0b == 10);
            let carried = row.properties.carried();
            let vertical = carried.as_ref().is_some_and(|c| {
                matches!(
                    c.get(PropId::AccessibilityOrientation as u16),
                    Some(Value::Str(s)) if s.with_str(|w| w.eq_ignore_ascii_case("vertical"))
                )
            });
            if !authored_none && !vertical {
                if let Some(tabs) = collect_tabs(
                    &tables.items[idx].children,
                    inert,
                    reader,
                    numbers,
                    &item_index,
                    tables,
                    #[cfg(exact_tab_images)]
                    emit_covered,
                ) {
                    if tabs.len() >= 2
                        && tabs
                            .iter()
                            .all(|t| !t.symbol.is_empty() && !t.title.is_empty())
                    {
                        let word = |id: PropId, code: fn(&str) -> u32| match carried
                            .as_ref()
                            .and_then(|c| c.get(id as u16))
                        {
                            Some(Value::Str(s)) => s.with_str(code),
                            _ => 0,
                        };
                        let minimize = word(PropId::TabBarMinimize, |word| match word {
                            "never" => 1,
                            "on-scroll-down" => 2,
                            "on-scroll-up" => 3,
                            _ => 0,
                        });
                        let adaptive = word(PropId::ToolbarPlacement, |word| {
                            u32::from(word == "sidebar-adaptable")
                        });
                        let modes = [minimize, adaptive];
                        let bar = (node_id, parent_id, ancestor_hidden, hidden, tabs, modes);
                        if !hidden {
                            break bar;
                        }
                        unshown.get_or_insert(bar);
                    }
                }
            }
            continue;
        }
        for &child in tables.items[idx].children.iter().rev() {
            stack.push((child, Some(node_id), hidden, inert));
        }
    };

    let accessory = find_accessory(
        tablist_parent,
        tablist_ancestor_hidden,
        &route_nodes,
        reader,
        numbers,
        &item_index,
        tables,
    );

    let selected_index = tabs.iter().position(|t| t.selected).unwrap_or(0) as u32;

    // UIKit replaces every such row with a bar of its own, AppKit only one that asks for a sidebar.
    if emit_covered && (adaptive != 0 || !cfg!(exact_host_appkit)) {
        side(&mut tables.sides, Covered::new(tablist_node, 1));
    }
    if accessory != 0 {
        side(
            &mut tables.sides,
            TabBarAccessory::new(accessory, tablist_node),
        );
    }
    side(
        &mut tables.sides,
        TabBar::new(
            tablist_node,
            primary_outlet,
            accessory,
            u32::from(hidden),
            selected_index,
            tabs.len() as u32,
            minimize,
            adaptive,
        ),
    );
    if adaptive != 0 && emit_covered && !cfg!(exact_host_appkit) {
        if let Some(parent) = tablist_parent {
            sidebar_sections(tablist_node, parent, reader, numbers, &item_index, tables);
        }
    }
    for (ordinal, tab) in tabs.into_iter().enumerate() {
        #[cfg(exact_tab_images)]
        if let Some(id) = tab.image {
            side(&mut tables.sides, Covered::new(id, 1));
        }
        let flags = u32::from(tab.selected)
            | (u32::from(tab.disabled) << 1)
            | (u32::from(tab.is_search) << 2)
            | (u32::from(tab.untitled) << 3)
            | (u32::from(tab.inert) << 4);
        #[cfg(any(not(exact_core_product), exact_tab_placement))]
        let flags = flags | (u32::from(tab.separate) << 5);
        let spec = encode_tab_spec(&tab.title, &tab.symbol, &tab.badge);
        insert(
            &mut tables.sides,
            TabBarItem::new(tab.node, tablist_node, ordinal as u32, flags),
            spec,
        );
    }
}

/// A tab takes the result of its photo even while it is hidden or disabled. The resident
/// companion assigns the Image kind only in the outer scene.
#[cfg(exact_tab_images)]
pub(super) fn owns_image(scene: &Snapshot, node: u32, kind: exact_scene::NativeEvent) -> bool {
    use exact_scene::NativeEvent::{ImageError, Load};
    let tab = || {
        scene
            .parent(node)
            .and_then(|id| scene.row::<TabBarItem>(id))
    };
    matches!(kind, Load | ImageError) && scene.row::<Covered>(node).is_some() && tab().is_some()
}

/// Length-prefixed UTF-8 encoding (`<tlen>:<title><slen>:<symbol><blen>:<badge>`) matching
/// `encode_chrome_spec` so arbitrary authored text (including `U+0000`) round-trips intact.
fn encode_tab_spec(title: &str, symbol: &str, badge: &str) -> String {
    format!(
        "{}:{title}{}:{symbol}{}:{badge}",
        title.len(),
        symbol.len(),
        badge.len()
    )
}

struct TabSpec {
    node: u32,
    title: String,
    symbol: String,
    badge: String,
    selected: bool,
    disabled: bool,
    is_search: bool,
    #[cfg(any(not(exact_core_product), exact_tab_placement))]
    separate: bool,
    untitled: bool,
    inert: bool,
    #[cfg(exact_tab_images)]
    image: Option<u32>,
}

/// Collect visible `role="tab"` children. Returns `None` if any visible child is not a
/// `role="tab"`, refusing partial projection that would drop authored non-tab controls (`LLP 1059`).
fn collect_tabs(
    children: &[u32],
    inert: bool,
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    item_index: &BTreeMap<u32, usize>,
    tables: &Tables,
    #[cfg(exact_tab_images)] photos: bool,
) -> Option<Vec<TabSpec>> {
    let mut out = Vec::new();
    for &cid in children {
        let row = reader.get(numbers.resolve(reader, cid)?)?;
        if row.layout.is_some_and(|l| l.display == Display::None) {
            continue;
        }
        let role = row
            .properties
            .owned(StringProperty::RoleTokens)
            .ok()
            .flatten();
        if !role.as_deref().is_some_and(|r| {
            r.split_ascii_whitespace()
                .any(|t| t.eq_ignore_ascii_case("tab"))
        }) {
            return None;
        }
        let carried = row.properties.carried();
        let prop = |id: PropId| carried.as_ref().and_then(|c| c.get(id as u16));
        let selected = matches!(prop(PropId::AccessibilitySelected), Some(Value::Bool(true)));
        let disabled = matches!(prop(PropId::Disabled), Some(Value::Bool(true)));
        let is_search = prop(PropId::Rel).is_some_and(|v| {
            matches!(v, Value::Str(s) if s.with_str(|w| {
                w.split_ascii_whitespace().any(|t| t.eq_ignore_ascii_case("search"))
            }))
        });

        #[cfg(exact_tab_images)]
        let mut image = None;
        let (title, symbol, badge, untitled) = extract_tab_parts(
            cid,
            reader,
            numbers,
            item_index,
            tables,
            #[cfg(exact_tab_images)]
            photos.then_some(&mut image),
        );
        out.push(TabSpec {
            node: cid,
            title,
            symbol,
            badge,
            selected,
            disabled,
            is_search,
            #[cfg(any(not(exact_core_product), exact_tab_placement))]
            separate: prop(PropId::TabPlacement).is_some(),
            untitled,
            inert: inert || tables.items[*item_index.get(&cid)?].node.flags & AUTHOREDINERT != 0,
            #[cfg(exact_tab_images)]
            image,
        });
    }
    Some(out)
}

fn extract_tab_parts(
    tab_node: u32,
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    item_index: &BTreeMap<u32, usize>,
    tables: &Tables,
    #[cfg(exact_tab_images)] mut image: Option<&mut Option<u32>>,
) -> (String, String, String, bool) {
    let mut title = String::new();
    let mut symbol = String::new();
    let mut badge = String::new();

    if let Some(&tab_idx) = item_index.get(&tab_node) {
        for &cid in &tables.items[tab_idx].children {
            let Some(&cidx) = item_index.get(&cid) else {
                continue;
            };
            let child_item = &tables.items[cidx];
            if let Some(slot) = numbers.resolve(reader, cid) {
                if let Some(crow) = reader.get(slot) {
                    if crow.layout.is_some_and(|l| l.display == Display::None) {
                        continue;
                    }
                    if let Some(src) = crow
                        .properties
                        .owned(StringProperty::ImageSource)
                        .ok()
                        .flatten()
                    {
                        if symbol.is_empty() {
                            if let Some(rest) = src.strip_prefix("symbol:") {
                                symbol = exact_schema::apple_symbol_name(rest).to_owned();
                            } else if exact_core_plan::native_tables::bundled_tab_icon(&src) {
                                symbol = src.to_owned();
                            }
                            #[cfg(exact_tab_images)]
                            if let Some(id) = image.as_deref_mut() {
                                let carried = crow.properties.carried();
                                let loading =
                                    carried.as_ref().and_then(|c| c.get(PropId::Loading as u16));
                                let cache_only = matches!(loading, Some(Value::Str(s))
                                    if s.with_str(|w| w.eq_ignore_ascii_case("only-if-cached")));
                                if !cache_only
                                    && exact_core_plan::native_tables::remote_tab_icon(&src)
                                {
                                    *id = Some(cid);
                                    symbol = src.to_owned();
                                }
                            }
                        }
                        continue;
                    }
                }
            }
            if let Some((_, text)) = tables.sides.texts.get(&u64::from(cid)) {
                let trimmed = text.trim();
                if !trimmed.is_empty() && title.is_empty() {
                    title = trimmed.to_owned();
                }
                continue;
            }
            if !child_item.children.is_empty() && badge.is_empty() {
                if let Some(b) = first_descendant_text(cid, reader, numbers, item_index, tables) {
                    badge = b;
                }
            }
        }
    }
    // Record whether the tab has visible text before falling back to its accessible name.
    let untitled = title.is_empty();
    if untitled {
        if let Some((_, label)) = tables.sides.labels.get(&u64::from(tab_node)) {
            title = label.trim().to_owned();
        }
    }
    (title, symbol, badge, untitled)
}

fn first_descendant_text(
    root: u32,
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    item_index: &BTreeMap<u32, usize>,
    tables: &Tables,
) -> Option<String> {
    let mut stack = vec![root];
    while let Some(id) = stack.pop() {
        if numbers
            .resolve(reader, id)
            .and_then(|slot| reader.get(slot))
            .is_some_and(|row| row.layout.is_some_and(|l| l.display == Display::None))
        {
            continue;
        }
        if let Some((_, text)) = tables.sides.texts.get(&u64::from(id)) {
            let trimmed = text.trim();
            if !trimmed.is_empty() {
                return Some(trimmed.to_owned());
            }
        }
        if let Some(&idx) = item_index.get(&id) {
            stack.extend(tables.items[idx].children.iter().rev().copied());
        }
    }
    None
}

// Sidebar rows share the bar's input policy. Their parent section supplies the cover.
// Bits 6 and 7 mark a section and its initial collapse, 8 a child and 9 an action.
fn sidebar_sections(
    bar: u32,
    parent: u32,
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    index: &BTreeMap<u32, usize>,
    tables: &mut Tables,
) {
    let visible = |id| {
        let row = reader.get(numbers.resolve(reader, id)?)?;
        (!row.layout.is_some_and(|l| l.display == Display::None)).then_some(row)
    };
    let placed = |id, word: &str| {
        visible(id).is_some_and(|r| {
            r.properties.carried().is_some_and(|c| {
                matches!(
                    c.get(PropId::ToolbarPlacement as u16),
                    Some(Value::Str(s)) if s.with_str(|w| w == word)
                )
            })
        })
    };
    let Some(&column) = tables.items[index[&parent]]
        .children
        .iter()
        .find(|&&id| placed(id, "sidebar"))
    else {
        return;
    };
    for (order, &section) in tables.items[index[&column]].children.iter().enumerate() {
        if visible(section).is_none() {
            continue;
        }
        let Some((_, label)) = tables.sides.labels.get(&u64::from(section)) else {
            continue;
        };
        let spec = encode_tab_spec(label, "", "");
        let flags = 64 | (u32::from(placed(section, "sidebar-collapsed")) << 7);
        side(&mut tables.sides, Covered::new(section, 1));
        insert(
            &mut tables.sides,
            TabBarItem::new(section, bar, order as u32, flags),
            spec,
        );
        for (order, &id) in tables.items[index[&section]].children.iter().enumerate() {
            let Some(row) = visible(id) else { continue };
            let node = &tables.items[index[&id]].node;
            if node.flags & exact_scene::flag::PRESSABLE == 0 {
                continue;
            }
            let href = tables.sides.hrefs.get(&u64::from(id));
            let disabled = row
                .properties
                .carried()
                .is_some_and(|c| matches!(c.get(PropId::Disabled as u16), Some(Value::Bool(true))));
            let flags = 256 | (u32::from(href.is_none()) << 9) | (u32::from(disabled) << 1);
            let title = first_descendant_text(id, reader, numbers, index, tables)
                .or_else(|| {
                    tables
                        .sides
                        .labels
                        .get(&u64::from(id))
                        .map(|(_, s)| s.clone())
                })
                .unwrap_or_default();
            let spec = encode_tab_spec(&title, href.map_or("", |(_, s)| s.as_str()), "");
            insert(
                &mut tables.sides,
                TabBarItem::new(id, bar, order as u32, flags),
                spec,
            );
        }
    }
}

fn find_accessory(
    tablist_parent: Option<u32>,
    tablist_ancestor_hidden: bool,
    route_nodes: &BTreeSet<u32>,
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    item_index: &BTreeMap<u32, usize>,
    tables: &Tables,
) -> u32 {
    let is_accessory = |node_id: u32| -> bool {
        let Some(slot) = numbers.resolve(reader, node_id) else {
            return false;
        };
        let Some(row) = reader.get(slot) else {
            return false;
        };
        if row.layout.is_some_and(|l| l.display == Display::None) {
            return false;
        }
        row.properties.carried().is_some_and(|c| {
            matches!(
                c.get(PropId::ToolbarPlacement as u16),
                Some(Value::Str(s)) if s.with_str(|w| w == "tab-accessory")
            )
        })
    };

    if !tablist_ancestor_hidden {
        if let Some(pid) = tablist_parent {
            if let Some(&pidx) = item_index.get(&pid) {
                for &sib in &tables.items[pidx].children {
                    if is_accessory(sib) {
                        return sib;
                    }
                }
            }
        }
    }

    let mut stack: Vec<(u32, bool)> = tables.roots.iter().rev().map(|&r| (r, false)).collect();
    while let Some((node_id, ancestor_hidden)) = stack.pop() {
        if route_nodes.contains(&node_id) {
            continue;
        }
        let self_hidden = numbers
            .resolve(reader, node_id)
            .and_then(|slot| reader.get(slot))
            .is_some_and(|row| row.layout.is_some_and(|l| l.display == Display::None));
        if ancestor_hidden || self_hidden {
            continue;
        }
        if is_accessory(node_id) {
            return node_id;
        }
        if let Some(&idx) = item_index.get(&node_id) {
            for &cid in tables.items[idx].children.iter().rev() {
                stack.push((cid, false));
            }
        }
    }
    0
}
