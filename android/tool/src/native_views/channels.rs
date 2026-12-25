//! The notification channels that an app declares, and the sounds that they play.

use super::{output, protocol::literal, write, Result};
use sha2::{Digest, Sha256};
use std::path::Path;
use std::process::Command;

/// The compiled sounds. Every link of the app's resources takes this archive.
pub(super) const SOUNDS: &str = "sounds.zip";
/// The start of a sound's resource name.
pub(crate) const SOUND: &str = "exact_sound_";

/// Return the declared channels as the provider's argument. Compile their sounds beside it.
pub(super) fn stage(root: &Path, dir: &Path) -> Result<String> {
    let manifest = crate::hybrid_verify::app_manifest(root)?;
    let mut channels = Vec::new();
    let mut sounds = false;
    let res = dir.join(".sounds");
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
            sounds = true;
        }
        channels.push(format!(
            "exact.modules.exact_notifications.ReminderChannel({})",
            row.join(", ")
        ));
    }
    if sounds {
        let aapt2 = match std::env::var_os("EXACT_AAPT2") {
            Some(path) => path.into(),
            None => crate::hybrid_sdk(false)?.0.aapt2,
        };
        let mut compile = Command::new(aapt2);
        compile.args(["compile", "--dir"]).arg(&res);
        compile.arg("-o").arg(dir.join(SOUNDS));
        output(&mut compile, "compile the channel sounds")?;
        std::fs::remove_dir_all(res).map_err(|e| e.to_string())?;
    }
    if channels.is_empty() {
        return Ok(String::new());
    }
    Ok(format!("listOf({})", channels.join(", ")))
}
