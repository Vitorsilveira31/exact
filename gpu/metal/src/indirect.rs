//! Slice-bounded `Command::DrawIndexedIndirect` clamping pass and scratch buffer pool
//! (LLP 1187 D2, LLP 1236 O1).
use super::*;

pub(super) const INDIRECT_ARGS_BYTES: usize = 20;
const SCRATCH_GRANULARITY: usize = 4096;
const POOL_SLOTS: usize = 3;

const CLAMP_METALLIB: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/clamp_indirect.metallib"));
const CLAMP_FUNCTION: &str = "exact_clamp_indexed_indirect";

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct ClampParams {
    src_offset: u64,
    dst_index: u32,
    max_indices: u32,
}

/// Prepared indirect argument buffer slice for one render pass.
pub(super) struct PassIndirect<'a> {
    pub buffer: &'a ProtocolObject<dyn MTLBuffer>,
    pub base_offset: usize,
    pub count: usize,
}

/// Lazy indirect pipelines and scratch retired by submission.
#[derive(Default)]
pub(super) struct IndirectClamp {
    mask: Option<Obj<dyn MTLComputePipelineState>>,
    encode: Option<Obj<dyn MTLComputePipelineState>>,
    pipeline: Option<Obj<dyn MTLComputePipelineState>>,
    free: Vec<Obj<dyn MTLBuffer>>,
    lists: Vec<(bool, Obj<dyn MTLIndirectCommandBuffer>)>,
}

impl IndirectClamp {
    pub fn pipeline(
        &mut self,
        raw: &ProtocolObject<dyn MTLDevice>,
        count: &mut MetalCounters,
    ) -> Result<&Obj<dyn MTLComputePipelineState>, String> {
        if self.pipeline.is_none() {
            let state = ffi::load_clamp_pipeline(raw, CLAMP_METALLIB, CLAMP_FUNCTION)?;
            count.libraries_loaded(1);
            count.pipelines_created(1);
            self.pipeline = Some(state);
        }
        Ok(self.pipeline.as_ref().unwrap())
    }

    pub fn acquire(
        &mut self,
        raw: &ProtocolObject<dyn MTLDevice>,
        min_bytes: usize,
        count: &mut MetalCounters,
    ) -> Result<Obj<dyn MTLBuffer>, String> {
        let needed = min_bytes
            .max(SCRATCH_GRANULARITY)
            .next_multiple_of(SCRATCH_GRANULARITY);
        if let Some(pos) = self.free.iter().position(|b| b.length() >= needed) {
            return Ok(self.free.swap_remove(pos));
        }
        let buf = ffi::private_buffer(raw, needed)?;
        count.allocations(1);
        Ok(buf)
    }

    fn reserve(
        &mut self,
        raw: &ProtocolObject<dyn MTLDevice>,
        transfers: &mut Transfers,
        bytes: usize,
        count: &mut MetalCounters,
    ) -> Result<(usize, usize), String> {
        // Acquire or reuse a scratch buffer in this submission.
        if let Some(last) = transfers.indirect_scratch.last()
            && let Some(end) = transfers.indirect_cursor.checked_add(bytes)
            && end <= last.length()
        {
            let base = transfers.indirect_cursor;
            transfers.indirect_cursor = end;
            return Ok((transfers.indirect_scratch.len() - 1, base));
        }
        let buf = self.acquire(raw, bytes, count)?;
        let idx = transfers.indirect_scratch.len();
        transfers.indirect_scratch.push(buf);
        transfers.indirect_cursor = bytes;
        Ok((idx, 0))
    }

    fn commands(
        &mut self,
        raw: &ProtocolObject<dyn MTLDevice>,
        max: u32,
        indexed: bool,
        count: &mut MetalCounters,
    ) -> Result<Obj<dyn MTLIndirectCommandBuffer>, String> {
        if let Some(i) = self
            .lists
            .iter()
            .position(|(kind, list)| *kind == indexed && list.size() >= max as usize)
        {
            return Ok(self.lists.swap_remove(i).1);
        }
        let list = ffi::counted_commands(raw, max, indexed)?;
        count.allocations(1);
        Ok(list)
    }

    pub fn retire_lists(&mut self, lists: &mut Vec<Counted>) {
        for list in lists.drain(..) {
            // Keep a bounded working set. A one-off large draw must not pin
            // a large command buffer for the lifetime of the device.
            if let Counted::Commands(raw, indexed) = list
                && MTLResource::allocatedSize(&*raw) <= 16 << 20
            {
                if self.lists.len() == POOL_SLOTS {
                    self.lists.remove(0);
                }
                self.lists.push((indexed, raw));
            }
        }
    }

    pub fn recycle(&mut self, buffers: &mut Vec<Obj<dyn MTLBuffer>>) {
        for buf in buffers.drain(..) {
            if self.free.len() < POOL_SLOTS {
                self.free.push(buf);
            } else if let Some((pos, smallest)) =
                self.free.iter().enumerate().min_by_key(|(_, b)| b.length())
                && buf.length() > smallest.length()
            {
                self.free[pos] = buf;
            }
        }
    }

