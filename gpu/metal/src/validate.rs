use super::*;

pub(super) type BindingSizes = Box<[((u32, u32), u64)]>;

fn finish_binding_sizes(mut list: Vec<((u32, u32), u64)>) -> BindingSizes {
    list.sort_unstable_by_key(|&(k, _)| k);
    let mut write = 0;
    for read in 0..list.len() {
        if write > 0 && list[write - 1].0 == list[read].0 {
            list[write - 1].1 = list[write - 1].1.max(list[read].1);
        } else {
            list[write] = list[read];
            write += 1;
        }
    }
    list.truncate(write);
    list.into_boxed_slice()
}

pub(super) struct Checks<'a, F> {
    frame: &'a Frame,
    existing: &'a Map,
    mesh_programs: Option<&'a mesh::Programs>,
    rate_maps: Option<&'a BTreeMap<u32, rate::RateMap>>,
    /// A registered variant of a key: for these vertex layouts, or any when `None`.
    variants: F,
    max_threads: [u32; 3],
    max_total_threads: u64,
    modules: BTreeMap<u32, ShaderKey>,
    #[cfg(target_os = "macos")]
    buffers: BTreeMap<u32, u64>,
    #[cfg(target_os = "macos")]
    mesh_pipelines: BTreeMap<u32, &'static MeshProgram>,
    pub minimums: BTreeMap<u32, BindingSizes>,
    pub compute_minimums: BTreeMap<u32, BindingSizes>,
    pipeline: Option<u32>,
    groups: [Option<u32>; 8],
    #[cfg(target_os = "macos")]
    bound_groups: u8,
    draw_state_checked: bool,
    draw_bounds_checked: Option<(bool, u32, u32)>,
    compute_pipeline: Option<u32>,
    compute_groups: [Option<u32>; 8],
    compute_state_checked: bool,
    extent: Option<Size>,
    vertices: [Option<u64>; 16],
    indexed: Option<(IndexFormat, u64)>,
    #[cfg(test)]
    skip_bounds: bool,
    #[cfg(all(test, debug_assertions))]
    draw_checks: [usize; 2],
}

fn require(yes: bool, reason: &str) -> Result<(), String> {
    if yes { Ok(()) } else { Err(reason.into()) }
}
fn is_transient(desc: &TextureDesc) -> bool {
    desc.usage.contains(TextureUsage::TRANSIENT)
}

pub(super) fn texture_descriptor(d: &TextureDesc, levels: u32) -> Result<(), String> {
    require(
        !is_transient(d)
            || (d.usage == (TextureUsage::RENDER_ATTACHMENT | TextureUsage::TRANSIENT)
                && levels == 1
                && d.layers == 0),
        "transient texture descriptor; fix: use only RENDER_ATTACHMENT and TRANSIENT, with one mip and no array",
    )
}

