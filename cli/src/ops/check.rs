//! `exact check`: multi-file Contract compiler diagnostics with `exact fix`-compatible
//! structured edits and P15 editor grammar generation (`LLP 1209.009` D3, `LLP 1223.003` D2).

use contract::PortCompiled::{Collection, Ordinary};
use exact_apple_tool::admit as ios;
use exact_core_plan::{AdmissionHost, AdmissionSite};
use exact_diag::{ids, Applicability, Diagnostic, FileEdit, Fix, Id, Range, Replacement};
use exact_op::{Next, Outcome, Request};
use serde_json::{json, Value};
use std::path::Path;

use super::check_admit::{self as admit, rel_display};
#[path = "check_overlays.rs"]
pub(super) mod overlays;
#[path = "check_stdin.rs"]
mod stdin;
#[path = "check_widgets.rs"]
mod widgets;
pub(super) use stdin::MAX_CHECK_STDIN_BYTES;
use stdin::{check_stdin, read_bounded_stdin};
use widgets::{android_activities, android_widgets, widgets, widgets_elsewhere};

const CANVAS_ROTATION: &str =
    "Rotate a view, image, button or text without styled parts around the z axis. What is inside a view turns with it, except a text field, a control such as a select or a checkbox, or a scroller: take those out of the box. Supply a finite number of degrees as in rotate=(distance * 5), choose between literal angles or omit rotate.";
const ANDROID_DETENT: &str =
    "Remove `navigationDetent` from this element, or declare the heights on its modal route as `detents=\"medium large\"`. The route's page can then choose among them with `navigationDetent`. Elsewhere Android applies it only to `dialog` sheets.";

fn profile(request: &Request) -> Option<&str> {
    request
        .args
        .get("profile")
        .and_then(|_| request.string("profile"))
}

pub(super) fn direct_profile(request: &Request) -> bool {
    profile(request).is_none_or(|value| value.eq_ignore_ascii_case("direct"))
}

pub(super) fn uses_swift_provider(plan: &exact_plan::Plan) -> bool {
    use exact_apple_tool::build::native_views::local;
    local::has_calls(plan) || local::has_views(plan)
}

/// What a build says of `host.ios.minimumOS`. An app linked from a checkout can go lower than
/// one on a prebuilt host.
fn minimum_os(request: &Request, manifest: &contract::Manifest) -> Option<Diagnostic> {
    use exact_apple_stamp::{host_manifest::SdkMetadata, plist, SdkTarget};
    let host = SdkMetadata::default_for(SdkTarget::Device).minimum_os_version;
    let mut message = plist::minimum_os(manifest, Some(&host)).err()?.message;
    let mut id = ids::CHECK_FINDING;
    let linked = direct_profile(request) || request.flags.get("release") == Some(&true);
    if linked && plist::minimum_os(manifest, Some(plist::LINKED_MINIMUM)).is_ok() {
        if request.flag("strict") {
            return None;
        }
        id = ids::CHECK_WARNING;
        message += " Only an app that is linked whole from an Exact checkout runs on an older iOS. A build on a prebuilt host, such as one with `--profile app-drop`, is refused.";
    }
    Some(Diagnostic::new(id, message).actual("host.ios.minimumOS"))
}

mod standalone;
use standalone::check_standalone;

fn diag_id_for(error: &contract::CompileError) -> Id {
    match (error.is_warning(), error.id.as_str()) {
        (true, "lower-field-invisible") => ids::LOWER_FIELD_INVISIBLE,
        (true, "lower-termination-bound") => ids::LOWER_TERMINATION_BOUND,
        (true, _) => ids::CHECK_WARNING,
        (false, "analyze-read-after-assign") => ids::ANALYZE_READ_AFTER_ASSIGN,
        (false, "lower-control-unnamed") => ids::LOWER_CONTROL_UNNAMED,
        (false, "lower-control-image-unnamed") => ids::LOWER_CONTROL_IMAGE_UNNAMED,
        (false, "lower-press-not-control") => ids::LOWER_PRESS_NOT_CONTROL,
        _ => ids::CHECK_FINDING,
    }
}

fn to_diag_fix(cwd: &Path, fix: &contract::DiagnosticFix) -> Fix {
    let applicability = match fix.applicability {
        contract::FixApplicability::MachineApplicable => Applicability::MachineApplicable,
        contract::FixApplicability::PossiblyWrong => Applicability::PossiblyWrong,
        contract::FixApplicability::None => Applicability::None,
    };
    let files = fix
        .files
        .iter()
        .map(|f| FileEdit {
            file: rel_display(cwd, &f.file),
            revision: f.revision.clone(),
            replacements: f
                .replacements
                .iter()
                .map(|r| Replacement {
                    start: r.start,
                    end: r.end,
                    text: r.text.clone(),
                })
                .collect(),
        })
        .collect();
    Fix::edit(fix.title.clone(), applicability, files)
}

pub fn run(request: &Request) -> Outcome {
    if request.integer("jobs").is_some()
        && (request.host != Some("web")
            || request.flag("grammar-textmate")
            || request.flag("grammar-treesitter"))
    {
        return Outcome::refused(vec![Diagnostic::new(
            ids::CLI_ARGUMENT_MALFORMED,
            "Use --jobs with exact check web <entry>, or omit --jobs.",
        )]);
    }
    let mut overlays = None;
    if request.flag("overlays-stdin") {
        if request.host.as_deref() != Some("web")
            || ["stdin", "grammar-textmate", "grammar-treesitter"]
                .iter()
                .any(|name| request.flag(name))
            || request.string("stdin-as").is_some()
        {
            return Outcome::refused(vec![Diagnostic::new(ids::CLI_ARGUMENT_MALFORMED,
                "Use exact check web <entry> --overlays-stdin with a JSON buffer set as its only input mode.")]);
        }
        overlays = match overlays::read(&request.cwd, std::io::stdin()) {
            Ok(session) => Some(session),
            Err(message) => {
                return Outcome::refused(vec![Diagnostic::new(
                    ids::CLI_ARGUMENT_MALFORMED,
                    message,
                )])
            }
        };
    }
    if request.string("stdin-as").is_some() && !request.flag("stdin") {
        let message = "Add --stdin to check the text on stdin as the --stdin-as file, or omit --stdin-as to check a saved file.";
        return Outcome::refused(vec![Diagnostic::new(ids::CLI_ARGUMENT_MALFORMED, message)]);
    }
    if request.flag("grammar-textmate") {
        let grammar = contract_lower::editor_grammar::generate_textmate_grammar();
        let text = serde_json::to_string_pretty(&grammar).unwrap_or_default();
        return Outcome::new(
            json!({ "file": null, "ok": true, "errors": 0, "holes": [], "grammar": grammar }),
            text,
        );
    }
    if request.flag("grammar-treesitter") {
        let grammar = contract_lower::editor_grammar::generate_treesitter_grammar();
        return Outcome::new(
            json!({ "file": null, "ok": true, "errors": 0, "holes": [], "grammar": Value::String(grammar.clone()),
                "highlights": contract_lower::editor_grammar::generate_treesitter_highlights() }),
            grammar,
        );
    }

    let folder = request.target.as_ref().map(|t| request.cwd.join(t));
    let entry = folder.filter(|path| path.is_dir()).map(|path| {
        let entry = path.join("app.contract");
        rel_display(&request.cwd, &entry.to_string_lossy())
    });
    let target = request
        .string("stdin-as")
        .or(entry.as_deref())
        .or(request.target.as_deref())
        .unwrap_or("app.contract");
    if request.host.is_none() {
        let configured = configured(request, target, request.flag("stdin"), None);
        let mut out = configured.unwrap_or_else(|| {
            check_source(request, target, request.flag("stdin"), overlays.as_mut()).0
        });
        if out.result["ok"] == true && !request.flag("stdin") {
            out.next.extend(unchecked(&request.cwd.join(target)));
        }
        return out;
    }
    check_source(request, target, request.flag("stdin"), overlays.as_mut()).0
}

