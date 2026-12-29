//! Both Apple hosts link one account archive in place of the installation origin and
//! sign-in archives (LLP 1172.026.006 §8, LLP 1172.009 E15). The declaration selects
//! the archive, the door's record and the view hooks together.
use super::*;
use exact_plan::collection::CollectionPlan;

/// The C declarations of the account-origin unit, kept beside its source.
pub(super) const C_HEADER: &str =
    include_str!("../../../account-origin/include/exact_apple_account_origin.h");
const HOOKS: &str = include_str!("../../../account-origin/swift/Hooks.swift");
/// The C entries for an app with several windows, and the one-window entries in [`HOOKS`] that
/// they replace.
const WINDOWS_HEADER: &str =
    include_str!("../../../account-origin/include/exact_apple_account_windows.h");
const ONE_WINDOW: &str = "      mount: { exact_account_origin_mount($0) },
      view: { exact_account_origin_view($0) },
";
const EXAMPLE: &str = "\"com.example.app:/record\"";
/// The unit's Swift host, compiled only into an account product, and its part for an app with
/// several windows.
const SOURCES: [&str; 2] = ["AccountOriginHost", "AccountOriginStartup"];
const SCENES: [&str; 2] = ["AccountWindows", "AccountScenes"];
/// The origin's C entry, kept by the link as the unit's root.
pub(super) const START: &str = "_exact_account_origin_begin";
/// The origin registry's Swift, which an account product's door replaces.
const REGISTRY: &str = "@_cdecl(\"exact_apple_origin_product_links\")";

/// The delivery hooks of an account product with `delivery.json`. The origin reads the active
/// release's envelope as it begins; the scene keeps the delivery host and lends it to each
/// mounted view for first pixel and the update check, and a view hands it back before it is
/// disposed at a change of login, so its health mark is never cancelled; it closes with the
/// scene. The scenes of an app with several windows keep one between them.
pub(super) const DELIVERY_HOOKS: &str = "\
func originDeliveryPlan(_ startup: NSObject) -> String? { DeliveryHost.originPlanPath(attachedTo: startup, withScript: Bundle.main.url(forResource: \"app\", withExtension: \"ibc\") != nil) }
func lendOriginDelivery(_ startup: NSObject, to view: SessionView) { DeliveryHost.attach(DeliveryHost.attached(to: startup), to: view) }
func keepOriginDelivery(_ startup: NSObject, from view: SessionView) { DeliveryHost.attach(nil, to: view) }
func closeOriginDelivery(_ startup: NSObject) { DeliveryHost.detach(from: startup) }
";

/// The sign-in record an account product carries: the manifest's validated `auth` block, one
/// field per line in the order the unit reads (`exact_apple_account_origin::RECORD`), the
/// scopes separated by spaces, an optional UserInfo URL and second client, then each secret the app keeps, once: the `auth` block's, then
/// every `secret.keep` grant's.
pub(super) fn record(
    auth: &contract::AuthManifest,
    kept: &[String],
) -> std::result::Result<String, String> {
    let scopes = auth.scopes.join(" ");
    let mut grants = vec![&auth.secret];
    grants.extend(kept.iter().filter(|name| **name != auth.secret));
    grants.dedup();
    if auth.password {
        let config = exact_auth_oauth::AuthConfig {
            grant: exact_auth_oauth::Grant::Password,
            issuer: auth.issuer.clone(),
            authorization_endpoint: String::new(),
            token_endpoint: auth.token_endpoint.clone(),
            client_id: auth.client_id.clone(),
            callback_uri: String::new(),
            scopes: auth.scopes.clone(),
            access_secret: auth.secret.clone(),
            token_request: auth
                .token_request
                .clone()
                .map(serde_json::from_value)
                .transpose()
                .map_err(|e| format!("app.json auth.tokenRequest: {e}"))?,
        };
        config.validate().map_err(|e| e.to_string())?;
        let mut record = format!("password {}", serde_json::to_string(&config).unwrap());
        for grant in grants {
            record.push('\n');
            record.push_str(grant);
        }
        return Ok(record);
    }
    let mut fields: Vec<&str> = vec![
        &auth.issuer,
        &auth.authorization_endpoint,
        &auth.token_endpoint,
        &auth.client_id,
        &auth.callback,
        &auth.secret,
        &scopes,
    ];
    let profile = auth
        .user_info_endpoint
        .as_ref()
        .map(|url| format!("userinfo {url}"));
    fields.extend(profile.as_deref());
    let client = auth
        .apple_client
        .as_ref()
        .map(|(id, resource)| format!("client {resource} {id}"));
    fields.extend(client.as_deref());
    fields.extend(grants.into_iter().map(String::as_str));
    reject_if!(fields.iter().any(|s| s.chars().any(char::is_control)) =>
        "the sign-in record cannot contain control characters or newlines; fix app.json auth fields");
    Ok(fields.join("\n"))
}

