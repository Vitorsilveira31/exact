//! What the main bundle says of the running app.
use core_foundation::{base::TCFType, string::CFString};
use core_foundation_sys::bundle::{CFBundleGetIdentifier, CFBundleGetMainBundle};

pub fn bundle_identifier() -> Option<String> {
    // SAFETY: Both calls return borrowed references, retained only for the conversion.
    unsafe {
        let main = CFBundleGetMainBundle();
        if main.is_null() {
            return None;
        }
        let id = CFBundleGetIdentifier(main);
        (!id.is_null()).then(|| CFString::wrap_under_get_rule(id).to_string())
    }
}
