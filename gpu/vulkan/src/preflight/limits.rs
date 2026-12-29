//! Device format/capability snapshots and stateless preflight limit checks.
use crate::{convert as cv, *};
use ash::vk;

use crate::storage::BINDING_ALIGNMENT;

/// Each format's 2D image limits for every usage the executor asks for, and the features of
/// every texture and vertex format, read once at device creation. The preflight makes no other
/// Vulkan call than the limits of a volume texture it checks.
#[derive(Default)]
pub(crate) struct Formats {
    pub(super) images: BTreeMap<(vk::Format, vk::ImageUsageFlags), vk::ImageFormatProperties>,
    pub(super) features: BTreeMap<vk::Format, vk::FormatProperties>,
}

impl Formats {
    pub(crate) fn supports_image_atomic32(&self) -> bool {
        cv::image_atomic32(self.features[&vk::Format::R32_UINT])
    }

    pub(crate) fn optimal(&self, format: vk::Format) -> vk::FormatFeatureFlags {
        self.features[&format].optimal_tiling_features
    }
}

const VERTEX_FORMATS: [VertexFormat; 6] = [
    VertexFormat::Float32,
    VertexFormat::Float32x2,
    VertexFormat::Float32x3,
    VertexFormat::Float32x4,
    VertexFormat::Uint32,
    VertexFormat::Unorm8x4,
];

pub(crate) fn formats(cx: &ffi::Context) -> Formats {
    use vk::{FormatFeatureFlags as F, ImageUsageFlags as U};
    let usages = [
        (U::TRANSFER_SRC, F::TRANSFER_SRC),
        (U::SAMPLED, F::SAMPLED_IMAGE),
        (U::STORAGE, F::STORAGE_IMAGE),
        (U::COLOR_ATTACHMENT, F::COLOR_ATTACHMENT),
        (U::DEPTH_STENCIL_ATTACHMENT, F::DEPTH_STENCIL_ATTACHMENT),
    ];
    let mut formats = Formats::default();
    for format in VERTEX_FORMATS.map(cv::vertex) {
        formats.features.insert(format, cx.format_features(format));
    }
    for format in [
        Format::Rgba8Unorm,
        Format::Rgba8UnormSrgb,
        Format::Bgra8Unorm,
        Format::Bgra8UnormSrgb,
        Format::Depth32Float,
        Format::Depth16Unorm,
        Format::R8Unorm,
        Format::Rgba16Float,
        Format::Rg16Float,
        Format::R32Uint,
        Format::R64Uint,
        Format::R32Float,
        Format::Astc4x4Unorm,
        Format::Astc4x4UnormSrgb,
        Format::Astc8x8Unorm,
        Format::Astc8x8UnormSrgb,
        Format::Bc4RUnorm,
        Format::Bc5RgUnorm,
        Format::Bc7RgbaUnorm,
        Format::Bc7RgbaUnormSrgb,
    ] {
        if format.is_atomic_image() && !cx.visibility.supports_image_atomic64() {
            continue;
        }
        let format = cv::format(format);
        // Only combinations the format's features allow are queried; others are unsupported.
        let properties = cx.format_features(format);
        formats.features.insert(format, properties);
        let features = properties.optimal_tiling_features;
        for subset in 0..1u32 << usages.len() {
            let chosen = (0..usages.len()).filter(|i| subset >> i & 1 == 1);
            let (usage, needs) = chosen.fold((U::TRANSFER_DST, F::TRANSFER_DST), |(u, f), i| {
                (u | usages[i].0, f | usages[i].1)
            });
            if !features.contains(needs) {
                continue;
            }
            if let Ok(limits) = cx.image_limits(format, usage, vk::ImageType::TYPE_2D) {
                formats.images.insert((format, usage), limits);
            }
        }
        for (att_usage, att_feat) in [
            (U::COLOR_ATTACHMENT, F::COLOR_ATTACHMENT),
            (U::DEPTH_STENCIL_ATTACHMENT, F::DEPTH_STENCIL_ATTACHMENT),
        ] {
            let transient_usage = att_usage | U::TRANSIENT_ATTACHMENT;
            if features.contains(att_feat)
                && let Ok(limits) = cx.image_limits(format, transient_usage, vk::ImageType::TYPE_2D)
            {
                formats.images.insert((format, transient_usage), limits);
            }
        }
    }
    formats
}

