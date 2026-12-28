//! Opt-in pre-scene `AppDelegate` background task host wiring (`LLP 1266.003`).
//!
//! Apps declaring `background_tasks` in `app.json` link `ExactBackgroundAdapter` +
//! `apple/background/BackgroundHost.swift` and get one typed `AppDelegate` launch hook
//! that attaches an app-owned `ExactBackgroundCoordinator`, registers every deduplicated
//! physical iOS `BGTaskScheduler` slot once before scenes connect, reconciles pending
//! slots, and dispatches wakes into the declared bundled JS handler. Plain apps emit
//! nothing and retain zero `BackgroundTasks` or `ExactBackgroundAdapter` symbols (`P9`).

use super::super::Result;
use super::{DeliveryHooks, SwiftHooks};
use exact_apple_stamp::plist::{
    background_tasks_from_manifest, physical_slot_suffix, BackgroundTaskSpec,
};
use exact_plan::TypeKind;
use std::collections::BTreeSet;
use std::fmt::Write;

impl SwiftHooks {
    pub(in crate::build) fn prepare_background(
        &mut self,
        bundle_id: &str,
        manifest: &contract::Manifest,
        plan: &exact_plan::Plan,
        ibex_bytes: Option<&[u8]>,
        launches: bool,
    ) -> Result<()> {
        self.background_tasks = prepare(
            bundle_id,
            manifest,
            plan,
            ibex_bytes,
            !matches!(self.delivery, DeliveryHooks::None),
        )?;
        self.activity_presses = manifest
            .live_activities()?
            .into_iter()
            .filter_map(|activity| Some((activity.kind, activity.press?)))
            .collect();
        needs_launch(&self.background_tasks, launches)
    }
}

/// Validate `background_tasks` in `manifest` against `plan`, bundled bytecode (`ibex_bytes`),
/// and delivery state, returning the sorted logical task table.
pub(in crate::build) fn prepare(
    bundle_id: &str,
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    ibex_bytes: Option<&[u8]>,
    has_delivery: bool,
) -> Result<Vec<BackgroundTaskSpec>> {
    let tasks = background_tasks_from_manifest(bundle_id, manifest).map_err(|e| e.to_string())?;
    let activities = manifest.live_activities()?;
    let presses: Vec<(&str, &str)> = activities
        .iter()
        .filter_map(|a| Some((a.kind.as_str(), a.press.as_deref()?)))
        .collect();
    return_if!(tasks.is_empty() && presses.is_empty() => Ok(tasks));
    let what = if tasks.is_empty() {
        "`press` in live_activities"
    } else {
        "background_tasks"
    };
    reject_if!(has_delivery =>
        "{what} cannot be combined with over-the-air delivery; background handlers execute bundled bytecode only");
    let bytes = ibex_bytes.ok_or_else(|| {
        format!("{what} needs bundled app bytecode: export each named app source from `app.ts`")
    })?;
    let app_sources: BTreeSet<&str> = exact_core_plan::app_source_names(plan).collect();
    for task in &tasks {
        reject_if!(!app_sources.contains(task.handler.as_str()) =>
            "background_tasks[{:?}] handler {:?} is not a declared Contract app source; declare a zero-argument app source returning unit, bool, or string",
            task.id, task.handler);
        let source = plan
            .sources
            .iter()
            .find(|s| plan.str(s.name) == task.handler)
            .expect("app_source_names yields only plan.sources entries");
        reject_if!(source.params.len != 0 =>
            "background_tasks[{:?}] handler {:?} takes {} parameter(s); background handlers must take 0 parameters",
            task.id, task.handler, source.params.len);
        let kind = plan.type_(source.ty).kind;
        reject_if!(!matches!(kind, TypeKind::Unit | TypeKind::Bool | TypeKind::String) =>
            "background_tasks[{:?}] handler {:?} returns {kind:?}; background handlers must return unit, bool, or string",
            task.id, task.handler);
    }
    for (kind, press) in &presses {
        let source = plan.sources.iter().find(|s| plan.str(s.name) == *press);
        let source = source.filter(|_| app_sources.contains(press));
        let fits = source.is_some_and(|source| {
            source.params.len == 3
                && source
                    .params
                    .iter()
                    .all(|p| plan.type_(plan.source_param(p).ty).kind == TypeKind::String)
                && matches!(
                    plan.type_(source.ty).kind,
                    TypeKind::Unit | TypeKind::Bool | TypeKind::String
                )
        });
        reject_if!(!fits =>
            "live_activities {kind:?} names press {press:?}; declare an app source {press}(activity: string, name: string, value: string) that returns unit, bool or string");
    }
    let handler_names: BTreeSet<&str> = tasks
        .iter()
        .map(|t| t.handler.as_str())
        .chain(presses.iter().map(|(_, press)| *press))
        .collect();
    let other_sources: Vec<String> = app_sources
        .iter()
        .filter(|name| !handler_names.contains(*name))
        .map(|name| (*name).to_owned())
        .collect();
    // A wake runs the handler in a carrier of its own, which has the app's secret store and no
    // HTTP transport.
    reject_if!(exact_js_ibex::fetch_grants(bytes).is_ok_and(|grants| !grants.is_empty()) =>
        "{what} cannot run an app.ts that imports `exact:http`, because a background wake sends no requests from app.ts. Remove the import, or remove {what} from app.json");
    exact_js_ibex::IbexAppCarrier::verify_keeping(plan, bytes, &other_sources)
        .map_err(|e| format!("{what}: bundled `app.ibc` failed export verification: {e}"))?;
    Ok(tasks)
}

