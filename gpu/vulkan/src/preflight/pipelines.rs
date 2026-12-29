//! Texture, render pipeline, compute pipeline, and compute dispatch preflight checks.
use super::limits::{check_compute_workgroup_size, check_transient_texture, vertex_alignment};
use super::{ComputeChecks, Minimums, Preflight, minimums};
use crate::{convert as cv, *};
use ash::vk;

impl Preflight<'_> {
    /// Refuses the storage formats that need `shaderStorageImageExtendedFormats`.
    pub(super) fn writable(&self, format: Option<Format>) -> Result<(), String> {
        if !self.cx.extended_storage && matches!(format, Some(Format::R8Unorm | Format::Rg16Float))
        {
            return Err("Vulkan shaderStorageImageExtendedFormats unavailable; fix: choose a wider storage format".into());
        }
        Ok(())
    }

    pub(super) fn texture(&self, d: &TextureDesc, levels: u32) -> Result<(), String> {
        self.writable(
            d.usage
                .contains(TextureUsage::STORAGE_BINDING)
                .then_some(d.format),
        )?;
        check_transient_texture(d, levels, self.cx.profile.transient_attachments)?;
        let usage = cv::texture_usage(d, self.cx.platform().is_some());
        let format = cv::format(d.format);
        let limits = match cv::image_type(d) {
            vk::ImageType::TYPE_2D => self.formats.images.get(&(format, usage)).copied(),
            volume => self.cx.image_limits(format, usage, volume).ok(),
        }
        .ok_or("Vulkan image format and usage unsupported; fix: choose another format or usage")?;
        if d.size.width > limits.max_extent.width
            || d.size.height > limits.max_extent.height
            || levels > limits.max_mip_levels
            || d.array_layers() > limits.max_array_layers
            || d.depth(0) > limits.max_extent.depth
            || !limits.sample_counts.contains(cv::samples(d.samples))
        {
            return Err(
                "Vulkan image limit exceeded; fix: lower dimensions, layers, mips or samples"
                    .into(),
            );
        }
        // Texel bytes over every level, layer and sample, before any allocation padding.
        let samples = u64::from(cv::samples(d.samples).as_raw());
        let bytes = (0..levels.min(32)).try_fold(0u64, |sum, level| {
            let (w, h) = (
                (d.size.width >> level).max(1),
                (d.size.height >> level).max(1),
            );
            d.format
                .row_bytes(w)
                .checked_mul(
                    u64::from(d.format.block_rows(h)) * u64::from(d.slices(level)) * samples,
                )
                .and_then(|n| n.checked_add(sum))
        });
        if bytes.is_none_or(|n| n > limits.max_resource_size) {
            return Err(format!(
                "Vulkan image exceeds maxResourceSize ({} bytes); fix: lower dimensions, layers, mips or samples",
                limits.max_resource_size
            ));
        }
        if d.usage.contains(TextureUsage::RENDER_ATTACHMENT)
            && !self
                .framebuffer_samples(format)
                .contains(cv::samples(d.samples))
        {
            return Err("Vulkan framebuffer sample count unsupported for this attachment; fix: use a sample count in the device's framebuffer limits".into());
        }
        if d.samples != SampleCount::One && !d.usage.contains(TextureUsage::RENDER_ATTACHMENT) {
            return Err("multisampled image needs attachment usage; fix: use one sample or declare RENDER_ATTACHMENT".into());
        }
        Ok(())
    }

    fn framebuffer_samples(&self, format: vk::Format) -> vk::SampleCountFlags {
        let limits = &self.cx.properties.limits;
        if matches!(format, vk::Format::D32_SFLOAT | vk::Format::D16_UNORM) {
            limits.framebuffer_depth_sample_counts
        } else {
            limits.framebuffer_color_sample_counts
        }
    }

    /// Refuses a target, depth or vertex format without the feature its role needs, and a
    /// sample count outside the framebuffer limits, before any render pass or pipeline exists.
    fn pipeline_formats(&self, desc: &PipelineDesc) -> Result<(), String> {
        use vk::FormatFeatureFlags as F;
        let samples = cv::samples(desc.samples);
        let targets = desc.targets.iter().map(|t| {
            let needs = if t.blend.is_some() {
                F::COLOR_ATTACHMENT | F::COLOR_ATTACHMENT_BLEND
            } else {
                F::COLOR_ATTACHMENT
            };
            (t.format, needs)
        });
        let depth = desc
            .depth
            .iter()
            .map(|d| (d.format, F::DEPTH_STENCIL_ATTACHMENT));
        for (format, needs) in targets.chain(depth) {
            let native = cv::format(format);
            if !self.formats.optimal(native).contains(needs) {
                return Err(format!(
                    "Vulkan format {format:?} lacks {needs:?}; fix: choose another target format or drop blending"
                ));
            }
            if !self.framebuffer_samples(native).contains(samples) {
                return Err("Vulkan framebuffer sample count unsupported for this pipeline; fix: use a sample count in the device's framebuffer limits".into());
            }
        }
        for vertex in &desc.vertices {
            for a in &vertex.attributes {
                let align = vertex_alignment(a.format);
                if !self.formats.features[&cv::vertex(a.format)]
                    .buffer_features
                    .contains(F::VERTEX_BUFFER)
                {
                    return Err(format!(
                        "Vulkan vertex format {:?} unsupported; fix: choose another attribute format",
                        a.format
                    ));
                }
                if a.offset % align != 0 || vertex.stride % align != 0 {
                    return Err(format!(
                        "Vulkan vertex attribute address unaligned; fix: align offset and stride to {align} bytes"
                    ));
                }
            }
        }
        Ok(())
    }

    pub(super) fn pipeline(
        &self,
        desc: &PipelineDesc,
        view: &ValidationView<'_, '_>,
    ) -> Result<Minimums, String> {
        let limits = self.cx.properties.limits;
        self.pipeline_formats(desc)?;
        let shader = self
            .shader(desc.shader.index)
            .ok_or("unknown Vulkan shader module; fix: create it from a registered shader")?;
        if desc.targets.len() > limits.max_color_attachments as usize
            || desc.vertices.len() > limits.max_vertex_input_bindings as usize
        {
            return Err("Vulkan pipeline attachment or vertex binding count exceeded".into());
        }
        if !self.cx.profile.independent_blend
            && desc
                .targets
                .windows(2)
                .any(|w| w[0].blend != w[1].blend || w[0].write_mask != w[1].write_mask)
        {
            return Err("Vulkan independent blending unavailable; fix: use the same blend and mask for every target".into());
        }
        let groups = view.layout(&desc.layout)?;
        let mut entries = Vec::new();
        let mut stages = Vec::new();
        for (stage, range) in [
            (Stages::Vertex, Some(desc.vertex_entry)),
            (Stages::Fragment, desc.fragment_entry),
        ] {
            let Some(range) = range else { continue };
            let name = arena(self.frame, range)?;
            if name.contains(&0) {
                return Err("Vulkan entry contains a null byte".into());
            }
            let (entry, interface) = shader.artifact.render_entry(stage, name, &desc.vertices)?;
            stages.push(interface);
            for b in &entry.bindings {
                let found = match groups.get(b.group as usize) {
                    Some(g) => view.bindings(g)?.iter().find(|e| e.binding == b.binding),
                    None => None,
                };
                if !found.is_some_and(|e| {
                    exact_gpu_manifest::binding_kind_compatible(e.kind, b.kind)
                        && (e.visibility == stage || e.visibility == Stages::VertexFragment)
                }) {
                    return Err("Vulkan shader binding mismatch; fix: match the reflected slot, type and stage".into());
                }
            }
            entries.push(entry);
        }
        let l = &self.cx.properties.limits;
        let bounds = [
            l.max_vertex_output_components,
            l.max_fragment_input_components,
            l.max_fragment_output_attachments,
        ];
        stages[0].pair(stages.get(1).copied(), bounds, desc.targets.len())?;
        for vertex in &desc.vertices {
            if vertex.stride > u64::from(limits.max_vertex_input_binding_stride) {
                return Err("Vulkan vertex stride limit; fix: reduce stride".into());
            }
            for a in &vertex.attributes {
                if a.offset > u64::from(limits.max_vertex_input_attribute_offset)
                    || a.location >= limits.max_vertex_input_attributes
                {
                    return Err(
                        "Vulkan vertex attribute limit; fix: use supported locations and offsets"
                            .into(),
                    );
                }
            }
        }
        Ok(minimums(&entries))
    }

    pub(super) fn compute_pipeline(
        &self,
        desc: &ComputePipelineDesc,
        view: &ValidationView<'_, '_>,
    ) -> Result<Rc<ComputeChecks>, String> {
        let limits = &self.cx.properties.limits;
        let shader = self
            .shader(desc.shader.index)
            .ok_or("unknown Vulkan shader module; fix: create it from a registered shader")?;
        let name = arena(self.frame, desc.entry)?;
        if name.contains(&0) {
            return Err("Vulkan compute entry contains a null byte".into());
        }
        let reflected = &shader.artifact.reflection.entries;
        let position = reflected
            .iter()
            .position(|e| e.stage == Stages::Compute && e.name.as_bytes() == name)
            .ok_or("Vulkan compute shader entry mismatch; fix: name a baked compute entry")?;
        let local_size = shader.compute_checks[position].as_ref().ok_or(
            "Vulkan compute shader missing OpExecutionMode LocalSize; fix: rebake compute shader",
        )?.local_size;
        check_compute_workgroup_size(local_size, limits)?;
        // Validate the same module that staging will submit, including its
        // reflected buffer sizes. The portable dispatch still defines the grid.
        let position = if let Some(replacement) = self
            .cx
            .mesh_selection()
            .and_then(|s| s.producer(shader.artifact.reflection.key, name))
        {
            let i = reflected
                .iter()
                .position(|e| e.stage == Stages::Compute && e.name.as_bytes() == replacement)
                .ok_or("missing replacement compute shader")?;
            if shader.compute_checks[i].as_ref().map(|c| c.local_size) != Some(local_size) {
                return Err("mesh producer workgroup size differs from the portable entry".into());
            }
            i
        } else {
            position
        };
        let entry = &reflected[position];
        let groups = view.layout(&desc.layout)?;
        for b in &entry.bindings {
            let found = match groups.get(b.group as usize) {
                Some(g) => view.bindings(g)?.iter().find(|e| e.binding == b.binding),
                None => None,
            };
            if !found.is_some_and(|e| {
                exact_gpu_manifest::binding_kind_compatible(e.kind, b.kind)
                    && e.visibility == Stages::Compute
            }) {
                return Err(
                    "Vulkan compute shader binding mismatch; fix: match the reflected slot, kind and Compute stage"
                        .into(),
                );
            }
        }
        Ok(shader.compute_checks[position]
            .as_ref()
            .expect("validated compute entry")
            .clone())
    }

    pub(super) fn check_compute_dispatch(
        &mut self,
        view: &ValidationView<'_, '_>,
    ) -> Result<(), String> {
        if self.compute_checked {
            return Ok(());
        }
        let index = self.compute_pipeline.ok_or("validated compute pipeline")?;
        let checks = self
            .compute_checks(index)
            .ok_or("missing compute pipeline checks")?;
        for (&(group, slot), &minimum) in &checks.minimums {
            let size = view
                .compute_group(group)?
                .iter()
                .find_map(|b| match b.resource {
                    BindingResource::Buffer(_, _, size) if b.binding == slot => Some(size),
                    _ => None,
                });
            if size.is_none_or(|size| size < minimum) {
                return Err(
                    "Vulkan compute shader buffer binding too small; fix: bind the reflected minimum bytes"
                        .into(),
                );
            }
        }
        if let Some(pairs) = &checks.pairs {
            let binding = |(group, slot)| {
                view.compute_group(group)?
                    .iter()
                    .find(|b| b.binding == slot)
                    .map(|b| &b.resource)
                    .ok_or_else(|| "missing sampled image binding".to_owned())
            };
            for &(image, sampler) in pairs {
                let BindingResource::Sampler(s) = binding(sampler)? else {
                    return Err("expected a sampler for the sampled image".into());
                };
                if self.sampler(s.index) == (false, true) {
                    for v in binding(image)?.sampled_views() {
                        let format = view.attachment(v)?.format;
                        if !self.filterable(format) {
                            return Err(Self::filter_error(format));
                        }
                    }
                }
            }
        } else {
            self.sampling(&view.dispatching().layout, view, |slot| {
                view.compute_group(slot)
            })?;
        }
        self.compute_checked = true;
        Ok(())
    }
}
