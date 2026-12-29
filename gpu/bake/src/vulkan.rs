#[path = "coordinate_one.rs"]
mod coordinate_one;
use crate::reflect::{Shader, interfaces};
use exact_gpu_device::VertexLayout;
use exact_gpu_manifest::{check_vertex_layout, vertex_layouts_digest, vulkan::BakedVulkanShader};
use naga::{
    back::spv::{self, BindingInfo, Capability, WriterFlags},
    proc::{BoundsCheckPolicies, BoundsCheckPolicy},
};
use std::{
    collections::BTreeSet,
    io::Write,
    path::{Path, PathBuf},
    process::{Command, Stdio},
};

/// The oldest SPIRV-Tools that a build takes, and the one that the checks of this repository use.
/// An older `spirv-val` can accept an invalid module, such as one whose vector constant has a
/// constituent of another type.
pub(crate) const OLDEST: (u32, u32) = (2025, 1);

/// Reads the version from a line such as `SPIRV-Tools v2025.1 v2025.1.rc1-0-gabc`.
pub(crate) fn version(line: &[u8]) -> Option<(u32, u32)> {
    let line = std::str::from_utf8(line).ok()?;
    let (year, rest) = line.strip_prefix("SPIRV-Tools v")?.split_once('.')?;
    let number = rest.split(|c: char| !c.is_ascii_digit()).next()?;
    Some((year.parse().ok()?, number.parse().ok()?))
}

pub struct SpirvValidator(PathBuf);

impl SpirvValidator {
    pub fn open(path: impl AsRef<Path>) -> Result<Self, String> {
        let path = path.as_ref();
        let (year, number) = OLDEST;
        let fix = format!(
            "fix: install SPIRV-Tools {year}.{number} or later, on a Mac with `brew install spirv-tools`, and put its spirv-val on the PATH or its path in EXACT_SPIRV_VAL"
        );
        let result = Command::new(path)
            .arg("--version")
            .output()
            .map_err(|err| format!("cannot run spirv-val: {err}; {fix}"))?;
        if !result.status.success() || version(&result.stdout) < Some(OLDEST) {
            let line = String::from_utf8_lossy(&result.stdout);
            let found = line.lines().next().unwrap_or("no version");
            return Err(format!("SPIR-V validator version mismatch, {found}; {fix}"));
        }
        Ok(Self(path.into()))
    }

    /// Validates one compiled SPIR-V module against Vulkan 1.1 with this validator.
    pub fn validate_module(&self, words: &[u32]) -> Result<(), String> {
        let mut child = Command::new(&self.0)
            .args(["--target-env", "vulkan1.1", "-"])
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .spawn()
            .map_err(|e| format!("cannot run spirv-val: {e}"))?;
        let bytes: Vec<_> = words.iter().flat_map(|w| w.to_le_bytes()).collect();
        let write = child.stdin.take().expect("piped stdin").write_all(&bytes);
        let output = child
            .wait_with_output()
            .map_err(|e| format!("spirv-val: {e}"))?;
        if !output.status.success() {
            return Err(format!(
                "spirv-val rejected the shader: {}",
                String::from_utf8_lossy(&output.stderr)
            ));
        }
        write.map_err(|e| format!("cannot send SPIR-V to spirv-val: {e}"))
    }
}

/// Bakes a module for each entry point, holding that entry point alone, and binds them to the
/// vertex layouts that may use them. `BakedVulkanShader::modules` says why.
pub fn bake_vulkan(
    wgsl: &str,
    layouts: &[&[VertexLayout]],
    validator: &SpirvValidator,
) -> Result<BakedVulkanShader, String> {
    bake_parsed(&Shader::parse(wgsl)?, layouts, validator)
}