/// The hosts that a check of the app at `path` without a host left out, and the command for one.
fn unchecked(path: &Path) -> Option<Next> {
    if path.file_name()? != "app.contract" {
        return None;
    }
    let checked = hosts(&contract::Manifest::read(path.parent()?).ok()?);
    let left = HOSTS.into_iter().filter(|host| !checked.contains(host));
    let left: Vec<_> = left.collect();
    let next = left.iter().find(|host| **host == "web").or(left.first())?;
    Some(Next {
        argv: ["exact", "check", next].map(String::from).into(),
        why: format!(
            "Not checked: {}. Check each one that the app is for. {CHECK_TOO}",
            left.join(", ")
        ),
        applicability: Applicability::None,
    })
}

const CHECK_TOO: &str =
    "To include one in `exact check`, name it in app.json, as in `\"host\": {\"web\": {}}`.";
const HOSTS: [&str; 6] = ["ios", "macos", "android", "web", "linux", "windows"];

/// The hosts that a check without a host includes.
fn hosts(manifest: &contract::Manifest) -> Vec<&'static str> {
    let named = |host: &&str| manifest.json["host"][*host].is_object();
    let mut hosts: Vec<_> = HOSTS.into_iter().filter(named).collect();
    if hosts.is_empty()
        && (!manifest.data_actor().is_empty()
            || manifest.frame_health_core()
            || manifest.json.get("controls").is_some()
            || manifest.json["share_target"]["claim"] == "acknowledged"
            || manifest.json["share_target"].get("handle").is_some())
    {
        hosts.push("ios");
    }
    hosts
}

/// Check `target` for no host and for each host that `app.json` names, or for `only` if it is
/// one of those hosts. Each target can select different imports and providers. Read the editor
/// buffer once and give every target its own compilation of the same text.
pub(super) fn configured(
    request: &Request,
    target: &str,
    stdin: bool,
    only: Option<&str>,
) -> Option<Outcome> {
    let path = request.cwd.join(target);
    if path.file_name()? != "app.contract" {
        return None;
    }
    let mut hosts = hosts(&contract::Manifest::read(path.parent()?).ok()?);
    hosts.retain(|&host| only.is_none_or(|only| only == host));
    if hosts.is_empty() {
        return None;
    }
    let buffer = match stdin.then(check_stdin).transpose() {
        Ok(text) => text,
        Err(out) => return Some(out),
    };
    let run = |host| {
        let mut check = request.clone();
        check.verb = "check";
        check.host = host;
        let mut overlay = buffer.as_ref().map(|text| {
            let mut session = contract::CompileSession::new();
            session.set_contract_overlay(&path, text.as_str());
            session
        });
        check_source(&check, target, false, overlay.as_mut()).0
    };
    Some(match only {
        Some(_) => run(Some(hosts[0])),
        None => for_hosts(&hosts, run),
    })
}

pub(super) fn for_hosts(
    hosts: &[&'static str],
    mut run: impl FnMut(Option<&'static str>) -> Outcome,
) -> Outcome {
    let mut out = run(None);
    let common = out.findings.len();
    let mut found: Vec<(Diagnostic, Vec<&str>)> = Vec::new();
    for &host in hosts {
        for d in run(Some(host)).findings {
            // The web publisher reports an undescribed element in words of its own.
            let said = |o: &Diagnostic| {
                undescribed(o) && o.range == d.range && o.message.contains(&d.message)
            };
            if out.findings.iter().any(|o| *o == d || said(o)) {
                continue;
            }
            match found.iter_mut().find(|(other, _)| *other == d) {
                Some((_, named)) if named.contains(&host) => {}
                Some((_, named)) => named.push(host),
                None => found.push((d, vec![host])),
            }
        }
    }
    if !found.is_empty() {
        let own = found.into_iter().map(|(mut d, named)| {
            d.message = format!("[{}] {}", named.join(", "), d.message);
            d
        });
        let own: Vec<_> = own.collect();
        out.findings.extend(own);
        if common == 0 {
            out.text.clear();
        }
        let errors = out
            .findings
            .iter()
            .filter(|d| d.severity == exact_diag::Severity::Error)
            .count();
        out.result["errors"] = json!(errors);
        out.result["ok"] = json!(errors == 0);
    }
    out
}

/// Apple development packs and Android host packs can bypass source admission.
/// Check the provider after option validation and before resolving the pack.
pub(super) fn browser_refusal(
    request: &Request,
    manifest: Option<&contract::Manifest>,
) -> Option<Outcome> {
    if !manifest?.lists_package(exact_module_schema::local::browser::PACKAGE_ID) {
        return None;
    }
    let target = "app.contract";
    let path = request.cwd.join(target);
    let mut report = contract::check_path(&path);
    let (checked, _) = check_report(request, target, path, &mut Default::default(), &mut report);
    // Target compilation also checks for unused packages. Only a target refusal
    // takes precedence over a missing host or signing prerequisite.
    let apple_plan = request.host != Some("android") && request.flag("plan");
    if !apple_plan
        && !report.ok
        && !report
            .diagnostics
            .iter()
            .any(|d| d.error.id == "contract-module-target-unsupported")
    {
        return None;
    }
    (exact_op::Verdict::of(&checked.findings, request.flag("strict")) != exact_op::Verdict::Pass)
        .then(|| Outcome::refused(checked.findings))
}

pub(super) fn icon_warning(
    manifest: &contract::Manifest,
    app_dir: &Path,
    system: &str,
) -> Option<Diagnostic> {
    manifest.json["icons"].get(0)?;
    // Both hosts accept either purpose. `check_files` reports an unreadable PNG.
    if !matches!(manifest.png_icon(app_dir, "any"), Ok(None)) {
        return None;
    }
    let message = format!("{system} will show its default app icon. Add a PNG with purpose `any` or `maskable` to `icons` in app.json.");
    Some(Diagnostic::new(ids::CHECK_WARNING, message).actual("icons"))
}

/// Android and iOS release builds already run the full target check.
/// Other packagers need a Contract check only for a candidate grant.
pub(super) fn build_grant_warning(request: &Request) -> Option<Diagnostic> {
    if matches!(request.host, Some("android" | "windows"))
        || (request.host == Some("ios") && request.flag("release"))
        || request.string("store-input").is_some()
        || request.string("expect").is_some()
    {
        return None;
    }
    let source = admit::read_entry(&request.cwd).ok()?;
    let export = exact_js_ts_build::check_app_grants(&source).ok()??;
    if export.fetch.is_empty() {
        return None;
    }
    let report = contract::check_path(&request.cwd.join("app.contract"));
    let warning = report
        .diagnostics
        .iter()
        .find(|d| d.error.id == "grant-stateless-fetch")?;
    let range = Range::in_text("app.ts", &source, export.range.start, export.range.end);
    Some(compiler_diagnostic(ids::CHECK_WARNING, &warning.error).range(range))
}

/// The warnings of a development build for iOS, which skips the target check. They need the iOS
/// source selection to see its arrangements.
pub(super) fn build_source_warnings(request: &Request) -> Vec<Diagnostic> {
    let checks = request.host != Some("ios")
        || request.flag("release")
        || request.string("store-input").is_some()
        || request.string("expect").is_some();
    if checks {
        return Vec::new();
    }
    let mut check = request.clone();
    check.flags.insert("strict", false);
    let (mut out, _) = check_source(&check, "app.contract", false, None);
    (out.findings).retain(|d| d.actual.as_deref() == Some("[analyze-arranged-panes]"));
    out.findings
}

/// Whether the compiler refuses an image or a dialog here that nothing describes.
fn undescribed(d: &Diagnostic) -> bool {
    let id = d.actual.as_deref().unwrap_or_default();
    contract_lower::undescribed(id.trim_matches(['[', ']'])).is_some()
}

fn compiler_diagnostic(id: Id, err: &contract::CompileError) -> Diagnostic {
    if id == ids::CHECK_FINDING || id == ids::CHECK_WARNING {
        Diagnostic::new(id, format!("[{}] {}", err.id, err.message)).actual(format!("[{}]", err.id))
    } else {
        Diagnostic::new(id, err.message.clone())
    }
}

/// Share the source index across findings for one file.
pub(super) fn located<'a>(
    file: &str,
    text: &'a str,
) -> impl FnMut(&contract::CompileError) -> Diagnostic + 'a {
    let mut locate = contract::edits::diagnostic_ranges(file.into(), text);
    move |err| {
        let mut diag = compiler_diagnostic(ids::CHECK_FINDING, err);
        diag.range = locate(err.span);
        diag
    }
}

