//! Android SDK discovery for build planning and APK packaging (LLP 1209.002 D1).
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

pub const TARGET_SDK: u32 = 36;
pub const NDK: &str = "27.1.12297006";

fn versions(dir: PathBuf, prefix: &'static str) -> impl Iterator<Item = (Vec<u32>, PathBuf)> {
    fs::read_dir(dir)
        .into_iter()
        .flatten()
        .filter_map(move |entry| {
            let entry = entry.ok()?;
            let name = entry.file_name();
            Some((version(name.to_str()?.strip_prefix(prefix)?)?, entry.path()))
        })
}

fn version(name: &str) -> Option<Vec<u32>> {
    name.split('.').map(|part| part.parse().ok()).collect()
}

/// Windows uses the pinned NDK. The hybrid shell builder selects the newest version, which must not
/// be older than the pinned one.
pub fn hybrid_ndk(sdk: &Path) -> PathBuf {
    let dir = sdk.join("ndk");
    let pinned = dir.join(NDK);
    if cfg!(windows) {
        return pinned;
    }
    versions(dir, "")
        .filter(|(found, _)| version(NDK).is_some_and(|least| *found >= least))
        .max()
        .map_or(pinned, |(_, path)| path)
}

/// An explicit SDK location takes precedence over the platform installation directory.
pub fn root() -> Option<PathBuf> {
    ["ANDROID_HOME", "ANDROID_SDK_ROOT"]
        .into_iter()
        .find_map(|key| env::var_os(key).filter(|value| !value.is_empty()))
        .map(PathBuf::from)
        .or_else(default_root)
}

#[cfg(windows)]
fn default_root() -> Option<PathBuf> {
    env::var_os("LOCALAPPDATA")
        .filter(|p| !p.is_empty())
        .map(PathBuf::from)
        .or_else(|| env::home_dir().map(|home| home.join("AppData/Local")))
        .map(|local| local.join("Android/Sdk"))
}

#[cfg(not(windows))]
fn default_root() -> Option<PathBuf> {
    let path = if cfg!(target_os = "macos") {
        "Library/Android/sdk"
    } else {
        "Android/Sdk"
    };
    env::home_dir().map(|home| home.join(path))
}

/// Prefer the pinned platform. Hybrid products can also use a later installed platform.
pub fn resolve_platform_jar(sdk: &Path, allow_newer: bool) -> Result<PathBuf, String> {
    let exact = sdk.join(format!("platforms/android-{TARGET_SDK}/android.jar"));
    if exact.is_file() {
        return Ok(exact);
    }
    let missing = || {
        format!(
            "Android SDK platform {TARGET_SDK} is missing; run sdkmanager 'platforms;android-{TARGET_SDK}'"
        )
    };
    if !allow_newer {
        return Err(missing());
    }
    versions(sdk.join("platforms"), "android-")
        .filter(|(version, _)| version[0] >= TARGET_SDK)
        .filter_map(|(mut version, dir)| {
            while version.last() == Some(&0) {
                version.pop();
            }
            let jar = dir.join("android.jar");
            jar.is_file().then_some((version, jar))
        })
        .max()
        .map(|(_, jar)| jar)
        .ok_or_else(missing)
}