/// What of `plan` the account archive does not carry yet: each entry the session view would
/// call from another archive, by what the author wrote.
pub(super) fn unsupported(plan: &exact_plan::Plan, ios: bool) -> Vec<&'static str> {
    use crate::selection;
    use exact_plan::EventKind;
    let gestures =
        swift_hooks::needs_gesture_bridge(plan) || swift_hooks::plan_uses_gesture_commits(plan);
    let dialogs = origin::unsupported_dialogs(plan, ios);
    let hover = plan.handlers.iter().any(|h| h.event == EventKind::Hover);
    [
        (!ios && gestures, "gestures, drag handles or reorder lists"),
        (
            !ios && selection::native(plan, "Svg"),
            "vector drawings (`svg`)",
        ),
        (dialogs, "alerts, dialogs or back guards"),
        (
            ios && selection::marked_input(plan),
            "an input handler with an `InputEvent` parameter",
        ),
        (
            ios && selection::composition(plan),
            "a field's `compositionstart` or `compositionend` handler",
        ),
        (ios && selection::paste(plan), "a field's `paste` handler"),
        (selection::field_submit(plan), "a field's `submit` handler"),
        (
            selection::separator_keys(plan),
            "the `keydown` handler of a separator or spinbutton",
        ),
        (selection::window_keys(plan), "a keyboard event handler"),
        (
            selection::field_completion(plan),
            "a field with both `input` and `change`",
        ),
        (
            selection::field_policy(plan),
            "a field other than `value` with one `input`",
        ),
        (hover, "a `hover` handler"),
    ]
    .into_iter()
    .filter_map(|(used, what)| used.then_some(what))
    .collect()
}

#[derive(Clone, Debug)]
pub struct Account {
    callback: String,
    pub(super) record: String,
    /// The app can open a second window, so its windows share one origin (LLP 1172.009.001).
    pub windows: bool,
}

pub const ACCOUNT_SIGNING_REMEDY: &str =
    "Sign-in unavailable. Sign the app with a provisioning profile for its own Keychain access group.";

impl Account {
    pub fn callback_scheme(&self) -> Option<&str> {
        self.callback.split_once(':').map(|(scheme, _)| scheme)
    }

    pub fn appkit_sources(&self, sources: &mut Vec<PathBuf>) {
        let unit = root().join("apple/account-origin/swift");
        sources.push(unit.join("AccountStartup.swift"));
        if self.windows {
            sources.push(unit.join("AccountWindows.swift"));
            sources.push(unit.join("MacAccountWindows.swift"));
        }
        sources.push(unit.join("AccountOriginHost.swift"));
        sources.push(root().join("apple/auth/swift/AuthHost.swift"));
    }

    pub(super) fn appkit_links(&self, header: &mut String, swift: &mut String) {
        *header += C_HEADER;
        *header += super::auth::C_HEADER;
        *swift += &super::auth::hooks(&self.callback);
        *swift += &hooks(&self.record, self.windows, header, false);
        *swift += include_str!("../../../auth/swift/AccountSigning.swift");
        *swift += &format!("let macAccountSigningRemedy = {ACCOUNT_SIGNING_REMEDY:?}\n");
        *swift += r#"let exact_session_identifiers = exact_account_view_identifiers
let queryAppScrollQuiet = exact_account_view_scroll_quiet
let setAppScrollInteractive = exact_account_view_scroll_interactive
"#;
        *swift += if self.windows {
            r#"let exact_session_url = exact_account_view_url
@MainActor func startAppOriginSession(_ host: SessionView) { MacAccountWindows.begin(in: host) }
@MainActor func drainAppWindowIntents(_ host: SessionView) { MacAccountWindows.open(askedBy: host) }
"#
        } else {
            "@MainActor func startAppOriginSession(_ host: SessionView) { MacAccountStartup.begin(in: host) }\n"
        };
    }
}

