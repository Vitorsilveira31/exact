//! Pay-for-use native-module web package bundling and runtime wiring (`LLP 1241` D3, P9, P12).
//! Emits zero bytes and zero files when a plan reaches no native modules, views, or events.
pub(crate) mod local;
mod rust;
mod split;
use crate::app_data::rust_module;
use crate::control_emission::{optional, pick};
use crate::diagnostic::{input_error, Refused};
use crate::regions::data_library::word;
use crate::routes::select_template;
use crate::{plan::Plan, projection::props, resource::quote, ResolveInput};
use exact_js_ts_build::RustBuild;
use exact_kernel_style::{NodeType, PropId};
use exact_module_schema::local::clipboard::{
    PACKAGE_ID as CLIPBOARD, WRITE_HTML, WRITE_IMAGE, WRITE_TEXT, WRITE_URL,
};
use exact_module_schema::local::{
    device, media, MAPS, MAPS_PROVIDER, MEDIA_PROVIDER, NOTIFICATIONS,
};
use exact_plan::{EventKind, NodesRow, Opcode, ResourcesRow, StrId};
pub(crate) use rust::check as check_wasm;
use serde_json::Value;
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, BTreeSet};
use std::path::{Path, PathBuf};

/// Standard packages whose streams a page can read.
const STREAMS: [&str; 3] = [device::PACKAGE_ID, media::PACKAGE_ID, NOTIFICATIONS];

// A publisher can outlive the checkout that built it. Keep each package's
// entry first, followed by the slices it can publish on their own.
type Adapter = (&'static str, &'static [u8]);
macro_rules! package {
    ($name:literal $(, $slice:literal)*) => {
        ($name, &[
            ($name, include_bytes!(concat!("../../modules/packages/", $name, "/web/", $name, ".mjs"))),
            $(($slice, include_bytes!(concat!("../../modules/packages/", $name, "/web/", $slice, ".mjs"))),)*
        ])
    };
}
/// The published files of the app's `modules/web`.
const APP_FILES: &str = "exact-app-modules/";
pub(crate) const PUSH_WORKER: &str = "exact-pkg/notifications/push-worker.js";
const PICTURES: [&str; 8] = ["avif", "gif", "ico", "jpeg", "jpg", "png", "svg", "webp"];
const BROWSER: &str = "in-app-browser";
/// The standard packages whose calls wait for a person.
const WAITS: [&str; 8] = [
    "auth-session",
    "contacts",
    "location",
    "media",
    "notifications",
    "passkeys",
    "photos",
    "sign-in",
];
const BETA: &[(&str, &[Adapter])] = &[
    package!("auth-session"),
    package!("background"),
    package!("clipboard"),
    package!("contacts"),
    package!("device"),
    package!("keyboard"),
    package!("local-auth"),
    package!("local-server"),
    package!("location"),
    package!("media", "audio", "camera", "playback"),
    package!("oauth"),
    package!("passkeys"),
    package!("photos"),
    package!("sign-in", "apple", "google"),
    package!("webview"),
];

#[derive(Clone, Default)]
pub(crate) struct Modules {
    browser: bool,
    /// The published script that loads the others.
    host: String,
    /// Extension short name -> asset path.
    pub(crate) loaders: BTreeMap<String, String>,
    /// Extension short name -> the files that open a provider with lazy imports.
    split: BTreeMap<String, split::Batches>,
    /// Extension short name -> admitted settings for the web adapter.
    pub(crate) configs: BTreeMap<String, Value>,
    /// Normalized newline-joined grant lines from `app.json` `"grants"`.
    pub(crate) grants: String,
    /// Plan module row for each imported operation, keyed by its local source name.
    ops: BTreeMap<String, usize>,
    /// An action can reach `copyText`, and the app has its grant.
    pub(crate) copies: bool,
    needs_activation: bool,
    /// The operations of `local/*` packages that their schema lets run without a recent press,
    /// each with its extension.
    press_free: BTreeSet<(String, String)>,
    /// A script of the app or of a provider can need more than the policy of a split page admits.
    beyond_policy: bool,
    pub(crate) workers: crate::chunk_api::Workers,
    /// The page loads the app's trusted module, which can hold file handlers.
    pub(crate) app_sources: bool,
    pub(crate) file_picker: bool,
    pub(crate) file_input: bool,
    /// An action can share files, and the app has a module to supply them.
    pub(crate) shares_files: bool,
    /// Whether `showFile` runs.
    pub(crate) shows_file: bool,
    pub(crate) account_sources: bool,
    file_drop: bool,
    file_paste: bool,
    /// Native view tag -> `(extension, view_name)` for both package views and app-owned `modules/web/`.
    pub(crate) views: BTreeMap<String, (String, String)>,
}

impl Modules {
    pub(crate) fn enabled(&self) -> bool {
        self.browser || !self.loaders.is_empty()
    }

    /// Held clicks in a shared document cannot supply transient activation.
    pub(crate) fn can_share_data(&self) -> bool {
        !self.needs_activation && self.loaders.keys().all(|id| id.starts_with("local/"))
    }

    /// Whether the browser can refuse what this operation does without a recent press. Only the
    /// schema of a `local/*` package can rule that out. The adapter of a standard package can need
    /// a press that its schema does not state.
    pub(crate) fn needs_press(&self, plan: &Plan, name: &str) -> bool {
        if let Some(row) = plan.module_named(name) {
            let operation = (row_name(plan, row).into(), plan.str(row.declared).into());
            return !self.press_free.contains(&operation);
        }
        // Without `app-sources`, `app.ts` can use no browser interface except through a `local/*`
        // operation that it imports.
        let app = &plan.facts.app_module;
        app.has_source(name)
            && (app.has_owned_sources() || app.local_imports && self.needs_activation)
    }

    /// Whether the app's module files run under a split client shell's policy. A page with a live
    /// reader has that policy without the split too.
    pub(crate) fn fits_policy(&self, plan: &Plan) -> bool {
        !self.beyond_policy || plan.facts.replies.reads()
    }

    pub(crate) fn has_views(&self) -> bool {
        !self.views.is_empty()
    }

    pub(crate) fn init(
        manifest: &Value,
        plan: &mut Plan,
        map: &contract::SourceMap,
        app: &Path,
        census: &mut crate::census::Census,
        assets: &mut BTreeMap<String, Vec<u8>>,
        resolve: &mut ResolveInput,
    ) -> Result<(), Box<exact_diag::Diagnostic>> {
        let copy_text = grant_lines(manifest)
            .any(|line| line.split_whitespace().next() == Some("clipboard.write"))
            && crate::commands::reaches_command(plan, "copyText")
            && plan.module_named("copyText").is_none();
        if crate::admission::auth::declared(plan) {
            check_account_providers(plan, map, app, manifest)?;
        }
        census.modules.copies = copy_text;
        if plan.modules.is_empty()
            && plan.views.is_empty()
            && plan.module_events.is_empty()
            && !plan
                .nodes
                .iter()
                .any(|n| n.node_type == NodeType::NativeView as u8)
            && app_web_entry(app).is_none()
            && !app_sources(manifest)
            && !plan
                .handlers
                .iter()
                .any(|h| matches!(h.event, EventKind::Drop | EventKind::Paste))
        {
            return Ok(());
        }
        let mut modules = Self::read(
            manifest,
            plan,
            map,
            app,
            assets,
            resolve,
            census.app_bundle.as_mut(),
        )
        .map_err(|refused| refused.report(input_error(
            "Check the module declaration in app.json and its implementation in app.ts, modules/web or modules/packages",
        )))?;
        modules.copies = copy_text;
        plan.facts.modules = modules.clone();
        census.modules = modules;
        Ok(())
    }

