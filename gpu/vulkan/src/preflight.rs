//! Native checks, run in command order after each shared check and before any Vulkan call
//! (LLP 1187 D2). The first failing command is the refusal's index.
mod limits;
mod pipelines;
mod sampling;

pub(super) use limits::{
    Formats, Minimums, check_shader_capabilities, check_shader_images, formats, minimums,
    omit_half_variants,
};
pub(in crate::preflight) use limits::{
    binding, footprint, layout_totals, vertex_alignment, vertex_width,
};

use crate::{
    convert as cv,
    resources::{Object, Objects, Shader},
    slots::Slots,
    *,
};
use ash::vk;

pub(super) fn buffer_size(desc: &BufferDesc, limit: u64) -> Result<u64, &'static str> {
    desc.size
        .checked_next_multiple_of(4)
        .filter(|&s| s <= limit)
        .ok_or("Vulkan buffer limit; fix: reduce buffer size")
}

#[derive(Default)]
struct Pass {
    size: (u32, u32),
    samples: Option<SampleCount>,
    pipeline: Option<u32>,
    /// Each bound group's handle, as index and generation.
    groups: Slots<(u32, u32)>,
    vertices: Slots<Bound>,
    index: Option<(IndexFormat, u64)>,
    /// What the bound pipeline, groups and vertex slices passed together. Nothing in a pass
    /// creates, destroys or writes, so it holds until one of the three is bound anew.
    checked: Option<Checked>,
}

/// A vertex slice: its buffer, size and offset, and whether it is the whole buffer.
#[derive(Clone, Copy, PartialEq)]
struct Bound {
    buffer: u32,
    size: u64,
    offset: u64,
    whole: bool,
}

#[derive(Clone, Copy)]
struct Checked {
    /// Whether GPU-selected fetches were found inside every slice a direct indexed draw
    /// reads, and every slice an indirect draw reads.
    slices: [bool; 2],
    /// The greatest vertex count and instance count every bound slice holds.
    held: [u64; 2],
}

/// The preflight and the installed pipeline share each compute entry's checks.
pub(super) struct ComputeChecks {
    local_size: [u32; 3],
    minimums: Minimums,
    pairs: Option<sampling::Pairs>,
}

impl ComputeChecks {
    pub(super) fn new(entry: &ShaderEntryReflection, words: &[u32]) -> Result<Rc<Self>, String> {
        let pairs = if entry
            .bindings
            .iter()
            .any(|b| b.kind == BindingKind::Sampler)
        {
            // Restrict lookups to the reflected slots checked against this pipeline.
            let declared = |slot| {
                entry
                    .bindings
                    .binary_search_by_key(&slot, |b| (b.group, b.binding))
                    .is_ok()
            };
            sampling::pairs(words).filter(|pairs| {
                pairs
                    .iter()
                    .all(|&(image, sampler)| declared(image) && declared(sampler))
            })
        } else {
            Some(Box::default())
        };
        Ok(Rc::new(Self {
            local_size: exact_gpu_manifest::vulkan::spirv_compute_local_size(words)?,
            minimums: minimums(&[entry]),
            pairs,
        }))
    }
}

pub(super) struct Preflight<'a> {
    #[cfg(target_os = "android")]
    layers: &'a BTreeMap<u32, LayerMemory>,
    cx: &'a ffi::Context,
    formats: &'a Formats,
    surfaces: &'a BTreeMap<u32, present::Surface>,
    offscreen: &'a BTreeMap<u32, Size>,
    live: &'a Objects,
    shaders: &'a BTreeMap<ShaderKey, Rc<Shader>>,
    frame: &'a Frame,
    caps: Capabilities,
    modules: BTreeMap<u32, ShaderKey>,
    buffer_sizes: BTreeMap<u32, u64>,
    dynamic_layouts: BTreeMap<u32, limits::DynamicBuffers>,
    /// This frame's samplers: comparison, and linear filtering at any level.
    samplers: BTreeMap<u32, (bool, bool)>,
    mesh_pipelines: std::collections::BTreeSet<u32>,
    minimums: BTreeMap<u32, Minimums>,
    compute_checks: BTreeMap<u32, Rc<ComputeChecks>>,
    compute_pipeline: Option<u32>,
    compute_groups: Slots<(u32, u32)>,
    compute_checked: bool,
    /// Surfaces already presented in this frame (forbidding duplicate surface presents per frame).
    presented_surfaces: std::collections::BTreeSet<u32>,
    pass: Pass,
}

