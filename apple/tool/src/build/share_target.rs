//! A share reaches the app as a route (LLP 1172.016 E1, E10).
use super::*;
use exact_apple_stamp::plist::{share_group, Entitlements, PlistOptions};
use serde_json::{json, Value};

pub(super) const EXTENSION: &str = "PlugIns/ExactShare.appex";
const NAME: &str = "ExactShare";

/// The extension's own entry, and what its one request may reach and read.
pub(crate) struct ShareCode {
    pub(super) bytecode: Vec<u8>,
    pub(super) origins: Vec<String>,
    pub(super) secrets: Vec<String>,
}

impl ShareCode {
    /// Whether the extension reads what the app keeps in its Keychain group.
    pub(super) fn reads_secrets(&self) -> bool {
        !self.secrets.is_empty()
    }
}

const GRANTS: &str =
    "In its grants use only `net.fetch` with one HTTPS origin and `secret.keep` with a name alone, \
    and add `net.fetch` for the request that reads the secret.";

/// The origins and kept secrets that `share.ts` declares.
fn request_grants(source: &str) -> std::result::Result<(Vec<String>, Vec<String>), String> {
    use exact_grants::{line_presence, Grant, GrantSet};
    let export = exact_js_ts_build::check_app_grants(source).map_err(|e| e.message)?;
    let lines = export.map(|export| export.lines).unwrap_or_default();
    let (mut origins, mut secrets) = (vec![], vec![]);
    for grant in GrantSet::parse(&lines)
        .map_err(|e| format!("{GRANTS} {e}."))?
        .iter()
    {
        match grant {
            // The simulator reaches a server on this Mac over HTTP.
            Grant::Fetch(o)
                if o.scheme == "https" || matches!(&*o.host, "localhost" | "127.0.0.1") =>
            {
                origins.push(format!("{}://{}:{}", o.scheme, o.host, o.port));
            }
            Grant::SecretKeep(name) => secrets.push(name.clone()),
            _ => return Err(GRANTS.into()),
        }
    }
    let protected = lines.lines().any(|line| line_presence(line).is_some());
    reject_if!(protected || origins.is_empty() && !secrets.is_empty() => GRANTS.into());
    Ok((origins, secrets))
}

/// The parts of a share, in the order that apple/share/Page.swift writes them.
const PARTS: [&str; 3] = ["url", "title", "text"];

fn parameter(target: &Value, part: &str) -> Option<String> {
    let name = target["params"][part].as_str()?;
    Some(exact_core_route::encode_uri_component(name))
}

/// The parts that Page.swift takes, or none for an app that takes text alone. With parts, the
/// extension also takes a link, and runs Page.js in the page that a reader shares.
fn parts(target: &Value) -> Vec<&'static str> {
    let named = PARTS
        .into_iter()
        .filter(|p| target["params"][p].is_string());
    let parts: Vec<_> = named.collect();
    if parts == ["text"] {
        vec![]
    } else {
        parts
    }
}

