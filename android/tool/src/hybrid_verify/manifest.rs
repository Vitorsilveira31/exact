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

pub(crate) const WINDOW_EXTENSIONS: &str = "androidx.window.extensions";

pub(crate) const PLAYBACK_PERMISSIONS: [&str; 2] = [
    "android.permission.FOREGROUND_SERVICE",
    "android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK",
];

/// Whether the app has a table of strings for a language that reads from right to left.
pub(crate) fn rtl_locale(plan: &exact_plan::Plan) -> bool {
    plan.locales.iter().any(|table| table.rtl)
}

/// Require the `android:supportsRtl` that the host adds after the library manifest preview,
/// and remove it. The remaining tree must still match that preview.
pub(crate) fn rtl_tree(tree: &str) -> Result<String> {
    let values = verify::attribute(tree, "      E: application ", "supportsRtl(0x010103af)");
    reject_if!(values != Some(vec!["true"]) =>
        "The app has a right-to-left language and the APK lacks android:supportsRtl=\"true\". Rebuild the APK.");
    let row = "        A: http://schemas.android.com/apk/res/android:supportsRtl(";
    Ok(tree
        .split_inclusive('\n')
        .filter(|line| !line.starts_with(row))
        .collect())
}

/// Where `aapt2` puts the banner that `stage_icon` writes. It adds the version of the density.
pub(crate) const TV_BANNER: &str = "res/drawable-xhdpi-v4/exact_tv_banner.png";

/// Require the TV declarations of an app that opts in and remove them. Refuse the launcher entry
/// or banner of one that does not. `None` is an APK checked without its app's folder, which has
/// all of them or neither of those two. A launcher entry that does not follow `LAUNCHER`, and a
/// banner outside `<application>`, stay in the tree for the checks after this one. `badge` tells
/// which picture the banner is.
pub(crate) fn television_tree(tree: &str, badge: &str, declared: Option<bool>) -> Result<String> {
    const FEATURE: &str = "      E: uses-feature ";
    const CATEGORY: &str = "                  E: category ";
    const BANNER: &str = "        A: http://schemas.android.com/apk/res/android:banner(";
    let (mut rest, mut seen) = (String::new(), BTreeSet::new());
    let mut application = false;
    let mut lines = tree.split_inclusive('\n').peekable();
    while let Some(line) = lines.next() {
        if line.starts_with("      E: ") {
            application = line.starts_with("      E: application ");
        }
        let mut block = line.to_owned();
        let element = [FEATURE, CATEGORY]
            .into_iter()
            .find(|e| line.starts_with(e));
        if let Some(element) = element {
            while let Some(row) = lines.next_if(|r| r.trim_start().starts_with("A: ")) {
                block.push_str(row);
            }
            let read = |key| verify::attribute(&block, element, key).unwrap_or_default();
            let names = read("name(0x01010003)");
            let optional = read("required(0x0101028e)") == ["false"];
            match names.first().and_then(|name| verify::quoted(name)) {
                Some("android.hardware.touchscreen") if optional => {
                    seen.insert("an optional touchscreen");
                }
                Some("android.software.leanback") if optional => {
                    seen.insert("optional leanback");
                }
                Some("android.intent.category.LEANBACK_LAUNCHER")
                    if rest.lines().next_back().is_some_and(|row| {
                        row.contains("=\"android.intent.category.LAUNCHER\"")
                    }) =>
                {
                    seen.insert("LEANBACK_LAUNCHER");
                }
                _ => {
                    rest.push_str(&block);
                    continue;
                }
            }
        } else if application && line.starts_with(BANNER) {
            seen.insert("a banner");
        } else {
            rest.push_str(line);
        }
    }
    // A library can declare an optional feature.
    let listed = seen.contains("LEANBACK_LAUNCHER") || seen.contains("a banner");
    if declared.unwrap_or(listed) {
        for part in [
            "an optional touchscreen",
            "optional leanback",
            "LEANBACK_LAUNCHER",
            "a banner",
        ] {
            reject_if!(!seen.contains(part) =>
                "The APK of an app with host.android.television lacks {part}. Rebuild the APK.");
        }
        let banners: Vec<_> = badge
            .lines()
            .filter_map(|line| line.split_once(" banner='")?.1.split('\'').next())
            .filter(|file| !file.is_empty())
            .collect();
        reject_if!(banners != [TV_BANNER] =>
            "The APK's TV banner is {banners:?} and must be {TV_BANNER} alone. Rebuild the APK.");
        return Ok(rest);
    }
    reject_if!(listed =>
        "The APK is listed on a TV and app.json has no host.android.television. Rebuild the APK.");
    Ok(tree.to_owned())
}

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

