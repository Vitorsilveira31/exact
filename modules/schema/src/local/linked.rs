//! A module that several apps of one npm workspace share through a link.
use super::child;
use serde_json::Value;
use std::{
    fs,
    path::{Path, PathBuf},
};

/// Whether the `workspaces` of a root's `package.json` name the folder `member`, a path below it.
pub fn includes(manifest: &Value, member: &Path) -> bool {
    let workspaces = &manifest["workspaces"];
    let patterns = workspaces
        .as_array()
        .or_else(|| workspaces["packages"].as_array());
    let options = glob::MatchOptions {
        require_literal_separator: true,
        ..Default::default()
    };
    let mut included = false;
    for pattern in patterns.into_iter().flatten().filter_map(Value::as_str) {
        let (pattern, include) = pattern
            .strip_prefix('!')
            .map_or((pattern, true), |p| (p, false));
        let pattern = pattern
            .strip_prefix("./")
            .unwrap_or(pattern)
            .trim_end_matches('/');
        if glob::Pattern::new(pattern).is_ok_and(|pat| pat.matches_path_with(member, options)) {
            included = include;
        }
    }
    included
}

/// The folder of `modules/<slug>` in `app`. It keeps the name in the app, also when it is a link,
/// because the hosts name a module's files by their place in the app. A reader that stays in the
/// folder `bound` finds no workspace above it.
pub fn module(app: &Path, slug: &str, bound: Option<&Path>) -> Result<PathBuf, String> {
    let modules = child(app, "modules")?;
    let dir = modules.join(slug);
    if !dir.is_symlink() {
        return child(&modules, slug);
    }
    let real = |path: &Path| {
        path.canonicalize()
            .map_err(|e| format!("{}: {e}", path.display()))
    };
    let (app, target) = (real(app)?, real(&dir)?);
    let mut above = app.ancestors().skip(1);
    let workspace = above.find(|root| {
        let member = app.strip_prefix(root).unwrap();
        bound.is_none_or(|bound| root.starts_with(bound))
            && child(root, "package.json")
                .ok()
                .and_then(|file| serde_json::from_slice(&fs::read(file).ok()?).ok())
                .is_some_and(|manifest| includes(&manifest, member))
    });
    if target.starts_with(workspace.unwrap_or(&app)) && !app.starts_with(&target) {
        return Ok(dir);
    }
    Err(format!(
        "{}: a module can be a link only to a module in the app's npm workspace, not to {}. List the app in the `workspaces` of a package.json above both, or copy the module here",
        dir.display(),
        target.display()
    ))
}
