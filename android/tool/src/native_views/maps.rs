//! The map of `@exact/maps`. MapLibre draws it (LLP 1172.008.000 §3.6).

use super::{libraries::Libraries, protocol, Result};
use exact_core_plan::BindingKey;
use exact_module_schema::local::maps::Level;
use exact_module_schema::{local, ModuleSchema, Target};
use exact_schema::PropId;
use sha2::{Digest, Sha256};
use std::{borrow::Cow, collections::BTreeMap, path::Path};

pub(super) const ID: &str = local::MAPS;
pub(super) const KOTLIN_PACKAGE: &str = "exact.modules.exact_maps";

macro_rules! files {
    ($dir:literal: $($name:literal),*) => {
        [$(($name, include_str!(concat!(
            "../../../../modules/packages/maps/android/", $dir, $name
        )))),*]
    };
}
/// A file for each level of the map.
const SOURCES: [(&str, &str); 3] = files!["": "MapProvider.kt", "MapLayers.kt", "MapPoints.kt"];
const USER: [(&str, &str); 1] = files!["": "MapUser.kt"];
const PROJECT: [(&str, &str); 4] = files![
    "maplibre/": "build.gradle", "settings.gradle", "gradle.lockfile", "gradle/verification-metadata.xml"
];
/// What the library may add to an app's manifest.
pub(super) const REVIEWED: [(&str, &str); 1] = files!["maplibre/": "AndroidManifest.xml"];
/// The renderer, by Maven coordinate and entry.
pub(super) const NATIVE: (&str, &str) = (
    "org.maplibre.gl:android-sdk-opengl:13.6.1",
    "jni/arm64-v8a/libmaplibre.so",
);

pub(super) fn used(plan: &exact_plan::Plan) -> bool {
    let mut views = plan.views.iter();
    views.any(|view| plan.str(view.package) == local::MAPS_PROVIDER)
}

fn linked(level: Level) -> impl Iterator<Item = &'static (&'static str, &'static str)> {
    SOURCES[..level.native_source_count(Target::Android)]
        .iter()
        .chain(USER.iter().take(usize::from(level.has_user())))
}

/// The Kotlin files of the map that the plan places, for the style that `app.json` names.
pub(super) fn sources(
    plan: &exact_plan::Plan,
    config: &serde_json::Value,
    app: &Path,
) -> Result<Vec<(&'static str, Cow<'static, str>)>> {
    let level = Level::of(plan);
    points(plan, config, app)?;
    let mut style = format!(
        "package {KOTLIN_PACKAGE}\n\ninternal const val STYLE = {}\n",
        protocol::literal(&style(config, app)?)?
    );
    if level == Level::Camera {
        style.push_str("internal typealias MapSurface = MapCamera\n");
    }
    let mut files = vec![("MapStyle.kt", style.into())];
    for &(name, text) in linked(level) {
        // Only the last view in the chain is final and named MapSurface.
        let base = match name {
            "MapLayers.kt" if level.has_points() => Some("MapMarkers"),
            "MapLayers.kt" | "MapPoints.kt" if level.has_user() => Some("MapContent"),
            _ => None,
        };
        let mut source = Cow::Borrowed(text);
        if let Some(base) = base {
            let open = format!("internal open class {base}(");
            source = text.replacen("internal class MapSurface(", &open, 1).into();
        }
        if level.has_user() && name == "MapPoints.kt" {
            // The position lies above the points, so its layers do not put the points out of order.
            let below = "style.layers.filter { it.id !in POSITION }.takeLast(";
            source = source.replacen("style.layers.takeLast(", below, 1).into();
        }
        files.push((name, source));
    }
    Ok(files)
}

