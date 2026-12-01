//! Activity entries share the app's cohort, never a generated Swift state type.
//! @ref LLP 1126.001 WP8, LLP 1126 D9.
use super::Manifest;
use serde_json::Value;
use std::collections::HashSet;

/// A Live Activity's declaration. Placements belong to its component's view.
#[derive(Debug, Clone, PartialEq)]
pub struct Activity {
    /// Stable entry identifier, unique across widgets and activities.
    pub kind: String,
    /// Literal platform label; absence is left to the platform host.
    pub title: Option<String>,
    /// Literal platform description; absence is left to the platform host.
    pub description: Option<String>,
    /// Root component, whose props match the state shape.
    pub component: String,
    /// Contract shape for the JSON state.
    pub state: String,
    /// Placeholder state, validated at bake.
    pub preview: Value,
    /// The app's backend advances this activity through APNs / FCM.
    pub push: bool,
    /// Request ActivityKit's frequent-update budget.
    pub frequent: bool,
    /// Android's ongoing notification for this activity, which asks to be
    /// promoted to a Live Update (LLP 1126 D13). Absent, Android refuses the
    /// activity's sends.
    pub android: Option<AndroidActivity>,
}

/// An interactive button shown on an Android Live Update notification (at most 3).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct AndroidActivityAction {
    /// Visible button label.
    pub title: String,
    /// Static deep link URL opened when tapped.
    pub url: Option<String>,
    /// State field (`string | option<string>`) supplying the deep link URL.
    pub url_field: Option<String>,
    /// When true, tapping cancels and ends the Live Update immediately.
    pub dismiss: bool,
    /// Optional monochrome `symbol:<name>` icon.
    pub icon: Option<String>,
}

/// The state fields and declarative style options an Android Live Update shows.
#[derive(Debug, Clone, PartialEq)]
pub struct AndroidActivity {
    /// A channel `host.android.notificationChannels` declares, or `default`.
    pub channel: String,
    /// A string field: the notification's title.
    pub title: String,
    /// A string field: its body text.
    pub text: Option<String>,
    /// A string field: header subtext (`setSubText`).
    pub sub_text: Option<String>,
    /// A number field from 0 to 1: its progress bar.
    pub progress: Option<String>,
    /// A bool field: indeterminate progress mode.
    pub indeterminate: Option<String>,
    /// A list-of-records field (`{length, color?}`): Android 16 `ProgressStyle` segments.
    pub segments: Option<String>,
    /// A list-of-records field (`{position, color?}`, `position` from 0 to 1): Android 16 `ProgressStyle` milestone points.
    pub points: Option<String>,
    /// A list-of-records field (`{label, value}`): Android 17 `MetricStyle` (formatted fallback pre-37).
    pub metrics: Option<String>,
    /// A string field: the status-bar chip's text.
    pub chip: Option<String>,
    /// A number field, Unix milliseconds: the notification's time.
    pub when: Option<String>,
    /// A string field: deep-link URL opened when tapping the notification.
    pub url: Option<String>,
    /// A string field (`assets/...` or `app:/...`): optional large icon.
    pub large_icon: Option<String>,
    /// Android notification category (`progress`, `navigation`, `status`, `transport`, ...).
    pub category: Option<String>,
    /// Chronometer mode (`auto`, `countdown`, `elapsed`, `none`).
    pub chronometer: Option<String>,
    /// Lock-screen visibility (`public`, `private`, `secret`).
    pub visibility: Option<String>,
    /// Android 16 `ProgressStyle.setStyledByProgress` (default true).
    pub styled_by_progress: Option<bool>,
    /// Monochrome `symbol:<name>` status-bar small icon override.
    pub icon: Option<String>,
    /// `symbol:<name>` or `assets/...` icon for `ProgressStyle.setProgressTrackerIcon`.
    pub tracker_icon: Option<String>,
    /// `symbol:<name>` or `assets/...` icon for `ProgressStyle.setProgressStartIcon`.
    pub start_icon: Option<String>,
    /// `symbol:<name>` or `assets/...` icon for `ProgressStyle.setProgressEndIcon`.
    pub end_icon: Option<String>,
    /// Up to 3 interactive notification action buttons.
    pub actions: Vec<AndroidActivityAction>,
}

impl Default for AndroidActivity {
    fn default() -> Self {
        Self {
            channel: "default".to_owned(),
            title: String::new(),
            text: None,
            sub_text: None,
            progress: None,
            indeterminate: None,
            segments: None,
            points: None,
            metrics: None,
            chip: None,
            when: None,
            url: None,
            large_icon: None,
            category: None,
            chronometer: None,
            visibility: None,
            styled_by_progress: None,
            icon: None,
            tracker_icon: None,
            start_icon: None,
            end_icon: None,
            actions: Vec::new(),
        }
    }
}

const ANDROID_KEYS: [&str; 22] = [
    "channel",
    "title",
    "text",
    "subText",
    "progress",
    "indeterminate",
    "segments",
    "points",
    "metrics",
    "chip",
    "when",
    "url",
    "largeIcon",
    "category",
    "chronometer",
    "visibility",
    "styledByProgress",
    "icon",
    "trackerIcon",
    "startIcon",
    "endIcon",
    "actions",
];