/// Both hosts refuse unsupported features at the account declaration before selecting an archive.
pub fn select(dir: &Path, plan: &CollectionPlan) -> std::result::Result<Option<Account>, String> {
    select_for(dir, plan, false)
}

pub(super) fn select_for(
    dir: &Path,
    plan: &CollectionPlan,
    ios: bool,
) -> std::result::Result<Option<Account>, String> {
    // On iOS `Origin::select` reports each of these calls at the collection.
    if !ios {
        super::native_views::local::check_unbound_calls(plan.plan())?;
    }
    let name = &plan.declaration().name;
    return_if!(plan.account_partition().is_none() => Ok(None));
    let partition = format!("The collection `{name}` declares `partition account keep-sealed`");
    let manifest = contract::Manifest::read(dir)
        .map_err(|why| format!("{partition}, but app.json does not read: {why}. Fix app.json."))?;
    let auth = manifest.auth_on(if ios { "ios" } else { "macos" })?.ok_or_else(|| format!(
        "{partition}, but app.json has no `auth` block. Add an `oauth2-pkce` `auth` block or remove the account partition."
    ))?;
    let unsupported = unsupported(plan.plan(), ios);
    reject_if!(!unsupported.is_empty() =>
        "{partition}, but the app uses {}, which the Apple account product does not carry yet. Remove it from the app, or remove the account partition.",
        unsupported.join(", "));
    Ok(Some(Account {
        record: record(&auth, &contract::kept_secret_names(dir))?,
        callback: auth.callback,
        windows: false,
    }))
}

/// What the build selects for the app at `dir` without building it: the sign-in record of an
/// account product, `None` for any other app, or the refusal its build stops at.
pub fn selected(dir: &Path) -> std::result::Result<Option<String>, String> {
    let compiled = contract::compile_path_ported_for_target(&dir.join("app.contract"), "ios")
        .map_err(|errors| format!("{errors:?}"))?;
    let_or_return!(contract::PortCompiled::Collection(compiled) = compiled => Ok(None));
    return_if!(compiled.plan.account_partition().is_none() => Ok(None));
    origin::select_collection(
        &dir.join("app.contract"),
        origin::Target::Standalone(dir, false),
        compiled,
    )
    .map(|(_, origin)| origin.account)
    .map_err(|error| error.to_string())
}

/// The hooks `Links.swift` carries for an account product with `record`. An app with several
/// `windows` declares their entries too, and `AccountWindows` shows each window's mount itself.
fn hooks(record: &str, windows: bool, header: &mut String, ios: bool) -> String {
    let mut hooks = HOOKS.replace(EXAMPLE, &format!("{record:?}"));
    if record.starts_with("password ") {
        let sheet = if ios {
            include_str!("../../../account-origin/swift/PasswordIOS.swift")
        } else {
            include_str!("../../../account-origin/swift/PasswordMac.swift")
        };
        hooks.push_str(include_str!("../../../account-origin/swift/Password.swift"));
        hooks.push_str(sheet);
    } else {
        hooks.push_str(include_str!("../../../account-origin/swift/Browser.swift"));
    }
    return_if!(!windows => hooks);
    *header += WINDOWS_HEADER;
    hooks.replace(
        ONE_WINDOW,
        "      mount: { _ in 0 },\n      view: { _ in nil },\n",
    )
}

