//! What `exact check` says of an app's widgets and Live Activities.
use exact_diag::{ids, Diagnostic};
use std::path::Path;

/// The build that has the app's widgets, for a host that has none.
pub(super) fn widgets_elsewhere(host: &str, manifest: &serde_json::Value) -> Option<Diagnostic> {
    manifest["widgets"]
        .get(0)
        .filter(|_| !matches!(host, "ios" | "android" | "preview"))?;
    let message = format!("`widgets` in app.json has no effect on {host}. An iPhone app and an Android app have them: run `exact build ios` or `exact build android`.");
    Some(Diagnostic::new(ids::CHECK_WARNING, message).actual("widgets"))
}

/// The refusals of the iPhone's widgets and Live Activities, or a warning for each that shows
/// nothing of the app.
pub(super) fn widgets(
    app_dir: &Path,
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    collection: bool,
) -> Result<Vec<Diagnostic>, Vec<contract::CompileError>> {
    let entries = contract::snapshot::compile_drawn(app_dir, manifest)?;
    let timelines = contract::snapshot::timelines(&entries, plan)?;
    contract::snapshot::row_lists(manifest, plan)?;
    let product = if collection {
        Some("a collection")
    } else {
        exact_apple_tool::selection::app_drawers_requested(plan, app_dir, false)
            .then_some("canvas drawers")
    };
    contract::placed_widgets(manifest, plan, product.map(|_| contract::PLACED_ON_IOS))?;
    let valued = |kind: &str| product.is_none() && timelines.iter().any(|t| t.kind == kind);
    let missing = entries.iter().filter(|(kind, _)| !valued(kind));
    Ok(missing
        .filter_map(|(kind, entry)| {
            if let contract::snapshot::Declaration::Activity(_) = entry.declaration {
                let message = format!("live activity {kind}: an iPhone app with a collection cannot start it yet.");
                let warning = Diagnostic::new(ids::CHECK_WARNING, message);
                return collection.then(|| warning.actual("live_activities"));
            }
            let reason = match product {
                Some(product) => format!("An app with {product} gives its widgets no values yet."),
                None => "An iPhone calls no function for it: name a `derive`, `state` or `resource` of the root component in `refresh`.".into(),
            };
            let message = format!("widget {kind}: on the Home Screen it shows only the app's name. {reason}");
            Some(Diagnostic::new(ids::CHECK_WARNING, message).actual("widgets"))
        })
        .collect())
}

/// Why the APK leaves out the app's widgets, for the same reasons as `android/hybrid/widgets.sh`.
pub(super) fn no_android_widgets(app_dir: &Path, installed: bool) -> Option<&'static str> {
    if installed {
        return Some(
            "the installed toolchain has no widget library. Build it from a source checkout",
        );
    }
    // An app has one of these files, which can be for its iOS build.
    let updates = std::fs::read_to_string(app_dir.join("delivery.json")).ok()?;
    let updates: serde_json::Value = serde_json::from_str(&updates).unwrap_or_default();
    let target = updates["target"].as_str().unwrap_or("android-arm64");
    (target == "android-arm64").then_some(
        "a signed update cannot replace their plans yet. Without `delivery.json` the app has them",
    )
}

/// The refusals of the widgets that an Android app has, or a warning for each that shows nothing
/// of the app.
pub(super) fn android_widgets(
    app_dir: &Path,
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
) -> Result<Vec<Diagnostic>, Vec<contract::CompileError>> {
    let warning = |message: String| Diagnostic::new(ids::CHECK_WARNING, message).actual("widgets");
    // The compile below reports an entry that cannot be read.
    let declared = manifest.widgets().unwrap_or_default();
    let installed = std::env::var_os("EXACT_TOOLCHAIN_ROOT").is_some();
    let left_out = no_android_widgets(app_dir, installed);
    let offered = |widget: &contract::Widget| widget.on_home_screen();
    let needs = left_out.map(|reason| {
        format!("the widgets of the app, which `exact build android` leaves out: {reason}")
    });
    contract::placed_widgets(manifest, plan, needs.as_deref())?;
    contract::offers_widgets(plan, needs.as_deref())?;
    if let Some(reason) = left_out.filter(|_| declared.iter().any(offered)) {
        return Ok(vec![warning(format!(
            "`exact build android` leaves out the `widgets` of app.json: {reason}."
        ))]);
    }
    let entries = contract::snapshot::compile_android(app_dir, manifest)?;
    let timelines = contract::snapshot::timelines(&entries, plan)?;
    contract::snapshot::row_lists(manifest, plan)?;
    Ok(declared
        .iter()
        .filter_map(|widget| {
            let kind = &widget.kind;
            if !widget.on_home_screen() {
                return Some(warning(format!("widget {kind}: Android does not offer it, because all its families are for a lock screen. Add `systemSmall`, `systemMedium` or `systemLarge`.")));
            }
            (!timelines.iter().any(|t| t.kind == *kind)).then(|| warning(format!("widget {kind}: on the home screen it shows only the app's name. An Android app calls no function for it: name a `derive`, `state` or `resource` of the root component in `refresh`.")))
        })
        .collect())
}

/// The refusals of the live activities that an Android app shows as notifications.
pub(super) fn android_activities(
    app_dir: &Path,
    manifest: &contract::Manifest,
) -> Vec<contract::CompileError> {
    let shown = contract::snapshot::live_updates(app_dir, manifest);
    shown.err().unwrap_or_default()
}