    fn read(
        manifest: &Value,
        plan: &Plan,
        map: &contract::SourceMap,
        app: &Path,
        assets: &mut BTreeMap<String, Vec<u8>>,
        resolve: &mut ResolveInput,
        app_bundle: Option<&mut exact_js_ts_build::AppBundleCache>,
    ) -> Result<Self, Refused> {
        let reached = contract::reached_module_slices(plan);
        let mut loaders = BTreeMap::new();
        let mut local_grants = BTreeSet::new();
        // The files and folders whose WebAssembly and worker the page's policy admits.
        let mut in_rust = Vec::new();
        let mut configs = BTreeMap::new();
        let mut modules = Self::default();
        let mut views: BTreeMap<String, (String, String)> = BTreeMap::new();
        let mut needs_auth_callback = false;

        for (index, row) in plan.modules.iter().enumerate() {
            let source = plan.str(plan.sources[row.source.0 as usize].name);
            modules.ops.insert(source.into(), index);
        }
        for row in &plan.views {
            let tag = plan.str(row.tag);
            let ext = page_name(plan.str(row.extension), plan.str(row.package));
            views.insert(tag.into(), (ext.into(), tag.into()));
        }

        let packages: BTreeMap<_, _> = plan
            .package_extensions()
            .into_iter()
            .map(|(ext, pkg)| match pkg {
                MEDIA_PROVIDER => (page_name(ext, pkg), media::PACKAGE_ID),
                _ => (page_name(ext, pkg), pkg),
            })
            .collect();
        let finder = plan
            .views
            .iter()
            .any(|v| plan.str(v.package) == MEDIA_PROVIDER);
        let local = packages.keys().any(|id| id.starts_with("local/"));

        // Standard streams share the typed resource path. Keeping them off the
        // serial command queue lets a stop call run during a subscription.
        let mut streams = serde_json::Map::new();
        for row in &plan.modules {
            if row.live && STREAMS.contains(&plan.str(row.package)) {
                let spec: Value =
                    serde_json::from_str(plan.str(row.substitute)).map_err(|e| e.to_string())?;
                let api = streams
                    .entry(plan.str(row.extension))
                    .or_insert_with(|| serde_json::json!({"streams": {}}));
                if let Some(name) = spec["streamItem"]["name"].as_str().filter(|_| local) {
                    let mut fields = spec["schemaShapes"][name].clone();
                    let record = fields
                        .as_object_mut()
                        .ok_or_else(|| format!("Missing stream shape {name}"))?;
                    for field in record.values_mut() {
                        // The runtime looks up a named type among the shapes. An enum is a string.
                        *field = match field["type"].as_str() {
                            Some(t) if t.starts_with("enum<") => {
                                serde_json::json!({"kind": "string"})
                            }
                            _ => field["wire"].take(),
                        };
                    }
                    api["types"][name] = fields;
                }
                api["streams"][plan.str(row.declared)] =
                    serde_json::json!([spec["streamItem"], spec["stream"]]);
            }
        }
        let mut own = Vec::new();
        let mut providers = Vec::new();
        for (ext, pkg) in packages {
            // An installed package can share a standard package's short name.
            let slug = match pkg.split_once('/') {
                Some(("@exact", name)) => name,
                Some((scope, _)) if scope.starts_with('@') => pkg,
                _ => ext,
            };
            if pkg.starts_with("local/") {
                own.push((ext, pkg));
            } else if pkg == exact_module_schema::local::browser::PACKAGE_ID {
                modules.browser = true;
                modules.needs_activation = true;
                continue;
            } else if pkg == NOTIFICATIONS {
                let has = |slice: &str| reached.iter().any(|(p, s)| p == pkg && s == slice);
                let others = ["local", "push", "events"].into_iter().any(has);
                let mut entry = "exact-pkg/notifications/notifications.mjs";
                if has("local") {
                    let local = include_bytes!(
                        "../../modules/packages/notifications/web/notifications.mjs"
                    );
                    assets.insert(entry.into(), local.to_vec());
                }
                if has("push") {
                    let worker =
                        include_bytes!("../../modules/packages/notifications/web/push-worker.js");
                    assets.insert(PUSH_WORKER.into(), worker.to_vec());
                }
                if has("push") || has("events") {
                    entry = "exact-pkg/notifications/push.mjs";
                    let mut source =
                        include_str!("../../modules/packages/notifications/web/push.mjs")
                            .to_owned();
                    for slice in ["local", "push", "events"] {
                        source = select_template(&source, slice, has(slice));
                    }
                    assets.insert(entry.into(), source.into_bytes());
                }
                if has("badge") {
                    let badge =
                        include_bytes!("../../modules/packages/notifications/web/badge.mjs");
                    assets.insert("exact-pkg/notifications/badge.mjs".into(), badge.to_vec());
                    if others {
                        let join = format!("import {{implementation as badge}} from \"./badge.mjs\";\nimport {{implementation as rest}} from \"./{}\";\nexport const implementation = context => ({{...rest(context), ...badge()}});\n", &entry["exact-pkg/notifications/".len()..]);
                        assets.insert("exact-pkg/notifications/both.mjs".into(), join.into_bytes());
                    }
                    entry = if others {
                        "exact-pkg/notifications/both.mjs"
                    } else {
                        "exact-pkg/notifications/badge.mjs"
                    };
                }
                loaders.insert(ext.to_owned(), entry.into());
            } else if let Some(&(_, files)) = BETA.iter().find(|(name, _)| *name == slug) {
                let mut slices = reached.iter().filter(|(name, _)| name == pkg);
                let single = match (slices.next(), slices.next()) {
                    (Some((_, slice)), None) => files[1..].iter().find(|(name, _)| name == slice),
                    _ => None,
                };
                let files = single.map_or(files, std::slice::from_ref);
                let path = |name: &str| format!("exact-pkg/{slug}/{name}.mjs");
                let live = |name| {
                    streams
                        .get(ext)
                        .is_some_and(|s| !s["streams"][name].is_null())
                };
                let calls = |name: &str| {
                    let mut rows = plan.modules.iter();
                    rows.any(|m| plan.str(m.package) == pkg && plan.str(m.declared) == name)
                };
                for &(name, bytes) in files {
                    let bytes = if pkg == media::PACKAGE_ID {
                        if name == media::PLAYBACK && !live(media::PLAYBACK_LEVEL) {
                            continue;
                        }
                        let source = std::str::from_utf8(bytes).unwrap();
                        let source = select_template(source, "levels", live(media::LEVEL));
                        let source = select_template(&source, "finder", finder);
                        select_template(&source, "playback", live(media::PLAYBACK_LEVEL))
                            .into_bytes()
                    } else if pkg == exact_module_schema::local::passkeys::PACKAGE_ID {
                        use exact_module_schema::local::passkeys;
                        let source = std::str::from_utf8(bytes).unwrap();
                        let source =
                            select_template(source, passkeys::SUPPORT, calls(passkeys::SUPPORTED));
                        let core = passkeys::CALLS.iter().any(|name| calls(name));
                        let source = select_template(
                            &source,
                            "immediate",
                            exact_module_schema::local::immediate_passkeys(plan),
                        );
                        let source = select_template(&source, passkeys::CORE, core);
                        let source =
                            select_template(&source, passkeys::DETAILS, calls(passkeys::SIGNAL));
                        select_template(&source, passkeys::CAPABILITIES, calls(passkeys::PROBE))
                            .into_bytes()
                    } else if pkg == CLIPBOARD {
                        let (html, link) = (calls(WRITE_HTML), calls(WRITE_URL));
                        let source = std::str::from_utf8(bytes).unwrap();
                        let source = select_template(source, "markup", html || link);
                        let source = select_template(&source, "html", html);
                        let source = select_template(&source, "link", link);
                        select_template(&source, "image", calls(WRITE_IMAGE)).into_bytes()
                    } else {
                        bytes.to_vec()
                    };
                    assets.insert(path(name), bytes);
                }
                if finder && pkg == media::PACKAGE_ID {
                    let view = include_bytes!("../../modules/packages/media/web/viewfinder.mjs");
                    assets.insert(path("viewfinder"), view.to_vec());
                }
                loaders.insert(ext.to_owned(), path(files[0].0));
                if matches!(slug, "auth-session" | "oauth") {
                    needs_auth_callback = true;
                }
            } else if let Some(entry_path) = resolve_interface_provider(plan, map, app, ext, pkg)? {
                let bytes = std::fs::read(&entry_path).map_err(|e| {
                    format!("Package {pkg} web provider {}: {e}", entry_path.display())
                })?;
                let emitted = format!("exact-pkg/{ext}.mjs");
                assets.insert(emitted.clone(), bytes);
                providers.push(emitted.clone());
                loaders.insert(ext.to_owned(), emitted);
            } else {
                return Err(
                    format!("Package {pkg} ({ext}) has no web implementation available").into(),
                );
            }
            let config_id = if pkg == MAPS_PROVIDER { MAPS } else { pkg };
            if let Some(cfg) = map.web_module_config(plan, config_id)? {
                configs.insert(ext.to_owned(), cfg);
            }
        }

        let trusted = app_sources(manifest);
        let file_drop = plan.view_nodes().any(|(_, node)| {
            crate::events::drops::DropTokens::on(plan, &node).files
                && node.handlers.iter().map(|h| plan.handler(h)).any(|h| {
                    h.event == EventKind::Drop && plan.action(h.action).params.len > h.args.len
                })
        });
        let file_paste = plan.view_handlers().any(|h| plan.reads_paste_files(&h));
        let mut inputs = plan
            .view_nodes()
            .filter(|(site, node)| is_file_input(plan, *site, node))
            .peekable();
        let file_picker = file_drop || file_paste || trusted && inputs.peek().is_some();
        let file_input = trusted
            && inputs.any(|(_, node)| {
                plan.events(&node)
                    .any(|event| matches!(event, EventKind::Input | EventKind::Change))
            });

        let shares_files = trusted && crate::outbound::shares_files(plan);
        let shows_file = trusted && crate::outbound::shows_file(plan);
        let saves_file = trusted && crate::commands::saves_file(plan);

        let account = crate::admission::auth::declared(plan);
        let mut account_named = false;
        let needs_app = if account {
            shares_files
                || shows_file
                || saves_file
                || trusted && (file_picker || !crate::app_data::source_names(plan).is_empty())
        } else {
            manifest.get("modules").is_some()
        };
        if let Some(entry_rel) = app_web_entry(app) {
            let app_tags: BTreeSet<_> = plan
                .nodes
                .iter()
                .filter_map(|node| native_view_tag(plan, &node))
                .filter(|tag| !views.contains_key(*tag))
                .collect();
            if !app_tags.is_empty() || needs_app {
                bundle_app_web_dir(app, assets)?;
                if account {
                    let files = assets.iter().filter_map(|(path, bytes)| {
                        Some((path.strip_prefix("exact-app-modules/")?, bytes.as_slice()))
                    });
                    let tools = crate::app_data::types::required(app)?;
                    let entry = exact_js_ts_build::account_esm(&tools, entry_rel, files, None)?;
                    assets.insert(format!("exact-app-modules/{entry_rel}"), entry);
                }
                loaders.insert("app".to_owned(), format!("exact-app-modules/{entry_rel}"));
                for tag in app_tags {
                    views.insert(tag.to_owned(), ("app".to_owned(), tag.to_owned()));
                }
            }
        } else if trusted && app.join("app.ts").is_file() {
            let (text, names) = crate::app_data::types::signatures(plan, map)?;
            if file_picker || shares_files || shows_file || saves_file || !names.is_empty() {
                account_named = account;
                let handlers: Vec<_> = [
                    (file_picker, "pickFiles"),
                    (saves_file, "saveFile"),
                    (shares_files || shows_file, "shareFiles"),
                ]
                .into_iter()
                .filter_map(|(used, name)| used.then_some(name))
                .collect();
                let watched = std::cell::RefCell::new(&mut *resolve);
                let observe = |path: &Path| {
                    let _ = (watched.borrow_mut())(path);
                };
                let package = manifest["rust"]["module"]["package"].as_str();
                let mut rust = package.map(|package| {
                    |names: &[String]| rust_module::build(app, package, plan, names, observe)
                });
                let files = exact_js_ts_build::bundle_app_sources(
                    &crate::app_data::types::required(app)?,
                    app,
                    &plan.app_id,
                    &map.app_settings()?,
                    map.api_bases(),
                    &text,
                    &names,
                    &handlers,
                    account,
                    rust.as_mut().map(|build| build as RustBuild<'_>),
                    app_bundle,
                    observe,
                )
                .map_err(|e| Refused::build(e, |e| format!("app.ts [{}]: {e}", e.code())))?;
                if files.contains_key("exact-rust.wasm") {
                    modules.workers.verified = true;
                    in_rust.push(format!("{APP_FILES}exact-rust.wasm"));
                    // The entry starts the worker of the Rust sources. The policy refuses one that
                    // the app starts from an address, there or in another file.
                    let index = String::from_utf8_lossy(&files["index.mjs"]);
                    if index.matches("Worker").count() == 1 {
                        in_rust.push(format!("{APP_FILES}index.mjs"));
                    }
                }
                for (name, bytes) in files {
                    assets.insert(format!("exact-app-modules/{name}"), bytes);
                }
                loaders.insert("app".into(), "exact-app-modules/index.mjs".into());
            }
        }

        // A provider can address the files published above, so its own digest covers theirs.
        for (ext, pkg) in own {
            let bundle = local::bundle(plan, app, pkg, &mut views, assets, &mut local_grants)?;
            modules.needs_activation |= bundle.needs_activation;
            let free = bundle.press_free.into_iter();
            modules
                .press_free
                .extend(free.map(|op| (ext.to_owned(), op)));
            modules.workers.own |= bundle.workers;
            if bundle.runs_wasm {
                modules.workers.verified = true;
                in_rust.push(format!(
                    "exact-pkg/local/{}/",
                    exact_module_schema::local::slug(pkg)?
                ));
            }
            if !bundle.split.is_empty() {
                modules.split.insert(ext.to_owned(), bundle.split);
            }
            loaders.insert(ext.to_owned(), bundle.path);
        }

        let app_sources = trusted && loaders.contains_key("app");
        if file_drop && !app_sources {
            return Err(
                "a drop action taking DragEvent needs an app-sources web module with pickFiles"
                    .into(),
            );
        }
        if file_paste && !app_sources {
            return Err(
                "a paste action reading `files` needs an app-sources web module with pickFiles"
                    .into(),
            );
        }
        if loaders.is_empty() {
            return Ok(modules);
        }

        let files = assets.contains_key("exact-pkg/media/audio.mjs");
        let has_streams = !streams.is_empty();
        let reads_a_player = !streams
            .values()
            .all(|api| api["streams"][media::PLAYBACK_LEVEL].is_null());
        let mut runtime = select_template(include_str!("modules.js"), "streams", has_streams);
        // `answers` stands inside `local`, so it is chosen first.
        runtime = select_template(&runtime, "answers", command_answers(plan));
        runtime = select_template(&runtime, "local", local)
            .replace("/*pinned*/\n", &split::pinned(!modules.split.is_empty()));
        runtime = select_template(&runtime, "keyed", reads_a_player);
        runtime = select_template(&runtime, "finder", finder);
        runtime = select_template(&runtime, "typed", local || has_streams);
        if has_streams {
            runtime = runtime.replace(
                "const standardStreams = {};",
                &format!("const standardStreams = {};", Value::Object(streams)),
            );
        }
        runtime = select_template(&runtime, "files", files);
        let clipboard = waits(&loaders, "clipboard");
        runtime = select_template(&runtime, "write-queue", account && clipboard);
        let reads = clipboard
            && plan.modules.iter().any(|row| {
                row_name(plan, row) == "clipboard" && plan.str(row.declared) == "readText"
            });
        let waits: Vec<_> = WAITS
            .into_iter()
            .filter(|name| waits(&loaders, name))
            .map(|name| format!("extension === \"{name}\""))
            .collect();
        runtime = select_template(&runtime, "waits", !waits.is_empty())
            .replace("extension === \"location\"", &waits.join(" || "));
        runtime = select_template(&runtime, "reads", reads);
        runtime = select_template(&runtime, "named", account_named);
        runtime = select_template(&runtime, "login", account);
        let inert = crate::control::Inert::for_plan(plan);
        let modal = inert != crate::control::Inert::Ancestors;
        runtime = select_template(&runtime, "modal", modal);
        let runtime = inert.guard(&runtime).into_owned().into_bytes();
        let host = format!("exact-modules.{}.mjs", digest([("", &*runtime)]));
        assets.insert(host.clone(), runtime);
        if needs_auth_callback {
            assets.insert(
                ".exact/auth/callback".into(),
                include_bytes!("../../modules/web/auth-callback.html").to_vec(),
            );
            assets.insert(
                ".exact/auth/callback.js".into(),
                include_bytes!("../../modules/web/auth-callback.js").to_vec(),
            );
        }

        // Legacy and standard providers consume the application's grant list.
        // A publication with only typed local providers needs their subset.
        let app_grants = loaders.keys().any(|id| !id.starts_with("local/"));
        let grants = grant_lines(manifest)
            .filter(|line| {
                app_grants
                    || line
                        .split_whitespace()
                        .next()
                        .is_some_and(|name| local_grants.contains(name))
            })
            .collect::<Vec<_>>()
            .join("\n");

        // The packages of the SDK run under the policy. Without an entry of the app's own, its
        // files are the workers of a provider, which the page's policy does not govern.
        let workers = modules.workers;
        let beyond_policy = assets.iter().any(|(path, js)| {
            let page = path.starts_with("exact-pkg/local/") && !split::generated(path)
                || providers.contains(path)
                || path.starts_with(APP_FILES) && loaders.contains_key("app");
            let verified = in_rust.iter().any(|at| path.starts_with(at));
            page && beyond_policy(
                path,
                js,
                crate::chunk_api::Workers {
                    verified,
                    ..workers
                },
            )
        });
        Ok(Self {
            host,
            beyond_policy,
            account_sources: account,
            app_sources,
            file_picker: file_picker && app_sources,
            file_input,
            shares_files: shares_files && app_sources,
            shows_file: shows_file && app_sources,
            file_drop,
            file_paste,
            loaders,
            configs,
            grants,
            views,
            ..modules
        })
    }

    /// Two apps can share an origin, and a page can outlive its release. Give each script an
    /// address that changes with its bytes. Files that import one another move together.
    pub(crate) fn address(&mut self, assets: &mut BTreeMap<String, Vec<u8>>) {
        let mut moved = BTreeMap::new();
        for path in self.loaders.values_mut() {
            // A local package has its digest already.
            if path.starts_with("exact-pkg/local/") {
                continue;
            }
            let (directory, file) = path.rsplit_once('/').unwrap();
            let to = moved
                .entry(format!("{directory}/"))
                .or_insert_with_key(|from| move_directory(assets, from));
            *path = format!("{to}{file}");
        }
        // Without an entry of its own, `modules/web` can still hold files that a provider names.
        if !moved.contains_key(APP_FILES) && assets.keys().any(|name| name.starts_with(APP_FILES)) {
            move_directory(assets, APP_FILES);
        }
    }

    /// The app's web module, the entries of its packages and the scripts that they import
    /// statically, by their published paths.
    pub(crate) fn opening_scripts(&self, files: &BTreeMap<String, Vec<u8>>) -> BTreeSet<String> {
        let mut found = BTreeSet::new();
        // No setting can name a file under `exact-pkg/local/`.
        let entries = self.loaders.values();
        let entries = entries.filter(|path| !path.starts_with("exact-pkg/local/"));
        let mut left: Vec<String> = entries.cloned().collect();
        while let Some(path) = left.pop() {
            let source = files.get(&path).map(|bytes| String::from_utf8_lossy(bytes));
            let Some(source) = source.filter(|_| found.insert(path.clone())) else {
                continue;
            };
            let allocator = oxc_allocator::Allocator::default();
            let mjs = oxc_span::SourceType::mjs();
            let parsed = oxc_parser::Parser::new(&allocator, &source, mjs).parse();
            for name in parsed.module_record.requested_modules.keys() {
                let name = name.split(['?', '#']).next().unwrap_or_default();
                let mut at: Vec<_> = path.split('/').collect();
                at.pop();
                for part in name.split('/') {
                    match part {
                        "." => {}
                        ".." => drop(at.pop()),
                        part => at.push(part),
                    }
                }
                left.push(at.join("/"));
            }
        }
        found
    }

    pub(crate) fn admits_view(&self, plan: &Plan, node: &NodesRow) -> bool {
        self.view_tag(plan, node).is_some()
    }

    pub(crate) fn view_tag<'a>(&self, plan: &'a Plan, node: &NodesRow) -> Option<&'a str> {
        self.enabled().then_some(())?;
        native_view_tag(plan, node).filter(|tag| self.views.contains_key(*tag))
    }

    pub(crate) fn has_operation(&self, source: &str) -> bool {
        self.ops.contains_key(source)
    }

    /// Only typed reads and sends use the ESM carrier. Bare commands stay on
    /// the command path and do not pull data or mutation code into the page.
    pub(crate) fn data_operations(&self, plan: &Plan) -> BTreeSet<String> {
        if self.ops.is_empty() {
            return BTreeSet::new();
        }
        let bytes = plan.code_bytes();
        let sends = exact_plan::bytecode::instructions(&bytes)
            .filter_map(Result::ok)
            .filter(|i| i.op == Opcode::Send)
            .map(|i| StrId(i.args[1] as u32));
        plan.resources
            .iter()
            .map(|r| r.source)
            .chain(sends)
            .map(|id| plan.str(id))
            .filter(|name| self.has_operation(name) && !self.uses_module_request(plan, name))
            .map(str::to_owned)
            .collect()
    }

    pub(crate) fn uses_module_request(&self, plan: &Plan, name: &str) -> bool {
        self.ops.get(name).is_some_and(|&i| {
            let row = &plan.modules[i];
            let package = plan.str(row.package);
            package.starts_with("local/")
                || package == exact_module_schema::local::browser::PACKAGE_ID
                || package == exact_module_schema::local::contacts::PACKAGE_ID
                || package == exact_module_schema::local::location::PACKAGE_ID
                || package == exact_module_schema::local::passkeys::PACKAGE_ID
                || row.live && STREAMS.contains(&package)
        })
    }

    pub(crate) fn has_command(&self, name: &str) -> bool {
        self.has_operation(name)
    }

    pub(crate) fn command(
        &self,
        plan: &Plan,
        name: &str,
        args: &[String],
    ) -> Result<Option<String>, String> {
        self.call(plan, name, args)
    }

    pub(crate) fn call(
        &self,
        plan: &Plan,
        name: &str,
        args: &[String],
    ) -> Result<Option<String>, String> {
        let Some(&index) = self.ops.get(name) else {
            return Ok(None);
        };
        let row = &plan.modules[index];
        if crate::media::is_level(plan, row) {
            // The options are one tuple, here of the `id` alone.
            let id = args
                .first()
                .and_then(|a| a.strip_prefix('[')?.strip_suffix(']'));
            crate::media::level_target(plan, id.unwrap_or_default())?;
        }
        let values = crate::app_data::esm::source_arguments(plan, name, args)?;
        let command = serde_json::from_str::<Value>(plan.str(row.substitute))
            .ok()
            .and_then(|doc| doc.get("viewCommand").cloned())
            .map(|v| format!(",{}", crate::sanitize::escape_inline_script(&v.to_string())))
            .unwrap_or_default();
        Ok(Some(format!(
            "{},{},[{values}]{command}",
            quote(row_name(plan, row)),
            quote(plan.str(row.declared)),
        )))
    }
}

