//! Tile kernels replace eligible fullscreen draws without ending the render pass.
#![allow(unsafe_code)]
use super::*;
use std::ptr::NonNull;

const TILE: MTLSize = MTLSize {
    width: 16,
    height: 16,
    depth: 1,
};
const MAX_TEXTURES: usize = 4096 / size_of::<MTLResourceID>();

/// A resource already bound by the portable draw.
#[derive(Clone, Copy)]
pub struct TileSource {
    pub group: u32,
    pub binding: u32,
}

/// Each input occupies its position in the tile function's buffer table.
pub enum TileBuffer {
    Binding {
        source: TileSource,
        minimum: u64,
    },
    /// Tier 2 argument buffer containing one texture ID per source, in order.
    /// Sources may span groups and repeat. The kernel can index up to 512 views.
    Textures(&'static [TileSource]),
}

/// Baked Metal kernel operating on a render pass imageblock. Metal runs one
/// 16x16 threadgroup per tile for the named fullscreen triangle. Other draws
/// keep their portable vertex and fragment pipeline.
pub struct TileProgram {
    pub vertex: &'static str,
    pub fragment: &'static str,
    pub library: &'static [u8],
    pub kernel: &'static str,
    pub buffers: &'static [TileBuffer],
}

impl MetalDevice {
    /// Replace all registrations with entry-name matches across every shader.
    /// Register before creating pipelines. A false result leaves portable
    /// rendering enabled on unsupported devices.
    ///
    /// # Safety
    /// Supply trusted metallibs and unique entry pairs. Every matching draw
    /// must cover the attachment and agree with the kernel on color formats,
    /// imageblock layout and input types. Shaders must bound all accesses,
    /// including texture indices and edge-tile coordinates.
    pub unsafe fn set_tile_programs(&mut self, programs: &'static [TileProgram]) -> bool {
        self.register_tiles(None, programs)
    }

    /// Replace the entry pairs for one shader. The first keyed registration
    /// clears legacy matches. An empty slice removes this shader's programs.
    ///
    /// # Safety
    /// Follow the requirements of [Self::set_tile_programs] for this shader.
    /// Register before creating its pipelines.
    pub unsafe fn set_tile_programs_for_shader(
        &mut self,
        key: ShaderKey,
        programs: &'static [TileProgram],
    ) -> bool {
        self.register_tiles(Some(key), programs)
    }

    pub(super) fn restore_tile_programs(&mut self, previous: &Self) -> Result<(), String> {
        for (&key, &programs) in &previous.tile_programs {
            if !self.register_tiles(key, programs) {
                return Err(
                    "recovered Metal device does not support registered tile programs".into(),
                );
            }
        }
        Ok(())
    }

    fn register_tiles(&mut self, key: Option<ShaderKey>, programs: &'static [TileProgram]) -> bool {
        if self.lost
            || !self.raw.supportsFamily(MTLGPUFamily::Apple4)
            || cfg!(target_env = "sim")
            || !programs.iter().enumerate().all(|(i, p)| {
                !p.vertex.is_empty()
                    && !p.fragment.is_empty()
                    && !p.kernel.is_empty()
                    && !p.library.is_empty()
                    && !programs[..i]
                        .iter()
                        .any(|other| other.vertex == p.vertex && other.fragment == p.fragment)
                    && p.buffers.len() <= 31
                    && p.buffers.iter().all(|b| match b {
                        TileBuffer::Binding { source, minimum } => source.group < 8 && *minimum > 0,
                        TileBuffer::Textures(sources) => {
                            self.raw.argumentBuffersSupport() == MTLArgumentBuffersTier::Tier2
                                && (1..=MAX_TEXTURES).contains(&sources.len())
                                && sources.iter().all(|s| s.group < 8)
                        }
                    })
            })
        {
            return false;
        }
        if key.is_none() {
            self.tile_programs.clear();
        } else {
            self.tile_programs.remove(&None);
        }
        if programs.is_empty() {
            self.tile_programs.remove(&key);
        } else {
            self.tile_programs.insert(key, programs);
        }
        true
    }
}

pub(super) struct TilePipeline {
    program: &'static TileProgram,
    state: Obj<dyn MTLRenderPipelineState>,
}

impl TilePipeline {
    pub fn prepare(
        device: &ProtocolObject<dyn MTLDevice>,
        native: &mut NativeLibraries,
        programs: &'static [TileProgram],
        frame: &Frame,
        d: &PipelineDesc,
        count: &mut MetalCounters,
    ) -> Result<Option<Self>, String> {
        if programs.is_empty()
            || d.samples != SampleCount::One
            || d.depth.is_some()
            || !d.vertices.is_empty()
            || d.topology != Topology::TriangleList
            || d.cull != Cull::None
            || d.targets.is_empty()
            || d.targets
                .iter()
                .any(|t| t.blend.is_some() || t.write_mask != 15)
        {
            return Ok(None);
        }
        let Some(fragment) = d.fragment_entry else {
            return Ok(None);
        };
        let vertex = arena(frame, d.vertex_entry)?;
        let fragment = arena(frame, fragment)?;
        let Some(program) = programs
            .iter()
            .find(|p| p.vertex.as_bytes() == vertex && p.fragment.as_bytes() == fragment)
        else {
            return Ok(None);
        };
        let lib = native.load(device, program.library, count)?;
        let function = lib
            .newFunctionWithName(&*ffi::shader_name(program.kernel)?)
            .ok_or("missing Metal tile kernel")?;
        let desc = MTLTileRenderPipelineDescriptor::new();
        desc.setThreadgroupSizeMatchesTileSize(true);
        // SAFETY: the registered function is trusted. Portable validation
        // bounded the attachment count and this path requires one sample.
        unsafe {
            desc.setTileFunction(&function);
            desc.setRasterSampleCount(1);
            for (i, t) in d.targets.iter().enumerate() {
                desc.colorAttachments()
                    .objectAtIndexedSubscript(i)
                    .setPixelFormat(pixel_format(t.format));
            }
        }
        let state = device
            .newRenderPipelineStateWithTileDescriptor_options_reflection_error(
                &desc,
                MTLPipelineOption::empty(),
                None,
            )
            .map_err(|e| ffi::error_text(Some(&e)))?;
        count.pipelines_created(1);
        if state.maxTotalThreadsPerThreadgroup() < TILE.width * TILE.height
            || state.imageblockMemoryLengthForDimensions(TILE) > device.maxThreadgroupMemoryLength()
        {
            return Ok(None);
        }
        Ok(Some(Self { program, state }))
    }

