//! The rows that a pending delta updates, projected against the last projection.
use super::*;
use exact_core::SmallSort;

impl<const SELECT: u32> Sites<SELECT> {
    /// The transforms of the nodes that only moved, each with its new offset. A node joins the
    /// updated rows if its transform is more than an offset or another row reads the offset.
    #[cfg(exact_native)]
    pub(crate) fn moves(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        last: &Projection,
        change: &mut exact_core::scene_delta::PendingChange,
    ) -> exact_scene::Sides {
        let mut moves = exact_scene::Sides::default();
        let held = &last.tables.sides;
        let updated = change.updated.len();
        core.table_work()
            .count(|c| c.entries_compared += change.moved.len() as u64);
        for row in change.moved.drain(..) {
            let key = u64::from(row.number);
            let [from, to] = [row.from, row.to].map(|pair| pair.map(f32::from_bits));
            let transform = held.transforms.get(&key).filter(|(t, _)| {
                [t.tx, t.ty] == from
                    && [t.scale, t.scale_y] == [1.; 2]
                    && to != [0.; 2]
                    && to.iter().all(|n| n.is_finite())
                    && !held.gestures.contains_key(&key)
            });
            if let Some((held, _)) = transform {
                let mut next = held.clone();
                [next.tx, next.ty] = to;
                side(&mut moves, next);
            } else {
                change.updated.extend(core.reader().get(row.id));
            }
        }
        if change.updated.len() != updated {
            change.updated.small_sort_by_key(|row| row.id);
        }
        moves
    }

    /// The last projection with only the rows the pending delta updates in place rebuilt.
    #[cfg(exact_native)]
    pub(crate) fn update(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        numbers: &mut NodeNumbers,
        last: &Projection,
        mut updates: Vec<TextNode>,
        entries: &routing::Entries,
    ) -> Result<Projection, String> {
        let mut next = last.clone();
        let tables = &mut next.tables;
        core.table_work()
            .count(|c| c.bytes_copied += last.tables.extent().1);
        let reader = core.reader();
        self.add_parents(core, numbers, last, &mut updates);
        for (at, row) in next.rows.changes(updates).map_err(fault)? {
            let node = numbers.number(&reader, row.id).map_err(fault)?;
            let children = core::mem::take(&mut tables.items[at].children);
            tables.sides.remove(exact_scene::Removal::new(
                node.into(),
                exact_scene::Table::Node as u32,
            ));
            let host = HostRow::update(node, row, children).map_err(fault)?;
            let site = self.row_site(core, &host)?;
            if let Some(nav) = crate::native::with_bar::<SELECT, _>(next.nav.as_mut()) {
                let update =
                    crate::native::Navigation::extract(node, &host.row, site.1, &self.plan, None)?;
                nav.apply(node, update);
            }
            if SELECT & exact_core_plan::PROPERTY_WORDS != 0 && self.dialogs {
                next.dialogs
                    .apply(node, self.dialog_entry(core, &host, site.1)?);
            }
            tables.items[at] = self.row_with_site(core, host, site, &mut tables.sides)?;
            self.keep_paint_order(node, &last.tables.sides, &mut tables.sides);
            core.table_work().count(|c| c.sites_projected += 1);
        }
        self.publish_controls(&mut next, core, numbers, entries)?;
        let tables = &mut next.tables;
        self.publish_scene_wide(core, numbers, Some(&tables.items), &mut tables.sides);
        Ok(next)
    }

