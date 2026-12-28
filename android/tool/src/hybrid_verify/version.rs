use super::HybridVerifyOptions;
use crate::{verify, Result};
use contract::Manifest;
use std::env;

/// Whether the uniform renderer draws the app (LLP 1172.023.007 D16).
pub fn draws_uniformly(app: &std::path::Path) -> Result<bool> {
    Ok(super::uniform::draws(&super::app_manifest(app)?))
}

/// Only the final field, the label, may contain colons or line breaks.
pub fn hybrid_settings(app: &std::path::Path, play: bool) -> Result<String> {
    let manifest = super::app_manifest(app)?;
    let package = super::hybrid_package(&manifest.json)?;
    let label = if manifest.declared {
        &manifest.name
    } else {
        "Exact"
    };
    let fields = if play {
        reject_if!(manifest.television() =>
            "A Play build cannot package host.android.television yet. Remove it, or build a direct APK with exact build android.");
        ":".into()
    } else {
        let options = HybridVerifyOptions::default().with_version_env()?;
        let version = options.apk_version(&manifest)?;
        format!(
            "{}:{}",
            version.code.unwrap_or_default(),
            version.name.unwrap_or_default()
        )
    };
    let abis = super::android_abis(&manifest.json)?;
    let abis = abis.as_deref().unwrap_or("arm64-v8a");
    Ok(format!("{abis}:{package}:{fields}:{label}"))
}

/// Write the app's TV banner and icon resources under `res`. Return whether `app.json` lists a
/// PNG icon.
pub fn stage_icon(app: &std::path::Path, res: &std::path::Path) -> Result<bool> {
    let manifest = super::app_manifest(app)?;
    if let Some(banner) = manifest.television_banner(app)? {
        write_resource(res, "drawable-xhdpi", "exact_tv_banner.png", &banner)?;
    }
    let Some(png) = manifest.png_icon(app, "maskable")? else {
        return Ok(false);
    };
    adaptive_icon(res, "exact_app_icon", &png)?;
    Ok(true)
}

/// Record the alternate icons of a build that can reach other people. A Play build stops when it
/// adds a name, because its receipt covers the app's folder as it was.
pub fn record_icons(app: &std::path::Path, play: bool) -> Result<()> {
    let added = super::app_manifest(app)?.record_launcher_icons(app)?;
    if added.is_empty() {
        return Ok(());
    }
    let recorded = format!(
        "Added {} to {}. Commit that file, so that a later build cannot drop an icon that a person chose.",
        added.join(", "),
        contract::RELEASED_ICONS
    );
    reject_if!(play => "{recorded} Then build again.");
    println!("{recorded}");
    Ok(())
}

/// Write the resources of the icon `@mipmap/<name>` under `res`.
pub(crate) fn adaptive_icon(res: &std::path::Path, name: &str, png: &[u8]) -> Result<()> {
    // A launcher shows at least the middle 72 of an adaptive icon's 108 units, so the inset
    // is a sixth of its side.
    let adaptive = format!(
        r#"<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
<background android:drawable="@android:color/white" />
<foreground><inset android:drawable="@drawable/{name}" android:inset="16.667%" /></foreground>
</adaptive-icon>"#
    );
    write_resource(res, "drawable-nodpi", &format!("{name}.png"), png)?;
    write_resource(
        res,
        "mipmap-anydpi-v26",
        &format!("{name}.xml"),
        adaptive.as_bytes(),
    )
}

fn write_resource(res: &std::path::Path, folder: &str, name: &str, bytes: &[u8]) -> Result<()> {
    let folder = res.join(folder);
    std::fs::create_dir_all(&folder)
        .and_then(|()| std::fs::write(folder.join(name), bytes))
        .map_err(|e| format!("stage {name}: {e}"))
}

pub(super) struct ApkVersion<'a> {
    pub(super) code: Option<&'a str>,
    pub(super) name: Option<&'a str>,
}

impl HybridVerifyOptions {
    pub fn check_apk_version(manifest: &Manifest) -> Result<()> {
        Self::default()
            .with_version_env()?
            .apk_version(manifest)
            .map(drop)
    }

    pub(super) fn with_version_env(self) -> Result<Self> {
        let setting = |key| match env::var(key) {
            Ok(value) => Ok(Some(value)),
            Err(env::VarError::NotPresent) => Ok(None),
            Err(_) => Err(format!("Set {key} to a UTF-8 string.")),
        };
        Ok(Self {
            version_override: setting("EXACT_VERSION")?,
            build_number_override: setting("EXACT_BUILD_NUMBER")?,
            ..self
        })
    }

    pub(super) fn apk_version<'a>(&'a self, manifest: &'a Manifest) -> Result<ApkVersion<'a>> {
        let version = self.version_override.as_deref();
        reject_if!(version.is_some_and(|name| !Manifest::valid_version(name)) =>
            "Set EXACT_VERSION to a numeric version with one to three parts.");
        let name = version.or(manifest.version());
        let code = self
            .build_number_override
            .as_deref()
            .or(manifest.build_number("android"))
            .or(name.map(|_| "1"));
        reject_if!(code.is_some_and(|n| !Manifest::valid_android_build_number(n)) =>
            "Set EXACT_BUILD_NUMBER, host.android.buildNumber or app.buildNumber to a decimal string from 1 to 2100000000 without leading zeros.");
        Ok(ApkVersion { code, name })
    }
}

// AAPT2 preserves a linked integer's hexadecimal notation in the XML tree.
fn same_integer(value: &str, expected: &str) -> bool {
    value == expected
        || value
            .strip_prefix("0x")
            .and_then(|hex| u32::from_str_radix(hex, 16).ok())
            .is_some_and(|code| code.to_string() == expected)
}

impl ApkVersion<'_> {
    pub(super) fn verify(&self, tree: &str) -> Result<()> {
        let values = |key| verify::attribute(tree, "  E: manifest ", key);
        let name_matches = match (self.name, values("versionName(0x0101021c)").as_deref()) {
            (None, Some([])) => true,
            (Some(name), Some([value])) => verify::quoted(value) == Some(name),
            _ => false,
        };
        let code_matches = match (self.code, values("versionCode(0x0101021b)").as_deref()) {
            (None, Some([])) => true,
            (Some(code), Some([value])) => same_integer(value, code),
            _ => false,
        };
        // Badging omits the high word of Android's installed longVersionCode.
        let major = values("versionCodeMajor(0x01010576)");
        let major_matches = match major.as_deref() {
            Some([]) => true,
            Some([value]) => self.code.is_some() && same_integer(value, "0"),
            _ => false,
        };
        reject_if!(!name_matches || !code_matches || !major_matches =>
            "Signed APK version mismatch. Expected versionCode {} and versionName {}. Relink Android resources for this build.",
            self.code.unwrap_or("absent"), self.name.unwrap_or("absent"));
        Ok(())
    }
}

#[cfg(test)]
#[path = "version_tests.rs"]
mod tests;