// These mounts, loaders and callbacks outlive the source instance at a fence.
// Check every selected provider, including event-only packages and implicit grants.
fn check_account_providers(
    plan: &Plan,
    map: &contract::SourceMap,
    app: &Path,
    manifest: &Value,
) -> Result<(), Box<exact_diag::Diagnostic>> {
    use crate::diagnostic::{refusal, STATIC};
    for (site, node) in plan.nodes.iter().enumerate() {
        let view =
            native_view_tag(plan, &node).or_else(|| plan.facts.worlds.surface_name(plan, &node));
        if let Some(tag) = view {
            let mut error = refusal(
                STATIC,
                format!("The view `{tag}` is not supported beside account operations"),
                "Use built-in Contract elements on the account page",
            );
            error.range = crate::provenance::range(map, site, app).ok();
            return Err(error.into());
        }
    }
    let unsupported = |what: String, key: &str, fix: &str| {
        let mut error = refusal(
            STATIC,
            format!("{what} is not supported beside account operations"),
            fix,
        );
        error.range = map.admitted_manifest().and_then(|(_, bytes)| {
            let text = std::str::from_utf8(bytes).ok()?;
            let start = text.find(key)?;
            Some(exact_diag::Range::in_text(
                "app.json",
                text,
                start,
                start + key.len(),
            ))
        });
        Box::new(error)
    };
    for name in plan.package_extensions().into_values() {
        if name == CLIPBOARD {
            for row in plan
                .modules
                .iter()
                .filter(|row| plan.str(row.package) == CLIPBOARD)
            {
                let operation = plan.str(row.declared);
                if !matches!(operation, WRITE_TEXT | WRITE_HTML) {
                    return Err(unsupported(
                        format!("The operation `{operation}` of `{name}`"),
                        name,
                        "Use only writeText or writeHtml from this package on the account page",
                    ));
                }
            }
            continue;
        }
        return Err(unsupported(
            format!("The package `{name}`"),
            name,
            "Remove this provider and its calls from the account page",
        ));
    }
    if app_sources(manifest) {
        let explicit = app_web_entry(app).is_some();
        for name in crate::app_data::source_names(plan) {
            if name == "then" {
                return Err(unsupported(
                    "The trusted source `then`".into(),
                    "app-sources",
                    "Rename the source so resolving the module promise cannot call it",
                ));
            }
            if explicit && matches!(name.as_str(), "destroy" | "dispose") {
                return Err(unsupported(
                    format!("The modules/web source `{name}`"),
                    "app-sources",
                    "Rename the source so it cannot run as a cleanup hook when the login ends",
                ));
            }
        }
    }
    Ok(())
}

