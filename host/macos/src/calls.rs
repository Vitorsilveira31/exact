//! Ordinary app calls are owned by one per-session worker (LLP 1252).
use crate::links::{bindings, hooks};
use crate::select::SelectedPlan;
use crate::{MacosAdmissionRefusal, MacosAppConfig};
use exact_apple_tool::{
    build::{mac_store::Package, queries},
    reject_if, swift_sources,
};
use exact_diag::Range;
use exact_js_ts_build::calls;
pub use exact_js_ts_build::calls::watch_inputs;
use exact_plan::Plan;
use std::{fmt::Write, path::Path};

pub(super) fn store_package(
    dir: &Path,
    config: &MacosAppConfig,
    use_pack: bool,
) -> Result<Option<Package>, String> {
    let Some(package) = &config.rust_package else {
        return Ok(None);
    };
    reject_if!(use_pack =>
        "Build this app locally without a host pack. The pack does not track the store's Cargo dependencies.");
    Ok(Some(Package::resolve(dir, package)?))
}

/// Resolve the providers for this plan and compile any TypeScript provider to Ibex bytecode.
/// Admission and the native build check the same source graph and Contract signatures.
pub fn compile(
    plan: &Plan,
    dir: &Path,
    config: &MacosAppConfig,
    origin: bool,
    release: bool,
) -> Result<Option<Vec<u8>>, String> {
    compile_mapped(plan, dir, None, config, origin, release)
        .map(|provider| provider.ibc)
        .map_err(|refusal| refusal.message)
}

fn app_refusal(dir: &Path, error: exact_js_ts_build::BuildError) -> MacosAdmissionRefusal {
    let range = error.location.as_ref().and_then(|at| {
        let root = dir.canonicalize().ok()?;
        let name = at.file.strip_prefix(root).ok()?.to_string_lossy();
        let text = std::fs::read_to_string(&at.file).ok()?;
        let line = text
            .split_inclusive('\n')
            .nth(at.line.checked_sub(1)? as usize)?;
        let start = line.as_ptr() as usize - text.as_ptr() as usize;
        let from = start + at.col.saturating_sub(1) as usize;
        Some(Range::in_text(
            name.replace('\\', "/"),
            &text,
            from,
            start + line.trim_end().len(),
        ))
    });
    MacosAdmissionRefusal {
        range,
        ..error.message.into()
    }
}

pub(crate) fn live_queries(plan: &Plan, dir: &Path, config: &MacosAppConfig) -> bool {
    config.rust_package.is_some()
        && !config.store
        && exact_core_plan::has_app_sources(plan)
        && queries::unanswered(dir)
}

#[derive(Default)]
pub(crate) struct Provider {
    pub ibc: Option<Vec<u8>>,
    pub queries: Option<Box<queries::Selection>>,
}

pub(crate) fn compile_mapped(
    plan: &Plan,
    dir: &Path,
    map: Option<&contract::SourceMap>,
    config: &MacosAppConfig,
    origin: bool,
    release: bool,
) -> Result<Provider, MacosAdmissionRefusal> {
    use exact_apple_tool::build::native_views::local;
    let has_ts = dir.join("app.ts").is_file();
    reject_if!(origin && local::has_browser(plan) =>
        "Use Browser in a standalone app without collections.");
    reject_if!(origin && local::has_calls(plan) =>
        "macOS Origin collections cannot run app-owned Swift calls yet");
    reject_if!(origin && (has_ts || config.store) =>
        "macOS Origin collections cannot run an app.ts or store.rs worker. Use an ordinary plan for app calls.");
    let mut sources = exact_core_plan::app_sources(plan);
    if config.store {
        reject_if!(sources.is_empty() || !dir.join("store.rs").is_file() =>
            "host.macos.store requires store.rs and a declared app source.");
        if config.store_sources.is_empty() {
            reject_if!(has_ts =>
                "List the calls handled by store.rs in host.macos.storeSources when app.ts is present.");
            return Ok(Provider::default());
        }
        sources = calls::partition(sources, &config.store_sources)
            .map_err(|e| format!("host.macos.storeSources {e}"))?;
    }
    if !has_ts {
        if sources.is_empty() {
            return Ok(Provider::default());
        }
        if let Some(package) = &config.rust_package {
            if live_queries(plan, dir, config) {
                let has_actor = match map.and_then(|m| m.admitted_manifest()) {
                    Some((manifest, _)) => !manifest.data_actor().is_empty(),
                    None => !contract::Manifest::read(dir)?.data_actor().is_empty(),
                };
                reject_if!(has_actor =>
                    "Remove dataActor for rust.module.package queries, or implement the actor in app.ts.");
                let selected = queries::select(dir, package, plan, origin)?;
                reject_if!(selected.drawing =>
                    "rust.module.package `{package}` exports a Canvas drawer, and a Mac window cannot show its canvas. Build the app for iOS, Android or Linux, or remove the canvas and `export_draw!`.");
                return Ok(Provider {
                    queries: Some(Box::new(selected)),
                    ..Default::default()
                });
            }
            return Err(format!("Use host.macos.store with store.rs to call {package} on the Mac, or supply app.ts.").into());
        }
        return Err(format!(
            "Missing app.ts for {}. Provide an exported function for each app source.",
            sources.join(", ")
        )
        .into());
    }
    let types = contract::typescript_exporting(plan, None, &config.store_sources)?;
    let env = match map {
        Some(map) => exact_js_ts_build::PublicEnv::for_app(
            map.app_settings()?,
            map.api_bases().keys().cloned(),
        ),
        None => Default::default(),
    };
    let manifest = crate::build::mapped_manifest(dir, map)?;
    // The fallback bundle identifier comes from the folder name, which two apps can share.
    let app = &manifest.json;
    let id = app["app"].get("id").unwrap_or(&app["id"]);
    reject_if!(id.as_str().is_none_or(|id| id.trim().is_empty()) && calls::imports_secrets(dir) =>
        "exact:secrets needs an app identity, because macOS keeps each secret under it. Set app.id and app.name in app.json beside app.contract.");
    let actor = manifest.data_actor();
    // The account door keeps its own secrets. `exact:secrets` keeps the other names.
    let reserved = calls::Reservations {
        auth: manifest.auth()?.map(|auth| auth.secret),
        headers: exact_core_plan::secret_header_names(plan),
    };
    let bytes =
        calls::compile_app_keeping_secrets(dir, &types, &sources, release, &env, &actor, &reserved)
            .map_err(|error| app_refusal(dir, error))?;
    exact_apple_tool::build::admit_kept("macOS", &bytes, &reserved, &actor)
        .map_err(|why| format!("app.ts: {why}"))?;
    Ok(Provider {
        ibc: (!sources.is_empty()).then_some(bytes),
        ..Default::default()
    })
}

