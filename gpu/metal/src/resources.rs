use super::*;
use std::collections::HashMap;
use std::hash::{BuildHasherDefault, Hasher};

#[derive(Default)]
pub(super) struct FxHasher(u64);

impl Hasher for FxHasher {
    #[inline]
    fn write(&mut self, bytes: &[u8]) {
        for &b in bytes {
            self.0 = (self.0.rotate_left(5) ^ u64::from(b)).wrapping_mul(0x517cc1b727220a95);
        }
    }
    #[inline]
    fn write_u32(&mut self, i: u32) {
        self.0 = (self.0.rotate_left(5) ^ u64::from(i)).wrapping_mul(0x517cc1b727220a95);
    }
    #[inline]
    fn finish(&self) -> u64 {
        self.0
    }
}

pub(super) type Map = HashMap<(u32, u32), Object, BuildHasherDefault<FxHasher>>;
pub(super) struct Resources<'a> {
    pub live: &'a Map,
    pub staged: &'a Map,
}
pub(super) struct ViewData {
    pub raw: Obj<dyn MTLTexture>,
    pub texture: u32,
    pub base_mip: u32,
    pub mip_count: u32,
    pub transient: bool,
}
pub(super) type GroupEntries = Box<[(u32, Bound)]>;
pub(super) enum Object {
    Buffer(Obj<dyn MTLBuffer>),
    Texture(TextureData),
    View(ViewData),
    Shader(ShaderKey),
    DynamicLayout(Box<[u32]>),
    Group(GroupEntries),
    Pipeline(Box<Pipeline>),
    ComputePipeline(Box<ComputeState>),
    Sampler(Obj<dyn MTLSamplerState>),
}
pub(super) struct ComputeState {
    pub buffers: Box<[(u32, u32, bool)]>,
    pub state: Obj<dyn MTLComputePipelineState>,
    pub slots: MetalStageSlots,
    pub workgroup_size: [u32; 3],
    pub minimums: validate::BindingSizes,
}
pub(super) struct TextureData {
    pub layer_backed: bool,
    pub sparse: Option<Box<ffi::SparseAtlas>>,
    pub raw: Obj<dyn MTLTexture>,
    pub desc: TextureDesc,
    pub levels: u32,
}
pub(super) struct BufferOffset {
    base: usize,
    // An index into the bind's offsets, narrow so that a buffer stays within Bound's limit.
    dynamic: Option<u32>,
}

impl BufferOffset {
    pub fn resolve(&self, offsets: &[u32]) -> usize {
        // Ordinary binds use the base even for a dynamic layout.
        match self.dynamic {
            Some(i) if !offsets.is_empty() => self.base + offsets[i as usize] as usize,
            _ => self.base,
        }
    }
}

#[derive(Clone, Copy, Default)]
pub(super) struct GroupSlot<'a> {
    id: Option<u32>,
    pub entries: &'a [(u32, Bound)],
    pub offsets: &'a [u32],
}

impl<'a> GroupSlot<'a> {
    pub fn set(
        &mut self,
        r: &'a Resources<'_>,
        id: u32,
        offsets: &'a [u32],
        count: &mut MetalCounters,
    ) -> bool {
        if self.id != Some(id) {
            count.bind_group_lookups(1);
            self.entries = r.group(id);
            self.id = Some(id);
        } else if self.offsets == offsets {
            return false;
        }
        self.offsets = offsets;
        true
    }
}