    /// The rows the pending delta updates, rebuilt beside the last projection without
    /// changing it: each node's record and side rows that differ, ordered as the comparison
    /// of whole projections orders them. `None` for a row that decides or decided a visit's
    /// node or outlet: an entry's node or outlet, and where the product can edit nodes or
    /// change its route (`navigation`), a row with or held as having a key or back action.
    /// A product that can do neither has no visit a row can decide.
    pub(crate) fn update_in_place(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        numbers: &NodeNumbers,
        last: &Projection,
        updates: &mut Vec<TextNode>,
        navigation: bool,
        #[cfg(exact_native)] (scene, pushed): (&exact_scene::Snapshot, &BTreeSet<u64>),
    ) -> Result<Option<Staged>, String> {
        #[cfg(exact_native)]
        self.add_parents(core, numbers, last, updates);
        #[cfg(exact_native)]
        let Some(nav_updates) = self.stage_bars(core, numbers, last, updates, pushed, scene) else {
            return Ok(None);
        };
        let Some(stacking_updates) =
            self.check_stacking_updates(core, Some(numbers), last, updates)
        else {
            return Ok(None);
        };
        let reader = core.reader();
        let mut staged = Staged {
            #[cfg(exact_native)]
            nav_updates,
            stacking_updates,
            ..Staged::default()
        };
        let mut fresh = exact_scene::Sides::default();
        #[cfg(exact_native)]
        if self.reorder
            && ((updates.iter()).any(|row| self.reads_reorder(core, numbers, last, row, false))
                || !self.keeps_lists(core, numbers, last))
        {
            let site = |id| self.site(core, id);
            crate::reorder::publish_reorder(core, &reader, numbers, site, &mut fresh);
            let held = &last.tables.sides.reorders;
            core.table_work()
                .count(|c| c.entries_compared += held.len() as u64);
            if fresh.reorders != *held {
                return Ok(None);
            }
        }
        // `stage_bars` has refused every visit and every node around one.
        #[cfg(exact_native)]
        let visits_refused = crate::native::with_bar::<SELECT, _>(last.nav.as_ref()).is_some();
        #[cfg(not(exact_native))]
        let visits_refused = false;
        let mut stand_in = Vec::new();
        // Keep the scratch tables within one block even for a whole page of edits.
        let mut keys = [0; 64];
        for batch in updates.chunks(keys.len()) {
            for (key, row) in keys.iter_mut().zip(batch) {
                let at = last
                    .rows
                    .index(row.id)
                    .ok_or(exact_core::CoreFault::StaleSlot)
                    .map_err(fault)?;
                let held = &last.tables.items[at];
                let node = held.node.node;
                // Only an existing mount can keep its number without staging a new one.
                if reader.number(row.id) != Some(node) || numbers.held(row.id) != Some(node) {
                    return Ok(None);
                }
                // A keyed row, a back action or an entry's node is the structural builder's.
                let entries = &last.tables.sides.entries;
                if navigation && (navigates(row) || last.keyed.holds(node))
                    || !visits_refused
                        && entries
                            .values()
                            .any(|(e, _)| e.node == node || e.outlet == node)
                {
                    return Ok(None);
                }
                #[cfg(exact_native)]
                {
                    self.keep_reorder(node, &last.tables.sides, &mut fresh);
                    if self.snap {
                        self.snap_row(core, &reader, row, &mut fresh);
                    }
                }
                // The record reads only whether the node has children; its children stay.
                stand_in.clear();
                stand_in.extend(held.children.first().copied());
                let host = HostRow::update(node, row.clone(), core::mem::take(&mut stand_in))
                    .map_err(fault)?;
                let site = self.row_site(core, &host)?;
                #[cfg(exact_native)]
                let dialog = self
                    .dialogs
                    .then(|| self.dialog_entry(core, &host, site.1))
                    .transpose()?;
                let built = self.row_with_site(core, host, site, &mut fresh)?;
                stand_in = built.children;
                let record = built.node;
                #[cfg(exact_native)]
                if let Some(entry) = dialog {
                    if let Some(menu) = last.dialogs.menu_for(scene, node, &entry) {
                        side(&mut fresh, menu);
                    }
                    if last.dialogs.independent(scene, node, Some(&entry)) {
                        staged.dialog_updates.push((node, entry));
                    } else {
                        let sides = &last.tables.sides;
                        let key = u64::from(node);
                        if !last.dialogs.keeps_dialog(scene, node, &entry)
                            || record.kind != held.node.kind
                            || fresh.texts.get(&key) != sides.texts.get(&key)
                        {
                            return Ok(None);
                        }
                        if let Some((root, title)) = sides.dialogs.get(&key) {
                            insert(&mut fresh, *root, title.clone());
                        }
                        if let Some((part, _)) = sides.dialogparts.get(&key) {
                            side(&mut fresh, *part);
                        }
                        if let Some((command, _)) = sides.invocations.get(&key) {
                            side(&mut fresh, *command);
                        }
                        if let Some((actions, targets)) = sides.access_actions.get(&key) {
                            insert(&mut fresh, *actions, targets.clone());
                        }
                        if let Some((details, items)) = sides.access_details.get(&key) {
                            insert(&mut fresh, *details, items.clone());
                        }
                    }
                }
                core.table_work().count(|c| {
                    c.sites_projected += 1;
                    c.entries_compared += 1;
                });
                if record != held.node {
                    // A changed record is published with its children, as the wire carries it.
                    let children = held.children.clone();
                    core.table_work()
                        .count(|c| c.bytes_copied += 4 * children.len() as u64);
                    let node = record;
                    staged.items.push((at, Item { node, children }));
                }
                *key = u64::from(node);
                #[cfg(test)]
                if self.refuse_after_row {
                    return Err("seeded: refused after the first rebuilt row".into());
                }
            }
            let compared = last.tables.sides.diff_nodes(
                &keys[..batch.len()],
                self.stacking,
                &mut fresh,
                true,
                &mut staged.rows,
                &mut staged.removals,
            );
            core.table_work().count(|c| c.entries_compared += compared);
        }
        #[cfg(exact_native)]
        if self.snap {
            let (items, rows, removals) = (&staged.items, &staged.rows, &staged.removals);
            if !self.keeps_snap(core, numbers, last, items, rows, removals) {
                return Ok(None);
            }
        }
        // The comparison's order: items in preorder, removals by table, then key.
        staged.items.small_sort_by_key(|(at, _)| *at);
        helpers::sort_removals(&mut staged.removals);
        Ok(Some(staged))
    }
}
