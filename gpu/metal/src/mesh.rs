//! Optional Metal object and mesh stages for indirect render pipelines.
#![allow(unsafe_code)]
use super::*;

/// Each entry binds one read-only buffer at its position in the stage list.
#[derive(Clone, Copy)]
pub enum MeshBuffer {
    Binding {
        group: u32,
        binding: u32,
        minimum: u64,
    },
    /// The draw's indirect buffer, bound from byte zero.
    Indirect { minimum: u64 },
}

/// A native replacement for a portable indirect draw. The render pass,
/// attachment formats, blending, depth and culling come from its pipeline.
pub struct MeshProgram {
    pub vertex: &'static str,
    /// Optional (portable, native) entry names for the grid producer.
    pub compute: Option<(&'static str, &'static str)>,
    pub library: &'static [u8],
    pub object: Option<&'static str>,
    pub mesh: &'static str,
    pub fragment: Option<&'static str>,
    pub object_buffers: &'static [MeshBuffer],
    pub mesh_buffers: &'static [MeshBuffer],
    pub fragment_buffers: &'static [MeshBuffer],
    pub object_threads: usize,
    pub mesh_threads: usize,
    pub payload_bytes: usize,
    pub max_mesh_groups: usize,
    /// Byte distance from the portable draw arguments to three u32 grid dimensions.
    pub grid_offset: u64,
}

#[derive(Clone, Default)]
pub(super) struct Programs {
    legacy: &'static [MeshProgram],
    scoped: BTreeMap<ShaderKey, (ShaderKey, &'static [MeshProgram])>,
}

impl Programs {
    #[cfg(target_os = "macos")]
    pub fn unkeyed_draw(&self, vertex: &[u8]) -> Option<&'static MeshProgram> {
        self.legacy.iter().find(|p| p.vertex.as_bytes() == vertex)
    }

    #[cfg(target_os = "macos")]
    pub fn unkeyed(legacy: &'static [MeshProgram]) -> Self {
        Self {
            legacy,
            ..Self::default()
        }
    }

    #[cfg(target_os = "macos")]
    pub fn draw(&self, key: ShaderKey, vertex: &[u8]) -> Option<&'static MeshProgram> {
        self.scoped
            .get(&key)
            .map_or(self.legacy, |(_, programs)| *programs)
            .iter()
            .find(|p| p.vertex.as_bytes() == vertex)
    }

    pub fn compute<'a>(&self, key: ShaderKey, name: &'a [u8]) -> &'a [u8] {
        self.scoped
            .values()
            .filter(|(compute, _)| *compute == key)
            .flat_map(|(_, programs)| programs.iter())
            .chain(self.legacy)
            .filter_map(|p| p.compute)
            .find(|(entry, _)| entry.as_bytes() == name)
            .map_or(name, |(_, native)| native.as_bytes())
    }

    #[cfg(target_os = "macos")]
    fn set(
        &mut self,
        draw: ShaderKey,
        compute: ShaderKey,
        programs: &'static [MeshProgram],
    ) -> bool {
        // Two draws may share a producer only if they agree on its replacement.
        for (&key, &(producer, others)) in &self.scoped {
            if key != draw
                && producer == compute
                && programs
                    .iter()
                    .filter_map(|p| p.compute)
                    .any(|(entry, native)| {
                        others
                            .iter()
                            .filter_map(|p| p.compute)
                            .any(|(e, n)| e == entry && n != native)
                    })
            {
                return false;
            }
        }
        self.legacy = &[];
        if programs.is_empty() {
            self.scoped.remove(&draw);
        } else {
            self.scoped.insert(draw, (compute, programs));
        }
        true
    }
}

#[cfg(target_os = "macos")]
impl MetalDevice {
    fn supports_mesh(&self) -> bool {
        // Every mesh draw uses indirect grid arguments, introduced after
        // the direct mesh shading API on Apple7.
        self.raw.supportsFamily(MTLGPUFamily::Apple9)
    }

    pub(super) fn restore_mesh_programs(&mut self, previous: &Self) -> Result<(), String> {
        let programs = &previous.mesh_programs;
        if (!programs.legacy.is_empty() || !programs.scoped.is_empty()) && !self.supports_mesh() {
            return Err("recovered Metal device does not support registered mesh programs".into());
        }
        self.mesh_programs = programs.clone();
        Ok(())
    }