/// Only a module that ran at launch can run a task of kind `module`.
fn needs_launch(tasks: &[BackgroundTaskSpec], launches: bool) -> Result<()> {
    let own = tasks.iter().find(|task| task.slot_identifier.is_none());
    match own.filter(|_| !launches) {
        Some(task) => Err(format!(
            "background_tasks[{:?}] has kind \"module\", but no module that the app uses requires app.launch. Declare `requires app.launch` in the module that runs the task, and approve app.launch in the app's grants.",
            task.id
        )
        .into()),
        None => Ok(()),
    }
}

/// Format the Swift tuple entries for `exactDeclaredBackgroundTasks`.
pub(super) fn format_task_entries(tasks: &[BackgroundTaskSpec]) -> String {
    tasks
        .iter()
        .filter(|t| t.slot_identifier.is_some())
        .map(|t| {
            let suffix =
                physical_slot_suffix(t.processing, t.requires_network, t.requires_external_power);
            format!(
                "(id: {:?}, handler: {:?}, slotSuffix: {:?}, processing: {}, requiresNetwork: {}, requiresExternalPower: {})",
                t.id, t.handler, suffix, t.processing, t.requires_network, t.requires_external_power
            )
        })
        .collect::<Vec<_>>()
        .join(", ")
}

/// Emit an opt-in `AppDelegate` `didFinishLaunchingWithOptions` extension attaching the
/// app-owned `ExactBackgroundCoordinator`, registering every installed physical slot via
/// `BGTaskScheduler.shared.register`, and wiring bundled JS handler dispatch.
/// Emits nothing when `tasks` is empty (`P9`).
pub(super) fn emit_hooks(
    out: &mut String,
    tasks: &[BackgroundTaskSpec],
    presses: &[(String, String)],
    app_modules: bool,
) {
    return_if!(tasks.is_empty() && presses.is_empty());
    let task_entries = format_task_entries(tasks);
    let (params, invoke_args, body) = if app_modules {
        (
            "  _ handlerName: String,\n  _ context: ExactBackgroundWakeContext,\n  _ args: Data = Data([6, 0, 0, 0, 0])\n",
            "name, context in exactInvokeBundledBackgroundHandler(name, context)",
            "  return exactInvokeBackgroundHandlerWithModules(handlerName, context, args: args, plan: plan, ibc: ibc)\n",
        )
    } else {
        (
            "  _ handlerName: String,\n  _ args: Data = Data([6, 0, 0, 0, 0])\n",
            "name, _ in exactInvokeBundledBackgroundHandler(name)",
            "  return exactRunBundledCarrier(handlerName, args: args, plan: plan, ibc: ibc, invoke: exact_ibex_carrier_call)\n",
        )
    };
    let (mut table, mut start) = (String::new(), String::new());
    if !task_entries.is_empty() {
        table = format!(
            "let exactDeclaredBackgroundTasks: [(id: String, handler: String, slotSuffix: String, processing: Bool, requiresNetwork: Bool, requiresExternalPower: Bool)] = [{task_entries}]\n"
        );
        start = format!(
            "    _ = exactStartBackgroundHost(\n      self,\n      tasks: exactDeclaredBackgroundTasks,\n      invokeHandler: {{ {invoke_args} }}\n    )\n"
        );
    }
    let mut own = String::new();
    for task in tasks.iter().filter(|t| t.slot_identifier.is_none()) {
        let _ = write!(own, "{:?}: {:?}, ", task.id, task.handler);
    }
    if !own.is_empty() {
        let _ = writeln!(
            start,
            "    exactServeModuleTasks(self, [{own}]) {{ {invoke_args} }}"
        );
    }
    let _ = write!(
        out,
        "import BackgroundTasks\n\
         import ExactBackgroundAdapter\n\
         {table}\
         private func exactInvokeBundledBackgroundHandler(\n\
         {params}\
         ) -> ExactBackgroundHandlerOutcome {{\n\
         \x20 guard let plan = try? loadBundledPlan(),\n\
         \x20   let ibcURL = Bundle.main.url(forResource: \"app\", withExtension: \"ibc\"),\n\
         \x20   let ibc = try? Data(contentsOf: ibcURL)\n\
         \x20 else {{ return .retry }}\n\
         {body}\
         }}\n"
    );
    if !start.is_empty() {
        let _ = write!(
            out,
            "extension AppDelegate {{\n\
             \x20 func application(\n\
             \x20   _ application: UIApplication,\n\
             \x20   didFinishLaunchingWithOptions launchOptions: [UIApplication.LaunchOptionsKey: Any]? = nil\n\
             \x20 ) -> Bool {{\n\
             {start}\
             \x20   return true\n\
             \x20 }}\n\
             }}\n"
        );
    }
    return_if!(presses.is_empty());
    let rows: String = presses
        .iter()
        .map(|(kind, source)| format!("{kind:?}: {source:?}, "))
        .collect();
    let context = if app_modules { "context, " } else { "" };
    let _ = write!(
        out,
        "let exactActivityPresses: [String: String] = [{rows}]\n\
         func exactRunActivityPress(\n\
         \x20 _ source: String, _ context: ExactBackgroundWakeContext, _ args: Data\n\
         ) -> ExactBackgroundHandlerOutcome {{\n\
         \x20 exactInvokeBundledBackgroundHandler(source, {context}args)\n\
         }}\n"
    );
}

#[cfg(test)]
#[path = "background_tests.rs"]
mod tests;