pub(crate) fn grant_lines(manifest: &Value) -> impl Iterator<Item = &str> {
    manifest
        .get("grants")
        .and_then(Value::as_array)
        .into_iter()
        .flatten()
        .filter_map(Value::as_str)
}

fn resolve_interface_provider(
    plan: &exact_plan::Plan,
    map: &contract::SourceMap,
    app: &Path,
    ext: &str,
    pkg: &str,
) -> Result<Option<PathBuf>, String> {
    let Ok(admitted) = contract::Manifest::read(app) else {
        return Ok(None);
    };
    let bindings = contract::web_package_bindings(plan, map, &admitted);
    let provider = &bindings[ext]["provider"];
    let (Some(file), Some(js)) = (
        provider["file"].as_str(),
        provider["declaration"]["sources"]["javascript"][0].as_str(),
    ) else {
        return Ok(None);
    };
    let resolved = Path::new(file)
        .parent()
        .ok_or_else(|| format!("Package {pkg} provider path invalid"))?
        .join(js);
    Ok(Some(resolved))
}

/// Whether the app sends a view command that answers. Its reply names a target that is gone.
pub(crate) fn command_answers(plan: &exact_plan::Plan) -> bool {
    plan.modules.iter().any(|row| {
        let substitute = serde_json::from_str::<Value>(plan.str(row.substitute));
        substitute.is_ok_and(|doc| doc["viewCommand"].is_object() && doc["effect"] != true)
    })
}

