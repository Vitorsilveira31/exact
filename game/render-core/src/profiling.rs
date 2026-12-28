//! Held diagnostics use the executor's ordinary pass timestamps. A split
//! preserves draw order and loads the attachments stored by the previous run.
use crate::{frame::Writer, Renderer};
use exact_gpu_device::{ColorLoad, Command, DepthLoad, SampleCount, Store};

/// One contiguous run of a selected producer in the original schedule.
pub struct ProducerRange {
    pub pass: u32,
    /// First binding run in the pass, independent of the selection.
    pub range: usize,
    pub producer_id: usize,
    pub name: &'static str,
    /// Device pass id. Equal to the schedule id for a sole producer, absent
    /// when the device or attachment cannot be timed separately.
    pub sample: Option<u32>,
    /// Actual attachment samples after schedule and depth selection.
    pub samples: SampleCount,
    pub unsupported: Option<&'static str>,
}

pub(crate) struct Profile {
    selected: Vec<Option<&'static str>>,
    supported: bool,
    transient: bool,
    next: u32,
    ranges: Vec<ProducerRange>,
}

impl Renderer {
    /// Select diagnostic runs. An empty selection restores ordinary batching.
    pub fn profile_producers(&mut self, names: &[String], supported: bool) -> Result<(), String> {
        if names.is_empty() {
            self.profile = None;
            return Ok(());
        }
        let mut selected = vec![None; self.slots.len()];
        for name in names {
            let mut found = false;
            for (i, slot) in self.slots.iter().enumerate() {
                if slot.registered.name == name {
                    selected[i] = Some(slot.registered.name);
                    found = true;
                }
            }
            if !found {
                return Err(format!(
                    "unknown GPU producer {name:?}; fix: use a registered producer name"
                ));
            }
        }
        self.profile = Some(Box::new(Profile {
            selected,
            supported,
            transient: self.gpu.transient,
            next: 0,
            ranges: vec![],
        }));
        Ok(())
    }

    pub fn take_producer_ranges(&mut self) -> Vec<ProducerRange> {
        self.profile
            .as_mut()
            .map_or_else(Vec::new, |p| std::mem::take(&mut p.ranges))
    }
}

impl Profile {
    pub(crate) fn begin_frame(&mut self, passes: usize) {
        self.ranges.clear();
        // Preserve all schedule ids, even for passes after a split.
        self.next = passes as u32;
    }

    pub(crate) fn finish_pass(
        &mut self,
        w: &mut Writer,
        begin: usize,
        pass: u32,
        samples: SampleCount,
        tiled: bool,
        integer_grid: bool,
    ) {
        let starts = w.starts.as_mut().unwrap();
        // A clipped batch may have bound state without drawing. Coalesce
        // adjacent unselected producers and adjacent runs of the same producer.
        let mut end = w.commands.len();
        let mut runs = Vec::new();
        for (range, (at, id)) in starts.drain(..).enumerate().rev() {
            if w.commands[at..end]
                .iter()
                .any(|c| matches!(c, Command::Draw(..) | Command::DrawIndexed(..)))
            {
                let producer = self
                    .selected
                    .get(id)
                    .copied()
                    .flatten()
                    .map(|name| (id, name));
                match runs.last_mut() {
                    Some((start, first, prev)) if *prev == producer => {
                        *start = at;
                        *first = range;
                    }
                    _ => runs.push((at, range, producer)),
                }
            }
            end = at;
        }
        if runs.iter().all(|(_, _, p)| p.is_none()) {
            return;
        }
        runs.reverse();
        let unsupported = if !self.supported {
            Some("timestamp_queries")
        } else if tiled {
            Some("tiled_pass")
        } else if integer_grid {
            Some("integer_grid")
        } else if runs.len() > 1 && samples != SampleCount::One && self.transient {
            Some("transient_msaa")
        } else {
            None
        };
        let split = unsupported.is_none() && runs.len() > 1;
        for (i, &(_, range, producer)) in runs.iter().enumerate() {
            if let Some((producer_id, name)) = producer {
                let sample = if split { self.next + i as u32 } else { pass };
                self.ranges.push(ProducerRange {
                    pass,
                    range,
                    producer_id,
                    name,
                    sample: unsupported.is_none().then_some(sample),
                    samples,
                    unsupported,
                });
            }
        }
        if split {
            self.split(w, begin, runs.iter().skip(1).map(|r| r.0));
        }
    }

    fn split(&mut self, w: &mut Writer, begin: usize, cuts: impl Iterator<Item = usize>) {
        let end = w.commands.len();
        let mut body = w.commands.split_off(begin).into_iter();
        let Some(Command::BeginRenderPass(original)) = body.next() else {
            unreachable!()
        };
        let mut from = begin + 1;
        for to in cuts.chain([end]) {
            let mut desc = original.clone();
            desc.pass = self.next;
            self.next += 1;
            if from != begin + 1 {
                w.push(Command::EndRenderPass);
                for color in &mut desc.colors {
                    color.load = ColorLoad::Load;
                }
                if let Some(depth) = &mut desc.depth {
                    depth.load = DepthLoad::Load;
                }
            }
            // Keep every sample across cuts. Only the last run resolves
            // colour and applies the original discard operations.
            if to != end {
                for color in &mut desc.colors {
                    color.resolve = None;
                    color.store = Store::Store;
                }
                if let Some(depth) = &mut desc.depth {
                    depth.store = Store::Store;
                }
            }
            w.push(Command::BeginRenderPass(desc));
            w.commands.extend(body.by_ref().take(to - from));
            from = to;
        }
    }
}
