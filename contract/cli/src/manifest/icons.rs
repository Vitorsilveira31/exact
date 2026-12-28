//! The icons that a person can choose, and the names that releases for Android had (LLP 1163).

use super::Manifest;
use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

/// The file beside `app.json` that lists the launcher icons of every release for Android.
pub const RELEASED_ICONS: &str = "android-app-icons.txt";

const HEADER: &str = "\
# The alternate icons that a release for Android had. exact build adds them. Commit this file.
# When app.json drops one, write retired after its name. Its phones then return to the app's icon.
";

/// An entry of `alternate_icons`, and the picture that Android shows for it.
pub struct AlternateIcon {
    /// Its name in `app.json`, which the alias ends with.
    pub name: String,
    /// The path of the picture in `app.json`.
    pub src: String,
    /// The bytes of the picture.
    pub png: Vec<u8>,
}

/// The launcher icons of an Android build besides the app's own.
#[derive(Default)]
pub struct LauncherIcons {
    /// The entries of `alternate_icons`.
    pub current: Vec<AlternateIcon>,
    /// The names that earlier releases had. An update that lacks one removes the app from the home
    /// screen of a person who chose it.
    pub retired: Vec<String>,
}

impl LauncherIcons {
    /// Whether the app has only its own icon, as every release had.
    pub fn is_empty(&self) -> bool {
        self.current.is_empty() && self.retired.is_empty()
    }
}

impl Manifest {
    pub(crate) fn alternate_icon_names(&self) -> impl Iterator<Item = &str> {
        let sets = self.json["alternate_icons"]
            .as_array()
            .into_iter()
            .flatten();
        sets.filter_map(|set| set["name"].as_str())
    }

    /// Read the alternate icons for Android. Refuse to drop one that a release had, unless
    /// [`RELEASED_ICONS`] retires it.
    pub fn launcher_icons(&self, app_dir: &Path) -> Result<LauncherIcons, String> {
        let mut icons = LauncherIcons::default();
        let known = self.released_icons(app_dir)?;
        for set in self.json["alternate_icons"]
            .as_array()
            .into_iter()
            .flatten()
        {
            let name = set["name"].as_str().unwrap_or_default();
            let (src, png) = Self::largest_png(set, app_dir, "maskable")?.ok_or_else(|| {
                format!("app.json: the alternate icon {name:?} needs a PNG in icons for Android.")
            })?;
            let name = name.into();
            icons.current.push(AlternateIcon { name, src, png });
        }
        icons.retired = known
            .into_iter()
            .filter_map(|(name, retired)| retired.then_some(name))
            .collect();
        Ok(icons)
    }

    /// Check the same names before staging aliases and before extending the release file.
    fn released_icons(&self, app_dir: &Path) -> Result<Vec<(String, bool)>, String> {
        let mut listed = BTreeMap::new();
        for name in self.alternate_icon_names() {
            if name.eq_ignore_ascii_case("AppIcon")
                || listed.insert(name.to_ascii_lowercase(), name).is_some()
            {
                return Err(format!("app.json: choose a unique alternate_icons name instead of {name:?}. AppIcon is reserved and case is ignored."));
            }
        }
        let known = released(app_dir)?;
        for (name, retired) in &known {
            let current = listed.get(&name.to_ascii_lowercase()).copied();
            if let Some(other) = current.filter(|&other| other != name.as_str()) {
                return Err(format!("app.json: {other:?} differs only in case from {name:?} in {RELEASED_ICONS}. Keep the released spelling or choose a different name."));
            }
            if current.is_some() && *retired {
                return Err(format!("app.json lists the alternate icon {name:?}, which {RELEASED_ICONS} retires. Remove retired from its line."));
            }
            if current.is_none() && !*retired {
                return Err(format!("A release had the alternate icon {name:?}, which app.json no longer lists. An update without it removes the app from the home screen of a person who chose it. List it again, or write `{name} retired` in {RELEASED_ICONS} to return them to the app's own icon."));
            }
        }
        Ok(known)
    }

    /// Add the names in `app.json` that [`RELEASED_ICONS`] lacks, and return them.
    pub fn record_launcher_icons(&self, app_dir: &Path) -> Result<Vec<String>, String> {
        let known = self.released_icons(app_dir)?;
        let listed = |name: &str| known.iter().any(|(released, _)| released == name);
        let names = self.alternate_icon_names().filter(|name| !listed(name));
        let added: Vec<String> = names.map(str::to_owned).collect();
        if added.is_empty() {
            return Ok(added);
        }
        let mut text = read(app_dir)?.unwrap_or_else(|| HEADER.into());
        if !text.is_empty() && !text.ends_with('\n') {
            text.push('\n');
        }
        for name in &added {
            text.push_str(name);
            text.push('\n');
        }
        std::fs::write(app_dir.join(RELEASED_ICONS), text)
            .map_err(|e| format!("{RELEASED_ICONS}: {e}"))?;
        Ok(added)
    }
}

fn read(app_dir: &Path) -> Result<Option<String>, String> {
    match std::fs::read_to_string(app_dir.join(RELEASED_ICONS)) {
        Ok(text) => Ok(Some(text)),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => Ok(None),
        Err(e) => Err(format!("{RELEASED_ICONS}: {e}")),
    }
}

/// Each name that a release had, and whether its line retires it.
fn released(app_dir: &Path) -> Result<Vec<(String, bool)>, String> {
    let mut names = Vec::new();
    let mut seen = BTreeSet::new();
    for (at, line) in read(app_dir)?.unwrap_or_default().lines().enumerate() {
        let words: Vec<_> = line.split_whitespace().collect();
        let (name, retired) = match words[..] {
            [] => continue,
            [first, ..] if first.starts_with('#') => continue,
            [name] => (name, false),
            [name, "retired"] => (name, true),
            _ => ("", false),
        };
        // The name becomes part of a class name in the Android manifest.
        let valid = name.starts_with(|c: char| c.is_ascii_alphabetic())
            && name.bytes().all(|c| c.is_ascii_alphanumeric());
        if !valid || name.eq_ignore_ascii_case("AppIcon") || !seen.insert(name.to_ascii_lowercase())
        {
            return Err(format!("{RELEASED_ICONS} line {}: write one unique icon name, alone or followed by retired. AppIcon is reserved and case is ignored.", at + 1));
        }
        names.push((name.into(), retired));
    }
    Ok(names)
}
