//! The presence of the device dispatch
//! table is the single source of truth for both binning and drawing.
use super::*;

use crate::{MeshProgram, mesh::MeshSelection};
use exact_gpu_device::ShaderKey;

impl VulkanAdapter {
    /// Select a native pipeline before opening a presentation or readback device.
    /// Unsupported adapters retain both portable producer and portable draw.
    ///
    /// # Safety
    /// Register trusted, validated SPIR-V modules with a unique portable
    /// vertex entry and storage layout. The optional compute replacement must
    /// share its layout and workgroup size. All submitted grids, resource
    /// accesses, interfaces and declared requirements must satisfy the shaders.
    pub unsafe fn with_mesh_program(
        self,
        program: &'static MeshProgram,
    ) -> std::result::Result<Self, String> {
        self.select_mesh(program)
    }

    /// [`Self::with_mesh_program`], for a caller in this crate that keeps its contract.
    pub(crate) fn select_mesh(
        self,
        program: &'static MeshProgram,
    ) -> std::result::Result<Self, String> {
        self.select_mesh_program(MeshSelection {
            program,
            keys: None,
        })
    }

    /// Replace only the named vertex entry in `draw_key` and, if present,
    /// the grid producer in `compute_key`. Pass the same key for a shared module.
    /// Descriptor layouts are created before pipeline selection and must still
    /// uniquely identify the storage group.
    ///
    /// # Safety
    /// The contract of [Self::with_mesh_program] applies, except that the entry
    /// names need only be unique within their respective shader modules.
    pub unsafe fn with_mesh_program_for_shader(
        self,
        draw_key: ShaderKey,
        compute_key: ShaderKey,
        program: &'static MeshProgram,
    ) -> std::result::Result<Self, String> {
        self.select_mesh_program(MeshSelection {
            program,
            keys: Some((draw_key, compute_key)),
        })
    }

    fn select_mesh_program(
        mut self,
        selection: MeshSelection,
    ) -> std::result::Result<Self, String> {
        Rc::get_mut(&mut self.instance)
            .ok_or("mesh selection requires an unshared adapter")?
            .program = Some(selection);
        Ok(self)
    }
}

impl crate::VulkanDevice {
    /// Open an offscreen queue with optional mesh shading.
    ///
    /// # Safety
    /// The program and all frames must satisfy [`VulkanAdapter::with_mesh_program`].
    pub unsafe fn for_mesh_readback(
        requested: Capabilities,
        program: &'static MeshProgram,
    ) -> std::result::Result<Self, String> {
        let adapter = VulkanAdapter::select(requested, None)?;
        // SAFETY: the constructor forwards the same registration contract.
        let adapter = unsafe { adapter.with_mesh_program(program)? };
        let mut device = adapter.open()?;
        device.belt = crate::Belt::readback();
        Ok(device)
    }
}

impl crate::VulkanDevice {
    /// Whether the requested mesh program replaced the portable path.
    pub fn mesh_enabled(&self) -> bool {
        self.cx.mesh_program().is_some()
    }
}

impl Context {
    pub(crate) fn mesh_selection(&self) -> Option<MeshSelection> {
        self.mesh_api.as_ref().and(self.instance.program)
    }

    pub(crate) fn mesh_program(&self) -> Option<&'static MeshProgram> {
        self.mesh_selection().map(|s| s.program)
    }
}

pub(super) fn supported(instance: &Instance, a: &Adapter) -> bool {
    let Some(MeshSelection { program, .. }) = instance.program else {
        return false;
    };
    if a.profile.api_version < vk::API_VERSION_1_2 {
        return false;
    }
    // SAFETY: this physical device belongs to the instance. Only append
    // extension-specific structures after confirming the extension exists.
    unsafe {
        let Ok(list) = instance
            .raw
            .enumerate_device_extension_properties(a.physical)
        else {
            return false;
        };
        if !list
            .iter()
            .any(|e| e.extension_name_as_c_str().ok() == Some(ext::mesh_shader::NAME))
        {
            return false;
        }
        let mut mesh = vk::PhysicalDeviceMeshShaderFeaturesEXT::default();
        let mut indexing = vk::PhysicalDeviceDescriptorIndexingFeatures::default();
        let mut features = vk::PhysicalDeviceFeatures2::default()
            .push_next(&mut mesh)
            .push_next(&mut indexing);
        instance
            .raw
            .get_physical_device_features2(a.physical, &mut features);
        let mut limits = vk::PhysicalDeviceMeshShaderPropertiesEXT::default();
        let mut props = vk::PhysicalDeviceProperties2::default().push_next(&mut limits);
        instance
            .raw
            .get_physical_device_properties2(a.physical, &mut props);
        program.supported(
            &a.properties.limits,
            &limits,
            &mesh,
            indexing.shader_storage_buffer_array_non_uniform_indexing != 0,
        )
    }
}

impl Encoder {
    pub(crate) fn draw_mesh(&self, buffer: &Buffer, offset: u64) {
        let api = self.cx.mesh_api.as_ref().expect("enabled mesh pipeline");
        // SAFETY: preflight checked the grid range and the draw synchronizes
        // the buffer as indirect. The registered producer bounds the grid.
        unsafe { api.cmd_draw_mesh_tasks_indirect(self.cmd, buffer.raw(), offset, 1, 12) };
    }
}

impl Context {
    pub(crate) fn mesh_modules(
        self: &Rc<Self>,
    ) -> std::result::Result<Vec<crate::resources::MeshModule>, String> {
        let mut modules = Vec::new();
        let program = self.mesh_program().ok_or("missing mesh shaders")?;
        for (stage, bytes) in [
            (
                vk::ShaderStageFlags::TASK_EXT,
                program.task.map(|t| t.spirv),
            ),
            (vk::ShaderStageFlags::MESH_EXT, Some(program.mesh.spirv)),
            (vk::ShaderStageFlags::FRAGMENT, program.fragment),
        ] {
            let Some(bytes) = bytes else { continue };
            let words: Vec<_> = bytes
                .as_chunks::<4>()
                .0
                .iter()
                .copied()
                .map(u32::from_le_bytes)
                .collect();
            modules.push((
                stage,
                self.shader(&vk::ShaderModuleCreateInfo::default().code(&words))
                    .map_err(|e| format!("mesh shader creation failed: {e:?}"))?,
            ));
        }
        Ok(modules)
    }
}
