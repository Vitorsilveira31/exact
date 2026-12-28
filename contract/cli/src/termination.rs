use crate::{sources::Sources, CompileError, CompileSession, Manifest, SourceMap};
use contract_lower::{
    termination::{grouped, Check, Coverage, Finding, Stop, OUTLET_VISITS},
    Bound, CaptureSites, Site, Sites, LIST_STEP_LIMIT,
};
use exact_plan::{Plan, RegionKind};
use std::{collections::BTreeMap, path::Path};

/// The compiler's termination evidence for an admitted app plan.
#[derive(Default)]
pub struct Termination {
    /// Visits by kind compared to the plan's own body tables.
    pub coverage: Coverage,
    /// Sites with list-step work.
    pub list_sites: usize,
    /// Distinct bytecode sites where a list may be iterated.
    pub list_loops: usize,
    /// Keyed render loops checked.
    pub render_loops: usize,
    /// Largest per-evaluation step bound among the checked sites.
    pub max_list_steps: u64,
    /// Largest per-render row bound across the checked loops.
    pub max_render_rows: u64,
    /// Distinct list types declaring a maximum in the plan.
    pub declared_maxima: usize,
    /// Only an `outlet` takes every retained visit, so no edit of the app bounds their number.
    pub outlet_visits: bool,
    /// Advisory warnings that keep the fact open.
    pub warnings: Vec<Finding<CompileError>>,
}

/// The places one cause leaves open, and what an edit can do about it.
struct Open<'a> {
    editable: bool,
    /// The warning at each site, file, line and column.
    places: BTreeMap<PlaceKey, &'a CompileError>,
    advice: Vec<&'static str>,
    /// Where it takes the fewest rows to pass the limit.
    stop: Option<(&'a Stop, String)>,
    /// Other inputs without a limit, each at some of these places and at no other.
    also: Vec<&'a str>,
}

/// Why some hundreds of rows pass the limit, and the lookup that takes one step for each row.
const NESTED: &str = "It goes through a list again for each item, as `rows.filter(r => !ids.includes(r.id))` does. To look up ids, pass them as one text to a `fn`: `without(rows, `|${ids.join(\"|\")}|`)` with `fn without(rows: Row[], ids: string) -> Row[] = rows.filter(r => !ids.includes(`|${r.id}|`))`.";

/// How many places, or other inputs, a warning names. An edit is most often at the first.
const PLACES: usize = 6;

/// A place in the order an author looks: first whether its line is unknown and whether it is
/// in the view, without a name to look for. Then its file, line, column and site.
type PlaceKey = ((bool, bool), String, u32, u32, String);

/// Add the edits of `more` that `advice` lacks. Of two that differ in a length, the shorter
/// one holds at every place.
fn add_advice(advice: &mut Vec<&'static str>, more: &[&'static str]) {
    let words = |edit: &str| edit.replace(|c: char| c.is_ascii_digit(), "");
    let length = |edit: &str| -> Option<u64> {
        let ends = edit.rsplit_once("(0, ")?.1;
        ends.split_once(')')?.0.parse().ok()
    };
    for &edit in more {
        match advice.iter_mut().find(|known| words(known) == words(edit)) {
            Some(known) if length(edit) < length(known) => *known = edit,
            Some(_) => {}
            None => advice.push(edit),
        }
    }
}

/// The first `shown` of `all`, and how many more there are.
fn the_first(mut all: Vec<String>, shown: usize) -> String {
    let more = all.len().saturating_sub(shown);
    all.truncate(shown);
    if more > 0 {
        all.push(format!("and {more} more"));
    }
    all.join(", ")
}

/// Put each input under one that has no limit at the same places and more, if there is one:
/// until that one is capped, each of those places keeps a warning.
fn join<'a>(open: Vec<(&'a str, Open<'a>)>) -> Vec<(&'a str, Open<'a>)> {
    let size = |i: usize| (open[i].1.places.len(), std::cmp::Reverse(i));
    let under: Vec<Option<usize>> = (0..open.len())
        .map(|i| {
            let (_, inner) = &open[i];
            (0..open.len())
                .filter(|&j| {
                    let (_, outer) = &open[j];
                    size(j) > size(i)
                        && inner.editable
                        && outer.editable
                        && inner.places.keys().all(|p| outer.places.contains_key(p))
                })
                .max_by_key(|&j| size(j))
        })
        .collect();
    let mut kept: Vec<Option<(&str, Open<'_>)>> = open.into_iter().map(Some).collect();
    for (i, outer) in under.into_iter().enumerate() {
        let Some(outer) = outer else { continue };
        let Some((name, inner)) = kept[i].take() else {
            continue;
        };
        if let Some((_, outer)) = &mut kept[outer] {
            outer.also.push(name);
            add_advice(&mut outer.advice, &inner.advice);
        }
    }
    kept.into_iter().flatten().collect()
}

