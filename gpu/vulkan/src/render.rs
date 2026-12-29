use crate::{convert as cv, ffi, hazards::*, resources::Resources, slots::Slots, *};
use ash::vk;

/// Encodes the pass whose commands begin `rest`, and returns how many precede its end.
pub(super) fn pass(
    encoder: &ffi::Encoder,
    access: &mut Accesses<'_>,
    r: &Resources<'_>,
    desc: &PassDesc,
    rest: &[Command],
    passes: &mut legacy::Passes<'_>,
    count: &mut Counters,
) -> Result<usize, ffi::Error> {
    lap!(encoder.cx, Record);
    let view = desc
        .colors
        .first()
        .map(|a| a.view)
        .or_else(|| desc.depth.as_ref().map(|a| a.view))
        .expect("preflight refused an empty pass");
    let first_view = r.view(view.index);
    let target = &first_view.desc;
    let size = first_view.mip_size();
    let legacy = encoder.cx.profile.rendering == Path::Legacy;
    // Contents a discarding store left undefined read as zero, as on the reference.
    let loaded = desc
        .colors
        .iter()
        .filter(|c| matches!(c.load, ColorLoad::Load));
    let depth = desc
        .depth
        .iter()
        .filter(|d| matches!(d.load, DepthLoad::Load));
    let attachments = loaded
        .map(|c| c.view)
        .chain(depth.map(|d| d.view))
        .map(|h| {
            let view = r.view(h.index);
            (
                view.texture_index,
                r.texture(view.texture_index),
                view.base_mip,
                1,
                1,
            )
        });
    let reads = desc.reads.iter().map(|h| {
        let image = r.texture(h.index);
        (h.index, image, 0, image.levels, image.desc.array_layers())
    });
    for (id, image, base_mip, levels, layers) in attachments.chain(reads) {
        access.define(
            encoder,
            count,
            id,
            image,
            image.range(base_mip, levels, 0, layers),
        );
    }
    let mut declared_reads: BTreeMap<_, _> = desc
        .reads
        .iter()
        .map(|h| (h.index, Stage::empty()))
        .collect();
    let mut attachment = |view: &resources::View, texture: u32, layout, scope| {
        let image = r.texture(texture);
        access.image(
            texture,
            image,
            image.range(view.base_mip, 1, 0, 1),
            layout,
            scope,
            true,
        );
        (
            vk::RenderingAttachmentInfo::default()
                .image_view(view.attachment())
                .image_layout(layout),
            cv::format(image.desc.format),
        )
    };
    let mut colors = Vec::new();
    let mut formats = Vec::new();
    for color in &desc.colors {
        let view = r.view(color.view.index);
        let layout = Layout::COLOR_ATTACHMENT_OPTIMAL;
        let (info, format) = attachment(view, view.texture_index, layout, COLOR);
        let mut info = info.store_op(cv::store(color.store));
        info = match color.load {
            ColorLoad::Load => info.load_op(vk::AttachmentLoadOp::LOAD),
            ColorLoad::Clear(v) => {
                info.load_op(vk::AttachmentLoadOp::CLEAR)
                    .clear_value(vk::ClearValue {
                        color: vk::ClearColorValue {
                            float32: v.map(Scalar::value),
                        },
                    })
            }
        };
        if let Some(h) = color.resolve {
            let target = r.view(h.index);
            let _ = attachment(target, target.texture_index, layout, COLOR);
            info = info
                .resolve_image_view(target.attachment())
                .resolve_image_layout(layout)
                .resolve_mode(vk::ResolveModeFlags::AVERAGE);
        }
        colors.push(info);
        if legacy {
            formats.push((format, view.id, color.resolve.map(|h| r.view(h.index).id)));
        }
    }
    let depth = desc.depth.as_ref().map(|depth| {
        let view = r.view(depth.view.index);
        let (info, format) = attachment(
            view,
            view.texture_index,
            Layout::DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            DEPTH,
        );
        let info = info.store_op(cv::store(depth.store));
        let info = match depth.load {
            DepthLoad::Load => info.load_op(vk::AttachmentLoadOp::LOAD),
            DepthLoad::Clear(value) => {
                info.load_op(vk::AttachmentLoadOp::CLEAR)
                    .clear_value(vk::ClearValue {
                        depth_stencil: vk::ClearDepthStencilValue {
                            depth: value.value(),
                            stencil: 0,
                        },
                    })
            }
        };
        (info, format)
    });

    // Rendering has only reads of buffers. Collect their scopes before beginning the pass,
    // in the walk that finds its end.
    let mut buffers = resources::FxSet::default();
    let mut groups = resources::FxMap::default();
    let mut last_group = None;
    let mut mesh = false;
    let mut end = None;
    for (i, c) in rest.iter().enumerate() {
        let (h, range, stages, flags) = match c {
            Command::EndRenderPass => {
                end = Some(i);
                break;
            }
            Command::SetPipeline(h) => {
                mesh = r.pipeline(h.index).mesh;
                continue;
            }
            // An unsized binding reaches the end of the buffer.
            Command::SetVertexBuffer(_, h, o, _) => (
                h,
                *o..r.buffer(h.index).size,
                Stage::VERTEX_ATTRIBUTE_INPUT,
                Access::VERTEX_ATTRIBUTE_READ,
            ),
            Command::SetIndexBuffer(h, _, o, s) => {
                (h, *o..*o + *s, Stage::INDEX_INPUT, Access::INDEX_READ)
            }
            Command::DrawIndirect(h, o) | Command::DrawIndexedIndirect(h, o) => {
                let range = match c {
                    Command::DrawIndirect(..) if mesh => {
                        let start = *o
                            + encoder
                                .cx
                                .mesh_program()
                                .expect("mesh pipeline")
                                .grid_offset;
                        start..start + 12
                    }
                    Command::DrawIndirect(..) => *o..*o + 16,
                    _ => *o..*o + 20,
                };
                (
                    h,
                    range,
                    Stage::DRAW_INDIRECT,
                    Access::INDIRECT_COMMAND_READ,
                )
            }
            Command::MultiDrawIndirectCount(h, o, counter, offset, max)
            | Command::MultiDrawIndexedIndirectCount(h, o, counter, offset, max) => {
                let stage = Stage::DRAW_INDIRECT;
                let flag = Access::INDIRECT_COMMAND_READ;
                let count = *offset..*offset + 4;
                if buffers.insert((counter.index, count.clone(), stage.as_raw(), flag.as_raw())) {
                    access.buffer(
                        counter.index,
                        r.buffer(counter.index),
                        count,
                        Scope(stage, flag),
                        false,
                    );
                }
                let stride = if matches!(c, Command::MultiDrawIndexedIndirectCount(..)) {
                    20
                } else {
                    16
                };
                (h, *o..*o + u64::from(*max) * stride, stage, flag)
            }
            Command::SetBindGroup(_, h) | Command::SetBindGroupOffsets(_, h, _) => {
                let tuple = match c {
                    Command::SetBindGroupOffsets(_, _, offsets) => offsets.as_slice(),
                    _ => &[],
                };
                let last = last_group.replace((h.index, tuple));
                if last.is_some_and(|last| last.0 == h.index && same_offsets(last.1, tuple)) {
                    continue;
                }
                let group = match groups.entry(h.index) {
                    std::collections::hash_map::Entry::Vacant(entry) => {
                        count.group_lookups(1);
                        *entry.insert(r.group(h.index))
                    }
                    std::collections::hash_map::Entry::Occupied(entry) => {
                        let group = *entry.get();
                        if group.offsets(c).is_empty() {
                            continue;
                        }
                        group
                    }
                };
                for (id, range, scope, _) in group.buffer_ranges(group.offsets(c)) {
                    // An unused group may still name a destroyed buffer. Shared draw
                    // validation checks every binding of each group that a draw reads.
                    if buffers.insert((id, range.clone(), scope.0.as_raw(), scope.1.as_raw()))
                        && let Some(Object::Buffer(b)) = r.get(Kind::Buffer, id)
                    {
                        access.buffer(id, b, range, scope, false);
                    }
                }
                for image in &group.images {
                    if let Some(read) = declared_reads.get_mut(&image.texture) {
                        *read |= image.stages;
                    }
                }
                continue;
            }
            _ => continue,
        };
        if buffers.insert((h.index, range.clone(), stages.as_raw(), flags.as_raw())) {
            access.buffer(
                h.index,
                r.buffer(h.index),
                range,
                Scope(stages, flags),
                false,
            );
        }
    }
    let commands = &rest[..end.expect("validated closed pass")];
    for (id, stages) in declared_reads {
        let image = r.texture(id);
        let stages = if stages.is_empty() {
            SHADER_STAGES
        } else {
            stages
        };
        access.image(
            id,
            image,
            image.range(0, image.levels, 0, image.desc.array_layers()),
            Layout::SHADER_READ_ONLY_OPTIMAL,
            Scope(stages, Access::SHADER_SAMPLED_READ),
            false,
        );
    }
    access.flush(encoder, count);
    let area = rect(0, 0, size.width, size.height);
    lap!(encoder.cx, Scopes);
    if legacy {
        passes.begin(
            encoder,
            area,
            colors.into_iter().zip(formats),
            depth
                .as_ref()
                .zip(desc.depth.as_ref().map(|d| r.view(d.view.index).id)),
            cv::samples(target.samples),
            count,
        )?;
    } else {
        let mut info = vk::RenderingInfo::default()
            .render_area(area)
            .layer_count(1)
            .color_attachments(&colors);
        if let Some((d, _)) = &depth {
            info = info.depth_attachment(d);
        }
        encoder.start_pass(&info);
    }
    count.passes(1);
    encoder.viewport(viewport(
        0.,
        0.,
        size.width as f32,
        size.height as f32,
        0.,
        1.,
    ));
    encoder.scissor(area);
    lap!(encoder.cx, PassBegin);
    let mut state = RenderState::default();
    for c in commands {
        state.command(encoder, r, &groups, c, count);
    }
    lap!(encoder.cx, Commands);
    encoder.end_pass();
    lap!(encoder.cx, PassEnd);
    for color in &desc.colors {
        let view = r.view(color.view.index);
        access.stored(
            view.texture_index,
            r.texture(view.texture_index),
            view.base_mip,
            color.store == Store::Store,
        );
        if let Some(h) = color.resolve {
            let target = r.view(h.index);
            access.stored(
                target.texture_index,
                r.texture(target.texture_index),
                target.base_mip,
                true,
            );
        }
    }
    if let Some(depth) = &desc.depth {
        let view = r.view(depth.view.index);
        access.stored(
            view.texture_index,
            r.texture(view.texture_index),
            view.base_mip,
            depth.store == Store::Store,
        );
    }
    Ok(commands.len())
}

