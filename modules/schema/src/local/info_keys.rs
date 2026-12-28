//! Literal `Info.plist` keys from app.json (LLP 1172.008.003 D2).
use super::*;
use exact_plan_analysis::device::DEVICES;

/// The keys in `host.ios.infoPlist` or `host.macos.infoPlist`. A key that a setting or
/// a grant of Exact decides is refused with its name.
pub fn info_keys(manifest: &Value, target: Target) -> Result<BTreeMap<String, Value>, String> {
    let host = match target {
        Target::Ios => "ios",
        Target::Macos => "macos",
        _ => return Ok(BTreeMap::new()),
    };
    if target == Target::Macos && manifest["host"][host].get("entitlements").is_some() {
        return Err("Remove host.macos.entitlements. Grant the capabilities required by the module in app.json grants.".into());
    }
    let field = format!("host.{host}.infoPlist");
    let keys = match &manifest["host"][host]["infoPlist"] {
        Value::Null => return Ok(BTreeMap::new()),
        Value::Object(keys) => keys,
        _ => return Err(format!("{field} must be an object of Info.plist keys")),
    };
    for (key, value) in keys {
        if let Some(setting) = owner(root(key), target) {
            return Err(format!("Remove {key} from {field}. {setting}"));
        }
        if key.is_empty() || !plain(key) || !representable(value) {
            return Err(format!(
                "{field}.{key}: use a string, boolean, number, array or object, \
                 without null or control characters"
            ));
        }
        if root(key) == LOCALIZATIONS && !is_language_list(value) {
            return Err(format!(
                "{field}.{key}: list BCP 47 language tags, as in [\"en\", \"pt-BR\"], \
                 the one the app falls back to first"
            ));
        }
        if root(key) == ICLOUD_FOLDERS {
            apple::ubiquitous_containers(manifest, host, value, None)?;
        }
    }
    Ok(keys.clone().into_iter().collect())
}

const ICLOUD_FOLDERS: &str = "NSUbiquitousContainers";

/// Refuse a container in `host.macos.infoPlist` that an unnamed grant does not give to
/// `bundle_id`. [`info_keys`] leaves this open, because `--bundle-id` can replace `app.id`.
pub fn check_mac_containers(manifest: &Value, bundle_id: &str) -> Result<(), String> {
    let keys = manifest["host"]["macos"]["infoPlist"].as_object();
    for (_, value) in (keys.into_iter().flatten()).filter(|(key, _)| root(key) == ICLOUD_FOLDERS) {
        apple::ubiquitous_containers(manifest, "macos", value, Some(bundle_id))?;
    }
    Ok(())
}

/// The app's languages. A build derives them from the string tables or `lang`, and this list
/// replaces them.
pub const LOCALIZATIONS: &str = "CFBundleLocalizations";

fn is_language_list(value: &Value) -> bool {
    let tag = |v: &Value| v.as_str().is_some_and(exact_plan::strings::is_language_tag);
    value
        .as_array()
        .is_some_and(|tags| !tags.is_empty() && tags.iter().all(tag))
}

/// The key without its variant. In place of `key`, the system reads
/// `key-<platform>~<device>`, where either part can be missing.
fn root(key: &str) -> &str {
    let name = key.split('~').next().unwrap_or(key);
    ["-iphoneos", "-macos", "-macosx"]
        .iter()
        .find_map(|platform| name.strip_suffix(platform))
        .unwrap_or(name)
}

/// The characters that XML 1.0 admits (section 2.2).
fn plain(text: &str) -> bool {
    text.chars()
        .all(|c| matches!(c, '\t' | '\n' | '\r' | ' '..='\u{FFFD}' | '\u{10000}'..))
}

/// A property list has no null.
fn representable(value: &Value) -> bool {
    match value {
        Value::Null => false,
        Value::String(text) => plain(text),
        Value::Array(items) => items.iter().all(representable),
        Value::Object(keys) => keys.iter().all(|(key, v)| plain(key) && representable(v)),
        _ => true,
    }
}

