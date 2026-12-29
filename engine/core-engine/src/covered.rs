//! Whether a covered navigation entry holds a scroller.
//!
//! In each outlet the top entry of the selected tab's stack takes input, and the content of
//! every other entry is covered. A scroll is judged by the live state: a navigation not yet
//! presented covers its list, or uncovers it. What coverage is read from is the router's
//! entries and the rows that carry a navigation key or a back action. Where neither has
//! moved since the last revision the published scene answers. Where one has, the live
//! scene is projected once, and what it covers is kept until one of them moves again or a
//! revision is taken, which the next change is measured from: an edit of anything else,
//! and the scroll of a list, leave it standing. Native bars and dialogs can also change
//! coverage through ordinary row edits. Their scroll and target checks share a snapshot
//! only for the same reader epoch and router state.
use super::*;
use exact_core::scene_delta::{PendingItem, StringProperty as Sp};
use exact_core::SmallSort;
use exact_scene::{flag, Kind};

/// What the pending delta changes of the rows that coverage is read from: nothing, or the
/// epoch alone, where the delta does not tell and every later one may move coverage, or
/// each row made, removed or changed from what the last revision published that has a
/// navigation key below an outlet or a back action, as three numbers each.
type Moved = Vec<u64>;

const KEYED: u64 = 1;
const BACK: u64 = 2;
const REMOVED: u64 = 4;

fn number(id: SlotId) -> u64 {
    u64::from(id.generation) << 32 | u64::from(id.slot)
}

#[derive(Clone, Copy)]
enum Preserved {
    All,
    Outside(u32),
    None,
}

#[derive(Default)]
pub(super) struct Covered {
    /// Change length and contents, then covered node numbers.
    held: core::cell::Cell<Vec<u64>>,
    /// Where the pending delta at this epoch preserves published input and coverage.
    preserved: core::cell::Cell<Option<(u64, Preserved)>>,
    #[cfg(exact_native)]
    input: core::cell::Cell<Option<(u64, Box<Producer>)>>,
}

impl Covered {
    /// The router has moved.
    pub fn clear(&self) {
        self.held.take();
        self.preserved.set(None);
        #[cfg(exact_native)]
        self.input.take();
    }

    /// A revision has been taken: the next change is measured from it.
    pub fn forget(&self) {
        let mut held = self.held.take();
        self.preserved.set(None);
        #[cfg(exact_native)]
        self.input.take();
        held.clear();
        if held.capacity() > 64 {
            held.shrink_to(16);
        }
        self.held.set(held);
    }

    fn hold(&self, moved: &[u64], nodes: &BTreeSet<SlotId>) {
        let mut held = self.held.take();
        held.clear();
        held.push(moved.len() as u64);
        held.extend(moved);
        let start = held.len();
        held.extend(nodes.iter().copied().map(number));
        held[start..].small_sort();
        self.held.set(held);
    }

