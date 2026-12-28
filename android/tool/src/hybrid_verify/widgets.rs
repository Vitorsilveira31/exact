//! What a home screen widget adds to a hybrid APK, and that no other APK has any of it
//! (LLP 1126.000 D16).

use super::{check_host_library, verify, HashMap, HashSet, HybridTools, Result};
use crate::widgets::{class, CLASS, CONFIGURE};
use std::collections::BTreeSet;

pub(crate) const LIB: &str = "lib/arm64-v8a/libexact_widget.so";
pub(crate) const PLANS: &str = "assets/widgets/";
pub(crate) const NATIVE: &str = "exact.android.WidgetNative";
const RECEIVER: &str = "          E: receiver ";
const ACTIVITY: &str = "          E: activity ";

/// The plans of the widgets.
pub(crate) fn plans(entries: &HashMap<&str, &[u8]>) -> Result<Vec<exact_plan::Plan>> {
    (entries.iter())
        .filter(|(name, _)| name.starts_with(PLANS))
        .map(|(name, plan)| {
            exact_plan::Plan::decode(plan).map_err(|e| format!("{name} decode failed: {e}"))
        })
        .collect()
}

/// Checks the receivers of the widgets and the screen of their choices, and gives the rest of the
/// manifest's `tree`.
pub(crate) fn check(
    tree: &str,
    entries: &HashMap<&str, &[u8]>,
    dex: &HashSet<String>,
    manifest: Option<&contract::Manifest>,
    tools: &dyn HybridTools,
) -> Result<String> {
    let mut rest = String::new();
    let mut receivers = BTreeSet::new();
    let mut screens = 0;
    let mut lines = tree.split_inclusive('\n').peekable();
    while let Some(line) = lines.next() {
        let mut block = line.to_owned();
        let mut element = [RECEIVER, ACTIVITY].into_iter();
        let element = element.find(|element| line.starts_with(element));
        if element.is_some() {
            while let Some(row) = lines.next_if(|row| row.starts_with("           ")) {
                block.push_str(row);
            }
        }
        let attribute = |key| verify::attribute(&block, element.unwrap_or(RECEIVER), key);
        let name = attribute("name(0x01010003)");
        let name = name.and_then(|all| verify::quoted(all.first()?));
        if name == Some(CONFIGURE) {
            screens += 1;
            continue;
        }
        let Some(name) = name.filter(|name| name.starts_with(CLASS)) else {
            rest.push_str(&block);
            continue;
        };
        // Android delivers its own broadcasts to a receiver that other apps cannot reach.
        reject_if!(attribute("exported(0x01010010)") != Some(vec!["false"]) =>
            "widget {name} must not be exported. Rebuild the APK.");
        reject_if!(!receivers.insert(name.to_owned()) =>
            "widget {name} has two receivers. Rebuild the APK.");
    }
    let named = |found: Vec<String>| found.into_iter().collect::<BTreeSet<_>>();
    let plans = entries
        .keys()
        .filter_map(|name| name.strip_prefix(PLANS)?.strip_suffix(".plan"));
    let plans = named(plans.map(|slug| format!("{CLASS}{slug}")).collect());
    let classes = named(
        dex.iter()
            .filter(|name| name.starts_with(CLASS))
            .cloned()
            .collect(),
    );
    reject_if!(plans != receivers || classes != receivers =>
        "the widgets of the APK disagree: receivers {receivers:?}, plans {plans:?}, classes {classes:?}. Rebuild the APK.");
    reject_if!(screens != usize::from(dex.contains(CONFIGURE)) =>
        "the APK declares {CONFIGURE} {screens} times, which disagrees with its classes. Rebuild the APK.");
    let library = entries.get(LIB);
    if receivers.is_empty() {
        reject_if!(library.is_some() || dex.contains(NATIVE) || screens > 0 =>
            "APK without a widget has {LIB}, {NATIVE} or {CONFIGURE} (violates P9)");
        return Ok(rest);
    }
    let library = library.ok_or_else(|| format!("widgets need {LIB}; rebuild the APK"))?;
    check_host_library(LIB, &[("WidgetNative", &["frame"])], library, tools)?;
    if let Some(manifest) = manifest {
        let widgets = manifest.widgets()?;
        let declared = widgets.iter().filter(|widget| widget.on_home_screen());
        let choices = declared
            .clone()
            .any(|widget| widget.configuration.is_some());
        let declared = named(declared.map(|widget| class(&widget.kind)).collect());
        reject_if!(choices != (screens > 0) =>
            "the `configuration` of a widget needs {CONFIGURE}, and an app without one leaves it out. Rebuild the APK.");
        reject_if!(declared != receivers =>
            "the APK has the widgets {receivers:?}, and app.json declares {declared:?}. Rebuild the APK.");
    }
    for name in &receivers {
        let file = format!("res/xml/exact_widget_{}.xml", &name[CLASS.len()..]);
        reject_if!(!entries.contains_key(&*file) => "widget {name} needs {file}; rebuild the APK");
    }
    Ok(rest)
}
