//! Virtual pages map to a bounded set of allocation slots.
use ash::vk;
use std::{
    borrow::Cow,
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
    // Only recycled slots are indexed. Untouched slots start at slots.len() + free.len().
    free: BTreeSet<usize>,
}

#[derive(Default)]
pub(crate) struct Plan {
    pub remove: Vec<vk::SparseMemoryBind>,
    pub add: Vec<vk::SparseMemoryBind>,
    pub clear: Vec<Range<u64>>,
    evicted: Vec<u32>,
    assigned: Vec<(u32, usize)>,
}

fn merged(ranges: &[Range<u32>]) -> Cow<'_, [Range<u32>]> {
    if ranges.windows(2).all(|pair| pair[0].end < pair[1].start) {
        return Cow::Borrowed(ranges);
    }
    let mut ranges = ranges.to_vec();
    ranges.retain(|range| !range.is_empty());
    ranges.sort_unstable_by_key(|range| range.start);
    ranges.dedup_by(|next, prev| {
        if next.start > prev.end {
            return false;
        }
        prev.end = prev.end.max(next.end);
        true
    });
    Cow::Owned(ranges)
}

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
            free: BTreeSet::new(),
        })
    }

    pub fn plan(&self, update: BufferPageUpdate<'_>) -> Result<Option<Plan>, String> {
        let all = 0..self.count;
        let (remove, add) = match update {
            BufferPageUpdate::Replace(ranges) => (std::slice::from_ref(&all), ranges),
            BufferPageUpdate::Delta { remove, add } => (remove, add),
        };
        let valid = |range: &Range<u32>| range.start <= range.end && range.end <= self.count;
        if !remove.iter().chain(add).all(valid) {
            return Err(
                "buffer page range outside allocation; fix: use page indices within the buffer"
                    .into(),
            );
        }
        let add = merged(add);
        let mut plan = Plan::default();
        let mut released = BTreeSet::new();
        let mut keep = add.iter().peekable();
        for range in merged(remove).iter().cloned() {
            // Seek over holes, even for an eviction spanning the entire buffer.
            for (&page, &slot) in self.slots.range(range) {
                while keep.next_if(|range| range.end <= page).is_some() {}
                if keep.peek().is_some_and(|range| range.contains(&page)) {
                    continue;
                }
                plan.evicted.push(page);
                released.insert(slot);
                self.bind(&mut plan.remove, page, None);
            }
        }

        // Merge recycled slots in physical order, then use untouched slots.
        // Planning borrows both indexes so a failed submission changes neither.
        let unused = self.slots.len() + self.free.len();
        let mut free = self
            .free
            .union(&released)
            .copied()
            .chain(unused..self.budget);
        for page in add.iter().cloned().flatten() {
            if self.slots.contains_key(&page) {
                continue;
            }
            let Some(slot) = free.next() else {
                return Err(
                    "buffer page budget exceeded; fix: evict unused pages before adding more"
                        .into(),
                );
            };
            plan.assigned.push((page, slot));
            self.bind(&mut plan.add, page, Some(slot));
            let start = u64::from(page) * self.stride;
            let end = start.saturating_add(self.stride).min(self.size);
            if let Some(run) = plan.clear.last_mut()
                && run.end == start
            {
                run.end = end;
            } else {
                plan.clear.push(start..end);
            }
        }
        Ok((!plan.evicted.is_empty() || !plan.assigned.is_empty()).then_some(plan))
    }

    pub fn commit(&mut self, plan: Plan) {
        for page in plan.evicted {
            self.free.insert(self.slots.remove(&page).unwrap());
        }
        for (page, slot) in plan.assigned {
            self.free.remove(&slot);
            self.slots.insert(page, slot);
        }
    }

    fn bind(&self, binds: &mut Vec<vk::SparseMemoryBind>, page: u32, slot: Option<usize>) {
        let offset = u64::from(page) * self.stride;
        let physical = slot.unwrap_or_default() as u64 * self.stride;
        if let Some(last) = binds.last_mut()
            && last.resource_offset + last.size == offset
            && (slot.is_none() || last.memory_offset + last.size == physical)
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
}
