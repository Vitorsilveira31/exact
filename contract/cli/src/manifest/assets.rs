//! The files under `assets/` that only the app's modules name, for every host or for one.

use super::Manifest;
use exact_plan::Plan;
use std::collections::BTreeSet;
use std::io::ErrorKind;
use std::path::Path;

fn walk(app: &Path, path: &str, files: &mut BTreeSet<String>) -> std::io::Result<()> {
    let file = app.join(path);
    let kind = file.symlink_metadata()?;
    if kind.is_symlink() {
        return Err(std::io::Error::other("it is a link"));
    }
    if !kind.is_dir() {
        std::fs::File::open(file)?;
        files.insert(path.into());
        return Ok(());
    }
    for entry in std::fs::read_dir(file)? {
        let name = entry?.file_name();
        let name = name.to_string_lossy();
        if !name.starts_with('.') {
            walk(app, &format!("{path}/{name}"), files)?;
        }
    }
    Ok(())
}

fn listed(list: &serde_json::Value) -> impl Iterator<Item = &str> {
    let paths = list.as_array().into_iter().flatten();
    paths.filter_map(|path| path.as_str())
}

fn unreadable(path: &str, error: std::io::Error) -> String {
    format!("app.json: `assets` lists {path:?}, which cannot be read: {error}")
}

impl Manifest {
    /// The files that `assets` and `host.<host>.assets` list, such as `assets/word.wav`, with
    /// those of each listed folder.
    pub fn assets(&self, app_dir: &Path, host: &str) -> Result<BTreeSet<String>, String> {
        let mut files = BTreeSet::new();
        for list in [&self.json["assets"], &self.json["host"][host]["assets"]] {
            for path in listed(list) {
                walk(app_dir, path, &mut files).map_err(|e| unreadable(path, e))?;
            }
        }
        Ok(files)
    }

    /// The files that `assets` lists only under other hosts. This host's app does not hold them, so
    /// one can be missing. It then stands here as listed.
    pub fn omitted_assets(&self, app_dir: &Path, host: &str) -> Result<BTreeSet<String>, String> {
        let own = self.assets(app_dir, host)?;
        let mut files = BTreeSet::new();
        for (_, other) in self.json["host"].as_object().into_iter().flatten() {
            for path in listed(&other["assets"]) {
                match walk(app_dir, path, &mut files) {
                    Err(e) if e.kind() == ErrorKind::NotFound => {
                        files.insert(path.into());
                    }
                    walked => walked.map_err(|e| unreadable(path, e))?,
                }
            }
        }
        Ok(&files - &own)
    }

    /// Refuse a plan that names a file which the app for `host` leaves out. The other hosts package
    /// what the plan names.
    pub fn check_assets(&self, app_dir: &Path, host: &str, plan: &Plan) -> Result<(), String> {
        let omitted = match host {
            "ios" | "macos" | "android" => self.omitted_assets(app_dir, host)?,
            _ => return Ok(()),
        };
        // A listed folder that is missing here stands for the files in it.
        let left_out = |name: &str| {
            let path = Path::new(name.trim_start_matches("./"));
            let mut entries = path.ancestors().filter_map(Path::to_str);
            entries.any(|entry| omitted.contains(entry))
        };
        match plan.strings.iter().find(|name| left_out(name)) {
            Some(name) => Err(format!("app.json: only other hosts list {name:?} in `assets`, and the {host} app uses it. List it in `host.{host}.assets` too, or move it to `assets`")),
            None => Ok(()),
        }
    }

    /// Delete the files of other hosts from `out`, which holds a copy of the `assets` folder. An
    /// APK names that folder `app_assets`. An app whose `plan` names one of them is refused.
    pub fn omit_assets(
        &self,
        app: &Path,
        host: &str,
        out: &Path,
        plan: &Plan,
    ) -> Result<(), String> {
        self.check_assets(app, host, plan)?;
        let prefix = if host == "android" { "app_" } else { "" };
        for name in self.omitted_assets(app, host)? {
            let file = out.join(format!("{prefix}{name}"));
            if file.exists() {
                std::fs::remove_file(file).map_err(|e| format!("leave out {name}: {e}"))?;
            }
        }
        Ok(())
    }
}