pub(crate) fn bake_parsed(
    shader: &Shader,
    layouts: &[&[VertexLayout]],
    validator: &SpirvValidator,
) -> Result<BakedVulkanShader, String> {
    if shader.reflection.entries.len() != shader.module.entry_points.len()
        || shader.reflection.entries.is_empty()
    {
        return Err(
            "Vulkan bake requires vertex, fragment, or compute entries; fix: supply valid shader entry points"
                .into(),
        );
    }
    for layout in layouts {
        check_vertex_layout(&shader.reflection.entries, layout)?;
    }
    let modules = translate_modules(shader)?;
    for (entry, words) in shader.module.entry_points.iter().zip(&modules) {
        validator
            .validate_module(words)
            .map_err(|e| format!("{}: {e}", entry.name))?;
    }
    let mut artifact = BakedVulkanShader {
        reflection: shader.reflection.clone(),
        vertex_layouts: layouts
            .iter()
            .map(|layout| vertex_layouts_digest(layout))
            .collect::<BTreeSet<_>>()
            .into_iter()
            .collect(),
        manifest_sha256: [0; 32],
        interfaces: interfaces(&shader.module)?,
        modules,
    };
    artifact.manifest_sha256 = artifact.digest();
    artifact.verify()?;
    Ok(artifact)
}

pub(crate) fn translate_modules(shader: &Shader) -> Result<Vec<Vec<u32>>, String> {
    let restrict = BoundsCheckPolicy::Restrict;
    let mut options = spv::Options {
        force_loop_bounding: !crate::passes::bounded(&shader.module),
        lang_version: (1, 3),
        flags: WriterFlags::FORCE_POINT_SIZE
            | if shader.constants.is_empty() {
                WriterFlags::empty()
            } else {
                WriterFlags::DEBUG
            },
        fake_missing_bindings: false,
        binding_map: shader
            .module
            .global_variables
            .iter()
            .filter_map(|(_, v)| {
                let b = v.binding?;
                Some((
                    b,
                    BindingInfo {
                        descriptor_set: b.group,
                        binding: b.binding,
                        binding_array_size: match shader.module.types[v.ty].inner {
                            naga::TypeInner::BindingArray {
                                size: naga::ArraySize::Constant(n),
                                ..
                            } => Some(n.get()),
                            _ => None,
                        },
                        external_texture: false,
                    },
                ))
            })
            .collect(),
        capabilities: Some(
            [
                Capability::Shader,
                Capability::Int64,
                Capability::Int64Atomics,
                Capability::Int64ImageEXT,
                Capability::GroupNonUniform,
                Capability::GroupNonUniformVote,
                Capability::GroupNonUniformArithmetic,
                Capability::GroupNonUniformBallot,
                Capability::GroupNonUniformShuffle,
                Capability::GroupNonUniformShuffleRelative,
                Capability::Float16,
                Capability::ImageQuery,
                Capability::StorageImageExtendedFormats,
                Capability::ShaderNonUniform,
                Capability::SampledImageArrayNonUniformIndexing,
                Capability::SampledImageArrayDynamicIndexing,
                Capability::DerivativeControl,
                Capability::Sampled1D,
                Capability::Image1D,
                Capability::StorageBuffer16BitAccess,
                Capability::UniformAndStorageBuffer16BitAccess,
            ]
            .into_iter()
            .collect(),
        ),
        bounds_check_policies: BoundsCheckPolicies {
            index: restrict,
            buffer: restrict,
            image_load: restrict,
            binding_array: restrict,
        },
        use_storage_input_output_16: false,
        ..Default::default()
    };
    let mut modules = Vec::new();
    for entry in &shader.module.entry_points {
        let scratch = crate::passes::scratch(shader, modules.len());
        options.zero_initialize_workgroup_memory = if scratch.initialized {
            spv::ZeroInitializeWorkgroupMemoryMode::None
        } else {
            spv::ZeroInitializeWorkgroupMemoryMode::Polyfill
        };
        options.bounds_check_policies.index =
            if entry.stage == naga::ShaderStage::Compute && scratch.indices_safe {
                BoundsCheckPolicy::Unchecked
            } else {
                restrict
            };
        let pipeline = spv::PipelineOptions {
            shader_stage: entry.stage,
            entry_point: entry.name.clone(),
        };
        let mut words = spv::write_vec(&shader.module, &shader.info, &options, Some(&pipeline))
            .map_err(|e| format!("Vulkan shader translation of {}: {e}", entry.name))?;
        // Naga declares both storage capabilities even for local arithmetic.
        // Devices can grant Float16 without either kind of buffer access.
        if !crate::half::half_buffers(&shader.module) {
            let mut i = 5;
            while words[i] == (2 << 16 | spirv::Op::Capability as u32) {
                if matches!(words[i + 1], 4433 | 4434) {
                    words.drain(i..i + 2);
                } else {
                    i += 2;
                }
            }
        }
        coordinate_one::match_coordinate_type(&mut words);
        crate::specialize::spirv(shader, modules.len(), &mut words)?;
        crate::inspect::spirv(shader, modules.len(), &words)?;
        modules.push(words);
    }
    Ok(modules)
}