    /// What `read` finds in the covered nodes held under `moved`, or nothing.
    fn read<T>(&self, moved: &[u64], read: impl FnOnce(&[u64]) -> T) -> Option<T> {
        let held = self.held.take();
        let found = held.split_first().and_then(|(&width, rest)| {
            let (change, nodes) = rest.split_at(width as usize);
            (change == moved).then(|| read(nodes))
        });
        self.held.set(held);
        found
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Whether a covered entry holds a scroller, given its slot and its host node.
    pub(super) fn covers(&self, id: SlotId, node: u32) -> bool {
        let covered = self.judged(id, node);
        // Where a test asks, every answer is compared with a projection made for it.
        #[cfg(test)]
        if self.navigates() && self.tests.coverage.borrow().is_some() {
            let nodes = self.live_coverage().expect("a live scene");
            let session = self.session.as_ref().expect("a mounted scroller");
            let live = session.reader().ancestor(id, |at| nodes.contains(&at));
            let mut coverage = self.tests.coverage.borrow_mut();
            let (checked, found) = coverage.as_mut().unwrap();
            *checked += 1;
            if live.is_some() != covered {
                found.push(format!("node {node}: covered {covered}, live {live:?}"));
            }
        }
        covered
    }

    /// A single target reads its own eligibility and its ancestors' coverage.
    /// A reader of the whole scene needs every input fact to stand.
    pub(super) fn pending_preserves_published_input(
        &self,
        session: &Session<DATA, SELECT>,
        head: u64,
        target: Option<u32>,
    ) -> bool {
        #[cfg(test)]
        if self.tests.seed == Seed::FullProjection {
            return false;
        }
        if self.view.status.routed() || self.view.status.recovering() {
            return false;
        }
        let scene = &self.view.scene.snapshot();
        let applies = |preserved| match preserved {
            Preserved::All => true,
            Preserved::None => false,
            Preserved::Outside(root) => target.is_some_and(|node| {
                !core::iter::successors(Some(node), |&id| scene.parent(id)).any(|id| id == root)
            }),
        };
        if let Some((epoch, preserved)) = self.view.covered.preserved.get() {
            if epoch == head {
                return applies(preserved);
            }
        }
        let Some(last) = self.view.last.as_ref() else {
            return false;
        };
        #[cfg(exact_native)]
        if self.view.sites.navigation && last.nav.is_none() {
            return false;
        }
        let core = session.style_reader();
        let mut guard = PendingInput {
            view: &self.view,
            core: &core,
            last,
            scene,
            preserved: Preserved::All,
            dup_keys: core::cell::OnceCell::new(),
            #[cfg(exact_native)]
            bars: core::cell::OnceCell::new(),
        };
        let preserved = match core.visit_pending(|item| guard.preserves(item).is_some()) {
            Some(true) => guard.preserved,
            _ => Preserved::None,
        };
        self.view.covered.preserved.set(Some((head, preserved)));
        applies(preserved)
    }

    /// Scroll and target checks share one projection per reader epoch and router state.
    #[cfg(exact_native)]
    pub(super) fn with_input_scene<T>(
        &self,
        read: impl FnOnce(&exact_scene::Snapshot) -> T,
    ) -> Option<T> {
        self.with_input_scene_for(None, read)
    }

    #[cfg(exact_native)]
    fn with_input_scene_for<T>(
        &self,
        target: Option<u32>,
        read: impl FnOnce(&exact_scene::Snapshot) -> T,
    ) -> Option<T> {
        let view = &self.view;
        let session = self.session.as_ref()?;
        let base = session.core().scene_base();
        if !view.status.routed()
            && !view.status.recovering()
            && view.last.is_some()
            && (base.head == base.frozen.unwrap_or(base.acknowledged)
                || self.pending_preserves_published_input(session, base.head, target))
        {
            return Some(read(view.scene.snapshot()));
        }
        let cache = &view.covered.input;
        let cached = cache.take();
        if let Some((held, scene)) = cached.as_ref() {
            if *held == base.head && view.last.is_some() {
                let result = read(scene.snapshot());
                cache.set(cached);
                return Some(result);
            }
        }
        let core = session.style_reader();
        let (projection, _) = view.project::<EDITS>(&core).ok()?;
        let tables = projection.tables;
        core.table_work()
            .count(|c| c.pending_projected += tables.items.len() as u64);
        let mut scene = Box::new(Producer::new(view.scene.session(), view.generation).ok()?);
        scene
            .walk_projection(None, alloc::borrow::Cow::Borrowed(&tables))
            .ok()?;
        #[cfg(any(exact_popovers, all(exact_android_canvas, not(exact_core_product))))]
        scene.inherit_modal_panels(view.scene.snapshot());
        let result = read(scene.snapshot());
        cache.set(Some((base.head, scene)));
        Some(result)
    }

    pub(super) fn slot_inert(
        &self,
        reader: &exact_core::scene_delta::ReaderProjection,
        slot: SlotId,
    ) -> bool {
        if SELECT & exact_core_plan::CARRIED == 0 {
            return false;
        }
        let inert = PropId::Inert as u16;
        let mut cur = Some(slot);
        while let Some(id) = cur {
            let Some(row) = reader.get(id) else {
                break;
            };
            if row.properties.flag(inert) == Some(true) {
                return true;
            }
            #[cfg(exact_native)]
            if self.view.sites.dialogs
                && self
                    .view
                    .numbers
                    .held(id)
                    .is_some_and(|node| self.view.scene.snapshot().modal_dialog(node))
            {
                return false;
            }
            if self.view.is_active_modal_slot(reader, id) {
                return false;
            }
            #[cfg(not(exact_core_product))]
            if self.owns_input(&row) {
                return false;
            }
            cur = row.layout.and_then(|l| l.parent);
        }
        false
    }

    /// Whether this row is the open dialog that owns input.
    #[cfg(not(exact_core_product))]
    fn owns_input(&self, row: &TextNode) -> bool {
        let top = self.session.as_ref().and_then(|s| s.open_modals()?.last());
        top.is_some_and(|top| matches!(crate::screen::dialog(row, Some(top)), Some((_, true))))
    }

    /// Whether a cover or authored inertness keeps `node` from input. A scene without native
    /// dialogs does not say which one is open, so the session does. Linux and Windows present
    /// dialogs themselves, so theirs is such a scene even in a build with native views.
    pub(super) fn scene_inert(&self, scene: &exact_scene::Snapshot, node: u32) -> bool {
        #[cfg(all(exact_native, not(exact_core_product)))]
        if self.view.sites.dialogs {
            return scene.inert(node);
        }
        #[cfg(not(exact_core_product))]
        if scene.inert(node) && !scene.navigation_covered(node) {
            let reader = self.session.as_ref().map(|s| s.reader());
            return scene.authored_inert_with(node, |at| {
                let row = reader.as_ref().and_then(|r| r.get(r.resolve(at)?));
                row.is_some_and(|row| self.owns_input(&row))
            });
        }
        scene.inert(node)
    }

    fn judged(&self, id: SlotId, node: u32) -> bool {
        if !self.navigates() {
            return self.scene_inert(&self.view.scene.snapshot(), node);
        }
        if self.view.last.is_some()
            && self
                .session
                .as_ref()
                .is_some_and(|s| self.view.status.offset_only(s.core()))
        {
            return self.published_covers(id, node, true);
        }
        #[cfg(test)]
        if self.tests.seed == Seed::PresentedScroll {
            return self.view.scene.snapshot().inert(node);
        }
        #[cfg(exact_native)]
        if self.view.status.dirty() && (self.view.sites.dialogs || self.view.sites.navigation) {
            // An unpublished node can borrow coverage from its nearest published parent.
            let target = self
                .view
                .numbers
                .held(id)
                .filter(|&n| n == node && self.view.scene.snapshot().item(n).is_some());
            return self
                .with_input_scene_for(target, |scene| {
                    self.scene_inert(scene, self.published_node(scene, id, node))
                })
                .unwrap_or(true);
        }
        // Authored inertness follows the live state. A clean scene already has it.
        let session = self.session.as_ref().expect("a mounted scroller");
        let dirty = self.view.status.dirty();
        if dirty && self.slot_inert(&session.reader(), id) {
            return true;
        }
        let moved = match dirty {
            true => self.moved(),
            false => Moved::default(),
        };
        #[cfg(test)]
        let moved = match self.tests.seed {
            Seed::BlindCoverage => Moved::default(),
            _ => moved,
        };
        if !self.view.status.routed() && moved.is_empty() {
            return self.published_covers(id, node, !dirty);
        }
        #[cfg(test)]
        if self.tests.seed == Seed::RepeatedCoverage {
            self.view.covered.forget();
        }
        let covers = |nodes: &[u64]| {
            let covered = |at| nodes.binary_search(&number(at)).is_ok();
            session.reader().ancestor(id, covered).is_some()
        };
        if let Some(covered) = self.view.covered.read(&moved, covers) {
            return covered;
        }
        // No live scene can be made, so none takes the scroll.
        let Some(nodes) = self.live_coverage() else {
            return true;
        };
        self.view.covered.hold(&moved, &nodes);
        let covered = |at| nodes.contains(&at);
        session.reader().ancestor(id, covered).is_some()
    }

    /// Whether a change may cover an entry or uncover it: the plan has a router, or in a
    /// native catalogue a bar. A product whose links select neither holds none of what
    /// answers.
    fn navigates(&self) -> bool {
        #[cfg(exact_native)]
        if SELECT & exact_core_plan::NATIVE_BAR != 0 && self.view.sites.navigation {
            return true;
        }
        ROUTES && self.plan.router.is_some()
    }

    /// What the published scene covers, with its authored inertness if `authored`.
    fn published_covers(&self, id: SlotId, node: u32, authored: bool) -> bool {
        #[cfg(all(test, not(exact_native)))]
        if matches!(self.tests.seed, Seed::FlatTabs | Seed::RepeatedCoverage) {
            return self.live_coverage().is_none_or(|nodes| {
                self.session
                    .as_ref()
                    .unwrap()
                    .reader()
                    .ancestor(id, |n| nodes.contains(&n))
                    .is_some()
            });
        }
        let scene = &self.view.scene.snapshot();
        let target = self.published_node(scene, id, node);
        match authored {
            true => self.scene_inert(scene, target),
            false => scene.navigation_covered(target),
        }
    }

    /// A node newly mounted while a revision is held is not yet in the
    /// published scene, so its nearest published ancestor stands for it.
    fn published_node(&self, scene: &exact_scene::Snapshot, id: SlotId, node: u32) -> u32 {
        if scene.item(node).is_some() {
            node
        } else if let Some(session) = self.session.as_ref() {
            let reader = session.reader();
            let mut found = node;
            reader.ancestor(id, |at| {
                if let Some(n) = self
                    .view
                    .numbers
                    .held(at)
                    .filter(|&n| scene.item(n).is_some())
                {
                    found = n;
                    return true;
                }
                false
            });
            found
        } else {
            node
        }
    }

    /// The change the pending delta makes to the rows coverage is read from.
    fn moved(&self) -> Moved {
        let session = self.session.as_ref().expect("a booted session");
        let core = session.style_reader();
        let reader = core.reader();
        let whole = || vec![reader.epoch()];
        // A refused revision is published whole: its rows have left the delta.
        let change = match self.view.status.recovering() {
            true => None,
            false => core.pending_change(),
        };
        let (Some(change), Some(last)) = (change, &self.view.last) else {
            return whole();
        };
        let back = |row: &TextNode| row.properties.string(Sp::NavigationBack);
        let outlet = |row: &TextNode| {
            let parent = row.layout.and_then(|l| l.parent);
            let outlet = |id| reader.get(id).is_some_and(|row| back(&row).is_some());
            parent.is_some_and(|p| reader.ancestor(p, outlet).is_some())
        };
        // What a row says: its key, where it has an outlet, and whether it is one itself.
        let says = |row: &TextNode| {
            let key = row
                .properties
                .string(Sp::NavigationKey)
                .and_then(|s| s.with_str(|s| s.parse::<u64>().ok()));
            (key.filter(|_| outlet(row)), back(row).is_some())
        };
        let said = |number: u32| {
            let key = last.keyed.nodes.get(&number).map(|(key, _)| *key);
            (key, last.keyed.backs.contains(&number))
        };
        let held = |id: SlotId| self.view.numbers.held(id).map_or((None, false), said);
        let (mut moved, mut made) = (Vec::new(), Vec::new());
        let mut check = |row: &TextNode, published: (Option<u64>, bool)| {
            let now = says(row);
            if now != published {
                let keyed = now.0.map_or(0, |_| KEYED);
                let back = if now.1 { BACK } else { 0 };
                moved.extend([number(row.id), keyed | back, now.0.unwrap_or(0)]);
                if !change.parents.is_empty() {
                    made.extend(now.0);
                }
            }
        };
        for &id in &change.created {
            if let Some(row) = reader.get(id) {
                check(&row, (None, false));
            }
        }
        for row in &change.updated {
            check(row, held(row.id));
        }
        for id in change.removed {
            if held(id) != (None, false) {
                moved.extend([number(id), REMOVED, 0]);
            }
        }
        // Of two nodes with one key the first in order is the entry's, and an order that
        // changes may exchange them.
        if !change.parents.is_empty() {
            let mut repeated = last.keyed.by_key.values().any(|nodes| nodes.len() > 1)
                || made.iter().any(|key| last.keyed.by_key.contains_key(key));
            if !repeated && made.len() > 1 {
                made.small_sort();
                repeated = made.windows(2).any(|w| w[0] == w[1]);
            }
            if repeated {
                return whole();
            }
        }
        moved
    }

    /// What the live scene covers, read from a projection of every node.
    fn live_coverage(&self) -> Option<BTreeSet<SlotId>> {
        let session = self.session.as_ref()?;
        let core = &session.style_reader();
        let (projection, numbers) = self.view.project::<EDITS>(core).ok()?;
        let tables = projection.tables;
        core.table_work()
            .count(|c| c.pending_projected += tables.items.len() as u64);
        #[cfg(not(exact_native))]
        let nodes = {
            let entries = tables.sides.entries.values().map(|&(e, _)| e);
            #[cfg(test)]
            let entries = entries.map(|mut e| {
                if self.tests.seed == Seed::FlatTabs {
                    e.presented_stack = 0;
                }
                e
            });
            exact_scene::Snapshot::covered_entry_roots(entries)
        };
        #[cfg(exact_native)]
        let nodes = {
            let mut producer =
                Producer::new(self.view.scene.session(), self.view.generation).ok()?;
            producer.walked(tables).ok()?;
            let scene = producer.snapshot();
            let entries = scene.entries().into_iter().map(|(entry, _)| entry.node);
            let whole = scene.rows::<exact_scene::Covered>().values();
            let whole = whole.map(|(row, _)| row.node);
            let nodes = entries.chain(whole).filter(|node| *node != 0);
            nodes.filter(|node| scene.inert(*node)).collect::<Vec<_>>()
        };
        let reader = core.reader();
        let resolve = |node: u32| numbers.resolve(&reader, node);
        Some(nodes.into_iter().filter_map(resolve).collect())
    }
}

struct PendingInput<'a, const SELECT: u32> {
    view: &'a state::PublicationState<SELECT>,
    core: &'a exact_core_plan::paint::Reader<'a>,
    last: &'a publication::Projection,
    scene: &'a exact_scene::Snapshot,
    preserved: Preserved,
    dup_keys: core::cell::OnceCell<bool>,
    #[cfg(exact_native)]
    bars: core::cell::OnceCell<super::tab_bar::BarReads<'a>>,
}