    pub fn clear(&mut self) {
        self.free.clear();
        self.lists.clear();
    }

    #[cfg(debug_assertions)]
    pub fn idle_bytes(&self) -> u64 {
        self.free
            .iter()
            .map(|b| crate::memory::size(&**b))
            .sum::<u64>()
            + self
                .lists
                .iter()
                .map(|(_, b)| crate::memory::size(&**b))
                .sum::<u64>()
    }
}

/// Counts `DrawIndexedIndirect` commands in a render pass slice.
fn count_indexed_indirect(commands: &[Command]) -> usize {
    commands
        .iter()
        .filter(|c| matches!(c, Command::DrawIndexedIndirect(..)))
        .count()
}

fn index_bytes(format: IndexFormat) -> u64 {
    match format {
        IndexFormat::Uint16 => 2,
        IndexFormat::Uint32 => 4,
    }
}

/// Scans `commands` of an upcoming render pass for `DrawIndexedIndirect`.
///
/// Fast path (P9): returns `Ok(None)` immediately when the pass has zero indexed
/// indirect draws — loading no metallib, allocating no scratch buffer, and opening
/// no compute encoder.
///
/// Otherwise opens ONE untimed compute encoder, clamps each indirect draw's
/// `firstIndex + indexCount` against the currently bound `SetIndexBuffer` slice,
/// writes validated 20-byte `MTLDrawIndexedPrimitivesIndirectArguments` records
/// into a pooled `StorageModePrivate` scratch buffer held by `transfers`, and
/// returns the buffer index + byte offset range for `render::render`.
pub(super) fn prepare_pass(
    device: &mut MetalDevice,
    transfers: &mut Transfers,
    scope: &ffi::EncoderScope<'_>,
    commands: &[Command],
    staged: &Map,
) -> Result<Option<(usize, usize, usize)>, String> {
    let draw_count = count_indexed_indirect(commands);
    if draw_count == 0 {
        return Ok(None);
    }
    #[cfg(debug_assertions)]
    if device.seed_bypass_indirect_clamp {
        return Ok(None);
    }
    transfers.indexed_indirect_draws += draw_count as u32;
    let bytes = draw_count
        .checked_mul(INDIRECT_ARGS_BYTES)
        .ok_or("Metal indirect scratch size overflow")?;
    let (buf_index, base_offset) =
        device
            .indirect
            .reserve(&device.raw, transfers, bytes, &mut device.count)?;
    let pipeline = device
        .indirect
        .pipeline(&device.raw, &mut device.count)?
        .clone();
    let r = Resources {
        live: &device.resources,
        staged,
    };
    let dst = &*transfers.indirect_scratch[buf_index];
    let raw_enc = scope
        .cmd
        .computeCommandEncoder()
        .ok_or("Metal indirect clamp compute encoder allocation failed")?;
    let enc = scope.open(raw_enc);
    device.count.encoders_opened(1);
    enc.setComputePipelineState(&pipeline);
    ffi::compute_set_buffer(&enc, 1, dst, base_offset);

    // One thread per record. Keep each run within Metal's inline byte limit.
    const LIMIT: usize = 4096 / size_of::<ClampParams>();
    let mut batch = [ClampParams::default(); LIMIT];
    let capacity = LIMIT.min(pipeline.maxTotalThreadsPerThreadgroup());
    let mut max_indices = 0;
    let mut draws = commands
        .iter()
        .filter_map(|c| match c {
            Command::SetIndexBuffer(_, format, _, size) => {
                max_indices = (*size / index_bytes(*format)).min(u32::MAX as u64) as u32;
                None
            }
            Command::DrawIndexedIndirect(h, offset) => Some((h.index, *offset, max_indices)),
            _ => None,
        })
        .enumerate()
        .peekable();
    while let Some(&(_, (source, ..))) = draws.peek() {
        let mut len = 0;
        while len < capacity
            && let Some((index, (_, src_offset, max_indices))) =
                draws.next_if(|(_, (buffer, ..))| *buffer == source)
        {
            batch[len] = ClampParams {
                src_offset,
                dst_index: index
                    .try_into()
                    .map_err(|_| "Metal indirect draw count overflow")?,
                max_indices,
            };
            len += 1;
        }
        ffi::compute_set_buffer(&enc, 0, r.buffer(source), 0);
        ffi::compute_set_bytes(&enc, 2, &batch[..len]);
        transfers.clamp_dispatches += 1;
        ffi::dispatch(&enc, [1, 1, 1], [len as u32, 1, 1]);
    }
    enc.end();
    Ok(Some((buf_index, base_offset, draw_count)))
}

/// Encoding cost of a counted draw on a live Metal pipeline.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CountedDrawPath {
    /// One execution of a GPU-generated command list.
    CommandBuffer,
    /// Direct texture or sampler bindings require one indirect draw per slot
    /// up to the declared maximum, even when the GPU count is smaller.
    MaskedArguments,
}

