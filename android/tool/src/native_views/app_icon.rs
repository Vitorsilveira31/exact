//! The launcher aliases of an app whose icon a person can change (LLP 1163).
//!
//! `ExactActivity` gives its launcher entry to one alias for each icon. A phone that shows an alias
//! keeps its name, so the names below cannot change between releases.

use super::{kotlin_literals, write, Result};
use crate::hybrid_verify::HYBRID_ACTIVITY;
use crate::verify::{attribute, quoted};
use contract::{AlternateIcon, LauncherIcons};
use exact_module_schema::local::app_icon;
use std::collections::{BTreeMap, HashMap, HashSet};
use std::path::Path;

pub(super) const ID: &str = app_icon::PACKAGE_ID;
/// The alias of the app's own icon. That of another icon ends with its name.
const OWN: &str = "exact.android.AppIcon";
const LAUNCHER: &str = "exact.modules.exact_app_icon.LauncherActivity";
const FILTER: &str = r#"            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
"#;

/// The icons of an app that has or had alternates.
pub(super) fn read(app: &Path, config: &serde_json::Value) -> Result<LauncherIcons> {
    if config["alternate_icons"].is_null() && !app.join(contract::RELEASED_ICONS).exists() {
        return Ok(LauncherIcons::default());
    }
    crate::hybrid_verify::app_manifest(app)?.launcher_icons(app)
}

fn resource(name: &str) -> String {
    format!("exact_app_icon_{}", name.to_ascii_lowercase())
}

/// Write the pictures into `res` and the Kotlin source of the aliases' activity into `dir`.
pub(super) fn stage(dir: &Path, res: &Path, icons: &LauncherIcons) -> Result<()> {
    if icons.is_empty() {
        // The app can still read availability and request its own icon.
        let source = format!(
            r#"package {}

import android.content.Context

internal val ICONS = emptyList<String>()
internal fun chosenIcon(context: Context): String? = null
internal fun showIcon(context: Context, name: String?) = require(name == null)
"#,
            app_icon::KOTLIN_PACKAGE
        );
        return write(dir, "FixedIcon.kt", source);
    }
    for icon in &icons.current {
        crate::hybrid_verify::adaptive_icon(res, &resource(&icon.name), &icon.png)?;
    }
    let current = kotlin_literals(icons.current.iter().map(|icon| &icon.name))?;
    let retired = kotlin_literals(&icons.retired)?;
    let source = format!(
        "{}\ninternal val ICONS = listOf<String>({current})\ninternal val RETIRED = listOf<String>({retired})\n",
        app_icon::ANDROID_LAUNCHER
    );
    write(dir, "LauncherIcons.kt", source)
}