pub(crate) fn check(
    manifest: &Value,
    plan: &exact_plan::Plan,
    shares: bool,
) -> std::result::Result<(), String> {
    let_or_return!(Some(target) = manifest.get("share_target") => Ok(()));
    let refuse = |why: &str| {
        format!(
            "The iOS share extension needs {why}. \
             Remove `share_target` from app.json to build the app alone."
        )
    };
    reject_if!(!shares || publication::supports_multiple_scenes(plan) =>
        refuse("a single-window app without Canvas drawers, worlds or collections outside an account"));
    let action = target["action"].as_str().unwrap_or_default();
    reject_if!(!action.starts_with('/') || action.starts_with("//") ||
        action.contains(['?', '#', '\\']) || action.chars().any(char::is_control) =>
        refuse("a local share_target.action path without a query or fragment"));
    let params = target["params"].as_object();
    reject_if!(target.get("method").is_some_and(|m| m != "GET")
        || target.get("enctype").is_some_and(|e| e != "application/x-www-form-urlencoded")
        || target.get("apple").is_some()
        || !params.is_some_and(|p| !p.is_empty() && p.iter().all(|(part, name)| {
            PARTS.contains(&part.as_str()) && name.as_str().is_some_and(|n| !n.is_empty())
        })) =>
        refuse("GET with only url, title or text in share_target.params and no share_target.apple overrides"));
    let named: Vec<_> = params.into_iter().flatten().collect();
    reject_if!(named.iter().map(|(_, name)| name.as_str()).collect::<std::collections::BTreeSet<_>>().len() < named.len() =>
        refuse("a different query parameter for each name in share_target.params"));
    reject_if!(exact_core_route::route_table(plan).matches_pattern(action).is_none() =>
        refuse("a share_target.action that matches a declared route and its published pages"));
    if target["claim"] == "acknowledged" {
        reject_if!(target.get("handle").is_some() =>
            "Remove share_target.handle to use share_target.claim with the app inbox.".into());
        reject_if!(named.iter().any(|(_, name)| *name == "shareId") =>
            "The name shareId is reserved by share_target.claim. Use another name in share_target.params.".into());
        let probe = format!("{action}?shareId=64015458-737E-4D09-8F5D-25B7626F75C9");
        exact_core_route::canonical_url(plan, Some(&probe)).map_err(|e| {
            format!(
                "For share_target.claim, read searchParam(top(nav), \"shareId\") on {action}. {e}"
            )
        })?;
    }
    for (part, name) in named {
        let probe = format!("{action}?{}=a%2Bb", parameter(target, part).unwrap());
        exact_core_route::canonical_url(plan, Some(&probe)).map_err(|e| {
            refuse(&format!(
                "a {part} query parameter on {action}. Read searchParam(top(nav), {name}) on that route. {e}"
            ))
        })?;
    }
    Ok(())
}

/// The scene that `account_origin::startup` names for an account app with one window.
const ACCOUNT_SCENE: &str = "AccountOriginStartup.self";

pub(super) fn link(manifest: &Value, id: &str, registry: &mut String, sources: &mut Vec<PathBuf>) {
    let_or_return!(Some(target) = manifest.get("share_target") => ());
    sources.group("share", &["Inbox", "Receive"]);
    let parts = parts(target);
    let account = registry.contains(ACCOUNT_SCENE);
    if account {
        *registry = registry.replace(ACCOUNT_SCENE, "AccountShare.self");
        sources.group("share", &["AccountShare"]);
    }
    if target["claim"] == "acknowledged" {
        sources.group("share", &["Claim"]);
    }
    let mut prefix = target["action"].as_str().unwrap().to_owned();
    if parts.is_empty() {
        prefix += &format!("?{}=", parameter(target, "text").unwrap());
    } else {
        sources.group("share", &["Query"]);
    }
    // AccountShare.swift finds a share in an address by these names.
    if account || !parts.is_empty() {
        let names = PARTS.map(|part| parameter(target, part).unwrap_or_default());
        *registry += &format!("let shareNames = {names:?}\n");
    }
    *registry += &format!(
        "let shareGroup = {:?}\nlet sharePrefix = {prefix:?}\n",
        share_group(id),
    );
}

pub(super) fn info(
    target: &Value,
    opts: &PlistOptions,
    app: &Entitlements,
    simulator: bool,
) -> Value {
    let parts = parts(target);
    let mut rule = json!({});
    if parts.is_empty() || parts.contains(&"text") {
        rule["NSExtensionActivationSupportsText"] = true.into();
    }
    if !parts.is_empty() {
        rule["NSExtensionActivationSupportsWebURLWithMaxCount"] = 1.into();
        rule["NSExtensionActivationSupportsWebPageWithMaxCount"] = 1.into();
    }
    let mut info = publication::extension_info(
        opts,
        "ExactShare",
        "share",
        json!({
            "NSExtensionPointIdentifier": "com.apple.share-services",
            "NSExtensionPrincipalClass": "ExactShare.Controller",
            "NSExtensionAttributes": {"NSExtensionActivationRule": rule}
        }),
        simulator,
    );
    info["ExactShareGroup"] = json!(app.application_groups[0]);
    if !parts.is_empty() {
        info["ExactShareParts"] = json!(parts);
        info["NSExtension"]["NSExtensionAttributes"]["NSExtensionJavaScriptPreprocessingFile"] =
            "Page".into();
    }
    info
}

