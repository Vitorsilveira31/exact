//! The file and the color of a `map-points` (LLP 1172.008.000 §3.6).

use crate::LowerError;
use contract_syntax::Span;
use serde_json::Value;
use std::collections::HashSet;
use std::path::Path;

pub(super) const SOURCE: &str = "map-points source";
pub(super) const COLOR: &str = "map-points color";

/// What a host would refuse of a literal, which the build can already see.
pub(super) fn refusal(
    what: &'static str,
    root: &Path,
    value: &str,
    span: Span,
) -> Option<LowerError> {
    if what == COLOR {
        return (!is_color(value)).then(|| LowerError {
            id: "contract-view-prop",
            message: format!("{COLOR} `{value}` is not one that every map draws. Write `AccentColor`, a color such as `#d42e12`, or a `light-dark()` of two."),
            span,
        });
    }
    if value
        .strip_prefix("https://")
        .is_some_and(|rest| !rest.is_empty())
    {
        return None;
    }
    let bundled = value.starts_with("assets/") && !super::is_outside(value);
    let text = bundled.then(|| std::fs::read_to_string(root.join(value)));
    let message = match text {
        Some(Ok(text)) => {
            let why = read(&text).err()?;
            format!("{SOURCE} `{value}`: {why}.")
        }
        _ => format!("{SOURCE} `{value}` is not a file of the app. Add a GeoJSON file under assets/ and write \"assets/<name>\", or write an https:// address."),
    };
    Some(LowerError {
        id: "lower-asset-path",
        message,
        span,
    })
}

fn is_color(text: &str) -> bool {
    let hex = |text: &str| {
        text.trim().strip_prefix('#').is_some_and(|digits| {
            matches!(digits.len(), 6 | 8) && digits.bytes().all(|b| b.is_ascii_hexdigit())
        })
    };
    let lower = text.to_ascii_lowercase();
    let pair = lower.strip_prefix("light-dark(");
    let pair = pair.and_then(|rest| rest.strip_suffix(')')?.split_once(','));
    let single = lower.starts_with('#') && hex(&lower) && lower == lower.trim();
    lower == "accentcolor" || single || pair.is_some_and(|(light, dark)| hex(light) && hex(dark))
}

/// The IDs of the points in a GeoJSON file. The web and Android read it by the same rules, which
/// `modules/packages/maps/tests/points.json` lists.
fn read(text: &str) -> Result<HashSet<String>, String> {
    let file: Value = serde_json::from_str(text).map_err(|_| "This is no JSON file")?;
    let features = file["features"].as_array();
    let features = features
        .filter(|_| file["type"] == "FeatureCollection")
        .ok_or("Use a GeoJSON FeatureCollection of points")?;
    let mut ids = HashSet::new();
    for (index, feature) in features.iter().enumerate() {
        let at = format!("Feature {}", index + 1);
        let geometry = &feature["geometry"];
        if feature["type"] != "Feature" || geometry["type"] != "Point" {
            return Err(format!("{at} is no point"));
        }
        let within = |axis: usize, limit| {
            let degrees = geometry["coordinates"][axis].as_f64();
            degrees.is_some_and(|degrees| degrees.abs() <= limit)
        };
        if !within(0, 180.) || !within(1, 90.) {
            return Err(format!(
                "{at} needs coordinates in degrees, the longitude first"
            ));
        }
        let id = match &feature["id"] {
            Value::String(id) if !id.trim().is_empty() => Some(id.clone()),
            Value::Number(id) => id
                .as_f64()
                .filter(|id| id.fract() == 0. && id.abs() < 9_007_199_254_740_992.)
                .map(|id| (id as i64).to_string()),
            _ => None,
        };
        if !id.is_some_and(|id| ids.insert(id)) {
            return Err(format!(
                "{at} needs an id of its own beside its geometry, a text or a whole number"
            ));
        }
    }
    Ok(ids)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_file_has_points_with_ids_and_nothing_else() {
        let table = include_str!("../../../../modules/packages/maps/tests/points.json");
        let table: Vec<Value> = serde_json::from_str(table).unwrap();
        for case in table {
            let read = read(case["text"].as_str().unwrap());
            match case["says"].as_str() {
                Some(says) => assert!(read.unwrap_err().contains(says), "{}", case["name"]),
                None => {
                    let ids = case["ids"].as_array().unwrap().iter();
                    let ids = ids.map(|id| id.as_str().unwrap().to_owned());
                    assert_eq!(read, Ok(ids.collect()), "{}", case["name"]);
                }
            }
        }
    }

    #[test]
    fn a_color_is_one_that_both_maps_read() {
        for good in [
            "AccentColor",
            "#d42e12",
            "#D42E1280",
            "light-dark(#d42e12, #ff9b90)",
        ] {
            assert!(is_color(good), "{good}");
        }
        for bad in [
            "red",
            "#fff",
            " #d42e12",
            "light-dark(#d42e12)",
            "light-dark(red, #ff9b90)",
        ] {
            assert!(!is_color(bad), "{bad}");
        }
    }
}
