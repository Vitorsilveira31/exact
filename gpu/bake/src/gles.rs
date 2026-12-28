//! GLSL for OpenGL ES 3.1, for Android devices with no usable Vulkan driver.
//!
//! ES 3.1 lets a driver offer no storage buffer to a vertex or fragment shader, so each one is
//! read from an integer texture (`lower`). `exact_gpu_manifest::gles` is the artifact.
//! A read outside a storage buffer gives an undefined value, as `texelFetch` does.
mod lower;

use crate::{PlatformShader, ShaderPlatform, reflect::Shader};
use exact_gpu_device::{Capabilities, Format, ShaderEntryReflection, Stages};
use exact_gpu_manifest::gles::GlesShader;
use naga::{
    back::glsl,
    compact::{KeepUnused, compact},
    valid::{Capabilities as Valid, ValidationFlags, Validator},
};

/// The OpenGL ES 3.1 target of `GameTarget::Platform`. A vertex stage that reads the instance
/// index declares `uniform uint naga_vs_first_instance`, which the device sets for each draw.
pub struct Gles;

impl ShaderPlatform for Gles {
    fn name(&self) -> &str {
        "gles"
    }
    fn abi(&self) -> &str {
        "gles-310/naga-31.0.1/storage-rgba32ui-1024/rgba8/1"
    }
    fn capabilities(&self) -> Capabilities {
        Capabilities::BASE_INSTANCE
    }
    fn target_format(&self) -> Format {
        Format::Rgba8Unorm
    }
    fn compile(
        &self,
        shader: &PlatformShader<'_>,
        entry: &ShaderEntryReflection,
    ) -> Result<Vec<u8>, String> {
        translate(shader.wgsl, entry).map(|shader| shader.encode())
    }
    fn validate(&self, entry: &ShaderEntryReflection, artifact: &[u8]) -> Result<(), String> {
        GlesShader::decode(entry.stage, artifact).map(drop)
    }
}

fn translate(wgsl: &str, entry: &ShaderEntryReflection) -> Result<GlesShader, String> {
    if entry.stage == Stages::Compute {
        return Err(
            "the GLES target has no compute stage; fix: bake this game for Vulkan only".into(),
        );
    }
    let Shader { module, info, .. } = Shader::parse(wgsl)?;
    let entries = &module.entry_points;
    let index = entries.iter().position(|e| e.name == entry.name);
    let index = index.ok_or("no such entry point")?;
    let mut lowered = lower::lower(&module, &info, index)?;
    compact(&mut lowered.module, KeepUnused::No);
    let (binding_map, slots, facts) = lowered.units(entry.stage);
    let module = lowered.module;
    let info = Validator::new(ValidationFlags::all(), Valid::all())
        .validate(&module)
        .map_err(|e| format!("the lowered shader is invalid: {}", e.emit_to_string(wgsl)))?;
    let options = glsl::Options {
        version: glsl::Version::new_gles(310),
        writer_flags: glsl::WriterFlags::ADJUST_COORDINATE_SPACE
            | glsl::WriterFlags::FORCE_POINT_SIZE,
        binding_map,
        ..Default::default()
    };
    let pipeline = glsl::PipelineOptions {
        shader_stage: module.entry_points[0].stage,
        entry_point: entry.name.clone(),
        multiview: None,
    };
    let mut glsl = String::new();
    glsl::Writer::new(
        &mut glsl,
        &module,
        &info,
        &options,
        &pipeline,
        Default::default(),
    )
    .and_then(|mut writer| writer.write())
    .map_err(|e| format!("GLSL ES 3.10: {e}"))?;
    Ok(GlesShader { glsl, slots, facts })
}

#[cfg(test)]
mod tests;