pub(super) enum Bound {
    Buffer(Obj<dyn MTLBuffer>, BufferOffset, u64),
    Texture(Obj<dyn MTLTexture>),
    Heap(Box<Heap>),
    Sampler(Obj<dyn MTLSamplerState>),
}
/// The views of a texture heap and the IDs its argument buffer holds.
pub(super) struct Heap {
    pub textures: Box<[Obj<dyn MTLTexture>]>,
    pub ids: Box<[MTLResourceID]>,
}
// Every group pays for the largest binding: a buffer's pointer, offset and size, and the tag.
const _: () = assert!(size_of::<Bound>() <= 32);
pub(super) struct Pipeline {
    pub tile: Option<tile::TilePipeline>,
    #[cfg(target_os = "macos")]
    pub mesh: Option<&'static MeshProgram>,
    pub state: Obj<dyn MTLRenderPipelineState>,
    pub counted: Option<Retained<MTLRenderPipelineDescriptor>>,
    pub counted_state: std::cell::OnceCell<Obj<dyn MTLRenderPipelineState>>,
    pub depth: Option<Obj<dyn MTLDepthStencilState>>,
    pub desc: PipelineDesc,
    pub stages: Vec<MetalStageSlots>,
    pub minimums: validate::BindingSizes,
}
#[derive(Default)]
pub(super) struct StagedResources {
    pub objects: Map,
    pub archive: Vec<archive::Entry>,
    pub pipelines: pipeline_cache::PipelineCache,
}
struct PreparedPipeline {
    tile: Option<tile::TilePipeline>,
    #[cfg(target_os = "macos")]
    mesh: Option<&'static MeshProgram>,
    counted: Option<Retained<MTLRenderPipelineDescriptor>>,
    cache_key: Option<pipeline_cache::Key>,
    archive_key: Option<([u8; 32], archive::PipelineKey)>,
    descriptor: Retained<MTLRenderPipelineDescriptor>,
    depth: Option<Obj<dyn MTLDepthStencilState>>,
    desc: PipelineDesc,
    stages: Vec<MetalStageSlots>,
    minimums: validate::BindingSizes,
}
type PipelineBatch = Vec<(u32, u32, Result<PreparedPipeline, String>)>;
const PIPELINE_BATCH: usize = 8;

// Registered mesh and tile programs often share one static metallib. Keep it
// alive only while staging this frame, including across pipeline batches.
#[derive(Default)]
pub(super) struct NativeLibraries(BTreeMap<(*const u8, usize), Obj<dyn MTLLibrary>>);

impl NativeLibraries {
    pub(super) fn load(
        &mut self,
        device: &ProtocolObject<dyn MTLDevice>,
        bytes: &'static [u8],
        count: &mut MetalCounters,
    ) -> Result<&ProtocolObject<dyn MTLLibrary>, String> {
        use std::collections::btree_map::Entry;
        let library = match self.0.entry((bytes.as_ptr(), bytes.len())) {
            Entry::Occupied(entry) => entry.into_mut(),
            Entry::Vacant(entry) => {
                let data = dispatch2::DispatchData::from_bytes(bytes);
                let library = device
                    .newLibraryWithData_error(&data)
                    .map_err(|e| ffi::error_text(Some(&e)))?;
                count.libraries_loaded(1);
                entry.insert(library)
            }
        };
        Ok(library)
    }
}

