//! A shader compiled by a platform package's own toolchain. Exact holds its reflection,
//! vertex layouts and hashes; only the package reads the artifacts.
use crate::sha256;
use exact_gpu_device::{ShaderEntryReflection, ShaderReflection, Stages, VertexLayout};

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BakedPlatformShader {
    pub reflection: ShaderReflection,
    /// The digest of each vertex layout the module was baked for, in increasing order.
    pub vertex_layouts: Vec<[u8; 32]>,
    pub manifest_sha256: [u8; 32],
    /// One artifact for each reflected entry, in the reflection's order.
    pub artifacts: Vec<Vec<u8>>,
}

impl BakedPlatformShader {
    /// Orders the layouts and seals the record for `abi`.
    pub fn new(
        abi: &str,
        reflection: ShaderReflection,
        layouts: &[&[VertexLayout]],
        artifacts: Vec<Vec<u8>>,
    ) -> Result<Self, String> {
        let layouts: std::collections::BTreeSet<_> = layouts
            .iter()
            .map(|layout| crate::vertex_layouts_digest(layout))
            .collect();
        let mut shader = Self {
            reflection,
            vertex_layouts: layouts.into_iter().collect(),
            manifest_sha256: [0; 32],
            artifacts,
        };
        shader.manifest_sha256 = shader.digest(abi);
        shader.verify(abi)?;
        Ok(shader)
    }

    /// The artifact of a pipeline's stage, after the layout checks a built-in executor makes.
    /// Pass no layouts for a fragment or compute stage.
    pub fn artifact(
        &self,
        stage: Stages,
        name: &[u8],
        layouts: &[VertexLayout],
    ) -> Result<(&ShaderEntryReflection, &[u8]), String> {
        if stage == Stages::Vertex
            && self
                .vertex_layouts
                .binary_search(&crate::vertex_layouts_digest(layouts))
                .is_err()
        {
            return Err(
                "missing platform vertex layout; fix: bake this shader with its vertex layout"
                    .into(),
            );
        }
        let (entry, artifact) = self
            .reflection
            .entries
            .iter()
            .zip(&self.artifacts)
            .find(|(e, _)| e.stage == stage && e.name.as_bytes() == name)
            .ok_or(
                "platform shader entry mismatch; fix: name a baked entry of the correct stage",
            )?;
        if !crate::serves(entry, layouts) {
            return Err(format!(
                "platform vertex entry `{}` has incompatible attributes; fix: supply each location once with its reflected numeric kind",
                entry.name
            ));
        }
        Ok((entry, artifact))
    }

    pub fn digest(&self, abi: &str) -> [u8; 32] {
        crate::file::shader_digest(
            b"exact-platform-shader-v1\0",
            abi,
            &self.reflection,
            self.artifacts.iter().map(|artifact| sha256(artifact)),
            &self.vertex_layouts,
            &[],
        )
    }

    pub fn verify(&self, abi: &str) -> Result<(), String> {
        let entries = &self.reflection.entries;
        let mut identities = std::collections::BTreeSet::new();
        if entries.is_empty()
            || !entries
                .iter()
                .all(|e| !e.name.is_empty() && identities.insert((e.stage as u8, &e.name)))
        {
            return Err(
                "duplicate or empty platform shader entry identity; fix: rebuild the bundle".into(),
            );
        }
        if self.artifacts.len() != entries.len() || self.artifacts.iter().any(Vec::is_empty) {
            return Err(
                "platform record shape: one artifact for each reflected entry; fix: rebake".into(),
            );
        }
        if self.vertex_layouts.is_empty()
            || !self.vertex_layouts.windows(2).all(|pair| pair[0] < pair[1])
        {
            return Err("unordered or empty platform vertex layouts; fix: rebake".into());
        }
        if self.manifest_sha256 != self.digest(abi) {
            return Err("platform manifest SHA-256 mismatch; fix: load the matching bake".into());
        }
        Ok(())
    }
}
