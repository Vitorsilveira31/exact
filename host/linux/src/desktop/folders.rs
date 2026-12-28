//! The folder below `XDG_DATA_HOME` that holds the data of an app.
use super::api;

pub(crate) fn data_dir(app: &api::App) -> Result<std::path::PathBuf, String> {
    app_dir(&app.id, app.dev)
}

pub(super) fn app_dir(id: &str, dev: bool) -> Result<std::path::PathBuf, String> {
    let space = if dev { "dev" } else { "apps" };
    Ok(data_root()?.join(space).join(id))
}

pub(super) fn data_root() -> Result<std::path::PathBuf, String> {
    use std::path::PathBuf;
    let base = std::env::var_os("XDG_DATA_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .or_else(|| {
            std::env::var_os("HOME")
                .map(PathBuf::from)
                .filter(|p| p.is_absolute())
                .map(|p| p.join(".local/share"))
        })
        .ok_or("set HOME or XDG_DATA_HOME to an absolute path")?;
    Ok(base.join("exact"))
}
