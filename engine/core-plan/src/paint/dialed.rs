//! The operations whose colours follow a dial, filled at the values that the session shows.
use super::{Op, OpSlab, PaintRows, Source};
use crate::sites::BindingKey;
use crate::vocab::StyleId;
use alloc::{boxed::Box, vec::Vec};
use exact_core::{layout_seam::DialSet, scene_delta::Properties};
use exact_plan::{BindingKind, NodesId, Plan};

/// The dials' values, and the operations to fill again when one changes.
#[derive(Default)]
pub(super) struct Filled {
    values: Box<[u64]>,
    held: Vec<u32>,
}

impl Filled {
    pub(super) fn hold(&mut self, index: u32, op: &mut Op) {
        if op.fill(&self.values, &|_| true) {
            self.held.push(index);
        }
    }
}

impl Op {
    /// Compute the colours that follow a changed dial. False for an operation without any.
    fn fill(&mut self, values: &[u64], changed: &dyn Fn(u8) -> bool) -> bool {
        let Self::Moded {
            ops,
            dialed: Some(moded),
            ..
        } = self
        else {
            return false;
        };
        for dial in moded.dials.iter().filter(|dial| dial.follows(changed)) {
            let at = usize::from(dial.value);
            // A filled declaration has the shape of the one that it came from.
            if let Some(op) = Self::from(dial.fill(&moded.values[at], values)) {
                ops[at] = op;
            }
        }
        true
    }

    fn follows(&self, mode: u8, changed: &dyn Fn(u8) -> bool) -> bool {
        let Self::Moded {
            by,
            dialed: Some(moded),
            ..
        } = self
        else {
            return false;
        };
        let value = by.get(usize::from(mode));
        let mut dials = moded.dials.iter();
        dials.any(|dial| Some(&dial.value) == value && dial.follows(changed))
    }
}

impl OpSlab {
    fn get_mut(&mut self, index: u32) -> Option<&mut Op> {
        let (chunk, slot) = Self::loc(index);
        self.chunks.get_mut()?[chunk].get_mut()?[slot].get_mut()
    }

    fn refill(&mut self, values: &[u64]) {
        if *self.dials.get_mut().values == *values {
            return;
        }
        let Filled { values: old, held } = self.dials.take();
        let changed = |dial: u8| old.get(usize::from(dial)) != values.get(usize::from(dial));
        for &index in &held {
            if let Some(op) = self.get_mut(index) {
                op.fill(values, &changed);
            }
        }
        *self.dials.get_mut() = Filled {
            values: values.into(),
            held,
        };
    }
}

impl PaintRows {
    /// Fill each operation at the values that the session now shows.
    pub(crate) fn refill(&mut self, values: &[u64]) {
        self.ops.refill(values);
        self.dynamic_ops.refill(values);
        #[cfg(not(exact_core_product))]
        if let Some(filters) = self.filters.get_mut() {
            filters.ops.refill(values);
        }
    }

    /// Whether the paint of a mounted declaration, with these choices in this mode, reads a
    /// changed dial.
    pub(crate) fn follows(
        &self,
        p: &Plan,
        declaration: u32,
        properties: &Properties,
        mode: u8,
        changed: &dyn Fn(u8) -> bool,
    ) -> bool {
        let tag = self.ensure(p, declaration);
        let cache = self.cache.borrow();
        let sources = cache.slice(tag).unwrap_or_default();
        sources.iter().any(|&source| {
            let op = match source {
                Source::Fixed(at) => self.ops.get(at),
                Source::Choice(field, at) => {
                    let mut ops = cache.choices[at as usize].ops.clone();
                    let choice = properties.style_choice(field);
                    let op = choice.and_then(|choice| ops.nth(choice as usize));
                    op.and_then(|at| self.ops.get(at))
                }
                #[cfg(not(exact_core_product))]
                Source::Dynamic(field) if field == StyleId::Filter as u16 => {
                    let choice = properties.style_choice(field);
                    let filters = self.filters.get();
                    choice.and_then(|at| filters?.ops.get(at))
                }
                Source::Dynamic(field) if field == StyleId::Rotate as u16 => None,
                Source::Dynamic(field) => {
                    let choice = properties.style_choice(field);
                    choice.and_then(|at| self.dynamic_ops.get(at))
                }
                Source::Inline(..) => None,
            };
            op.is_some_and(|op| op.follows(mode, changed))
        })
    }
}

/// The dials of the `names` that some value of the node's paint can hold. An open value can
/// hold each.
pub(crate) fn may_follow(p: &Plan, id: NodesId, names: &[(&str, DialSet)]) -> DialSet {
    let node = p.node(id);
    let look = crate::pressed_look(p, id);
    let look = look.iter().flat_map(|look| look.bindings.iter());
    let mut dials = 0;
    for id in node.bindings.iter().chain(look) {
        let b = p.binding(id);
        let colour = b.kind == BindingKind::Style
            && (b.style_id())
                .and_then(|id| super::field(id.name()))
                .is_some_and(crate::dials::has_colour)
            || b.is_style(StyleId::PlaceholderColor);
        let mut add = |held: &dyn Fn(&str) -> bool| {
            let held = names.iter().filter(|(name, _)| held(name));
            dials = held.fold(dials, |set, (_, dials)| set | dials);
        };
        if colour && !crate::closed_string_words(p, &b, |text| add(&|name| text.contains(name))) {
            add(&|_| true);
        }
    }
    dials
}
