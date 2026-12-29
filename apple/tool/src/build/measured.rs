//! The entries through which a host reports what it measured of its window, its pages and its
//! mounted views, and reads what the engine made of it. Every kind of session has them under a
//! prefix of its own, with the arguments below.

/// Which hosts call an entry of a captured session, and which of its archives answers.
#[derive(Clone, Copy, Debug, PartialEq)]
pub(super) enum Measured {
    /// A page's own size, in a host with routes or a dialog that owns its content.
    Page,
    /// The same with the keyboard, in a host with routes.
    PageKeyboard,
    /// The same with the regions and the bars around it.
    PageBars,
    /// The window's size and what covers it.
    Window,
    /// A mounted view, or a question about the last layout.
    View,
}

use Measured::*;

/// The entries by kind, name, result and arguments.
pub(super) const ENTRIES: [(Measured, &str, &str, &str); 25] = [
    (Page, "update_owner", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *"),
    (PageKeyboard, "update_owner_with_keyboard", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, float"),
    (Page, "update_controller", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *"),
    (PageBars, "update_controller_native", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *, const ExactLayoutRegions *, const ExactNativeBand *, size_t, const ExactReservedRegions *"),
    (PageBars, "update_controller_chain", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *, const ExactLayoutRegions *, const ExactNativeBand *, size_t"),
    (PageBars, "update_controller_regions", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *, const ExactLayoutRegions *"),
    (Window, "resize_with_insets", "int32_t", "void *, float, float, float, ExactSafeAreaInsets"),
    (Window, "resize_with_sample", "int32_t", "void *, const ExactViewportSample *"),
    (Window, "display_corner", "int32_t", "void *, float"),
    (Window, "keyboard_settled", "int32_t", "void *, float"),
    (Window, "resize_placed", "int32_t", "void *, const ExactViewportSample *, float"),
    (Window, "resize_native", "int32_t", "void *, const ExactViewportSample *, float, const ExactNativeBand *, size_t, const ExactReservedRegions *"),
    (Window, "resize_placed_chain", "int32_t", "void *, const ExactViewportSample *, float, const ExactNativeBand *, size_t"),
    (View, "update_view_geometry", "int32_t", "void *, uint64_t, ExactContentOwnerId, const ExactLayoutRegions *, const ExactSafeAreaInsets *, const ExactSafeAreaInsets *, uint16_t"),
    (View, "update_scroll_geometry", "int32_t", "void *, uint64_t, ExactContentOwnerId, const ExactScrollMeasurement *"),
    (View, "next_view_geometry", "uint16_t", "void *, size_t *, ExactContentOwnerId *"),
    (View, "next_scroll_sample", "int32_t", "void *, size_t *, ExactContentOwnerId *, uint8_t *, ExactScrollMeasurement *"),
    (View, "column_rects", "size_t", "void *, ExactColumnRect *, size_t"),
    (View, "scroll_terms", "bool", "void *, uint64_t, uint32_t, ExactScrollTerms *"),
    (View, "scroll_padding", "bool", "void *, uint64_t, uint32_t, ExactSafeAreaInsets *"),
    (View, "scroll_clearance", "bool", "void *, uint64_t, uint32_t, ExactScrollClearance *"),
    (View, "navigation_clearance", "bool", "void *, uint64_t, uint32_t, ExactNavigationClearance *"),
    (View, "reads_native_hierarchy", "bool", "void *, bool"),
    (View, "viewport_cover", "bool", "void *"),
    (View, "viewport_layout_pass", "uint64_t", "void *"),
];

/// Bind the entries that `selected` answers with their prefix.
pub(super) fn bind<'a>(
    header: &mut String,
    swift: &mut String,
    selected: impl Fn(Measured, &str) -> Option<&'a str>,
) {
    for (kind, name, result, arguments) in ENTRIES {
        if let Some(prefix) = selected(kind, name) {
            *header += &format!("{result} {prefix}{name}({arguments});\n");
            *swift += &format!("let exact_session_{name} = {prefix}{name}\n");
        }
    }
}

pub fn bind_view_geometry(prefix: &str, header: &mut String, swift: &mut String) {
    bind(header, swift, |_, name| {
        ["next_view_geometry", "update_view_geometry"]
            .contains(&name)
            .then_some(prefix)
    });
}

/// Bind those of the view of an AppKit app with a collection, which reports its scroll views.
pub fn bind_scroll(prefix: &str, header: &mut String, swift: &mut String) {
    bind(header, swift, |_, name| {
        ["next_scroll_sample", "update_scroll_geometry"]
            .contains(&name)
            .then_some(prefix)
    });
}

#[test]
fn measured_entries_match_the_session_header() {
    // Session.h names a few parameters that the prefixed declarations leave unnamed.
    let header = include_str!("../../../include/Session.h")
        .replace("*cursor", "*")
        .replace("*fields", "*")
        .replace("*prior", "*")
        .replace("bool routed", "bool");
    let mut declarations = String::new();
    bind(&mut declarations, &mut String::new(), |_, _| {
        Some("exact_session_")
    });
    let missing: Vec<_> = declarations
        .lines()
        .filter(|line| !header.contains(line))
        .collect();
    assert!(
        missing.is_empty(),
        "mismatched session declarations: {missing:#?}"
    );
}
