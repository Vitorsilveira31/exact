//! The notification channels that an app declares, the sounds that they play and the icon of a post.

use super::{output, protocol::literal, write, Result};
use sha2::{Digest, Sha256};
use std::path::Path;
use std::process::Command;

/// The compiled sounds, icon, strings and network security configuration. Every link of the app's
/// resources takes this archive.
pub(super) const SOUNDS: &str = "sounds.zip";
/// The start of a sound's resource name.
pub(crate) const SOUND: &str = "exact_sound_";
/// The icon's resource name, which the generated `ReminderIcon.kt` looks up.
pub(crate) const ICON: &str = "exact_notification_icon";

/// The folder that [`pack`] compiles into the archive.
pub(super) const RESOURCES: &str = ".sounds";

/// Return the id of each declared channel with the arguments of its Kotlin constructor, which are
/// the id, the name, the importance and a sound. Put the sounds into [`RESOURCES`].
pub(super) fn rows(
    manifest: &contract::Manifest,
    root: &Path,
    dir: &Path,
) -> Result<Vec<(String, String)>> {
    let mut channels = Vec::new();
    let res = dir.join(RESOURCES);
    for channel in manifest.notification_channels(root)? {
        let mut row = vec![
            literal(channel.id)?,
            literal(channel.name)?,
            channel.importance.to_string(),
        ];
        if let Some((extension, bytes)) = channel.sound {
            // Android keeps the address of a channel's sound. A name made from the id still finds
            // the sound after an update that reorders the channels or replaces the file.
            let digest = format!("{:x}", Sha256::digest(channel.id));
            let name = format!("{SOUND}{}", &digest[..16]);
            let raw = res.join("raw");
            std::fs::create_dir_all(&raw).map_err(|e| e.to_string())?;
            write(&raw, &format!("{name}.{extension}"), bytes)?;
            row.push(literal(&name)?);
        }
        channels.push((channel.id.to_owned(), row.join(", ")));
    }
    Ok(channels)
}

/// Return the Kotlin expression for the icon of a post, whose context is `context`. Put the
/// declared icon into [`RESOURCES`].
pub(super) fn icon(manifest: &contract::Manifest, root: &Path, dir: &Path) -> Result<String> {
    let res = dir.join(RESOURCES);
    let mut icon = "android.R.drawable.ic_popup_reminder".to_string();
    if let Some((extension, bytes)) = manifest.notification_icon(root)? {
        icon = format!(
            "context.resources.getIdentifier(\"{ICON}\", \"drawable\", context.packageName)"
        );
        // Android scales a picture down from the largest density. A vector has no density.
        let folder = res.join(if extension == "xml" {
            "drawable"
        } else {
            "drawable-xxxhdpi"
        });
        std::fs::create_dir_all(&folder).map_err(|e| e.to_string())?;
        write(&folder, &format!("{ICON}.{extension}"), bytes)?;
    }
    Ok(icon)
}

/// Return the declared channels as the provider's argument. Put their sounds, the icon and the
/// string resources in `strings` into [`RESOURCES`], and write the icon's Kotlin source.
pub(super) fn stage(root: &Path, dir: &Path, strings: Option<String>) -> Result<String> {
    let manifest = crate::hybrid_verify::app_manifest(root)?;
    let channels = rows(&manifest, root, dir)?;
    let icon = icon(&manifest, root, dir)?;
    write(
        dir,
        "ReminderIcon.kt",
        format!(
            "package {}\n\ninternal fun icon(context: android.content.Context) = {icon}\n",
            exact_pkg_notifications::KOTLIN_PACKAGE
        ),
    )?;
    if let Some(xml) = strings {
        let values = dir.join(RESOURCES).join("values");
        std::fs::create_dir_all(&values).map_err(|e| e.to_string())?;
        write(&values, "strings.xml", xml)?;
    }
    if channels.is_empty() {
        return Ok(String::new());
    }
    let channel = |(_, row)| format!("exact.modules.exact_notifications.ReminderChannel({row})");
    let channels: Vec<_> = channels.into_iter().map(channel).collect();
    Ok(format!("listOf({})", channels.join(", ")))
}

/// Give Firebase the icon for the messages that it shows itself.
pub(crate) fn name_icon(root: &Path, manifest: &str) -> Result<String> {
    let app = crate::hybrid_verify::app_manifest(root)?;
    if app.notification_icon(root)?.is_none() {
        return Ok(manifest.into());
    }
    let icon = format!(
        "<meta-data android:name=\"com.google.firebase.messaging.default_notification_icon\" android:resource=\"@drawable/{ICON}\"/></application>"
    );
    Ok(manifest.replacen("</application>", &icon, 1))
}

pub(super) fn pack(dir: &Path) -> Result<()> {
    let res = dir.join(RESOURCES);
    if !res.exists() {
        return Ok(());
    }
    let aapt2 = match std::env::var_os("EXACT_AAPT2") {
        Some(path) => path.into(),
        None => crate::hybrid_sdk(false)?.0.aapt2,
    };
    let mut compile = Command::new(aapt2);
    compile.args(["compile", "--dir"]).arg(&res);
    compile.arg("-o").arg(dir.join(SOUNDS));
    output(&mut compile, "compile the app's small resources")?;
    std::fs::remove_dir_all(res).map_err(|e| e.to_string())
}