#[cfg(test)]
mod tests {
    use super::*;

    const SHADER: &str = "@vertex fn vs() -> @builtin(position) vec4f { return vec4f(0.); }";

    const SUBGROUP: &str = "@group(0) @binding(0) var<storage,read_write> out: array<u32>;
        @compute @workgroup_size(32) fn sum(@builtin(local_invocation_index) i:u32) {
            out[i] = subgroupBroadcastFirst(i) + subgroupExclusiveAdd(i);
        }";

    #[test]
    fn subgroup_arithmetic_and_broadcast_are_visible_in_the_module() {
        let modules = translate_modules(&Shader::parse(SUBGROUP).unwrap()).unwrap();
        assert!(exact_gpu_manifest::vulkan::spirv_uses_subgroups(
            &modules[0]
        ));
    }

    fn visibility_modules(shader: Shader) -> BakedVulkanShader {
        let mut artifact = BakedVulkanShader {
            modules: translate_modules(&shader).unwrap(),
            reflection: shader.reflection,
            interfaces: interfaces(&shader.module).unwrap(),
            vertex_layouts: vec![],
            manifest_sha256: [0; 32],
        };
        artifact.manifest_sha256 = artifact.digest();
        artifact.verify().unwrap();
        artifact
    }

    #[test]
    fn packed_visibility_uses_int64_atomics() {
        let shader = Shader::parse(
            "@group(0) @binding(0) var<storage,read_write> pixels: array<atomic<u64>>;
            @compute @workgroup_size(1) fn visibility(@builtin(global_invocation_id) id: vec3u) {
                atomicMax(&pixels[id.x], (u64(id.y) << 32u) | u64(id.z));
            }",
        )
        .unwrap();
        let artifact = visibility_modules(shader);
        assert!(exact_gpu_manifest::vulkan::spirv_uses_int64(
            &artifact.modules[0]
        ));
        assert!(
            artifact.modules[0]
                .windows(2)
                .any(|op| op == [2 << 16 | 17, 12])
        );
    }

    const ATOMIC_DEPTH: &str = "
        @group(0) @binding(0) var depth: texture_storage_2d<r32uint,atomic>;
        @group(0) @binding(1) var<storage,read_write> result: array<u32>;
        @compute @workgroup_size(1) fn clear() {
            textureStore(depth, vec2i(0), vec4u(0xffffffffu));
        }
        @compute @workgroup_size(1) fn reduce(@builtin(global_invocation_id) id: vec3u) {
            textureAtomicMin(depth, vec2i(0), 8u - id.x);
        }
        @compute @workgroup_size(1) fn resolve() {
            result[0] = textureLoad(depth, vec2i(0)).x;
        }";

    #[test]
    fn fragment_cannot_load_an_atomic_storage_image() {
        let wgsl = "
        @group(0) @binding(0) var depth: texture_storage_2d<r32uint,atomic>;
        @fragment fn read() -> @location(0) u32 {
            return textureLoad(depth, vec2i(0)).x;
        }";
        let Err(reason) = Shader::parse(wgsl) else {
            panic!("accepted atomic fragment binding")
        };
        assert!(reason.contains("compute"), "{reason}");
    }

    #[test]
    fn atomic_depth_image() {
        let artifact = visibility_modules(Shader::parse(ATOMIC_DEPTH).unwrap());
        assert!(crate::translate_metal(ATOMIC_DEPTH, &[]).is_err());
        assert!(artifact.modules[1].contains(&(7 << 16 | spirv::Op::AtomicUMin as u32)));
        let bytes =
            exact_gpu_manifest::encode_vulkan_manifest(std::slice::from_ref(&artifact)).unwrap();
        assert_eq!(
            exact_gpu_manifest::decode_vulkan_manifest(&bytes).unwrap(),
            std::slice::from_ref(&artifact)
        );
        for entry in &artifact.reflection.entries {
            assert_eq!(
                entry.bindings[0].kind,
                exact_gpu_device::BindingKind::StorageTextureAtomicR32Uint
            );
        }
        let mut forged = artifact;
        forged.reflection.entries[0].bindings[0].kind =
            exact_gpu_device::BindingKind::StorageTextureWriteR32Uint;
        assert!(forged.verify().is_err());
    }

