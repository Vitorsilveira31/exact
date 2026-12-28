//! The UIKit colours that a product names. Each user links the ones that it names and no others.
use exact_kernel_style::style::roles;
use std::collections::{BTreeMap, BTreeSet};

pub(super) fn vectors(plan: &exact_plan::Plan) -> BTreeSet<u8> {
    let mut colours = exact_vector::uikit_system_colors(plan);
    colours.extend(exact_core_link::system_vector_paints(plan));
    colours
}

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

/// The Swift function from the pair of a background to the system colour that it stands for. Two
/// roles share a pair, tertiary label and placeholder, and UIKit gives both the same values.
pub(super) fn backgrounds(roles: &BTreeSet<u8>) -> String {
    let rows = roles
        .iter()
        .filter_map(|&role| Some((roles::role_of(role - 1)?, property(role)?)));
    let pairs: BTreeMap<_, _> = rows
        .map(|(row, name)| ((row.light, row.dark), name))
        .collect();
    let mut out = String::from(
        "func systemBackground(_ light: UInt32, _ dark: UInt32) -> UIColor? {\n  switch (light, dark) {\n",
    );
    for ((light, dark), name) in pairs {
        out.push_str(&format!(
            "  case (0x{light:08x}, 0x{dark:08x}): return .{name}\n"
        ));
    }
    out + "  default: return nil\n  }\n}\n"
}

#[cfg(test)]
#[path = "system_colours_tests.rs"]
mod tests;
