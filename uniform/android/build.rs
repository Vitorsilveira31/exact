//! Compiles the renderer's shader for Vulkan. The executor admits only the bundle whose digest it was
//! built with, `uniform/checks/tests/vulkan.sha256`.
use std::{env, fs, path::Path};

fn main() {
    println!("cargo::rerun-if-changed=build.rs");
    println!("cargo::rerun-if-env-changed=EXACT_SPIRV_VAL");
    let out = Path::new(&env::var_os("OUT_DIR").unwrap()).join("page.shader");
    let shader = match env::var("CARGO_CFG_TARGET_OS").as_deref() {
        Ok("android") => shader(),
        _ => vec![],
    };
    fs::write(out, shader).unwrap();
}

fn shader() -> Vec<u8> {
    let validator = env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into());
    let validator = exact_gpu_bake::SpirvValidator::open(validator).unwrap();
    let layout = [exact_uniform::vertex_layout()];
    let wgsl = exact_uniform::PAGE_WGSL;
    let shader = exact_gpu_bake::bake_vulkan(wgsl, &[&layout], &validator).unwrap();
    exact_gpu_manifest::encode_vulkan_manifest(&[shader]).unwrap()
}