    /// Replace all registrations with entry-name matches across every shader.
    /// Register before creating pipelines. Unsupported devices keep both
    /// the portable grid producer and its matching indirect draw.
    ///
    /// # Safety
    /// Supply trusted libraries and unique entry names. The native compute
    /// entry must share the portable layout and workgroup size. All submitted
    /// grids, shader accesses and buffer layouts must satisfy the registered functions.
    pub unsafe fn set_mesh_programs(&mut self, programs: &'static [MeshProgram]) -> bool {
        if self.lost || !self.supports_mesh() || !valid(programs) {
            return false;
        }
        self.mesh_programs = Programs::unkeyed(programs);
        true
    }

    /// Replace the programs for one draw shader and its grid producer. The first
    /// keyed registration clears legacy matches. An empty slice removes this draw.
    /// Conflicting replacements for a shared producer leave the table unchanged.
    ///
    /// # Safety
    /// Follow the requirements of [Self::set_mesh_programs] for the two named
    /// shaders. Register before creating either pipeline.
    pub unsafe fn set_mesh_programs_for_shader(
        &mut self,
        draw_key: ShaderKey,
        compute_key: ShaderKey,
        programs: &'static [MeshProgram],
    ) -> bool {
        !self.lost
            && self.supports_mesh()
            && valid(programs)
            && self.mesh_programs.set(draw_key, compute_key, programs)
    }
}

#[cfg(target_os = "macos")]
fn valid(programs: &[MeshProgram]) -> bool {
    let name = |s: &str| !s.is_empty() && !s.contains('\0');
    programs.iter().enumerate().all(|(i, p)| {
        name(p.vertex)
            && !p.library.is_empty()
            && name(p.mesh)
            && p.object.is_none_or(name)
            && p.fragment.is_none_or(name)
            && p.compute.is_none_or(|(a, b)| name(a) && name(b) && a != b)
            && p.grid_offset.is_multiple_of(4)
            && (1..=1024).contains(&p.mesh_threads)
            && (1..=1024).contains(&p.object_threads)
            && p.max_mesh_groups > 0
            && (p.object.is_some() || (p.object_buffers.is_empty() && p.payload_bytes == 0))
            && (p.fragment.is_some() || p.fragment_buffers.is_empty())
            && [p.object_buffers, p.mesh_buffers, p.fragment_buffers]
                .iter()
                .all(|stage| {
                    stage.len() <= 31
                        && stage
                            .iter()
                            .all(|b| !matches!(b, MeshBuffer::Binding { group, .. } if *group >= 8))
                })
            && programs[..i].iter().all(|other| {
                other.vertex != p.vertex
                    && !matches!((p.compute, other.compute), (Some((a, _)), Some((b, _))) if a == b)
            })
    })
}

#[cfg(target_os = "macos")]
impl MeshProgram {
    pub(super) fn grid(&self, offset: u64, size: u64) -> Option<u64> {
        offset
            .checked_add(self.grid_offset)
            .filter(|start| start.checked_add(12).is_some_and(|end| end <= size))
    }

