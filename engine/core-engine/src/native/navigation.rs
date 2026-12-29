//! The navigation tree of a scene: its routes, their bars and the controls in them.
use super::*;

mod items;
#[cfg(exact_route_flights)]
mod shared;

const LEADING_TITLES: bool = cfg!(any(not(exact_core_product), exact_leading_titles))
    && !cfg!(any(exact_host_appkit, exact_android_canvas));

const TITLE_SEGMENTS: bool =
    cfg!(any(not(exact_core_product), exact_title_segments)) && !cfg!(exact_android_canvas);

/// AppKit's sheets have no stops for a page to choose among.
const SHEET_STOPS: bool =
    cfg!(any(not(exact_core_product), exact_sheet_stops)) && !cfg!(exact_host_appkit);

#[derive(Clone, Default, PartialEq)]
pub(crate) struct NavProps {
    pub(crate) facts: u32,
    pub(crate) name: Option<String>,
    pub(crate) bottom_toolbar: bool,
    search_control: bool,
    scopes_on_entry: bool,
    bar_flags: u32,
    scrolls: bool,
    implicit_background: bool,
    disabled: bool,
    readout_kind: bool,
    leading_title: bool,
    symbol: Option<String>,
}

impl NavProps {
    /// Outside the subtrees read by native bars, disabled affects only the control.
    pub(crate) fn keep_disabled(&mut self, shown: &Self) {
        self.disabled = shown.disabled;
        self.facts = (self.facts & !fact::DISABLED) | (shown.facts & fact::DISABLED);
    }
}

#[derive(Clone, Default)]
pub(crate) struct NavNode {
    pub(crate) props: NavProps,
    children: Vec<u32>,
}

#[derive(Clone)]
pub(crate) struct NavRoute {
    node: u32,
    key: Option<u64>,
    back: Option<String>,
    mode: u32,
    scroll_selector: Option<String>,
    source_selector: Option<String>,
}

#[derive(Clone)]
pub(crate) struct NavUpdate {
    pub(crate) props: NavProps,
    children: Option<Vec<u32>>,
    pub(crate) route: Option<NavRoute>,
    #[cfg(exact_route_flights)]
    pub(crate) shared: Option<String>,
}

#[derive(Clone, Default)]
pub(crate) struct Navigation {
    column_routes: Box<[u32]>,
    pub(crate) nodes: BTreeMap<u32, NavNode>,
    pub(crate) routes: BTreeMap<u32, NavRoute>,
    names: NamedNodes,
    #[cfg(exact_route_flights)]
    shared: shared::SharedNames,
    pub(crate) last_pushed: BTreeSet<u64>,
    pub(crate) watched_names: BTreeSet<String>,
    drawn_bars: bool,
    modal_back: bool,
    /// The plan has the two or more tab routes that a native tab bar needs.
    pub(crate) tabbed: bool,
}

fn node_in_subtree(
    reader: &ReaderProjection,
    numbers: &NodeNumbers,
    node: u32,
    root: exact_core::SlotId,
) -> bool {
    let mut cur = numbers.resolve(reader, node);
    while let Some(id) = cur {
        if id == root {
            return true;
        }
        cur = reader
            .get(id)
            .and_then(|row| row.layout)
            .and_then(|l| l.parent);
    }
    false
}

struct RouteTree<'a>(&'a BTreeMap<u32, NavNode>, Option<&'a str>);
impl Tree for RouteTree<'_> {
    type Node = u32;
    fn facts(&self, id: u32) -> u32 {
        let node = &self.0[&id];
        node.props.facts
            | if self.1.is_some() && self.1 == node.props.name.as_deref() {
                fact::BACK
            } else {
                0
            }
    }
    fn children(&self, id: u32) -> Vec<u32> {
        self.0[&id].children.clone()
    }
}

/// What a product with a native bar holds. Without one in its links a product holds no
/// tree, and the code that reads or draws one is not compiled into it.
pub(crate) fn with_bar<const SELECT: u32, T>(tree: Option<T>) -> Option<T> {
    if const { SELECT & exact_core_plan::NATIVE_BAR != 0 } {
        tree
    } else {
        None
    }
}