/// The account product's scene, its view entries and its Swift host, in place of the origin
/// start's: the origin registry, which the door's own link selection replaces, is dropped,
/// and the registry's opener and the identifiers entry are the account view's.
pub(super) fn startup(
    header: &mut String,
    swift: &mut String,
    sources: &mut Vec<PathBuf>,
    record: &str,
    windows: bool,
) {
    *header += "#include \"Origin.h\"\n";
    *header += C_HEADER;
    *header += "bool exact_account_view_back(void *);\n\
        bool exact_account_view_traverse(void *, ExactSceneAcknowledgement, uint32_t, uint64_t, uint64_t);\n\
        bool exact_account_view_dismiss_modal(void *, uint64_t, uint32_t);\n\
        int32_t exact_account_view_set_modal_bounds(void *, uint32_t, float, float);\n\
        const uint8_t *exact_account_view_url(void *, size_t *);\n";
    let mut registry = false;
    *swift = swift
        .lines()
        .filter(|line| {
            // The registry runs from its `@_cdecl` to its closing brace.
            let inside = registry || line.starts_with(REGISTRY);
            registry = inside && *line != "}";
            !inside && !line.starts_with("let exact_session_open = ")
        })
        .map(|line| match line {
            "let exact_session_identifiers = exact_origin_view_identifiers" => {
                "let exact_session_identifiers = exact_account_view_identifiers"
            }
            line => line,
        })
        .fold(String::new(), |out, line| out + line + "\n");
    let scene = if windows {
        "AccountScene"
    } else {
        "AccountOriginStartup"
    };
    *swift += &format!("@inline(__always) func appSceneDelegate(_: SceneDelegate.Type) -> AnyClass {{ {scene}.self }}\n");
    *swift += r#"let exact_session_back = exact_account_view_back
let exact_session_dismiss_modal = exact_account_view_dismiss_modal
let exact_session_set_modal_bounds = exact_account_view_set_modal_bounds
let exact_session_url = exact_account_view_url
@inline(__always) func defersAppSession(_: SessionView.Type) -> Bool { true }
"#;
    *swift += &hooks(record, windows, header, true);
    let unit = root().join("apple/account-origin/swift");
    let scenes = SCENES.into_iter().filter(|_| windows);
    let names = SOURCES.into_iter().chain(scenes);
    sources.extend(names.map(|name| unit.join(format!("{name}.swift"))));
}

/// An account archive carries the sign-in unit. Both grants use the Keychain.
/// Only browser sign-in needs the callback entry kept alive.
pub(super) fn link(
    args: &mut Vec<String>,
    auth: bool,
    origin: Option<&origin::Origin>,
    simulator: bool,
) -> Result<()> {
    let_or_return!(Some(record) = origin.and_then(|origin| origin.account.as_deref()) =>
        super::auth::link(args, auth, simulator));
    args.extend(strings(&["-framework", "Security"]));
    if !record.starts_with("password ") {
        args.extend(strings(&["-Xlinker", "-u", "-Xlinker", super::auth::START]));
    }
    Ok(())
}

/// Simulator reads the app's entitlements from XML and DER linker sections.
/// Putting restricted entitlements in the ad hoc signature can prevent launch.
/// Keychain clients need their own identifier and access group here to avoid
/// `errSecMissingEntitlement`.
pub(super) fn entitle(
    args: &mut Vec<String>,
    bundle: &Path,
    entitlements: &exact_apple_stamp::plist::Entitlements,
) -> Result<()> {
    let identifier = &entitlements.application_identifier;
    let allowed = |c: char| c.is_ascii_alphanumeric() || ".-".contains(c);
    reject_if!(identifier.is_empty() || !identifier.chars().all(allowed) =>
        "the bundle identifier {identifier:?} is not letters, digits, `.` and `-`");
    let out = bundle
        .parent()
        .ok_or("the bundle has no product directory")?;
    let xml = out.join("Keychain.entitlements");
    let der = out.join("Keychain.entitlements.der");
    fs::write(&xml, entitlements.plist(true)).map_err(|e| format!("{}: {e}", xml.display()))?;
    let (xml, der) = (xml.display().to_string(), der.display().to_string());
    crate::run_in(
        out,
        "/usr/bin/derq",
        &strings(&["query", "-f", "xml", "-i", &xml, "-o", &der, "--raw"]),
    )?;
    for (section, file) in [("__entitlements", &xml), ("__ents_der", &der)] {
        args.extend(strings(&["-Xlinker", "-sectcreate", "-Xlinker", "__TEXT"]));
        args.extend(strings(&["-Xlinker", section, "-Xlinker", file]));
    }
    Ok(())
}

/// Whether an app links the request carrier. An account product does not: its door takes the
/// engine's requests and sends them through the unit's own carrier with the account's token.
pub(super) fn transport(transport: bool, origin: Option<&origin::Origin>) -> bool {
    transport && origin.is_none_or(|origin| origin.account.is_none())
}

#[cfg(test)]
#[path = "account_origin_tests.rs"]
pub(super) mod tests;
