//! What a plan reads of the window: its insets, the keyboard, the fold and the preferences.
use super::inset_readers::{reads_local_safe_area, reads_window_safe_area};
use super::{has_prop, listens, native_chain, native_property, reads_resource, style_reads};
use exact_plan::{EventKind, Plan};
use exact_schema::PropId;

/// `scrollMetrics` leaves out what a bar covers, which only the scroll view knows.
pub fn geometry_scroll(plan: &Plan) -> bool {
    exact_core_plan::geometry_scroll(plan) || exact_core_plan::uses_scroll_metrics(plan)
}

pub fn viewport(plan: &Plan) -> bool {
    native_property(plan, &[PropId::ViewportFit])
        || reads_resource(plan, "exactGeometry", &["observations"])
        || reads_viewport(
            plan,
            &[
                "safeAreaTop",
                "safeAreaRight",
                "safeAreaBottom",
                "safeAreaLeft",
            ],
        )
}

// A local region adds one leading dash to the document name.
pub(crate) fn reads_layout_region(text: &str) -> bool {
    exact_kernel_style::style::env::Region::ALL
        .iter()
        .any(|region| text.contains(region.prefix()))
}

/// Select the two optional document measurements independently.
pub fn appkit_window_insets(plan: &Plan) -> (bool, bool) {
    use exact_kernel_style::style::env::{SCREEN_PREFIX, WINDOW_PREFIX};
    let reads = |prefix: &str| style_reads(plan, |_, _, text| text.contains(prefix));
    if native_chain(plan) {
        return (true, true);
    }
    (reads(WINDOW_PREFIX), reads(SCREEN_PREFIX))
}

/// A window can receive additional insets even with its normal title bar.
pub fn appkit_viewport(plan: &Plan) -> bool {
    viewport(plan)
        || style_reads(plan, |_, _, text| {
            reads_local_safe_area(text) || reads_window_safe_area(text) || reads_layout_region(text)
        })
}

pub fn keyboard_geometry(plan: &Plan) -> bool {
    listens(plan, EventKind::Keyboardgeometrychange)
}

/// Whether a scroller can move the docked keyboard with the finger (`keyboardDismissMode`).
pub(crate) fn keyboard_drag(plan: &Plan) -> bool {
    let mode = PropId::KeyboardDismissMode;
    plan.nodes.iter().any(|node| {
        has_prop(plan, &node, mode)
            && !matches!(
                exact_core_plan::literal_text(plan, &node, mode),
                Some("none" | "on-drag" | "on-drag-with-accessory")
            )
    })
}

fn reads_viewport(plan: &Plan, names: &[&str]) -> bool {
    reads_resource(plan, "exactViewport", names)
}

pub fn color_differentiation(plan: &Plan) -> bool {
    reads_viewport(plan, &["differentiateWithoutColor"])
}

pub fn show_borders(plan: &Plan) -> bool {
    reads_viewport(plan, &["showBorders"])
}

pub(crate) fn resource_usage(plan: &Plan) -> bool {
    reads_viewport(plan, &["prefersReducedResourceUsage"])
}

/// Preferences need reports on trait changes even at a fixed window size.
pub fn viewport_preferences(plan: &Plan) -> bool {
    reads_viewport(
        plan,
        &[
            "screenReader",
            "prefersReducedMotion",
            "prefersReducedResourceUsage",
            "prefersReducedTransparency",
            "prefersContrast",
            "differentiateWithoutColor",
            "showBorders",
            "prefersColorScheme",
        ],
    )
}

/// Opt-in foldable posture & layout-region sampling selection (LLP 1245.000 S1, P9).
pub fn fold_env(plan: &Plan) -> bool {
    if !plan.route_splits.is_empty() || keyboard_geometry(plan) || viewport_preferences(plan) {
        return true;
    }
    if reads_viewport(
        plan,
        &[
            "devicePosture",
            "horizontalViewportSegments",
            "verticalViewportSegments",
            "segments",
            "keyboardHeight",
        ],
    ) {
        return true;
    }
    style_reads(plan, |_, _, text| {
        text.contains("viewport-segment-") || reads_layout_region(text)
    })
}
