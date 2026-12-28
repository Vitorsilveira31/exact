use super::{valid_labels, validate_bundle_id, BTreeMap, Deserialize, StampError};

/// One validated logical background task declaration derived from `app.json` (`LLP 1266.003`).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BackgroundTaskSpec {
    pub id: String,
    pub handler: String,
    /// None for a task of kind `module`, which the app's own module runs.
    pub slot_identifier: Option<String>,
    pub processing: bool,
    pub requires_network: bool,
    pub requires_external_power: bool,
}

/// One deduplicated physical iOS `BGTaskScheduler` slot derived from `background_tasks`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct IosBackgroundSlot {
    pub identifier: String,
    pub processing: bool,
    pub requires_network: bool,
    pub requires_external_power: bool,
}

/// Deduplicate physical iOS `BGTaskScheduler` slots in deterministic sorted identifier order.
pub fn ios_background_slots(tasks: &[BackgroundTaskSpec]) -> Vec<IosBackgroundSlot> {
    let mut slots = BTreeMap::new();
    for task in tasks {
        let Some(identifier) = &task.slot_identifier else {
            continue;
        };
        slots
            .entry(identifier.clone())
            .or_insert_with(|| IosBackgroundSlot {
                identifier: identifier.clone(),
                processing: task.processing,
                requires_network: task.requires_network,
                requires_external_power: task.requires_external_power,
            });
    }
    slots.into_values().collect()
}

fn valid_task_id(raw: &str) -> bool {
    raw.len() <= 128 && valid_labels(raw)
}

fn valid_handler_name(raw: &str) -> bool {
    let mut bytes = raw.bytes();
    let Some(first) = bytes.next() else {
        return false;
    };
    (first.is_ascii_alphabetic() || matches!(first, b'_' | b'$'))
        && bytes.all(|b| b.is_ascii_alphanumeric() || matches!(b, b'_' | b'$'))
}

pub fn physical_slot_suffix(
    processing: bool,
    requires_network: bool,
    requires_external_power: bool,
) -> &'static str {
    if !processing {
        "refresh"
    } else {
        match (requires_network, requires_external_power) {
            (false, false) => "processing",
            (true, false) => "processing.network",
            (false, true) => "processing.power",
            (true, true) => "processing.network-power",
        }
    }
}

#[derive(Clone, Copy, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "lowercase")]
enum RawBackgroundKind {
    Refresh,
    Processing,
    Module,
}

#[derive(Clone, Copy, Default, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "lowercase")]
enum RawNetworkConstraint {
    Any,
    #[default]
    Connected,
    Unmetered,
}

#[derive(Default, Deserialize)]
#[serde(deny_unknown_fields)]
struct RawIosConstraints {
    #[serde(default, rename = "requiresExternalPower")]
    requires_external_power: bool,
}

#[derive(Default, Deserialize)]
#[serde(deny_unknown_fields)]
#[allow(dead_code)]
struct RawAndroidConstraints {
    #[serde(default)]
    charging: bool,
}

#[derive(Default, Deserialize)]
#[serde(deny_unknown_fields)]
struct RawBackgroundConstraints {
    #[serde(default)]
    network: RawNetworkConstraint,
    #[serde(default)]
    ios: RawIosConstraints,
    #[serde(default)]
    #[allow(dead_code)]
    android: RawAndroidConstraints,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct RawBackgroundTask {
    id: String,
    kind: RawBackgroundKind,
    handler: String,
    #[serde(default)]
    constraints: RawBackgroundConstraints,
}

/// Validate `background_tasks` in `manifest` and return sorted logical task specifications
/// mapped to deduplicated physical iOS `BGTaskScheduler` slots (`LLP 1266.003`).
pub fn background_tasks_from_manifest(
    bundle_id: &str,
    manifest: &contract::Manifest,
) -> Result<Vec<BackgroundTaskSpec>, StampError> {
    let invalid = |msg: String| StampError::new("stamp.invalid-background-tasks", msg);
    let Some(raw) = manifest.json.get("background_tasks") else {
        return Ok(Vec::new());
    };
    let entries = raw
        .as_array()
        .ok_or_else(|| invalid("background_tasks must be an array of task declarations".into()))?;
    if entries.is_empty() {
        return Ok(Vec::new());
    }
    validate_bundle_id(bundle_id)?;
    let mut specs = BTreeMap::new();
    for (idx, entry) in entries.iter().enumerate() {
        let task = RawBackgroundTask::deserialize(entry)
            .map_err(|err| invalid(format!("background_tasks[{idx}]: {err}")))?;
        if !valid_task_id(&task.id) {
            return Err(invalid(format!(
                "background_tasks[{idx}].id must be dot-separated ASCII labels"
            )));
        }
        if !valid_handler_name(&task.handler) {
            return Err(invalid(format!(
                "background_tasks[{idx}].handler must be a valid exported identifier"
            )));
        }
        let processing = task.kind == RawBackgroundKind::Processing;
        let requires_network = task.constraints.network != RawNetworkConstraint::Any;
        let requires_external_power = task.constraints.ios.requires_external_power;
        if requires_external_power && !processing {
            return Err(invalid(format!(
                "background_tasks[{idx}] sets requiresExternalPower on a refresh task; use kind \"processing\""
            )));
        }
        let module = task.kind == RawBackgroundKind::Module;
        if module && entry.get("constraints").is_some() {
            return Err(invalid(format!(
                "background_tasks[{idx}].constraints: remove them. A module runs a task of kind \"module\", not the system"
            )));
        }
        let suffix = physical_slot_suffix(processing, requires_network, requires_external_power);
        let slot_identifier = (!module).then(|| format!("{bundle_id}.{suffix}"));
        let spec = BackgroundTaskSpec {
            id: task.id,
            handler: task.handler,
            slot_identifier,
            processing,
            requires_network,
            requires_external_power,
        };
        if let Some(prev) = specs.insert(spec.id.clone(), spec) {
            return Err(StampError::new(
                "stamp.duplicate-background-task",
                format!("duplicate background task id {:?}", prev.id),
            ));
        }
    }
    Ok(specs.into_values().collect())
}
