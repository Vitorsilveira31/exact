//! Shaders for a platform whose compiler lives outside this repository (LLP 1225.000 D4).
use crate::reflect::Shader;
use exact_gpu_device::{
    Capabilities, Format, ShaderEntryReflection, ShaderReflection, VertexLayout,
};
use exact_gpu_manifest::{check_vertex_layout, platform::BakedPlatformShader};

/// One WGSL module and everything its pipelines draw with.
pub struct PlatformShader<'a> {
    pub wgsl: &'a str,
    pub reflection: &'a ShaderReflection,
    /// Every distinct vertex layout, one slice for each.
    pub vertex_layouts: &'a [&'a [VertexLayout]],
}

/// A platform package's shader target: its profile, its compiler and its validator.
/// Exact selects the shaders, checks their layouts, and writes and hashes the bundle.
pub trait ShaderPlatform: Sync {
    /// The target's name in a bake's messages and metadata.
    fn name(&self) -> &str;
    /// Everything a compiled artifact depends on: the target, the compiler's version and
    /// flags, the binding rules, the capabilities and the pixel format. The device decodes a
    /// bundle with the same text, so change it whenever one of them changes.
    fn abi(&self) -> &str;
    /// What the platform's device answers from `Device::capabilities`. Exact selects shaders by it.
    fn capabilities(&self) -> Capabilities;
    /// The surface's pixel format, `Rgba8Unorm` or `Bgra8Unorm`.
    fn target_format(&self) -> Format;
    /// Compiles one entry point of `shader`.
    fn compile(
        &self,
        shader: &PlatformShader<'_>,
        entry: &ShaderEntryReflection,
    ) -> Result<Vec<u8>, String>;
    /// Refuses an artifact the platform would not load. It runs on each artifact as it is
    /// compiled, and again when a bundle is verified.
    fn validate(&self, entry: &ShaderEntryReflection, artifact: &[u8]) -> Result<(), String>;
}

/// Two platforms are one target when their artifacts are interchangeable.
impl PartialEq for dyn ShaderPlatform {
    fn eq(&self, other: &Self) -> bool {
        (self.name(), self.abi()) == (other.name(), other.abi())
    }
}
impl Eq for dyn ShaderPlatform {}
impl std::fmt::Debug for dyn ShaderPlatform {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(self.name())
    }
}

/// Compiles and validates every entry point of one module with the platform's toolchain.
pub fn bake_platform(
    wgsl: &str,
    layouts: &[&[VertexLayout]],
    platform: &dyn ShaderPlatform,
) -> Result<BakedPlatformShader, String> {
    let Shader {
        module, reflection, ..
    } = Shader::parse(wgsl)?;
    if reflection.entries.len() != module.entry_points.len() {
        return Err(
            "platform bake requires vertex, fragment, or compute entries; fix: supply valid shader entry points"
                .into(),
        );
    }
    for layout in layouts {
        check_vertex_layout(&reflection.entries, layout)?;
    }
    let shader = PlatformShader {
        wgsl,
        reflection: &reflection,
        vertex_layouts: layouts,
    };
    let artifacts = reflection
        .entries
        .iter()
        .map(|entry| {
            platform
                .compile(&shader, entry)
                .and_then(|artifact| platform.validate(entry, &artifact).map(|()| artifact))
                .map_err(|e| format!("{} {}: {e}", platform.name(), entry.name))
        })
        .collect::<Result<Vec<_>, _>>()?;
    BakedPlatformShader::new(platform.abi(), reflection, layouts, artifacts)
}
