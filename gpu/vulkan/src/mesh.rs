//! Application-owned replacement for a portable indirect vertex pipeline.
use ash::vk;
use exact_gpu_device::{Binding, BindingKind, BindingLayout, BindingResource, ShaderKey, Stages};

/// The draw and its grid producer may live in different portable modules.
#[derive(Clone, Copy)]
pub(crate) struct MeshSelection {
    pub program: &'static MeshProgram,
    pub keys: Option<(ShaderKey, ShaderKey)>,
}

impl MeshSelection {
    pub fn draw(self, key: ShaderKey) -> Option<&'static MeshProgram> {
        self.keys
            .is_none_or(|(draw, _)| key == draw)
            .then_some(self.program)
    }

    pub fn producer(self, key: ShaderKey, name: &[u8]) -> Option<&'static [u8]> {
        let (from, to) = self.program.compute?;
        (self.keys.is_none_or(|(_, compute)| key == compute) && name == from.as_bytes())
            .then_some(to.as_bytes())
    }
}

/// One SPIR-V module with a `main` entry, its local size and maximum grid.
/// For meshes launched by a task, the grid is the largest per-task emission.
#[derive(Clone, Copy)]
pub struct MeshStage {
    pub spirv: &'static [u8],
    pub local: [u32; 3],
    pub grid: [u32; 3],
}

/// A descriptor aliases a range of a portable read-only binding.
/// A missing length selects the remainder of the bound slice.
#[derive(Clone, Copy)]
pub struct MeshWindow {
    pub binding: u32,
    pub offset: u64,
    pub length: Option<u64>,
}

impl MeshWindow {
    pub(crate) fn resolve(self, entries: &[Binding]) -> Result<(u32, u64, u64), &'static str> {
        let Some(BindingResource::Buffer(h, offset, size)) = entries
            .iter()
            .find(|e| e.binding == self.binding)
            .map(|e| &e.resource)
        else {
            return Err("mesh storage source missing");
        };
        let length = self.range(*size).ok_or("mesh window outside bound slice")?;
        let start = offset
            .checked_add(self.offset)
            .ok_or("mesh window offset overflow")?;
        Ok((h.index, start, length))
    }

    pub(crate) fn range(self, size: u64) -> Option<u64> {
        let available = size.checked_sub(self.offset)?;
        let length = self.length.unwrap_or(available);
        (length > 0 && length <= available).then_some(length)
    }
}

/// The optional descriptor array supports non-uniform storage-buffer indexing.
#[derive(Clone, Copy)]
pub struct MeshArray {
    pub binding: u32,
    pub windows: &'static [MeshWindow],
}

/// One portable group of read-only graphics storage buffers. `bindings`
/// identifies the whole layout. `direct` selects the bindings also exposed
/// to native stages at their original numbers.
#[derive(Clone, Copy)]
pub struct MeshStorage {
    pub group: u32,
    pub bindings: &'static [u32],
    pub direct: &'static [u32],
    pub array: Option<MeshArray>,
}

impl MeshStorage {
    pub(crate) fn matches(self, entries: &[BindingLayout]) -> bool {
        entries.len() == self.bindings.len()
            && entries.iter().all(|e| {
                self.bindings.contains(&e.binding)
                    && e.kind == BindingKind::StorageRead
                    && e.visibility != Stages::Compute
            })
    }

    pub(crate) fn reads(self, binding: u32) -> bool {
        self.direct.contains(&binding)
            || self
                .array
                .is_some_and(|a| a.windows.iter().any(|w| w.binding == binding))
    }

    fn fits(self, limits: &vk::PhysicalDeviceLimits, indexing: bool) -> bool {
        let unique = |ids: &[u32]| ids.iter().enumerate().all(|(i, id)| !ids[..i].contains(id));
        if self.group >= limits.max_bound_descriptor_sets
            || !unique(self.bindings)
            || !unique(self.direct)
            || !self.direct.iter().all(|b| self.bindings.contains(b))
        {
            return false;
        }
        let mut extra = 0;
        if let Some(array) = self.array {
            if !indexing
                || array.windows.is_empty()
                || self.bindings.contains(&array.binding)
                || !array.windows.iter().all(|w| {
                    self.bindings.contains(&w.binding)
                        && w.offset
                            .is_multiple_of(limits.min_storage_buffer_offset_alignment.max(1))
                        && w.length.is_none_or(|n| {
                            n > 0 && n <= u64::from(limits.max_storage_buffer_range)
                        })
                })
            {
                return false;
            }
            extra = array.windows.len();
        }
        self.bindings.len() + extra <= limits.max_descriptor_set_storage_buffers as usize
            && self.direct.len() + extra
                <= limits
                    .max_per_stage_descriptor_storage_buffers
                    .min(limits.max_per_stage_resources) as usize
    }
}