/// One warning for the findings over the limit that repeat the same derive and need the same
/// edit, in full at the worst place. The other places follow with the list steps each takes.
fn worst(findings: &[Finding<CompileError>], source: &str, app: &Path) -> Vec<CompileError> {
    let steps = |f: &Finding<_>| f.stop.as_ref().and_then(|stop| stop.steps);
    let mut over: Vec<_> = findings.iter().filter(|f| steps(f).is_some()).collect();
    // Of two about equal ones, a derive or an action has a name to look for.
    let times = |f: &Finding<_>| steps(f).map(|n| n.div_ceil(LIST_STEP_LIMIT));
    over.sort_by_key(|f| (std::cmp::Reverse(times(f)), f.site.starts_with("render")));
    let mut groups: Vec<(&Finding<_>, Vec<String>)> = Vec::new();
    for finding in over {
        let derive = |f: &Finding<_>| f.stop.as_ref().and_then(|stop| stop.repeated.clone());
        // What an edit does there, whatever the length it gives.
        let edit = |f: &Finding<CompileError>| -> String {
            let (_, edit) = f.error.message.split_once("65,536.").unwrap_or_default();
            edit.chars().filter(|c| !c.is_ascii_digit()).collect()
        };
        let same =
            |first: &Finding<_>| derive(first) == derive(finding) && edit(first) == edit(finding);
        let known = (groups.iter_mut()).find(|(first, _)| same(first));
        let Some((_, others)) = known else {
            groups.push((finding, Vec::new()));
            continue;
        };
        let span = finding.error.span;
        let place = place(&file(&finding.error, source, app), span.line, span.col);
        let steps = grouped(steps(finding).unwrap_or_default());
        others.push(format!("{place} {} ({steps} steps)", finding.site));
    }
    let message = |(first, others): (&Finding<CompileError>, Vec<String>)| {
        let mut error = first.error.clone();
        if !others.is_empty() {
            let others = the_first(others, PLACES);
            error.message += &format!(" Also over the limit: {others}.");
        }
        error
    };
    groups.into_iter().map(message).collect()
}

fn place(file: &str, line: u32, col: u32) -> String {
    match line {
        0 => file.into(),
        _ => format!("{file}:{line}:{col}"),
    }
}

fn file(error: &CompileError, source: &str, app: &Path) -> String {
    let file = error.file.as_deref().unwrap_or(Path::new(source));
    // The entry keeps the path it was given, which can reach the app through a link.
    let given = Path::new(source).parent().unwrap_or(app);
    let inner = file.strip_prefix(app).or_else(|_| file.strip_prefix(given));
    inner.unwrap_or(file).display().to_string()
}

/// Replace the list-step warnings of a check with one for each input that an edit can bound.
/// `exact verify` also names the limits of the analysis ([`Termination::limits`]).
pub(crate) fn group(
    plan: &Plan,
    file: &contract_syntax::File,
    map: (&Sites, &Sources),
    path: &Path,
    app: &Path,
    out: &mut Vec<CompileError>,
) {
    let bound = |w: &CompileError| w.id == "lower-termination-bound";
    if out.iter().any(bound) {
        out.retain(|w| !bound(w));
        let mut warnings = warnings(Check::new(plan), map);
        warnings.retain(|w| bound(&w.error));
        let report = Termination {
            warnings,
            outlet_visits: !contract_lower::walks_visits(file),
            ..Termination::default()
        };
        let (alone, grouped) = report.grouped(&path.to_string_lossy(), app);
        let own = grouped.into_iter().filter(|(limit, _)| !limit);
        out.extend(alone.into_iter().chain(own.map(|(_, error)| error)));
    }
}

impl Termination {
    /// One line for each cause of the warnings, with its places. Those that an edit can
    /// bound come first. [`Self::limits`] has those of the analysis itself.
    pub fn causes(&self, source: &str, app: &Path) -> Vec<String> {
        let (alone, grouped) = self.grouped(source, app);
        let alone = alone.into_iter().map(|error| {
            let file = file(&error, source, app);
            let place = place(&file, error.span.line, error.span.col);
            format!("{place}: {}", error.message)
        });
        alone.chain(messages(grouped, false)).collect()
    }

    /// One line, with its places and the reason, for each bound that the analysis cannot
    /// prove and no edit of the app can set.
    pub fn limits(&self, source: &str, app: &Path) -> Vec<String> {
        messages(self.grouped(source, app).1, true).collect()
    }

