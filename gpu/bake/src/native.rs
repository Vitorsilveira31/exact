//! Native compute inputs for trusted build scripts only.
use crate::{compiler, metal, reflect::Shader};
use exact_gpu_device::Stages;
use exact_gpu_manifest::*;

/// One native kernel with a WGSL interface contract. The author must match
/// the entry, resource types, effective binding ranges, workgroup size and
/// feature requirements, restrict out-of-range accesses, initialize scratch
/// before use and guarantee termination. Native compilation and manifest
/// checks cannot establish those properties for arbitrary shader code.
/// Never accept native input from an untrusted recording.
pub struct TrustedCompute(Shader);

impl TrustedCompute {
    pub fn new(wgsl_contract: &str) -> Result<Self, String> {
        let shader = Shader::parse(wgsl_contract)?;
        if shader.module.entry_points.len() != 1
            || shader.reflection.entries.len() != 1
            || shader.reflection.entries[0].stage != Stages::Compute
        {
            return Err("native compute requires exactly one WGSL compute entry".into());
        }
        Ok(Self(shader))
    }

    /// Use the same kernel name and buffer slots, including the sizes buffer.
    pub fn metal_slots(&self) -> Result<MetalStageSlots, String> {
        let entry = &self.0.reflection.entries[0];
        let (mut stage, _) = metal::stage_slots(&self.0, 0, entry, &[])?;
        stage.entry_msl = entry.name.clone();
        Ok(stage)
    }

    fn key(&mut self, kind: &[u8], bytes: &[u8]) {
        let key = &mut self.0.reflection.key.0;
        *key = sha256(&[kind, &key[..], &sha256(bytes)].concat());
    }

    /// Use the returned variant's key when recording commands.
    pub fn bake_msl(
        mut self,
        source: &str,
        target: MetalTarget,
        math: MetalMathMode,
        uses_subgroups: bool,
    ) -> Result<BakedMetalVariant, String> {
        let stage = self.metal_slots()?;
        self.key(b"exact-native-msl\0", source.as_bytes());
        let (mut abi, libraries) = compiler::compile(&[source.to_owned()], target, math)?;
        abi.translator_version = "native-msl".into();
        let artifact = BakedMetalVariant::with_requirements(
            vec![],
            abi,
            self.0.reflection,
            vec![stage],
            libraries,
            uses_subgroups || metal::requires_compute_subgroups(&self.0.module),
        );
        artifact.verify(target, BUFFER_LIMIT, TEXTURE_LIMIT, SAMPLER_LIMIT)?;
        Ok(artifact)
    }

    /// Supply one Vulkan 1.1 module using WGSL group and binding numbers.
    #[cfg(feature = "vulkan")]
    pub fn bake_spirv(
        mut self,
        words: Vec<u32>,
        validator: &crate::SpirvValidator,
    ) -> Result<vulkan::BakedVulkanShader, String> {
        validator.validate_module(&words)?;
        if vulkan::spirv_compute_local_size(&words)? != self.0.workgroup_sizes[0] {
            return Err("native SPIR-V local size disagrees with WGSL contract".into());
        }
        self.key(
            b"exact-native-spirv\0",
            &words
                .iter()
                .flat_map(|w| w.to_le_bytes())
                .collect::<Vec<_>>(),
        );
        let mut artifact = vulkan::BakedVulkanShader {
            reflection: self.0.reflection,
            vertex_layouts: vec![],
            manifest_sha256: [0; 32],
            interfaces: crate::reflect::interfaces(&self.0.module)?,
            modules: vec![words],
        };
        artifact.manifest_sha256 = artifact.digest();
        artifact.verify()?;
        Ok(artifact)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const CONTRACT: &str = "@compute @workgroup_size(8) fn scale(){}";
    #[test]
    fn native_contract_and_identity() {
        assert!(TrustedCompute::new("@fragment fn f(){}").is_err());
        assert!(
            TrustedCompute::new(&format!(
                "{CONTRACT} @compute @workgroup_size(1) fn other(){{}}"
            ))
            .is_err()
        );
        let mut shader = TrustedCompute::new(CONTRACT).unwrap();
        let old = shader.0.reflection.key;
        shader.key(b"exact-native-msl\0", b"a");
        let mut other = TrustedCompute::new(CONTRACT).unwrap();
        other.key(b"exact-native-msl\0", b"b");
        assert_ne!(old, shader.0.reflection.key);
        assert_ne!(other.0.reflection.key, shader.0.reflection.key);
    }
    #[cfg(target_os = "macos")]
    #[test]
    fn native_msl_compiles_and_seals() {
        let shader = TrustedCompute::new(CONTRACT).unwrap();
        let variant = shader
            .bake_msl(
                "#include <metal_stdlib>\nkernel void scale(){}",
                MetalTarget::MacOs,
                MetalMathMode::Safe,
                true,
            )
            .unwrap();
        assert!(variant.requires_compute_subgroups);
        assert_eq!(variant.stages[0].entry_msl, "scale");
        assert_eq!(variant.stages[0].workgroup_size, [8, 1, 1]);
    }
    #[cfg(feature = "vulkan")]
    #[test]
    #[ignore = "requires pinned SPIR-V validator"]
    fn native_spirv_validates_contract() {
        let val =
            crate::SpirvValidator::open(std::env::var_os("EXACT_SPIRV_VAL").unwrap()).unwrap();
        let original = crate::bake_vulkan(CONTRACT, &[], &val).unwrap();
        let bake = |src: &str, words| TrustedCompute::new(src).unwrap().bake_spirv(words, &val);
        let words = &original.modules[0];
        let native = bake(CONTRACT, words.clone()).unwrap();
        assert_ne!(native.reflection.key, original.reflection.key);
        assert!(bake(&CONTRACT.replace("scale", "other"), words.clone()).is_err());
        assert!(bake(&CONTRACT.replace('8', "4"), words.clone()).is_err());
        assert!(bake(CONTRACT, words[..words.len() - 1].to_vec()).is_err());
    }
}
