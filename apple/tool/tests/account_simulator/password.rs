use super::*;

#[test]
#[ignore = "drives the password alert over a modal route on the iOS Simulator"]
fn password_sheet_submits_cancels_and_detaches_during_presentation() {
    let dir = tempfile::tempdir().unwrap();
    let bundle = dir.path().join("Probe.app");
    std::fs::create_dir(&bundle).unwrap();
    let id = "dev.exact.passwordprobe";
    std::fs::write(
        bundle.join("Info.plist"),
        format!(
            r#"<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>{id}</string>
<key>CFBundleExecutable</key><string>Probe</string>
<key>CFBundleName</key><string>Probe</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>UILaunchScreen</key><dict/>
</dict></plist>"#
        ),
    )
    .unwrap();
    let links = dir.path().join("Links.swift");
    std::fs::write(
        &links,
        concat!(
            "import UIKit\n",
            include_str!("../../../auth/swift/Hooks.swift"),
            include_str!("../../../account-origin/swift/Password.swift"),
            include_str!("../../../account-origin/swift/PasswordIOS.swift")
        ),
    )
    .unwrap();
    let built = Command::new("xcrun")
        .args([
            "--sdk",
            "iphonesimulator",
            "swiftc",
            "-target",
            "arm64-apple-ios17.0-simulator",
        ])
        .arg(root().join("apple/auth/swift/AuthHost.swift"))
        .arg(links)
        .arg(root().join("apple/tool/tests/account_simulator/Password.swift"))
        .arg("-o")
        .arg(bundle.join("Probe"))
        .output()
        .unwrap();
    assert!(built.status.success(), "{}", text(&built));
    let device = simulator::Simulator::fresh_named("g-auth-password-rest").unwrap();
    simulator::simctl(&["install", &device.id, bundle.to_str().unwrap()]).unwrap();
    Driver::build_in(dir.path().to_owned()).drive(
        &device,
        id,
        &[
            "launch",
            "tap Open",
            "tap Sign in",
            "tap Submitted",
            "tap Cancel",
            "tap Cancelled",
            "wait Detached",
            "gone Sign in to login.example:8443",
        ],
    );
}
