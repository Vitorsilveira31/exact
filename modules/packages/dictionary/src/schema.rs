//! The system dictionary on Apple hosts (LLP 1172.008.000 §3.7).
use super::*;

pub const PACKAGE_ID: &str = "@exact/dictionary";
pub const PROVIDER: &str = "local/@exact/dictionary";
pub const CORE: &str = "core";
pub const LOOK_UP: &str = "lookUp";
pub const CALLS: &[&str] = &["hasDefinition", LOOK_UP];

pub fn schema() -> ModuleSchema {
    let (interface, _) =
        parse::read(include_str!("../module.contract"), PACKAGE_ID).expect("dictionary interface");
    let mut schema = interface.schema;
    schema.doc = "Check for a definition and show it in the system dictionary.".into();
    apple_only(
        &mut schema,
        (
            "UIReferenceLibraryViewController, Dictionary Services",
            None,
        ),
        "Use @exact/dictionary on iOS or macOS. On this host, link to a dictionary page.",
    );
    let core = &mut schema.slices[0];
    core.link_unit = "exact_pkg_dictionary".into();
    core.contributions = [Target::Ios, Target::Macos]
        .map(|target| BundleContribution::AdapterSources {
            target,
            paths: vec!["swift/Dictionary.swift".into()],
        })
        .into();
    schema
}