impl<'a, F: Fn(ShaderKey, Option<&[u8; 32]>) -> Option<&'a BakedMetalVariant>> Checks<'a, F> {
    pub fn new(frame: &'a Frame, existing: &'a Map, variants: F) -> Self {
        Self {
            frame,
            existing,
            mesh_programs: None,
            rate_maps: None,
            variants,
            max_threads: [1024, 1024, 1024],
            max_total_threads: 1024,
            modules: BTreeMap::new(),
            #[cfg(target_os = "macos")]
            buffers: BTreeMap::new(),
            #[cfg(target_os = "macos")]
            mesh_pipelines: BTreeMap::new(),
            minimums: BTreeMap::new(),
            compute_minimums: BTreeMap::new(),
            pipeline: None,
            groups: [None; 8],
            #[cfg(target_os = "macos")]
            bound_groups: 0,
            draw_state_checked: false,
            draw_bounds_checked: None,
            compute_pipeline: None,
            compute_groups: [None; 8],
            compute_state_checked: false,
            extent: None,
            vertices: [None; 16],
            indexed: None,
            #[cfg(test)]
            skip_bounds: false,
            #[cfg(all(test, debug_assertions))]
            draw_checks: [0; 2],
        }
    }

    pub fn with_mesh_programs(mut self, programs: &'a mesh::Programs) -> Self {
        self.mesh_programs = Some(programs);
        self
    }

    pub fn with_rate_maps(mut self, maps: &'a BTreeMap<u32, rate::RateMap>) -> Self {
        self.rate_maps = Some(maps);
        self
    }

    pub fn with_compute_limits(mut self, max_threads: [u32; 3], max_total_threads: u64) -> Self {
        self.max_threads = max_threads;
        self.max_total_threads = max_total_threads;
        self
    }

    fn shader_key(&self, index: u32) -> Option<ShaderKey> {
        self.modules.get(&index).copied().or_else(|| {
            match self.existing.get(&(Kind::ShaderModule as u32, index)) {
                Some(Object::Shader(key)) => Some(*key),
                _ => None,
            }
        })
    }

    #[cfg(target_os = "macos")]
    fn buffer_size(&self, index: u32) -> Option<u64> {
        self.buffers.get(&index).copied().or_else(|| {
            match self.existing.get(&(Kind::Buffer as u32, index)) {
                Some(Object::Buffer(buffer)) => Some(buffer.length() as u64),
                _ => None,
            }
        })
    }

    #[cfg(target_os = "macos")]
    fn mesh_pipeline(&self, id: u32) -> Option<&'static MeshProgram> {
        self.mesh_pipelines.get(&id).copied().or_else(|| {
            match self.existing.get(&(Kind::RenderPipeline as u32, id)) {
                Some(Object::Pipeline(pipeline)) => pipeline.mesh,
                _ => None,
            }
        })
    }

    #[cfg(target_os = "macos")]
    fn reject_mesh_draw(&self) -> Result<(), String> {
        let id = self.pipeline.expect("shared draw check");
        require(
            self.mesh_pipeline(id).is_none(),
            "mesh pipeline requires DrawIndirect",
        )
    }

    #[cfg(target_os = "macos")]
    fn check_mesh_indirect(&self, buffer: Handle<Buffer>, offset: u64) -> Result<(), String> {
        let id = self.pipeline.expect("shared draw check");
        let Some(program) = self.mesh_pipeline(id) else {
            return Ok(());
        };
        let size = self
            .buffer_size(buffer.index)
            .ok_or("missing mesh indirect buffer")?;
        program
            .grid(offset, size)
            .ok_or("mesh grid outside indirect buffer")?;
        for bindings in [
            program.object_buffers,
            program.mesh_buffers,
            program.fragment_buffers,
        ] {
            for source in bindings {
                if let MeshBuffer::Indirect { minimum } = *source
                    && (size == 0 || minimum > size)
                {
                    return Err("mesh buffer truncated".into());
                }
            }
        }
        Ok(())
    }

    pub fn command(&mut self, c: &Command, view: ValidationView<'_, '_>) -> Result<(), String> {
        use Command::*;
        match c {
            WriteTexture(h, rect, ..)
            | WriteTextureMip(h, rect, ..)
            | CopyTexture {
                target: h,
                region: rect,
                ..
            } => {
                if let Some(Object::Texture(t)) =
                    self.existing.get(&(Kind::Texture as u32, h.index))
                    && let Some(atlas) = &t.sparse
                {
                    let target = match c {
                        CopyTexture { x, y, .. } => Rect {
                            x: *x,
                            y: *y,
                            ..*rect
                        },
                        _ => rect.clone(),
                    };
                    require(
                        atlas.residency.covers(&target),
                        "map all atlas tiles before writing",
                    )?;
                }
            }
            // The executor keeps 8 bind group and 16 vertex buffer slots.
            SetBindGroup(slot, _) if *slot as usize >= self.groups.len() => {
                return Err("Metal bind group slot limit; fix: use a slot below 8".into());
            }
            SetComputeBindGroup(slot, _) if *slot as usize >= self.compute_groups.len() => {
                return Err("Metal compute bind group slot limit; fix: use a slot below 8".into());
            }
            SetVertexBuffer(slot, ..) if *slot as usize >= self.vertices.len() => {
                return Err("Metal vertex buffer slot limit; fix: use a slot below 16".into());
            }
            #[cfg(target_os = "macos")]
            CreateBuffer(h, d) => {
                self.buffers.insert(h.index, d.size);
            }
            CreateBakedShaderModule(h, key, _) => {
                require(
                    (self.variants)(*key, None).is_some(),
                    "unknown baked shader key; fix: register_shaders before creating module",
                )?;
                self.modules.insert(h.index, *key);
            }
            CreateComputePipeline(h, d) => {
                if let Some(key) = self.shader_key(d.shader.index) {
                    let empty_layouts = vertex_layouts_digest(&[]);
                    let variant = (self.variants)(key, Some(&empty_layouts))
                        .or_else(|| (self.variants)(key, None))
                        .ok_or_else(|| {
                            format!(
                                "missing Metal compute variant {:?}; fix: bake this compute shader",
                                key
                            )
                        })?;
                    let entry = std::str::from_utf8(arena(self.frame, d.entry)?)
                        .map_err(|_| "invalid UTF-8; fix: supply WGSL entry name".to_string())?;
                    let minimums = self.reflect_compute_pipeline(view, d, variant, entry)?;
                    if !minimums.is_empty() {
                        self.compute_minimums.insert(h.index, minimums);
                    }
                }
            }
            BeginComputePass(_) => {
                self.compute_pipeline = None;
                self.compute_groups = [None; 8];
                self.compute_state_checked = false;
            }
            SetComputePipeline(h) if self.compute_pipeline != Some(h.index) => {
                self.compute_pipeline = Some(h.index);
                self.compute_state_checked = false;
            }
            SetComputeBindGroup(slot, h)
                if update_group(&mut self.compute_groups, *slot, h.index) =>
            {
                self.compute_state_checked = false;
            }
            DispatchWorkgroups(..) | DispatchWorkgroupsIndirect(..) => {
                self.check_compute_state(&view)?;
            }
            CreateRenderPipeline(h, d) => {
                if let Some(key) = self.shader_key(d.shader.index) {
                    let layouts = vertex_layouts_digest(&d.vertices);
                    let variant = (self.variants)(key, Some(&layouts)).ok_or_else(|| {
                        format!(
                            "missing Metal variant {:?}; fix: bake this vertex layout",
                            (key, layouts)
                        )
                    })?;
                    let text = |r| -> Result<&str, String> {
                        std::str::from_utf8(arena(self.frame, r)?)
                            .map_err(|_| "invalid UTF-8; fix: supply WGSL text".into())
                    };
                    let vertex = text(d.vertex_entry)?;
                    let fragment = d.fragment_entry.map(text).transpose()?;
                    let minimums = Self::reflect_pipeline(view, d, variant, vertex, fragment)?;
                    if !minimums.is_empty() {
                        self.minimums.insert(h.index, minimums);
                    }
                    #[cfg(target_os = "macos")]
                    if let Some(program) = self
                        .mesh_programs
                        .and_then(|programs| programs.draw(key, vertex.as_bytes()))
                    {
                        self.mesh_pipelines.insert(h.index, program);
                    }
                } else {
                    #[cfg(target_os = "macos")]
                    if let Some(programs) = self.mesh_programs
                        && let Some(program) =
                            programs.unkeyed_draw(arena(self.frame, d.vertex_entry)?)
                    {
                        self.mesh_pipelines.insert(h.index, program);
                    }
                }
            }
            BeginRenderPass(p) => {
                // The shared validator requires explicit bindings in the new pass.
                // Only the attachment-dependent result needs a separate reset.
                self.draw_state_checked = false;
                #[cfg(target_os = "macos")]
                {
                    self.bound_groups = 0;
                }
                self.vertices = [None; 16];
                self.indexed = None;
                self.extent = None;
                let mut check_att = |att_view: &Handle<TextureView>, clear_discard, msg| {
                    let d = view.attachment(att_view)?;
                    self.extent = Some(view.attachment_size(att_view)?);
                    if let Some(map) = self.rate_maps.and_then(|maps| maps.get(&p.pass)) {
                        require(
                            self.extent == Some(map.screen) && d.samples == SampleCount::One,
                            "Metal rate map requires single-sample attachments matching its screen",
                        )?;
                    }
                    require(!is_transient(d) || clear_discard, msg)
                };
                for a in &p.colors {
                    check_att(
                        &a.view,
                        matches!(a.load, ColorLoad::Clear(_)) && a.store == Store::Discard,
                        "transient color attachment; fix: clear and discard it",
                    )?;
                    if let Some(resolve) = a.resolve {
                        require(
                            !is_transient(view.attachment(&resolve)?),
                            "transient resolve target; fix: resolve into a non-transient attachment",
                        )?;
                    }
                }
                if let Some(a) = &p.depth {
                    check_att(
                        &a.view,
                        matches!(a.load, DepthLoad::Clear(_)) && a.store == Store::Discard,
                        "transient depth attachment; fix: clear and discard it",
                    )?;
                }
            }
            SetPipeline(h) if self.pipeline != Some(h.index) => {
                self.pipeline = Some(h.index);
                self.draw_state_checked = false;
                self.draw_bounds_checked = None;
            }
            SetBindGroup(slot, h) => {
                #[cfg(target_os = "macos")]
                {
                    self.bound_groups |= 1u8 << *slot;
                }
                if update_group(&mut self.groups, *slot, h.index) {
                    self.draw_state_checked = false;
                }
            }
            SetVertexBuffer(slot, _, _, size) => {
                if let Some(entry) = self.vertices.get_mut(*slot as usize)
                    && *entry != Some(*size)
                {
                    *entry = Some(*size);
                    self.draw_bounds_checked = None;
                }
            }
            SetIndexBuffer(_, format, _, size) => {
                let next = Some((*format, *size));
                if self.indexed != next {
                    self.indexed = next;
                    self.draw_bounds_checked = None;
                }
            }
            SetScissor(r) => {
                if let Some(size) = self.extent {
                    require(
                        r.x.checked_add(r.width).is_some_and(|v| v <= size.width)
                            && r.y.checked_add(r.height).is_some_and(|v| v <= size.height),
                        "scissor exceeds attachment bounds; fix: clip it to the render target",
                    )?;
                }
            }
            Draw(a, b) | DrawIndexed(a, _, b) => {
                #[cfg(target_os = "macos")]
                self.reject_mesh_draw()?;
                self.check_draw_state(&view)?;
                let indexed = matches!(c, DrawIndexed(..));
                let covered = self
                    .draw_bounds_checked
                    .is_some_and(|(pi, pa, pb)| pi == indexed && a.end <= pa && b.end <= pb);
                if !covered && a.start < a.end && b.start < b.end {
                    #[cfg(all(test, debug_assertions))]
                    {
                        self.draw_checks[1] += 1;
                    }
                    self.draw_bounds(view.drawing().1, indexed, a.end, b.end)?;
                    self.draw_bounds_checked = Some(match self.draw_bounds_checked {
                        Some((pi, pa, pb)) if pi == indexed => {
                            (indexed, pa.max(a.end), pb.max(b.end))
                        }
                        _ => (indexed, a.end, b.end),
                    });
                }
            }
            #[cfg_attr(not(target_os = "macos"), allow(unused_variables))]
            DrawIndirect(h, offset) => {
                self.check_draw_state(&view)?;
                #[cfg(target_os = "macos")]
                self.check_mesh_indirect(*h, *offset)?;
            }
            DrawIndexedIndirect(..)
            | MultiDrawIndirectCount(..)
            | MultiDrawIndexedIndirectCount(..) => {
                #[cfg(target_os = "macos")]
                self.reject_mesh_draw()?;
                self.check_draw_state(&view)?;
            }
            Present { target } => {
                require(
                    !is_transient(view.texture(target.texture())?),
                    "transient present texture; fix: present a non-transient attachment",
                )?;
            }
            _ => {}
        }
        Ok(())
    }

    fn check_draw_state(&mut self, view: &ValidationView<'_, '_>) -> Result<(), String> {
        // Shared validation disallows resource mutations within a render pass.
        if self.draw_state_checked {
            return Ok(());
        }
        #[cfg(all(test, debug_assertions))]
        {
            self.draw_checks[0] += 1;
        }
        let (pass, pipeline) = view.drawing();
        if let (Some(attachment), Some(depth)) = (&pass.depth, &pipeline.depth) {
            let texture = view.attachment(&attachment.view)?;
            require(
                texture.format == depth.format && texture.samples == pipeline.samples,
                "pipeline depth attachment mismatch; fix: match depth format and samples",
            )?;
        }
        let id = self.pipeline.expect("shared draw check");
        let minimums = self.minimums.get(&id).or_else(|| {
            match self.existing.get(&(Kind::RenderPipeline as u32, id)) {
                Some(Object::Pipeline(pipeline)) => Some(&pipeline.minimums),
                _ => None,
            }
        });
        if let Some(minimums) = minimums {
            check_binding_minimums(
                minimums,
                |group| view.group(group),
                "shader binding too small; fix: bind the reflected minimum byte size",
            )?;
        }
        #[cfg(target_os = "macos")]
        if let Some(program) = self.mesh_pipeline(id) {
            check_mesh_bindings(program, self.bound_groups, view)?;
        }
        self.draw_state_checked = true;
        Ok(())
    }

    fn check_compute_state(&mut self, view: &ValidationView<'_, '_>) -> Result<(), String> {
        if self.compute_state_checked {
            return Ok(());
        }
        let id = self
            .compute_pipeline
            .expect("shared compute dispatch check");
        let minimums = self.compute_minimums.get(&id).or_else(|| {
            match self.existing.get(&(Kind::ComputePipeline as u32, id)) {
                Some(Object::ComputePipeline(pipeline)) => Some(&pipeline.minimums),
                _ => None,
            }
        });
        if let Some(minimums) = minimums {
            check_binding_minimums(
                minimums,
                |group| view.compute_group(group),
                "compute shader binding too small; fix: bind the reflected minimum byte size",
            )?;
        }
        self.compute_state_checked = true;
        Ok(())
    }

    fn reflect_compute_pipeline(
        &self,
        view: ValidationView<'_, '_>,
        desc: &ComputePipelineDesc,
        variant: &BakedMetalVariant,
        entry_name: &str,
    ) -> Result<BindingSizes, String> {
        let held = compute::stage(variant, entry_name.as_bytes(), self.mesh_programs)?;
        let [wx, wy, wz] = held.slots.workgroup_size;
        let total = u64::from(wx)
            .saturating_mul(u64::from(wy))
            .saturating_mul(u64::from(wz));
        require(
            wx > 0
                && wy > 0
                && wz > 0
                && wx <= self.max_threads[0]
                && wy <= self.max_threads[1]
                && wz <= self.max_threads[2]
                && total <= self.max_total_threads,
            "Metal compute workgroup_size exceeds device maxTotalThreadsPerThreadgroup or per-axis limit; fix: reduce the shader workgroup size",
        )?;
        reflect_bindings(
            view,
            &desc.layout,
            held.entry.bindings.iter(),
            "baked compute shader binding; fix: match reflected group, binding, kind and Compute visibility",
            |vis, _| vis == Stages::Compute,
        )
    }

    /// Resolves both stages in the variant the pipeline's layouts name, as the executor will
    /// take them, before any command of the frame reaches the driver.
    fn reflect_pipeline(
        view: ValidationView<'_, '_>,
        desc: &PipelineDesc,
        variant: &BakedMetalVariant,
        vertex: &str,
        fragment: Option<&str>,
    ) -> Result<BindingSizes, String> {
        let entry = |name: &str, stage| {
            variant
                .stage(name.as_bytes(), stage)
                .map(|held| held.entry)
                .ok_or_else(|| {
                    let reflected = variant
                        .reflection
                        .entries
                        .iter()
                        .any(|e| e.stage == stage && e.name == name);
                    match (stage, reflected) {
                        (Stages::Vertex, true) => format!(
                            "Metal variant holds no vertex entry `{name}`; fix: supply each input location with its reflected numeric kind"
                        ),
                        (Stages::Vertex, _) => {
                            "baked shader vertex entry; fix: choose a reflected vertex entry".into()
                        }
                        _ => "baked shader fragment entry; fix: choose a reflected fragment entry"
                            .into(),
                    }
                })
        };
        let vertex = entry(vertex, Stages::Vertex)?;
        let fragment = fragment
            .map(|name| entry(name, Stages::Fragment))
            .transpose()?;
        reflect_bindings(
            view,
            &desc.layout,
            vertex
                .bindings
                .iter()
                .chain(fragment.into_iter().flat_map(|e| &e.bindings)),
            "baked shader binding; fix: match reflected group, binding, kind and visibility",
            |vis, needed| vis == needed || vis == Stages::VertexFragment,
        )
    }

    fn draw_bounds(
        &self,
        pipeline: &PipelineDesc,
        indexed: bool,
        end: u32,
        instances: u32,
    ) -> Result<(), String> {
        #[cfg(test)]
        if self.skip_bounds {
            return Ok(());
        }
        if indexed {
            let (format, size) = self.indexed.expect("checked by draw");
            require(
                u64::from(end)
                    .checked_mul(index_bytes(format))
                    .is_some_and(|bytes| bytes <= size),
                "draw index buffer bounds; fix: keep indices inside the bound slice",
            )?;
        }
        for (slot, layout) in pipeline.vertices.iter().enumerate() {
            let (end, reason) = match layout.step {
                VertexStep::Vertex if indexed => continue,
                VertexStep::Vertex => (
                    end,
                    "draw vertex buffer bounds; fix: keep vertices inside the bound slice",
                ),
                VertexStep::Instance => (
                    instances,
                    "draw instance buffer bounds; fix: keep instances inside the bound slice",
                ),
            };
            let bytes = layout
                .attributes
                .iter()
                .try_fold(0, |end, a| {
                    a.offset
                        .checked_add(vertex_bytes(a.format))
                        .map(|next| end.max(next))
                })
                .and_then(|attributes| {
                    u64::from(end - 1)
                        .checked_mul(layout.stride)?
                        .checked_add(attributes)
                });
            let size = self.vertices[slot].expect("validated vertex slot");
            require(bytes.is_some_and(|bytes| bytes <= size), reason)?;
        }
        Ok(())
    }
}