pub fn check_handler(
    manifest: &Value,
    map: &contract::SourceMap,
    compile: bool,
    development: bool,
) -> std::result::Result<(), String> {
    handler(manifest, map, compile, development).map(drop)
}

/// Keep the extension's entry independent of the window's imports and grants (LLP 1172.016 E2).
pub(crate) fn handler(
    manifest: &Value,
    map: &contract::SourceMap,
    compile: bool,
    development: bool,
) -> std::result::Result<Option<ShareCode>, String> {
    use exact_js_ts_build::{build_app, compile_to_ibc, BuildMode, BuildRequest, PublicEnv};
    let target = &manifest["share_target"];
    let Some(name) = target.get("handle") else {
        return Ok(None);
    };
    let field = &target["params"]["text"];
    let refuse = |why: &str| {
        format!(
            "Export {name} from share.ts for share_target.handle. {why} \
             Remove `share_target.handle` from app.json to save every share."
        )
    };
    let Some(export) = name.as_str().filter(|s| !s.is_empty() && !s.contains('\0')) else {
        return Err(refuse("Use a nonempty function name."));
    };
    if !parts(target).is_empty()
        || field
            .as_str()
            .is_none_or(|s| s.is_empty() || s.contains('\0'))
    {
        return Err(refuse(
            "Map only params.text to a nonempty field name without a null character.",
        ));
    }
    let dir = map.compiled_app_root();
    let Ok(source) = fs::read_to_string(dir.join("share.ts")) else {
        return Err(refuse("Place share.ts beside app.contract."));
    };
    let (origins, secrets) = request_grants(&source).map_err(|e| refuse(&e))?;
    if !compile {
        return Ok(None);
    }
    let (send, answer) = if origins.is_empty() {
        ("", "")
    } else {
        (
            r#"
  | {outcome: "send", message?: null, request: ShareRequest}"#,
            ", answer: ShareAnswer | null",
        )
    };
    let types = format!(
        r#"
export type ShareRequest = {{
  url: string, headers?: {{ name: string, value: string }}[], body: string
}};
export type ShareAnswer = {{ status: number, body: string }};
export type ShareReply =
  | {{outcome: "done" | "refused", message: string}}
  | {{outcome: "open", message: null}}{send};
export type TypeScriptSources = {{
  {name}: (share: {{ {field}: string }}{answer}) => ShareReply | Promise<ShareReply>
}};
"#
    );
    let mut env = PublicEnv::for_app(map.app_settings()?, map.api_bases().keys().cloned());
    env.include_reads(dir, "app.ts")
        .map_err(|e| refuse(&e.to_string()))?;
    let mode = if development {
        BuildMode::Development {
            skip_typecheck: false,
        }
    } else {
        BuildMode::Release
    };
    let bundle = build_app(
        &BuildRequest {
            app_dir: dir,
            entry_file: "share.ts",
            contract_dts: &types,
            expected_sources: &[export.into()],
            dep_root: None,
            grants: Default::default(),
            mode,
        },
        &env,
    )
    .map_err(|e| refuse(&e.to_string()))?;
    if bundle.needs_host_capabilities() {
        return Err(refuse(
            "Compute the reply without `clock`, `crypto.random` or an `exact:` import. \
             To post the share, return a `send` reply. Return open for work that needs the app.",
        ));
    }
    let bytecode = compile_to_ibc(&bundle).map_err(|e| refuse(&e.to_string()))?;
    Ok(Some(ShareCode {
        bytecode,
        origins,
        secrets,
    }))
}

fn link_handler(
    ctx: &swift_link::SwiftLinkInputs<'_>,
    code: &ShareCode,
    args: &mut Vec<String>,
) -> Result<()> {
    let archive = SessionArchive {
        development: ctx.options.development,
        ..Default::default()
    }
    .build(
        catalogue::target(ctx.options.simulator),
        "rust-share",
        "session",
    )?;
    let sources = root().join("apple/share");
    args.extend(strings(&[
        "-import-objc-header",
        &sources.join("Handle.h").display().to_string(),
        &sources.join("Handle.swift").display().to_string(),
        &sources.join("Deadline.swift").display().to_string(),
        &archive.display().to_string(),
        "-Xlinker",
        "-dead_strip",
    ]));
    if !code.origins.is_empty() {
        for file in ["Send.swift", "HandleSend.swift"] {
            args.push(sources.join(file).display().to_string());
        }
    }
    Ok(())
}

