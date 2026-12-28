use crate::{
    compiler::{self, MSL_VERSION},
    reflect::Shader,
};
use exact_gpu_device::{
    BindingKind, ShaderEntryReflection, ShaderReflection, Stages, VertexFormat, VertexLayout,
    VertexStep,
};
use exact_gpu_manifest::*;
use naga::{
    ResourceBinding,
    back::msl,
    proc::index::{BoundsCheckPolicies, BoundsCheckPolicy::Restrict},
};

/// Target-independent translation before the platform compiler produces a library: one
/// source for each entry the library holds, parallel to `stages`.
pub struct MetalTranslation {
    pub sources: Vec<String>,
    pub reflection: ShaderReflection,
    pub stages: Vec<MetalStageSlots>,
}

pub fn translate_metal(wgsl: &str, layouts: &[VertexLayout]) -> Result<MetalTranslation, String> {
    let shader = Shader::parse(wgsl)?;
    let (sources, stages) = translate(&shader, layouts)?;
    Ok(MetalTranslation {
        sources,
        reflection: shader.reflection,
        stages,
    })
}

pub fn bake_metal(
    wgsl: &str,
    vertex_layouts: &[VertexLayout],
    target: MetalTarget,
    math_mode: MetalMathMode,
) -> Result<BakedMetalVariant, String> {
    bake_metal_parsed(&Shader::parse(wgsl)?, vertex_layouts, target, math_mode)
}

pub(crate) fn bake_metal_parsed(
    shader: &Shader,
    vertex_layouts: &[VertexLayout],
    target: MetalTarget,
    math_mode: MetalMathMode,
) -> Result<BakedMetalVariant, String> {
    let (sources, stages) = translate(shader, vertex_layouts)?;
    let (abi, libraries) = compiler::compile(&sources, target, math_mode)?;
    let variant = BakedMetalVariant::with_requirements(
        vertex_layouts.to_vec(),
        abi,
        shader.reflection.clone(),
        stages,
        libraries,
        requires_compute_subgroups(&shader.module),
    );
    variant.verify(target, BUFFER_LIMIT, TEXTURE_LIMIT, SAMPLER_LIMIT)?;
    Ok(variant)
}

// The original module has already validated with all capabilities.
// Restrict the probe to reachable compute code so a fragment shader or
// unused helper cannot require a compute grant.
pub(crate) fn requires_compute_subgroups(module: &naga::Module) -> bool {
    use naga::valid::{Capabilities, ValidationFlags, Validator};
    if !module
        .entry_points
        .iter()
        .any(|ep| ep.stage == naga::ShaderStage::Compute)
    {
        return false;
    }
    let mut compute = module.clone();
    compute
        .entry_points
        .retain(|ep| ep.stage == naga::ShaderStage::Compute);
    naga::compact::compact(&mut compute, naga::compact::KeepUnused::No);
    let caps = Capabilities::all()
        - (Capabilities::SUBGROUP
            | Capabilities::SUBGROUP_BARRIER
            | Capabilities::SUBGROUP_VERTEX_STAGE);
    Validator::new(ValidationFlags::all(), caps)
        .validate(&compute)
        .is_err()
}

