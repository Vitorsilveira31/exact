//! The Swift side of the canvases that an app's own Rust type draws (LLP 1009).
use super::core_archive::artifacts;
use super::*;
pub use exact_surface_build::{canvas_refusals, has_drawer, hears_surfaces};
use exact_surface_build::{cargo, path_dependency};
pub(super) use exact_surface_build::{
    crate_name, dependency, drawer, engine, package, package_name, patches, refresh_lock,
    shader_file, Rows, APP_LOCK,
};
use exact_surface_build::{Calls, Target};
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write as _;
use std::process::{Command, Stdio};

mod linux;
mod web;
pub use linux::library as linux_library;
pub use web::{module as web_module, repairs, Module as WebModule};

/// A Swift function that tells an app's own surface from a game's, by its name.
pub fn drawn_selector(rows: &Rows) -> String {
    let drawn = rows.iter().filter(|(_, row)| drawer(row).is_some());
    let names: Vec<_> = drawn.map(|(name, _)| name).collect();
    if names.is_empty() {
        return String::new();
    }
    format!("func drawsSurface(_ name: String?) -> Bool {{ {names:?}.contains(name) }}\n")
}

/// What a plan passes to the surfaces: the arguments of each canvas, and the app's fonts.
#[derive(Default)]
pub struct Given {
    calls: Calls,
    /// Values of `exact_apple_world::surface::Face` in Rust.
    fonts: String,
}

pub fn given(plan: &exact_plan::Plan, map: &contract::SourceMap) -> Given {
    Given {
        calls: map.surface_calls(plan),
        fonts: fonts(plan),
    }
}

fn fonts(plan: &exact_plan::Plan) -> String {
    let mut out = String::new();
    for family in &plan.families {
        for face in family.faces.iter().map(|id| plan.face(id)) {
            let (family, source) = (plan.str(family.name), plan.str(face.source).trim());
            let (weights, italic) = ([face.weight, face.weight_max], face.italic);
            writeln!(out, "    exact_apple_world::surface::Face {{ family: {family:?}, source: {source:?}, weights: {weights:?}, italic: {italic} }},").unwrap();
        }
    }
    out
}

pub(super) fn header() -> &'static str {
    include_str!("../../../world/include/exact_world_surface.h")
}

/// Members of `SessionView` that `SurfaceView.swift` needs. `ready` says when the session takes
/// an event, and `post` sends one.
pub fn swift_hooks(base: &str, events: bool, ready: &str, post: &str) -> String {
    let post = if events {
        format!("\n    let kind: SceneNativeEvent = failed ? .imageerror : .message{post}")
    } else {
        String::new()
    };
    format!(
        "  typealias SurfaceBase = {base}
  var takesSurfaceEvents: Bool {{ {ready} }}
  func postSurfaceEvent(_ id: UInt32, _ value: String, failed: Bool = false) {{{post}}}
"
    )
}

/// The file in the world table's crate that lists the app's fonts.
pub(super) const FONTS: &str = "surface-fonts.rs";

/// Bakes the surfaces of the world table in `crate_dir`, which also includes the app's fonts.
/// `target` is the name that a world's `bake_shaders` takes.
pub(super) fn bake(
    root: &Path,
    (rows, given): (&Rows, &Given),
    dirs: &BTreeMap<String, PathBuf>,
    lock: Option<&Path>,
    target: &str,
    crate_dir: &Path,
) -> Result<Vec<Vec<u8>>> {
    let target = if target == web::TARGET {
        Target::Web
    } else {
        Target::Metal(match target {
            "ios" => "Ios",
            "ios-sim" => "IosSimulator",
            _ => "MacOs",
        })
    };
    if has_drawer(rows) && !matches!(target, Target::Web) {
        let fonts = format!("&[\n{}]\n", given.fonts);
        fs::write(crate_dir.join(FONTS), fonts)?;
    }
    Ok(exact_surface_build::bake(
        root,
        (rows, &given.calls),
        dirs,
        lock,
        target,
        (crate_dir, &crate_dir.join("bake-target")),
    )?)
}

/// The file of `package` that ends in `extension`, where Cargo's messages say it wrote it.
fn built(messages: &[u8], package: &str, extension: &str) -> Option<PathBuf> {
    let messages = String::from_utf8_lossy(messages);
    artifacts(&messages, &package.replace('-', "_"))
        .filter_map(|row| {
            let mut files = row["filenames"]
                .as_array()?
                .iter()
                .filter_map(|f| f.as_str());
            files.find(|f| f.ends_with(extension)).map(PathBuf::from)
        })
        .last()
}

/// The files that Cargo's record of a build lists, where a space in a name has a backslash.
fn sources(record: &str) -> impl Iterator<Item = PathBuf> + '_ {
    let files = record.split_once(": ").map_or("", |(_, files)| files);
    let files = files.trim_end().replace("\\ ", "\0");
    let files: Vec<_> = files.split(' ').map(|f| f.replace('\0', " ")).collect();
    files
        .into_iter()
        .filter(|f| !f.is_empty())
        .map(PathBuf::from)
}

#[cfg(test)]
#[path = "surface_tests.rs"]
mod tests;
