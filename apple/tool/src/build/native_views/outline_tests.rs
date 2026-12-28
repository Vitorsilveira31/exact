use super::*;

const APP_DIR: &str = "apps/apple-list/outline";

#[test]
#[ignore = "runs a UIKit list on a simulator"]
fn folder_outline_ios() -> crate::Result<()> {
    let out = tempfile::tempdir()?;
    let selected = packages_for(&root().join(APP_DIR), "ios");
    let probe = build_view_for(
        out.path(),
        &selected,
        Some("FolderOutline.swift"),
        Some("arm64-apple-ios16.0-simulator"),
    );
    let mut device = crate::simulator::Simulator::named("b-outline")?;
    let result = device.run_probe(Path::new(probe.get_program()))?;
    device.delete()?;
    assert!(
        result.status.success() && result.stdout.starts_with(b"passed"),
        "{result:?}"
    );
    Ok(())
}

#[test]
fn folder_outline_mac() -> crate::Result<()> {
    let out = tempfile::tempdir()?;
    let selected = packages_for(&root().join(APP_DIR), "macos");
    let mut probe = build_view(out.path(), &selected, Some("MacFolderOutline.swift"));
    assert!(probe.status()?.success());
    Ok(())
}

#[test]
fn folder_outline_is_local_to_its_consumer() -> crate::Result<()> {
    let dir = tempfile::tempdir()?;
    let app = dir.path();
    crate::build::resident::copy(&root().join(APP_DIR), app)?;
    for target in Target::ALL {
        if !matches!(target, Target::Ios | Target::Macos) {
            let why = local::load(app, "local/outline", target).unwrap_err();
            assert!(
                why.contains(&format!("modules/outline/{}/", target.as_str())),
                "{why}"
            );
        }
    }
    for used in [true, false] {
        if !used {
            fs::write(
                app.join("app.contract"),
                "component App:\n  view:\n    text \"Study\"\n",
            )?;
            fs::write(
                app.join("app.json"),
                r#"{"app":{"id":"com.exact.folders","name":"Folders"}}"#,
            )?;
        }
        for host in ["ios", "macos"] {
            let selected = packages_for(app, host);
            assert_eq!(selected.selected(), used);
            let mut registry = String::new();
            selected.emit_registration(&mut registry, Composition::Embedded);
            if used {
                assert!(registry.contains("folder-outline"), "{registry}");
            } else {
                assert!(registry.is_empty(), "{registry}");
            }
        }
    }
    Ok(())
}
