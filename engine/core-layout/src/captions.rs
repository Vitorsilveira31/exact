//! A native button measures its captions itself: which button owns a caption, what its label
//! says, and the box a caption gets when it leaves its button.
use super::*;

impl CoreLayoutDriver {
    /// Find the native button or pop-up whose size depends on this caption.
    pub(super) fn owning_button_slot(&self, mut slot: SlotId) -> Option<SlotId> {
        loop {
            let meta = self.nodes.find(&slot_key(slot))?;
            if !meta.is_caption {
                return meta.owns_caption().then_some(slot);
            }
            slot = meta.parent?;
        }
    }

    /// Record a native button owner whose caption text or style changed (`LLP 1258.003` D1).
    pub(super) fn mark_button_dirty(&mut self, slot: SlotId) {
        if !self.native_button_sizing {
            return;
        }
        let Some(button) = self.owning_button_slot(slot) else {
            return;
        };
        if self.dirty_buttons.insert(button) && self.txn_active {
            self.undo.push(DriverUndo::DirtyButton(button, false));
        }
    }

    pub(super) fn collect_button_caption<'a>(
        &'a self,
        owner: &NodeMeta,
        label: &mut String,
        first_caption_font: &mut Option<exact_core::layout_seam::FontSize>,
        symbol: &mut Option<SlotId>,
        custom_caption: &mut bool,
    ) -> Option<&'a ComputedStyle> {
        let mut first = None;
        for &child in owner.captions.as_ref()?.iter() {
            let Some(meta) = self.nodes.find(&slot_key(child)) else {
                continue;
            };
            if meta.style.display == exact_core::style_ir::Display::None {
                continue;
            }
            #[cfg(exact_button_metrics)]
            if leaf::has_custom_caption_style(&meta.style) {
                *custom_caption = true;
            }
            if matches!(meta.kind, LayoutKind::Text | LayoutKind::AbsentText) {
                #[cfg(exact_host_appkit)]
                {
                    use exact_core::style_ir::StylePropId as P;
                    *custom_caption |= meta.style.text.font()
                        || [P::FONT_SIZE, P::FONT_FAMILY, P::WEIGHT, P::FONT_STYLE]
                            .iter()
                            .any(|&p| meta.style.written(p));
                }
                let text = meta.text.trim();
                let listed = self.looks_for_titles() && self.reservations.contains_key(&child);
                if first_caption_font.is_none() && (listed || !text.is_empty()) {
                    *first_caption_font = Some(font_size(meta.kind, &meta.style));
                }
                if !text.is_empty() {
                    first.get_or_insert(&*meta.style);
                    if !label.is_empty() {
                        label.push(' ');
                    }
                    label.push_str(text);
                }
            }
            if meta.kind == LayoutKind::Image && symbol.is_none() {
                #[cfg(exact_button_metrics)]
                if !label.is_empty() {
                    *custom_caption = true;
                }
                *symbol = Some(child);
            }
            let nested = self.collect_button_caption(
                meta,
                label,
                first_caption_font,
                symbol,
                custom_caption,
            );
            first = first.or(nested);
        }
        first
    }

    pub(super) fn captions_mut(&mut self, holder: SlotId) -> Result<&mut Vec<SlotId>, CoreFault> {
        self.save_meta(holder);
        let parent = self
            .nodes
            .find_mut(&slot_key(holder))
            .ok_or(CoreFault::StaleSlot)?;
        Ok(Rc::make_mut(
            parent.captions.get_or_insert_with(Default::default),
        ))
    }

    /// A caption that leaves its button becomes a box of the solvers: a root in a
    /// viewport of its own, or a child of `parent`. Its own captions follow it unless
    /// it is itself a native button. Metadata has no box under any parent: it stays a
    /// caption, and so does what it holds.
    pub(super) fn uncaption(
        &mut self,
        slot: SlotId,
        parent: Option<NodeKey>,
    ) -> Result<(), CoreFault> {
        let Some(meta) = self
            .nodes
            .get(&slot_key(slot))
            .filter(|meta| meta.is_caption && meta.kind != LayoutKind::Metadata)
        else {
            return Ok(());
        };
        let (kind, style, text) = (meta.kind, meta.style.clone(), meta.text.clone());
        let space = meta.root_space().unwrap_or_default();
        let markdown = meta.markdown;
        self.save_meta(slot);
        let (key, viewport, shared) =
            self.new_box(slot, kind, &style, &text, markdown, parent, space)?;
        self.key_to_slot.insert(key, slot);
        if self.txn_active {
            self.undo.push(DriverUndo::Keyed(key));
        }
        let is_leaf = self.uses_measured_leaf(kind, &style);
        let meta = self.nodes.find_mut(&slot_key(slot)).unwrap();
        (meta.key, meta.is_caption, meta.style) = (Some(key), false, shared);
        if is_leaf {
            self.releafed.push(slot);
        }
        if parent.is_none() {
            meta.parent = None;
        }
        if viewport.is_some() {
            meta.root_mut().viewport = viewport;
            if !self.roots.contains(&slot) {
                self.top_layer.extend(parent.map(|_| slot));
                self.roots.push(slot);
                if self.txn_active {
                    self.undo.push(DriverUndo::RootAdded(slot));
                }
            }
        }
        let owner = meta.parent;
        if !captions_children(kind) && !matches!(kind, LayoutKind::Text | LayoutKind::AbsentText) {
            if let Some(children) = meta.captions.take() {
                for &caption in children.iter() {
                    self.uncaption(caption, Some(key))?;
                }
            }
        }
        self.table_on_mount(slot, owner, kind);
        Ok(())
    }

    pub(super) fn set_button_entry(&mut self, key: NodeKey, entry: Option<(bool, Solver)>) {
        let Some(map) = &self.buttons else { return };
        if entry.is_none() && map.borrow().is_empty() {
            return;
        }
        let old = {
            let mut m = map.borrow_mut();
            match entry {
                Some(v) => m.insert(key, v),
                None => m.remove(&key),
            }
        };
        if old != entry && self.txn_active {
            self.undo.push(DriverUndo::ButtonChanged { key, old });
        }
    }

    /// A button box's rule, read from the box its solver places it in: its parent, or
    /// a root's viewport, a block.
    pub(super) fn update_button_registration(
        &mut self,
        key: NodeKey,
        kind: LayoutKind,
        box_style: &BoxStyle,
    ) {
        if self.buttons.is_none() {
            return;
        }
        if kind == LayoutKind::ButtonBox {
            let tree = self.job.tree();
            let parent_disp = tree.parent(key).map(|pk| tree.style(pk).display);
            let fits = exact_layout_block::button_fits(box_style, parent_disp);
            let inner = match box_style.display {
                Display::Flex => Solver::Flex,
                Display::Grid => Solver::Grid,
                _ => Solver::Block,
            };
            self.set_button_entry(key, Some((fits, inner)));
        } else {
            self.set_button_entry(key, None);
        }
    }

    /// Give a box its solver's style. A button box in it is sized by a rule that the
    /// box's display selects.
    pub(super) fn set_solver_style(&mut self, key: NodeKey, style: Rc<BoxStyle>) {
        // Authored style changes leave the native clip allocation in place.
        #[cfg(target_os = "macos")]
        let style = {
            let old = self.job.tree().style(key);
            let mut style = style;
            if old.has_gutter() && style.is_scroll_container() {
                Rc::make_mut(&mut style).scrollbar_gutter = old.scrollbar_gutter;
            }
            style
        };
        let redisplayed = self.job.tree().style(key).display != style.display;
        self.job.txn_set_shared_style(key, style);
        let held = self.buttons.as_ref();
        if !redisplayed || held.is_none_or(|buttons| buttons.borrow().is_empty()) {
            return;
        }
        for idx in 0..self.job.tree().children(key).len() {
            let child = self.job.tree().children(key)[idx];
            let slot = self.key_to_slot.find(&child);
            let button = slot.and_then(|slot| self.nodes.find(&slot_key(*slot)));
            if button.is_some_and(|meta| meta.kind == LayoutKind::ButtonBox) {
                let style = self.job.tree().style(child).clone();
                self.update_button_registration(child, LayoutKind::ButtonBox, &style);
                self.job.mark_dirty(child);
            }
        }
    }
}