const CATEGORIES: [&str; 11] = [
    "progress",
    "navigation",
    "status",
    "transport",
    "workout",
    "stopwatch",
    "location_sharing",
    "call",
    "event",
    "reminder",
    "service",
];

const CHRONOMETERS: [&str; 4] = ["auto", "countdown", "elapsed", "none"];
const VISIBILITIES: [&str; 3] = ["public", "private", "secret"];

fn check_label(at: &str, value: &Value) -> Result<String, String> {
    value
        .as_str()
        .filter(|s| {
            !s.trim().is_empty()
                && !s
                    .chars()
                    .any(|c| c.is_control() || matches!(c, '\u{2028}' | '\u{2029}'))
        })
        .map(str::to_owned)
        .ok_or_else(|| format!("{at} must be a non-empty string without control characters"))
}

fn check_symbol_or_asset(at: &str, value: &Value, allow_asset: bool) -> Result<String, String> {
    let raw = value.as_str().filter(|s| !s.is_empty()).ok_or_else(|| {
        if allow_asset {
            format!("{at} must be `symbol:<name>` or an `assets/...` path")
        } else {
            format!("{at} must be `symbol:<name>`")
        }
    })?;
    if let Some(sym) = raw.strip_prefix("symbol:") {
        if sym.is_empty() || sym.chars().any(|c| c.is_control() || c.is_whitespace()) {
            return Err(format!("{at} must name a valid symbol after `symbol:`"));
        }
        return Ok(raw.to_owned());
    }
    if allow_asset
        && raw.starts_with("assets/")
        && !raw.contains('\\')
        && !raw.chars().any(|c| c.is_control())
        && raw
            .split('/')
            .all(|p| !p.is_empty() && p != "." && p != "..")
    {
        return Ok(raw.to_owned());
    }
    Err(if allow_asset {
        format!("{at} must be `symbol:<name>` or an `assets/...` path")
    } else {
        format!("{at} must be `symbol:<name>`")
    })
}

fn parse_actions(at: &str, value: &Value) -> Result<Vec<AndroidActivityAction>, String> {
    let list = value
        .as_array()
        .ok_or_else(|| format!("{at}.actions must be an array of up to 3 actions"))?;
    if list.len() > 3 {
        return Err(format!(
            "{at}.actions has {} items; Android shows at most 3 notification actions",
            list.len()
        ));
    }
    list.iter()
        .enumerate()
        .map(|(i, item)| {
            let loc = format!("{at}.actions[{i}]");
            let obj = item
                .as_object()
                .ok_or_else(|| format!("{loc} must be an object"))?;
            for key in obj.keys() {
                if !["title", "url", "urlField", "dismiss", "icon"].contains(&key.as_str()) {
                    return Err(format!(
                        "{loc}.{key} is unknown; use title, url, urlField, dismiss, icon"
                    ));
                }
            }
            let title = obj
                .get("title")
                .ok_or_else(|| format!("{loc}.title is required"))
                .and_then(|v| check_label(&format!("{loc}.title"), v))?;
            let url = obj
                .get("url")
                .map(|v| {
                    let s = check_label(&format!("{loc}.url"), v)?;
                    if !s.starts_with('/') || s.starts_with("//") {
                        return Err(format!(
                            "{loc}.url {s} must be an app path, starting with one /"
                        ));
                    }
                    Ok(s)
                })
                .transpose()?;
            let url_field = obj
                .get("urlField")
                .map(|v| {
                    v.as_str()
                        .filter(|s| !s.is_empty())
                        .map(str::to_owned)
                        .ok_or_else(|| {
                            format!("{loc}.urlField must name a field of the state shape")
                        })
                })
                .transpose()?;
            let dismiss = obj
                .get("dismiss")
                .map(|v| {
                    v.as_bool()
                        .ok_or_else(|| format!("{loc}.dismiss must be a Boolean"))
                })
                .transpose()?
                .unwrap_or(false);
            let icon = obj
                .get("icon")
                .map(|v| check_symbol_or_asset(&format!("{loc}.icon"), v, false))
                .transpose()?;
            let modes = usize::from(url.is_some())
                + usize::from(url_field.is_some())
                + usize::from(dismiss);
            if modes != 1 {
                return Err(format!(
                    "{loc} must set exactly one of `url`, `urlField`, or `dismiss: true`"
                ));
            }
            Ok(AndroidActivityAction {
                title,
                url,
                url_field,
                dismiss,
                icon,
            })
        })
        .collect()
}