/// The files of points that the map names. The app takes them with it only if `app.json` lists them.
pub(super) fn points(
    plan: &exact_plan::Plan,
    config: &serde_json::Value,
    app: &Path,
) -> Result<()> {
    if !Level::of(plan).has_points() {
        return Ok(());
    }
    let mut views = plan.views.iter();
    let map = views.find(|view| plan.str(view.package) == local::MAPS_PROVIDER);
    let tag = map.map(|view| plan.str(view.tag));
    let strings = |node: exact_plan::NodesRow, prop| {
        let bindings = node.bindings.iter().map(|id| plan.binding(id));
        let code = bindings
            .filter(move |b| b.is_prop(prop))
            .flat_map(|b| exact_plan::bytecode::instructions(plan.code(b.expr)).flatten());
        code.filter(|code| code.op == exact_plan::Opcode::Str)
            .map(|code| plan.str(exact_plan::StrId(code.args[0] as u32)))
    };
    let maps = plan
        .nodes
        .iter()
        .filter(|&node| strings(node, PropId::NativeViewModuleName).any(|name| Some(name) == tag));
    let is_data = |name: &str| {
        let file = Path::new(name).extension().and_then(|ext| ext.to_str());
        name.starts_with("assets/") && matches!(file, Some("geojson" | "json"))
    };
    for node in maps {
        let props = node.bindings.iter();
        let props = props.filter(|&id| plan.binding(id).is_prop(PropId::NativeViewProps));
        let paths = props.flat_map(|id| exact_core_link::record_texts(plan, id, "src"));
        for (name, certain) in paths.filter(|(name, _)| name.starts_with("assets/")) {
            let plain = plain_path(&name);
            // A state that starts empty leaves the name out until the app chooses a file.
            let unnamed = name == "assets/";
            // A condition can rule out a path that is not certain.
            reject_if!(certain && !plain && !unnamed => "Invalid map-points path {name:?}. Write `src` under assets/ with no empty, `.` or `..` segments and use `/` between them.");
            let exists = app.join(&name).is_file();
            if plain && is_data(&name) && (certain || exists) {
                packed(config, &name)?;
                reject_if!(!exists => "The app has no file {name:?}, which a map-points can name. Add it, or change the `src`.");
            }
        }
        for name in strings(node, PropId::NativeViewProps).filter(|name| is_data(name)) {
            packed(config, name)?;
        }
    }
    Ok(())
}

fn plain_path(name: &str) -> bool {
    !name.contains('\\') && name.split('/').all(|part| !matches!(part, "" | "." | ".."))
}

/// The address that MapLibre reads. An installed app has no page that a relative one starts from.
pub(super) fn style(config: &serde_json::Value, app: &Path) -> Result<String> {
    let url = config["config"][ID]["styleUrl"].as_str().unwrap_or("");
    if url
        .strip_prefix("https://")
        .is_some_and(|rest| !rest.is_empty())
    {
        return Ok(url.into());
    }
    let bundled = url.starts_with("assets/") && plain_path(url) && app.join(url).is_file();
    reject_if!(!bundled => "`styleUrl` of {ID} is {url:?}. On Android, write the whole https:// address of the style, or a file under assets/ without `..` in its path.");
    packed(config, url)?;
    // The host names the app's `assets` folder `app_assets`.
    Ok(format!("asset://app_{url}"))
}

fn packed(config: &serde_json::Value, file: &str) -> Result<()> {
    let own = config["host"]["android"]["assets"].as_array();
    let all = config["assets"].as_array().into_iter().chain(own);
    let mut listed = all.flatten();
    let packed = listed.any(|name| {
        name.as_str()
            .is_some_and(|name| Path::new(file).starts_with(Path::new(name.trim_end_matches('/'))))
    });
    reject_if!(!packed => "Add {file:?} to `assets` in app.json. The app takes the files of its map with it only then.");
    Ok(())
}

/// The package's row in the release record, with the digest of its sources, library and style address.
pub(super) fn record(
    plan: &exact_plan::Plan,
    style: &str,
    shared: Option<&[(&'static str, &'static str)]>,
) -> (ModuleSchema, BTreeMap<String, String>) {
    let level = Level::of(plan);
    let mut hash = Sha256::new();
    for (_, text) in linked(level)
        .copied()
        .chain(shared.unwrap_or(&PROJECT).iter().copied())
        .chain(REVIEWED)
    {
        hash.update(Sha256::digest(text));
    }
    hash.update(Sha256::digest(style));
    let digest = format!("{:x}", hash.finalize());
    (local::maps::projected(level), [(ID.into(), digest)].into())
}

pub(super) fn link(libraries: &mut Libraries, dir: &Path, min_sdk: u32) -> Result<()> {
    libraries
        .link_package(ID, &PROJECT, REVIEWED[0].1, Some(NATIVE), dir, min_sdk)
        .map_err(|e| format!("The map links MapLibre with Gradle on Android. {e}"))
}