pub(crate) fn emit(selected: &SelectedPlan, header: &mut String, swift: &mut String) {
    let archive = &selected.archive_plan;
    let store = archive.mac_store.is_some();
    let calls = archive.ibex_carrier || store || archive.queries.is_some();
    let presses = selected.worker_engine && selected.test_identifiers;
    writeln!(swift, "let macOpensStore = {store}").unwrap();
    swift_sources! { header;
        selected.worker_engine => ["bool exact_worker_settled(void *, bool);\n"];
        presses => ["uint32_t exact_worker_take_dropped_presses(void *, bool);\n"];
        calls => [r#"bool exact_mac_calls_idle(void *);
void *exact_mac_calls_start(const uint8_t *, size_t, const uint8_t *, size_t, const char *, void *, void (*)(void *, bool), void (*)(void *));
void exact_mac_calls_close(void *);
"#];
    }
    hooks! { swift, selected.worker_engine;
        @MainActor "macEditsSettled(_ host: SessionView, includingModules: Bool = true) -> Bool" =>
            "host.session.map { session in exact_worker_settled(session, includingModules) } ?? false", "true";
    }
    hooks! { swift, presses;
        @MainActor "takeDroppedMacPresses(_ host: SessionView, posting: Bool) -> Int" =>
            "Int(host.session.map { exact_worker_take_dropped_presses($0, posting) } ?? 0)", "0";
    }
    // A development host has the worker, and the app that it opens can have no app.ts.
    let optional = archive.development && archive.ibex_carrier && !store;
    swift_sources!(swift; calls => [r#"@MainActor func macLocalTurnsSettled(_ host: SessionView) -> Bool {
"#,
        if optional { "  if (NSApp.delegate as? ExactMacAppDelegate)?.macDeliveryIbc == nil { return macEditsSettled(host) }\n" } else { "" },
        r#"  guard let worker = host.callsStorage as? MacCalls else { return false }
  return macEditsSettled(host) && exact_mac_calls_idle(worker.raw)
}
"#] else "@MainActor @inline(__always) func macLocalTurnsSettled(_ host: SessionView) -> Bool { macEditsSettled(host) }\n");
    let sources = &archive.mac_store_sources;
    if sources.iter().any(|s| s == "discardDraft") {
        header.push_str("void exact_mac_calls_discard(void *, void *, void (*)(void *, bool), void (*)(void *));\n");
        swift.push_str(r#"private final class MacDiscardReply: @unchecked Sendable {
  let completion: @MainActor (Bool) -> Void
  var ok = false
  init(_ completion: @escaping @MainActor (Bool) -> Void) { self.completion = completion }
  deinit {
    // Release is guaranteed even on worker shutdown. A missing answer is a failure.
    DispatchQueue.main.async { [completion, ok] in completion(ok) }
  }
}
@MainActor func macDraftReady(_ host: SessionView) -> Bool {
  guard let worker = host.callsStorage as? MacCalls else { return false }
  return !worker.reviewing && !macWorkspaceComposing(host) && macLocalTurnsSettled(host)
}
@MainActor func pauseMacDraft(_ host: SessionView, _ paused: Bool) {
  (host.callsStorage as? MacCalls)?.reviewing = paused
  if !paused { host.take() }
}
@MainActor func discardMacDraft(_ host: SessionView, _ completion: @escaping @MainActor (Bool) -> Void) {
  guard let worker = host.callsStorage as? MacCalls else { completion(false); return }
  let reply = MacDiscardReply(completion)
  exact_mac_calls_discard(worker.raw, Unmanaged.passRetained(reply).toOpaque(),
    { context, failed in
      if let context { Unmanaged<MacDiscardReply>.fromOpaque(context).takeUnretainedValue().ok = !failed }
    },
    { context in
      if let context { Unmanaged<MacDiscardReply>.fromOpaque(context).release() }
    })
}
"#);
    } else {
        swift_sources!(swift; selected.workspace => ["@MainActor func macDraftReady(_ host: SessionView) -> Bool { macEditsSettled(host) && !macWorkspaceComposing(host) }\n"]);
        swift.push_str(r#"@inline(__always) func pauseMacDraft(_ host: SessionView, _ paused: Bool) {}
@MainActor func discardMacDraft(_ host: SessionView, _ completion: @escaping @MainActor (Bool) -> Void) { completion(true) }
"#);
    }
    if !calls {
        swift.push_str("@inline(__always) func startMacCalls(_ host: SessionView, _ plan: Data) -> Bool { true }\n");
        swift_sources!(swift; archive.app_modules => ["@MainActor func pumpMacCalls(_ host: SessionView) { host.pumpAppModules() }\n"]
            else "@inline(__always) func pumpMacCalls(_ host: SessionView) {}\n");
        return;
    }
    if archive.app_http {
        header.push_str(exact_apple_tool::build::APP_HTTP_HEADER);
        use exact_apple_tool::build as tool;
        swift.push_str(tool::http_reader_link(!archive.data_actor.is_empty()));
        for (linked, declared, stub) in [
            (
                archive.app_upload,
                tool::APP_UPLOAD_HEADER,
                tool::APP_UPLOAD_STUB,
            ),
            (
                archive.app_download,
                tool::APP_DOWNLOAD_HEADER,
                tool::APP_DOWNLOAD_STUB,
            ),
        ] {
            match linked {
                true => header.push_str(declared),
                false => swift.push_str(stub),
            }
        }
        if archive.app_upload || archive.app_download {
            swift.push_str(
                "func requestFiles() -> ExactAppFiles { ExactAppFiles(home: NSHomeDirectory(), mac: (Bundle.main.bundleIdentifier ?? \"\", NSTemporaryDirectory())) }\n",
            );
        }
    } else {
        swift.push_str(exact_apple_tool::build::APP_HTTP_STUB);
    }
    match archive.app_socket {
        true => header.push_str(exact_apple_tool::build::APP_SOCKET_HEADER),
        false => swift.push_str(exact_apple_tool::build::APP_SOCKET_STUB),
    }
    let worker = crate::links::optional(selected.worker_engine, "worker_");
    bindings! { header, swift, "exact_";
        true, "bool", format_args!("{worker}mac_calls_pump"), "void *, void *" => "let pumpMacSessionCalls";
    }
    swift_sources! { swift;
        true => [r#"func startMacCalls(_ host: SessionView, _ plan: Data) -> Bool {
  if host.callsStorage is MacCalls { return true }
"#];
        optional => ["  if (NSApp.delegate as? ExactMacAppDelegate)?.macDeliveryIbc == nil { return true }\n"];
        archive.ibex_carrier => [r#"  guard let bytes = (NSApp.delegate as? ExactMacAppDelegate)?.macDeliveryIbc else {
    host.presentRefusal("Missing app.ibc. Rebuild the app with app.ts.")
    return false
  }
"#] else "  let bytes = Data()\n";
        store => [r#"  guard let id = Bundle.main.bundleIdentifier,
    let base = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
  else { host.presentRefusal("Cannot locate the app's Application Support folder."); return false }
  let library = base.appendingPathComponent(id).appendingPathComponent("library").path
"#] else "  let library: String? = nil\n";
        true => [r#"  return MacCalls.start(host, plan: plan, bytes: bytes, library: library)
}
"#];
        archive.app_modules => [r#"@MainActor func pumpMacCalls(_ host: SessionView) {
  for _ in 0..<2 {
    host.pumpAppModules()
    (host.callsStorage as? MacCalls)?.pump(host)
  }
}
"#] else "func pumpMacCalls(_ host: SessionView) { (host.callsStorage as? MacCalls)?.pump(host) }\n";
    }
}