/// Translates each entry the library holds on its own, as the reference executor's
/// translator gives a driver: a translation of several vertex entries that pull vertices
/// declares each pulled buffer's type once for each of them. A vertex entry is held only
/// when the layouts supply all its input locations with compatible numeric kinds.
pub(super) fn translate(
    shader: &Shader,
    layouts: &[VertexLayout],
) -> Result<(Vec<String>, Vec<MetalStageSlots>), String> {
    if shader.reflection.entries.is_empty()
        || shader.reflection.entries.len() != shader.module.entry_points.len()
    {
        return Err("Metal bake requires vertex, fragment, or compute entry points".into());
    }
    if layouts.len() > usize::from(SIZES_BUFFER_SLOT) {
        return Err("vertex buffer slot overflow: reserve buffer 30 for sizes".into());
    }
    check_vertex_layout(&shader.reflection.entries, layouts)?;
    let mappings = vertex_mappings(layouts)?;
    let entries = &shader.reflection.entries;
    let mut options = msl::Options {
        lang_version: MSL_VERSION,
        fake_missing_bindings: false,
        bounds_check_policies: BoundsCheckPolicies {
            index: Restrict,
            buffer: Restrict,
            image_load: Restrict,
            binding_array: Restrict,
        },
        zero_initialize_workgroup_memory: true,
        force_loop_bounding: !crate::passes::bounded(&shader.module),
        emit_int_div_checks: true,
        ..Default::default()
    };
    let mut stages = Vec::with_capacity(entries.len());
    let mut sources = Vec::with_capacity(entries.len());
    for (index, entry) in entries
        .iter()
        .enumerate()
        .filter(|(_, e)| serves(e, layouts))
    {
        let (mut stage, resources) = stage_slots(shader, index, entry, &mappings)?;
        options
            .per_entry_point_map
            .insert(entry.name.clone(), resources);
        let selected = match stage.stage {
            Stages::Vertex => naga::ShaderStage::Vertex,
            Stages::Fragment => naga::ShaderStage::Fragment,
            Stages::Compute => naga::ShaderStage::Compute,
            Stages::VertexFragment => {
                return Err("combined Metal entry stage is unsupported".into());
            }
        };
        let is_compute = stage.stage == Stages::Compute;
        let scratch = crate::passes::scratch(shader, index);
        options.zero_initialize_workgroup_memory = !scratch.initialized;
        options.bounds_check_policies.index = if is_compute && scratch.indices_safe {
            naga::proc::BoundsCheckPolicy::Unchecked
        } else {
            Restrict
        };
        let pipeline = msl::PipelineOptions {
            entry_point: Some((selected, stage.entry_wgsl.clone())),
            vertex_pulling_transform: !is_compute && !mappings.is_empty(),
            vertex_buffer_mappings: if is_compute {
                Vec::new()
            } else {
                mappings.clone()
            },
            ..Default::default()
        };
        let (msl, info) = msl::write_string(&shader.module, &shader.info, &options, &pipeline)
            .map_err(|e| format!("{}: {e}", stage.entry_wgsl))?;
        let [name] = <[_; 1]>::try_from(info.entry_point_names)
            .map_err(|_| format!("{}: one translated entry", stage.entry_wgsl))?;
        stage.entry_msl = name.map_err(|e| format!("{}: {e}", stage.entry_wgsl))?;
        let msl = if is_compute {
            let usage = shader.info.get_entry_point(index);
            let count = shader
                .module
                .global_variables
                .iter()
                .filter(|(h, v)| v.space == naga::AddressSpace::WorkGroup && !usage[*h].is_empty())
                .count();
            static_scratch(msl, count)?
        } else {
            msl
        };
        let msl = crate::specialize::metal(shader, index, msl)?;
        crate::inspect::metal(shader, index, &msl)?;
        stages.push(stage);
        sources.push(msl);
    }
    Ok((sources, stages))
}

// Naga emits fixed WGSL workgroup variables as unbound threadgroup
// references. Exact has no dynamic threadgroup argument table. Declare
// these variables in the kernel, retaining Naga's initialization and barriers.
fn static_scratch(msl: String, expected: usize) -> Result<String, String> {
    if expected == 0 {
        return Ok(msl);
    }
    let (head, kernel) = msl
        .split_once("kernel void ")
        .ok_or("missing Metal kernel")?;
    let (signature, body) = kernel
        .split_once(") {\n")
        .ok_or("missing Metal kernel body")?;
    let (name, args) = signature.split_once('(').ok_or("missing Metal arguments")?;
    let mut result = format!("{head}kernel void {name}(\n");
    let mut locals = Vec::new();
    let mut separator = "  ";
    // The pinned writer prints one argument per line, with the comma on
    // the following line. Removing argument zero changes the next prefix.
    for line in args.lines().filter(|l| !l.trim().is_empty()) {
        let arg = line.trim().trim_start_matches(',').trim_start();
        if let Some(reference) = arg.strip_prefix("threadgroup ") {
            let (ty, name) = reference
                .rsplit_once("& ")
                .ok_or("unexpected threadgroup argument")?;
            locals.push(format!("    threadgroup {ty} {name};\n"));
        } else {
            result.push_str(separator);
            result.push_str(arg);
            result.push('\n');
            separator = ", ";
        }
    }
    if locals.len() != expected {
        return Err(format!(
            "{name}: expected {expected} threadgroup arguments, found {}",
            locals.len()
        ));
    }
    result.push_str(") {\n");
    for local in locals {
        result.push_str(&local);
    }
    result.push_str(body);
    Ok(result)
}

