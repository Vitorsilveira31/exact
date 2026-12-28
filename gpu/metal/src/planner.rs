//! Queue joins use physical resources. Different views and slices can alias.
use super::*;

#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Debug)]
enum Resource {
    Texture(u32),
    Buffer(usize),
}

fn buffer(b: &Obj<dyn MTLBuffer>) -> Resource {
    Resource::Buffer(Retained::as_ptr(b) as usize)
}

#[derive(Default)]
struct Access {
    reads: Vec<Resource>,
    writes: Vec<Resource>,
}

impl Access {
    fn compact(&mut self) {
        // Long compute passes often bind the same scratch buffers on every
        // dispatch. Keep small lists linear and avoid a second allocation.
        for resources in [&mut self.reads, &mut self.writes] {
            if resources.len() > 8 {
                resources.sort_unstable();
                resources.dedup();
            }
        }
    }

    fn conflicts(&self, other: &Self) -> bool {
        self.writes
            .iter()
            .any(|r| other.reads.contains(r) || other.writes.contains(r))
            || other.writes.iter().any(|r| self.reads.contains(r))
    }

    fn pass(&mut self, header: &Command, body: &[Command], r: &Resources) {
        let texture = |v: &Handle<TextureView>| Resource::Texture(r.view_data(v.index).texture);
        match header {
            Command::BeginComputePass(p) => {
                self.reads.extend(p.reads.iter().map(texture));
                self.writes.extend(p.writes.iter().map(texture));
            }
            Command::BeginRenderPass(p) => {
                self.reads
                    .extend(p.reads.iter().map(|h| Resource::Texture(h.index)));
                for a in &p.colors {
                    self.writes.push(texture(&a.view));
                    self.writes.extend(a.resolve.iter().map(texture));
                }
                self.writes.extend(p.depth.iter().map(|a| texture(&a.view)));
            }
            _ => unreachable!(),
        }
        let mut groups = [None; 8];
        let mut pipeline = None;
        for command in body {
            use Command::*;
            match command {
                SetComputePipeline(h) => pipeline = Some(r.compute_pipeline(h.index)),
                SetComputeBindGroup(slot, h) | SetComputeBindGroupOffsets(slot, h, _) => {
                    groups[*slot as usize] = Some(r.group(h.index))
                }
                DispatchWorkgroups(..) | DispatchWorkgroupsIndirect(..) => {
                    if let DispatchWorkgroupsIndirect(h, _) = command {
                        self.reads.push(buffer(r.buffer(h.index)));
                    }
                    let p = pipeline.expect("validated compute pipeline");
                    for &(group, binding, write) in &p.buffers {
                        let entries = groups[group as usize].expect("validated compute group");
                        let Bound::Buffer(b, ..) = render::find_binding(entries, binding) else {
                            unreachable!("validated buffer binding")
                        };
                        if write {
                            self.writes.push(buffer(b));
                        } else {
                            self.reads.push(buffer(b));
                        }
                    }
                }
                SetBindGroup(_, h) | SetBindGroupOffsets(_, h, _) => {
                    for (_, bound) in &**r.group(h.index) {
                        if let Bound::Buffer(b, ..) = bound {
                            self.reads.push(buffer(b));
                        }
                    }
                }
                MultiDrawIndirectCount(h, _, count, ..)
                | MultiDrawIndexedIndirectCount(h, _, count, ..) => {
                    self.reads.push(buffer(r.buffer(h.index)));
                    self.reads.push(buffer(r.buffer(count.index)));
                }
                SetIndexBuffer(h, ..)
                | SetVertexBuffer(_, h, ..)
                | DrawIndirect(h, _)
                | DrawIndexedIndirect(h, _) => self.reads.push(buffer(r.buffer(h.index))),
                _ => {}
            }
        }
        self.compact();
    }
}

#[derive(Clone)]
pub(super) enum Selection {
    Entries(fn(&str) -> bool),
    Passes(std::collections::BTreeSet<u32>),
}

pub(super) fn eligible(pass: u32, body: &[Command], r: &Resources, policy: &Selection) -> bool {
    let select = match policy {
        Selection::Passes(ids) => {
            return ids.contains(&pass)
                && body
                    .iter()
                    .any(|c| matches!(c, Command::SetComputePipeline(_)));
        }
        Selection::Entries(select) => select,
    };
    let mut selected = false;
    for cmd in body {
        if let Command::SetComputePipeline(h) = cmd {
            if !select(&r.compute_pipeline(h.index).slots.entry_wgsl) {
                return false;
            }
            selected = true;
        }
    }
    selected
}

