//! The app's languages and the literal keys of app.json in a property list.

use super::{invalid_manifest, strings, xml_escape, PlistOptions};
use crate::StampError;
use exact_module_schema::local::LOCALIZATIONS;
use serde_json::Value;
use std::collections::BTreeMap;
use std::fmt::Write as _;
use std::path::Path;

impl PlistOptions {
    /// Declare the languages of the app in `app_dir`.
    pub fn with_languages(
        mut self,
        app_dir: &Path,
        manifest: &contract::Manifest,
    ) -> Result<Self, StampError> {
        self.languages =
            languages(app_dir, manifest, &mut self.info_keys).map_err(invalid_manifest)?;
        Ok(self)
    }
}

/// The languages an Apple build declares: `CFBundleLocalizations`, which this takes out of the
/// app's literal keys, or else the ones that the app's own files name.
pub fn languages(
    app_dir: &Path,
    manifest: &contract::Manifest,
    keys: &mut BTreeMap<String, Value>,
) -> Result<Vec<String>, String> {
    match keys.remove(LOCALIZATIONS) {
        Some(tags) => Ok(strings(&tags).map(str::to_owned).collect()),
        None => contract::languages(app_dir, manifest),
    }
}

/// The keys that declare `languages`. The system keeps its own texts in a bundle's language,
/// and offers a choice of language in Settings, only for the ones the bundle names.
pub fn language_keys(languages: &[String]) -> BTreeMap<String, Value> {
    let Some(base) = languages.first() else {
        return BTreeMap::new();
    };
    BTreeMap::from([
        ("CFBundleDevelopmentRegion".into(), base.as_str().into()),
        (LOCALIZATIONS.into(), languages.into()),
    ])
}

/// Append the literal keys of app.json to a property list dictionary.
pub fn write_info_keys(xml: &mut String, keys: &BTreeMap<String, Value>) {
    fn write_value(xml: &mut String, value: &Value) {
        let _ = match value {
            // `info_keys` refuses null.
            Value::Null => Ok(()),
            Value::Bool(on) => write!(xml, "<{on}/>"),
            Value::Number(n) if n.is_f64() => write!(xml, "<real>{n}</real>"),
            Value::Number(n) => write!(xml, "<integer>{n}</integer>"),
            Value::String(text) => write!(xml, "<string>{}</string>", xml_escape(text)),
            Value::Array(items) => {
                xml.push_str("<array>");
                items.iter().for_each(|item| write_value(xml, item));
                xml.write_str("</array>")
            }
            Value::Object(entries) => {
                xml.push_str("<dict>");
                for (key, value) in entries {
                    let _ = write!(xml, "<key>{}</key>", xml_escape(key));
                    write_value(xml, value);
                }
                xml.write_str("</dict>")
            }
        };
    }
    for (key, value) in keys {
        let _ = write!(xml, "<key>{}</key>", xml_escape(key));
        write_value(xml, value);
        xml.push('\n');
    }
}

/// Keep explicit items first. A destination with a custom title or icon needs only one row.
pub fn ios_info_keys(manifest: &Value) -> Result<BTreeMap<String, Value>, String> {
    let mut keys = super::info_keys(manifest, exact_module_schema::Target::Ios)?;
    for shortcut in super::entries(&manifest["shortcuts"]) {
        let items = keys
            .entry("UIApplicationShortcutItems".into())
            .or_insert_with(|| Value::Array(Vec::new()))
            .as_array_mut()
            .ok_or("Use an array for host.ios.infoPlist.UIApplicationShortcutItems.")?;
        let url = shortcut["url"]
            .as_str()
            .ok_or("Give each shortcut a url.")?;
        let kind = format!("exact.url.{url}");
        if items.iter().any(|item| {
            item["UIApplicationShortcutItemUserInfo"]["url"] == url
                || item["UIApplicationShortcutItemType"] == kind
        }) {
            continue;
        }
        let title = shortcut["short_name"]
            .as_str()
            .or_else(|| shortcut["name"].as_str())
            .ok_or("Give each shortcut a name.")?;
        super::validate_plist_xml_string("shortcuts.url", url)?;
        super::validate_plist_xml_string("shortcuts.name", title)?;
        let mut item = serde_json::json!({
            "UIApplicationShortcutItemType": kind,
            "UIApplicationShortcutItemTitle": title,
            "UIApplicationShortcutItemUserInfo": {"url":url}
        });
        for (field, value) in [
            (
                "UIApplicationShortcutItemSubtitle",
                shortcut["description"]
                    .as_str()
                    .filter(|text| !text.is_empty()),
            ),
            (
                "UIApplicationShortcutItemIconSymbolName",
                shortcut["apple"]["symbol"].as_str(),
            ),
        ] {
            if let Some(value) = value {
                super::validate_plist_xml_string(field, value)?;
                item[field] = value.into();
            }
        }
        items.push(item);
    }
    Ok(keys)
}
