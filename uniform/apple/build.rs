//! Compiles the renderer's shader for the system that this is built for.
use std::{env, fs, path::Path};

fn main() {
    println!("cargo::rerun-if-changed=build.rs");
    let out = Path::new(&env::var_os("OUT_DIR").unwrap()).join("page.shader");
    fs::write(out, shader()).unwrap();
}

#[cfg(target_os = "macos")]
fn shader() -> Vec<u8> {
    use exact_gpu_manifest::{MetalMathMode, MetalTarget, encode_metal_manifest};
    let target = env::var("CARGO_CFG_TARGET_OS").unwrap();
    let target = match (target.as_str(), env::var("CARGO_CFG_TARGET_ENV").as_deref()) {
        ("macos", _) => MetalTarget::MacOs,
        ("ios", Ok("sim")) => MetalTarget::IosSimulator,
        ("ios", _) => MetalTarget::Ios,
        other => panic!("no Metal shader for {other:?}"),
    };
    let layout = [exact_uniform::vertex_layout()];
    let wgsl = exact_uniform::PAGE_WGSL;
    let shader = exact_gpu_bake::bake_metal(wgsl, &layout, target, MetalMathMode::Safe).unwrap();
    encode_metal_manifest(&[shader]).unwrap()
}

/// Elsewhere this is only type-checked.
#[cfg(not(target_os = "macos"))]
fn shader() -> Vec<u8> {
    vec![]
}