impl<'a, const SELECT: u32> PendingInput<'a, SELECT> {
    fn row_error(&self, row: &TextNode, site: exact_core_plan::Site) -> bool {
        #[cfg(feature = "development")]
        if self.view.sites.has_unsupported_colour(site.declaration) {
            return true;
        }
        #[cfg(exact_native)]
        if row
            .properties
            .string(Sp::Href)
            .is_some_and(|h| !h.with_str(exact_core_plan::href))
        {
            return true;
        }
        site.node_type == NodeType::Head as u8
            || (SELECT & exact_core_plan::PROPERTY_WORDS != 0
                && row.properties.role().is_none()
                && row.properties.string(Sp::RoleTokens).is_some())
    }

    // A missing site, parent or published row needs the same walk as a changed input fact.
    fn preserves(&mut self, item: PendingItem<'_>) -> Option<()> {
        match item {
            PendingItem::Created(row) => self.row(row, true),
            PendingItem::Updated(row) => self.row(row, false),
            PendingItem::Parent(id) => {
                self.independent(id, None)?;
                #[cfg(all(exact_native, exact_invokers))]
                if self.last.dialogs.repeated_ids() {
                    return None;
                }
                let dup = self
                    .dup_keys
                    .get_or_init(|| self.last.keyed.by_key.values().any(|nodes| nodes.len() > 1));
                (!*dup).then_some(())
            }
            PendingItem::Removed(id) => {
                let node = self.independent(id, None)?;
                #[cfg(exact_native)]
                if let Some(nav) = crate::native::with_bar::<SELECT, _>(self.last.nav.as_ref()) {
                    let name = nav.nodes.get(&node)?.props.name.as_deref();
                    if name.is_some_and(|s| nav.watched_names.contains(s))
                        || self
                            .scene
                            .parent(node)
                            .is_some_and(|p| nav.routes.contains_key(&p))
                    {
                        return None;
                    }
                }
                let flags = self.scene.item(node)?.node.flags;
                (!self.last.keyed.holds(node) && flags & flag::AUTHOREDINERT == 0).then_some(())
            }
        }
    }