fn take_slot(next: &mut u8, limit: u8, kind: &str) -> Result<u8, String> {
    let slot = *next;
    if slot >= limit {
        return Err(format!(
            "Metal {kind} slot {slot} exceeds the available {limit} slots"
        ));
    }
    *next += 1;
    Ok(slot)
}

pub(crate) fn stage_slots(
    shader: &Shader,
    index: usize,
    entry: &ShaderEntryReflection,
    mappings: &[msl::VertexBufferMapping],
) -> Result<(MetalStageSlots, msl::EntryPointResources), String> {
    let is_vertex = entry.stage == Stages::Vertex;
    let vertex_buffer_slots: Vec<_> = if is_vertex {
        mappings.iter().map(|m| m.id as u8).collect()
    } else {
        Vec::new()
    };
    let has_vertex_pulling = !vertex_buffer_slots.is_empty();
    let usage = shader.info.get_entry_point(index);
    let mut runtime_bindings = Vec::new();
    for (h, var) in shader.module.global_variables.iter() {
        let ty = &shader.module.types[var.ty].inner;
        if ty.needs_host_buffer_byte_size(&shader.module.types) {
            if matches!(ty, naga::TypeInner::BindingArray { .. }) {
                return Err("runtime storage binding arrays are unsupported".into());
            }
            runtime_bindings.push(var.binding.filter(|_| !usage[h].is_empty()));
        }
    }
    let needs_sizes_buffer = has_vertex_pulling || runtime_bindings.iter().any(Option::is_some);
    let mut resources = msl::EntryPointResources {
        sizes_buffer: needs_sizes_buffer.then_some(SIZES_BUFFER_SLOT),
        ..Default::default()
    };
    let buffer_limit = vertex_buffer_slots
        .last()
        .copied()
        .or(resources.sizes_buffer)
        .unwrap_or(BUFFER_LIMIT);
    let [mut buffers, mut textures, mut samplers] = [0; 3];
    let mut bindings = Vec::with_capacity(entry.bindings.len());
    for b in &entry.bindings {
        let mut target = msl::BindTarget::default();
        let mut slot = MetalBindingSlot {
            group: b.group,
            binding: b.binding,
            stage: entry.stage,
            buffer: None,
            texture: None,
            sampler: None,
            binding_array_size: b.kind.texture_heap_width(),
        };
        use BindingKind::*;
        match b.kind {
            #[cfg(not(target_arch = "wasm32"))]
            TextureHeap8 => {
                slot.buffer = Some(take_slot(&mut buffers, buffer_limit, "buffer")?);
                target.buffer = slot.buffer;
            }
            #[cfg(not(target_arch = "wasm32"))]
            StorageTextureAtomicR64Uint | StorageTextureAtomicR32Uint => {
                return Err("image atomics require Vulkan".into());
            }
            Uniform | StorageRead | StorageReadWrite | TextureHeap => {
                slot.buffer = Some(take_slot(&mut buffers, buffer_limit, "buffer")?);
                target.buffer = slot.buffer;
            }
            Texture
            | TextureArray
            | TextureArrayUnfilterable
            | Texture3d
            | Texture3dUnfilterable
            | StorageTexture3dWriteRgba16Float
            | StorageTexture3dWriteR32Float
            | StorageTexture3dWriteRgba8Unorm
            | StorageTextureArrayWriteRgba16Float
            | StorageTextureArrayWriteR32Float
            | StorageTextureArrayWriteRgba8Unorm
            | DepthTexture
            | TextureUnfilterable
            | TextureUint
            | StorageTextureWriteRgba16Float
            | StorageTextureWriteR32Float
            | StorageTextureWriteR32Uint
            | StorageTextureWriteRg16Float
            | StorageTextureWriteR8Unorm
            | StorageTextureWriteRgba8Unorm => {
                slot.texture = Some(take_slot(&mut textures, TEXTURE_LIMIT, "texture")?);
                target.texture = slot.texture;
            }
            Sampler | ComparisonSampler => {
                slot.sampler = Some(take_slot(&mut samplers, SAMPLER_LIMIT, "sampler")?);
                target.sampler = slot.sampler.map(msl::BindSamplerTarget::Resource);
            }
        }
        let key = ResourceBinding {
            group: b.group,
            binding: b.binding,
        };
        resources.resources.insert(key, target);
        bindings.push(slot);
    }
    let mut fields = Vec::with_capacity(if needs_sizes_buffer {
        runtime_bindings.len() + mappings.len()
    } else {
        0
    });
    if needs_sizes_buffer {
        fields.extend(
            runtime_bindings
                .into_iter()
                .map(|b| b.and_then(|b| resources.resources[&b].buffer)),
        );
        if entry.stage != Stages::Compute {
            fields.extend(mappings.iter().map(|m| is_vertex.then_some(m.id as u8)));
        }
    }
    let stage = MetalStageSlots {
        entry_wgsl: entry.name.clone(),
        entry_msl: String::new(),
        stage: entry.stage,
        bindings,
        vertex_buffer_slots,
        sizes_buffer_slot: resources.sizes_buffer,
        sizes_buffer_fields: fields,
        needs_sizes_buffer,
        has_vertex_pulling,
        max_buffer_slot: resources.sizes_buffer.unwrap_or(buffers.saturating_sub(1)),
        max_texture_slot: textures.saturating_sub(1),
        max_sampler_slot: samplers.saturating_sub(1),
        workgroup_size: shader.workgroup_sizes[index],
    };
    Ok((stage, resources))
}

