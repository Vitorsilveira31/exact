//! Link ActivityKit into an app with `live_activities` (LLP 1126.001 WP9).
use super::core_product::Selected;
use crate::{Failure, Result};
use contract::snapshot::{self, Declaration};
use serde_json::{json, Value};
use sha2::{Digest, Sha256};
use std::fmt::Write;
use std::path::Path;

const HEADER: &str = "\
int32_t exact_session_activities(void *, const uint8_t *, size_t);
bool exact_session_activity_sends(void *, const uint8_t **, size_t *);
bool exact_session_activity_answer(void *, uint64_t, bool, const uint8_t *, size_t);
";

/// Admission checks every declaration. Only the entries the app can use reach the
/// linker, the asset copier and the list of capabilities for signed updates.
pub(crate) fn for_plan<'a>(
    manifest: &'a contract::Manifest,
    plan: &exact_plan::Plan,
    origin: bool,
) -> std::borrow::Cow<'a, contract::Manifest> {
    use std::borrow::Cow;
    if manifest.json.pointer("/live_activities/0").is_none()
        || !origin && exact_core_plan::uses_activities(plan)
    {
        return Cow::Borrowed(manifest);
    }
    let mut selected = manifest.clone();
    selected
        .json
        .as_object_mut()
        .unwrap()
        .remove("live_activities");
    Cow::Owned(selected)
}

/// Whether an activity of app.json has buttons.
pub(super) fn pressed(manifest: &contract::Manifest) -> bool {
    let rows = manifest.json["live_activities"].as_array();
    rows.is_some_and(|rows| rows.iter().any(|row| row.get("press").is_some()))
}

/// What starts an activity of each entry, and whether a push may start it.
fn entries(app: &Path, manifest: &contract::Manifest) -> Result<Vec<(Value, bool)>> {
    let entries = snapshot::compile_entries(app, manifest)
        .map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))?;
    Ok(entries
        .iter()
        .filter_map(|(kind, entry)| {
            let Declaration::Activity(activity) = &entry.declaration else {
                return None;
            };
            let attributes = json!({
                "kind": kind,
                "generation": format!("{:x}", Sha256::digest(entry.plan.encode())),
                "shape": snapshot::shape_digest(&entry.plan),
            });
            Some((attributes, activity.push))
        })
        .collect())
}

impl Selected {
    /// Link ActivityKit where the plan uses an activity and app.json declares one.
    pub(super) fn emit_activities(
        &mut self,
        selected: bool,
        app: &Path,
        manifest: &contract::Manifest,
        (header, registry): (&mut String, &mut String),
    ) -> Result<()> {
        return_if!(!selected && !self.config.uikit.activities => Ok(()));
        let declared = manifest.live_activities()?;
        return_if!(declared.is_empty() => Ok(()));
        header.push_str(HEADER);
        let entries = entries(app, manifest)?;
        let all: Vec<_> = entries.iter().map(|(entry, _)| entry).collect();
        let pushed: Vec<_> = entries.iter().filter(|(_, push)| *push).collect();
        let pushed: Vec<_> = pushed.into_iter().map(|(entry, _)| entry).collect();
        for (name, entries) in [("activityEntries", all), ("pushStartEntries", pushed)] {
            writeln!(registry, "let {name} = {:?}", json!(entries).to_string()).unwrap();
        }
        registry.push_str("let activityStateTypes: [String: String] = [\n");
        for activity in &declared {
            writeln!(registry, "  {:?}: {:?},", activity.kind, activity.state).unwrap();
        }
        registry.push_str("]\n");
        registry.push_str(include_str!("../../../activities/Attributes.swift"));
        registry.push_str(include_str!("../../../activities/Activities.swift"));
        let mut pushed = declared.iter().filter(|activity| activity.push);
        let frequent = pushed.clone().any(|activity| activity.frequent);
        self.packages
            .show_activities(pushed.next().is_some(), frequent);
        Ok(())
    }
}

#[cfg(test)]
#[path = "activities_tests.rs"]
mod tests;