impl StagedResources {
    fn insert_pipeline(
        &mut self,
        id: u32,
        prepared: PreparedPipeline,
        state: Obj<dyn MTLRenderPipelineState>,
    ) {
        if let Some(key) = prepared.cache_key {
            self.pipelines.insert(key, state.clone());
        }
        if let Some((seal, key)) = prepared.archive_key {
            self.archive.push((seal, key, prepared.descriptor));
        }
        self.objects.insert(
            (Kind::RenderPipeline as u32, id),
            Object::Pipeline(Box::new(Pipeline {
                state,
                tile: prepared.tile,
                counted: prepared.counted,
                counted_state: Default::default(),
                #[cfg(target_os = "macos")]
                mesh: prepared.mesh,
                depth: prepared.depth,
                desc: prepared.desc,
                stages: prepared.stages,
                minimums: prepared.minimums,
            })),
        );
    }
}
macro_rules! access {
    ($name:ident,$kind:ident,$variant:ident,$t:ty) => {
        #[inline]
        pub fn $name(&self, index: u32) -> &$t {
            let key = (Kind::$kind as u32, index);
            let object = if self.staged.is_empty() {
                &self.live[&key]
            } else {
                self.staged.get(&key).unwrap_or_else(|| &self.live[&key])
            };
            let Object::$variant(value) = object else {
                unreachable!("validated resource kind")
            };
            value
        }
    };
}
impl Resources<'_> {
    access!(buffer, Buffer, Buffer, Obj<dyn MTLBuffer>);
    access!(texture, Texture, Texture, TextureData);
    access!(view_data, TextureView, View, ViewData);
    #[inline]
    pub fn view(&self, index: u32) -> &Obj<dyn MTLTexture> {
        &self.view_data(index).raw
    }
    access!(sampler, Sampler, Sampler, Obj<dyn MTLSamplerState>);
    access!(shader, ShaderModule, Shader, ShaderKey);
    access!(group, BindGroup, Group, GroupEntries);
    access!(pipeline, RenderPipeline, Pipeline, Pipeline);
    access!(
        compute_pipeline,
        ComputePipeline,
        ComputePipeline,
        ComputeState
    );
}
impl MetalDevice {
    pub(super) fn stage(
        &mut self,
        frame: &Frame,
        mut minimums: BTreeMap<u32, validate::BindingSizes>,
        mut compute_minimums: BTreeMap<u32, validate::BindingSizes>,
    ) -> Result<StagedResources, Refusal> {
        let slots = if self.async_compute.is_none() {
            TexturePlacements::plan_excluding(frame, |id| self.layer_memory.contains_key(&id))
        } else {
            TexturePlacements::default()
        };
        let mut staged = StagedResources::default();
        let mut pending = PipelineBatch::new();
        let mut native = NativeLibraries::default();
        for (index, cmd) in frame.commands.iter().enumerate() {
            let Some((kind, id)) = create_key(cmd) else {
                continue;
            };
            if !pending.is_empty() && !matches!(kind, Kind::RenderPipeline | Kind::ShaderModule) {
                self.finish_pipelines(&mut pending, &mut staged, &mut native)?;
            }
            let fail = |reason: String| Refusal {
                command_index: index as u32,
                reason,
            };
            #[cfg(debug_assertions)]
            if self.fail_allocation.is_some() && !pending.is_empty() {
                self.finish_pipelines(&mut pending, &mut staged, &mut native)?;
            }
            #[cfg(debug_assertions)]
            if matches!(
                kind,
                Kind::Texture
                    | Kind::Buffer
                    | Kind::Sampler
                    | Kind::RenderPipeline
                    | Kind::ComputePipeline
            ) && let Some(n) = &mut self.fail_allocation
            {
                *n -= 1;
                if *n == 0 {
                    self.fail_allocation = None;
                    #[cfg(all(test, any(target_os = "macos", target_env = "sim")))]
                    if self.seed == tests::Seed::KeepStagedBuffer {
                        self.resources.extend(staged.objects);
                    }
                    return Err(fail("injected allocation failure".into()));
                }
            }
            let r = Resources {
                live: &self.resources,
                staged: &staged.objects,
            };
            let object = match cmd {
                Command::CreateBuffer(_, d) => {
                    self.count.allocations(1);
                    let buffer = self
                        .raw
                        .newBufferWithLength_options(
                            d.size as usize,
                            MTLResourceOptions::StorageModeShared,
                        )
                        .ok_or_else(|| {
                            fail("Metal buffer allocation failed; fix: reduce size".into())
                        })?;
                    #[cfg(debug_assertions)]
                    if self.fail_allocation.is_some() {
                        self.staged_probe = Some(objc2::rc::Weak::from_retained(&buffer));
                    }
                    #[cfg(all(
                        test,
                        any(target_os = "macos", target_env = "sim"),
                        debug_assertions
                    ))]
                    let skip_zero = {
                        tests::poison_new_buffer(&buffer);
                        self.seed == tests::Seed::SkipBufferZero
                    };
                    #[cfg(not(all(
                        test,
                        any(target_os = "macos", target_env = "sim"),
                        debug_assertions
                    )))]
                    let skip_zero = false;
                    if !skip_zero {
                        ffi::zero(&buffer).map_err(|e| fail(e.into()))?;
                    }
                    Object::Buffer(buffer)
                }
                Command::CreateTexture(_, d) | Command::CreateMipTexture(_, d, _) => {
                    let levels = if let Command::CreateMipTexture(_, _, n) = cmd {
                        *n
                    } else {
                        1
                    };
                    self.count.allocations(1);
                    let raw = match self.layer_memory.get(&id) {
                        Some(memory) => memory.texture(&self.raw, d, levels).ok_or(
                            "a texture unlike the layer memory it was given; fix: one level and \
                             sample of Bgra8Unorm, of the memory's size",
                        ),
                        None => match slots.root(id) {
                            Some(root) if root != id => Some(r.texture(root).raw.clone()),
                            Some(_) => ffi::placed_texture(&self.raw, d, levels),
                            None => None,
                        }
                        .or_else(|| ffi::texture(&self.raw, d, levels))
                        .ok_or("Metal texture allocation failed; fix: reduce dimensions"),
                    }
                    .map_err(|reason| fail(reason.into()))?;
                    Object::Texture(TextureData {
                        layer_backed: self.layer_memory.contains_key(&id),
                        sparse: None,
                        raw,
                        desc: d.clone(),
                        levels,
                    })
                }
                Command::CreateTextureView(_, t) => {
                    let tex = r.texture(t.index);
                    Object::View(ViewData {
                        raw: tex.raw.clone(),
                        texture: t.index,
                        base_mip: 0,
                        mip_count: tex.levels,
                        transient: tex.desc.usage.contains(TextureUsage::TRANSIENT),
                    })
                }
                Command::CreateTextureViewMip {
                    texture,
                    base_mip,
                    mip_count,
                    ..
                } => {
                    let tex = r.texture(texture.index);
                    let raw = ffi::mip_view(&tex.raw, *base_mip, *mip_count).ok_or_else(|| {
                        fail(
                            "Metal mip texture view allocation failed; fix: check mip range".into(),
                        )
                    })?;
                    Object::View(ViewData {
                        raw,
                        texture: texture.index,
                        base_mip: *base_mip,
                        mip_count: *mip_count,
                        transient: tex.desc.usage.contains(TextureUsage::TRANSIENT),
                    })
                }
                Command::CreateSampler(_, d) => {
                    self.count.allocations(1);
                    Object::Sampler(
                        sampler(&self.raw, d, 1)
                            .ok_or_else(|| fail("Metal sampler allocation failed".into()))?,
                    )
                }
                Command::CreateAnisotropicSampler(_, d, anisotropy) => {
                    self.count.allocations(1);
                    Object::Sampler(
                        sampler(&self.raw, d, *anisotropy)
                            .ok_or_else(|| fail("Metal sampler allocation failed".into()))?,
                    )
                }
                Command::CreateBakedShaderModule(_, key, _) => Object::Shader(*key),
                Command::CreateDynamicBindGroupLayout(_, _, bindings) => {
                    Object::DynamicLayout(bindings.clone().into_boxed_slice())
                }
                Command::CreateBindGroup(_, layout, entries) => {
                    let key = (Kind::BindGroupLayout as u32, layout.index);
                    let dynamic = match r.staged.get(&key).or_else(|| r.live.get(&key)) {
                        Some(Object::DynamicLayout(bindings)) => &bindings[..],
                        _ => &[],
                    };
                    let mut list: Vec<(u32, Bound)> = entries
                        .iter()
                        .map(|b| {
                            let resource = match b.resource {
                                BindingResource::Buffer(h, off, size) => {
                                    let offset = BufferOffset {
                                        base: off as usize,
                                        dynamic: dynamic
                                            .binary_search(&b.binding)
                                            .ok()
                                            .map(|i| i as u32),
                                    };
                                    Bound::Buffer(r.buffer(h.index).clone(), offset, size)
                                }
                                BindingResource::TextureHeap(_)
                                | BindingResource::TextureHeap8(_) => {
                                    let textures: Box<[_]> = b
                                        .resource
                                        .sampled_views()
                                        .iter()
                                        .map(|h| r.view(h.index).clone())
                                        .collect();
                                    let ids = textures.iter().map(|t| t.gpuResourceID()).collect();
                                    Bound::Heap(Box::new(Heap { textures, ids }))
                                }
                                BindingResource::Texture(h) => {
                                    Bound::Texture(r.view(h.index).clone())
                                }
                                BindingResource::Sampler(h) => {
                                    Bound::Sampler(r.sampler(h.index).clone())
                                }
                            };
                            (b.binding, resource)
                        })
                        .collect();
                    list.sort_unstable_by_key(|(binding, _)| *binding);
                    Object::Group(list.into_boxed_slice())
                }
                Command::CreateRenderPipeline(_, d) => {
                    let key = (
                        *r.shader(d.shader.index),
                        vertex_layouts_digest(&d.vertices),
                    );
                    let prepared = self
                        .shaders
                        .get(&key)
                        .ok_or_else(|| {
                            format!("missing Metal variant {key:?}; fix: bake this vertex layout")
                        })
                        .and_then(|(variant, libraries)| {
                            #[cfg(target_os = "macos")]
                            let mesh = self
                                .mesh_programs
                                .draw(key.0, arena(frame, d.vertex_entry)?);
                            #[cfg(target_os = "macos")]
                            let portable = mesh.is_none().then_some((variant, libraries));
                            #[cfg(not(target_os = "macos"))]
                            let portable = Some((variant, libraries));
                            let mut prepared = prepare_pipeline(
                                &self.raw,
                                frame,
                                d,
                                portable,
                                minimums.remove(&id).unwrap_or_default(),
                                &mut self.count,
                            )?;
                            #[cfg(target_os = "macos")]
                            if mesh.is_some() {
                                prepared.mesh = mesh;
                                return Ok(prepared);
                            }
                            if self
                                .table
                                .capabilities
                                .contains(Capabilities::MULTI_DRAW_INDIRECT_COUNT)
                                // ICBs forbid direct textures and samplers in either stage.
                                && prepared
                                    .stages
                                    .iter()
                                    .flat_map(|s| &s.bindings)
                                    .all(|b| b.texture.is_none() && b.sampler.is_none())
                            {
                                prepared.counted = Some(prepared.descriptor.clone());
                            }
                            prepared.tile = tile::TilePipeline::prepare(
                                &self.raw,
                                &mut native,
                                self.tile_programs
                                    .get(&Some(key.0))
                                    .or_else(|| self.tile_programs.get(&None))
                                    .copied()
                                    .unwrap_or_default(),
                                frame,
                                d,
                                &mut self.count,
                            )?;
                            if matches!(self.archive, Some(archive::Archive::Collect(_))) {
                                prepared.archive_key = Some((
                                    variant.manifest_sha256,
                                    archive::PipelineKey::new(&prepared.stages, d),
                                ));
                            } else if self.archive.is_none() && prepared.tile.is_none() {
                                prepared.cache_key = Some((
                                    variant.manifest_sha256,
                                    libraries.constants.key(variant.key),
                                    archive::PipelineKey::new(&prepared.stages, d),
                                ));
                            }
                            Ok(prepared)
                        });
                    let failed = prepared.is_err();
                    pending.push((index as u32, id, prepared));
                    if failed || pending.len() == PIPELINE_BATCH {
                        self.finish_pipelines(&mut pending, &mut staged, &mut native)?;
                    }
                    continue;
                }
                Command::CreateComputePipeline(_, d) => {
                    let shader_key = *r.shader(d.shader.index);
                    let prepared = self
                        .prepare_compute_pipeline(
                            shader_key,
                            arena(frame, d.entry).map_err(fail)?,
                            compute_minimums.remove(&id).unwrap_or_default(),
                        )
                        .map_err(fail)?;
                    Object::ComputePipeline(Box::new(prepared))
                }
                _ => continue,
            };
            staged.objects.insert((kind as u32, id), object);
        }
        if !pending.is_empty() {
            self.finish_pipelines(&mut pending, &mut staged, &mut native)?;
        }
        self.layer_memory
            .retain(|id, _| !staged.objects.contains_key(&(Kind::Texture as u32, *id)));
        Ok(staged)
    }

    fn finish_pipelines(
        &mut self,
        pending: &mut PipelineBatch,
        staged: &mut StagedResources,
        #[cfg_attr(not(target_os = "macos"), allow(unused_variables))] native: &mut NativeLibraries,
    ) -> Result<(), Refusal> {
        let archive = self.archive.as_ref();
        let parallel = pending.len() > 1 && !matches!(archive, Some(archive::Archive::Loaded(..)));
        let mut waiting = Vec::with_capacity(if parallel { pending.len() } else { 0 });
        let mut failure = None;
        for (command_index, id, prepared) in pending.drain(..) {
            let prepared = match prepared {
                Ok(p) => p,
                Err(reason) => {
                    failure = Some(Refusal {
                        command_index,
                        reason,
                    });
                    break;
                }
            };
            if let Some(key) = &prepared.cache_key
                && let Some(state) = staged
                    .pipelines
                    .get(key)
                    .or_else(|| self.pipeline_cache.get(key))
            {
                staged.insert_pipeline(id, prepared, state);
                continue;
            }
            self.count.pipelines_created(1);
            #[cfg(target_os = "macos")]
            if let Some(program) = prepared.mesh {
                match program.create(
                    &self.raw,
                    native,
                    &mut self.count,
                    &prepared.descriptor,
                    &prepared.desc,
                ) {
                    Ok(state) => staged.insert_pipeline(id, prepared, state),
                    Err(reason) => {
                        failure = Some(Refusal {
                            command_index,
                            reason,
                        });
                        break;
                    }
                }
                continue;
            }
            if parallel {
                let result = ffi::start_pipeline(&self.raw, &prepared.descriptor);
                waiting.push((command_index, id, prepared, result));
            } else {
                let state =
                    archive::pipeline(archive, &self.raw, &prepared.descriptor).map_err(|e| {
                        Refusal {
                            command_index,
                            reason: ffi::error_text(Some(&e)),
                        }
                    })?;
                staged.insert_pipeline(id, prepared, state);
            }
        }
        // Even on refusal, finish all issued requests and report the earliest command.
        for (command_index, id, prepared, result) in waiting {
            match result
                .recv()
                .unwrap_or_else(|_| Err("Metal pipeline completion abandoned".into()))
            {
                Ok(state) => staged.insert_pipeline(id, prepared, state),
                Err(reason)
                    if failure
                        .as_ref()
                        .is_none_or(|e| command_index < e.command_index) =>
                {
                    failure = Some(Refusal {
                        command_index,
                        reason,
                    });
                }
                Err(_) => {}
            }
        }
        failure.map_or(Ok(()), Err)
    }
}
fn sampler(
    device: &ProtocolObject<dyn MTLDevice>,
    d: &SamplerDesc,
    anisotropy: u8,
) -> Option<Obj<dyn MTLSamplerState>> {
    let s = ffi::sampler_descriptor().ok()?;
    let address = match d.address {
        AddressMode::ClampToEdge => MTLSamplerAddressMode::ClampToEdge,
        AddressMode::Repeat => MTLSamplerAddressMode::Repeat,
        AddressMode::MirrorRepeat => MTLSamplerAddressMode::MirrorRepeat,
    };
    let filter = |f| match f {
        Filter::Nearest => MTLSamplerMinMagFilter::Nearest,
        Filter::Linear => MTLSamplerMinMagFilter::Linear,
    };
    s.setSAddressMode(address);
    s.setTAddressMode(address);
    s.setRAddressMode(address);
    s.setMinFilter(filter(d.min));
    s.setMagFilter(filter(d.mag));
    s.setMipFilter(match d.mipmap {
        Filter::Linear => MTLSamplerMipFilter::Linear,
        Filter::Nearest => MTLSamplerMipFilter::Nearest,
    });
    s.setMaxAnisotropy(usize::from(anisotropy));
    s.setCompareFunction(compare(d.compare.unwrap_or(Compare::Never)));
    device.newSamplerStateWithDescriptor(&s)
}