    fn independent(&self, id: SlotId, _update: Option<&TextNode>) -> Option<u32> {
        let node = self.view.numbers.held(id)?;
        if self.scene.item(node)?.node.kind == Kind::Head as u32 {
            return None;
        }
        #[cfg(exact_native)]
        if const { SELECT & exact_core_plan::NATIVE_BAR != 0 }
            && self.last.nav.as_ref().is_some_and(|nav| {
                let reads =
                    || super::tab_bar::BarReads::new(nav, &self.last.tables.sides, self.scene);
                self.bars.get_or_init(reads).touch(node)
            })
            || (self.view.sites.dialogs
                && (self.last.dialogs.touches_dialog_binding(node, _update)
                    || self.last.dialogs.in_dialog(self.scene, node)))
        {
            return None;
        }
        Some(node)
    }

    fn row(&mut self, row: &TextNode, created: bool) -> Option<()> {
        let sites = &self.view.sites;
        let (kind, site) = sites.site(self.core, row.id)?;
        let p = &row.properties;
        if publication::navigates(row) || self.row_error(row, site) {
            return None;
        }
        #[cfg(exact_native)]
        if sites.dialogs && (row_touches_dialogs(p) || created && p.string(Sp::Id).is_some()) {
            return None;
        }
        let carried = SELECT & exact_core_plan::CARRIED != 0;
        let inert = carried && p.flag(PropId::Inert as u16) == Some(true);
        let parent = row.layout.and_then(|l| l.parent);
        if created {
            // The parent splice checks where the new subtree attaches.
            #[cfg(exact_native)]
            if let Some(nav) = crate::native::with_bar::<SELECT, _>(self.last.nav.as_ref()) {
                if p.string(Sp::NavigationBar).is_some()
                    || p.string(Sp::NavigationScroll).is_some()
                    || p.string(Sp::SemanticTag).is_some_and(|s| s == "header")
                    || p.string(Sp::Id)
                        .is_some_and(|id| id.with_str(|s| nav.watched_names.contains(s)))
                {
                    return None;
                }
            }
            return (!inert && parent.is_some()).then_some(());
        }
        let node = self.independent(row.id, Some(row))?;
        let published = &self.scene.item(node)?.node;
        let hidden = site.hidden;
        let disabled = carried
            && (p.flag(PropId::Disabled as u16) == Some(true)
                || !cfg!(exact_android_canvas) && publication::helpers::read_only_picker(kind, p));
        if self.last.keyed.holds(node)
            || parent.map(|p| self.view.numbers.held(p)) != self.scene.parent(node).map(Some)
        {
            return None;
        }
        if (inert || hidden) != (published.flags & flag::AUTHOREDINERT != 0)
            || disabled != (published.flags & flag::DISABLED != 0)
        {
            // One changed subtree fits in the epoch cache. More changes need the live scene.
            if !matches!(self.preserved, Preserved::All) {
                return None;
            }
            self.preserved = Preserved::Outside(node);
        }
        if site.node_type == NodeType::Control as u8 {
            let (current, _) =
                publication::Sites::<SELECT>::kind(&sites.plan, site, Some(row), sites.hidden_text)
                    .ok()?;
            if current as u32 != published.kind {
                return None;
            }
        }
        #[cfg(exact_native)]
        {
            let published_href = self
                .scene
                .row::<exact_scene::Href>(node)
                .map_or("", |(_, href)| href.as_str());
            let same_href = p.string(Sp::Href).map_or_else(
                || published_href.is_empty(),
                |href| href.with_str(|s| s == published_href),
            );
            let interactive = self
                .core
                .reader_extended(row.id)
                .and_then(|e| e.interactive)
                .unwrap_or(true);
            let effect = self.scene.row::<exact_scene::Effect>(node);
            if !same_href || interactive != effect.is_none_or(|(r, _)| r.interactive != 0) {
                return None;
            }
            if let Some(nav) = crate::native::with_bar::<SELECT, _>(self.last.nav.as_ref()) {
                let mut update =
                    crate::native::Navigation::extract(node, row, site, &sites.plan, None).ok()?;
                let held = &nav.nodes.get(&node)?.props;
                update.props.keep_disabled(held);
                if update.route.is_some() || update.props != *held {
                    return None;
                }
            }
        }
        Some(())
    }
}

#[cfg(exact_native)]
fn row_touches_dialogs(p: &exact_core::scene_delta::Properties) -> bool {
    p.string(Sp::SemanticTag).is_some_and(|s| s == "dialog")
        || p.string(Sp::RoleTokens)
            .is_some_and(|s| s.with_str(exact_core_plan::native_tables::is_alertdialog_role))
        || crate::native::has_dialog_prop(p)
}
