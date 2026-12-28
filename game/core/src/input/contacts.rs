//! A logical slot belongs to one player in one view. Device identities never enter a tick.
use super::{ContactAnchor, Data, DecodeError, Player, Reader, Writer};

#[cfg(exact_game_two_contacts)]
use super::{Pointer, PointerPhase};

#[cfg(all(exact_game_multi_touch, not(exact_game_two_contacts)))]
compile_error!("pass --cfg=exact_game_two_contacts with --cfg=exact_game_multi_touch");

/// One of a player's concurrent contacts in one view. A contact keeps its slot from
/// its `Down` to its `Up` or `Cancel`, and a later contact can then take the slot.
///
/// A world has two slots, or sixteen where the app or page opted it in to multi-touch:
/// Android delivers no more pointers in one event (`MAX_POINTERS`).
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Data)]
pub enum ContactSlot {
    #[data(tag = 0)]
    First,
    #[data(tag = 1)]
    Second,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 2)]
    Third,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 3)]
    Fourth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 4)]
    Fifth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 5)]
    Sixth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 6)]
    Seventh,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 7)]
    Eighth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 8)]
    Ninth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 9)]
    Tenth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 10)]
    Eleventh,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 11)]
    Twelfth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 12)]
    Thirteenth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 13)]
    Fourteenth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 14)]
    Fifteenth,
    #[cfg(exact_game_multi_touch)]
    #[data(tag = 15)]
    Sixteenth,
}

impl ContactSlot {
    /// Every slot of this build, in order.
    pub const ALL: &'static [Self] = &[
        Self::First,
        Self::Second,
        #[cfg(exact_game_multi_touch)]
        Self::Third,
        #[cfg(exact_game_multi_touch)]
        Self::Fourth,
        #[cfg(exact_game_multi_touch)]
        Self::Fifth,
        #[cfg(exact_game_multi_touch)]
        Self::Sixth,
        #[cfg(exact_game_multi_touch)]
        Self::Seventh,
        #[cfg(exact_game_multi_touch)]
        Self::Eighth,
        #[cfg(exact_game_multi_touch)]
        Self::Ninth,
        #[cfg(exact_game_multi_touch)]
        Self::Tenth,
        #[cfg(exact_game_multi_touch)]
        Self::Eleventh,
        #[cfg(exact_game_multi_touch)]
        Self::Twelfth,
        #[cfg(exact_game_multi_touch)]
        Self::Thirteenth,
        #[cfg(exact_game_multi_touch)]
        Self::Fourteenth,
        #[cfg(exact_game_multi_touch)]
        Self::Fifteenth,
        #[cfg(exact_game_multi_touch)]
        Self::Sixteenth,
    ];

    /// The slot's place in [`Self::ALL`], for a game that keeps a row for each contact.
    pub fn index(self) -> usize {
        self as usize
    }
}

/// Legacy anchors retain their original encoding. Slotted contacts follow them
/// only in saves of games with an active logical contact.
#[derive(Clone, Debug, Default, PartialEq)]
pub(crate) struct Anchors {
    pub(crate) primary: Vec<ContactAnchor>,
    #[cfg(exact_game_two_contacts)]
    pub(crate) slots: Vec<HeldContact>,
}

#[cfg(exact_game_two_contacts)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Data)]
pub(crate) struct HeldContact {
    pub(super) player: Player,
    pub(super) slot: ContactSlot,
    pub(super) pointer: Pointer,
    pub(super) anchor: [i32; 2],
    owned: bool,
}

#[cfg(exact_game_two_contacts)]
impl HeldContact {
    fn key(&self) -> (Player, u32, ContactSlot) {
        (self.player, self.pointer.view, self.slot)
    }
}

impl Anchors {
    pub(super) fn read(reader: &mut Reader<'_>) -> Result<Self, DecodeError> {
        let primary = if reader.is_empty() {
            Vec::new()
        } else {
            Vec::decode(reader)?
        };
        #[cfg(exact_game_two_contacts)]
        let slots = {
            let slots: Vec<HeldContact> = if reader.is_empty() {
                Vec::new()
            } else {
                Vec::decode(reader)?
            };
            if slots.windows(2).any(|pair| pair[0].key() >= pair[1].key())
                || slots.iter().any(|held| {
                    !matches!(held.pointer.phase, PointerPhase::Down | PointerPhase::Move)
                })
            {
                return Err(DecodeError::Invalid {
                    at: 0,
                    what: "held contact slots must be unique, ordered and down",
                });
            }
            slots
        };
        Ok(Self {
            primary,
            #[cfg(exact_game_two_contacts)]
            slots,
        })
    }

    pub(super) fn is_empty(&self) -> bool {
        #[cfg(exact_game_two_contacts)]
        if !self.slots.is_empty() {
            return false;
        }
        self.primary.is_empty()
    }

    pub(super) fn write(&self, writer: &mut Writer) {
        if !self.is_empty() {
            self.primary.encode(writer);
            #[cfg(exact_game_two_contacts)]
            if !self.slots.is_empty() {
                self.slots.encode(writer);
            }
        }
    }

    #[cfg(not(exact_game_two_contacts))]
    pub(super) fn slot_anchor(&self, _: Player, _: u32, _: ContactSlot) -> Option<[i32; 2]> {
        None
    }

    #[cfg(exact_game_two_contacts)]
    pub(super) fn slot_anchor(
        &self,
        player: Player,
        view: u32,
        slot: ContactSlot,
    ) -> Option<[i32; 2]> {
        let index = self
            .slots
            .binary_search_by_key(&(player, view, slot), HeldContact::key)
            .ok()?;
        Some(self.slots[index].anchor)
    }

    /// A move or lift can only belong to its own down. A contact begun while
    /// input was folded stays suppressed until that particular contact ends.
    #[cfg(exact_game_two_contacts)]
    pub(super) fn admit(
        &mut self,
        player: Player,
        slot: ContactSlot,
        pointer: Pointer,
        owned: bool,
    ) -> bool {
        let entry = self
            .slots
            .binary_search_by_key(&(player, pointer.view, slot), HeldContact::key);
        match (entry, pointer.phase) {
            (Err(index), PointerPhase::Down) => {
                self.slots.insert(
                    index,
                    HeldContact {
                        player,
                        slot,
                        pointer,
                        anchor: pointer.position,
                        owned,
                    },
                );
                owned
            }
            (Ok(index), PointerPhase::Move) => {
                self.slots[index].pointer = pointer;
                self.slots[index].owned
            }
            (Ok(index), PointerPhase::Up | PointerPhase::Cancel) => self.slots.remove(index).owned,
            _ => false,
        }
    }
}