/// A missing compiler must not suppress later source checks or change their verdict.
pub(super) fn check_source(
    request: &Request,
    target: &str,
    stdin: bool,
    overlays: Option<&mut contract::CompileSession>,
) -> (Outcome, Option<Diagnostic>) {
    if request.host == Some("linux") && request.flags.get("release") == Some(&true) {
        if let Some(error) = super::linux::platform_refusal() {
            return (Outcome::refused(vec![error]), None);
        }
    }
    let path = request.cwd.join(target);
    let read_stdin = stdin && overlays.is_none();
    let mut empty = contract::CompileSession::new();
    let session = overlays.unwrap_or(&mut empty);
    let source = if read_stdin {
        match check_stdin() {
            Ok(s) => Some(s),
            Err(out) => return (out, None),
        }
    } else {
        session
            .contract_overlay(&path)
            .map(str::to_owned)
            .or_else(|| std::fs::read_to_string(&path).ok())
    };
    let check = |session: &mut contract::CompileSession| {
        let mut report = match &source {
            Some(text) => session.check_path_source_for_target(&path, text, request.host),
            None => contract::check_path(&path),
        };
        check_report(request, target, path.clone(), session, &mut report)
    };
    session.took_whole = false;
    let mut checked = check(session);
    // A host that takes the whole program can refuse a line that it never runs. The fault is then
    // what kept it from leaving out the arms of other platforms.
    if session.took_whole && checked.0.result["ok"] == false {
        session.refuse_whole = true;
        checked = check(session);
        session.refuse_whole = false;
    }
    checked
}

fn check_web(
    request: &Request,
    path: &Path,
    session: &mut contract::CompileSession,
    mut jobs: exact_static_web::CheckJobs,
) -> Vec<Diagnostic> {
    jobs.limit = request
        .args
        .get("jobs")
        .and_then(|_| request.integer("jobs"))
        .and_then(|n| usize::try_from(n).ok())
        .and_then(std::num::NonZeroUsize::new);
    exact_static_web::check_session_with_jobs(path, session, &jobs)
}

