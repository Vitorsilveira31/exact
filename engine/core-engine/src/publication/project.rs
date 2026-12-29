use super::*;

/// An authored placeholder belongs to its enclosing visit. An outlet's
/// generated `empty=` box is a sibling of the visits and already selected.
pub(super) fn pane_matches(
    reader: &exact_core::scene_delta::ReaderProjection,
    slot: SlotId,
    pane: &Entry,
    entries: &exact_scene::Rows<Entry>,
) -> bool {
    let mut parent = reader.get(slot).and_then(|row| row.layout?.parent);
    while let Some(row) = parent.and_then(|id| reader.get(id)) {
        if helpers::has_back_action(&row) {
            break;
        }
        if let Some(key) = row.properties.string(StringProperty::NavigationKey) {
            return key
                .with_str(|s| s.parse().ok())
                .and_then(|id| entries.get(&id))
                .is_some_and(|(owner, _)| {
                    owner.route == pane.route && owner.stack() == pane.stack()
                });
        }
        parent = row.layout.and_then(|l| l.parent);
    }
    true
}

impl<const SELECT: u32> Sites<SELECT> {
    /// The whole projection; with `KEYED`, the index of keyed rows a structural revision
    /// reads is kept beside it.
    pub(crate) fn project<const KEYED: bool>(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        entries: &routing::Entries,
        numbers: &mut NodeNumbers,
    ) -> Result<Projection, String> {
        let reader = core.reader();
        let len = reader.len() as usize;
        let mut tables = Tables {
            items: Vec::with_capacity(len + structure::spare(len)),
            roots: numbers
                .numbers(&reader, self.roots.iter().copied())
                .map_err(fault)?,
            ..Tables::default()
        };
        let mut rows = exact_core::scene_names::PublishedRows::default();
        let mut keyed = Keyed::default();
        let mut stacking = (const { SELECT & exact_core_plan::PAINT_ORDER != 0 } && self.stacking)
            .then(|| crate::stacking::Stacking::with_capacity(reader.len() as usize));
        let mut stacking_inputs = crate::stacking::Retained::new(&self.stacking_written);
        tables.sides.entries.clone_from(&entries.rows);
        #[cfg(exact_native)]
        let mut navigation =
            crate::native::with_bar::<SELECT, _>(self.navigation.then(|| {
                crate::native::Navigation::new(&self.plan, self.drawn_bars, self.modal_back)
            }));
        #[cfg(exact_native)]
        let mut dialogs = crate::native::Dialogs::default();
        for record in numbers.walk(&reader, &self.roots, !entries.rows.is_empty()) {
            let host = record.map_err(fault)?;
            let row_key = host.key.or_else(|| {
                is_split_placeholder(&host.row).then_some(exact_route::PLACEHOLDER_VISIT_BIT)
            });
            if KEYED {
                keyed.walked_with_key(&host, row_key);
            }
            rows.insert(host.row.id, tables.items.len());
            if let Some((outlet, key)) = host.outlet.zip(row_key) {
                if key == exact_route::PLACEHOLDER_VISIT_BIT {
                    for (&visit, (entry, _)) in tables.sides.entries.iter_mut() {
                        if visit & exact_route::PLACEHOLDER_VISIT_BIT != 0
                            && entry.node == 0
                            && pane_matches(&reader, host.row.id, entry, &entries.rows)
                        {
                            (entry.node, entry.outlet) = (host.node, outlet);
                        }
                    }
                } else if let Some((entry, _)) = tables.sides.entries.get_mut(&key) {
                    if entry.node == 0 {
                        (entry.node, entry.outlet) = (host.node, outlet);
                    }
                }
            }
            let site_pair = self.row_site(core, &host)?;
            #[cfg(exact_native)]
            if let Some(tree) = crate::native::with_bar::<SELECT, _>(navigation.as_mut()) {
                tree.node(&host, site_pair, &self.plan)?;
            }
            #[cfg(exact_native)]
            if SELECT & exact_core_plan::PROPERTY_WORDS != 0 && self.dialogs {
                dialogs.apply(host.node, self.dialog_entry(core, &host, site_pair.1)?);
            }
            if SELECT & exact_core_plan::PAINT_ORDER != 0 {
                if let Some(stacking) = &mut stacking {
                    let (kind, site) = site_pair;
                    let inputs = self.stacking_inputs(core, &host.row, kind, site);
                    if crate::stacking::can_change(&self.plan, site) {
                        stacking_inputs.insert(host.row.id, inputs);
                    }
                    stacking.visit(inputs);
                }
            }
            #[cfg(exact_native)]
            if self.snap {
                self.snap_row(core, &reader, &host.row, &mut tables.sides);
            }
            tables
                .items
                .push(self.row_with_site(core, host, site_pair, &mut tables.sides)?);
            core.table_work().count(|c| c.sites_projected += 1);
        }
        if !self.plan.route_splits.is_empty() {
            // At most one entry is a pane, and its visit bit sorts it last.
            if let Some((visit, (mut entry, url))) = tables.sides.entries.pop_last() {
                if visit & exact_route::PLACEHOLDER_VISIT_BIT != 0 {
                    structure::unstack_if_absent(&mut entry);
                }
                tables.sides.entries.insert(visit, (entry, url));
            }
        }
        let mut projection = Projection {
            tables,
            rows,
            keyed,
            stacking_inputs: (!stacking_inputs.is_empty())
                .then(|| alloc::rc::Rc::new(stacking_inputs)),
            #[cfg(exact_native)]
            nav: navigation,
            #[cfg(exact_native)]
            dialogs,
        };
        #[cfg(exact_native)]
        self.publish_controls(&mut projection, core, numbers, entries)?;
        let tables = &mut projection.tables;
        self.apply_back_guards(
            core,
            |n| numbers.id(n),
            #[cfg(exact_native)]
            &tables.sides.invocations,
            &mut tables.sides.entries,
        );
        #[cfg(exact_native)]
        if self.reorder {
            self.publish_scene_wide(core, numbers, None, &mut tables.sides);
        }
        if SELECT & exact_core_plan::PAINT_ORDER != 0 {
            if let Some(stacking) = stacking {
                let compared = stacking
                    .publish::<{ exact_core::style_ir::ITEM_ORDER }, { crate::stacking::FIXED }>(
                        tables,
                    );
                core.table_work().count(|c| c.entries_compared += compared);
            }
        }
        if tables.items.len() != reader.len() as usize {
            return Err("publish every core node in a rooted scene tree".into());
        }
        Ok(projection)
    }
}