impl<'a> Preflight<'a> {
    pub fn new<M: Mode>(device: &'a GraphicsQueue<M>, frame: &'a Frame) -> Self {
        Self {
            #[cfg(target_os = "android")]
            layers: &device.layer_memory,
            cx: &device.cx,
            formats: &device.formats,
            surfaces: &device.surfaces,
            offscreen: &device.offscreen,
            live: &device.objects,
            shaders: &device.shaders,
            frame,
            caps: device.capabilities(),
            modules: BTreeMap::new(),
            samplers: BTreeMap::new(),
            mesh_pipelines: Default::default(),
            minimums: BTreeMap::new(),
            compute_checks: BTreeMap::new(),
            compute_pipeline: None,
            compute_groups: Slots::default(),
            compute_checked: false,
            buffer_sizes: BTreeMap::new(),
            dynamic_layouts: BTreeMap::new(),
            presented_surfaces: std::collections::BTreeSet::new(),
            pass: Pass::default(),
        }
    }

    fn live(&self, kind: Kind, index: u32) -> Option<&'a Object> {
        self.live.get(&(kind as u32, index))
    }

    fn shader(&self, index: u32) -> Option<&'a Shader> {
        match (
            self.modules.get(&index),
            self.live(Kind::ShaderModule, index),
        ) {
            (Some(key), _) => self.shaders.get(key).map(Rc::as_ref),
            (None, Some(Object::ShaderModule(s))) => Some(s),
            _ => None,
        }
    }

    /// The sampler's comparison and linear filtering.
    fn sampler(&self, index: u32) -> (bool, bool) {
        self.samplers.get(&index).copied().unwrap_or_else(|| {
            match self.live(Kind::Sampler, index) {
                Some(Object::Sampler(s)) => (s.compare, s.linear),
                _ => (false, false),
            }
        })
    }

    fn buffer_size(&self, index: u32) -> Option<u64> {
        self.buffer_sizes.get(&index).copied().or_else(|| {
            match self.live.get(&(Kind::Buffer as u32, index)) {
                Some(Object::Buffer(b)) => Some(b.size),
                _ => None,
            }
        })
    }

    fn pipeline_minimums(&self, index: u32) -> Option<&Minimums> {
        match (
            self.minimums.get(&index),
            self.live(Kind::RenderPipeline, index),
        ) {
            (Some(m), _) => Some(m),
            (None, Some(Object::RenderPipeline(p))) => Some(&p.minimums),
            _ => None,
        }
    }

    fn compute_checks(&self, index: u32) -> Option<&ComputeChecks> {
        match (
            self.compute_checks.get(&index),
            self.live(Kind::ComputePipeline, index),
        ) {
            (Some(m), _) => Some(m),
            (None, Some(Object::ComputePipeline(p))) => Some(&p.checks),
            _ => None,
        }
    }

    fn atlas_write(&self, handle: &Handle<Texture>, region: &Rect) -> Result<(), String> {
        if let Some(Object::Texture(t)) = self.live.get(&(Kind::Texture as u32, handle.index))
            && let resources::TextureImage::Allocated(image) = &t.raw
            && let Some(pages) = &image.pages
            && !pages.pages.borrow().state.covers(region)
        {
            return Err("map all atlas tiles before writing".into());
        }
        Ok(())
    }

    /// The native check of one command. A bind group and a draw, which a run of draws
    /// repeats, are answered here, where the caller's loop takes them in; `other` answers
    /// the rest.
    #[inline(always)]
    pub fn command(&mut self, c: &Command, view: ValidationView<'_, '_>) -> Result<(), String> {
        use Command::*;
        match c {
            SetBindGroup(slot, h) | SetBindGroupOffsets(slot, h, _) => {
                if *slot >= self.cx.properties.limits.max_bound_descriptor_sets {
                    return Err(
                        "Vulkan bind group slot limit; fix: use a slot inside the device limit"
                            .into(),
                    );
                }
                if self.pass.groups.set(*slot, (h.index, h.generation)) {
                    self.rebound(Rebound::Group);
                }
                Ok(())
            }
            Draw(..)
            | DrawIndexed(..)
            | DrawIndirect(..)
            | DrawIndexedIndirect(..)
            | MultiDrawIndirectCount(..)
            | MultiDrawIndexedIndirectCount(..) => {
                let result = self.draw(c, &view);
                #[cfg(test)]
                tests::compare_with_the_whole_check(self, c, &view, &result);
                result
            }
            _ => self.other(c, view),
        }
    }

    fn other(&mut self, c: &Command, view: ValidationView<'_, '_>) -> Result<(), String> {
        use Command::*;
        let limits = &self.cx.properties.limits;
        match c {
            CreateComputePipeline(h, d) => {
                let checks = self.compute_pipeline(d, &view)?;
                self.compute_checks.insert(h.index, checks);
            }
            BeginComputePass(_) => {
                self.compute_pipeline = None;
                self.compute_groups = Slots::default();
                self.compute_checked = false;
            }
            SetComputePipeline(h) => {
                if self.compute_pipeline.replace(h.index) != Some(h.index) {
                    self.compute_checked = false;
                }
            }
            SetComputeBindGroup(slot, h) | SetComputeBindGroupOffsets(slot, h, _) => {
                if *slot >= limits.max_bound_descriptor_sets {
                    return Err(
                        "Vulkan compute bind group slot limit; fix: use a slot inside the device limit"
                            .into(),
                    );
                }
                if self.compute_groups.set(*slot, (h.index, h.generation)) {
                    self.compute_checked = false;
                }
            }
            DispatchWorkgroups(x, y, z) => {
                if *x > limits.max_compute_work_group_count[0]
                    || *y > limits.max_compute_work_group_count[1]
                    || *z > limits.max_compute_work_group_count[2]
                {
                    return Err(
                        "Vulkan dispatch workgroup count exceeds device maxComputeWorkGroupCount; fix: lower dispatch dimensions"
                            .into(),
                    );
                }
                self.check_compute_dispatch(&view)?;
            }
            DispatchWorkgroupsIndirect(..) => {
                self.check_compute_dispatch(&view)?;
            }
            EndComputePass => {
                self.compute_pipeline = None;
                self.compute_groups = Slots::default();
                self.compute_checked = false;
            }
            ReadBuffer { size, .. } => {
                if *size > self.cx.max_buffer_size {
                    return Err(
                        "Vulkan buffer readback exceeds maxBufferSize; fix: reduce readback size"
                            .into(),
                    );
                }
            }
            CreateTextureViewMip { .. } => {}
            CreateShaderModule(..) => {
                return Err("Vulkan source shader refused; fix: run the Vulkan shader bake".into());
            }
            Present {
                target: PresentTarget::Surface { surface, texture },
            } => {
                if !self.presented_surfaces.insert(surface.0) {
                    return Err(
                        "Vulkan surface presented twice; fix: present once per frame".into(),
                    );
                }
                let d = view.texture(texture)?;
                let fits = |src: Size, dst: Size| {
                    src.width > 0
                        && src.height > 0
                        && src.width <= dst.width
                        && src.height <= dst.height
                };
                let matches = match self.surfaces.get(&surface.0) {
                    Some(s) => fits(d.size, s.size) && d.format == s.format,
                    None => {
                        self.offscreen
                            .get(&surface.0)
                            .is_some_and(|&dst| fits(d.size, dst))
                            && d.format == Format::Rgba8Unorm
                    }
                };
                if !matches {
                    return Err("Vulkan surface format or extent differs; fix: present a matching texture or resize the surface".into());
                }
            }
            Present {
                target: PresentTarget::CompletedImage(_),
            } => {
                return Err(
                    "Vulkan external presentation unavailable; fix: use an offscreen texture"
                        .into(),
                );
            }
            CreateBakedShaderModule(h, key, _) => {
                let shader = self.shaders.get(key).ok_or(
                    "unknown Vulkan shader key; fix: register the baked shader before creating its module",
                )?;
                check_shader_capabilities(
                    &shader.artifact,
                    self.caps,
                    self.cx.profile.half_buffers,
                )?;
                self.modules.insert(h.index, *key);
            }
            CreateBuffer(h, d) => {
                let size = buffer_size(d, self.cx.max_buffer_size)?;
                self.buffer_sizes.insert(h.index, size);
            }
            CreateTexture(_, d) => self.texture(d, 1)?,
            #[cfg(target_os = "android")]
            CreateMipTexture(h, ..) if self.layers.contains_key(&h.index) => {
                return Err("layer memory requires CreateTexture".into());
            }
            CreateMipTexture(_, d, levels) => self.texture(d, *levels)?,
            CreateSampler(h, d) | CreateAnisotropicSampler(h, d, _) => {
                let linear = [d.min, d.mag, d.mipmap].contains(&Filter::Linear);
                self.samplers.insert(h.index, (d.compare.is_some(), linear));
            }
            CreateBindGroupLayout(_, entries) => {
                for entry in entries {
                    self.writable(entry.kind.storage_format())?;
                }
            }
            CreateDynamicBindGroupLayout(h, entries, dynamic) => {
                for entry in entries {
                    self.writable(entry.kind.storage_format())?;
                }
                if self
                    .cx
                    .mesh_program()
                    .and_then(|p| p.storage)
                    .is_some_and(|s| s.matches(entries))
                {
                    return Err("Vulkan mesh storage requires fixed bindings; fix: use a static mesh group layout".into());
                }
                let counts = limits::DynamicBuffers::count(entries, dynamic);
                counts.check(limits)?;
                self.dynamic_layouts.insert(h.index, counts);
            }
            CreateBindGroup(_, layout, entries) => {
                let layout = view.bindings(layout)?;
                for entry in entries {
                    let kind = layout
                        .iter()
                        .find(|l| l.binding == entry.binding)
                        .ok_or("validated binding")?
                        .kind;
                    match entry.resource {
                        BindingResource::Buffer(_, offset, size) => {
                            binding(kind, offset, size, limits)?
                        }
                        BindingResource::TextureHeap(_) | BindingResource::TextureHeap8(_) => {
                            if !self.cx.sampled_indexing {
                                return Err("sampled image non-uniform indexing unavailable".into());
                            }
                        }
                        BindingResource::Texture(v) => {
                            let desc = view.attachment(&v)?;
                            if kind == BindingKind::StorageTextureAtomicR32Uint
                                && !self.formats.supports_image_atomic32()
                            {
                                return Err(
                                    "Vulkan R32Uint storage image atomics unavailable".into()
                                );
                            }
                            if desc.samples != SampleCount::One
                                || desc.format.is_depth() != (kind == BindingKind::DepthTexture)
                            {
                                return Err("Vulkan sampled image kind mismatch; fix: use a single-sample view of the declared kind".into());
                            }
                        }
                        BindingResource::Sampler(_) => {}
                    }
                }
                if let Some(array) = self
                    .cx
                    .mesh_program()
                    .and_then(|p| p.storage)
                    .filter(|s| s.matches(layout))
                    .and_then(|s| s.array)
                {
                    for window in array.windows {
                        window.resolve(entries)?;
                    }
                }
            }
            CreatePipelineLayout(_, groups) => {
                let sets = groups
                    .iter()
                    .map(|g| view.bindings(g))
                    .collect::<Result<Vec<_>, _>>()?;
                layout_totals(&sets, limits)?;
                let mut total = limits::DynamicBuffers::default();
                for (group, entries) in groups.iter().zip(&sets) {
                    let counts = if let Some(&counts) = self.dynamic_layouts.get(&group.index) {
                        counts
                    } else if let Some(Object::BindGroupLayout(layout)) =
                        self.live(Kind::BindGroupLayout, group.index)
                    {
                        limits::DynamicBuffers::count(entries, &layout.dynamic)
                    } else {
                        // A new static layout needs no entry in dynamic_layouts.
                        continue;
                    };
                    total.uniform += counts.uniform;
                    total.storage += counts.storage;
                }
                total.check(limits)?;
                if let Some(storage) = self.cx.mesh_program().and_then(|p| p.storage) {
                    let matches = sets.iter().filter(|s| storage.matches(s)).count();
                    if matches > 1 {
                        return Err("ambiguous Vulkan mesh storage layout".into());
                    }
                    if matches == 1
                        && let Some(array) = storage.array
                    {
                        let count = sets
                            .iter()
                            .flat_map(|s| s.iter())
                            .filter(|e| cv::binding(e.kind) == vk::DescriptorType::STORAGE_BUFFER)
                            .count();
                        if count + array.windows.len()
                            > limits.max_descriptor_set_storage_buffers as usize
                        {
                            return Err("Vulkan mesh storage descriptor limit exceeded".into());
                        }
                    }
                }
            }
            CreateRenderPipeline(h, d) => {
                let minimums = self.pipeline(d, &view)?;
                if let Some(selection) = self.cx.mesh_selection()
                    && let Some(shader) = self.shader(d.shader.index)
                    && let Some(program) = selection.draw(shader.artifact.reflection.key)
                    && arena(self.frame, d.vertex_entry)? == program.vertex.as_bytes()
                {
                    if let Some(storage) = program.storage {
                        let group = view
                            .layout(&d.layout)?
                            .get(storage.group as usize)
                            .ok_or("missing mesh storage group")?;
                        if !storage.matches(view.bindings(group)?) {
                            return Err("Vulkan mesh storage layout mismatch".into());
                        }
                    }
                    self.mesh_pipelines.insert(h.index);
                }
                self.minimums.insert(h.index, minimums);
            }
            BeginRenderPass(desc) => {
                let first = desc
                    .colors
                    .first()
                    .map(|a| a.view)
                    .or_else(|| desc.depth.as_ref().map(|a| a.view))
                    .ok_or("empty render pass; fix: attach color or depth")?;
                let attachment = view.attachment(&first)?;
                let size = view.attachment_size(&first)?;
                if desc.colors.len() > limits.max_color_attachments as usize
                    || size.width > limits.max_framebuffer_width
                    || size.height > limits.max_framebuffer_height
                {
                    return Err(
                        "Vulkan render pass limit; fix: reduce the attachment count or dimensions"
                            .into(),
                    );
                }
                self.pass = Pass {
                    size: (size.width, size.height),
                    samples: Some(attachment.samples),
                    ..Pass::default()
                };
            }
            SetPipeline(h) => {
                if self.pass.pipeline.replace(h.index) != Some(h.index) {
                    self.rebound(Rebound::Pipeline);
                }
            }
            SetVertexBuffer(slot, h, offset, size) => {
                if *slot >= limits.max_vertex_input_bindings {
                    return Err(
                        "Vulkan vertex buffer slot limit; fix: use a slot inside the device limit"
                            .into(),
                    );
                }
                let same = self
                    .pass
                    .vertices
                    .get(*slot)
                    .is_some_and(|b| (b.buffer, b.offset, b.size) == (h.index, *offset, *size));
                if !same {
                    let whole = *offset == 0 && self.buffer_size(h.index) == Some(*size);
                    let bound = Bound {
                        buffer: h.index,
                        size: *size,
                        offset: *offset,
                        whole,
                    };
                    self.pass.vertices.set(*slot, bound);
                    self.rebound(Rebound::Vertices);
                }
            }
            SetIndexBuffer(_, format, _, size) => self.pass.index = Some((*format, *size)),
            SetScissor(s) => {
                let (width, height) = self.pass.size;
                if s.x.checked_add(s.width).is_none_or(|x| x > width)
                    || s.y.checked_add(s.height).is_none_or(|y| y > height)
                {
                    return Err(
                        "Vulkan scissor exceeds attachments; fix: clip to render area".into(),
                    );
                }
            }
            SetViewport(v) => {
                let (x, y, w, h) = (v.x.value(), v.y.value(), v.width.value(), v.height.value());
                let [lower, upper] = limits.viewport_bounds_range;
                if w > limits.max_viewport_dimensions[0] as f32
                    || h > limits.max_viewport_dimensions[1] as f32
                    || x < lower
                    || y < lower
                    || x + w > upper
                    || y + h > upper
                {
                    return Err("Vulkan viewport limit; fix: reduce viewport bounds".into());
                }
            }
            CopyTexture {
                target,
                x,
                y,
                region,
                ..
            } => {
                self.atlas_write(
                    target,
                    &Rect {
                        x: *x,
                        y: *y,
                        ..*region
                    },
                )?;
            }
            WriteTexture(h, area, ..) | WriteTextureMip(h, area, ..) => {
                self.atlas_write(h, area)?;
                let format = view.texture(h)?.format;
                let size = Size {
                    width: area.width,
                    height: area.height,
                };
                footprint(size, format, self.cx.max_buffer_size)?;
            }
            ReadTexture { texture, .. } => {
                let d = view.texture(texture)?;
                footprint(d.size, d.format, self.cx.max_buffer_size)?;
            }
            _ => {}
        }
        Ok(())
    }

    /// The checks a draw shares with every other draw of the same pipeline, groups and vertex
    /// slices, and the counts those slices hold.
    fn bound(
        &self,
        pipeline: &PipelineDesc,
        view: &ValidationView<'_, '_>,
    ) -> Result<Checked, String> {
        if self.pass.samples != Some(pipeline.samples) {
            return Err(
                "Vulkan pass sample count mismatch; fix: match samples to the pipeline".into(),
            );
        }
        let index = self.pass.pipeline.ok_or("validated pipeline")?;
        for (&(group, slot), &minimum) in self.pipeline_minimums(index).into_iter().flatten() {
            let size = view.group(group)?.iter().find_map(|b| match b.resource {
                BindingResource::Buffer(_, _, size) if b.binding == slot => Some(size),
                _ => None,
            });
            if size.is_none_or(|size| size < minimum) {
                return Err(
                    "Vulkan shader buffer binding too small; fix: bind the reflected minimum bytes"
                        .into(),
                );
            }
        }
        self.sampling(&pipeline.layout, view, |slot| view.group(slot))?;
        let mut held = [u64::MAX; 2];
        for (slot, vertex) in pipeline.vertices.iter().enumerate() {
            let bound = self.pass.vertices.get(slot as u32);
            for a in &vertex.attributes {
                if bound.is_some_and(|b| b.offset % vertex_alignment(a.format) != 0) {
                    return Err("Vulkan vertex buffer offset unaligned for its attribute; fix: align the offset to the component size".into());
                }
            }
            // An element's attribute ends at its index times the stride, plus the
            // attribute's offset and width, which the slice must reach.
            let size = bound.map_or(0, |b| b.size);
            let held = &mut held[usize::from(vertex.step == VertexStep::Instance)];
            for a in &vertex.attributes {
                let count = match size.checked_sub(a.offset + vertex_width(a.format)) {
                    None => 0,
                    Some(_) if vertex.stride == 0 => u64::MAX,
                    Some(room) => (room / vertex.stride).saturating_add(1),
                };
                *held = (*held).min(count);
            }
        }
        Ok(Checked {
            slices: [false; 2],
            held,
        })
    }

    /// Only a sized binding with robustBufferAccess2 keeps a GPU-selected fetch inside a
    /// partial slice: robustBufferAccess may return any bytes of the buffer.
    fn slices(&mut self, pipeline: &PipelineDesc, indirect: bool) -> Result<(), String> {
        let checked = self
            .pass
            .checked
            .expect("a draw checks what is bound first");
        if checked.slices[usize::from(indirect)] {
            return Ok(());
        }
        let strict = self.cx.profile.vertex_binding != Path::Legacy && self.cx.profile.robustness2;
        for (slot, vertex) in pipeline.vertices.iter().enumerate() {
            if (indirect || vertex.step == VertexStep::Vertex)
                && !vertex.attributes.is_empty()
                && !strict
                && !self
                    .pass
                    .vertices
                    .get(slot as u32)
                    .expect("validated vertex buffer")
                    .whole
            {
                return Err("Vulkan GPU-selected vertices need the whole buffer bound without a sized binding and robustBufferAccess2; fix: bind the whole buffer or use direct spans".into());
            }
        }
        if let Some(checked) = &mut self.pass.checked {
            checked.slices[usize::from(indirect)] = true;
        }
        Ok(())
    }

    /// Forgets what was checked when a pipeline, group or vertex slice is bound anew.
    fn rebound(&mut self, _what: Rebound) {
        #[cfg(test)]
        if tests::keeps(self.cx, _what) {
            return;
        }
        self.pass.checked = None;
    }

    /// A mesh pipeline draws only from an indirect buffer that holds its grid.
    #[inline(always)]
    fn mesh_draw(&self, c: &Command) -> Result<(), String> {
        let Some(program) = self.cx.mesh_program() else {
            return Ok(());
        };
        let index = self.pass.pipeline.expect("validated pipeline");
        let mesh = if self.minimums.contains_key(&index) {
            self.mesh_pipelines.contains(&index)
        } else {
            matches!(self.live(Kind::RenderPipeline, index), Some(Object::RenderPipeline(p)) if p.mesh)
        };
        if mesh {
            let Command::DrawIndirect(h, offset) = c else {
                return Err("mesh pipeline requires DrawIndirect".into());
            };
            let size = self.buffer_size(h.index).ok_or("missing mesh grid")?;
            program
                .grid(*offset, size)
                .ok_or("mesh grid outside indirect buffer")?;
        }
        Ok(())
    }

    #[inline(always)]
    fn draw(&mut self, c: &Command, view: &ValidationView<'_, '_>) -> Result<(), String> {
        use Command::*;
        let (_, pipeline) = view.drawing();
        let checked = match self.pass.checked {
            Some(checked) => checked,
            None => {
                let checked = self.bound(pipeline, view)?;
                self.pass.checked = Some(checked);
                checked
            }
        };
        self.mesh_draw(c)?;
        let (span, instances, indexed) = match c {
            Draw(s, i) => (s, i, false),
            DrawIndexed(s, _, i) => (s, i, true),
            DrawIndexedIndirect(..) | MultiDrawIndexedIndirectCount(..)
                if !(self.cx.profile.maintenance5 && self.cx.profile.robustness2) =>
            {
                return Err("Vulkan indexed indirect requires sized robust index fetch (maintenance5 and robustness2); fix: use DrawIndexed".into());
            }
            DrawIndexedIndirect(..) | MultiDrawIndexedIndirectCount(..) => {
                self.index_values()?;
                return self.slices(pipeline, true);
            }
            DrawIndirect(..) | MultiDrawIndirectCount(..) => return self.slices(pipeline, true),
            _ => unreachable!("draw commands only"),
        };
        if instances.start != 0 && !self.caps.contains(Capabilities::BASE_INSTANCE) {
            return Err("ungranted BaseInstance; fix: use first instance zero".into());
        }
        if indexed {
            self.index_values()?;
            let (format, size) = self.pass.index.ok_or("validated index buffer")?;
            let width = match format {
                IndexFormat::Uint16 => 2,
                IndexFormat::Uint32 => 4,
            };
            if u64::from(span.end) * width > size {
                return Err(
                    "Vulkan index count exceeds the bound slice; fix: use a smaller span".into(),
                );
            }
        }
        if span.start < span.end && instances.start < instances.end {
            if indexed {
                self.slices(pipeline, false)?;
            }
            // An indexed draw's vertices are GPU data, which the slices check covers.
            let [vertices, held] = checked.held;
            if (!indexed && u64::from(span.end) > vertices) || u64::from(instances.end) > held {
                return Err(
                    "Vulkan draw exceeds a bound vertex slice; fix: use a smaller span".into(),
                );
            }
        }
        Ok(())
    }
}