impl crate::publication::Projection {
    // UIKit menus need this revision's bar items. A bar's Back control
    // in turn depends on the invocations resolved with those menus.
    pub(crate) fn publish_bars_and_dialogs<const SELECT: u32>(
        &mut self,
        core: &exact_core::CoreSession,
        numbers: &NodeNumbers,
        pushed: &BTreeSet<u64>,
        plan: &Plan,
        dialogs: bool,
        links: Option<NativeTables>,
    ) -> Result<(), String> {
        let reader = core.reader();
        let backs = if let Some(nav) = with_bar::<SELECT, _>(self.nav.as_mut()) {
            nav.publish(core, &reader, numbers, &mut self.tables.sides, pushed, plan)?
        } else {
            Vec::new()
        };
        if dialogs {
            self.dialogs
                .publish(&mut self.tables, links, numbers, &self.rows, &reader, core)?;
        }
        if let Some(nav) = with_bar::<SELECT, _>(self.nav.as_mut()) {
            let sides = &mut self.tables.sides;
            for (route, name) in backs {
                let back = nav.find_back_control(route, &name, sides);
                sides.chrome.get_mut(&u64::from(route)).unwrap().0.back = back;
                nav.watched_names.insert(name);
            }
            #[cfg(any(not(exact_core_product), exact_back_display))]
            nav.publish_back_titles(&reader, numbers, sides, pushed);
        }
        Ok(())
    }
}

impl Navigation {
    pub fn new(plan: &Plan, drawn_bars: bool, modal_back: bool) -> Self {
        Self {
            drawn_bars,
            modal_back,
            tabbed: plan.routes.iter().filter(|r| r.tab).nth(1).is_some(),
            column_routes: plan
                .route_splits
                .iter()
                .map(|s| s.route.0 + 1)
                .chain(plan.route_inspectors.iter().map(|i| i.route.0 + 1))
                .collect(),
            ..Self::default()
        }
    }

    pub fn extract(
        node: u32,
        row: &TextNode,
        site: Site,
        plan: &Plan,
        children: Option<Vec<u32>>,
    ) -> Result<NavUpdate, String> {
        let props_read = &row.properties;
        let owned = |key| props_read.owned(key).map_err(|e| format!("{e:?}"));
        let crate::bar::BarNode {
            role,
            bar,
            disabled,
            node_type,
            search_control,
            scopes_on_entry,
            bar_flags,
            facts,
        } = crate::bar::read(row, site, plan)?;
        let facts = if TITLE_EDITOR && node_type == NodeType::TextInput && props_read.carried().is_some_and(|c| {
            matches!(c.get(PropId::ToolbarPlacement as u16), Some(Value::Str(s)) if *s == "title")
        }) {
            facts | fact::TITLE_FIELD
        } else {
            facts
        };
        let symbol = owned(StringProperty::ImageSource)?.and_then(|src| {
            src.strip_prefix("symbol:")
                .map(|rest| exact_schema::apple_symbol_name(rest).to_owned())
        });
        let leading_title = LEADING_TITLES
            && facts & fact::HEADING != 0
            && row
                .layout
                .is_some_and(|l| l.text.own_alignment() && matches!(l.text.alignment, 1 | 5));
        let name = owned(StringProperty::Id)?;
        let key = owned(StringProperty::NavigationKey)?;
        let scroll_selector = owned(StringProperty::NavigationScroll)?;
        let route = if key.is_some() || bar.is_some() || scroll_selector.is_some() {
            let mode = bar.as_deref().unwrap_or("auto");
            let mode = Properties::navigation_mode(mode).map_err(|_| {
                format!("navigationBar `{mode}` is unknown; use auto, none, transparent, clear or opaque")
            })?;
            let back = owned(StringProperty::NavigationBack)?;
            Some(NavRoute {
                node,
                key: key.and_then(|s| s.parse().ok()),
                back,
                mode,
                scroll_selector,
                source_selector: props_read.carried().and_then(|columns| {
                    match columns.get(PropId::NavigationSource as u16) {
                        Some(Value::Str(name)) => Some(name.with_str(str::to_owned)),
                        _ => None,
                    }
                }),
            })
        } else {
            None
        };
        let scrolls = matches!(node_type, NodeType::ScrollView | NodeType::List);
        let implicit_background = (route.is_some() || (scrolls && name.is_some()))
            && site.implicit_background(plan, route.is_some());
        Ok(NavUpdate {
            props: NavProps {
                facts,
                name,
                search_control,
                scopes_on_entry,
                bar_flags,
                bottom_toolbar: cfg!(any(test, target_os = "ios")) && role.as_deref() == Some("toolbar")
                    && props_read.carried().is_some_and(|c| {
                        matches!(c.get(PropId::ToolbarPlacement as u16), Some(Value::Str(s)) if s.with_str(|word| word == "bottom"))
                    }),
                scrolls,
                leading_title,
                implicit_background,
                disabled: disabled
                    || TITLE_EDITOR && facts & fact::TITLE_FIELD != 0
                        && props_read.flag(PropId::Editable as u16) == Some(false),
                readout_kind: matches!(node_type, NodeType::Text | NodeType::Image)
                    || (node_type == NodeType::Control && site.control(plan) == Some("progress")),
                symbol,
            },
            children,
            route,
            #[cfg(exact_route_flights)]
            shared: shared::name(row),
        })
    }