pub(crate) fn resource(plan: &Plan, row: &ResourcesRow) -> bool {
    plan.facts
        .modules
        .uses_module_request(plan, plan.str(row.source))
}

/// Whether the app loads the standard package of this name.
fn waits(loaders: &BTreeMap<String, String>, extension: &str) -> bool {
    let standard = format!("exact-pkg/{extension}/");
    loaders
        .get(extension)
        .is_some_and(|path| path.starts_with(&standard))
}

pub(crate) fn is_file_input(plan: &Plan, site: usize, node: &NodesRow) -> bool {
    node.node_type == NodeType::Control as u8
        && props::literal(plan, site, PropId::Type).as_deref() == Some("file")
}

/// Whether a drop that reaches no action must send `dragleave` to its target.
fn marks_drop(plan: &Plan) -> bool {
    plan.handlers
        .iter()
        .any(|h| h.event == EventKind::Dragleave)
}

pub(crate) fn handler(
    plan: &Plan,
    h: &exact_plan::HandlersRow,
    event: crate::events::Lowered,
    handler: String,
) -> Result<String, String> {
    use crate::events::Carried;
    if plan.action(h.action).params.len > h.args.len {
        match event.carried {
            Carried::Files => return Ok(format!("fileChange({handler})")),
            Carried::Drag(tokens) => {
                let marks = marks_drop(plan);
                return Ok(match (tokens.files, tokens.text) {
                    (true, false) if marks => format!("fileDrop({handler})"),
                    (true, false) => format!("fileChange({handler},readDrop)"),
                    (true, true) if marks => format!("textDrop({handler},fileDrop)"),
                    (true, true) => format!("textDrop({handler},h=>fileChange(h,readDrop))"),
                    (false, _) => format!("textDrop({handler})"),
                });
            }
            Carried::Paste(_) if plan.reads_paste_files(h) => {
                return Ok(format!("filePaste({handler})"))
            }
            _ => {}
        }
    }
    local::handler(plan, h, handler)
}

