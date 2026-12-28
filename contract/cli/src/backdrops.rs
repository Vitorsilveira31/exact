//! What each host does with a dialog's `::backdrop` block.
use contract_lower::Backdrop;
use contract_syntax::Span;
use exact_plan::Plan;
use std::collections::BTreeSet;

pub(super) fn refusals(
    target: &str,
    plan: &Plan,
    rows: &BTreeSet<Backdrop>,
) -> Vec<(Span, String)> {
    if target == "web" {
        return Vec::new();
    }
    if !matches!(target, "ios" | "macos" | "android" | "linux" | "windows") {
        let refusal = |row: &Backdrop| {
            let message = format!("`{target}` cannot paint a dialog's `::backdrop` yet. Without the part, the dialog opens over the host's own dimming. Omit the part or target web, iOS, macOS, Android, Linux or Windows.");
            (row.span, message)
        };
        return rows.first().map(refusal).into_iter().collect();
    }
    let unread = rows.iter().filter_map(|row| {
        let (span, color) = row.color.as_ref()?;
        let read = exact_core_plan::backdrops::backdrop_color(plan, color);
        let message = format!("`{target}` cannot read `{color}` as the `background-color` of a `::backdrop`. Write a hex, `rgb()` or `hsl()` colour, a `light-dark()` pair of them, or a token with such a value.");
        read.is_none().then_some((*span, message))
    });
    unread.collect()
}

/// The blocks of a saved plan, which has no places.
pub(super) fn saved(plan: &Plan) -> BTreeSet<Backdrop> {
    let row = |node| {
        let color = exact_core_plan::backdrops::declared(plan, &node)?;
        Some(Backdrop {
            span: Span::default(),
            color: color.map(|text| (Span::default(), text)),
            blur: None,
            alert: false,
            popover: false,
            painted_panel: false,
        })
    };
    plan.nodes.iter().filter_map(row).collect()
}

/// What `target` leaves out of each block that it accepts.
pub(super) fn notes(target: &str, rows: &BTreeSet<Backdrop>) -> BTreeSet<(Span, &'static str)> {
    let note = |row: &Backdrop| {
        Some(match target {
            "macos" => (row.span, "On macOS, sheets, alerts and popovers keep the system's dimming. Exact draws this `::backdrop` in the panel preview."),
            "ios" if row.alert || row.popover || !row.painted_panel => (row.span, "On iOS, alerts, action sheets, page sheets and popovers keep the system's dimming. To draw this `::backdrop`, give the dialog a visible background colour and omit sheet detents and the grabber."),
            "android" if row.alert => (row.span, "Android shows this alert over the system's own dimming and does not draw its `::backdrop`."),
            "linux" if row.popover && row.blur.is_some() => (row.span, "Linux draws the colour of a `::backdrop` only when `showModal` opens the dialog. It does not dim a popover and does not blur the page."),
            "android" | "linux" if row.popover => (row.span, "Android and Linux do not dim the page behind a popover. They draw the `::backdrop` only when `showModal` opens the dialog."),
            "linux" => (row.blur?, "Linux draws the colour of a `::backdrop` and does not blur the page."),
            "windows" => (row.blur?, "Windows draws the colour of a `::backdrop` and does not blur the page."),
            _ => return None,
        })
    };
    rows.iter().filter_map(note).collect()
}