    pub fn node(&mut self, host: &HostRow, site: (Kind, Site), plan: &Plan) -> Result<(), String> {
        let update = Self::extract(
            host.node,
            &host.row,
            site.1,
            plan,
            Some(host.children.clone()),
        )?;
        self.apply(host.node, update);
        Ok(())
    }

    pub fn apply(&mut self, node: u32, update: NavUpdate) {
        #[cfg(exact_route_flights)]
        self.shared.set(node, update.shared);
        let held = self.nodes.entry(node).or_default();
        if held.props.name != update.props.name {
            remove_named_node(&mut self.names, held.props.name.take(), node);
            if let Some(name) = &update.props.name {
                self.names.entry(name.clone()).or_default().insert(node);
            }
        }
        held.props = update.props;
        if let Some(children) = update.children {
            held.children = children;
        }
        if let Some(route) = update.route {
            self.routes.insert(node, route);
        } else {
            self.routes.remove(&node);
        }
    }

    pub fn remove(&mut self, node: u32) {
        #[cfg(exact_route_flights)]
        self.shared.set(node, None);
        self.routes.remove(&node);
        let name = self.nodes.remove(&node).and_then(|n| n.props.name);
        remove_named_node(&mut self.names, name, node);
    }

    /// The page beneath the page `key` in the same stack.
    fn beneath(key: u64, sides: &Sides) -> Option<&exact_scene::Entry> {
        let page = &sides.entries.get(&key)?.0;
        sides
            .entries
            .values()
            .map(|(entry, _)| entry)
            .filter(|entry| {
                entry.outlet == page.outlet
                    && entry.modal_group == page.modal_group
                    && entry.presented_stack == page.presented_stack
                    && entry.stack_order() < page.stack_order()
            })
            .max_by_key(|entry| entry.stack_order())
    }

    /// The element that a route's page grows out of, on the page beneath in the same stack.
    fn source_beneath(
        &self,
        reader: &ReaderProjection,
        numbers: &NodeNumbers,
        route: &NavRoute,
        name: &str,
        sides: &Sides,
    ) -> Option<u32> {
        let named = self.names.get(name)?;
        let beneath = Self::beneath(route.key?, sides)?;
        let root = numbers.resolve(reader, beneath.node)?;
        let mut found = named.iter().copied();
        found.find(|&node| node_in_subtree(reader, numbers, node, root))
    }