pub(crate) fn runtime(plan: &Plan, census: &crate::census::Census) -> String {
    if !plan.facts.modules.enabled() {
        return String::new();
    }
    let m = &plan.facts.modules;
    // A popup must open in the press handler, even before the module host downloads.
    let mut init = optional(m.browser, || {
        let source = include_str!("../../modules/packages/in-app-browser/web/in-app-browser.mjs")
            .strip_prefix("export ")
            .unwrap();
        let adapter = crate::sanitize::escape_inline_script(&crate::events::compact_script(source));
        format!("const $browser=({adapter})({{root:r}});")
    });
    let host = !m.loaders.is_empty();
    let mut sample = String::from("v=>moduleSample(entry,v)");
    if plan.timers.iter().any(|t| t.change && t.interval_ms == 0) {
        let ordered = stream_tests(plan, |row| exact_core_plan::lossless_stream(plan, row));
        if !ordered.is_empty() {
            let limit = exact_plan_analysis::TIMER_FIRE_LIMIT;
            let ordered = ordered.join("||");
            // A provider can yield its whole burst before the browser runs a zero-delay timeout.
            let drain = include_str!("lossless-changes.js");
            sample = format!(
                "v=>{{moduleSample(entry,v);if({ordered}){{const limit={limit};{drain}}}}}"
            );
        }
    }
    let mounted = format!("$modReady.then(h=>h.call(ext,op,args,signal,command,{sample}))");
    let direct = "$browser[op](args[0],signal)";
    let (call, stop) = match (m.browser, host) {
        (true, true) => (
            format!("(ext==='{BROWSER}'?{direct}:{mounted})"),
            "{$browser.destroy();$modHost?.destroy();}",
        ),
        (true, false) => (direct.into(), "$browser.destroy();"),
        _ => (mounted, "$modHost?.destroy();"),
    };
    let call = crate::test_hooks::operation_call(plan, "ext", "args", call, "entry");
    let gone = pick(command_answers(plan), "e?.cause==='targetGone'?e.cause:");
    if host {
        init.push_str(&module_host(plan, census));
    }
    let shared = shared_streams(plan);
    let share = optional(!shared.is_empty(), || {
        let fails = crate::media::reads_level(plan);
        let source = select_template(include_str!("shared-streams.js"), "fails", fails);
        init.push_str(&crate::events::compact_script(&source));
        let open = "$modReady.then(h=>h.call(ext,op,args,signal,command,take))".into();
        // A test can answer the call while any of its readers waits.
        let entry = "{capability,live:()=>!signal.aborted}";
        let open = crate::test_hooks::operation_call(plan, "ext", "args", open, entry);
        format!(
            "if({})return moduleShare(entry,(signal,take)=>{open});",
            shared.join("||")
        )
    });
    let [key, sent] = if plan.has_send_keys() {
        ["key,", ",key"]
    } else {
        [""; 2]
    };
    format!(
        "{init}const moduleCode=(e,code=e?.code)=>{gone}typeof code==='string'&&/^[!-~]{{1,64}}$/.test(code)?code:'refused';\
        function moduleRefuse(entry,e){{let code='refused',message='module failure';try{{code=moduleCode(e);message=String(e?.message??e);}}catch{{}}complete(entry.capability,{{kind:'Refused',code,message}});}}\
        function moduleSend({key}idx,ext,op,args,command){{send(idx,[ext,op,command],args{sent});}}\
        function moduleStart(entry){{const {{module:[ext,op,command],args}}=entry.request,{{capability}}=entry;const signal=(entry.controller??=new AbortController()).signal;{share}\
        {call}.then(v=>{{if(!signal.aborted)complete(capability,{{status:200,body:JSON.stringify(v??null)}});}}).catch(e=>{{if(!signal.aborted)moduleRefuse(entry,e);}});}}\
        addEventListener('pagehide',e=>{{if(!e.persisted){stop}}});"
    )
}

/// A test for each stream that several resources read, so that they share the calls they have in
/// common.
fn shared_streams(plan: &Plan) -> Vec<String> {
    stream_tests(plan, |row| {
        let source = plan.sources[row.source.0 as usize].name;
        let readers = plan.resources.iter().filter(|r| r.source == source);
        exact_core_plan::shares_stream(plan, row) && readers.count() > 1
    })
}

fn stream_tests(plan: &Plan, read: impl Fn(&exact_plan::ModulesRow) -> bool) -> Vec<String> {
    let test = |row: &exact_plan::ModulesRow| {
        let (ext, op) = (plan.str(row.extension), plan.str(row.declared));
        format!("ext==={}&&op==={}", quote(ext), quote(op))
    };
    plan.modules
        .iter()
        .filter(|row| read(row))
        .map(test)
        .collect()
}

/// Keep the resources that a turn refreshes until it sends their requests. The gates empty
/// `forced`, and a gate that opens again asks as a refresh does.
pub(crate) fn note_refreshes(plan: &Plan, runtime: String) -> String {
    if !plan.facts.modules.enabled() || shared_streams(plan).is_empty() {
        return runtime;
    }
    let gates = crate::resource::sources::gate_call(&runtime);
    runtime.replace(gates, &format!("moduleRefreshed=new Set(forced);{gates}"))
}

/// Where a page finds a published file. Every page of a `standalone` app with routes has the root.
fn address(plan: &Plan, file: &str, standalone: bool) -> String {
    let routed = standalone && !plan.routes.is_empty();
    format!("{}{file}", if routed { "/" } else { "./" })
}

/// The address of the module that loads the others, in an app that has one.
pub(crate) fn host_address(plan: &Plan) -> Option<String> {
    let modules = &plan.facts.modules;
    let used = modules.enabled() && !modules.host.is_empty();
    used.then(|| address(plan, &modules.host, true))
}