/// Refuses a shader that needs an image feature the device was not created with, which
/// `vkCreateShaderModule` requires. It checks all entries before creating any native module,
/// including on recovery.
/// A fixed-index heap can have a reflected binding without an indexing capability.
pub(crate) fn check_shader_images(
    artifact: &BakedVulkanShader,
    extended_storage: bool,
    sampled_indexing: bool,
) -> Result<(), String> {
    use exact_gpu_manifest::vulkan::{
        spirv_uses_extended_storage_formats, spirv_uses_sampled_image_indexing,
    };
    let bindings = || artifact.reflection.entries.iter().flat_map(|e| &e.bindings);
    if !extended_storage
        && (bindings().any(|b| {
            matches!(
                b.kind,
                BindingKind::StorageTextureWriteRg16Float | BindingKind::StorageTextureWriteR8Unorm
            )
        }) || artifact
            .modules
            .iter()
            .any(|m| spirv_uses_extended_storage_formats(m)))
    {
        return Err(
            "Vulkan storage texture format unavailable: the device lacks shaderStorageImageExtendedFormats; fix: use a core WebGPU storage format"
                .into(),
        );
    }
    if !sampled_indexing
        && (bindings().any(|b| b.kind.texture_heap_width().is_some())
            || artifact
                .modules
                .iter()
                .any(|m| spirv_uses_sampled_image_indexing(m)))
    {
        return Err(
            "Vulkan texture heap unavailable: the device lacks non-uniform sampled image indexing; fix: bind each texture on its own"
                .into(),
        );
    }
    Ok(())
}

/// Verify the complete bundle before omitting a half module. A lone half
/// shader still goes through the grant check and is refused.
pub(crate) fn omit_half_variants(artifacts: &mut Vec<BakedVulkanShader>) -> Result<(), String> {
    let mut i = 0;
    while i < artifacts.len() {
        let a = &artifacts[i];
        if a.requires_shader_f16()
            && artifacts.iter().any(|b| {
                a.reflection.entries == b.reflection.entries
                    && a.interfaces == b.interfaces
                    && a.vertex_layouts == b.vertex_layouts
                    && !b.requires_shader_f16()
                    && a.names_fallback(b.reflection.key)
            })
        {
            a.verify()?;
            artifacts.swap_remove(i);
        } else {
            i += 1;
        }
    }
    Ok(())
}

/// Refuses loading a SPIR-V shader declaring F16/16-bit capabilities when
/// `Capabilities::SHADER_F16` was not granted on this device (`P13`).
pub(crate) fn check_shader_capabilities(
    artifact: &BakedVulkanShader,
    caps: Capabilities,
    half_buffers: bool,
) -> Result<(), String> {
    if !caps.contains(Capabilities::COMPUTE_SUBGROUPS)
        && artifact
            .modules
            .iter()
            .any(|m| exact_gpu_manifest::vulkan::spirv_uses_subgroups(m))
    {
        return Err(
            "Vulkan shader requires ComputeSubgroups; request it or select a portable shader"
                .into(),
        );
    }
    if artifact.requires_shader_f16() && !caps.contains(Capabilities::SHADER_F16) {
        return Err(
            "Vulkan shader declares F16/16-bit SPIR-V capability without granted ShaderF16; fix: request Capabilities::SHADER_F16 or bake without f16"
                .into(),
        );
    }
    if !half_buffers
        && artifact
            .modules
            .iter()
            .any(|m| exact_gpu_manifest::vulkan::spirv_uses_half_buffers(m))
    {
        return Err(
            "Vulkan shader needs 16-bit buffers; fix: keep buffer fields at 32 bits".into(),
        );
    }
    Ok(())
}

/// Refuses compute pipelines whose SPIR-V `OpExecutionMode LocalSize` exceeds the device's
/// `maxComputeWorkGroupInvocations` or per-axis `maxComputeWorkGroupSize` (`LLP 1232.002` D4).
pub(super) fn check_compute_workgroup_size(
    local_size: [u32; 3],
    limits: &vk::PhysicalDeviceLimits,
) -> Result<(), String> {
    let [x, y, z] = local_size;
    let total = u64::from(x)
        .saturating_mul(u64::from(y))
        .saturating_mul(u64::from(z));
    if x == 0
        || y == 0
        || z == 0
        || x > limits.max_compute_work_group_size[0]
        || y > limits.max_compute_work_group_size[1]
        || z > limits.max_compute_work_group_size[2]
        || total > u64::from(limits.max_compute_work_group_invocations)
    {
        return Err(format!(
            "Vulkan compute workgroup_size {local_size:?} exceeds device limits (max invocations {}, max size {:?}); fix: reduce the shader workgroup size",
            limits.max_compute_work_group_invocations, limits.max_compute_work_group_size
        ));
    }
    Ok(())
}

