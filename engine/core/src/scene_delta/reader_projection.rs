use super::*;

impl ReaderProjection {
    pub(crate) async fn drop_async(self) {
        self.nodes.drop_async().await;
        drop(self.sets);
        self.orders
            .drop_with_async(async |order| order.drop_async().await)
            .await;
        self.extended.drop_async().await;
        self.numbers.drop_async().await;
    }
    #[cfg(debug_assertions)]
    pub(crate) fn reclaims(&self) -> u64 {
        self.nodes.pool.reclaims()
            + self.nodes.values.reclaims()
            + self.sets.as_ref().map_or(0, NodeSets::reclaims)
    }
    pub fn child_order(&self, parent: SlotId) -> ChildOrder {
        self.orders.get(parent.bits()).cloned().unwrap_or_default()
    }
    pub(super) fn is_member(&self, set: Members, slot: u32) -> bool {
        self.sets.as_ref().is_some_and(|s| s.contains(set, slot))
    }
    /// Visit the nodes that [`Properties::navigates`] accepts.
    pub(crate) fn for_each_pane(&self, f: impl FnMut(&TextNode)) {
        self.for_each_in(Members::Pane, f);
    }
    /// Visit the nodes with an `id`.
    pub(crate) fn for_each_named(&self, f: impl FnMut(&TextNode)) {
        self.for_each_in(Members::Named, f);
    }
    fn for_each_in(&self, set: Members, mut f: impl FnMut(&TextNode)) {
        if let Some(sets) = &self.sets {
            sets.for_each(set, |slot| {
                self.nodes.at(slot, |h| f(&self.nodes.read_row(h)));
            });
        }
    }
    pub(crate) fn prior_row<R>(&self, id: SlotId, read: impl FnOnce(&TextNode) -> R) -> Option<R> {
        self.nodes.at(id.slot, |h| {
            let cur = self.nodes.read_row(h);
            (cur.id == id).then(|| read(&cur))
        })?
    }
    pub(crate) fn set_directed(
        &mut self,
        id: SlotId,
        directed: bool,
        #[cfg(debug_assertions)] counts: &mut CoreCounters,
    ) -> Result<(), CoreFault> {
        self.set_member(
            Members::Directed,
            id.slot,
            directed,
            #[cfg(debug_assertions)]
            counts,
        )
    }
    fn set_member(
        &mut self,
        set: Members,
        slot: u32,
        present: bool,
        #[cfg(debug_assertions)] counts: &mut CoreCounters,
    ) -> Result<(), CoreFault> {
        if self.is_member(set, slot) == present {
            return Ok(());
        }
        self.sets
            .get_or_insert_with(Default::default)
            .set(set, slot, present)?;
        #[cfg(debug_assertions)]
        {
            counts.directory_visits += 1;
            counts.pages_prepared += 1;
        }
        Ok(())
    }
    pub fn epoch(&self) -> u64 {
        self.epoch
    }
    pub fn len(&self) -> u32 {
        self.nodes.len()
    }
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }
    pub fn get(&self, id: SlotId) -> Option<TextNode> {
        self.nodes.get(id.slot).filter(|n| n.id == id)
    }
    /// The border paint and scroll bounds a node's record carries, where it has either.
    pub fn extended(&self, id: SlotId) -> Option<Extended> {
        self.extended.get(id.bits()).copied()
    }
    pub(crate) fn set_extended(&mut self, id: SlotId, value: Option<Extended>) {
        match value {
            Some(v) => self.extended.put(id.bits(), v),
            None if self.extended.get(id.bits()).is_some() => self.extended.remove(id.bits()),
            None => {}
        }
    }
    pub fn texts(
        &self,
        root: Option<SlotId>,
        mut include: impl FnMut(SlotId) -> bool,
    ) -> Result<Vec<String>, CoreFault> {
        self.shown_texts(root, |id| include(id).then_some(TextQuery::Text))
    }

    /// Read visible text and field values in display order. Secure fields supply
    /// their replacement string so their contents never leave the reader. Field
    /// controls are leaves of the walk so internal children (such as a `select`'s
    /// `option` rows) do not leak into text queries.
    pub fn shown_texts<'a>(
        &self,
        root: Option<SlotId>,
        mut role: impl FnMut(SlotId) -> Option<TextQuery<'a>>,
    ) -> Result<Vec<String>, CoreFault> {
        let mut texts = Vec::new();
        let mut pending: Vec<_> = root.into_iter().collect();
        while let Some(id) = pending.pop() {
            // The role callback can advance the session while this snapshot stays live.
            let row = self.get(id).ok_or(CoreFault::StaleSlot)?;
            match role(row.id) {
                Some(TextQuery::Text) => texts.push(row.text.try_string()?),
                Some(TextQuery::Field { mask }) => {
                    if let Some(value) = row.properties.string(StringProperty::Value) {
                        let text = match mask.filter(|_| value != "") {
                            Some(mask) => owned_text(mask)?,
                            None => value.try_string()?,
                        };
                        texts.push(text);
                    }
                    continue;
                }
                None => {}
            }
            if let Some(order) = self.orders.get(id.bits()) {
                let start = pending.len();
                order.children(0, order.len(), &mut pending);
                pending[start..].reverse();
            }
        }
        Ok(texts)
    }
    pub fn ancestor(
        &self,
        mut id: SlotId,
        mut accepts: impl FnMut(SlotId) -> bool,
    ) -> Option<SlotId> {
        loop {
            if accepts(id) {
                return Some(id);
            }
            id = self.nodes.at(id.slot, |h| {
                let row = self.nodes.read_row(h);
                (row.id == id).then(|| row.layout?.parent).flatten()
            })??;
        }
    }
    /// Read each mounted node once, in displayed preorder.
    pub fn preorder(
        &self,
        roots: &[SlotId],
    ) -> impl Iterator<Item = Result<(TextNode, Vec<SlotId>), CoreFault>> + '_ {
        self.map_preorder(roots, |row, children| Ok((row, core::mem::take(children))))
    }
    pub(crate) fn map_preorder<'a, T>(
        &'a self,
        roots: &[SlotId],
        mut visit: impl FnMut(TextNode, &mut Vec<SlotId>) -> Result<T, CoreFault> + 'a,
    ) -> impl Iterator<Item = Result<T, CoreFault>> + 'a {
        let mut pending: Vec<_> = roots.iter().rev().copied().collect();
        let mut children = Vec::new();
        core::iter::from_fn(move || {
            let id = pending.pop()?;
            Some((|| {
                let row = self.get(id).ok_or(CoreFault::StaleSlot)?;
                children.clear();
                if let Some(order) = self.orders.get(id.bits()) {
                    children.try_reserve(order.len() as usize)?;
                    order.children(0, order.len(), &mut children);
                    pending.try_reserve(children.len())?;
                    pending.extend(children.iter().rev().copied());
                }
                visit(row, &mut children)
            })())
        })
    }
    pub fn current(&self, slot: u32) -> Option<SlotId> {
        self.nodes.at(slot, |h| self.nodes.read_row(h).id)
    }
    /// The host node number assigned to `id` at mount time.
    pub fn number(&self, id: SlotId) -> Option<u32> {
        if id.generation == 0 {
            return Some(id.slot + 1);
        }
        self.nodes
            .at(id.slot, |h| h.read(|n| (n.id == id).then_some(n.number)))
            .flatten()
    }
    /// Resolve a host node number to its live mounted slot, before or after publication.
    pub fn resolve(&self, number: u32) -> Option<SlotId> {
        self.with_resolved(number, |row| row.id)
    }
    /// Borrow the live row for a host number. While reading, keep snapshots alive
    /// and do not write to the session that owns the borrowed pages.
    pub fn with_resolved<R>(&self, number: u32, read: impl FnOnce(&TextNode) -> R) -> Option<R> {
        let id = if number <= SLOT_LIMIT {
            SlotId {
                slot: number.checked_sub(1)?,
                generation: 0,
            }
        } else {
            *self.numbers.get(number.into())?
        };
        self.nodes.at(id.slot, |h| {
            let row = self.nodes.read_row(h);
            (row.id == id).then(|| read(&row))
        })?
    }
    pub fn node_at(&self, index: u32) -> Option<TextNode> {
        self.nodes.select(index)
    }
    pub(crate) fn set(
        &mut self,
        slot: u32,
        node: Option<TextNode>,
        #[cfg(debug_assertions)] counts: &mut CoreCounters,
    ) -> Result<Option<Handle<TextNode>>, CoreFault> {
        if slot >= SLOT_LIMIT {
            return Err(CoreFault::OutOfBounds);
        }
        let old_number = if self.numbers.is_empty() {
            None
        } else {
            self.nodes.at(slot, |h| h.read(|n| n.number))
        };
        let new_entry = node.as_ref().map(|n| (n.number, n.id));
        let [pane, named] = node.as_ref().map_or([false; 2], |n| {
            [
                n.properties.navigates(),
                n.properties.has_string(StringProperty::Id),
            ]
        });
        for (set, present) in [(Members::Pane, pane), (Members::Named, named)] {
            self.set_member(
                set,
                slot,
                present,
                #[cfg(debug_assertions)]
                counts,
            )?;
        }
        let row = node.map(|n| self.nodes.values.put(n)).transpose()?;
        #[cfg(not(debug_assertions))]
        let counts = ();
        self.nodes.set_handle(slot, row.clone(), counts)?;
        if let Some(old) = old_number.filter(|&n| n > SLOT_LIMIT) {
            if new_entry.map(|(n, _)| n) != Some(old) {
                self.numbers.remove(old.into());
            }
        }
        if let Some((num, id)) = new_entry.filter(|&(n, _)| n > SLOT_LIMIT) {
            if old_number != Some(num) {
                self.numbers.put(num.into(), id);
            }
        }
        Ok(row)
    }
}