// Return the number of independent commands the primary queue can encode
// before joining. Only fork when at least one other pass can run. Compare
// transfers by resource so unrelated uploads do not serialize the queues.
pub(super) fn overlap(
    header: &Command,
    body: &[Command],
    following: &[Command],
    r: &Resources,
) -> usize {
    let mut side = Access::default();
    side.pass(header, body, r);
    // Different handles may refer to the same IOSurface. Keep such passes on
    // the primary queue because texture indices cannot prove independence.
    if side
        .reads
        .iter()
        .chain(&side.writes)
        .any(|resource| matches!(resource, Resource::Texture(i) if r.texture(*i).layer_backed))
    {
        return 0;
    }
    let mut main = Access::default();
    let mut rest = following;
    let mut independent_pass = false;
    while let [next, tail @ ..] = rest {
        use Command::*;
        main.reads.clear();
        main.writes.clear();
        let mut after = tail;
        match next {
            BeginComputePass(_) | BeginRenderPass(_) => {
                let end = tail
                    .iter()
                    .position(|c| matches!(c, EndComputePass | EndRenderPass))
                    .expect("validated pass");
                main.pass(next, &tail[..end], r);
                after = &tail[end + 1..];
            }
            WriteBuffer { buffer: h, .. } => main.writes.push(buffer(r.buffer(h.index))),
            ReadBuffer { buffer: h, .. } => main.reads.push(buffer(r.buffer(h.index))),
            WriteTexture(h, ..) | WriteTextureMip(h, ..) => {
                main.writes.push(Resource::Texture(h.index))
            }
            ReadTexture { texture, .. } => main.reads.push(Resource::Texture(texture.index)),
            CopyTexture { source, target, .. } => {
                main.reads.push(Resource::Texture(source.index));
                main.writes.push(Resource::Texture(target.index));
            }
            CopyBlocks { source, target } | CopyBlockRegion { source, target, .. } => {
                main.reads.push(buffer(r.buffer(source.index)));
                main.writes.push(Resource::Texture(target.index));
            }
            _ => break,
        }
        if side.conflicts(&main) {
            break;
        }
        independent_pass |= matches!(next, BeginComputePass(_) | BeginRenderPass(_));
        rest = after;
    }
    if independent_pass {
        following.len() - rest.len()
    } else {
        0
    }
}

/// Extend an untimed primary encoder up to the next potential queue fork.
pub(super) fn batch_end(
    commands: &[Command],
    mut end: usize,
    r: &Resources,
    select: Option<&Selection>,
    discarded: &[(u32, u32)],
) -> usize {
    while let [Command::BeginComputePass(pass), tail @ ..] = &commands[end + 1..] {
        // A read or write of discarded contents needs a defining clear
        // outside this encoder. Unrelated attachments can stay discarded.
        if !discarded.is_empty()
            && pass.reads.iter().chain(&pass.writes).any(|h| {
                let view = r.view_data(h.index);
                let mips = view.base_mip..view.base_mip.saturating_add(view.mip_count);
                discarded
                    .iter()
                    .any(|(texture, mip)| *texture == view.texture && mips.contains(mip))
            })
        {
            break;
        }
        let next = tail
            .iter()
            .position(|c| matches!(c, Command::EndComputePass))
            .expect("validated compute pass");
        if select.is_some_and(|f| eligible(pass.pass, &tail[..next], r, f)) {
            break;
        }
        end += next + 2;
    }
    end
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn repeated_dispatches_preserve_distinct_accesses() {
        let mut access = Access {
            reads: [Resource::Buffer(7), Resource::Texture(7)].repeat(160),
            writes: [Resource::Buffer(7), Resource::Buffer(8)].repeat(160),
        };
        access.compact();
        assert_eq!(access.reads.len(), 2);
        assert_eq!(access.writes.len(), 2);
        assert!(access.conflicts(&Access {
            reads: vec![Resource::Buffer(8)],
            ..Default::default()
        }));
        assert!(!access.conflicts(&Access {
            reads: vec![Resource::Texture(7)],
            ..Default::default()
        }));
    }

    #[test]
    fn shared_reads_overlap_but_either_writer_joins() {
        for resource in [Resource::Texture(7), Resource::Buffer(7)] {
            let read = Access {
                reads: vec![resource],
                writes: vec![],
            };
            let write = Access {
                reads: vec![],
                writes: vec![resource],
            };
            assert!(!read.conflicts(&read));
            assert!(read.conflicts(&write));
            assert!(write.conflicts(&read));
            assert!(write.conflicts(&write));
        }
    }
}