/// Refuses incompatible usages, mip chains, arrays, or missing lazy heap on transient attachments.
pub(super) fn check_transient_texture(
    d: &TextureDesc,
    levels: u32,
    has_lazy_heap: bool,
) -> Result<(), String> {
    if !d.usage.contains(TextureUsage::TRANSIENT) {
        return Ok(());
    }
    if d.usage != (TextureUsage::RENDER_ATTACHMENT | TextureUsage::TRANSIENT)
        || levels != 1
        || d.layers != 0
    {
        return Err(
            "Vulkan transient attachment refuses copy, sampling, mip or array usage; fix: use only RENDER_ATTACHMENT and TRANSIENT with one mip and no array"
                .into(),
        );
    }
    if !has_lazy_heap {
        return Err(
            "Vulkan transient attachment requires a LAZILY_ALLOCATED memory type; fix: drop TRANSIENT or request TransientAttachments on a supporting device"
                .into(),
        );
    }
    Ok(())
}

/// Each reflected buffer binding's least size, by (group, binding).
pub(crate) type Minimums = BTreeMap<(u32, u32), u64>;

pub(super) fn footprint(size: Size, format: Format, max_buffer: u64) -> Result<usize, String> {
    format
        .row_bytes(size.width)
        .checked_mul(u64::from(format.block_rows(size.height)))
        .filter(|&n| n <= max_buffer)
        .and_then(|n| usize::try_from(n).ok())
        .ok_or_else(|| {
            "Vulkan transfer footprint exceeds the host or a buffer; fix: use a smaller texture or region"
                .into()
        })
}

pub(super) fn binding(
    kind: BindingKind,
    offset: u64,
    size: u64,
    limits: &vk::PhysicalDeviceLimits,
) -> Result<(), String> {
    let (alignment, maximum) = if kind == BindingKind::Uniform {
        (
            limits.min_uniform_buffer_offset_alignment,
            limits.max_uniform_buffer_range,
        )
    } else {
        (
            limits.min_storage_buffer_offset_alignment,
            limits.max_storage_buffer_range,
        )
    };
    if !offset.is_multiple_of(alignment.max(BINDING_ALIGNMENT)) || size > u64::from(maximum) {
        return Err(format!(
            "Vulkan buffer binding limits; fix: align the offset to {} bytes and bind at most {maximum}",
            alignment.max(BINDING_ALIGNMENT)
        ));
    }
    Ok(())
}

// Dynamic descriptors also count toward the ordinary totals in layout_totals.
#[derive(Clone, Copy, Default)]
pub(super) struct DynamicBuffers {
    pub uniform: usize,
    pub storage: usize,
}

impl DynamicBuffers {
    pub fn count(entries: &[BindingLayout], dynamic: &[u32]) -> Self {
        if dynamic.is_empty() {
            return Self::default();
        }
        let uniform = entries
            .iter()
            .filter(|e| e.kind == BindingKind::Uniform && dynamic.binary_search(&e.binding).is_ok())
            .count();
        Self {
            uniform,
            storage: dynamic.len() - uniform,
        }
    }

    pub fn check(self, limits: &vk::PhysicalDeviceLimits) -> Result<(), String> {
        if self.uniform > limits.max_descriptor_set_uniform_buffers_dynamic as usize
            || self.storage > limits.max_descriptor_set_storage_buffers_dynamic as usize
        {
            return Err("Vulkan dynamic buffer descriptor limit; fix: use fewer dynamic bindings across the pipeline layout".into());
        }
        if (self.uniform > 0 && limits.min_uniform_buffer_offset_alignment > BINDING_ALIGNMENT)
            || (self.storage > 0 && limits.min_storage_buffer_offset_alignment > BINDING_ALIGNMENT)
        {
            return Err(
                "Vulkan dynamic offset alignment exceeds 256 bytes; fix: use fixed bindings".into(),
            );
        }
        Ok(())
    }
}

