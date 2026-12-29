use super::*;

#[cfg(target_os = "macos")]
#[test]
fn login_item_compiles_with_the_mac_bindings() {
    let app = root().join("modules/packages/login-item/tests");
    let pkg = packages_for(&app, "macos");
    assert!(pkg.has_module("ExactLoginItem"));
    assert!(!pkg.can_reuse_host());
    let out = tempfile::tempdir().unwrap();
    build("macos", &pkg, out.path());
    let hooks = fs::read_to_string(out.path().join("AppModules.swift")).unwrap();
    assert!(hooks.contains("recordLoginItemLaunch("));
}
