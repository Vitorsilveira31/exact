//! Build-time shader translation and recording rewrite (LLP 1187 D3).
#![forbid(unsafe_code)]
pub mod canvas;
mod half;
mod reflect;
pub use half::check_shading;
mod rewrite;
pub use reflect::{reflect_wgsl, shader_key, validate_effect_snippet, validate_wgsl};
pub use rewrite::{
    RewrittenRecording, check_compute_entry, check_render_entries, rewrite_frames,
    rewrite_frames_source_only,
};

mod compiler;
mod inspect;
mod specialize;
pub use specialize::{Specialization, SpecializedShader};
mod metal;
pub use metal::{MetalTranslation, bake_metal, translate_metal};

/// Compiles Metal source to one library a source, for `target`, with the flags and
/// the toolchain a bake uses: for tests that need a library no bake writes.
pub fn compile_metal_source(
    sources: &[String],
    target: exact_gpu_manifest::MetalTarget,
    math_mode: exact_gpu_manifest::MetalMathMode,
) -> Result<Vec<Vec<u8>>, String> {
    compiler::compile(sources, target, math_mode).map(|(_, libraries)| libraries)
}

#[cfg(test)]
mod tests;

#[cfg(feature = "vulkan")]
mod vulkan;
#[cfg(feature = "vulkan")]
pub use game::Spirv;
#[cfg(feature = "vulkan")]
pub use vulkan::{SpirvValidator, bake_vulkan};

mod gles;
pub use gles::Gles;

// The translator's HLSL back end is built for Windows targets only, where the compiler and
// the validator that signs its output are installed (LLP 1187 §6, question 3).
#[cfg(target_os = "windows")]
mod dxil;
#[cfg(target_os = "windows")]
pub use dxil::{DxilCompiler, bake_dxil, translate_dxil};

mod platform;
pub use platform::{PlatformShader, ShaderPlatform, bake_platform};

mod surface;
pub use surface::{Call, REFUSED, bake_surface, check_surface, write_surfaces};

mod game;
pub use game::{GameShaderLedger, GameTarget, ShaderRequest, bake_game};
mod passes;

mod native;
pub use native::TrustedCompute;