/// Refuses a pipeline layout whose descriptors, summed over its sets, exceed a per-stage or a
/// per-layout limit, though each set alone may be supported.
pub(super) fn layout_totals(
    sets: &[&[BindingLayout]],
    limits: &vk::PhysicalDeviceLimits,
) -> Result<(), String> {
    if sets.len() > limits.max_bound_descriptor_sets as usize {
        return Err("Vulkan pipeline set limit; fix: reduce the number of bind groups".into());
    }
    // Uniform buffers, storage buffers, sampled images, storage images, samplers.
    let mut stages = [[0u32; 5]; 3];
    let mut layout = [0u32; 5];
    for entry in sets.iter().flat_map(|s| s.iter()) {
        let class = match cv::binding(entry.kind) {
            vk::DescriptorType::UNIFORM_BUFFER => 0,
            vk::DescriptorType::STORAGE_BUFFER => 1,
            vk::DescriptorType::SAMPLED_IMAGE => 2,
            vk::DescriptorType::STORAGE_IMAGE => 3,
            vk::DescriptorType::SAMPLER => 4,
            _ => unreachable!("unexpected descriptor type"),
        };
        let count = entry.kind.texture_heap_width().unwrap_or(1);
        layout[class] += count;
        for (stage, counts) in [Stages::Vertex, Stages::Fragment, Stages::Compute]
            .into_iter()
            .zip(&mut stages)
        {
            if entry.visibility == stage
                || (entry.visibility == Stages::VertexFragment
                    && matches!(stage, Stages::Vertex | Stages::Fragment))
            {
                counts[class] += count;
            }
        }
    }
    let per_stage = [
        limits.max_per_stage_descriptor_uniform_buffers,
        limits.max_per_stage_descriptor_storage_buffers,
        limits.max_per_stage_descriptor_sampled_images,
        limits.max_per_stage_descriptor_storage_images,
        limits.max_per_stage_descriptor_samplers,
    ];
    let per_layout = [
        limits.max_descriptor_set_uniform_buffers,
        limits.max_descriptor_set_storage_buffers,
        limits.max_descriptor_set_sampled_images,
        limits.max_descriptor_set_storage_images,
        limits.max_descriptor_set_samplers,
    ];
    let over_stage = stages.iter().any(|counts| {
        counts.iter().zip(per_stage).any(|(n, max)| *n > max)
            || counts.iter().sum::<u32>() > limits.max_per_stage_resources
    });
    if over_stage || layout.iter().zip(per_layout).any(|(n, max)| *n > max) {
        return Err("Vulkan pipeline layout descriptor limit; fix: spread bindings over fewer stages or use fewer".into());
    }
    Ok(())
}

pub(crate) fn minimums(entries: &[&ShaderEntryReflection]) -> Minimums {
    let mut minimums = Minimums::new();
    for b in entries.iter().flat_map(|e| &e.bindings) {
        if b.min_binding_size != 0 {
            let size = minimums.entry((b.group, b.binding)).or_default();
            *size = (*size).max(b.min_binding_size);
        }
    }
    minimums
}

/// The alignment of a vertex attribute's address: its component size.
pub(super) fn vertex_alignment(format: VertexFormat) -> u64 {
    if format == VertexFormat::Unorm8x4 {
        1
    } else {
        4
    }
}

pub(super) fn vertex_width(format: VertexFormat) -> u64 {
    match format {
        VertexFormat::Float32 | VertexFormat::Uint32 | VertexFormat::Unorm8x4 => 4,
        VertexFormat::Float32x2 => 8,
        VertexFormat::Float32x3 => 12,
        VertexFormat::Float32x4 => 16,
    }
}

#[cfg(test)]
mod capability_preflight_tests {
    use super::*;
    use exact_gpu_manifest::vulkan::StageInterface;