fn module_host(plan: &Plan, census: &crate::census::Census) -> String {
    let m = &plan.facts.modules;
    let standalone = census.embed.is_none() && census.fragment.is_none();
    let import = |file: &str| quote(&address(plan, file, standalone));
    let bound = crate::resource::comma(m.loaders.iter().map(|(ext, path)| {
        if let Some(batches) = m.split.get(ext) {
            let batches = batches.iter().map(|files| {
                let files = files
                    .iter()
                    .map(|(path, integrity)| format!("[{},'{integrity}']", import(path)));
                format!("[{}]", crate::resource::comma(files))
            });
            let batches = crate::resource::comma(batches);
            format!("{}:()=>m.pinnedAll([{batches}])", quote(ext))
        } else if let Some(asset) = path.strip_prefix("exact-pkg/local/") {
            use base64::Engine;
            let hex = asset.rsplit('/').next().unwrap().trim_end_matches(".mjs");
            let bytes = (0..hex.len())
                .step_by(2)
                .map(|i| u8::from_str_radix(&hex[i..i + 2], 16).unwrap())
                .collect::<Vec<_>>();
            let sri = base64::engine::general_purpose::STANDARD.encode(bytes);
            format!("{}:()=>pinned({},'sha256-{sri}')", quote(ext), import(path))
        } else {
            format!("{}:()=>import({})", quote(ext), import(path))
        }
    }));
    let mut configs = m.configs.clone();
    for name in crate::assets::map_images(plan) {
        let (extension, _) = &m.views["exact-map"];
        let urls = &mut configs.entry(extension.clone()).or_default()["images"];
        urls[&name] = crate::assets::url_for(plan, &name).as_ref().into();
    }
    if copies_pictures(plan) && !plan.facts.asset_urls.is_empty() {
        let urls = plan.facts.asset_urls.iter();
        let urls: Value = urls
            .filter(|(name, _)| crate::assets::picture(name).is_some())
            .map(|(name, url)| (name.clone(), format!("/{url}")))
            .collect();
        configs.entry("clipboard".into()).or_default()["images"] = urls;
    }
    let configs = crate::sanitize::escape_inline_script(
        &serde_json::to_string(&configs).unwrap_or_else(|_| "{}".into()),
    );
    let views = crate::sanitize::escape_inline_script(
        &serde_json::to_string(&m.views).unwrap_or_else(|_| "{}".into()),
    );
    let grants = quote(&m.grants);
    let host_url = import(&m.host);
    let picker = optional(m.file_input || m.file_drop || m.file_paste, || {
        let folder = m.file_input && exact_core_plan::folder_input(plan);
        let warn = m.file_input && plan.facts.development && exact_core_plan::computed_accept(plan);
        let mut picker = include_str!("file-picker.js").to_owned();
        for (name, on) in [
            ("warn", warn),
            ("folder", folder),
            ("kinds", folder || warn),
            ("input", m.file_input),
        ] {
            picker = select_template(&picker, name, on);
        }
        let picker = select_template(&picker, "drag", m.file_drop && marks_drop(plan));
        let picker = select_template(&picker, "paste", m.file_paste);
        crate::events::compact_script(&select_template(&picker, "login", m.account_sources))
    });
    let login = pick(m.account_sources, ",login:accountSource");
    let command = if m.account_sources {
        "function moduleCommand([ext,op,args]){const gen=accountGen;if(accountHold)return;\
        $modReady.then(h=>gen===accountGen&&h?.command(ext,op,args)).catch(e=>e?.quiet||console.error('exact: '+op+' did nothing.',e));}"
    } else {
        "function moduleCommand([ext,op,args]){$modReady.then(h=>h?.command(ext,op,args)).catch(e=>e?.quiet||console.error('exact: '+op+' did nothing.',e));}"
    };
    // Only hand the host a view we asked it to mount. It walks the view’s children itself.
    let view_helpers = pick(m.has_views(), "function $modDispatch(node,name,payload){const h=node._modEvents?.[name];if(h){const args=h.moduleArgs?$modHost.decode(payload,h.moduleArgs,name):null;if(h.moduleArgs&&!args)return;h({args,target:node,key:payload,data:payload,value:payload,payload,type:name==='hover'?(payload?'pointerenter':'pointerleave'):name,/*cancel{*/preventDefault(){},/*}else{*//*}cancel*/stopPropagation(){}});}}\
        function $modMountView(node,spec){if(!spec)return;const [tag,props]=spec;node._modSpec=spec;const emit=(n,p)=>$modDispatch(node,n,p);if($modHost){$modHost.mountView(node,tag,props,emit);}else{$modReady.then(h=>{if(!hidden&&node.isConnected&&node._modSpec)h.mountView(node,node._modSpec[0],node._modSpec[1],emit);},()=>{});}}\
        function $modUnmountView(node){if(node._modSpec){delete node._modSpec;$modHost?.unmountView(node);}if(node.children)for(const c of node.children)$modUnmountView(c);}");
    let cancel = crate::commands::reaches_command(plan, "preventDefault");
    let view_helpers = select_template(view_helpers, "cancel", cancel);
    // `playbackLevel` goes on after a failure, which comes as an error in place of a value.
    let sample = select_template(
        "const /*fails{*/fault=v instanceof Error,value=fault?row.value:/*}else{*/value=/*}fails*/row.decode(v);\
        if(turn(()=>{row.value=value;row.pending=false;row.failed=/*fails{*/fault/*}else{*/false/*}fails*/;row.failure=/*fails{*/fault?[moduleCode(v),v.message,'']:/*}else{*//*}fails*/null;})!=='Accepted')throw Error('module sample refused');/*fails{*/LOG/*}else{*//*}fails*/}",
        "fails",
        crate::media::reads_level(plan),
    );
    // This failure does not pass the log of `wire_unhandled_failure_log`.
    let log = optional(plan.facts.development, || {
        let read = crate::resource::comma(&crate::resource::sources::failures(plan).head);
        format!("if(fault&&![{read}].includes(row.family??entry.resource))console.error('exact: unhandled resource failure ['+moduleCode(v)+'] '+v.message);")
    });
    let sample = sample.replace("LOG", &log);
    // Start the import after the session script returns. Otherwise V8 can reparse
    // that script to find the source positions of the callers on the stack.
    format!(
        "let $modHost=null;const $modReady=Promise.resolve().then(()=>import({host_url})).then(m=>{{const pinned=m.pinned;$modHost=m.modules({{}},{{{bound}}},{views},{{}},{{configs:{configs},grants:{grants}{login}}});$modHost(r);return $modHost;}});\
        {command}\
        function moduleRequest(ext,op,args){{return {{module:[ext,op],args}};}}\
        function moduleSample(entry,v){{const row=resources[entry.resource];if(hidden||entry.status!=='Pending'||row?.active!==entry)throw Error('module-cancelled');\
        {sample}{view_helpers}{picker}"
    )
}

pub(crate) fn native_view_tag<'a>(plan: &'a exact_plan::Plan, node: &NodesRow) -> Option<&'a str> {
    use exact_plan::BindingKind;
    (node.node_type == NodeType::NativeView as u8).then_some(())?;
    crate::plan::bindings(plan, node)
        .filter(|b| b.kind == BindingKind::Prop && b.id == PropId::NativeViewModuleName as u16)
        .find_map(|b| crate::plan::literal_string(plan, b.expr))
}

fn app_web_entry(app: &Path) -> Option<&'static str> {
    let dir = app.join("modules/web");
    ["index.mjs", "index.js"]
        .into_iter()
        .find(|name| dir.join(name).is_file())
}

/// The files that move with a directory's scripts, and the directory they move to.
fn addressed_directory(assets: &BTreeMap<String, Vec<u8>>, from: &str) -> (Vec<String>, String) {
    let member = |name: &&String| {
        // A browser knows a push subscription by the address of its worker. The files
        // of interface providers stand beside the directories of the packages.
        name.strip_prefix(from).is_some_and(|rest| {
            *name != PUSH_WORKER && (from != "exact-pkg/" || !rest.contains('/'))
        })
    };
    let names: Vec<_> = assets.keys().filter(member).cloned().collect();
    let files = names
        .iter()
        .map(|name| (&name[from.len()..], &*assets[name]));
    let to = format!("{from}{}/", digest(files));
    (names, to)
}