/// Move the launcher entry of the app's activity to the aliases.
pub(crate) fn aliases(manifest: &str, icons: &LauncherIcons) -> Result<String> {
    let missing = "Alternate icons need one Android launch activity";
    let (start, end) = manifest.split_once(FILTER).ok_or(missing)?;
    let (body, tail) = end.split_once("</application>").ok_or(missing)?;
    let body = body.trim_end();
    let alias = |suffix: &str, attributes: &str| {
        format!(
            "        <activity-alias android:name=\"{OWN}{suffix}\" android:targetActivity=\"{LAUNCHER}\" android:exported=\"true\"{attributes}>\n{FILTER}        </activity-alias>\n"
        )
    };
    let mut entries = format!(
        "        <activity android:name=\"{LAUNCHER}\" android:exported=\"false\" android:theme=\"@android:style/Theme.NoDisplay\" android:taskAffinity=\"\" android:excludeFromRecents=\"true\" android:noHistory=\"true\" />\n"
    );
    entries.push_str(&alias("", ""));
    for AlternateIcon { name, .. } in &icons.current {
        let picture = format!(
            r#" android:enabled="false" android:icon="@mipmap/{}""#,
            resource(name)
        );
        entries.push_str(&alias(&format!(".{name}"), &picture));
    }
    for name in &icons.retired {
        entries.push_str(&alias(&format!(".{name}"), r#" android:enabled="false""#));
    }
    Ok(format!("{start}{body}\n{entries}    </application>{tail}"))
}

/// A row of the tree without its line number and the raw text of a name.
fn entry(row: &str) -> &str {
    let row = row.trim_start();
    let row = row
        .strip_prefix("A: http://schemas.android.com/apk/res/android:name(0x01010003)")
        .unwrap_or(row);
    row.split_once(" (").map_or(row, |(entry, _)| entry)
}

/// Check the aliases in the tree that `aapt2` prints, and return the tree of the same app without
/// them. Its launch activity has the launcher entry, as the checks of every other app expect.
/// `icons` is `None` for an APK that is checked without its app's folder.
pub(crate) fn check(
    tree: &str,
    icons: Option<&LauncherIcons>,
    entries: &HashMap<&str, &[u8]>,
    dex: &HashSet<String>,
) -> Result<Option<String>> {
    const ACTIVITY: &str = "          E: activity ";
    const ALIAS: &str = "          E: activity-alias ";
    const PHONE: &str = "=\"android.intent.category.LAUNCHER\"";
    const TV: &str = "=\"android.intent.category.LEANBACK_LAUNCHER\"";
    let mut launcher = vec![
        "E: intent-filter",
        "E: action",
        "=\"android.intent.action.MAIN\"",
        "E: category",
        PHONE,
    ];
    if tree.contains(TV) {
        launcher.extend(["E: category", TV]);
    }
    let invalid = |what: &str| format!("Android launcher icons: {what}. Rebuild the APK.");
    let mut rest: Vec<String> = Vec::new();
    let mut main = None;
    let mut trampolines = 0;
    let mut own = None;
    // Whether each other alias has an icon.
    let mut found: BTreeMap<String, bool> = BTreeMap::new();
    let mut lines = tree.split_inclusive('\n').peekable();
    while let Some(line) = lines.next() {
        let Some(element) = [ACTIVITY, ALIAS].into_iter().find(|e| line.starts_with(e)) else {
            rest.push(line.into());
            continue;
        };
        let mut block = line.to_owned();
        while let Some(row) = lines.next_if(|row| row.starts_with("           ")) {
            block.push_str(row);
        }
        let read = |key| attribute(&block, element, key).unwrap_or_default();
        let name = read("name(0x01010003)");
        let name = name
            .first()
            .and_then(|name| quoted(name))
            .unwrap_or_default();
        let exported = read("exported(0x01010010)");
        if element == ACTIVITY && name == LAUNCHER {
            if exported != ["false"]
                || !dex.contains(LAUNCHER)
                || block.contains("E: intent-filter ")
            {
                return Err(invalid("their activity must be private and in the DEX"));
            }
            // The framework resource ID of Theme.NoDisplay is stable across SDKs.
            if read("theme(0x01010000)") != ["@0x01030055"]
                || read("taskAffinity(0x01010012)") != ["\"\""]
                || read("excludeFromRecents(0x01010017)") != ["true"]
                || read("noHistory(0x0101022d)") != ["true"]
            {
                return Err(invalid("LauncherActivity must have no window, task affinity or history and stay out of Recents"));
            }
            trampolines += 1;
            continue;
        }
        let suffix = name.strip_prefix(OWN).filter(|_| element == ALIAS);
        let Some(suffix) = suffix else {
            if name == HYBRID_ACTIVITY {
                if block.matches(PHONE).count() > 1 {
                    return Err(invalid("the app's activity has two launcher entries"));
                }
                main = Some(rest.len());
            }
            rest.push(block);
            continue;
        };
        let target = read("targetActivity(0x01010202)");
        let disabled = read("enabled(0x0101000e)") == ["false"];
        if exported != ["true"]
            || target.first().and_then(|t| quoted(t)) != Some(LAUNCHER)
            || disabled == suffix.is_empty()
        {
            return Err(invalid(&format!("the alias {name} has other attributes")));
        }
        let filter: String = block
            .split_inclusive('\n')
            .skip(1)
            .skip_while(|row| !row.contains("E: "))
            .collect();
        if !filter.lines().map(entry).eq(launcher.iter().copied()) {
            return Err(invalid(&format!(
                "the alias {name} needs one launcher filter and nothing else"
            )));
        }
        match suffix.strip_prefix('.') {
            Some(icon) => {
                let pictured = !read("icon(0x01010002)").is_empty();
                let file = format!("res/mipmap-anydpi-v26/{}.xml", resource(icon));
                if pictured && !entries.contains_key(&*file) {
                    return Err(invalid(&format!("{name} needs {file}")));
                }
                found.insert(icon.into(), pictured);
            }
            None => own = Some(filter),
        }
    }
    if let Some(icons) = icons {
        let current = icons.current.iter().map(|icon| (&icon.name, true));
        let retired = icons.retired.iter().map(|name| (name, false));
        let expected: BTreeMap<_, _> = current.chain(retired).collect();
        let changed = found
            .iter()
            .filter_map(|(name, pictured)| match expected.get(name) {
                None => Some(format!(
                    "{name} is not in app.json or {}",
                    contract::RELEASED_ICONS
                )),
                Some(true) if !pictured => Some(format!("{name} has no picture")),
                Some(false) if *pictured => Some(format!("{name} is retired but has a picture")),
                _ => None,
            });
        let missing = expected
            .keys()
            .filter(|name| !found.contains_key(**name))
            .map(|name| format!("{name} is missing"));
        let differences: Vec<_> = changed.chain(missing).collect();
        if !differences.is_empty() {
            return Err(invalid(&differences.join(", ")));
        }
    }
    if found.is_empty() && own.is_none() && trampolines == 0 {
        if dex.contains(LAUNCHER) {
            return Err(invalid("the DEX has LauncherActivity without aliases"));
        }
        return Ok(None);
    }
    let (Some(filter), Some(main), 1, false) = (own, main, trampolines, found.is_empty()) else {
        return Err(invalid(
            "an alias or the activity that it starts is missing",
        ));
    };
    if rest[main].contains(PHONE) {
        return Err(invalid("the app's activity is a second launcher entry"));
    }
    rest[main].push_str(&filter);
    Ok(Some(rest.concat()))
}
