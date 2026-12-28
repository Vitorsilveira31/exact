//! Vulkan compute pass encoding and per-dispatch hazard barriers (LLP 1232.002 D4).
use crate::{ffi, hazards::*, resources::Resources, *};
use ash::vk;

/// Encodes the compute pass whose commands begin `rest`, and returns how many precede `EndComputePass`.
pub(super) fn pass(
    encoder: &ffi::Encoder,
    access: &mut Accesses<'_>,
    r: &Resources<'_>,
    desc: &ComputePassDesc,
    rest: &[Command],
    count: &mut Counters,
) -> Result<usize, ffi::Error> {
    lap!(encoder.cx, Record);
    let mut reads = desc.reads.iter();
    let mut pipeline: Option<(u32, &resources::ComputeState)> = None;
    let mut groups = BTreeMap::<u32, u32>::new();
    let mut bound = BTreeMap::<u32, (vk::PipelineLayout, vk::DescriptorSet)>::new();
    // Storage views span one mip and all its layers. Aliases in the same dispatch
    // share one access, even if they come from different groups or view handles.
    let mut writes = BTreeMap::new();

    for (i, c) in rest.iter().enumerate() {
        match c {
            Command::EndComputePass => {
                count.passes(1);
                return Ok(i);
            }
            Command::SetComputePipeline(h) => {
                if pipeline.is_none_or(|(id, _)| id != h.index) {
                    let p = r.compute_pipeline(h.index);
                    encoder.bind_compute_pipeline(p.raw.raw);
                    count.pipeline_binds(1);
                    pipeline = Some((h.index, p));
                }
            }
            Command::SetComputeBindGroup(slot, h) => {
                groups.insert(*slot, h.index);
                count.group_lookups(1);
            }
            Command::DispatchWorkgroups(..) | Command::DispatchWorkgroupsIndirect(..) => {
                // Prepare sampled reads once, on the first dispatch.
                for view_handle in reads.by_ref() {
                    let view = r.view(view_handle.index);
                    let image = r.texture(view.texture_index);
                    let range =
                        image.range(view.base_mip, view.mip_count, 0, image.desc.array_layers());
                    access.define(encoder, count, view.texture_index, image, range);
                    access.image(
                        view.texture_index,
                        image,
                        range,
                        Layout::SHADER_READ_ONLY_OPTIMAL,
                        COMPUTE_SAMPLED,
                        false,
                    );
                }
                let (_, p) = pipeline.expect("validated compute pipeline");
                for slot in 0..p.groups() as u32 {
                    let group = r.group(groups[&slot]);
                    for (buf_id, range, scope, write) in &group.buffers {
                        access.buffer(*buf_id, r.buffer(*buf_id), range.clone(), *scope, *write);
                    }
                    // Pass declarations bound what may be written. Only a dispatch
                    // using the view needs a transition or a dependency on a prior write.
                    for img in &group.images {
                        if !img.storage {
                            continue;
                        }
                        let prior = writes.insert((img.texture, img.base_mip), i);
                        if prior == Some(i) {
                            continue;
                        }
                        let image = r.texture(img.texture);
                        let range =
                            image.range(img.base_mip, img.mip_count, 0, image.desc.array_layers());
                        if prior.is_none() {
                            access.define(encoder, count, img.texture, image, range);
                        }
                        access.image(
                            img.texture,
                            image,
                            range,
                            Layout::GENERAL,
                            if image.desc.format.is_atomic_image() {
                                COMPUTE_STORAGE_RW
                            } else {
                                COMPUTE_STORAGE_WRITE
                            },
                            true,
                        );
                    }
                }
                if let Command::DispatchWorkgroupsIndirect(buf, offset) = c {
                    access.buffer(
                        buf.index,
                        r.buffer(buf.index),
                        *offset..*offset + 12,
                        Scope(Stage::DRAW_INDIRECT, Access::INDIRECT_COMMAND_READ),
                        false,
                    );
                }
                access.flush(encoder, count);
                for slot in 0..p.groups() as u32 {
                    let group = r.group(groups[&slot]);
                    let key = (p.layout.raw.raw, group.set);
                    if bound.get(&slot) != Some(&key) {
                        encoder.bind_compute_group(p.layout.raw.raw, slot, group.set);
                        bound.insert(slot, key);
                        count.descriptor_binds(1);
                    }
                }
                match c {
                    Command::DispatchWorkgroups(x, y, z) => encoder.dispatch(*x, *y, *z),
                    Command::DispatchWorkgroupsIndirect(buf, offset) => {
                        encoder.dispatch_indirect(r.buffer(buf.index), *offset);
                    }
                    _ => unreachable!(),
                }
                count.draws(1);
            }
            _ => unreachable!("validated compute pass"),
        }
    }
    unreachable!("validated closed compute pass")
}
