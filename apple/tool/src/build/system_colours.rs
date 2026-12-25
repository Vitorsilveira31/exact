//! The UIKit colours that a product names. Each user links the ones that it names and no others.
use exact_kernel_style::style::roles;
use std::collections::BTreeSet;

/// Every role that UIKit has a colour for, as records name them.
pub(super) fn all() -> BTreeSet<u8> {
    (1..=u8::MAX)
        .filter(|&role| property(role).is_some())
        .collect()
}

/// `UIColor`'s class property for one plus a role of the schema. UIKit has none for a role that
/// follows the tint.
fn property(role: u8) -> Option<&'static str> {
    roles::role_of(role.checked_sub(1)?)?
        .ios
        .strip_suffix("Color")
        .filter(|name| !name.starts_with('@'))
}

/// The Swift function that reads the role of a record.
pub(super) fn swift(roles: &BTreeSet<u8>) -> String {
    let mut out = String::from(
        "import UIKit\n\nfunc systemColour(_ role: UInt32) -> UIColor? {\n  switch role {\n",
    );
    for (role, name) in roles
        .iter()
        .filter_map(|&role| Some((role, property(role)?)))
    {
        out.push_str(&format!("  case {role}: return .{name}\n"));
    }
    out + "  default: return nil\n  }\n}\n"
}

#[cfg(test)]
#[path = "system_colours_tests.rs"]
mod tests;
