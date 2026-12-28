use super::{dynamic_images, STATUS_COLUMNS};
use exact_core_plan::{native_tables::NativeTables, Links, StyleColumn};

/// [`dynamic_images`] for a desktop host that also reports each image's failure and
/// whose scroller reads scroll margins and padding. It shows status items outside its windows.
pub const fn dynamic_desktop(column: StyleColumn) -> Links {
    const WINDOW: NativeTables = NativeTables::DYNAMIC
        .with_scroll_spacing()
        .with_text_export()
        .with_web_links()
        .with_kept_window()
        .with_full_screen()
        .with_pointer_events();
    #[cfg(not(feature = "frame-moves"))]
    const NATIVE: &NativeTables = &WINDOW;
    #[cfg(feature = "frame-moves")]
    const NATIVE: &NativeTables = &WINDOW.with_frame_moves();
    let links = dynamic_images(column);
    Links {
        columns: Some(STATUS_COLUMNS),
        native: Some(NATIVE),
        property_mask: links.property_mask | exact_core_plan::IMAGE_ERRORS,
        ..links
    }
}