/// Where Exact's sign-in keeps the access token `name` (auth/oauth/src/session.rs, `slot_key`),
/// without the number of the slot.
pub(crate) fn session_slot(name: &str) -> String {
    use sha2::{Digest, Sha256};
    let hash = format!("{:x}", Sha256::digest(name));
    format!("auth.slot.{}.", &hash[..16])
}

pub(super) fn package(
    ctx: &swift_link::SwiftLinkInputs<'_>,
    opts: &PlistOptions,
    app: &Entitlements,
) -> Result<()> {
    let (args, sections) = link_arguments(ctx, opts, app)?;
    run_swift(&args, ctx.swift_cache_root)?;
    sections.remove()?;
    let bundle = ctx.bundle.join(EXTENSION);
    publication::finish_extension(&bundle, &bundle.join(NAME), ctx.options.simulator)
}

/// What the extension of an app with `share_target.handle` reads from its `Info.plist`. Only a
/// build that links the `account` origin keeps a login.
pub(super) fn handled(
    info: &mut Value,
    manifest: &contract::Manifest,
    identifier: &str,
    code: &ShareCode,
    account: bool,
) {
    info["ExactShareHandler"] = manifest.json["share_target"]["handle"].clone();
    info["ExactShareField"] = manifest.json["share_target"]["params"]["text"].clone();
    if !code.origins.is_empty() {
        info["ExactShareOrigins"] = json!(code.origins);
    }
    if !code.secrets.is_empty() {
        info["ExactShareSecrets"] = json!(code.secrets);
        info["ExactShareSecretService"] = json!(format!("{identifier}/exact.secrets"));
        if let Some(name) = manifest.json["auth"]["secret"]
            .as_str()
            .filter(|name| account && code.secrets.iter().any(|kept| kept == name))
        {
            info["ExactShareSession"] = json!([name, session_slot(name)]);
        }
    }
    if code
        .origins
        .iter()
        .any(|origin| origin.starts_with("http:"))
    {
        info["NSAppTransportSecurity"] = json!({"NSAllowsLocalNetworking": true});
    }
}

pub(super) fn link_arguments(
    ctx: &swift_link::SwiftLinkInputs<'_>,
    opts: &PlistOptions,
    app: &Entitlements,
) -> Result<(Vec<String>, swift_link::SimulatorEntitlements)> {
    let bundle = ctx.bundle.join(EXTENSION);
    let target = &ctx.manifest.json["share_target"];
    let mut info = info(target, opts, app, ctx.options.simulator);
    if let Some(code) = ctx.share_code {
        let account = ctx.origin.is_some_and(|origin| origin.account.is_some());
        handled(&mut info, ctx.manifest, ctx.identifier, code, account);
    }
    publication::prepare_extension(&bundle, &info)?;
    let mut args = swift_link::optimized_module(NAME, "5", ctx.sdk, ctx.triple);
    if let Some(code) = ctx.share_code {
        fs::write(bundle.join("share.ibc"), &code.bytecode)?;
        link_handler(ctx, code, &mut args)?;
    }
    source_paths(&mut args, ctx.swift_cache_root, ctx.sdk);
    let mut files = vec!["Inbox", "Controller"];
    if !parts(target).is_empty() {
        fs::copy(root().join("apple/share/Page.js"), bundle.join("Page.js"))?;
        files.extend(["Page", "Parts"]);
    }
    let executable = bundle.join(NAME);
    for file in files {
        args.push(
            root()
                .join(format!("apple/share/{file}.swift"))
                .display()
                .to_string(),
        );
    }
    args.extend(["-o".into(), executable.display().to_string()]);
    let simulator = ctx.options.simulator;
    let mut extension = app.share_extension(ctx.manifest);
    if ctx.share_code.is_some_and(ShareCode::reads_secrets) {
        extension.read_keychain_of(app);
    }
    let sections = swift_link::link_extension(&mut args, &bundle, simulator, &extension)?;
    Ok((args, sections))
}
