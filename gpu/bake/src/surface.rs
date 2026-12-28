//! The shaders of an app's surfaces, for the program that the build generates (LLP 1009).
use crate::{GameTarget, ShaderRequest, bake_game, reflect_wgsl, rewrite::check_entry};
use exact_gpu_device::{ShaderKey, Stages, VertexLayout};
use exact_gpu_manifest::{binding_kind_compatible, sha256};
use exact_gpu_surface::{Bundle, Pipeline, Surface};
use std::process::ExitCode;

/// The exit code of [`bake_surfaces`] when standard output holds a refusal for the author.
/// Cargo answers 101 for a crate that does not build.
pub const REFUSED: u8 = 3;

/// The name and the type of each argument that one `canvas` passes.
pub type Call<'a> = &'a [(&'a str, &'a str)];

/// Checks `S`, which `app.json` calls `name` and which is in `krate`, for a host that compiles
/// the WGSL itself. Refuses it where one of the `calls` differs from what `S` declares.
pub fn check_surface<S: Surface>(
    name: &str,
    krate: &str,
    calls: &[Call<'_>],
) -> Result<(), String> {
    let layouts: Vec<_> = S::PIPELINES.iter().map(Pipeline::vertices).collect();
    requests::<S>(name, krate, calls, &layouts).map(drop)
}

/// Writes the [`Bundle`] of `S` after the checks of [`check_surface`].
pub fn bake_surface<S: Surface>(
    name: &str,
    krate: &str,
    target: impl TryInto<GameTarget, Error: std::fmt::Display>,
    calls: &[Call<'_>],
) -> Result<Vec<u8>, String> {
    let layouts: Vec<_> = S::PIPELINES.iter().map(Pipeline::vertices).collect();
    let (keys, requests) = requests::<S>(name, krate, calls, &layouts)?;
    let target = target.try_into().map_err(|why| why.to_string())?;
    let manifest = bake_game(&[(name, requests)].into(), name, &target)?;
    let manifest = &manifest;
    Ok(Bundle { keys, manifest }.encode())
}

fn requests<'a, S: Surface>(
    name: &str,
    krate: &str,
    calls: &[Call<'_>],
    layouts: &'a [Vec<VertexLayout>],
) -> Result<(Vec<ShaderKey>, Vec<ShaderRequest<'a>>), String> {
    for call in calls {
        exact_gpu_surface::check(name, S::ARGS, call.iter().copied()).map_err(|why| why.0)?;
    }
    let mut keys = Vec::new();
    let mut requests = Vec::new();
    for (index, (pipeline, vertices)) in S::PIPELINES.iter().zip(layouts).enumerate() {
        let file = pipeline.wgsl.file;
        let refuse =
            |line: &str, why: &str| format!("{krate} PIPELINES[{index}], {file}{line}: {why}");
        let wgsl = pipeline
            .wgsl
            .text
            .ok_or_else(|| refuse("", "bake without the exact_baked_shaders cfg"))?;
        let (key, reflection) = reflect_wgsl(wgsl).map_err(|report| {
            let line = report.split_once("wgsl:").map_or("", |(_, at)| at);
            let line = line.split(':').next().unwrap_or_default();
            let what = report.lines().next().unwrap_or_default();
            refuse(&format!(":{line}"), what.trim_start_matches("error: "))
        })?;
        for (stage, entry, vertices) in [
            (Stages::Vertex, pipeline.vertex, vertices.as_slice()),
            (Stages::Fragment, pipeline.fragment, &[]),
        ] {
            check_entry(&reflection, stage, entry.as_bytes(), vertices)
                .map_err(|why| refuse("", &why))?;
        }
        let used = reflection
            .entries
            .iter()
            .filter(|e| [pipeline.vertex, pipeline.fragment].contains(&e.name.as_str()));
        for used in used.flat_map(|entry| &entry.bindings) {
            let (group, binding, kind) = (used.group, used.binding, used.kind);
            let stage = used.visibility;
            let declared = pipeline.bindings.iter().any(|b| {
                (0, b.binding) == (group, binding)
                    && binding_kind_compatible(b.kind, kind)
                    && [stage, Stages::VertexFragment].contains(&b.visibility)
            });
            if !declared {
                let why = format!(
                    "bindings lacks @group({group}) @binding({binding}), a {kind:?} for {stage:?}. Declare it, in group 0."
                );
                return Err(refuse("", &why));
            }
        }
        keys.push(key);
        requests.push(ShaderRequest {
            source_sha256: sha256(wgsl.as_bytes()),
            wgsl,
            vertices,
        });
    }
    Ok((keys, requests))
}

/// Writes each `(file, bundle)`, or prints the first refusal.
pub fn write_surfaces(
    bundles: impl IntoIterator<Item = (&'static str, Result<Vec<u8>, String>)>,
) -> ExitCode {
    for (file, bundle) in bundles {
        let written =
            bundle.and_then(|b| std::fs::write(file, b).map_err(|e| format!("{file}: {e}")));
        if let Err(why) = written {
            println!("{why}");
            return ExitCode::from(REFUSED);
        }
    }
    ExitCode::SUCCESS
}
