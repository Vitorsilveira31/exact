//! A WGSL fragment shader as a canvas surface (LLP 1181).
use super::*;

pub const PACKAGE_ID: &str = "@exact/shader";
/// The name a `canvas` writes, `surface=shader(…)`.
pub const SURFACE: &str = "shader";

pub fn schema() -> ModuleSchema {
    let (interface, _) =
        parse::read(include_str!("../module.contract"), PACKAGE_ID).expect("shader interface");
    let mut schema = interface.schema;
    schema.kind = ModuleKind::FirstParty;
    schema.version = env!("CARGO_PKG_VERSION").into();
    schema.doc = "A canvas drawn by one WGSL fragment shader.".into();
    // The interface names views only as tags, and a tag has a hyphen. This name follows `surface=`.
    schema.views[0].name = SURFACE.into();
    let provider = &mut schema.providers[0];
    provider.default_for_targets = vec![Target::Web, Target::Android];
    provider.targets = Target::ALL
        .into_iter()
        .map(|target| {
            let binding = match target {
                Target::Web => Some("WebGPU"),
                Target::Android => Some("Vulkan"),
                _ => None,
            };
            TargetSupport {
                target,
                supported: binding.is_some(),
                min_os: None,
                binding: binding.map(Into::into),
                refusal_reason: binding.is_none().then(|| {
                    "A shader canvas draws on the web and Android only. Show an image or a gradient here."
                        .into()
                }),
                predicates: vec![],
                receipt_class: ReceiptClass::Unattended,
            }
        })
        .collect();
    schema.slices[0].link_unit = "exact_pkg_shader_core".into();
    schema
}