    #[test]
    fn visibility_image_atomic64() {
        let shader = Shader::parse(
            "@group(0) @binding(0) var pixels: texture_storage_2d<r64uint,atomic>;
            @compute @workgroup_size(1) fn visibility(@builtin(global_invocation_id) id: vec3u) {
                textureAtomicMax(pixels, vec2i(id.xy), u64(id.z));
            }",
        )
        .unwrap();
        let artifact = visibility_modules(shader);
        assert!(exact_gpu_manifest::vulkan::spirv_uses_image_atomic64(
            &artifact.modules[0]
        ));
        assert_eq!(
            artifact.reflection.entries[0].bindings[0].kind,
            exact_gpu_device::BindingKind::StorageTextureAtomicR64Uint
        );
    }

    fn pinned_validator() -> SpirvValidator {
        SpirvValidator::open(
            std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into()),
        )
        .unwrap()
    }

    #[test]
    #[ignore = "requires the pinned SPIR-V validator"]
    fn vulkan_bake_passes_the_pinned_validator() {
        let validator = pinned_validator();
        bake_vulkan(ATOMIC_DEPTH, &[], &validator).unwrap();
        bake_vulkan(SUBGROUP, &[&[]], &validator).unwrap();
        let artifact = bake_vulkan(SHADER, &[&[]], &validator).unwrap();
        assert_eq!(artifact.modules[0][1], 0x0001_0300);
        artifact.verify().unwrap();
        // Verification admits each module only with its one reflected entry point.
        let two =
            format!("{SHADER} @fragment fn fs() -> @location(0) vec4f {{ return vec4f(1.); }}");
        let artifact = bake_vulkan(&two, &[&[]], &validator).unwrap();
        assert_eq!(artifact.modules.len(), 2);
        artifact.verify().unwrap();
    }

    #[test]
    #[ignore = "requires the pinned SPIR-V validator"]
    fn unsigned_texture_coordinates_keep_their_bounds_check() {
        let validator = pinned_validator();
        let source = "@group(0) @binding(0) var t: texture_2d<f32>;
            @fragment fn f(@builtin(position) p: vec4f) -> @location(0) vec4f {
                return textureLoad(t, vec2u(p.xy), 0);
            }";
        let shader = bake_vulkan(source, &[&[]], &validator).unwrap();
        // The coordinate's composite holds the unsigned constant 1.
        let words = &shader.modules[0];
        let (mut unsigned, mut vector) = (0, 0);
        let (mut ones, mut composites) = (Vec::new(), Vec::new());
        let mut at = 5;
        while at < words.len() {
            let n = (words[at] >> 16) as usize;
            let op = spirv::Op::from_u32(words[at] & 0xffff);
            match (op, &words[at + 1..at + n]) {
                (Some(spirv::Op::TypeInt), [id, 32, 0]) => unsigned = *id,
                (Some(spirv::Op::TypeVector), [id, t, 2]) if *t == unsigned => vector = *id,
                (Some(spirv::Op::Constant), [t, id, 1]) if *t == unsigned => ones.push(*id),
                (Some(spirv::Op::ConstantComposite), [t, _, parts @ ..]) if *t == vector => {
                    composites.push(parts.to_vec())
                }
                _ => (),
            }
            at += n;
        }
        assert_eq!(composites.len(), 1);
        assert!(
            composites[0].iter().all(|c| ones.contains(c)),
            "{composites:?}"
        );
        // Recreate the writer's signed constituent in the same validated module.
        let mut words = shader.modules[0].clone();
        let (mut signed, mut unsigned, mut vector, mut signed_one) = (0, 0, 0, 0);
        let mut changed = 0;
        let mut at = 5;
        while at < words.len() {
            let n = (words[at] >> 16) as usize;
            let op = spirv::Op::from_u32(words[at] & 0xffff);
            match (op, &mut words[at + 1..at + n]) {
                (Some(spirv::Op::TypeInt), [id, 32, 1]) => signed = *id,
                (Some(spirv::Op::TypeInt), [id, 32, 0]) => unsigned = *id,
                (Some(spirv::Op::TypeVector), [id, t, 2]) if *t == unsigned => vector = *id,
                (Some(spirv::Op::Constant), [t, id, 1]) if *t == signed => signed_one = *id,
                (Some(spirv::Op::ConstantComposite), [t, _, x, y])
                    if *t == vector && signed_one != 0 =>
                {
                    *x = signed_one;
                    *y = signed_one;
                    changed += 1;
                }
                _ => (),
            }
            at += n;
        }
        assert_eq!(changed, 1);
        assert!(
            validator
                .validate_module(&words)
                .unwrap_err()
                .contains("vector element type")
        );
    }

    #[test]
    fn a_vertex_layout_whose_types_disagree_with_the_shader_is_refused() {
        use exact_gpu_device::{VertexAttribute, VertexFormat, VertexStep};
        let wgsl = "@vertex fn vs(@location(0) i: u32, @location(1) p: vec2f) -> @builtin(position) vec4f { return vec4f(p, f32(i), 1.); }";
        let reflection = Shader::parse(wgsl).unwrap().reflection;
        let layout = |first| {
            vec![VertexLayout {
                stride: 12,
                step: VertexStep::Vertex,
                attributes: vec![
                    VertexAttribute {
                        format: first,
                        offset: 0,
                        location: 0,
                    },
                    VertexAttribute {
                        format: VertexFormat::Float32x2,
                        offset: 4,
                        location: 1,
                    },
                ],
            }]
        };
        check_vertex_layout(&reflection.entries, &layout(VertexFormat::Uint32)).unwrap();
        let error =
            check_vertex_layout(&reflection.entries, &layout(VertexFormat::Float32)).unwrap_err();
        assert!(error.contains("disagrees"), "{error}");
    }

    #[test]
    fn vulkan_f16_shader_emits_f16_capabilities_and_passes_manifest_verify() {
        let wgsl = "enable f16;
            struct Params { tint: vec4<f16> }
            @group(0) @binding(0) var<uniform> params: Params;
            @group(0) @binding(1) var<storage, read> weights: array<vec4<f16>>;
            @vertex fn vs() -> @builtin(position) vec4f { return vec4f(0., 0., 0., 1.); }
            @fragment fn fs() -> @location(0) vec4f {
                let c = params.tint + weights[0];
                return vec4f(f32(c.x), f32(c.y), f32(c.z), f32(c.w));
            }";
        let shader = Shader::parse(wgsl).expect("parse f16 WGSL");
        let modules = translate_modules(&shader).expect("translate f16 SPIR-V");
        let mut artifact = BakedVulkanShader {
            reflection: shader.reflection,
            vertex_layouts: vec![vertex_layouts_digest(&[])],
            manifest_sha256: [0; 32],
            interfaces: interfaces(&shader.module).expect("interfaces"),
            modules,
        };
        artifact.manifest_sha256 = artifact.digest();
        artifact
            .verify()
            .expect("f16 SPIR-V passes manifest verify");
        assert!(artifact.requires_shader_f16());

        let buffers = exact_gpu_manifest::vulkan::spirv_uses_half_buffers;
        assert!(artifact.modules.iter().any(|m| buffers(m)));
        let local = Shader::parse(
            "enable f16;
            @fragment fn f(@location(0) c: vec4f) -> @location(0) vec4f {
                return vec4f(vec4h(c) * 0.5h);
            }",
        )
        .unwrap();
        let local = translate_modules(&local).unwrap();
        assert!(exact_gpu_manifest::vulkan::spirv_uses_f16(&local[0]));
        assert!(!buffers(&local[0]));

        let plain = Shader::parse(SHADER).expect("parse plain WGSL");
        let plain_words = translate_modules(&plain).expect("translate plain SPIR-V");
        assert!(!exact_gpu_manifest::vulkan::spirv_uses_f16(&plain_words[0]));
    }

    #[test]
    #[ignore = "requires the pinned SPIR-V validator"]
    fn seeded_vulkan_spirv_instruction_is_refused() {
        let validator = pinned_validator();
        let mut artifact = bake_vulkan(SHADER, &[&[]], &validator).unwrap();
        artifact.modules[0][5] &= 0xffff;
        let error = validator.validate_module(&artifact.modules[0]).unwrap_err();
        assert!(error.contains("word count"), "{error}");
    }
}