fn prepare_pipeline(
    device: &ProtocolObject<dyn MTLDevice>,
    frame: &Frame,
    d: &PipelineDesc,
    portable: Option<(&BakedMetalVariant, &StageLibraries)>,
    minimums: validate::BindingSizes,
    count: &mut MetalCounters,
) -> Result<PreparedPipeline, String> {
    let desc = ffi::pipeline_descriptor()?;
    let mut stages = Vec::with_capacity(if portable.is_some() {
        1 + usize::from(d.fragment_entry.is_some())
    } else {
        0
    });
    if let Some((variant, libraries)) = portable {
        for (stage, range) in [
            (Stages::Vertex, Some(d.vertex_entry)),
            (Stages::Fragment, d.fragment_entry),
        ] {
            let Some(range) = range else { continue };
            // Frame preflight resolved this stage in this variant before any driver work.
            let held = variant
                .stage(arena(frame, range)?, stage)
                .ok_or("missing Metal stage map")?;
            let (slots, library) = (held.slots, &libraries.raw[held.library]);
            if stage == Stages::Vertex && slots.vertex_buffer_slots.len() != d.vertices.len() {
                return Err(
                    "Metal vertex slot map differs from the baked layout; fix: rebake the variant"
                        .into(),
                );
            }
            let function = ffi::stage_function(library, &slots.entry_msl, &libraries.constants)?;
            if stage == Stages::Vertex {
                desc.setVertexFunction(Some(&function));
            } else {
                desc.setFragmentFunction(Some(&function));
            }
            stages.push(slots.clone());
        }
    }
    desc.setRasterSampleCount(samples(d.samples));
    for (i, t) in d.targets.iter().enumerate() {
        let color = ffi::pipeline_color(&desc, i)?;
        color.setPixelFormat(pixel_format(t.format));
        // Metal numbers the four channel bits from alpha to red.
        color.setWriteMask(MTLColorWriteMask(
            (t.write_mask.reverse_bits() >> 28) as usize,
        ));
        if let Some(b) = &t.blend {
            color.setBlendingEnabled(true);
            color.setSourceRGBBlendFactor(factor(b.color.src));
            color.setDestinationRGBBlendFactor(factor(b.color.dst));
            color.setRgbBlendOperation(blend_op(b.color.operation));
            color.setSourceAlphaBlendFactor(factor(b.alpha.src));
            color.setDestinationAlphaBlendFactor(factor(b.alpha.dst));
            color.setAlphaBlendOperation(blend_op(b.alpha.operation));
        }
    }
    if let Some(state) = &d.depth {
        desc.setDepthAttachmentPixelFormat(pixel_format(state.format));
    }
    let depth = if let Some(state) = d
        .depth
        .as_ref()
        .filter(|s| s.write || s.compare != Compare::Always)
    {
        let ds = ffi::depth_descriptor()?;
        ds.setDepthCompareFunction(compare(state.compare));
        ds.setDepthWriteEnabled(state.write);
        count.allocations(1);
        Some(
            device
                .newDepthStencilStateWithDescriptor(&ds)
                .ok_or("Metal depth state allocation failed")?,
        )
    } else {
        None
    };
    Ok(PreparedPipeline {
        tile: None,
        #[cfg(target_os = "macos")]
        mesh: None,
        counted: None,
        cache_key: None,
        archive_key: None,
        descriptor: desc,
        depth,
        desc: d.clone(),
        stages,
        minimums,
    })
}
pub(super) fn samples(s: SampleCount) -> usize {
    match s {
        SampleCount::One => 1,
        SampleCount::Two => 2,
        SampleCount::Four => 4,
    }
}
macro_rules! convert{
    ($name:ident,$src:ident,$dst:ident, $($from:ident => $to:ident),+) =>{
        pub(super) fn $name(v:$src)->$dst {match v {$($src::$from=>$dst::$to),+}}
    }
}
convert!(pixel_format,Format,MTLPixelFormat,Rgba8Unorm=>RGBA8Unorm,Rgba8UnormSrgb=>RGBA8Unorm_sRGB,Bgra8Unorm=>BGRA8Unorm,Bgra8UnormSrgb=>BGRA8Unorm_sRGB,Depth32Float=>Depth32Float,Depth16Unorm=>Depth16Unorm,R8Unorm=>R8Unorm,Rgba16Float=>RGBA16Float,Rg16Float=>RG16Float,R32Uint=>R32Uint,R64Uint=>Invalid,R32Float=>R32Float,Astc4x4Unorm=>ASTC_4x4_LDR,Astc4x4UnormSrgb=>ASTC_4x4_sRGB,Astc8x8Unorm=>ASTC_8x8_LDR,Astc8x8UnormSrgb=>ASTC_8x8_sRGB,Bc4RUnorm=>BC4_RUnorm,Bc5RgUnorm=>BC5_RGUnorm,Bc7RgbaUnorm=>BC7_RGBAUnorm,Bc7RgbaUnormSrgb=>BC7_RGBAUnorm_sRGB);
convert!(compare,Compare,MTLCompareFunction,Never=>Never,Less=>Less,Equal=>Equal,LessEqual=>LessEqual,Greater=>Greater,NotEqual=>NotEqual,GreaterEqual=>GreaterEqual,Always=>Always);
convert!(factor,BlendFactor,MTLBlendFactor,Zero=>Zero,One=>One,Src=>SourceColor,OneMinusSrc=>OneMinusSourceColor,SrcAlpha=>SourceAlpha,OneMinusSrcAlpha=>OneMinusSourceAlpha,Dst=>DestinationColor,OneMinusDst=>OneMinusDestinationColor,DstAlpha=>DestinationAlpha,OneMinusDstAlpha=>OneMinusDestinationAlpha,Constant=>BlendColor,OneMinusConstant=>OneMinusBlendColor);
convert!(blend_op,BlendOp,MTLBlendOperation,Add=>Add,Subtract=>Subtract,ReverseSubtract=>ReverseSubtract,Min=>Min,Max=>Max);
convert!(primitive,Topology,MTLPrimitiveType,PointList=>Point,LineList=>Line,LineStrip=>LineStrip,TriangleList=>Triangle,TriangleStrip=>TriangleStrip);