/// What to do instead, for a key that Exact decides on this host.
fn owner(key: &str, target: Target) -> Option<String> {
    let ios = target == Target::Ios;
    for line in SETTINGS.lines() {
        let mut words = line.splitn(3, ' ');
        let name = words.next()?;
        let written = match words.next()? {
            "ios" => ios,
            "macos" => !ios,
            _ => true,
        };
        let start = name.strip_suffix('*');
        if written && start.map_or(key == name, |start| key.starts_with(start)) {
            return Some(match words.next() {
                Some("-") => format!(
                    "It has no effect in an app's Info.plist on {}.",
                    if ios { "iOS" } else { "macOS" }
                ),
                Some(setting) => format!("Set {setting} instead."),
                None => "Exact writes it.".into(),
            });
        }
    }
    if let Some(grant) = apple::usage_grant(key, target) {
        let mut route = format!("Grant {grant} and write the text in apple.permissions.{key}.");
        if ios && key == "NSLocalNetworkUsageDescription" {
            route.push_str(" Without a module, set host.ios.localNetworking.");
        }
        return Some(route);
    }
    // Location grants write no flag for a module.
    let mut flagged = DEVICES
        .iter()
        .filter(|row| ios && !row.name.starts_with("geolocation"));
    if let Some(row) = flagged.find(|row| row.ios_flags.contains(&key)) {
        return Some(format!("Grant device.{} instead.", row.name));
    }
    None
}

/// A key, the hosts that refuse it, and the setting that decides it. Without a setting the
/// build writes the key itself. A `-` marks a key that the app's own bundle has no use for.
const SETTINGS: &str = "\
ATSApplicationFontsPath macos
BGTaskSchedulerPermittedIdentifiers ios background_tasks
BGTaskSchedulerPermittedIdentifiers macos -
CADisableMinimumFrameDurationOnPhone ios host.ios.gameMode
CFBundleDevelopmentRegion both strings.base or lang
CFBundleDisplayName both app.name
CFBundleDocumentTypes macos host.macos.workspace
CFBundleExecutable both
CFBundleIcon* both icons
CFBundleIdentifier both app.id
CFBundleInfoDictionaryVersion both
CFBundleName both app.name
CFBundlePackageType both
CFBundleShortVersionString both app.version
CFBundleSupportedPlatforms both
CFBundleURLTypes both protocol_handlers
CFBundleVersion both app.buildNumber
DTPlatform* both
DTSDK* both
DTXcode* both
Exact* both
INAlternativeAppNames ios host.ios.alternativeNames
LSApplicationCategoryType ios categories
LSApplicationQueriesSchemes ios open_url.schemes
LSApplicationQueriesSchemes macos -
LSMinimumSystemVersion macos host.macos.minimumOS
LSRequiresIPhoneOS ios
LSSupportsGameMode ios host.ios.gameMode
LSUIElement macos host.macos.activationPolicy
MinimumOSVersion ios host.ios.minimumOS
NSAppClip both -
NSAppTransportSecurity ios host.ios.appTransportSecurity
NSAppTransportSecurity macos host.macos.appTransportSecurity
NSAutoFillRequiresTextContentTypeForOneTimeCodeOnMac macos
NSExtension both -
NSHighResolutionCapable macos
NSLocationAlways* ios geolocation in grants and apple.permissions.NSLocationWhenInUseUsageDescription
NSPrincipalClass macos
UIAppFonts ios
UIApplicationSceneManifest ios
UIBackgroundModes ios host.ios.backgroundModes or a grant such as device.bluetooth-background
UIBackgroundModes macos -
UIDeviceFamily ios host.ios.deviceFamily
UILaunchScreen ios background_color
UIStatusBarHidden ios host.ios.statusBarHidden
UISupportedInterfaceOrientations ios orientation
UIUserInterfaceStyle ios userInterfaceStyle
UIViewControllerBasedStatusBarAppearance ios host.ios.statusBarHidden
UTExportedTypeDeclarations macos host.macos.document
";