/// What a pass command bound anew.
#[derive(Clone, Copy, PartialEq)]
pub(super) enum Rebound {
    Pipeline,
    Group,
    Vertices,
}

impl Preflight<'_> {
    /// Without `fullDrawIndexUint32` a 32-bit index above 2^24 - 1 is out of range, and the
    /// values are GPU data no preflight reads.
    fn index_values(&self) -> Result<(), String> {
        if self
            .pass
            .index
            .is_some_and(|(f, _)| f == IndexFormat::Uint32)
            && !self.cx.profile.full_draw_index
        {
            return Err(
                "Vulkan 32-bit index values need fullDrawIndexUint32; fix: use Uint16 indices"
                    .into(),
            );
        }
        Ok(())
    }

    fn filterable(&self, format: Format) -> bool {
        self.formats
            .optimal(cv::format(format))
            .contains(vk::FormatFeatureFlags::SAMPLED_IMAGE_FILTER_LINEAR)
    }

    fn filter_error(format: Format) -> String {
        format!(
            "Vulkan linear filtering of {format:?} unavailable; fix: use a nearest sampler with this texture"
        )
    }

    /// Only non-comparison samplers require linear filtering support
    /// (Vulkan draw and dispatch rules 04553 and 04770).
    fn sampling<'a>(
        &self,
        layout: &Handle<PipelineLayout>,
        view: &ValidationView<'a, '_>,
        group: impl Fn(u32) -> Result<&'a [Binding], String>,
    ) -> Result<(), String> {
        let (mut linear, mut unfiltered) = (false, None);
        for (slot, layout) in view.layout(layout)?.iter().enumerate() {
            for b in group(slot as u32)? {
                match b.resource {
                    BindingResource::Sampler(s) => {
                        let (compare, filtered) = self.sampler(s.index);
                        linear |= filtered && !compare;
                    }
                    BindingResource::Texture(_)
                    | BindingResource::TextureHeap(_)
                    | BindingResource::TextureHeap8(_) => {
                        // Loads and storage accesses do not use a sampler, even when
                        // the same group contains a separate filtered texture.
                        let kind = view.binding_kind(layout, b.binding)?;
                        if kind.storage_format().is_some()
                            || matches!(
                                kind,
                                BindingKind::TextureUint
                                    | BindingKind::TextureUnfilterable
                                    | BindingKind::TextureArrayUnfilterable
                                    | BindingKind::Texture3dUnfilterable
                            )
                        {
                            continue;
                        }
                        for v in b.resource.sampled_views() {
                            let format = view.attachment(v)?.format;
                            if !self.filterable(format) {
                                unfiltered = Some(format);
                            }
                        }
                    }
                    BindingResource::Buffer(..) => {}
                }
            }
        }
        match unfiltered {
            Some(format) if linear => Err(Self::filter_error(format)),
            _ => Ok(()),
        }
    }
}

#[cfg(test)]
pub(super) use tests::held_to_the_whole_check;
#[cfg(test)]
#[path = "../tests/support/preflight_tests.rs"]
mod tests;