/// Whether two lists of dynamic offsets are equal, without comparing the bytes of empty
/// ones. An empty list has no mapped address, and glibc's AVX-512 `memcmp` still loads from
/// it under a mask, which takes about 100 ns; a draw compares its groups' offsets twice.
fn same_offsets(a: &[u32], b: &[u32]) -> bool {
    a.len() == b.len() && (a.is_empty() || a == b)
}

fn rect(x: u32, y: u32, width: u32, height: u32) -> vk::Rect2D {
    vk::Rect2D {
        offset: vk::Offset2D {
            x: x as i32,
            y: y as i32,
        },
        extent: vk::Extent2D { width, height },
    }
}

fn viewport(
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    min_depth: f32,
    max_depth: f32,
) -> vk::Viewport {
    vk::Viewport {
        x,
        y: y + height,
        width,
        height: -height,
        min_depth,
        max_depth,
    }
}

/// What a draw reads of its pipeline.
#[derive(Clone, Copy)]
struct Bound {
    mesh: bool,
    index: u32,
    layout: vk::PipelineLayout,
    groups: u32,
    constant: bool,
}

/// Binds only what changed; the preflight has checked every command.
#[derive(Default)]
struct RenderState<'a> {
    pipeline: Option<Bound>,
    /// Each slot's group and descriptor set, and whether the command buffer lacks it.
    groups: Slots<(u32, vk::DescriptorSet, &'a [u32], bool)>,
    unbound_groups: bool,
    layout: Option<vk::PipelineLayout>,
    vertices: Slots<(u32, u64, u64)>,
    index: Option<(u32, IndexFormat, u64, u64)>,
    /// The pass's blend constant, zero at its start, and whether the command buffer holds it.
    constant: [f32; 4],
    constant_set: bool,
}

