//! The settings, date, zone and locale an authored test launches with.
use contract_syntax::{Span, Step};
use exact_origin_state::time::WallTime;
use exact_plan::{Plan, SlotsId, Value};
use exact_plan_observe::{
    decode, not_saved, restore, restore_windows, save, windows_bytes, PERSIST_LIMIT,
};
use std::{collections::HashMap, sync::Mutex};

/// One store per authored test, shared across reloads.
#[derive(Default)]
pub struct Settings {
    windows: bool,
    values: Mutex<HashMap<String, Saved>>,
}

enum Saved {
    Json(String),
    Windows(Vec<u8>),
}

impl Settings {
    pub(super) fn new(platform: Option<&str>) -> Self {
        Self {
            windows: platform == Some("windows"),
            ..Self::default()
        }
    }

    // `stored` can reproduce historical data the app can no longer write.
    pub(super) fn seed(&self, name: &str, text: String) {
        self.values
            .lock()
            .unwrap()
            .insert(name.into(), Saved::Json(text));
    }
}

impl exact_core_plan::RootSettings for Settings {
    fn load(&self, plan: &Plan, id: SlotsId) -> Option<Value> {
        let row = plan.slot(id);
        let values = self.values.lock().unwrap();
        match values.get(plan.str(row.name))? {
            Saved::Json(text) => restore(plan, row.ty, text.as_bytes()),
            Saved::Windows(bytes) => restore_windows(plan, row.ty, bytes),
        }
    }

    fn save(&self, plan: &Plan, id: SlotsId, value: &Value) {
        let row = plan.slot(id);
        let name = plan.str(row.name);
        let mut kept = self.values.lock().unwrap();
        let saved = if self.windows {
            let bytes = windows_bytes(plan, row.ty, value);
            if bytes.len() > PERSIST_LIMIT {
                let limit = PERSIST_LIMIT / 1024;
                return eprintln!("Exact did not save {name}. The next start reads the last saved value. Keep the binary value within {limit} KiB on Windows.");
            }
            Saved::Windows(bytes)
        } else {
            let Some(text) = save(plan, row.ty, value) else {
                return eprintln!("{}", not_saved(name));
            };
            Saved::Json(text)
        };
        kept.insert(name.into(), saved);
    }

    fn forget(&self, plan: &Plan, id: SlotsId, _: &Value) {
        let name = plan.str(plan.slot(id).name);
        self.values.lock().unwrap().remove(name);
    }
}

pub fn stored(plan: &Plan, name: &str, value: &str, at: &str) -> Result<String, String> {
    let row = plan
        .slots
        .iter()
        .find(|s| s.persist && s.owner.is_none() && plan.str(s.name) == name)
        .ok_or_else(|| format!("{at} needs a root state declared with `persist`"))?;
    let Some(decoded) = decode(plan, row.ty, value.as_bytes()) else {
        let ty = plan.str(plan.type_(row.ty).name);
        return Err(format!("{at} needs a value of type {ty}"));
    };
    if !decoded.conforms(plan, row.ty) {
        let why = exact_plan::mismatch(plan, &decoded, row.ty);
        return Err(format!("{at}: {why}"));
    }
    save(plan, row.ty, &decoded).ok_or_else(|| format!("{at} exceeds {PERSIST_LIMIT} bytes"))
}

pub(crate) fn time(launch: &[Step]) -> Result<Option<(WallTime, String)>, (Span, String)> {
    use chrono::{DateTime, NaiveDate, NaiveTime, Utc};
    let (mut epoch, mut zone) = (None, None);
    let (mut epoch_at, mut zone_at) = (None, None);
    for step in launch {
        match step {
            Step::Epoch { value, span } => {
                epoch = Some(value.as_str());
                epoch_at = Some(*span);
            }
            Step::TimeZone { zone: name, span } => {
                zone = Some(name.as_str());
                zone_at = Some(*span);
            }
            _ => {}
        }
    }
    let (Some(at), Some(zone_at)) = (epoch_at.or(zone_at), zone_at.or(epoch_at)) else {
        return Ok(None);
    };
    let value = epoch.unwrap_or("0");
    let instant = match value {
        "now" => Some(DateTime::<Utc>::from(std::time::SystemTime::now())),
        _ if value.contains('T') => value.parse().ok(),
        _ if value.contains('-') => value
            .parse::<NaiveDate>()
            .ok()
            .map(|d| d.and_time(NaiveTime::MIN).and_utc()),
        _ => value.parse().ok().and_then(DateTime::from_timestamp_millis),
    }
    .filter(|t| t.timestamp_millis() >= 0)
    .ok_or_else(|| (at, format!("invalid test epoch {value:?}")))?;
    wall_time(instant.timestamp_millis() as f64, zone.unwrap_or("UTC"))
        .map(Some)
        .map_err(|why| (zone_at, why))
}

/// Admit the BCP 47 shape a device host accepts. The app resolves the tag to its own tables.
pub(crate) fn locale(launch: &[Step]) -> Result<Option<String>, (Span, String)> {
    let mut locale = None;
    for step in launch {
        let Step::Locale { tag, span } = step else {
            continue;
        };
        let (language, _) = tag.split_once('-').unwrap_or((tag, ""));
        let valid = tag.len() <= 64
            && language.len() >= 2
            && language.bytes().all(|b| b.is_ascii_alphabetic())
            && tag.split('-').all(|part| {
                (1..=8).contains(&part.len()) && part.bytes().all(|b| b.is_ascii_alphanumeric())
            });
        if !valid {
            return Err((
                *span,
                format!("invalid locale {tag:?}. Use a BCP 47 tag, as \"fr-FR\""),
            ));
        }
        locale = Some(tag.clone());
    }
    Ok(locale)
}

pub(super) fn wall_time(epoch_at_zero: f64, name: &str) -> Result<(WallTime, String), String> {
    let instant = chrono::DateTime::from_timestamp_millis(epoch_at_zero as i64)
        .ok_or("the test clock is outside the supported date range")?;
    let zone = tzdb::tz_by_name(name).ok_or_else(|| format!("unknown time zone {name:?}"))?;
    let local = zone
        .find_local_time_type(instant.timestamp())
        .map_err(|_| "the test clock is outside the supported date range")?;
    let utc_offset = f64::from(local.ut_offset()) / 60.0;
    let time = WallTime {
        epoch_at_zero,
        utc_offset,
    };
    Ok((time, name.into()))
}