fn move_directory(assets: &mut BTreeMap<String, Vec<u8>>, from: &str) -> String {
    let (names, to) = addressed_directory(assets, from);
    for name in names {
        let bytes = assets.remove(&name).unwrap();
        // An `image` can name a picture in `modules/web` by its own address.
        let extension = Path::new(&name).extension().and_then(|e| e.to_str());
        if extension.is_some_and(|e| PICTURES.contains(&&*e.to_ascii_lowercase())) {
            assets.insert(name.clone(), bytes.clone());
        }
        assets.insert(format!("{to}{}", &name[from.len()..]), bytes);
    }
    to
}

/// The name that an app has for a published file: its place in the app's folder if it comes from
/// `modules/web` or the list `assets` of `app.json`, or `@exact/<package>/<file>`.
pub(crate) fn source_name(app: &Path, published: &str) -> Option<String> {
    let digest = |part: &str| part.len() == 12 && part.bytes().all(|b| b.is_ascii_hexdigit());
    if let Some(path) = published.strip_prefix("exact-pkg/") {
        let (package, path) = path.split_once('/')?;
        let (_, file) = path.split_once('/').filter(|(part, _)| digest(part))?;
        return (package != "local").then(|| format!("@exact/{package}/{file}"));
    }
    let name = published.strip_prefix(APP_FILES)?;
    let moved = name.split_once('/').filter(|(part, _)| digest(part));
    let name = moved.map_or(name, |(_, rest)| rest);
    let own = format!("modules/web/{name}");
    [own, name.to_owned()]
        .into_iter()
        .find(|name| app.join(name).is_file())
}

/// Names a set of files by their contents.
pub(crate) fn digest<'a>(files: impl IntoIterator<Item = (&'a str, &'a [u8])>) -> String {
    let mut hash = Sha256::new();
    for (name, bytes) in files {
        hash.update(name);
        hash.update([0]);
        hash.update(Sha256::digest(bytes));
    }
    format!("{:x}", hash.finalize())[..12].to_owned()
}

/// The page tells a local provider by its `local/` prefix. The extension of a standard view is the
/// digest of its schema, so its package names it.
fn page_name<'a>(extension: &'a str, package: &'a str) -> &'a str {
    if package == MEDIA_PROVIDER {
        // The view shares its camera with `takePhoto`.
        "media"
    } else if package.starts_with("local/") && !extension.starts_with("local/") {
        package
    } else {
        extension
    }
}

/// Whether the app copies pictures by their address.
pub(crate) fn copies_pictures(plan: &Plan) -> bool {
    let mut rows = plan.modules.iter();
    rows.any(|m| plan.str(m.package) == CLIPBOARD && plan.str(m.declared) == WRITE_IMAGE)
}

/// The page's name for the module of an operation.
pub(crate) fn row_name<'a>(plan: &'a Plan, row: &exact_plan::ModulesRow) -> &'a str {
    page_name(plan.str(row.extension), plan.str(row.package))
}

/// Whether a module file names what `script-src 'self'` refuses, or a worker where the policy
/// does not admit the app's `workers`. A name in a comment counts too, which only keeps the page
/// whole.
fn beyond_policy(path: &str, js: &[u8], workers: crate::chunk_api::Workers) -> bool {
    const WORKERS: [&str; 3] = ["Worker", "SharedWorker", "serviceWorker"];
    const NAMES: [&str; 3] = ["importScripts", "eval", "Function"];
    let text = String::from_utf8_lossy(js);
    // An element name and a scheme can have capitals.
    let lower = text.to_ascii_lowercase();
    let script = ["\"script\"", "'script'", "`script`"];
    // `import x from "https://…"` and `import("//…")`.
    let remote = |(at, _): (usize, &str)| {
        let before = lower[..at].trim_end_matches("https:");
        let before = before.trim_end_matches("http:");
        let Some(before) = before.strip_suffix(['"', '\'', '`']) else {
            return false;
        };
        ["from", "import", "import("]
            .iter()
            .any(|import| before.trim_end().ends_with(import))
    };
    if path.ends_with(".wasm") {
        return !workers.verified;
    }
    // The policy admits WebAssembly for a module in Rust.
    !workers.verified && word(&text, "WebAssembly")
        || NAMES.iter().any(|name| word(&text, name))
        || !workers.own
            && WORKERS
                .iter()
                .any(|&name| word(&text, name) && !(workers.verified && name == "Worker"))
        || script.iter().any(|tag| lower.contains(tag))
        || lower.match_indices("//").any(remote)
}

pub(crate) fn app_sources(manifest: &Value) -> bool {
    manifest["modules"]
        .as_array()
        .is_some_and(|tags| tags.iter().any(|tag| tag == "app-sources"))
}

fn bundle_app_web_dir(app: &Path, assets: &mut BTreeMap<String, Vec<u8>>) -> Result<(), String> {
    let root = app
        .join("modules/web")
        .canonicalize()
        .map_err(|e| format!("Cannot open modules/web: {e}"))?;
    let app_canon = app
        .canonicalize()
        .map_err(|e| format!("Cannot canonicalize app directory: {e}"))?;
    if !root.starts_with(&app_canon) {
        return Err("modules/web escapes the app directory".into());
    }
    fn walk(base: &Path, dir: &Path, assets: &mut BTreeMap<String, Vec<u8>>) -> Result<(), String> {
        let mut entries = std::fs::read_dir(dir)
            .map_err(|e| format!("Cannot read {}: {e}", dir.display()))?
            .collect::<Result<Vec<_>, _>>()
            .map_err(|e| format!("Cannot read directory entry: {e}"))?;
        entries.sort_by_key(|e| e.file_name());
        for entry in entries {
            let path = entry.path();
            let name = entry.file_name();
            if name.to_string_lossy().starts_with('.') {
                continue;
            }
            let canon = path
                .canonicalize()
                .map_err(|e| format!("Cannot resolve {}: {e}", path.display()))?;
            if !canon.starts_with(base) {
                return Err(format!(
                    "modules/web asset {} escapes modules/web",
                    path.display()
                ));
            }
            if canon.is_dir() {
                walk(base, &canon, assets)?;
            } else if canon.is_file() {
                let rel = canon
                    .strip_prefix(base)
                    .map_err(|_| "modules/web relative path error".to_owned())?
                    .to_string_lossy()
                    .replace('\\', "/");
                let bytes = std::fs::read(&canon)
                    .map_err(|e| format!("Cannot read modules/web/{rel}: {e}"))?;
                assets.insert(format!("exact-app-modules/{rel}"), bytes);
            }
        }
        Ok(())
    }
    walk(&root, &root, assets)
}

/// Emit the `,nativeView:[tag,propsObj]` live row field for an admitted `NodeType::NativeView`.
pub(crate) fn view_row_field(
    plan: &Plan,
    node: &NodesRow,
    scope: &crate::expr::Scope,
) -> Result<String, String> {
    let Some(tag) = plan.facts.modules.view_tag(plan, node) else {
        return Ok(String::new());
    };
    let props_binding = crate::plan::first_prop(plan, node, PropId::NativeViewProps);
    let props_js = match props_binding {
        Some(b) => crate::expr::dataset::collect_native_props(plan, b.expr, scope)?,
        None => "{}".into(),
    };
    Ok(format!(",nativeView:[{},{}]", quote(tag), props_js))
}

#[cfg(test)]
#[path = "modules_tests.rs"]
mod tests;

#[cfg(test)]
mod local_tests;