fn vertex_mappings(layouts: &[VertexLayout]) -> Result<Vec<msl::VertexBufferMapping>, String> {
    let mut mappings = Vec::with_capacity(layouts.len());
    for (i, layout) in layouts.iter().enumerate() {
        let stride = u32::try_from(layout.stride).map_err(|_| "Metal vertex stride exceeds u32")?;
        if stride == 0 {
            return Err("empty vertex layout has zero stride".into());
        }
        let mut attributes = Vec::with_capacity(layout.attributes.len());
        for attr in &layout.attributes {
            use naga_types::VertexFormat as Vf;
            let offset = u32::try_from(attr.offset)
                .map_err(|_| "Metal vertex attribute offset exceeds u32")?;
            let format = match attr.format {
                VertexFormat::Float32 => Vf::Float32,
                VertexFormat::Float32x2 => Vf::Float32x2,
                VertexFormat::Float32x3 => Vf::Float32x3,
                VertexFormat::Float32x4 => Vf::Float32x4,
                VertexFormat::Uint32 => Vf::Uint32,
                VertexFormat::Unorm8x4 => Vf::Unorm8x4,
            };
            attributes.push(msl::AttributeMapping {
                shader_location: attr.location,
                offset,
                format,
            });
        }
        mappings.push(msl::VertexBufferMapping {
            id: u32::from(SIZES_BUFFER_SLOT) - 1 - i as u32,
            stride,
            step_mode: match layout.step {
                VertexStep::Vertex => msl::VertexBufferStepMode::ByVertex,
                VertexStep::Instance => msl::VertexBufferStepMode::ByInstance,
            },
            attributes,
        });
    }
    Ok(mappings)
}

#[test]
fn first_scratch_argument_and_changed_writer_syntax() {
    let source = "kernel void f(\n  threadgroup T& a\n, uint i\n) {\n}";
    assert_eq!(
        static_scratch(source.into(), 1).unwrap(),
        "kernel void f(\n  uint i\n) {\n    threadgroup T a;\n}"
    );
    assert!(static_scratch(source.into(), 2).is_err());
}

#[test]
fn subgroup_requirements_follow_reachable_compute_code() {
    let needs = |source| requires_compute_subgroups(&Shader::parse(source).unwrap().module);
    assert!(!needs(
        "fn unused(x:u32)->u32{return subgroupAdd(x);}
        @compute @workgroup_size(1) fn plain(){}"
    ));
    assert!(needs(
        "@group(0) @binding(0) var<storage,read_write> data:u32;
        @compute @workgroup_size(1) fn lanes(@builtin(subgroup_size) n:u32){data=n;}"
    ));
}