    pub fn dispatch(&self, enc: &Encoder, groups: &[GroupSlot<'_>]) -> Result<(), String> {
        let lookup = |s: TileSource| {
            groups[s.group as usize]
                .entries
                .iter()
                .find(|(b, _)| *b == s.binding)
                .map(|(_, bound)| bound)
        };
        enc.setRenderPipelineState(&self.state);
        for (slot, b) in self.program.buffers.iter().enumerate() {
            match b {
                TileBuffer::Binding { source, minimum } => {
                    let Some(Bound::Buffer(buffer, offset, size)) = lookup(*source) else {
                        return Err("missing tile buffer".into());
                    };
                    if size < minimum {
                        return Err("tile buffer binding truncated".into());
                    }
                    // SAFETY: registration bounds the slot. The retained buffer
                    // has a validated slice covering the shader's minimum.
                    let start = offset.resolve(groups[source.group as usize].offsets);
                    unsafe { enc.setTileBuffer_offset_atIndex(Some(buffer), start, slot) };
                }
                TileBuffer::Textures(sources) => {
                    let texture = |s| match lookup(s) {
                        Some(Bound::Texture(t)) => Ok(&**t),
                        _ => Err("missing tile texture"),
                    };
                    let mut ids = [std::mem::MaybeUninit::uninit(); MAX_TEXTURES];
                    for (id, &s) in ids.iter_mut().zip(*sources) {
                        let t = texture(s)?;
                        id.write(t.gpuResourceID());
                        // Indirect references need explicit residency for the tile stage.
                        enc.useResource_usage_stages(
                            ProtocolObject::from_ref(t),
                            MTLResourceUsage::Read,
                            MTLRenderStages::Tile,
                        );
                    }
                    // SAFETY: registration verifies Tier 2 and bounds the ID
                    // array. Metal copies the initialized prefix immediately.
                    unsafe {
                        enc.setTileBytes_length_atIndex(
                            NonNull::from(&ids[0]).cast(),
                            sources.len() * size_of::<MTLResourceID>(),
                            slot,
                        )
                    };
                }
            }
        }
        enc.dispatchThreadsPerTile(TILE);
        Ok(())
    }
}

/// Size the pass for its largest imageblock before opening the encoder.
/// Explicit viewport or scissor state requires the portable raster path.
pub(super) fn configure(
    desc: &MTLRenderPassDescriptor,
    commands: &[Command],
    r: &Resources,
) -> bool {
    let mut length = None;
    for c in commands {
        match c {
            Command::SetViewport(_) | Command::SetScissor(_) => return false,
            Command::SetPipeline(h) => {
                if let Some(tile) = &r.pipeline(h.index).tile {
                    length = Some(length.unwrap_or(0).max(tile.state.imageblockSampleLength()));
                }
            }
            _ => {}
        }
    }
    let Some(length) = length else { return false };
    desc.setTileWidth(TILE.width);
    desc.setTileHeight(TILE.height);
    desc.setImageblockSampleLength(length);
    true
}
