//! Messages for the screen reader.
use gtk4::{glib, prelude::*};

/// Ask the screen reader to say `message`. A window that no screen reader can reach says nothing.
pub(super) fn announce(
    from: &impl IsA<gtk4::Accessible>,
    message: &str,
    priority: gtk4::AccessibleAnnouncementPriority,
) {
    #[cfg(test)]
    eprintln!("Announced: {message}");
    use glib::translate::{from_glib_full, ToGlibPtr};
    // `at_context` does not allow for the null that GTK returns with `GTK_A11Y=none`.
    let context: Option<gtk4::ATContext> = unsafe {
        let from = from.as_ref().to_glib_none();
        from_glib_full(gtk4::ffi::gtk_accessible_get_at_context(from.0))
    };
    // Without an accessibility bus GTK uses its test context, whose class has no `announce`.
    // GTK calls the missing function (4.14 to 4.20).
    if context.is_some_and(|context| context.type_().name() != "GtkTestATContext") {
        from.announce(message, priority);
    }
}