    #[test]
    fn mixed_heap_widths_count_each_descriptor() {
        let sets = [BindingKind::TextureHeap, BindingKind::TextureHeap8].map(|kind| {
            [BindingLayout {
                binding: 0,
                visibility: Stages::Fragment,
                kind,
            }]
        });
        let sets = [&sets[0][..], &sets[1][..]];
        let mut limits = vk::PhysicalDeviceLimits {
            max_bound_descriptor_sets: 2,
            max_per_stage_descriptor_sampled_images: 12,
            max_descriptor_set_sampled_images: 12,
            max_per_stage_resources: 12,
            ..Default::default()
        };
        layout_totals(&sets, &limits).unwrap();
        limits.max_per_stage_descriptor_sampled_images = 11;
        assert!(layout_totals(&sets, &limits).is_err());
        limits.max_per_stage_descriptor_sampled_images = 12;
        limits.max_descriptor_set_sampled_images = 11;
        assert!(layout_totals(&sets, &limits).is_err());
    }

    fn f16_artifact() -> BakedVulkanShader {
        let mut a = BakedVulkanShader {
            reflection: ShaderReflection {
                key: ShaderKey([0; 32]),
                entries: vec![ShaderEntryReflection {
                    name: "vs".into(),
                    stage: Stages::Vertex,
                    vertex_inputs: vec![],
                    bindings: vec![],
                }],
            },
            vertex_layouts: vec![[0; 32]],
            manifest_sha256: [0; 32],
            modules: vec![vec![
                0x0723_0203,
                0x0001_0300,
                0,
                2,
                0,
                2 << 16 | 17,
                1,
                2 << 16 | 17,
                9,
                4 << 16 | 15,
                0,
                1,
                0x7376,
            ]],
            interfaces: vec![StageInterface::default()],
        };
        a.manifest_sha256 = a.digest();
        a
    }

    #[test]
    fn shader_images_follow_the_installing_devices_grants() {
        use BindingKind::*;
        for (kind, extended) in [
            (StorageTextureWriteRg16Float, true),
            (StorageTextureWriteR8Unorm, true),
            (TextureHeap, false),
            (TextureHeap8, false),
        ] {
            let mut artifact = f16_artifact();
            artifact.reflection.entries[0]
                .bindings
                .push(ShaderBindingReflection {
                    group: 0,
                    binding: 0,
                    kind,
                    visibility: Stages::Vertex,
                    min_binding_size: 0,
                });
            check_shader_images(&artifact, extended, !extended).unwrap();
            assert!(check_shader_images(&artifact, !extended, extended).is_err());
        }
        for (capability, extended, indexing) in [
            (49, true, false),
            (29, false, true),
            (5307, false, true),
            // Mesh storage indexing does not imply sampled image indexing.
            (5301, false, false),
        ] {
            let mut artifact = f16_artifact();
            artifact.modules[0][8] = capability;
            artifact.manifest_sha256 = artifact.digest();
            artifact.verify().unwrap();
            check_shader_images(&artifact, extended, indexing).unwrap();
            assert_eq!(
                check_shader_images(&artifact, false, false).is_err(),
                extended || indexing
            );
        }
    }

    #[test]
    fn unrelated_half_requires_a_grant_even_with_the_same_interface() {
        let half = f16_artifact();
        let mut other = half.clone();
        other.modules[0].drain(7..9);
        other.reflection.key = ShaderKey([42; 32]);
        other.manifest_sha256 = other.digest();
        let bytes = exact_gpu_manifest::encode_vulkan_manifest(&[half, other]).unwrap();
        let mut artifacts = exact_gpu_manifest::decode_vulkan_manifest(&bytes).unwrap();
        omit_half_variants(&mut artifacts).unwrap();
        assert!(artifacts.iter().any(|a| {
            check_shader_capabilities(a, Capabilities::BASE_INSTANCE, false).is_err()
        }));
    }

    #[test]
    fn a_portable_sibling_lets_a_device_skip_only_the_half_module() {
        let mut half = f16_artifact();
        let mut full = half.clone();
        full.modules[0].drain(7..9);
        full.reflection.key = ShaderKey([1; 32]);
        full.manifest_sha256 = full.digest();
        half.record_fallback(full.reflection.key).unwrap();
        let mut artifacts = vec![half.clone()];
        omit_half_variants(&mut artifacts).unwrap();
        assert_eq!(artifacts.len(), 1);
        let mut unrelated = full.clone();
        unrelated.reflection.key = ShaderKey([42; 32]);
        unrelated.manifest_sha256 = unrelated.digest();
        artifacts.push(unrelated.clone());
        omit_half_variants(&mut artifacts).unwrap();
        assert_eq!(artifacts, [half.clone(), unrelated]);
        artifacts[1] = full.clone();
        omit_half_variants(&mut artifacts).unwrap();
        assert_eq!(artifacts, [full]);
        half.manifest_sha256[0] ^= 1;
        artifacts.push(half);
        assert!(omit_half_variants(&mut artifacts).is_err());
    }