impl MetalDevice {
    /// Returns None for an unavailable capability, stale handle or mesh pipeline.
    pub fn counted_draw_path(&self, handle: Handle<RenderPipeline>) -> Option<CountedDrawPath> {
        if self.lost
            || handle.generation != self.generation()
            || !self
                .capabilities()
                .contains(Capabilities::MULTI_DRAW_INDIRECT_COUNT)
        {
            return None;
        }
        let Object::Pipeline(p) = self
            .resources
            .get(&(Kind::RenderPipeline as u32, handle.index))?
        else {
            return None;
        };
        #[cfg(target_os = "macos")]
        if p.mesh.is_some() {
            return None;
        }
        Some(if p.counted.is_some() {
            CountedDrawPath::CommandBuffer
        } else {
            CountedDrawPath::MaskedArguments
        })
    }
}

pub(super) enum Counted {
    Commands(Obj<dyn MTLIndirectCommandBuffer>, bool),
    Arguments(Obj<dyn MTLBuffer>, usize, usize),
}

pub(super) fn prepare_counted(
    device: &mut MetalDevice,
    transfers: &mut Transfers,
    scope: &ffi::EncoderScope<'_>,
    commands: &[Command],
    staged: &Map,
) -> Result<(), String> {
    use Command::*;
    if !device
        .table
        .capabilities
        .contains(Capabilities::MULTI_DRAW_INDIRECT_COUNT)
        || !commands.iter().any(|c| {
            matches!(
                c,
                MultiDrawIndexedIndirectCount(..) | MultiDrawIndirectCount(..)
            )
        })
    {
        return Ok(());
    }
    let r = Resources {
        live: &device.resources,
        staged,
    };
    let enc = scope.open(
        scope
            .cmd
            .computeCommandEncoder()
            .ok_or("Metal counted draw encoder allocation failed")?,
    );
    device.count.encoders_opened(1);
    let mut index = None;
    let mut pipeline = None;
    for cmd in commands {
        match cmd {
            SetPipeline(h) => pipeline = Some(r.pipeline(h.index)),
            SetIndexBuffer(h, f, o, size) => index = Some((h, *f, *o, *size)),
            MultiDrawIndirectCount(args, o, count, co, max)
            | MultiDrawIndexedIndirectCount(args, o, count, co, max) => {
                let p = pipeline.expect("validated pipeline");
                if let Some(desc) = &p.counted
                    && p.counted_state.get().is_none()
                {
                    use objc2_foundation::NSCopying;
                    let variant = desc.copy();
                    variant.setSupportIndirectCommandBuffers(true);
                    let state = archive::pipeline(device.archive.as_ref(), &device.raw, &variant)
                        .map_err(|e| ffi::error_text(Some(&e)))?;
                    p.counted_state.set(state).expect("fresh ICB pipeline");
                    device.count.pipelines_created(1);
                }
                let indexed = matches!(cmd, MultiDrawIndexedIndirectCount(..));
                let icb = p.counted.is_some();
                let (kernel, name) = if icb {
                    (&mut device.indirect.encode, "exact_encode_draws")
                } else {
                    (&mut device.indirect.mask, "exact_mask_draws")
                };
                if kernel.is_none() {
                    *kernel = Some(ffi::load_clamp_pipeline(&device.raw, CLAMP_METALLIB, name)?);
                    device.count.libraries_loaded(1);
                    device.count.pipelines_created(1);
                }
                enc.setComputePipelineState(kernel.as_ref().unwrap());
                let list = if icb {
                    let list =
                        device
                            .indirect
                            .commands(&device.raw, *max, indexed, &mut device.count)?;
                    ffi::bind_counted(&enc, &list);
                    Counted::Commands(list, indexed)
                } else {
                    let stride = if indexed { INDIRECT_ARGS_BYTES } else { 16 };
                    let (slot, base) = device.indirect.reserve(
                        &device.raw,
                        transfers,
                        *max as usize * stride,
                        &mut device.count,
                    )?;
                    let args = &transfers.indirect_scratch[slot];
                    ffi::compute_set_buffer(&enc, 3, args, base);
                    Counted::Arguments(args.clone(), base, stride)
                };
                ffi::compute_set_buffer(&enc, 0, r.buffer(args.index), *o as usize);
                ffi::compute_set_buffer(&enc, 1, r.buffer(count.index), *co as usize);
                let (max_indices, width) = if indexed {
                    let (h, f, offset, size) = index.expect("validated index slice");
                    let width = index_bytes(f);
                    ffi::compute_set_buffer(&enc, 2, r.buffer(h.index), offset as usize);
                    ((size / width).min(u32::MAX as u64) as u32, width as u32)
                } else {
                    // The common encoder requires slot 2 even when the kernel
                    // skips index fetches. Alias the already retained arguments.
                    ffi::compute_set_buffer(&enc, 2, r.buffer(args.index), *o as usize);
                    (0, 0)
                };
                let limits = [
                    *max,
                    max_indices,
                    primitive(p.desc.topology).0 as u32,
                    width,
                ];
                ffi::compute_set_bytes(&enc, 4, &limits);
                ffi::dispatch(&enc, [max.div_ceil(64), 1, 1], [64, 1, 1]);
                transfers.counted.push(list);
            }
            _ => {}
        }
    }
    enc.end();
    Ok(())
}
