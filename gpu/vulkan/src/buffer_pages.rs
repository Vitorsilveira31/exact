//! Virtual pages map to a bounded set of allocation slots.
use ash::vk;
use std::{
    collections::{BTreeMap, BTreeSet},
    ops::Range,
};

/// Half-open ranges of page indices. Overlapping ranges are idempotent.
/// A page listed for both removal and addition keeps its data.
#[derive(Clone, Copy, Debug)]
pub enum BufferPageUpdate<'a> {
    Replace(&'a [Range<u32>]),
    Delta {
        remove: &'a [Range<u32>],
        add: &'a [Range<u32>],
    },
}

pub(crate) struct Pages {
    pub stride: u64,
    pub word: u32,
    size: u64,
    count: u32,
    budget: usize,
    slots: BTreeMap<u32, usize>,
}

type Plan = Option<(Pages, Vec<Range<u64>>)>;

impl Pages {
    pub fn new(size: u64, stride: u64, budget: usize, word: u32) -> Option<Self> {
        if stride == 0 || !stride.is_multiple_of(4) || budget == 0 {
            return None;
        }
        let count = u32::try_from(size.div_ceil(stride)).ok()?;
        (budget < count as usize).then_some(Self {
            size,
            stride,
            word,
            count,
            budget,
            slots: BTreeMap::new(),
        })
    }

    pub fn plan(&self, update: BufferPageUpdate<'_>) -> Result<Plan, String> {
        let (remove, add) = match update {
            BufferPageUpdate::Replace(ranges) => (None, ranges),
            BufferPageUpdate::Delta { remove, add } => (Some(remove), add),
        };
        let valid = |range: &Range<u32>| range.start <= range.end && range.end <= self.count;
        if !remove.unwrap_or_default().iter().chain(add).all(valid) {
            return Err(
                "buffer page range outside allocation; fix: use page indices within the buffer"
                    .into(),
            );
        }
        if matches!(remove, Some([])) && add.is_empty() {
            return Ok(None);
        }
        let mut slots = if let Some(ranges) = remove {
            let mut slots = self.slots.clone();
            for range in ranges {
                // Visit mapped pages only, even when evicting a huge empty interval.
                slots.extract_if(range.clone(), |_, _| true).for_each(drop);
            }
            slots
        } else {
            BTreeMap::new()
        };
        for page in add.iter().cloned().flatten() {
            slots.insert(page, self.slots.get(&page).copied().unwrap_or(usize::MAX));
            if slots.len() > self.budget {
                return Err(
                    "buffer page budget exceeded; fix: evict unused pages before adding more"
                        .into(),
                );
            }
        }
        if slots == self.slots {
            return Ok(None);
        }
        let used = slots.values().copied().collect::<BTreeSet<_>>();
        let mut free = (0..self.budget).filter(|i| !used.contains(i));
        let mut clear: Vec<Range<u64>> = Vec::new();
        for (&page, slot) in &mut slots {
            if *slot != usize::MAX {
                continue;
            }
            *slot = free.next().expect("budget checked");
            let start = u64::from(page) * self.stride;
            let end = start.saturating_add(self.stride).min(self.size);
            if let Some(run) = clear.last_mut()
                && run.end == start
            {
                run.end = end;
            } else {
                clear.push(start..end);
            }
        }
        Ok(Some((Self { slots, ..*self }, clear)))
    }

    pub fn binds_except(&self, other: &Self) -> Vec<vk::SparseMemoryBind> {
        let mut binds: Vec<vk::SparseMemoryBind> = Vec::new();
        for (&page, &slot) in &self.slots {
            if other.slots.contains_key(&page) {
                continue;
            }
            let offset = u64::from(page) * self.stride;
            let physical = slot as u64 * self.stride;
            if let Some(last) = binds.last_mut()
                && last.resource_offset + last.size == offset
                && last.memory_offset + last.size == physical
            {
                last.size += self.stride;
            } else {
                binds.push(
                    vk::SparseMemoryBind::default()
                        .resource_offset(offset)
                        .memory_offset(physical)
                        .size(self.stride),
                );
            }
        }
        binds
    }
}
