use super::*;

pub const PACKAGE_ID: &str = "@exact/login-item";

pub fn schema() -> ModuleSchema {
    let (interface, _) =
        parse::read(include_str!("../module.contract"), PACKAGE_ID).expect("login item interface");
    let mut schema = interface.schema;
    schema.doc = "Read and change whether macOS opens the app at login.".into();
    native_targets(
        &mut schema,
        |target| (target == Target::Macos).then_some(("SMAppService.mainApp", Some("13.0"))),
        "Use @exact/login-item on macOS 13 or later. Omit the login setting on this host.",
    );
    let core = &mut schema.slices[0];
    core.link_unit = "exact_pkg_login_item".into();
    core.contributions = vec![BundleContribution::AdapterSources {
        target: Target::Macos,
        paths: vec!["swift/LoginItem.swift".into()],
    }];
    schema
}