    /// The warnings that name no input, then one for each input at the first of its places,
    /// with whether it is a limit of the analysis.
    fn grouped(&self, source: &str, app: &Path) -> (Vec<CompileError>, Vec<(bool, CompileError)>) {
        let mut alone = worst(&self.warnings, source, app);
        let mut open: Vec<(&str, Open<'_>)> = Vec::new();
        // Next to an input that no edit bounds, the advice also covers code that the
        // compiler writes for it. Prefer the advice from other findings.
        let shared = |f: &&Finding<_>| f.causes.iter().any(|cause| !cause.editable);
        let (shared, own): (Vec<_>, Vec<_>) = self.warnings.iter().partition(shared);
        for (finding, own) in own
            .iter()
            .map(|f| (f, true))
            .chain(shared.iter().map(|f| (f, false)))
        {
            let error = &finding.error;
            let (line, col) = (error.span.line, error.span.col);
            let file = file(error, source, app);
            if finding.causes.is_empty() && finding.stop.is_none() {
                alone.push(error.clone());
            }
            for cause in &finding.causes {
                let index = open.iter().position(|(input, _)| *input == cause.input);
                let index = index.unwrap_or_else(|| {
                    let editable = cause.editable;
                    let (places, advice, stop, also) = Default::default();
                    open.push((
                        &cause.input,
                        Open {
                            editable,
                            places,
                            advice,
                            stop,
                            also,
                        },
                    ));
                    open.len() - 1
                });
                let entry = &mut open[index].1;
                let site = finding.site.clone();
                let unnamed = site.starts_with("render") || site.starts_with("handler");
                entry
                    .places
                    .insert(((line == 0, unnamed), file.clone(), line, col, site), error);
                let rows = |stop: &Stop| stop.rows.unwrap_or(u64::MAX);
                if let Some(stop) = &finding.stop {
                    if (entry.stop.as_ref()).is_none_or(|(known, _)| rows(stop) < rows(known)) {
                        let site = format!("{} {}", place(&file, line, col), finding.site);
                        entry.stop = Some((stop, site));
                    }
                }
                if own || entry.advice.is_empty() {
                    add_advice(&mut entry.advice, &cause.advice);
                }
            }
        }
        open.sort_by_key(|(_, open)| !open.editable);
        let grouped = join(open).into_iter().map(|(input, open)| {
            // Nothing is to be done at each place of a cause that no edit bounds.
            let shown = if open.editable { PLACES } else { 3 };
            let places = (open.places.keys())
                .map(|(_, file, line, col, site)| format!("{} {site}", place(file, *line, *col)))
                .collect();
            let count = match open.places.len() {
                1 => String::new(),
                n => format!("{n} places: "),
            };
            let stop = open.stop.map(|(stop, site)| match stop.rows {
                Some(..1000) => format!(
                    "{} The first to get there is {site}. {NESTED} ",
                    stop.sentence
                ),
                _ => format!("{} ", stop.sentence),
            });
            let limit = self.outlet_visits && !open.editable;
            let advice = match limit {
                true => format!("{OUTLET_VISITS} No edit of the app bounds their number."),
                false => open.advice.concat(),
            };
            let mut message = format!(
                "{}{input}: nothing limits the resulting rows or list steps at {count}{}.{}",
                stop.unwrap_or_default(),
                the_first(places, shown),
                advice
            );
            if !open.also.is_empty() {
                let also = the_first(open.also.iter().map(|s| s.to_string()).collect(), PLACES);
                message += &format!(" These have no limit there either: {also}.");
            }
            let first = (*open.places.values().next().unwrap()).clone();
            (limit, CompileError { message, ..first })
        });
        (alone, grouped.collect())
    }
}

fn messages(grouped: Vec<(bool, CompileError)>, limits: bool) -> impl Iterator<Item = String> {
    let wanted = grouped
        .into_iter()
        .filter(move |(limit, _)| *limit == limits);
    wanted.map(|(_, error)| error.message)
}

/// Termination evidence for the live app and its manifest entries.
pub struct AppTermination {
    /// The main and each successfully compiled auxiliary entry.
    pub entries: Vec<EntryTermination>,
    /// A manifest, entry or warning placement that could not be checked.
    pub refused: Vec<String>,
}

/// The checked report identified by the manifest entry it belongs to.
pub struct EntryTermination {
    /// Category such as main, widget, activity or watch.
    pub kind: &'static str,
    /// The manifest entry's identifier.
    pub name: String,
    /// The entry source relative to the app directory.
    pub source: String,
    /// Bounds and named findings from this plan.
    pub report: Termination,
}

/// Check the running plan and the same auxiliary entries the manifest build admits. `target` is
/// the platform that the plan runs as without its host.
pub fn check_app_termination(plan: &Plan, app: &Path, target: Option<&str>) -> AppTermination {
    check_app(plan, app, target, true, CaptureSites::Verification)
}

/// Seed the body coverage check with a pass that skips the render bindings.
#[doc(hidden)]
pub fn check_app_termination_omitting_bindings(plan: &Plan, app: &Path) -> AppTermination {
    check_app(plan, app, None, false, CaptureSites::Verification)
}

/// Seed an auxiliary entry compile that does not return a source map.
#[doc(hidden)]
pub fn check_app_termination_without_entry_maps(plan: &Plan, app: &Path) -> AppTermination {
    check_app(plan, app, None, true, CaptureSites::None)
}

fn check_app(
    plan: &Plan,
    app: &Path,
    target: Option<&str>,
    render_bindings: bool,
    capture: CaptureSites,
) -> AppTermination {
    let source = "app.contract";
    let (report, unplaced) = check_plan(
        plan,
        &app.join(source),
        target,
        Check::with_render_bindings(plan, render_bindings),
    );
    let mut entries = vec![EntryTermination {
        kind: "main",
        name: "app".into(),
        source: source.into(),
        report,
    }];
    let mut refused = Vec::new();
    if let Some(error) = unplaced {
        refused.push(format!(
            "Cannot place termination warnings for main entry `app` ({source}): {error}"
        ));
    }
    let errors: Vec<String> = match Manifest::read(app) {
        Ok(manifest) => crate::snapshot::inspect_entries(
            app,
            &manifest,
            capture,
            None,
            None,
            |name, entry, mapped| {
                let check = Check::with_render_bindings(&entry.plan, render_bindings);
                let mut report = summarize(&entry.plan, &check);
                if check.has_warnings() {
                    if let Some(mapped) = mapped {
                        report.warnings = warnings(check, mapped);
                    } else {
                        let kind = entry.declaration.kind();
                        refused.push(format!(
                            "Cannot place termination warnings for {kind} `{name}`: the compiler returned no source map. Run exact verify again."
                        ));
                    }
                }
                entries.push(EntryTermination {
                    kind: entry.declaration.kind(),
                    name: name.into(),
                    source: entry.declaration.source().into(),
                    report,
                });
            },
        )
        .err()
        .into_iter()
        .flatten()
        .map(|error| error.to_string())
        .collect(),
        Err(error) => vec![error],
    };
    refused.extend(errors);
    AppTermination { entries, refused }
}

/// Check the built plan once. The walked plan's source map is needed only to place warnings.
pub fn check_termination(plan: &Plan, path: &Path) -> Result<Termination, String> {
    let (report, unplaced) = check_plan(plan, path, None, Check::new(plan));
    unplaced.map_or(Ok(report), Err)
}

fn check_plan(
    plan: &Plan,
    path: &Path,
    target: Option<&str>,
    check: Check<'_>,
) -> (Termination, Option<String>) {
    let mut report = summarize(plan, &check);
    if check.has_warnings() {
        let map = match source_map(path, plan, target) {
            Ok(map) => map,
            Err(error) => return (report, Some(error)),
        };
        report.outlet_visits = !map.walks_visits;
        report.warnings = warnings(check, map.parts());
    }
    (report, None)
}

fn summarize(plan: &Plan, check: &Check<'_>) -> Termination {
    let mut report = Termination {
        coverage: check.coverage(),
        list_loops: check.iteration_sites(),
        ..Termination::default()
    };
    for bound in check.bounds() {
        if bound.steps != Bound::AtMost(0) {
            report.list_sites += 1;
        }
        if let Bound::AtMost(n) = bound.steps {
            if n <= LIST_STEP_LIMIT {
                report.max_list_steps = report.max_list_steps.max(n);
            }
        }
        if matches!(bound.site, Site::RenderRegion(id) if plan.region(id).kind == RegionKind::Each)
        {
            report.render_loops += 1;
            if let Bound::AtMost(n) = bound.instances {
                report.max_render_rows = report.max_render_rows.max(n);
            }
        }
    }
    report.declared_maxima = plan
        .list_maxima
        .iter()
        .filter(|row| row.maximum > 0)
        .count();
    report
}

fn warnings(check: Check<'_>, (sites, sources): (&Sites, &Sources)) -> Vec<Finding<CompileError>> {
    let mut warnings = Vec::new();
    check.warnings(sites, |_, finding| {
        warnings.push(Finding {
            error: sources.resolve(CompileError::warning(finding.error)),
            site: finding.site,
            causes: finding.causes,
            stop: finding.stop,
        });
    });
    warnings
}

fn source_map(path: &Path, plan: &Plan, target: Option<&str>) -> Result<SourceMap, String> {
    let encoded = plan.encode();
    // The walked plan is the session's, which runs without a host, or that of a host's engine.
    let without_host = match target {
        Some(_) => CompileSession::for_test(target),
        None => CompileSession::for_target(None),
    };
    for mut session in [without_host, CompileSession::new()] {
        let (mapped, map) = session.compile_path_for_verification(path).map_err(|error| {
            format!(
                "The mapped compile failed. Resolve the diagnostic and run exact verify again. {error}"
            )
        })?;
        if mapped.encode() == encoded {
            return Ok(map);
        }
    }
    Err("the app changed while locating termination warnings. Run exact verify again.".into())
}

/// Request a source map if an unmapped list-step diagnostic fell back to
/// the component declaration.
pub(super) fn compile_file_warned(
    file: &contract_syntax::File,
    asset_root: Option<&Path>,
    strings: Option<std::sync::Arc<contract_types::strings::Strings>>,
    capture: CaptureSites,
    profile: contract_lower::Profile,
    out: &mut Vec<CompileError>,
) -> Result<(Plan, Option<Sites>), Vec<CompileError>> {
    if capture.is_mapped() {
        return crate::compile_file_once(file, asset_root, strings, capture, profile, Some(out));
    }
    let first = out.len();
    let result = crate::compile_file_once(
        file,
        asset_root,
        strings.clone(),
        capture,
        profile,
        Some(out),
    );
    if let Ok(_compiled) = &result {
        let root = file.components.first().map(|root| root.span);
        let termination = |warning: &CompileError| warning.id == "lower-termination-bound";
        let needs_map = out[first..]
            .iter()
            .any(|warning| termination(warning) && Some(warning.span) == root);
        if needs_map {
            let mut mapped = Vec::new();
            if let Ok((mapped_plan, _sites)) = crate::compile_file_once(
                file,
                asset_root,
                strings,
                CaptureSites::Mapped,
                profile,
                Some(&mut mapped),
            ) {
                #[cfg(test)]
                {
                    let sites = _sites.expect("termination retry requests a map");
                    assert_eq!(
                        sites.arm_program.len(),
                        0,
                        "the termination retry constructed an arm program"
                    );
                    assert_eq!(mapped_plan.encode(), _compiled.0.encode());
                }
                #[cfg(not(test))]
                let _ = mapped_plan;
                let mut index = 0;
                out.retain(|warning| {
                    let keep = index < first || !termination(warning);
                    index += 1;
                    keep
                });
                out.extend(mapped.into_iter().filter(termination));
            }
        }
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn advice_that_differs_in_a_length_is_given_once_with_the_length_that_always_holds() {
        let mut advice = vec![" Split `text.slice(0, 1024)`."];
        let more = [
            " Split `text.slice(0, 64)`.",
            " Split `text.slice(0, 256)`.",
            " Cap it with `items.slice(0, 100)`.",
        ];
        add_advice(&mut advice, &more);
        assert_eq!(advice, [more[0], more[2]]);
    }

    #[test]
    fn a_long_list_of_places_says_how_many_it_leaves_out() {
        let places = || ["a", "b", "c"].map(String::from).to_vec();
        assert_eq!(the_first(places(), 2), "a, b, and 1 more");
        assert_eq!(the_first(places(), 3), "a, b, c");
    }

    #[test]
    fn warning_placement_retries_without_attribute_programs() {
        let source = r#"component App
  state n = 2
  state flag = true
  view
    column gap=(flag ? 1 : 2)
      text `${range(n).map(i => range(n).map(j => i + j).length).length}`
"#;
        let file = contract_syntax::parse(source).unwrap();
        let mut initial = Vec::new();
        crate::compile_file_once(
            &file,
            None,
            None,
            super::CaptureSites::None,
            contract_lower::Profile::Web,
            Some(&mut initial),
        )
        .unwrap();
        assert!(initial
            .iter()
            .any(|warning| warning.id == "lower-termination-bound"
                && warning.span == file.components[0].span));
        let (plan, warnings) = crate::compile_warned(source);
        plan.unwrap();
        let warning = warnings
            .iter()
            .find(|w| w.id == "lower-termination-bound")
            .unwrap();
        assert!(
            warning.span.line == 6,
            "the warning must be placed at the operation"
        );
    }
}