    /// A host hides a page by the node of its entry, which is the first root of the page. This
    /// covers the other roots while another page stands in its place. A sheet leaves the page
    /// below it in view.
    fn cover_roots(&self, reader: &ReaderProjection, numbers: &NodeNumbers, sides: &mut Sides) {
        let entries = || sides.entries.values().map(|(entry, _)| entry);
        let tabbed = entries().any(|entry| entry.stack().is_some());
        let hidden = |route: &&NavRoute| {
            let Some((page, _)) = route.key.and_then(|key| sides.entries.get(&key)) else {
                return false;
            };
            let place = |e: &exact_scene::Entry| (e.outlet, e.column, e.modal_group, e.stack());
            let over = |e: &exact_scene::Entry| {
                e.stack_order() > page.stack_order() && place(e) == place(page)
                    || e.modal_group > page.modal_group
                        && e.presentation == exact_scene::Presentation::FullScreen as u32
            };
            // The navigation root can carry the key of a page inside it.
            page.node != route.node
                && (tabbed && page.stack().is_none() || entries().any(over))
                && numbers
                    .resolve(reader, route.node)
                    .is_some_and(|root| !node_in_subtree(reader, numbers, page.node, root))
        };
        let hidden: Vec<_> = self
            .routes
            .values()
            .filter(hidden)
            .map(|r| r.node)
            .collect();
        for node in hidden {
            side(sides, exact_scene::Covered::new(node, 1));
        }
    }