fn check_report(
    request: &Request,
    target: &str,
    path: std::path::PathBuf,
    session: &mut contract::CompileSession,
    report: &mut contract::CheckReport,
) -> (Outcome, Option<Diagnostic>) {
    let mut tools = None;
    // Every host refuses these. The compiler only warns when it has no host.
    for d in &mut report.diagnostics {
        if contract_lower::undescribed(&d.error.id).is_some() {
            d.error.pass = "lower";
        }
    }
    report.ok = report.error_count() == 0;
    let is_error = |d: &Diagnostic| d.severity == exact_diag::Severity::Error;
    let mut findings = Vec::with_capacity(report.diagnostics.len());
    let calculations = |ctx: &admit::AdmissionContext, errors: &mut Vec<Diagnostic>| {
        let links = contract::target_links(ctx.host, ctx.plan).0;
        let mut summary = None;
        for issue in exact_core_link::length_refusals(ctx.plan, links) {
            summary.get_or_insert_with(|| format!("{} {}", issue.message, issue.repair));
            let ranges = admit::refusal_ranges(ctx, Some(&issue.key), &issue.sites);
            errors.push(admit::host_finding(
                issue.message,
                Some(issue.key),
                Some(issue.repair),
                ranges,
            ));
        }
        summary
    };
    let mut target_findings = Vec::new();
    let preview = request.host.is_none() && request.flag("strict");
    let host = request.host.or(preview.then_some("preview"));
    let mut unchecked = None;
    let admission_plan = host.and_then(|host| {
        // A named target checks grants again after selecting the account product.
        // Keep the original error unless admission supplies a more specific refusal.
        // The web publisher reports an image or dialog that nothing describes with its own fix.
        let blocks_admission = |d: &contract::CheckDiagnostic| {
            !d.error.is_warning()
                && d.error.id != "app-auth-source-secret"
                && contract_lower::undescribed(&d.error.id).is_none()
        };
        if !report.ok && (preview || report.diagnostics.iter().any(blocks_admission)) {
            // An empty identifier can fail the manifest schema before host admission.
            if host == "android"
                && report
                    .diagnostics
                    .iter()
                    .any(|d| d.error.id == "app-manifest")
            {
                let root = path.parent().unwrap_or(&request.cwd);
                if exact_apple_tool::build::keeps_secrets(root)
                    && contract::Manifest::read_diagnostics(root).is_err_and(|errors| {
                        errors.iter().any(|e| {
                            matches!(
                                e.pointer.as_str(),
                                "/app" | "/app/id" | "/host/android/applicationId"
                            )
                        })
                    })
                {
                    findings.push(Diagnostic::new(
                        ids::CHECK_FINDING,
                        exact_android_tool::SECRET_OWNER,
                    ));
                }
            }
            unchecked = request.host;
            return None;
        }
        // Admission needs the same entry the editor checked, even before the first save.
        session.set_contract_overlay(&path, report.files[&report.file].as_str());
        if host == "web" {
            target_findings = check_web(request, &path, session, Default::default());
            let manifest = (path.parent()).and_then(|app| contract::Manifest::read(app).ok());
            target_findings.extend(manifest.and_then(|m| widgets_elsewhere(host, &m.json)));
            // The web refuses what the compile for no host only warns about.
            (report.diagnostics).retain(|d| contract_lower::undescribed(&d.error.id).is_none());
            if !report.ok && target_findings.iter().any(is_error) {
                report.diagnostics.retain(|d| d.error.is_warning());
            }
            return None;
        }
        let compiled = session.check_target(&path, request.host, &mut report.files);
        let mut account = false;
        let (plan, map, is_origin) = match compiled {
            Ok(Ordinary(plan, map)) if host == "ios" => {
                match exact_apple_tool::build::fixed_answers(map.compiled_app_root(), plan) {
                    Ok(plan) => Some((plan, map, false)),
                    Err(why) => {
                        target_findings.push(Diagnostic::new(ids::CHECK_FINDING, why));
                        None
                    }
                }
            }
            Ok(Ordinary(plan, map)) => Some((plan, map, false)),
            Ok(Collection(coll)) if host == "ios" => {
                account = coll.plan.account_partition().is_some();
                match exact_apple_tool::build::admit_ios_collection(&path, coll) {
                    Ok((plan, map)) => Some((plan, map, true)),
                    Err(failure) => {
                        target_findings = failure.outcome().findings;
                        None
                    }
                }
            }
            Ok(Collection(coll)) => {
                account = coll.plan.account_partition().is_some();
                let admission: Result<(), exact_linux_api::Refusals> = match host {
                    "linux" => super::linux::check_collection(&coll.map, coll.envelope, &coll.plan),
                    "macos" => exact_macos::admit::admit_collection(&coll).map_err(Into::into),
                    "windows" => Err(super::windows::COLLECTION.into()),
                    "android" => contract::check_android_collection(&coll.plan).map_err(Into::into),
                    _ => Ok(()),
                };
                match admission {
                    Ok(()) => {}
                    Err(message) => {
                        if matches!(host, "macos" | "linux") {
                            let ctx = admit::AdmissionContext {
                                plan: coll.plan.plan(),
                                map: &coll.map,
                                cwd: &request.cwd,
                                host,
                            };
                            // Replace the account product's first link error with all its binding sites.
                            if (host == "linux"
                                && admit::linux_findings(&ctx, &message, &mut findings))
                                || (host == "macos"
                                    && calculations(&ctx, &mut findings).as_deref()
                                        == Some(&*message))
                            {
                                return None;
                            }
                        }
                        let mut finding =
                            Diagnostic::new(ids::CHECK_FINDING, String::from(message));
                        finding.range =
                            exact_apple_tool::build::collection_declaration_range(&coll.map);
                        target_findings.push(finding);
                        return None;
                    }
                }
                // The Android host draws this plan as it draws any other.
                Some((coll.plan.into_plan(), coll.map, host != "android"))
            }
            Err(errors) => {
                report.diagnostics.retain(|d| d.error.is_warning());
                session.add_target_errors(&path, report, errors);
                None
            }
        }?;
        if host == "macos"
            && (!direct_profile(request) || request.flags.get("unsigned") == Some(&true))
        {
            if let Err(why) = exact_macos::build::require_no_helper(map.compiled_app_root()) {
                target_findings.push(Diagnostic::new(ids::CHECK_FINDING, why));
                return None;
            }
        }
        Some((host, plan, map, is_origin, account))
    });
    session.add_target_warnings(&path, report);
    let mut holes = Vec::new();
    let mut unmapped = Vec::new();
    let mut activities = None;
    let mut regions = None;

    let mut ranges = std::collections::BTreeMap::<&Path, _>::new();
    let mut locate = |file, text, span: contract_syntax::Span| {
        let lookup = ranges.entry(file).or_insert_with_key(|path| {
            let name = rel_display(&request.cwd, &path.to_string_lossy());
            contract::edits::diagnostic_ranges(name, text)
        });
        lookup(span)
    };
    if let Some(text) = report.files.get(&report.file) {
        let root = path.parent().unwrap_or(&request.cwd);
        let (test_file, errors) = test_steps(text, root, target, request.host);
        for (span, why) in errors {
            let mut diag = Diagnostic::new(ids::CHECK_FINDING, why);
            diag.range = locate(&path, text, span);
            findings.push(diag);
        }
        // A test file gets its root component from the app. It must still check something.
        let named = target.ends_with(".test.contract");
        let empty = named
            && contract::tests(text).is_ok_and(|tests| tests.is_empty())
            && contract::properties(text).is_ok_and(|properties| properties.is_empty());
        if empty {
            for item in &mut report.diagnostics {
                if item.error.id == "analyze-no-component" {
                    item.error.message = "a test file needs a test or a property".into();
                }
            }
        } else if named || test_file || !findings.is_empty() {
            report
                .diagnostics
                .retain(|d| d.error.id != "analyze-no-component");
            report.ok = report.error_count() == 0;
        }
    }
    let mut source_range = |file, span| {
        let text = report.files.get(Path::to_string_lossy(file).as_ref())?;
        locate(file, text.as_str(), span)
    };
    for item in &report.diagnostics {
        let err = &item.error;
        if let Some(finding) = err.module_finding() {
            findings.push(finding);
            continue;
        }
        let id = diag_id_for(err);
        let is_generic = id == ids::CHECK_FINDING || id == ids::CHECK_WARNING;
        let mut diag = compiler_diagnostic(id, err);
        let file = err.file.as_deref().unwrap_or(Path::new(&report.file));
        let key = file.to_string_lossy();
        if let Some(info) = &item.hole {
            diag = diag.expected(info.expected.clone()).actual("?");
            let mut h = contract::edits::hole_info_json(info);
            h["file"] = json!(rel_display(&request.cwd, &key));
            h["line"] = json!(err.span.line);
            h["col"] = json!(err.span.col);
            h["end_col"] = json!(err.span.end_col);
            holes.push(h);
        }
        diag.range = source_range(file, err.span);
        for related in &err.related {
            let path = related.file.as_deref().unwrap_or(file);
            if let Some(range) = source_range(path, related.span) {
                diag = diag.related(range, &related.note);
            }
        }

        if item.fixes.is_empty() && !is_generic {
            diag = diag.fix(Fix::command(
                format!("Explain `{}`", id.name),
                Applicability::None,
                ["exact", "explain", id.name],
            ));
        }
        diag.fixes
            .extend(item.fixes.iter().map(|fix| to_diag_fix(&request.cwd, fix)));
        if diag.range.is_none() {
            let rel_file = rel_display(&request.cwd, &key);
            unmapped.push(format!("{rel_file}:{}: {}", err.span.line, id.name));
        }
        findings.push(diag);
    }

    for mut diagnostic in target_findings {
        if let Some(range) = &mut diagnostic.range {
            if !range.file.starts_with("exact:") {
                let file = path.parent().unwrap_or(&request.cwd).join(&range.file);
                range.file = rel_display(&request.cwd, &file.to_string_lossy());
            }
        }
        findings.push(diagnostic);
    }
    if let Some((host, mut plan, ref map, is_origin, account)) = admission_plan {
        if !is_origin {
            match host {
                "ios" => ios::select_scroll_views(&mut plan, map),
                "macos" => exact_macos::admit::select_scroll_views(&mut plan, map),
                "android" => map.select_native_scroll_views(&mut plan, host, |_, _| ()),
                "linux" => super::linux::select_scroll_views(map, &mut plan),
                "windows" => {
                    super::windows::select_scroll_views(map.compiled_app_root(), map, &mut plan)
                }
                _ => (),
            }
        }
        let app_dir = map.compiled_app_root();
        let release = request.flags.get("release") == Some(&true);
        let manifest_file;
        if let Some((manifest, bytes)) = map.admitted_manifest().filter(|_| host == "android") {
            // Play's worker takes the icon from `--icon` and sets its own version.
            let play = profile(request).is_some_and(|p| p.eq_ignore_ascii_case("play"));
            if matches!(request.verb, "check" | "build") && !play {
                findings.extend(icon_warning(manifest, app_dir, "Android"));
                if let Err(message) =
                    exact_android_tool::HybridVerifyOptions::check_apk_version(manifest)
                {
                    findings.push(Diagnostic::new(ids::CHECK_FINDING, message));
                }
            }
            let surfaces = manifest.json["surfaces"].as_object();
            let draws = manifest.json.pointer("/worlds/world").is_some()
                || surfaces.is_some_and(|rows| !rows.is_empty());
            match exact_android_tool::minimum_sdk(&manifest.json, draws) {
                // Packaging checks these alongside the libraries produced by Gradle.
                Ok(api) if request.verb == "check" || request.flags.get("plan") == Some(&true) => {
                    if let Err(message) = exact_android_tool::check_manifests(&plan, app_dir, api) {
                        findings.push(Diagnostic::new(ids::CHECK_FINDING, message));
                    }
                }
                Ok(_) => {}
                Err(message) => {
                    manifest_file = app_dir.join("app.json");
                    let mut finding = Diagnostic::new(ids::CHECK_FINDING, message);
                    finding.range =
                        contract::Manifest::android_minimum_span(bytes).and_then(|span| {
                            locate(&manifest_file, std::str::from_utf8(bytes).ok()?, span)
                        });
                    findings.push(finding);
                }
            }
        }
        match check_standalone(request, host, &plan, map) {
            Ok(missing) => tools = missing,
            Err(why) => findings.push(Diagnostic::new(ids::CHECK_FINDING, why)),
        }
        let settings = map.admitted_manifest().map(|(manifest, _)| &manifest.json);
        if host == "macos" && profile(request).is_some_and(|p| p.eq_ignore_ascii_case("app-store"))
        {
            if let Some(reason) = settings.and_then(exact_macos::build::store_grant_refusal) {
                findings.push(Diagnostic::new(ids::CHECK_FINDING, reason).actual("grants"));
            }
        }
        for key in ["shortcuts", "file_handlers"] {
            if host == "web"
                || (host == "macos" && key == "file_handlers")
                || (host == "ios" && key == "shortcuts")
            {
                continue;
            }
            if settings.is_some_and(|m| m[key].get(0).is_some()) {
                let message = format!("`{key}` in app.json has no effect on {host}.");
                findings.push(Diagnostic::new(ids::CHECK_WARNING, message).actual(key));
            }
        }
        findings.extend(settings.and_then(|m| widgets_elsewhere(host, m)));
        if let Some(message) =
            exact_macos::admit::unsaved(&plan).filter(|_| host == "macos" && !is_origin)
        {
            findings.push(Diagnostic::new(ids::CHECK_WARNING, message).actual("app.id"));
        }
        let blank = |m: &Value| {
            let icon = exact_apple_stamp::icons::catalog(app_dir, m, false);
            m["icons"].get(0).is_some() && icon.is_ok_and(|sets| sets.is_empty())
        };
        if host == "ios" && settings.is_some_and(blank) {
            let message = "No PNG in `icons` of app.json has `\"sizes\": \"1024x1024\"`, so the app that `exact build ios` links whole has a blank icon. List an opaque PNG of 1024 × 1024 pixels with that size.";
            findings.push(Diagnostic::new(ids::CHECK_WARNING, message).actual("icons"));
        }
        if host == "macos" && request.verb == "check" {
            findings.extend(
                map.admitted_manifest()
                    .and_then(|(m, _)| icon_warning(m, app_dir, "macOS")),
            );
        }
        let manifest = map.admitted_manifest().filter(|_| host == "ios");
        if let Some((manifest, _)) = manifest.filter(|_| request.verb == "check") {
            findings.extend(minimum_os(request, manifest));
        }
        let instead = match host {
            "web" | "android" | "ios" => None,
            _ => Some("A world there receives one pointer, which its game reads with `pointers()`: remove this key."),
        };
        if let Some(instead) =
            instead.filter(|_| settings.is_some_and(|m| m["multiTouchWorlds"].get(0).is_some()))
        {
            let message =
                format!("`multiTouchWorlds` in app.json is not supported on {host}. {instead}");
            findings.push(Diagnostic::new(ids::CHECK_FINDING, message).actual("multiTouchWorlds"));
        }
        // The other views of the app that the iPhone build carries.
        let ios = map.admitted_manifest().filter(|_| host == "ios");
        let widgets =
            ios.map(|(manifest, _)| widgets(app_dir, manifest, &plan, is_origin, account));
        let android = map.admitted_manifest().filter(|_| host == "android");
        let unshown = android.map(|(manifest, _)| android_activities(app_dir, manifest));
        let android = android.map(|(manifest, _)| android_widgets(app_dir, manifest, &plan));
        let mut refused = match widgets.or(android).unwrap_or_else(|| Ok(Vec::new())) {
            Ok(warnings) => {
                findings.extend(warnings);
                Vec::new()
            }
            Err(refused) => refused,
        };
        refused.extend(unshown.unwrap_or_default());
        let watch = ios
            .filter(|_| request.flags.get("release") != Some(&true))
            .and_then(|(manifest, _)| manifest.watch().ok().flatten());
        let watch = watch.map(|entry| exact_apple_tool::build::compile_watch(app_dir, &entry));
        let watch = watch.and_then(|result| match result {
            Ok(product) => Some(product),
            Err(errors) => {
                refused.extend(errors);
                None
            }
        });
        for err in refused {
            let mut finding = compiler_diagnostic(ids::CHECK_FINDING, &err);
            let source = err.file.as_deref();
            let source = source.and_then(|file| Some((file, std::fs::read_to_string(file).ok()?)));
            finding.range = source.and_then(|(file, text)| {
                let name = rel_display(&request.cwd, &file.to_string_lossy());
                contract::edits::diagnostic_ranges(name, &text)(err.span)
            });
            findings.push(finding);
        }
        let ctx = admit::AdmissionContext {
            plan: &plan,
            map,
            cwd: &request.cwd,
            host,
        };
        if host == "macos" && exact_core_plan::text_size_limit(&plan) {
            let key = "style.max_text_size";
            let message = "macOS ignores `-exact-max-text-size` because Exact uses a fixed body size there. Keep the limit for iOS or omit it on macOS.";
            let mut warning = Diagnostic::new(ids::CHECK_WARNING, message).actual(key);
            warning.range = admit::refusal_ranges(&ctx, Some(key), &Default::default())
                .into_iter()
                .next();
            findings.push(warning);
        }
        let android_url = (host == "android")
            .then(|| exact_core_link::android_open_url(&plan, app_dir, is_origin))
            .and_then(Result::err);
        let mut gaps = None;
        if !matches!(host, "linux" | "windows") && (preview || !is_origin) {
            let mut sites = admit::Sites::new();
            let (links, admission_host) = if preview {
                let accounts = is_origin && plan.needs_account_classification();
                let links = exact_core_plan::Links {
                    native: Some(&exact_core_plan::native_tables::NativeTables::PREVIEW),
                    ..exact_core_link::development(
                        &plan,
                        exact_core_plan::StyleColumn::Web,
                        accounts,
                    )
                }
                .with_clipboard_writer(exact_core_plan::clipboard_writer_required(&plan));
                (links, AdmissionHost::CURRENT)
            } else {
                contract::target_links(host, &plan)
            };
            let mut admission = links.admit_on(admission_host, &plan, |id, key| {
                sites.entry(key.to_owned()).or_default().insert(id);
            });
            if host == "ios" {
                if let (Ok(adm), Some((manifest, _))) = (&mut admission, map.admitted_manifest()) {
                    match exact_apple_tool::build::lower_app_intents(manifest, &plan, true, app_dir)
                    {
                        Ok(None) => {}
                        result => {
                            adm.missing.remove("table.tools");
                            if let Err((index, why)) = result {
                                let mut finding = Diagnostic::new(ids::CHECK_FINDING, why);
                                finding.range = admit::refusal_ranges(
                                    &ctx,
                                    Some("table.tools"),
                                    &Default::default(),
                                )
                                .into_iter()
                                .nth(index);
                                findings.push(finding);
                            }
                        }
                    }
                }
            }
            match admission {
                Ok(adm) if !adm.missing.is_empty() => gaps = Some((adm.missing, sites)),
                Err(err) => findings.push(Diagnostic::new(ids::CHECK_FINDING, err.to_string())),
                _ => {}
            }
        }
        let engine_admitted = gaps.is_none() && !findings.iter().any(is_error);
        if host == "ios" && !engine_admitted {
            calculations(&ctx, &mut findings);
        }
        let mut ios_refusals = Vec::new();
        // Prepared archives supply their own Info.plist and pictures, checked at export.
        let from_source = request.verb == "check"
            || (request.verb == "build" && request.string("store-input").is_none());
        if from_source && matches!(host, "ios" | "macos") {
            if let Err(message) = exact_apple_tool::build::drag_reads(&plan, map) {
                findings.push(Diagnostic::new(ids::CHECK_FINDING, message));
            }
            let refused = exact_apple_stamp::stamp::picture_refusals(app_dir, &plan, map);
            findings.extend(
                refused
                    .into_iter()
                    .map(|message| Diagnostic::new(ids::CHECK_FINDING, message)),
            );
        }
        if host == "ios" {
            if let Some((manifest, _)) = map
                .admitted_manifest()
                .filter(|(m, _)| from_source && exact_apple_stamp::icons::has_alternates(&m.json))
            {
                if let Err(message) =
                    exact_apple_stamp::icons::catalog(app_dir, &manifest.json, false)
                {
                    findings.push(
                        Diagnostic::new(ids::CHECK_FINDING, message).actual("alternate_icons"),
                    );
                }
            }
            match ios::check_ios_product(
                &plan,
                app_dir,
                is_origin,
                account,
                engine_admitted,
                release,
            ) {
                Err(errors) => {
                    for error in errors {
                        if let Some(mut range) = error.range {
                            range.file = rel_display(
                                &request.cwd,
                                &app_dir.join(range.file).to_string_lossy(),
                            );
                            findings.push(admit::host_finding(
                                error.message,
                                error.key,
                                error.guidance,
                                vec![range],
                            ));
                        } else {
                            ios_refusals.push(error);
                        }
                    }
                }
                Ok(advice) if from_source => {
                    findings.extend(advice.short.into_iter().map(|(field, message)| {
                        Diagnostic::new(ids::CHECK_WARNING, message).actual(field)
                    }));
                    for key in advice.unused {
                        if watch.as_ref().is_some_and(|w| w.uses_purpose(&key)) {
                            continue;
                        }
                        let field = format!("apple.permissions.{key}");
                        let message = format!(
                            "No selected iOS or watchOS provider copies {field:?} from app.json to Info.plist. Check the supported grants in modules/AUTHORING.md or remove the unused entry."
                        );
                        findings.push(Diagnostic::new(ids::CHECK_WARNING, message).actual(field));
                    }
                }
                Ok(_) => {}
            }
        }
        if let Some((mut missing, mut sites)) = gaps {
            if host == "ios" {
                admit::prefer_style_refusals(&plan, &mut missing, &mut sites, &mut ios_refusals);
            }
            admit::push_admission_missing(
                &ctx,
                &missing,
                &sites,
                |k, count, remaining| {
                    match (preview, host, k) {
                    (true, _, "command.openURL.reply") => Some(
                        "The preview cannot report whether a URL opened. Call openURL(url).".into(),
                    ),
                    (true, _, "command.canOpenURL") => ios::format_refusal_guidance(k).1,
                    (true, _, _) => None,
                    (_, "ios", "style-binding.computed") => {
                        exact_core_link::uikit_filter_repair(&plan, count, remaining?)
                    }
                    (_, "android", "command.openURL.reply") => {
                        android_url.as_ref().map(|(_, message)| message.clone())
                    }
                    (_, "android", "value.style.rotate" | "value.style.rotate_axis") => {
                        Some(CANVAS_ROTATION.into())
                    }
                    (_, "android", "value.style.text_shadow" | "value.style.shadow_clip" | "value.style.shadow_pair") => {
                        Some("Apply `text-shadow` to a single text label with visible overflow and no filter.".into())
                    }
                    (_, "android", "value.style.filter") => {
                        Some(exact_core_link::ANDROID_FILTER_REPAIR.into())
                    }
                    (_, "android", "style-binding.computed") => {
                        exact_core_link::uikit_filter_repair(&plan, count, remaining?)
                            .map(|_| exact_core_link::ANDROID_FILTER_REPAIR.into())
                    }
                    (_, "android", "prop.navigationDetent") => Some(ANDROID_DETENT.into()),
                    // The repair for every other host follows.
                    (_, "android", "value.style.fit") => None,
                    (_, "ios", _) => {
                        ios::refusal_guidance(&plan, k, remaining.into_iter().flatten())
                    }
                    (_, "macos", _) => {
                        exact_macos::refusal_guidance(&plan, k, remaining.into_iter().flatten())
                    }
                    _ => ios::format_refusal_guidance(k).1,
                }
                },
                &mut findings,
            );
        }
        if !is_origin {
            findings.extend(admit::app_module(&ctx, request));
            findings.extend(admit::android_driver(&ctx, request.verb));
        }
        if host == "linux" {
            if !is_origin {
                match super::linux::check(map, &plan) {
                    Ok(app) => {
                        if app.provider(&plan).has_activities() {
                            use exact_linux_api::activity;
                            activities = Some((activity::summary(&app), activity::report(&app)));
                        }
                        regions = app.regions;
                    }
                    Err(message) => {
                        if !admit::linux_findings(&ctx, &message, &mut findings) {
                            let message = String::from(message);
                            findings.push(Diagnostic::new(ids::CHECK_FINDING, message));
                        }
                    }
                }
            }
        }
        let mut android_queries = false;
        let previous = findings.len();
        let mut in_app_module = Vec::new();
        let mut refuse = |message: String, key: Option<String>, hint: Option<String>, sites| {
            // The desktop presenters group unsupported engine bindings in one message.
            let (message, key, hint, sites) =
                if key.is_none() && message.contains("layout.position.fixed") {
                    let sites = plan
                        .bindings
                        .iter()
                        .enumerate()
                        .filter(|(_, b)| exact_core_plan::fixed_position(&plan, b))
                        .map(|(i, _)| AdmissionSite::Binding(exact_plan::BindingsId(i as u32)))
                        .collect();
                    let hint = admit::FIXED_REPAIR;
                    (
                        format!("{message}. {hint}"),
                        Some("layout.position.fixed".into()),
                        Some(hint.into()),
                        sites,
                    )
                } else {
                    (message, key, hint, sites)
                };
            let ranges = admit::refusal_ranges(&ctx, key.as_deref(), &sites);
            if admit::reported_host_style(&findings[..previous], key.as_deref(), &ranges) {
                return;
            }
            findings.push(admit::host_finding(message, key, hint, ranges));
        };
        if !matches!(host, "ios" | "macos") {
            for (id, key) in exact_core_plan::native_tables::media_parts(&plan, true) {
                let name = key.trim_start_matches("prop.");
                let hint = format!(
                    "Remove `{name}` from the audio or build a standalone iOS or macOS app."
                );
                refuse(
                    format!("The `{host}` host cannot play part of an audio file. {hint}"),
                    Some(key.into()),
                    Some(hint),
                    [AdmissionSite::Binding(id)].into(),
                );
            }
        }
        if matches!(host, "linux" | "windows") {
            for (id, key) in exact_core_plan::native_tables::video_parts(&plan) {
                let name = key.trim_start_matches("prop.");
                let hint =
                    format!("Remove `{name}` or use a video on the web, iOS, macOS or Android.");
                refuse(
                    format!("The `{host}` host cannot play part of a video. {hint}"),
                    Some(key.into()),
                    Some(hint),
                    [AdmissionSite::Binding(id)].into(),
                );
            }
        }
        if host == "windows" {
            for refusal in super::windows::check(app_dir, map, &plan) {
                refuse(
                    refusal.message,
                    None,
                    None,
                    refusal.sites.into_iter().collect(),
                );
            }
        } else if host == "android" {
            let session = map
                .admitted_manifest()
                .and_then(|(manifest, _)| manifest.json["audio_session"].as_str());
            if let Err(message) = exact_core_link::android_background_playback(&plan, session) {
                refuse(
                    message.into(),
                    Some("prop.audiovisualBackgroundPlaybackPolicy".into()),
                    Some(message.into()),
                    Default::default(),
                );
            }
            let pack = request.args.get("host-pack").is_some_and(Option::is_some);
            let queries = admit::android_queries(&ctx, request, pack, is_origin);
            let streams = (map.admitted_manifest())
                .map_or(Ok(String::new()), |(m, _)| m.android_streams(&plan, !pack));
            if let Err(refusal) = streams {
                let key = Some("event_streams".into());
                let site = refusal.resource.map(AdmissionSite::Resource);
                refuse(refusal.message, key, None, site.into_iter().collect());
            }
            if pack {
                let mut unsupported = |feature: &str| {
                    refuse(
                        format!("Android host packs do not support {feature}."),
                        None,
                        Some("Build this app on macOS or Linux without --host-pack.".into()),
                        Default::default(),
                    );
                };
                if queries.is_ok() && exact_core_plan::has_app_sources(&plan) {
                    unsupported("app sources");
                }
                if exact_core_link::plan_uses_native_views(&plan) {
                    unsupported("native views");
                }
                for row in &plan.modules {
                    let id = plan.str(row.package);
                    if id.starts_with("local/") {
                        let name = plan.str(row.declared);
                        let package = exact_module_schema::local::provider_interface(id);
                        unsupported(&format!("{name} from {package}"));
                    }
                }
            }
            android_queries = matches!(queries, Ok(true));
            if let Err(message) = queries {
                refuse(
                    message,
                    Some("rust.module.package".into()),
                    None,
                    Default::default(),
                );
            }
            if plan.account_call().is_some() {
                if let Err(reason) = exact_android_tool::account_provider(app_dir) {
                    refuse(reason, Some("auth.android".into()), None, [].into());
                }
            }
            for issue in exact_core_link::android_presenter_refusals(&plan) {
                refuse(
                    issue.message,
                    Some(issue.key),
                    Some(issue.repair),
                    issue.sites,
                );
            }
            if exact_core_link::plan_uses_vectors(&plan) {
                let (_, issues) = exact_vector::lower::lower_catalogue(
                    &plan,
                    None,
                    exact_vector::Catalogue::Android,
                );
                for issue in issues {
                    let node = exact_plan::NodesId(issue.site);
                    let site = issue.binding.map_or(AdmissionSite::Node(node), |id| {
                        AdmissionSite::NodeBinding(node, id)
                    });
                    refuse(
                        format!(
                            "Android cannot draw this SVG ({}). {}",
                            issue.what, issue.fix
                        ),
                        Some("host.android.vector".into()),
                        Some(issue.fix),
                        [site].into(),
                    );
                }
            }
            for (node, message) in exact_android_tool::shader_refusals(&plan, app_dir) {
                refuse(
                    message,
                    Some("surface.shader".into()),
                    Some(exact_android_tool::SHADER_FIX.into()),
                    [AdmissionSite::Node(node)].into(),
                );
            }
            if let Err(message) = exact_android_tool::check_videos(app_dir, &plan) {
                refuse(message, None, None, [].into());
            }
            if !is_origin {
                if let Err(refusal) = exact_android_tool::canvas_capture(&plan, app_dir) {
                    refuse(refusal.message, Some(refusal.key.into()), None, [].into());
                }
                if let Err(message) = exact_android_tool::show_file(&plan, app_dir) {
                    let key = exact_android_tool::SHOW_FILE.into();
                    refuse(message, Some(key), None, [].into());
                }
            }
            if let Some((key, message)) = android_url {
                if is_origin || key != "command.openURL.reply" {
                    refuse(message, Some(key.into()), None, [].into());
                }
            }
        } else if host == "macos" {
            if let Err(refusals) = exact_macos::admit::check_macos_product(
                &plan,
                app_dir,
                Some(map),
                is_origin,
                account,
                engine_admitted,
                release,
            ) {
                for r in refusals {
                    if let Some(mut range) = r.range {
                        let file = app_dir.join(&range.file);
                        range.file = rel_display(&request.cwd, &file.to_string_lossy());
                        let ranges = vec![range];
                        let finding = admit::host_finding(r.message, r.key, r.guidance, ranges);
                        in_app_module.push(finding);
                        continue;
                    }
                    refuse(r.message, r.key, r.guidance, r.sites);
                }
            } else if settings.is_some_and(|m| m["file_handlers"].get(0).is_some())
                && !standalone::is_standalone(request, host)
            {
                refuse(
                    exact_macos::admit::VIEWER_STANDALONE.into(),
                    Some("file_handlers".into()),
                    None,
                    [].into(),
                );
            } else if let Err(message) = exact_macos::MacosAppConfig::load(app_dir)
                .and_then(|config| config.check_containers(app_dir))
            {
                refuse(message, Some("host.macos.manifest".into()), None, [].into());
            }
        }
        if preview || host == "android" {
            if let Err(message) =
                exact_core_link::app_clipboard_writer(&plan, &app_dir.join("app.json"))
            {
                refuse(message, Some("command.copyText".into()), None, [].into());
            }
        }
        for r in ios_refusals {
            let sites = r.sites().collect();
            refuse(r.message, r.key, r.guidance, sites);
        }
        findings.append(&mut in_app_module);
        if release && !findings.iter().any(is_error) {
            findings.extend(admit::release_inputs(&ctx, is_origin, android_queries));
        }
        if let Some(Err(why)) = map.admitted_manifest().map(|(m, _)| {
            m.check_files(app_dir, host)
                .and_then(|()| m.check_assets(app_dir, host, &plan))
        }) {
            findings.push(Diagnostic::new(ids::CHECK_FINDING, why));
        }
        // Another command that runs this check has no such argument.
        let pack = (request.args.get("host-pack")).and_then(|_| request.string("host-pack"));
        let admitted = host == "ios" && !findings.iter().any(is_error);
        if let Some(pack) = pack.filter(|_| admitted && request.verb == "check") {
            findings.extend(super::release::check_host_pack(request, app_dir, pack));
        }
        // `--strict` fails on a warning, so it omits what a shipped app runs without.
        let warn = request.verb == "check" && !request.flag("strict");
        if warn && !findings.iter().any(is_error) {
            let own = |id: &&str| id.starts_with("local/");
            let modules = host == "ios" && plan.package_extensions().values().any(own);
            let refusal = modules.then(|| super::dev::module_refusal(app_dir, false));
            if let Some(Err((message, setting))) = refusal {
                // Built from a checkout, `exact dev ios` links the whole app instead.
                let fix = Fix::command(
                    "On a Mac, a CLI built from an Exact checkout links this app whole and opens it",
                    Applicability::None,
                    ["exact", "dev", "ios"],
                );
                let finding = Diagnostic::new(ids::CHECK_WARNING, message);
                findings.push(finding.actual(setting.unwrap_or("modules".into())).fix(fix));
            }
            let (mut warned, mut sources) = (contract::unheeded_uses(&plan, host), None);
            if host == "ios" && !is_origin {
                warned.extend(ios::development_styles(&plan, false));
                let manifest = map.admitted_manifest().map(|(m, _)| m);
                warned.extend(ios::unplaced_tabs(&plan, manifest));
                warned.extend(ios::menu_warnings(&plan));
                sources = exact_apple_tool::build::resident::unlinked_sources(&plan, app_dir);
            }
            let warned = contract::by_message(warned).into_iter();
            for (sites, message) in warned.chain(sources.map(|why| ([].into(), why))) {
                let mut ranges = admit::refusal_ranges(&ctx, None, &sites).into_iter();
                let mut warning = Diagnostic::new(ids::CHECK_WARNING, message);
                warning.range = ranges.next();
                findings.push(ranges.fold(warning, |w, range| w.related(range, "Here too.")));
            }
            for (range, message) in map.backdrop_notes(host) {
                let mut note = Diagnostic::new(ids::CHECK_WARNING, message);
                note.range = Some(range);
                findings.push(note);
            }
        }
    }

    // Without an admission the errors are those of a check for no host.
    if let Some(host) = request.host.filter(|_| unchecked.is_none()) {
        super::platform_arms::explain((&request.cwd, &path, host), session, &mut findings);
    }
    let error_count = findings.iter().filter(|d| is_error(d)).count();
    let overall_ok = report.ok && error_count == 0;
    let mut text = if overall_ok && findings.is_empty() {
        match request.host.as_deref() {
            Some(host) => format!("{target} ({host}): ok"),
            None => format!("{target}: ok"),
        }
    } else {
        unmapped.join("\n")
    };
    if let Some(host) = unchecked {
        text = format!("Fix these errors to see what {host} refuses.\n{text}");
    }
    let mut result = json!({ "file": target, "ok": overall_ok, "errors": error_count, "holes": holes, "grammar": null });
    if let Some((message, report)) = activities {
        text.push('\n');
        text.push_str(&message);
        result["activities"] = report;
    }
    if let Some(profile) = regions {
        text.push('\n');
        text.push_str(&profile.summary());
        result["regions"] = profile.report();
    }
    let mut out = Outcome::new(result, text);
    out.findings = findings;
    (out, tools)
}