/// Native replacement selected by a unique portable vertex entry. Each
/// native module exports `main`. The portable pipeline supplies the render
/// targets, blend, depth, raster state and descriptor sets.
pub struct MeshProgram {
    pub vertex: &'static str,
    /// Optional portable and native compute entry names for the grid producer.
    pub compute: Option<(&'static str, &'static str)>,
    pub task: Option<MeshStage>,
    pub mesh: MeshStage,
    pub fragment: Option<&'static [u8]>,
    pub storage: Option<MeshStorage>,
    /// Byte distance from each DrawIndirect record to its three u32 grid dimensions.
    pub grid_offset: u64,
    pub output_vertices: u32,
    pub output_primitives: u32,
    pub output_bytes: u32,
    pub payload_bytes: u32,
}

fn module(bytes: &[u8]) -> bool {
    bytes.len() >= 20
        && bytes.len().is_multiple_of(4)
        && bytes.starts_with(&0x07230203u32.to_le_bytes())
}

fn fits(dims: [u32; 3], per_axis: [u32; 3], total: u32) -> bool {
    dims.into_iter()
        .zip(per_axis)
        .all(|(d, max)| d > 0 && d <= max)
        && dims
            .into_iter()
            .try_fold(1u32, u32::checked_mul)
            .is_some_and(|n| n <= total)
}

impl MeshProgram {
    pub(crate) fn grid(&self, offset: u64, size: u64) -> Option<u64> {
        offset
            .checked_add(self.grid_offset)
            .filter(|start| size.saturating_sub(*start) >= 12)
    }

    pub(crate) fn supported(
        &self,
        limits: &vk::PhysicalDeviceLimits,
        props: &vk::PhysicalDeviceMeshShaderPropertiesEXT<'_>,
        features: &vk::PhysicalDeviceMeshShaderFeaturesEXT<'_>,
        indexing: bool,
    ) -> bool {
        let MeshStage {
            local: mesh_size, ..
        } = self.mesh;
        features.mesh_shader != 0
            && !self.vertex.is_empty()
            && self.grid_offset.is_multiple_of(4)
            && self.compute.is_none_or(|(a, b)| {
                !a.is_empty() && !b.is_empty() && !a.contains('\0') && !b.contains('\0') && a != b
            })
            && self.fragment.is_none_or(module)
            && module(self.mesh.spirv)
            && fits(
                mesh_size,
                props.max_mesh_work_group_size,
                props.max_mesh_work_group_invocations,
            )
            && fits(
                self.mesh.grid,
                props.max_mesh_work_group_count,
                props.max_mesh_work_group_total_count,
            )
            && self.output_vertices <= props.max_mesh_output_vertices
            && self.output_primitives <= props.max_mesh_output_primitives
            && self.output_bytes <= props.max_mesh_output_memory_size
            && self.payload_bytes <= props.max_task_payload_size
            && self
                .output_bytes
                .checked_add(self.payload_bytes)
                .is_some_and(|n| n <= props.max_mesh_payload_and_output_memory_size)
            && match self.task {
                None => self.payload_bytes == 0,
                Some(t) => {
                    let MeshStage {
                        local: task_size, ..
                    } = t;
                    features.task_shader != 0
                        && module(t.spirv)
                        && fits(
                            task_size,
                            props.max_task_work_group_size,
                            props.max_task_work_group_invocations,
                        )
                        && fits(
                            t.grid,
                            props.max_task_work_group_count,
                            props.max_task_work_group_total_count,
                        )
                }
            }
            && self.storage.is_none_or(|s| s.fits(limits, indexing))
    }
}