    pub(super) fn create(
        &self,
        device: &ProtocolObject<dyn MTLDevice>,
        native: &mut NativeLibraries,
        count: &mut MetalCounters,
        portable: &MTLRenderPipelineDescriptor,
        d: &PipelineDesc,
    ) -> Result<Obj<dyn MTLRenderPipelineState>, String> {
        let lib = native.load(device, self.library, count)?;
        let function = |name: &str| -> Result<_, String> {
            lib.newFunctionWithName(&*ffi::shader_name(name)?)
                .ok_or_else(|| format!("missing Metal function {name}"))
        };
        let desc = MTLMeshRenderPipelineDescriptor::new();
        let object = self.object.map(function).transpose()?;
        let mesh = function(self.mesh)?;
        let fragment = self.fragment.map(function).transpose()?;
        // SAFETY: registered functions come from the same trusted library.
        // The portable pipeline has already validated its attachment slots.
        unsafe {
            desc.setObjectFunction(object.as_deref());
            desc.setMeshFunction(Some(&mesh));
            desc.setFragmentFunction(fragment.as_deref());
            desc.setRasterSampleCount(samples(d.samples));
            for i in 0..d.targets.len() {
                let attachment = ffi::pipeline_color(portable, i)?;
                desc.colorAttachments()
                    .setObject_atIndexedSubscript(Some(&attachment), i);
            }
        }
        desc.setDepthAttachmentPixelFormat(portable.depthAttachmentPixelFormat());
        if object.is_some() {
            desc.setMaxTotalThreadsPerObjectThreadgroup(self.object_threads);
            desc.setPayloadMemoryLength(self.payload_bytes);
            desc.setMaxTotalThreadgroupsPerMeshGrid(self.max_mesh_groups);
        }
        desc.setMaxTotalThreadsPerMeshThreadgroup(self.mesh_threads);
        device
            .newRenderPipelineStateWithMeshDescriptor_options_reflection_error(
                &desc,
                MTLPipelineOption::empty(),
                None,
            )
            .map_err(|e| ffi::error_text(Some(&e)))
    }

    pub(super) fn encode(
        &self,
        enc: &Encoder,
        groups: &[GroupSlot<'_>],
        dirty_groups: u8,
        indirect: &ProtocolObject<dyn MTLBuffer>,
        offset: u64,
    ) -> Result<(), String> {
        let grid = self
            .grid(offset, indirect.length() as u64)
            .ok_or("mesh grid outside indirect buffer")?;
        for (stage, bindings) in [
            self.object_buffers,
            self.mesh_buffers,
            self.fragment_buffers,
        ]
        .into_iter()
        .enumerate()
        {
            for (slot, source) in bindings.iter().enumerate() {
                let (buffer, start, minimum) = match *source {
                    MeshBuffer::Indirect { minimum } => (indirect, 0, minimum),
                    MeshBuffer::Binding {
                        group,
                        binding,
                        minimum,
                    } => {
                        if dirty_groups & (1 << group) == 0 {
                            continue;
                        }
                        let Some((_, Bound::Buffer(b, start, len))) = groups[group as usize]
                            .entries
                            .iter()
                            .find(|(key, _)| *key == binding)
                        else {
                            return Err("missing mesh buffer".into());
                        };
                        if *len < minimum {
                            return Err("mesh binding truncated".into());
                        }
                        (&**b, start.resolve(groups[group as usize].offsets), minimum)
                    }
                };
                let length = buffer.length();
                if start >= length || minimum > (length - start) as u64 {
                    return Err("mesh buffer truncated".into());
                }
                // SAFETY: registration bounds each slot and group. The draw
                // retains the buffers and the bound range was checked above.
                unsafe {
                    match stage {
                        0 => enc.setObjectBuffer_offset_atIndex(Some(buffer), start, slot),
                        1 => enc.setMeshBuffer_offset_atIndex(Some(buffer), start, slot),
                        _ => enc.setFragmentBuffer_offset_atIndex(Some(buffer), start, slot),
                    }
                }
            }
        }
        let threads = |width| MTLSize {
            width,
            height: 1,
            depth: 1,
        };
        // SAFETY: the three grid words fit the live indirect buffer. The
        // registered producer guarantees valid group counts for this device.
        unsafe {
            enc.drawMeshThreadgroupsWithIndirectBuffer_indirectBufferOffset_threadsPerObjectThreadgroup_threadsPerMeshThreadgroup(indirect,grid as usize,threads(self.object_threads),threads(self.mesh_threads));
        }
        Ok(())
    }
}

#[cfg(all(test, target_os = "macos"))]
#[test]
fn mesh_registration_requires_indirect_arguments() {
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    let indirect = device.raw.supportsFamily(MTLGPUFamily::Apple9);
    // SAFETY: an empty registration supplies no native code.
    assert_eq!(unsafe { device.set_mesh_programs(&[]) }, indirect);
    let key = ShaderKey([0; 32]);
    // SAFETY: the keyed registration is empty as well.
    assert_eq!(
        unsafe { device.set_mesh_programs_for_shader(key, key, &[]) },
        indirect
    );
}

#[cfg(all(test, target_os = "macos"))]
#[path = "mesh_tests.rs"]
mod tests;