// An app can include hostless tests. Only check the selected test file
// or a case that explicitly asks for this host.
fn test_steps(
    text: &str,
    root: &Path,
    target: &str,
    host: Option<&str>,
) -> (bool, Vec<(contract_syntax::Span, String)>) {
    let host_step = host.is_some() && (text.contains("burst") || text.contains("fail"));
    if !host_step && !text.contains("stored") {
        return (false, vec![]);
    }
    let Some(file) = contract_syntax::parse_source_partial(text, 0)
        .map_or_else(|partial| partial.file.map(|file| *file), Some)
    else {
        return (false, vec![]);
    };
    let tests_only = file.components.is_empty() || target.ends_with(".test.contract");
    let selected = file.tests.iter().filter(|t| match host {
        None => true,
        Some(_) if t.hosts.is_empty() => tests_only,
        Some(host) => t.hosts.iter().any(|h| h == host),
    });
    if selected.clone().next().is_none() {
        return (false, vec![]);
    }
    let steps = file.launch.iter().chain(selected.flat_map(|t| &t.steps));
    if host.is_none() && !steps.clone().any(|s| s.secret_step().is_some()) {
        return (false, vec![]);
    }
    let errors = match host {
        None => contract::check_test_secrets(root, steps),
        Some(host) => steps
            .filter_map(|step| Some((step.span(), step.host_refusal(host)?)))
            .collect(),
    };
    (tests_only, errors)
}

#[cfg(test)]
#[path = "check_tests.rs"]
mod tests;