impl<'a> RenderState<'a> {
    fn command(
        &mut self,
        encoder: &ffi::Encoder,
        r: &Resources<'_>,
        groups: &resources::FxMap<u32, &'a Rc<resources::Group>>,
        c: &'a Command,
        count: &mut Counters,
    ) {
        use Command::*;
        match c {
            SetPipeline(h) if self.pipeline.is_none_or(|p| p.index != h.index) => {
                let p = r.pipeline(h.index);
                encoder.bind_pipeline(p.raw.raw);
                count.pipeline_binds(1);
                self.pipeline = Some(Bound {
                    mesh: p.mesh,
                    index: h.index,
                    layout: p.layout.raw.raw,
                    groups: p.groups() as u32,
                    constant: p.constant,
                });
                // A pipeline with a static blend constant leaves the dynamic one undefined.
                self.constant_set &= p.constant;
            }
            SetBindGroup(slot, h) | SetBindGroupOffsets(slot, h, _) => {
                let group = groups[&h.index];
                let offsets = group.offsets(c);
                if self
                    .groups
                    .get(*slot)
                    .is_none_or(|g| g.0 != h.index || !same_offsets(g.2, offsets))
                {
                    self.groups.set(*slot, (h.index, group.set, offsets, true));
                    self.unbound_groups = true;
                }
            }
            SetVertexBuffer(slot, h, offset, size) => {
                if self.vertices.set(*slot, (h.index, *offset, *size)) {
                    encoder.bind_vertex(*slot, r.buffer(h.index), *offset, *size);
                    count.vertex_binds(1);
                }
            }
            SetIndexBuffer(h, kind, offset, size) => {
                let value = (h.index, *kind, *offset, *size);
                if self.index.replace(value) != Some(value) {
                    encoder.bind_index(r.buffer(h.index), cv::index(*kind), *offset, *size);
                    count.index_binds(1);
                }
            }
            SetScissor(s) => encoder.scissor(rect(s.x, s.y, s.width, s.height)),
            SetBlendConstant(k) => {
                self.constant = [k.red, k.green, k.blue, k.alpha].map(|c| c.value());
                self.constant_set = false;
            }
            SetViewport(v) => encoder.viewport(viewport(
                v.x.value(),
                v.y.value(),
                v.width.value(),
                v.height.value(),
                v.min_depth.value(),
                v.max_depth.value(),
            )),
            Draw(..)
            | DrawIndexed(..)
            | DrawIndirect(..)
            | DrawIndexedIndirect(..)
            | MultiDrawIndirectCount(..)
            | MultiDrawIndexedIndirectCount(..) => {
                let pipeline = self.pipeline.expect("validated pipeline");
                if pipeline.constant && !self.constant_set {
                    encoder.blend_constants(self.constant);
                    self.constant_set = true;
                }
                let layout = pipeline.layout;
                // Another layout unbinds every set. A set beyond this layout's groups stays
                // marked, and is read only under a layout that marks them all.
                let all = self.layout.replace(layout) != Some(layout);
                #[cfg(test)]
                if !encoder.cx.laps.product.get() {
                    crate::model::sampling((0..pipeline.groups).map(|slot| {
                        let (group, ..) = self.groups.get(slot).expect("validated group");
                        groups[&group].as_ref()
                    }));
                }
                if all || self.unbound_groups {
                    for slot in 0..pipeline.groups {
                        let (group, set, offsets, unbound) =
                            self.groups.get(slot).expect("validated group");
                        if all || unbound {
                            encoder.bind_set(layout, slot, set, offsets);
                            count.descriptor_binds(1);
                            self.groups.set(slot, (group, set, offsets, false));
                        }
                    }
                    self.unbound_groups = false;
                }
                match c {
                    Draw(s, instances) => {
                        encoder.draw(s, instances);
                        count.draw_vertices(u64::from(s.end - s.start));
                        count.draw_instances(u64::from(instances.end - instances.start));
                    }
                    DrawIndexed(s, base, instances) => {
                        encoder.draw_indexed(s, *base, instances);
                        count.draw_indices(u64::from(s.end - s.start));
                        count.draw_instances(u64::from(instances.end - instances.start));
                    }
                    MultiDrawIndirectCount(h, o, counter, co, max)
                    | MultiDrawIndexedIndirectCount(h, o, counter, co, max) => encoder
                        .draw_counted(
                            r.buffer(h.index),
                            *o,
                            r.buffer(counter.index),
                            *co,
                            *max,
                            matches!(c, MultiDrawIndexedIndirectCount(..)),
                        ),
                    DrawIndirect(h, o) if pipeline.mesh => {
                        let offset = encoder
                            .cx
                            .mesh_program()
                            .expect("mesh pipeline")
                            .grid_offset;
                        encoder.draw_mesh(r.buffer(h.index), *o + offset);
                    }
                    DrawIndirect(h, o) | DrawIndexedIndirect(h, o) => {
                        encoder.draw_indirect(
                            r.buffer(h.index),
                            *o,
                            matches!(c, DrawIndexedIndirect(..)),
                        );
                    }
                    _ => unreachable!("draw commands only"),
                }
                count.draws(1);
            }
            SetPipeline(_) => {}
            _ => unreachable!("validated pass command"),
        }
    }
}