fn reflect_bindings<'a>(
    view: ValidationView<'_, '_>,
    layout: &Handle<PipelineLayout>,
    bindings: impl Iterator<Item = &'a ShaderBindingReflection>,
    reason: &str,
    vis_ok: impl Fn(Stages, Stages) -> bool,
) -> Result<BindingSizes, String> {
    let groups = view.layout(layout)?;
    let mut minimums = Vec::new();
    for binding in bindings {
        if binding.min_binding_size > 0 {
            minimums.push(((binding.group, binding.binding), binding.min_binding_size));
        }
        let group = groups.get(binding.group as usize).ok_or(reason)?;
        let entries = view.bindings(group)?;
        require(
            entries.iter().any(|e| {
                e.binding == binding.binding
                    && binding_kind_compatible(e.kind, binding.kind)
                    && vis_ok(e.visibility, binding.visibility)
            }),
            reason,
        )?;
    }
    Ok(finish_binding_sizes(minimums))
}

fn update_group(groups: &mut [Option<u32>; 8], slot: u32, handle: u32) -> bool {
    match groups.get_mut(slot as usize) {
        Some(entry) if *entry == Some(handle) => false,
        Some(entry) => {
            *entry = Some(handle);
            true
        }
        None => true,
    }
}

fn check_binding_minimums<'a>(
    minimums: &BindingSizes,
    mut lookup: impl FnMut(u32) -> Result<&'a [Binding], String>,
    reason: &str,
) -> Result<(), String> {
    let mut previous = None;
    let mut entries: &[Binding] = &[];
    for &((group, binding), minimum) in minimums.iter() {
        if previous != Some(group) {
            entries = lookup(group)?;
            previous = Some(group);
        }
        require(
            entries.iter().any(|entry| {
                entry.binding == binding
                    && matches!(entry.resource, BindingResource::Buffer(_, _, size) if size >= minimum)
            }),
            reason,
        )?;
    }
    Ok(())
}

