//! The icon that a person chooses for the app (LLP 1163).
use super::*;

pub const PACKAGE_ID: &str = "@exact/app-icon";
pub const CORE: &str = "core";
pub const READ: &str = "appIcon";
pub const SET: &str = "setAppIcon";
pub const CALLS: &[&str] = &[READ, SET];
pub const KOTLIN_PACKAGE: &str = "exact.modules.exact_app_icon";
pub const ANDROID_SOURCE: &str = include_str!("../android/AppIcon.kt");
pub const ANDROID_LAUNCHER: &str = include_str!("../android/LauncherIcons.kt");

pub fn schema() -> ModuleSchema {
    let (interface, _) =
        parse::read(include_str!("../module.contract"), PACKAGE_ID).expect("app icon interface");
    let mut schema = interface.schema;
    schema.kind = ModuleKind::FirstParty;
    schema.version = env!("CARGO_PKG_VERSION").into();
    schema.doc = "Read and change the app's icon.".into();
    let provider = &mut schema.providers[0];
    provider.default_for_targets = vec![Target::Ios, Target::Android];
    provider.targets = Target::ALL
        .into_iter()
        .map(|target| {
            let binding = match target {
                Target::Android => Some("PackageManager.setComponentEnabledSetting"),
                Target::Ios => Some("UIApplication.setAlternateIconName"),
                _ => None,
            };
            TargetSupport {
                target,
                supported: binding.is_some(),
                min_os: None,
                binding: binding.map(Into::into),
                refusal_reason: binding.is_none().then(|| {
                    "Use @exact/app-icon on iOS or Android. On this host, the app keeps its own icon.".into()
                }),
                predicates: vec![],
                receipt_class: ReceiptClass::Attended,
            }
        })
        .collect();
    let core = &mut schema.slices[0];
    core.link_unit = "exact_pkg_app_icon".into();
    core.contributions = vec![
        BundleContribution::AdapterSources {
            target: Target::Android,
            paths: vec!["android/AppIcon.kt".into()],
        },
        BundleContribution::AdapterSources {
            target: Target::Ios,
            paths: vec!["swift/AppIcon.swift".into()],
        },
    ];
    schema
}