fn android(at: &str, value: &Value) -> Result<AndroidActivity, String> {
    let at = format!("{at}.android");
    let object = value
        .as_object()
        .ok_or_else(|| format!("{at} must be an object naming state fields"))?;
    for key in object.keys() {
        if !ANDROID_KEYS.contains(&key.as_str()) {
            return Err(format!(
                "{at}.{key} is unknown; use {}",
                ANDROID_KEYS.join(", ")
            ));
        }
    }
    let field = |key: &str| {
        object
            .get(key)
            .map(|v| {
                v.as_str()
                    .filter(|v| !v.is_empty())
                    .map(str::to_owned)
                    .ok_or_else(|| format!("{at}.{key} must name a field of the state shape"))
            })
            .transpose()
    };
    let choice = |key: &str, allowed: &[&str]| {
        object
            .get(key)
            .map(|v| {
                v.as_str()
                    .filter(|s| allowed.contains(s))
                    .map(str::to_owned)
                    .ok_or_else(|| format!("{at}.{key} must be one of {}", allowed.join(", ")))
            })
            .transpose()
    };
    let channel = match object.get("channel") {
        None => "default".to_owned(),
        Some(v) => v
            .as_str()
            .filter(|s| !s.is_empty())
            .map(str::to_owned)
            .ok_or_else(|| format!("{at}.channel must be a channel id"))?,
    };
    let styled_by_progress = object
        .get("styledByProgress")
        .map(|v| {
            v.as_bool()
                .ok_or_else(|| format!("{at}.styledByProgress must be a Boolean"))
        })
        .transpose()?;
    Ok(AndroidActivity {
        channel,
        title: field("title")?.ok_or_else(|| {
            format!("{at}.title is required: the state field the notification's title shows")
        })?,
        text: field("text")?,
        sub_text: field("subText")?,
        progress: field("progress")?,
        indeterminate: field("indeterminate")?,
        segments: field("segments")?,
        points: field("points")?,
        metrics: field("metrics")?,
        chip: field("chip")?,
        when: field("when")?,
        url: field("url")?,
        large_icon: field("largeIcon")?,
        category: choice("category", &CATEGORIES)?,
        chronometer: choice("chronometer", &CHRONOMETERS)?,
        visibility: choice("visibility", &VISIBILITIES)?,
        styled_by_progress,
        icon: object
            .get("icon")
            .map(|v| check_symbol_or_asset(&format!("{at}.icon"), v, false))
            .transpose()?,
        tracker_icon: object
            .get("trackerIcon")
            .map(|v| check_symbol_or_asset(&format!("{at}.trackerIcon"), v, true))
            .transpose()?,
        start_icon: object
            .get("startIcon")
            .map(|v| check_symbol_or_asset(&format!("{at}.startIcon"), v, true))
            .transpose()?,
        end_icon: object
            .get("endIcon")
            .map(|v| check_symbol_or_asset(&format!("{at}.endIcon"), v, true))
            .transpose()?,
        actions: object
            .get("actions")
            .map(|v| parse_actions(&at, v))
            .transpose()?
            .unwrap_or_default(),
    })
}

impl Manifest {
    /// Read activities with the same identifier and literal-label rules as widgets.
    pub fn live_activities(&self) -> Result<Vec<Activity>, String> {
        let Some(value) = self.json.get("live_activities") else {
            return Ok(Vec::new());
        };
        let rows = value.as_array().ok_or("live_activities must be an array")?;
        let mut kinds: HashSet<_> = self
            .widgets()?
            .iter()
            .map(|w| w.kind.to_ascii_lowercase())
            .collect();
        rows.iter()
            .enumerate()
            .map(|(i, row)| {
                let at = format!("live_activities[{i}]");
                let object = row
                    .as_object()
                    .ok_or_else(|| format!("{at} must be an object"))?;
                for key in object.keys() {
                    if ![
                        "kind",
                        "component",
                        "state",
                        "preview",
                        "title",
                        "description",
                        "push",
                        "frequent",
                        "android",
                    ]
                    .contains(&key.as_str())
                    {
                        return Err(format!("{at}.{key} is unknown; remove it"));
                    }
                }
                let name = |key: &str| {
                    object
                        .get(key)
                        .and_then(Value::as_str)
                        .filter(|v| exact_plan::entry_identifier(v))
                        .map(str::to_owned)
                        .ok_or_else(|| format!("{at}.{key} must be an identifier"))
                };
                let label = |key: &str| {
                    object
                        .get(key)
                        .map(|v| check_label(&format!("{at}.{key}"), v))
                        .transpose()
                };
                let flag = |key: &str| {
                    object
                        .get(key)
                        .map(|v| {
                            v.as_bool()
                                .ok_or_else(|| format!("{at}.{key} must be a Boolean"))
                        })
                        .transpose()
                        .map(|v| v.unwrap_or(false))
                };
                let kind = name("kind")?;
                if !kinds.insert(kind.to_ascii_lowercase()) {
                    return Err(format!(
                        "{at}.kind repeats {kind}; give each widget and activity a unique kind"
                    ));
                }
                Ok(Activity {
                    kind,
                    title: label("title")?,
                    description: label("description")?,
                    component: name("component")?,
                    state: name("state")?,
                    preview: object
                        .get("preview")
                        .filter(|v| v.is_object())
                        .ok_or_else(|| format!("{at}.preview must be an object of state fields"))?
                        .clone(),
                    push: flag("push")?,
                    frequent: flag("frequent")?,
                    android: object.get("android").map(|v| android(&at, v)).transpose()?,
                })
            })
            .collect()
    }
}