#[cfg(target_os = "macos")]
fn check_mesh_bindings(
    program: &MeshProgram,
    bound_groups: u8,
    view: &ValidationView<'_, '_>,
) -> Result<(), String> {
    let mut cached: [Option<&[Binding]>; 8] = [None; 8];
    for bindings in [
        program.object_buffers,
        program.mesh_buffers,
        program.fragment_buffers,
    ] {
        for source in bindings {
            let MeshBuffer::Binding {
                group,
                binding,
                minimum,
            } = *source
            else {
                continue;
            };
            let slot = group as usize;
            if slot >= cached.len() || (bound_groups & (1u8 << slot)) == 0 {
                return Err("missing mesh buffer".into());
            }
            let entries = match cached[slot] {
                Some(entries) => entries,
                None => {
                    let entries = view.group(group)?;
                    cached[slot] = Some(entries);
                    entries
                }
            };
            let Some(BindingResource::Buffer(_, _, size)) = entries
                .iter()
                .find(|entry| entry.binding == binding)
                .map(|entry| &entry.resource)
            else {
                return Err("missing mesh buffer".into());
            };
            if *size < minimum {
                return Err("mesh binding truncated".into());
            }
        }
    }
    Ok(())
}

fn vertex_bytes(format: VertexFormat) -> u64 {
    match format {
        VertexFormat::Float32 | VertexFormat::Uint32 | VertexFormat::Unorm8x4 => 4,
        VertexFormat::Float32x2 => 8,
        VertexFormat::Float32x3 => 12,
        VertexFormat::Float32x4 => 16,
    }
}

fn index_bytes(format: IndexFormat) -> u64 {
    match format {
        IndexFormat::Uint16 => 2,
        IndexFormat::Uint32 => 4,
    }
}

#[cfg(all(test, any(target_os = "macos", target_env = "sim")))]
pub(super) use tests::held_to_the_whole_check;
#[cfg(all(test, any(target_os = "macos", target_env = "sim")))]
#[path = "validation_tests.rs"]
mod tests;

#[cfg(all(test, any(target_os = "macos", target_env = "sim")))]
#[path = "invalidation_tests.rs"]
mod invalidation_tests;

#[cfg(all(test, any(target_os = "macos", target_env = "sim")))]
#[path = "serves_tests.rs"]
mod serves_tests;