impl<const SELECT: u32> Sites<SELECT> {
    pub(crate) fn stacking_inputs(
        &self,
        core: &exact_core_plan::paint::Reader<'_>,
        row: &TextNode,
        kind: Kind,
        site: Site,
    ) -> crate::stacking::Inputs {
        let button = SELECT & exact_core_plan::CARRIED != 0
            && kind == Kind::Button
            && site.node_type == NodeType::Control as u8
            && crate::carried::button_policy(&row.properties);
        #[cfg(not(exact_fixed_boxes))]
        let fixed = Default::default();
        #[cfg(exact_fixed_boxes)]
        let fixed = match self.fixed {
            true => crate::stacking::fixed(&self.plan, row, site),
            false => Default::default(),
        };
        crate::stacking::read(core, row, site, button, fixed)
    }

    pub(super) fn keep_paint_order(
        &self,
        node: u32,
        held: &exact_scene::Sides,
        new: &mut exact_scene::Sides,
    ) {
        if const { SELECT & exact_core_plan::PAINT_ORDER != 0 } && self.stacking {
            let key = u64::from(node);
            if let Some(row) = held.stacking.get(&key) {
                new.stacking.insert(key, row.clone());
            }
        }
    }

    pub(super) fn row_site(
        &self,
        core: &exact_core::CoreSession,
        host: &HostRow,
    ) -> Result<(Kind, Site), String> {
        self.site(core, host.row.id)
            .ok_or_else(|| "missing mounted site".into())
    }
}
