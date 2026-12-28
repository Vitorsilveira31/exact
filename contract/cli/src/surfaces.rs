//! `surfaces` in `app.json`: canvases that an app's own Rust type draws (LLP 1009). A row of a
//! world table is a package for a game, and the path of a type for a surface, which holds a `::`.
use std::collections::BTreeMap;

/// The crate and the path of the type that draws a row, or None for a world's package.
pub fn drawer(row: &str) -> Option<(&str, &str)> {
    row.split_once("::").map(|(krate, _)| (krate, row))
}

/// A package name as the crate name Rust code calls it by.
pub fn crate_name(package: &str) -> Option<String> {
    let name = package.replace('-', "_");
    let mut chars = name.chars();
    let starts = chars.next()?;
    (starts.is_ascii_alphabetic() || starts == '_')
        .then_some(())
        .filter(|()| chars.all(|c| c.is_ascii_alphanumeric() || c == '_'))
        .map(|()| name)
}

/// Adds the declared surfaces to the declared worlds.
pub fn declare(
    manifest: &serde_json::Value,
    rows: &mut BTreeMap<String, String>,
) -> Result<(), String> {
    if let Some(name) = rows.keys().find(|name| drawer(&rows[*name]).is_some()) {
        return Err(format!(
            "worlds.{name} names a Rust type. Move it to surfaces."
        ));
    }
    let Some(raw) = manifest.get("surfaces") else {
        return Ok(());
    };
    let map = raw
        .as_object()
        .ok_or("surfaces must be an object mapping canvas surface names to Rust types")?;
    for (name, path) in map {
        let path = path
            .as_str()
            .filter(|path| drawer(path).is_some())
            .filter(|path| {
                path.split("::")
                    .all(|part| crate_name(part).as_deref() == Some(part))
            })
            .ok_or_else(|| {
                format!("surfaces.{name} must name a crate and its type, such as meter_view::Meter")
            })?;
        if name.trim().is_empty() {
            return Err(format!("surfaces needs a canvas surface name for {path}"));
        }
        if rows.insert(name.clone(), path.into()).is_some() {
            return Err(format!(
                "{name:?} is in \"surfaces\" and in \"worlds\". Keep one."
            ));
        }
    }
    Ok(())
}

/// Why a build refuses `color(…)` on a canvas that a game, a shader or a 2D drawer draws.
pub fn takes_no_colour(name: &str) -> String {
    format!("surface {name:?} takes no color(…). Only a Rust type under \"surfaces\" in app.json gets a colour.")
}

/// Why a build refuses arguments on the canvas of a game, which hears the app by messages alone.
pub fn game_arguments(name: &str) -> String {
    format!("surface {name:?} is a game, which takes no arguments. Write surface={name}(), and send each value with postMessage(text, {name:?}).")
}

/// Why a build refuses a canvas that nothing draws.
pub fn undrawn(name: &str) -> String {
    format!("surface {name:?} has no drawer. Name its Rust type under \"surfaces\" in app.json.")
}
