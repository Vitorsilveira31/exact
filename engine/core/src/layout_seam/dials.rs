//! The boxes that read a colour which follows a dial of the design, and the step that reaches
//! them (LLP 1172.020 E10). A step moves nothing, so it visits no other box and lays out none.
use super::*;
use crate::{scene_delta::Properties, CoreSession, Turn};

/// The declaration mounted at a slot, with the one its row names, and the dials that its paint
/// can read, if any.
pub type DialPaint = Box<dyn Fn(u32, Option<u32>) -> Option<(u32, DialSet)>>;

/// A bit for each of the first seven dials. The later ones share the last bit.
pub type DialSet = u8;

pub fn dial_set(dial: u8) -> DialSet {
    1 << dial.min(7)
}

/// The slots that read each dial, a bit a slot: for a page of slots, a word a [`DialSet`] bit.
#[derive(Default)]
pub(crate) struct Marks(Vec<[u64; 8]>);

impl Marks {
    fn of(&self, slot: u32) -> DialSet {
        let page = self.0.get((slot / u64::BITS) as usize);
        let read = |word: &u64| word >> (slot % u64::BITS) & 1 != 0;
        page.map_or(0, |page| {
            let bits = page.iter().enumerate().filter(|(_, word)| read(word));
            bits.fold(0, |set, (dial, _)| set | 1 << dial)
        })
    }
    fn toggle(&mut self, slot: u32, dials: DialSet) {
        let Some(page) = self.0.get_mut((slot / u64::BITS) as usize) else {
            return;
        };
        for (dial, word) in page.iter_mut().enumerate() {
            *word ^= u64::from(dials >> dial & 1) << (slot % u64::BITS);
        }
    }
}

#[derive(Default)]
pub(crate) struct Readers {
    link: Option<DialPaint>,
    /// The boxes whose paint can read a dial, and those whose text colour follows one.
    paints: Marks,
    inks: Marks,
}

impl LayoutSeam {
    /// Mark the box for the dial that its text colour follows.
    pub(super) fn sync_dial(&mut self, id: SlotId, j: &mut TxnJournal) -> Result<(), CoreFault> {
        if self.modes.dialled.is_empty() {
            return Ok(());
        }
        let reads = self.modes.dialled(self.row(id)?.style.get().ink);
        self.mark_dial(id.slot, false, reads, j)
    }
    fn mark_dial(
        &mut self,
        slot: u32,
        paint: bool,
        reads: DialSet,
        j: &mut TxnJournal,
    ) -> Result<(), CoreFault> {
        let page = (slot / u64::BITS) as usize;
        let Marks(marks) = self.dial_marks(paint);
        if reads != 0 && marks.len() <= page {
            marks.try_reserve(page + 1 - marks.len())?;
            marks.resize(page + 1, [0; 8]);
        }
        let changed = self.dial_marks(paint).of(slot) ^ reads;
        if changed != 0 {
            j.before_dial(slot, paint, changed)?;
            self.toggle_dial(slot, paint, changed);
        }
        Ok(())
    }
    fn dial_marks(&mut self, paint: bool) -> &mut Marks {
        let readers = &mut self.modes.readers;
        match paint {
            true => &mut readers.paints,
            false => &mut readers.inks,
        }
    }
    /// A mark and its undo are the one step.
    pub(crate) fn toggle_dial(&mut self, slot: u32, paint: bool, dials: DialSet) {
        self.dial_marks(paint).toggle(slot, dials);
    }
    pub(super) fn forget_dial(&mut self, id: SlotId, j: &mut TxnJournal) -> Result<(), CoreFault> {
        self.mark_dial(id.slot, false, 0, j)?;
        self.mark_dial(id.slot, true, 0, j)
    }
    fn dial_readers(&mut self, paint: bool, changed: DialSet) -> Vec<SlotId> {
        let mut readers = Vec::new();
        let pages = core::mem::take(&mut self.dial_marks(paint).0);
        for (page, words) in pages.iter().enumerate() {
            let words = words.iter().enumerate();
            let read = words.filter(|(dial, _)| changed >> dial & 1 != 0);
            let mut marked = read.fold(0, |all, (_, word)| all | word);
            while marked != 0 {
                let slot = page as u32 * u64::BITS + marked.trailing_zeros();
                marked &= marked - 1;
                if let Some((generation, _)) = self.rows.rows.get(slot).and_then(Option::as_ref) {
                    readers.push(SlotId {
                        slot,
                        generation: *generation,
                    });
                }
            }
        }
        self.dial_marks(paint).0 = pages;
        readers
    }
}

impl CoreSession {
    /// Link the declarations whose paint can read a dial, including repeated mounts.
    pub fn link_dial_paint(&mut self, paint: Option<DialPaint>) {
        self.layout.modes.readers.link = paint;
    }
}

impl Turn<'_> {
    pub(super) fn dial_paint(
        &mut self,
        id: SlotId,
        declaration: Option<u32>,
    ) -> Result<(), CoreFault> {
        let Some(link) = &self.session.layout.modes.readers.link else {
            return Ok(());
        };
        let reads = link(id.slot, declaration).map_or(0, |(_, dials)| dials);
        self.set_dial_paint(id, reads)
    }
    /// Update a live mount's subscription in the same turn as a design change.
    pub fn set_dial_paint(&mut self, id: SlotId, reads: DialSet) -> Result<(), CoreFault> {
        self.stage(|s| {
            s.layout.row(id)?;
            let journal = &mut s.scratch.journal;
            s.layout.mark_dial(id.slot, true, reads, journal)
        })
    }
    /// Show the design where its dials have the values of `modes`, of which `changed` are new.
    /// `inks` tells the tokens whose text colour that changes. `paints` tells whether the paint
    /// of a declaration changes on a box with these properties, in this mode.
    pub fn set_dials(
        &mut self,
        modes: Modes,
        changed: DialSet,
        inks: impl Fn(u16) -> bool,
        paints: impl Fn(u32, &Properties, u8) -> bool,
    ) -> Result<(), CoreFault> {
        self.stage(|s| {
            let journal = &mut s.scratch.journal;
            let layout = &mut s.layout;
            journal.before_modes(core::mem::replace(&mut layout.modes.modes, modes))?;
            layout.clear_mount_memo();
            for id in layout.dial_readers(false, changed) {
                if inks(layout.row(id)?.style.get().ink) {
                    layout.restyle(id, journal, &mut s.layout_links.driver)?;
                }
            }
            for id in layout.dial_readers(true, changed) {
                let mode = layout.row(id)?.style.get().mode;
                let link = layout.modes.readers.link.as_ref();
                let row = layout.parent(id)?.and_then(|p| s.keyed.get(p)?.row(id));
                let declared = row.and_then(|row| row.declaration());
                let Some((declaration, _)) = link.and_then(|link| link(id.slot, declared)) else {
                    continue;
                };
                // A row that the turn mounts or writes to is published for that.
                let node = s.nodes.get(id);
                if node.is_some_and(|(_, properties)| paints(declaration, properties, mode)) {
                    let row = layout.edit(id, journal)?;
                    row.dial = if row.dial == 1 { 2 } else { 1 };
                }
            }
            Ok(())
        })
    }
}
