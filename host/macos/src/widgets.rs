//! An app's SwiftUI WidgetBundle (LLP 1126.000 D11).
use super::*;
use crate::plist::string_entry;
use std::process::Command;

pub(super) fn embed(
    files: &local::WidgetFiles,
    contents: &Path,
    config: &MacosAppConfig,
    groups: &[&str],
    driver: &[String],
    (work, stage): (&Path, &Path),
    options: &MacosBuildOptions,
) -> Result<(), String> {
    let bundle = contents.join("PlugIns/ExactWidgets.appex");
    let root = bundle.join("Contents");
    let resources = root.join("Resources");
    let bin = root.join("MacOS");
    for dir in [&resources, &bin] {
        fs::create_dir_all(dir).map_err(|e| e.to_string())?;
    }
    let id = format!("{}.widgets", config.bundle_id);
    let mut info =
        String::from(r#"<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict>"#);
    for (key, value) in [
        ("CFBundleIdentifier", id.as_str()),
        ("CFBundleExecutable", "ExactWidgets"),
        ("CFBundlePackageType", "XPC!"),
        ("CFBundleName", &config.name),
        ("CFBundleVersion", &config.build_number),
        ("CFBundleShortVersionString", &config.version),
        ("LSMinimumSystemVersion", &config.minimum_os),
    ] {
        string_entry(&mut info, key, value);
    }
    info.push_str("<key>NSExtension</key><dict><key>NSExtensionPointIdentifier</key><string>com.apple.widgetkit-extension</string></dict></dict></plist>");
    fs::write(root.join("Info.plist"), info).map_err(|e| e.to_string())?;
    files
        .copy_resources(&resources)
        .map_err(|e| e.to_string())?;
    if !files.catalogs.is_empty() {
        package::checked(
            Command::new("/usr/bin/xcrun")
                .args([
                    "actool",
                    "--platform",
                    "macosx",
                    "--target-device",
                    "mac",
                    "--minimum-deployment-target",
                    &config.minimum_os,
                    "--compile",
                ])
                .arg(&resources)
                .args(&files.catalogs),
            "compile Mac widget assets",
        )?;
    }
    let mut args = driver.to_vec();
    args.extend(strings(&[
        "-O",
        "-parse-as-library",
        "-application-extension",
        "-module-name",
        "ExactWidgets",
    ]));
    if options.release {
        args.push("-g".into());
    }
    args.extend(path_args(files.swift.clone()));
    args.extend(["-o".into(), bin.join("ExactWidgets").display().to_string()]);
    run_swift(&args, work).map_err(|e| e.to_string())?;

    if options.release {
        let symbols = stage.join("symbols");
        fs::create_dir_all(&symbols).map_err(|e| e.to_string())?;
        symbols::extract(
            &bin.join("ExactWidgets"),
            &symbols.join("ExactWidgets.dSYM"),
        )?;
    }
    let mut grants = local::Packages::default();
    grants.entitlements.insert("com.apple.security.app-sandbox");
    let plist = crate::plist::module_entitlements(&grants, &id, !options.release, groups);
    if options.unsigned {
        let path = resources.join("ExactWidgets.entitlements");
        fs::write(path, plist).map_err(|e| e.to_string())?;
    } else {
        let path = work.join("ExactWidgets.entitlements");
        fs::write(&path, plist).map_err(|e| e.to_string())?;
        package::sign_app(
            &bundle,
            &id,
            None,
            package::identity(options.signing_identity.as_deref()),
            Some(&path),
        )?;
    }
    Ok(())
}
