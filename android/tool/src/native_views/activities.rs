//! The live activities that an app shows as notifications (LLP 1126.001 WP12).

use super::{channels, protocol::literal, write, Result};
use contract::snapshot::PathPart;
use std::path::Path;

/// The second lets Android 16 put the notification into the status bar.
pub(crate) const PERMISSIONS: [&str; 2] = [
    "android.permission.POST_NOTIFICATIONS",
    "android.permission.POST_PROMOTED_NOTIFICATIONS",
];

/// Whether the app declares an activity, and its plan reads or sends one.
pub(crate) fn used(plan: &exact_plan::Plan, config: &serde_json::Value) -> bool {
    config["live_activities"].get(0).is_some() && exact_core_plan::uses_activities(plan)
}

/// Write the table that `LiveUpdate.kt` reads.
pub(super) fn stage(root: &Path, dir: &Path) -> Result<()> {
    let manifest = crate::hybrid_verify::app_manifest(root)?;
    let shown = contract::snapshot::live_updates(root, &manifest)
        .map_err(|errors| contract::format_compile_errors(&errors))?;
    let declared = channels::rows(&manifest, root, dir)?;
    let text = |value: Option<&String>| value.map_or(Ok("null".into()), |s| literal(s));
    let mut rows = String::new();
    for entry in shown {
        let activity = entry.activity;
        let label = text(activity.title.as_ref())?;
        let android = activity.android.unwrap_or_default();
        let own = declared
            .iter()
            .find(|(id, _)| android.channel.as_ref() == Some(id));
        let channel = match own {
            Some((_, row)) => row.clone(),
            // A quiet channel, because the app asked for no other.
            None => {
                let id = literal(&format!("exact.activity.{}", activity.kind))?;
                format!("{id}, {label}, 2")
            }
        };
        let mut parts = vec![
            literal(&activity.kind)?,
            literal(&activity.state)?,
            format!("LiveChannel({channel})"),
            label,
        ];
        for field in [
            &android.title,
            &android.text,
            &android.progress,
            &android.chip,
            &android.when,
        ] {
            parts.push(text(field.as_ref())?);
        }
        parts.push(android.public.to_string());
        let path = entry.path.iter().map(|part| {
            Ok(match part {
                PathPart::Text(text) => format!("{} to false", literal(text)?),
                PathPart::Field(name) => format!("{} to true", literal(name)?),
            })
        });
        let path = path.collect::<Result<Vec<_>>>()?.join(", ");
        parts.push(format!("listOf({path})"));
        rows.push_str(&format!("    LiveUpdate({}),\n", parts.join(", ")));
    }
    let icon = channels::icon(&manifest, root, dir)?;
    let table = dir.join("activities");
    std::fs::create_dir(&table).map_err(|e| e.to_string())?;
    write(
        &table,
        "Declared.kt",
        format!("package exact.android\n\ninternal val liveUpdates: List<LiveUpdate> = listOf(\n{rows})\n\ninternal fun liveUpdateIcon(context: android.content.Context): Int = {icon}\n"),
    )
}