    #[test]
    fn seeded_f16_spirv_is_refused_without_shader_f16_capability() {
        let artifact = f16_artifact();
        artifact.verify().expect("valid f16 manifest");
        assert!(check_shader_capabilities(&artifact, Capabilities::SHADER_F16, false).is_ok());
        let err = check_shader_capabilities(&artifact, Capabilities::BASE_INSTANCE, true)
            .expect_err("F16 SPIR-V must be refused when ShaderF16 is absent");
        assert!(err.contains("ShaderF16"), "{err}");
        let mut buffer = artifact;
        buffer.modules[0][8] = 4433;
        assert!(check_shader_capabilities(&buffer, Capabilities::SHADER_F16, false).is_err());
        assert!(check_shader_capabilities(&buffer, Capabilities::SHADER_F16, true).is_ok());
    }

    #[test]
    fn seeded_transient_attachment_usage_and_missing_heap_are_refused() {
        let ok = TextureDesc {
            size: Size {
                width: 64,
                height: 64,
            },
            format: Format::Rgba8Unorm,
            usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::TRANSIENT,
            samples: SampleCount::Four,
            layers: 0,
        };
        assert!(check_transient_texture(&ok, 1, true).is_ok());
        let usage = cv::texture_usage(&ok, true);
        assert!(usage.contains(vk::ImageUsageFlags::TRANSIENT_ATTACHMENT));
        assert!(!usage.contains(vk::ImageUsageFlags::TRANSFER_DST));
        assert!(!usage.contains(vk::ImageUsageFlags::TRANSFER_SRC));

        assert!(check_transient_texture(&ok, 1, false).is_err());
        let bad_copy = TextureDesc {
            usage: ok.usage | TextureUsage::COPY_SRC,
            ..ok.clone()
        };
        assert!(check_transient_texture(&bad_copy, 1, true).is_err());
        let bad_sample = TextureDesc {
            usage: ok.usage | TextureUsage::TEXTURE_BINDING,
            ..ok
        };
        assert!(check_transient_texture(&bad_sample, 1, true).is_err());
    }

    #[test]
    fn seeded_compute_workgroup_size_limits_are_refused() {
        let limits = vk::PhysicalDeviceLimits {
            max_compute_work_group_invocations: 256,
            max_compute_work_group_size: [128, 128, 64],
            ..Default::default()
        };

        // Within limits passes.
        assert!(check_compute_workgroup_size([16, 16, 1], &limits).is_ok());

        // Seed 1: product exceeds max_compute_work_group_invocations (16 * 16 * 2 = 512 > 256).
        let err = check_compute_workgroup_size([16, 16, 2], &limits).unwrap_err();
        assert!(err.contains("workgroup_size"), "{err}");

        // Seed 2: individual axis exceeds max_compute_work_group_size[0] (256 > 128).
        let err = check_compute_workgroup_size([256, 1, 1], &limits).unwrap_err();
        assert!(err.contains("workgroup_size"), "{err}");

        // Seed 3: z axis exceeds max_compute_work_group_size[2] (65 > 64).
        let err = check_compute_workgroup_size([1, 1, 65], &limits).unwrap_err();
        assert!(err.contains("workgroup_size"), "{err}");

        // Seed 4: zero component refused.
        assert!(check_compute_workgroup_size([0, 1, 1], &limits).is_err());

        // End-to-end extraction from SPIR-V compute words + limit check.
        let spirv_words = vec![
            0x0723_0203,
            0x0001_0300,
            0,
            2,
            0,
            2 << 16 | 17,
            1,
            4 << 16 | 15,
            5,
            1,
            0x7363,
            6 << 16 | 16,
            1,
            17,
            32,
            16,
            1,
        ];
        let extracted = exact_gpu_manifest::vulkan::spirv_compute_local_size(&spirv_words).unwrap();
        assert_eq!(extracted, [32, 16, 1]);
        assert!(check_compute_workgroup_size(extracted, &limits).is_err());
    }
}
