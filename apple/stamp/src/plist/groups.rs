//! The App Groups that an app shares with its extensions.
use super::strings;

pub(super) fn declared_app_groups(manifest: &contract::Manifest) -> impl Iterator<Item = &str> {
    strings(&manifest.json["host"]["ios"]["appGroups"])
}

/// The group that `share_target` delivers through comes first.
pub(super) fn app_groups(manifest: &contract::Manifest, identifier: &str) -> Vec<String> {
    let share = (manifest.json.get("share_target")).map(|_| share_group(identifier));
    let own: Vec<_> = share
        .into_iter()
        .chain(widgets_group(manifest, identifier))
        .collect();
    let declared = declared_app_groups(manifest).map(str::to_owned);
    let declared = declared.filter(|group| !own.contains(group));
    own.iter().cloned().chain(declared).collect()
}

/// Where the app saves the values of its widgets (LLP 1126.000 D8).
pub(super) fn widgets_group(manifest: &contract::Manifest, identifier: &str) -> Option<String> {
    manifest.json.pointer("/widgets/0")?;
    Some(format!("group.{identifier}.widgets"))
}

pub fn share_group(identifier: &str) -> String {
    format!("group.{identifier}.share")
}