    pub(super) fn publish(
        &mut self,
        core: &exact_core::CoreSession,
        reader: &ReaderProjection,
        numbers: &NodeNumbers,
        sides: &mut Sides,
        pushed: &BTreeSet<u64>,
        plan: &Plan,
    ) -> Result<Vec<(u32, String)>, String> {
        sides.chrome.clear();
        sides.chrome_items.clear();
        sides.covered.clear();
        sides.route_sources.clear();
        self.cover_roots(reader, numbers, sides);
        #[cfg(exact_route_flights)]
        self.shared.publish(reader, numbers, sides);
        self.last_pushed.clone_from(pushed);
        self.watched_names.clear();
        let mut backs = Vec::new();
        for r in self.routes.values() {
            if let Some(name) = r.source_selector.as_ref().filter(|name| !name.is_empty()) {
                self.watched_names.insert(name.clone());
                if let Some(source) = self.source_beneath(reader, numbers, r, name, sides) {
                    insert(sides, RouteSource::new(r.node, source), String::new());
                }
            }
            let mut scroll = 0;
            if let Some(name) = &r.scroll_selector {
                self.watched_names.insert(name.clone());
                if let Some(candidates) = self.names.get(name) {
                    let target = numbers.resolve(reader, r.node);
                    let mut found = candidates.iter().copied().filter(|&node| {
                        target.is_some_and(|root| node_in_subtree(reader, numbers, node, root))
                    });
                    if let Some(id) = found.next() {
                        if found.next().is_some() {
                            return Err(format!(
                                "navigationScroll `{name}` names multiple nodes in its route; give exactly one scroll node that id"
                            ));
                        }
                        if !self.nodes[&id].props.scrolls {
                            return Err(format!(
                                "navigationScroll `{name}` is not a scroll node; name a scroll"
                            ));
                        }
                        scroll = id;
                    }
                }
            }
            // Resolve the nearest enclosing `navigationBack` selector along this route's own
            // ancestor chain (e.g. its outlet `<main navigationBack="back">`) without leaking
            // selectors across unrelated outlets.
            let ancestor_back = if r.back.as_deref().is_some_and(|s| !s.is_empty()) {
                None
            } else {
                let mut found = None;
                let mut cur = numbers
                    .resolve(reader, r.node)
                    .and_then(|slot| reader.get(slot))
                    .and_then(|row| row.layout)
                    .and_then(|l| l.parent);
                while let Some(slot) = cur {
                    let Some(row) = reader.get(slot) else {
                        break;
                    };
                    if let Ok(Some(back)) = row.properties.owned(StringProperty::NavigationBack) {
                        if !back.is_empty() {
                            found = Some(back);
                            break;
                        }
                    }
                    cur = row.layout.and_then(|l| l.parent);
                }
                found
            };
            let route_back = r
                .back
                .as_deref()
                .filter(|s| !s.is_empty())
                .or(ancestor_back.as_deref());
            let back = match route_back {
                Some(name) if cfg!(exact_invokers) && self.modal_back => {
                    backs.push((r.node, name.to_owned()));
                    0
                }
                Some(name) => {
                    self.watched_names.insert(name.to_owned());
                    self.find_back_control(r.node, name, sides)
                }
                None => 0,
            };
            let tree = RouteTree(&self.nodes, route_back);
            let pushed = r.key.is_some_and(|k| pushed.contains(&k));
            // The navigation root can carry the key of its top page. Only a page has a bar, so the
            // root draws its own header and toolbar. A Mac window has a toolbar without a page.
            let page = r
                .key
                .and_then(|key| sides.entries.get(&key))
                .is_none_or(|(entry, _)| {
                    entry.node == r.node || cfg!(exact_host_appkit) && entry.node == 0
                });
            let shape = page.then(|| header_bar(&tree, r.node, pushed)).flatten();
            let bar = Bar::of(!page || r.mode == 1, shape.is_some(), pushed, true) as u32;
            let header = shape.as_ref().map_or(0, |s| s.header);
            let large = shape.as_ref().is_some_and(|s| s.level == 1);
            let heading = shape.as_ref().and_then(|s| s.heading);
            let subtitle = shape.as_ref().and_then(|s| s.subtitle).unwrap_or(0);
            let title_mode = if large {
                1
            } else if LEADING_TITLES
                // The segments take the title's place.
                && !(TITLE_SEGMENTS && shape.as_ref().is_some_and(|s| s.segments.is_some()))
                && heading.is_some_and(|h| self.nodes[&h].props.leading_title)
            {
                2
            } else {
                0
            };
            let title_weight = heading
                .and_then(|h| numbers.resolve(reader, h))
                .and_then(|slot| reader.get(slot)?.layout)
                .filter(|l| l.text.own_weight())
                .map_or(0, |l| u32::from(l.text.start.weight));
            let editor = heading
                .filter(|h| TITLE_EDITOR && self.nodes[h].props.facts & fact::TITLE_FIELD != 0);
            let title = heading
                .and_then(|h| sides.texts.get(&u64::from(h)))
                .map(|(_, s)| {
                    if editor.is_some() {
                        s.as_str().into()
                    } else {
                        exact_text::whitespace::collapse_normal(s)
                    }
                })
                .filter(|collapsed| !collapsed.is_empty())
                .map_or_else(String::new, |collapsed| collapsed.into_owned());
            if header != 0 && bar != Bar::Hidden as u32 {
                if !self.drawn_bars {
                    side(sides, exact_scene::Covered::new(header, 1));
                }
                if let Some(shape) = &shape {
                    // A field keeps its own value, traits and input target. The bar row
                    // identifies the one header whose cover the native editor can cross.
                    if let Some(id) = editor {
                        let flags =
                            TITLE_FIELD_FLAG | (u32::from(self.nodes[&id].props.disabled) << 1);
                        insert(
                            sides,
                            ChromeItem::new(id, r.node, header, 0, flags, 0),
                            encode_chrome_spec("", "", ""),
                        );
                    }
                    if let Some(id) = shape.search {
                        let disabled = self.nodes[&id].props.disabled;
                        let (flags, results, watched) =
                            self.search_item(reader, numbers, id, r.node, header);
                        if let Some(name) = watched {
                            self.watched_names.insert(name);
                        }
                        insert(
                            sides,
                            ChromeItem::new(
                                id,
                                r.node,
                                header,
                                0,
                                (u32::from(disabled) << 1) | flags,
                                results,
                            ),
                            encode_chrome_spec("", "", ""),
                        );
                    }
                    if let Some(list) = shape.segments.filter(|_| TITLE_SEGMENTS) {
                        self.publish_segments(sides, list, r.node, header);
                    }
                    for (ids, flags) in [(&shape.leading, 0), (&shape.trailing, 1)] {
                        for (ordinal, &id) in ids.iter().enumerate() {
                            if let Some((mut item, spec)) =
                                self.bar_item(sides, id, r.node, header, ordinal, flags)
                            {
                                if cfg!(any(not(exact_core_product), exact_header_default))
                                    && numbers
                                        .resolve(reader, id)
                                        .and_then(|slot| reader.get(slot))
                                        .is_some_and(|row| is_return_default(&row.properties))
                                {
                                    item.flags |= 1 << 12;
                                }
                                insert(sides, item, spec);
                            }
                        }
                    }
                }
            }
            #[cfg(all(exact_host_appkit, any(not(exact_core_product), exact_bar_placement)))]
            if !self.drawn_bars {
                self.publish_window_commands(reader, numbers, sides, r.node);
            }
            if page && !self.drawn_bars {
                let search =
                    bar != Bar::Hidden as u32 && shape.as_ref().is_none_or(|s| s.search.is_none());
                self.publish_toolbar(reader, numbers, sides, r.node, search);
            }
            let implicit_backgrounds =
                if r.key
                    .and_then(|key| sides.entries.get(&key))
                    .is_some_and(|(entry, _)| {
                        entry.node == r.node
                            && (entry.modal_group != 0 || self.column_routes.contains(&entry.route))
                    })
                {
                    let implicit = |id| {
                        u32::from(
                            self.nodes
                                .get(&id)
                                .is_some_and(|n| n.props.implicit_background),
                        )
                    };
                    implicit(r.node) | (implicit(scroll) << 1)
                } else {
                    0
                };
            let (mut grabber, mut available) = (0, 0);
            let (selected, serial) = r
                .key
                .and_then(|key| {
                    let entry = sides.entries.get(&key)?.0;
                    if entry.node != r.node
                        || entry.presentation != exact_scene::Presentation::Sheet as u32
                    {
                        return None;
                    }
                    let route = plan.routes.get(entry.route.checked_sub(1)? as usize)?;
                    let row = reader.get(numbers.resolve(reader, r.node)?)?;
                    let props = row.properties.carried()?;
                    if let Some(Value::Str(word)) = props.get(PropId::NavigationGrabber as u16) {
                        grabber = word
                            .with_str(exact_core_plan::native_tables::grabber)
                            .unwrap_or_default();
                    }
                    if SHEET_STOPS {
                        if let Some(Value::Str(words)) = props.get(PropId::NavigationDetent as u16)
                        {
                            let page_owned = core
                                .declaration(row.id)
                                .and_then(|id| plan.nodes.get(id as usize))
                                .is_some_and(|n| exact_core_plan::native_tables::owns_page_stops(plan, &n));
                            if !page_owned {
                                available = words.with_str(|words| plan.sheet_stop_set(route, words));
                            }
                        }
                    }
                    // UIKit places its sheets itself and compares the whole word.
                    #[cfg(all(
                        any(exact_full_size_sheets, not(exact_core_product)),
                        not(any(exact_host_appkit, target_os = "ios"))
                    ))]
                    if matches!(props.get(PropId::NavigationFullSizeContent as u16), Some(Value::Str(s)) if *s == "true")
                    {
                        grabber |= 4;
                    }
                    let Value::Str(request) = props.get(PropId::NavigationSelectedDetent as u16)?
                    else {
                        return None;
                    };
                    let index = request.with_str(|word| {
                        if plan.sheet_stops(route).next().is_some() {
                            return if word.is_empty() {
                                Some(0)
                            } else {
                                plan.sheet_stop(route, word)
                            };
                        }
                        let Value::Str(stops) = props.get(PropId::NavigationDetent as u16)? else {
                            return None;
                        };
                        stops.with_str(|stops| {
                            stops
                                .split_ascii_whitespace()
                                .position(|stop| word.is_empty() || stop == word)
                        })
                    })?;
                    let serial = match props.get(PropId::NavigationDetentRequest as u16) {
                        Some(Value::Int(n)) => u32::try_from(*n).unwrap_or_default(),
                        _ => 0,
                    };
                    Some((index as u32 + 1, serial))
                })
                .unwrap_or_default();
            insert(
                sides,
                Chrome::new(
                    r.node,
                    bar,
                    r.mode,
                    title_mode,
                    scroll,
                    header,
                    back,
                    title_weight,
                    subtitle,
                    implicit_backgrounds,
                    selected,
                    serial,
                    grabber,
                    #[cfg(any(
                        exact_sheet_stops,
                        not(exact_core_product),
                        not(any(target_os = "ios", target_os = "android"))
                    ))]
                    available,
                ),
                title,
            );
        }
        Ok(backs)
    }

    // An unresolved relation still declares placement. Its controller may
    // already be active when the app first mounts the result list.
    fn search_item(
        &self,
        reader: &ReaderProjection,
        numbers: &NodeNumbers,
        field: u32,
        route: u32,
        header: u32,
    ) -> (u32, u32, Option<String>) {
        let Some(row) = numbers
            .resolve(reader, field)
            .and_then(|slot| reader.get(slot))
        else {
            return (0, 0, None);
        };
        let sticky = u32::from(row.layout.is_some_and(|layout| layout.sticky_field_top())) << 8;
        let Some(props) = row.properties.carried() else {
            return (sticky, 0, None);
        };
        let is =
            |id: PropId, word| matches!(props.get(id as u16), Some(Value::Str(s)) if *s == word);
        let stacked = u32::from(is(PropId::SearchBarPlacement, "stacked")) << 16;
        // The resolved field hints alone cannot distinguish inputmode="search"
        // from the implicit keyboard of an ordinary search input.
        let authored = |id: PropId| u32::from(matches!(props.get(id as u16), Some(Value::Str(_))));
        let flags = sticky
            | stacked
            | (authored(PropId::InputMode) << 3)
            | (authored(PropId::Autocorrect) << 4);
        if !is(PropId::SearchResultsPlacement, "detail") {
            return (flags, 0, None);
        }
        let flags = flags | 4;
        let Some(Value::Str(name)) = props.get(PropId::AccessibilityControls as u16) else {
            return (flags, 0, None);
        };
        let mut watched = None;
        let results = name.with_str(|name| {
            if !name.is_empty() {
                watched = Some(name.to_owned());
            }
            let mut matches = self.nodes[&route].children.iter().copied().filter(|&id| {
                id != header
                    && !name.is_empty()
                    && !self.routes.contains_key(&id)
                    && self.nodes.get(&id).and_then(|n| n.props.name.as_deref()) == Some(name)
            });
            match (matches.next(), matches.next()) {
                (Some(id), None) if self.nodes[&id].props.facts & fact::HIDDEN == 0 => id,
                _ => 0,
            }
        });
        (flags, results, watched)
    }

    fn chrome_item_spec(&self, node: u32, sides: &Sides) -> (String, String, String) {
        let label = sides
            .labels
            .get(&u64::from(node))
            .map(|(_, s)| exact_text::whitespace::collapse_normal(s).into_owned())
            .unwrap_or_default();
        let mut texts: Vec<String> = Vec::new();
        let mut symbol = String::new();
        let mut stack = vec![node];
        while let Some(cur) = stack.pop() {
            if let Some(nav_node) = self.nodes.get(&cur) {
                if nav_node.props.facts & (fact::HIDDEN | fact::LAYER) != 0 {
                    continue;
                }
                if symbol.is_empty() {
                    if let Some(sym) = &nav_node.props.symbol {
                        if !sym.is_empty() {
                            symbol = sym.clone();
                        }
                    }
                }
                if let Some((_, text)) = sides.texts.get(&u64::from(cur)) {
                    let collapsed = exact_text::whitespace::collapse_normal(text);
                    if !collapsed.is_empty() {
                        texts.push(collapsed.into_owned());
                    }
                }
                for &child in nav_node.children.iter().rev() {
                    stack.push(child);
                }
            }
        }
        (texts.join(" "), symbol, label)
    }
}

/// Length-prefixed UTF-8 encoding (`<tlen>:<title><slen>:<symbol><llen>:<label>`) so
/// arbitrary authored text (including `U+0000`) round-trips unambiguously across the scene wire.
fn encode_chrome_spec(title: &str, symbol: &str, label: &str) -> String {
    format!(
        "{}:{}{}:{}{}:{}",
        title.len(),
        title,
        symbol.len(),
        symbol,
        label.len(),
        label
    )
}
