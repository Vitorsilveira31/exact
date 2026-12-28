//! What a bake refuses in an app's `PIPELINES`, by place and line (LLP 1009).
use exact_gpu_bake::{Call, bake_surface, check_surface};
use exact_gpu_manifest::MetalTarget;
use exact_gpu_surface::*;

const FILL: &str = "@vertex fn corner() -> @builtin(position) vec4f { return vec4f(); }
@fragment fn fill() -> @location(0) vec4f { return vec4f(); }
@group(0) @binding(2) var<uniform> tint: vec4f;
@fragment fn tinted() -> @location(0) vec4f { return tint; }
@group(0) @binding(1) var picture: texture_2d<f32>;
@fragment fn copied(@builtin(position) at: vec4f) -> @location(0) vec4f {
    return textureLoad(picture, vec2i(at.xy), 0);
}
";
const fn bound(binding: u32, visibility: Stages, kind: BindingKind) -> BindingLayout {
    BindingLayout {
        binding,
        visibility,
        kind,
    }
}
const COPIED: Pipeline = Pipeline {
    bindings: &[bound(1, Stages::VertexFragment, BindingKind::Texture)],
    ..pipeline(FILL, "copied")
};
const WRONG_STAGE: Pipeline = Pipeline {
    bindings: &[bound(2, Stages::Vertex, BindingKind::Uniform)],
    ..pipeline(FILL, "tinted")
};

const fn pipeline(text: &'static str, fragment: &'static str) -> Pipeline {
    let file = "cells.wgsl";
    let text = Some(text);
    Pipeline {
        wgsl: Shader { file, text },
        vertex: "corner",
        fragment,
        instance: &[],
        bindings: &[],
        topology: Topology::TriangleStrip,
        blend: Blend::Replace,
    }
}

macro_rules! surface {
    ($name:ident, $args:expr, $($pipeline:expr),+) => {
        struct $name;
        impl Surface for $name {
            const ARGS: &'static [Arg] = $args;
            const PIPELINES: &'static [Pipeline] = &[$($pipeline),+];
            fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
                Ok(Self)
            }
            fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
                Ok(())
            }
            fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
                Ok(Next::Rest)
            }
        }
    };
}
surface!(
    Broken,
    &[],
    pipeline("\n\nfn corner() -> nothing {}", "fill")
);
surface!(NoEntry, &[], pipeline(FILL, "missing"));
surface!(Unbound, &[], pipeline(FILL, "tinted"));
surface!(Copied, &[], COPIED);
surface!(WrongStage, &[], WRONG_STAGE);
surface!(
    Settings,
    &[Arg::string("frame"), Arg::number("font")],
    pipeline(FILL, "fill")
);
surface!(
    Cells,
    &[],
    exact_gpu_cells::PIPELINES[0],
    exact_gpu_cells::PIPELINES[1]
);

fn bake<S: Surface>(calls: &[Call<'_>]) -> Result<Vec<u8>, String> {
    bake_surface::<S>("terminal", "terminal_view", MetalTarget::MacOs, calls)
}
fn refusal<S: Surface>() -> String {
    bake::<S>(&[]).unwrap_err()
}

#[test]
fn a_shader_error_names_its_pipeline_file_and_line() {
    let why = refusal::<Broken>();
    let place = "terminal_view PIPELINES[0], cells.wgsl:3: ";
    assert!(why.starts_with(place), "{why}");
    assert!(why.contains("nothing") && !why.contains('\n'), "{why}");
}

#[test]
fn a_pipeline_names_the_entries_and_bindings_of_its_shader() {
    let place = "terminal_view PIPELINES[0], cells.wgsl: ";
    let why = refusal::<NoEntry>();
    assert!(why.starts_with(place) && why.contains("`missing`"), "{why}");
    let why = refusal::<Unbound>();
    assert!(why.starts_with(place), "{why}");
    assert!(
        why.contains("bindings lacks @group(0) @binding(2), a Uniform for Fragment."),
        "{why}"
    );
    assert_eq!(refusal::<WrongStage>(), why);
}

/// Android's library holds the bundle, and an app holds no WGSL.
#[cfg(feature = "vulkan")]
#[test]
#[ignore = "requires the pinned SPIR-V validator"]
fn the_pipelines_of_a_surface_bake_for_vulkan_without_their_wgsl() {
    let tool = std::env::var("EXACT_SPIRV_VAL").unwrap_or_else(|_| "spirv-val".into());
    let target = exact_gpu_bake::Spirv(&tool);
    let bytes = bake_surface::<Cells>("terminal", "terminal_view", target, &[]).unwrap();
    let bundle = Bundle::decode(&bytes, Cells::PIPELINES.len()).unwrap();
    assert!(!bundle.manifest.is_empty());
    let holds = |word: &[u8]| bytes.windows(word.len()).any(|at| at == word);
    assert!(holds(&0x0723_0203u32.to_le_bytes()), "a SPIR-V module");
    assert!(!holds(b"@vertex") && !holds(b"@fragment"));
}

/// `textureLoad` does not filter, and a device takes either kind of texture for it.
#[test]
fn a_texture_that_is_read_without_a_filter_can_be_declared_as_either_kind() {
    bake::<Copied>(&[]).unwrap();
}

/// The refusals of [`exact_gpu_surface::check`], for each `canvas` that names the surface.
#[test]
fn a_canvas_passes_the_arguments_that_its_surface_declares() {
    let right: Call = &[("font", "number"), ("frame", "string")];
    bake::<Settings>(&[right]).unwrap();
    for (call, expected) in [
        (
            &[("frame", "string"), ("fnt", "number")],
            "surface terminal takes frame and font, not fnt.",
        ),
        (
            &[("frame", "string"), ("font", "string")],
            "surface terminal takes font as a number, not a string.",
        ),
    ] {
        assert_eq!(bake::<Settings>(&[right, call]).unwrap_err(), expected);
    }
}

#[test]
fn a_grid_of_cells_bakes() {
    for target in [MetalTarget::MacOs, MetalTarget::Ios] {
        bake_surface::<Cells>("terminal", "terminal_view", target, &[]).unwrap();
    }
}

/// A browser compiles the WGSL itself, so no shader compiler runs here.
#[test]
fn a_web_build_refuses_what_a_bake_refuses() {
    fn check<S: Surface>(calls: &[Call<'_>]) -> Result<(), String> {
        check_surface::<S>("terminal", "terminal_view", calls)
    }
    check::<Copied>(&[]).unwrap();
    check::<Cells>(&[]).unwrap();
    check::<Settings>(&[&[("font", "number"), ("frame", "string")]]).unwrap();
    assert_eq!(
        check::<Settings>(&[&[("frame", "string")]]).unwrap_err(),
        "surface terminal takes frame and font. Pass font."
    );
    assert_eq!(check::<Broken>(&[]).unwrap_err(), refusal::<Broken>());
    assert_eq!(check::<Unbound>(&[]).unwrap_err(), refusal::<Unbound>());
}
