//! What the manifest of a hybrid app may declare, read from the tree that `aapt2` prints.

use super::*;

/// Refuse any non-allowlisted `android:usesCleartextTraffic` value on `<application>` unless
/// explicitly opted in. Uses `verify::attribute` so duplicate `<application>` elements, resource
/// references (`@bool/...`), and raw `aapt2` boolean encodings (`(type 0x12)0xffffffff`) all fail
/// closed (`P13`).
pub(crate) fn check_cleartext(tree: &str, allow_cleartext: bool) -> Result<()> {
    let values = verify::attribute(
        tree,
        "      E: application ",
        "usesCleartextTraffic(0x010104ec)",
    )
    .ok_or("AndroidManifest.xml must declare exactly one <application>; rebuild the manifest")?;
    reject_if!(!allow_cleartext && !matches!(values.as_slice(), [] | ["false"]) =>
        "release hybrid APK declares non-false android:usesCleartextTraffic ({values:?}); omit cleartext traffic or pass --allow-cleartext for local dev");
    Ok(())
}

pub(crate) const PLAYBACK_PERMISSIONS: [&str; 2] = [
    "android.permission.FOREGROUND_SERVICE",
    "android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK",
];

/// Remove only the three host declarations added after the library manifest preview.
/// The remaining tree must still match that preview, including other services.
pub(super) fn playback_tree(tree: &str) -> Result<String> {
    let mut seen = BTreeSet::new();
    let mut rest = String::new();
    let mut lines = tree.split_inclusive('\n').peekable();
    while let Some(line) = lines.next() {
        let service = line.starts_with("          E: service ");
        if !service && !line.starts_with("      E: uses-permission ") {
            rest.push_str(line);
            continue;
        }
        let indent = if service { "           " } else { "       " };
        let mut block = line.to_owned();
        while let Some(row) = lines.next_if(|r| r.starts_with(indent)) {
            block.push_str(row);
        }
        let element = if service {
            "          E: service "
        } else {
            "      E: uses-permission "
        };
        let attr = |key| verify::attribute(&block, element, key);
        let names = attr("name(0x01010003)");
        let Some([value]) = names.as_deref() else {
            rest.push_str(&block);
            continue;
        };
        let name = verify::quoted(value).unwrap_or_default();
        if name != "exact.android.PlaybackService" && !PLAYBACK_PERMISSIONS.contains(&name) {
            rest.push_str(&block);
            continue;
        }
        let valid = if service {
            name == "exact.android.PlaybackService"
                && block.lines().count() == 5
                && attr("exported(0x01010010)") == Some(vec!["false"])
                && attr("stopWithTask(0x0101036a)") == Some(vec!["true"])
                && attr("foregroundServiceType(0x01010599)") == Some(vec!["0x00000002"])
        } else {
            name.starts_with("android.permission.") && block.lines().count() == 2
        };
        reject_if!(!valid => "Unexpected background playback declaration for {name}. Rebuild the APK.");
        reject_if!(!seen.insert(name.to_owned()) =>
            "Duplicate background playback declaration for {name}. Rebuild the APK.");
    }
    reject_if!(seen.len() != PLAYBACK_PERMISSIONS.len() + 1 =>
        "Missing or duplicate background playback declarations. Rebuild the APK.");
    Ok(rest)
}

/// Separate the library subtrees from the launcher protocol audit. Hash the same
/// AAPT2 output at preview and verification, including nested filters and metadata.
pub(crate) fn component_tree(tree: &str) -> (Option<[u8; 32]>, String) {
    let mut host = String::new();
    let mut components = Sha256::new();
    let mut required = false;
    let mut application = false;
    let mut lines = tree.split_inclusive('\n').peekable();
    while let Some(line) = lines.next() {
        if line.starts_with("    A: package=") {
            components.update(line);
        }
        let tag = line.split_whitespace().nth(1);
        if line.starts_with("      E: ") {
            application = tag == Some("application");
        }
        let app_child = application && line.starts_with("          E: ");
        let attribute = application
            && line
                .strip_prefix("        A: http://schemas.android.com/apk/res/android:")
                .is_some_and(|name| {
                    name.starts_with("supportsRtl(") || name.starts_with("appComponentFactory(")
                });
        let queries = line.starts_with("      E: queries ");
        let root = queries
            || line.starts_with("      E: uses-permission ")
            || line.starts_with("      E: permission ");
        if !(app_child || attribute || root) {
            host.push_str(line);
            continue;
        }
        let mut block = line.to_owned();
        let indent = if root { "       " } else { "           " };
        while let Some(row) = lines.next_if(|r| r.starts_with(indent)) {
            block.push_str(row);
        }
        if queries {
            host.push_str(&block);
        }
        if tag == Some("activity") {
            let attr = |key| verify::attribute(&block, "          E: activity ", key);
            let name = attr("name(0x01010003)");
            if matches!(name.as_deref(), Some([v]) if matches!(verify::quoted(v), Some(HYBRID_ACTIVITY | protocol::DOCUMENT)))
            {
                host.push_str(&block);
                continue;
            }
            required |= attr("exported(0x01010010)") != Some(vec!["false"])
                || block.contains("E: intent-filter ");
        } else {
            // Any remaining playback permission must belong to an approved library.
            let permission = tag == Some("uses-permission")
                && verify::attribute(&block, "      E: uses-permission ", "name(0x01010003)")
                    .is_some_and(|names| {
                        names
                            .into_iter()
                            .filter_map(verify::quoted)
                            .any(|name| PLAYBACK_PERMISSIONS.contains(&name))
                    });
            required |= attribute
                || permission
                || matches!(
                    tag,
                    Some("provider" | "receiver" | "activity-alias" | "service" | "permission")
                );
        }
        // Packaging can insert a feature before the application, shifting source lines.
        for row in block.lines() {
            let value = if row.trim_start().starts_with("E: ") {
                row.split_once(" (line=")
                    .map_or(row, |(element, _)| element)
            } else {
                row
            };
            components.update(value);
            components.update(b"\n");
        }
    }
    if required {
        (Some(components.finalize().into()), host)
    } else {
        (None, tree.into())
    }
}