/// Holds an app that draws with Vulkan to the one row that tells a store so.
pub(crate) fn check_vulkan(tree: &str, required: bool) -> Result<()> {
    const ANDROID: &str = "        A: http://schemas.android.com/apk/res/android:";
    let rows: Vec<_> = (tree.split("      E: uses-feature ").skip(1))
        .map(|row| {
            let attributes = row.lines().skip(1);
            let attributes = attributes.map_while(|line| line.strip_prefix(ANDROID));
            attributes.collect::<Vec<_>>()
        })
        .filter(|row| {
            row.iter()
                .any(|a| a.contains("=\"android.hardware.vulkan.version\""))
        })
        .collect();
    let wanted = format!("required(0x0101028e)={required}");
    let version = "version(0x01010519)=0x00401000";
    reject_if!(!matches!(&*rows, [row] if [&*wanted, version].iter().all(|a| row.contains(a))) =>
        "AndroidManifest.xml must have one uses-feature row for android.hardware.vulkan.version 0x401000 with android:required=\"{required}\". Rebuild the APK.");
    Ok(())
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
            // The host declares this one itself for foldables.
            let device_library =
                tag == Some("uses-library") && !block.contains(&format!("\"{WINDOW_EXTENSIONS}\""));
            required |= attribute
                || permission
                || device_library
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

/// A manifest reference must resolve to this file in every configuration.
pub(crate) fn xml_file(table: &str, id: &str, file: &str) -> bool {
    let Some(id) = id.strip_prefix("@0x") else {
        return false;
    };
    let resource = file.trim_start_matches("res/").trim_end_matches(".xml");
    let mut lines = table.lines().map(str::trim_end);
    let entry = format!("    resource 0x{id} {resource}");
    let path = format!("      () (file) {file} type=XML");
    lines.any(|line| line == entry)
        && lines.next() == Some(path.as_str())
        && !lines.next().is_some_and(|line| line.starts_with("      ("))
}

pub(super) fn check_languages(
    plan: &exact_plan::Plan,
    tree: &str,
    file: bool,
    tools: &dyn HybridTools,
) -> Result<()> {
    let expected = plan.locales.len() > 1;
    let config = verify::attribute(tree, "      E: application ", "localeConfig(0x0101065b)");
    let valid = match config.as_deref() {
        Some([]) => !expected,
        Some([id]) if expected => {
            let table = tools.resource_table()?;
            xml_file(&table, id, crate::activity::LOCALES)
        }
        _ => false,
    };
    reject_if!(!valid || file != expected => "Android localeConfig disagrees with the app's languages. Rebuild the APK.");
    if expected {
        let tree = tools.compiled_xml(crate::activity::LOCALES)?;
        let mut rows = tree.lines().filter(|line| !line.starts_with("N: "));
        let root = rows
            .next()
            .is_some_and(|line| line.starts_with("  E: locale-config "));
        let matches = plan.locales.iter().all(|row| {
            rows.next()
                .is_some_and(|line| line.starts_with("      E: locale "))
                && rows.next().and_then(|line| {
                    verify::quoted(line.strip_prefix(
                        "        A: http://schemas.android.com/apk/res/android:name(0x01010003)=",
                    )?)
                }) == Some(plan.str(row.name))
        });
        reject_if!(!root || !matches || rows.next().is_some() =>
            "Android localeConfig lists different languages than the app. Rebuild the APK.");
    }
    Ok(())
}
