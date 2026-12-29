//! Compiled route guard admission, settled-resource latching, and whole-tab validation
//! (`LLP 1212` D1/D2, `LLP 1212.001` D1/D2).
use alloc::collections::{BTreeMap, BTreeSet};
use alloc::{borrow::ToOwned, string::String, vec::Vec};
use exact_core::{CoreFault, Turn};
use exact_core_eval::routes::{self, Entry, Routes, ViewportGeometry};
use exact_core_eval::Step;
use exact_plan::{Plan, Value};

use super::{Image, State};

type Changes = BTreeMap<usize, Value>;

/// The router link supplies these operations at boot and during settlement.
pub struct RouteOps {
    pub(super) mount:
        fn(crate::LaunchRoute, &Plan, &str) -> Result<(super::MountedRoutes, Value), String>,
    #[cfg(not(exact_core_product))]
    pub(super) reload_value: fn(&Routes, &routes::Router) -> Value,
    pub(super) lower: fn(&Plan, &mut State, crate::BodyLink) -> Result<BTreeSet<usize>, String>,
    pub(super) guards: fn(&Plan, &State, &Changes, &mut Settled, bool) -> Option<GuardWrites>,
    pub(super) reset: fn(&Routes, &Value, &Value) -> bool,
    pub(super) windows: fn(&Routes, &mut [(String, Vec<Value>)]) -> Result<(), super::ActionError>,
    #[cfg(exact_route_results)]
    pub(super) visits: super::results::Visits,
    #[cfg(exact_visit_visible)]
    pub(super) covered: super::visible::Covered,
    pub(super) columns: fn(
        &Plan,
        &mut State,
        Option<&Value>,
        &mut Turn<'_>,
        ViewportGeometry,
    ) -> Result<(), CoreFault>,
    pub(super) stage_columns: fn(
        &Plan,
        &mut State,
        &Changes,
        bool,
        &mut Turn<'_>,
        &mut Option<super::splits::PaneStyleState>,
    ) -> Result<(), CoreFault>,
}

impl RouteOps {
    pub(crate) const fn selected<const DATA: bool>() -> &'static Self {
        const {
            &Self {
                #[cfg(not(exact_core_product))]
                reload_value: Routes::value,
                mount: |launch, p, location| {
                    let (routes, value) = launch(p, location)?;
                    Ok((alloc::boxed::Box::new(routes), value))
                },
                lower: lower_guards,
                guards: evaluate_active_and_tabs::<DATA>,
                reset: committed_reset,
                windows: prepare_windows,
                #[cfg(exact_route_results)]
                visits: super::results::VISITS,
                #[cfg(exact_visit_visible)]
                covered: super::visible::covered,
                columns: super::splits::route_columns,
                stage_columns: super::splits::stage_columns,
            }
        }
    }
}

#[cfg(exact_confirm_leave)]
pub(super) fn departures(
    plan: &Plan,
    state: &State,
    changes: &Changes,
    turn: &Turn<'_>,
) -> Vec<u64> {
    let Some(slot) = plan.router.map(|s| s.0 as usize) else {
        return Vec::new();
    };
    let Some(next) = changes.get(&slot) else {
        return Vec::new();
    };
    let Some((routes, _)) = state.routing() else {
        return Vec::new();
    };
    let previous = routes
        .router(&state.graph.slots[slot].value)
        .expect("settled router");
    let next = routes.router(next).expect("admitted router");
    let kept: BTreeSet<_> = next
        .tabs
        .iter()
        .flat_map(|tab| &tab.stack)
        .map(|e| e.id)
        .collect();
    let mut dirty = BTreeSet::new();
    turn.flagged_pages(crate::vocab::PropId::ConfirmLeave as u16, |visit| {
        if !kept.contains(&visit) {
            dirty.insert(visit);
        }
    });
    previous
        .tabs
        .iter()
        .flat_map(|tab| &tab.stack)
        .map(|e| e.id)
        .filter(|id| dirty.contains(id))
        .collect()
}

// A reset counts only if every committed visit is fresh across all tabs (LLP 1212.000 D4).
fn committed_reset(routes: &Routes, previous: &Value, next: &Value) -> bool {
    let (Some(old), Some(new)) = (routes.router(previous), routes.router(next)) else {
        return false;
    };
    new.next > old.next
        && new
            .tabs
            .iter()
            .flat_map(|t| &t.stack)
            .all(|e| e.id >= old.next)
}

fn prepare_windows(
    routes: &Routes,
    commands: &mut [(String, Vec<Value>)],
) -> Result<(), super::ActionError> {
    for (cmd, args) in commands {
        if cmd == "openWindow" {
            let raw = args
                .first()
                .and_then(Value::as_str)
                .ok_or(super::ActionError::RouterRefused)?;
            let canon = routes
                .canonical_url(raw)
                .map_err(|_| super::ActionError::RouterRefused)?;
            args[0] = Value::str(&canon);
        }
    }
    Ok(())
}

/// Compiled route guard rule lowered into a session (`LLP 1212.001` D1/D2).
pub(super) struct RouteGuardSpec {
    pub(super) route: usize,
    pub(super) steps: Vec<Step>,
    pub(super) redirect_to: usize,
    pub(super) resources: Vec<usize>,
}

/// What the guards know at the end of a turn.
#[derive(Clone, Default)]
pub(super) struct Settled {
    pub(super) resources: BTreeSet<usize>,
    /// The tabs that are known to hold nothing of anyone. After a launch or a reset all of them are
    /// new, which is `None`.
    pub(super) clean: Option<BTreeSet<String>>,
}

impl Settled {
    /// After a `reset` only the host's own readings still count.
    pub(super) fn end_answers(&mut self, plan: &Plan) {
        self.resources
            .retain(|&r| exact_plan::host_owned_source(plan.str(plan.resources[r].source)));
    }
}

/// 3-valued result of validating all retained tabs on a restored [`exact_route::Router`]
/// (`LLP 1212.001` D2).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TabGuardVerdict {
    Allow,
    Hold,
    Redirect,
}

/// Apply a redirect before the hold flag, both at boot and in a staged turn.
pub(super) struct GuardWrites {
    pub(super) slots: [Option<(usize, Value)>; 2],
    pub(super) reset: bool,
}

fn lower_guards(
    p: &Plan,
    state: &mut State,
    lower: crate::BodyLink,
) -> Result<BTreeSet<usize>, String> {
    let mut all = BTreeSet::new();
    for g in &p.route_guards {
        let steps = lower(&p.code_at(g.predicate))?;
        let resources: Vec<_> = p
            .route_guard_resources(g)
            .into_iter()
            .map(|r| r as usize)
            .collect();
        all.extend(resources.iter().copied());
        state.route_guards.push(RouteGuardSpec {
            route: g.route.0 as usize,
            steps,
            redirect_to: g.redirect_to.0 as usize,
            resources,
        });
    }
    Ok(all)
}

/// Every hop answers the original request, including its fragment (LLP 1212.001 D1).
fn guard_redirect_url(plan: &Plan, asked: &Entry, target_idx: usize) -> String {
    let target = &plan.routes[target_idx];
    let target_name = plan.str(target.name);
    let mut url = plan.str(target.pattern).to_owned();
    if asked.name == target_name {
        return url;
    }
    let accepts_next =
        plan.route_params.iter().any(|rp| {
            rp.route.0 as usize == target_idx && rp.is_query && plan.str(rp.name) == "next"
        }) || plan.query_params.iter().any(|q| plan.str(q.name) == "next");
    if accepts_next && !url.contains("next=") {
        let mut full_orig = asked.url.clone();
        if !asked.fragment.is_empty() && !full_orig.contains('#') {
            full_orig.push('#');
            full_orig.push_str(&asked.fragment);
        }
        url.push(if url.contains('?') { '&' } else { '?' });
        url.push_str("next=");
        url.push_str(&routes::encode_uri_component(&full_orig));
    }
    url
}

enum SingleVerdict {
    Allow,
    Hold,
    Redirect(usize),
}

/// Evaluate all guards on `route_idx` outermost-to-innermost, short-circuiting on first
/// `Hold` or `Redirect`. Fails closed on any non-`Bool(true)` or trap (`LLP 1212.001` D1/D2).
fn eval_route_rules<'a, const DATA: bool>(
    plan: &Plan,
    state: &'a State,
    changes: &'a BTreeMap<usize, Value>,
    settled: &BTreeSet<usize>,
    scope: &mut Option<Image<'a, DATA>>,
    route_idx: usize,
) -> SingleVerdict {
    let Some(run) = state.run else {
        return SingleVerdict::Allow;
    };
    for g in state.route_guards.iter().filter(|g| g.route == route_idx) {
        if !g.resources.iter().all(|r| settled.contains(r)) {
            return SingleVerdict::Hold;
        }
        let scope = scope.get_or_insert_with(|| Image::<DATA>::new(state, changes));
        if !matches!(run(&g.steps, plan, scope), Ok(Value::Bool(true))) {
            return SingleVerdict::Redirect(g.redirect_to);
        }
    }
    SingleVerdict::Allow
}

/// The tabs of `clean` that no guard lets anyone into and that hold only the tab's own address.
fn still_clean<const DATA: bool>(
    plan: &Plan,
    state: &State,
    changes: &Changes,
    Settled { resources, clean }: &Settled,
    router: &routes::Router,
) -> Option<BTreeSet<String>> {
    let bare = |e: &Entry| e.name == e.tab && e.fragment.is_empty() && !e.url.contains('?');
    let check = |visits| check_visits::<DATA>(plan, state, changes, resources, visits);
    let tabs = router.tabs.iter().filter(|tab| {
        matches!(&tab.stack[..], [root] if bare(root))
            && clean.as_ref().is_none_or(|c| c.contains(&tab.name))
            && !matches!(check(&tab.stack), TabGuardVerdict::Allow)
    });
    Some(exact_core::small_set(tabs.map(|tab| tab.name.clone())))
}

fn route_index(routes: &routes::Routes, name: &str) -> Option<usize> {
    routes.table.routes.iter().position(|r| r.name == name)
}

/// Check every one of `visits` (bottom to top, outermost to innermost guards;
/// `LLP 1212.001` D1/D2).
pub(super) fn check_visits<'a, const DATA: bool>(
    plan: &Plan,
    state: &State,
    changes: &BTreeMap<usize, Value>,
    settled: &BTreeSet<usize>,
    visits: impl IntoIterator<Item = &'a Entry>,
) -> TabGuardVerdict {
    if state.route_guards.is_empty() {
        return TabGuardVerdict::Allow;
    }
    let Some((routes, _)) = state.routing() else {
        return TabGuardVerdict::Allow;
    };
    let mut verdict = TabGuardVerdict::Allow;
    let mut scope = None;
    for entry in visits {
        let Some(ridx) = route_index(routes, &entry.name) else {
            continue;
        };
        match eval_route_rules::<DATA>(plan, state, changes, settled, &mut scope, ridx) {
            SingleVerdict::Allow => {}
            SingleVerdict::Hold => verdict = TabGuardVerdict::Hold,
            SingleVerdict::Redirect(_) => return TabGuardVerdict::Redirect,
        }
    }
    verdict
}

fn tab_root_name(table: &routes::Table, mut idx: usize) -> Option<&str> {
    loop {
        let r = table.routes.get(idx)?;
        if r.tab {
            return Some(r.name.as_str());
        }
        idx = r.parent?;
    }
}

// A reset mints fresh ids. Compare the places those visits would occupy.
fn same_place(a: &routes::Router, b: &routes::Router) -> bool {
    a.tab == b.tab
        && a.tabs.len() == b.tabs.len()
        && a.tabs.iter().zip(&b.tabs).all(|(a, b)| {
            a.name == b.name
                && a.stack.len() == b.stack.len()
                && a.stack
                    .iter()
                    .zip(&b.stack)
                    .all(|(a, b)| a.name == b.name && a.url == b.url && a.fragment == b.fragment)
        })
}

/// Evaluate route guards for active and background tabs in a bounded DAG fixpoint
/// (`<= routes.len()` hops), preserving original `?next=` across hops, handling depth-1
/// `Hold -> Redirect` safely, and failing closed on any redirect refusal (`LLP 1212.001` D1/D2).
fn evaluate_active_and_tabs<const DATA: bool>(
    plan: &Plan,
    state: &State,
    changes: &BTreeMap<usize, Value>,
    settled: &mut Settled,
    boot: bool,
) -> Option<GuardWrites> {
    let (routes, link) = state.routing()?;
    let current = |i: usize| {
        changes
            .get(&i)
            .or_else(|| state.graph.slots.get(i).map(|s| &s.value))
    };
    let slot = plan.router?.0 as usize;
    let hold = plan.route_hold_slot().map(|s| s.0 as usize);
    let was_holding = !boot && matches!(hold.and_then(current), Some(Value::Bool(true)));
    let writes = |redirect: Option<Value>, held: bool, reset| {
        let flag = hold.filter(|_| boot || held || was_holding);
        Some(GuardWrites {
            slots: [
                redirect.map(|v| (slot, v)),
                flag.map(|i| (i, Value::Bool(held))),
            ],
            reset,
        })
    };
    let Some(mut router) = routes.router(current(slot)?) else {
        return writes(None, false, false);
    };
    if routes::top(&router).is_none() {
        return writes(None, false, false);
    }
    let mut orig = None;
    // Asks about every tab first: what follows can return before the last one.
    settled.clean = still_clean::<DATA>(plan, state, changes, settled, &router);
    let Settled { resources, clean } = &*settled;
    let mut scope = None;
    // The first visit that its guard refuses or holds. A page without a parent opens over the first
    // page of the app, also when a guard of that first page names it. The first page stays there:
    // to open the other again would only make another visit of it.
    let mut blocked = |stack: &[Entry], shown: bool| {
        let over = stack.get(1).filter(|_| shown && stack.len() == 2);
        let over = over.and_then(|entry| route_index(routes, &entry.name));
        stack.iter().enumerate().find_map(|(pos, entry)| {
            let mut index = route_index(routes, &entry.name)?;
            let mut target = None;
            // The page that a guard names can be refused too.
            for _ in 0..=plan.routes.len() {
                match eval_route_rules::<DATA>(plan, state, changes, resources, &mut scope, index) {
                    SingleVerdict::Allow => break,
                    SingleVerdict::Hold => return Some((pos, SingleVerdict::Hold)),
                    SingleVerdict::Redirect(next) => {
                        index = next;
                        target = Some(next);
                    }
                }
            }
            let target = target.filter(|_| pos > 0 || target != over)?;
            Some((pos, SingleVerdict::Redirect(target)))
        })
    };
    let max_hops = plan.routes.len().max(1);
    let mut redirected_any = false;
    let mut is_reset = false;

    for _ in 0..max_hops {
        let Some(tab) = router.tabs.iter().find(|t| t.name == router.tab) else {
            break;
        };
        match blocked(&tab.stack, true) {
            None | Some((_, SingleVerdict::Allow)) => break,
            Some((_, SingleVerdict::Hold)) => return writes(None, true, false),
            Some((pos, SingleVerdict::Redirect(target_idx))) => {
                let top = tab.stack.last()?;
                let asked = orig.get_or_insert_with(|| top.clone());
                let target_url = guard_redirect_url(plan, asked, target_idx);
                let target_tab = tab_root_name(&routes.table, target_idx);
                let same_tab = target_tab.is_none_or(|t| t == router.tab);
                // The pages under a refused top visit stay for Back.
                let (next_router, refusal) = if pos > 0 && pos + 1 == tab.stack.len() && same_tab {
                    let (under, _) = routes::back(&routes.table, router);
                    routes::go(&routes.table, under, &target_url)
                } else {
                    routes::open(&routes.table, router, &target_url)
                };
                if refusal.is_some() {
                    return None;
                }
                router = next_router;
                redirected_any = true;
            }
        }
    }

    // Truncate a background stack before its first forbidden visit. A forbidden
    // root requires a reset. Hold lifted resources until the remaining tabs settle.
    let mut bg_reset_target: Option<usize> = None;
    let mut bg_hold = false;
    for tab in &mut router.tabs {
        if tab.name == router.tab {
            continue;
        }
        match blocked(&tab.stack, false) {
            None | Some((_, SingleVerdict::Allow)) => {}
            Some((_, SingleVerdict::Hold)) => bg_hold = true,
            Some((0, _)) if clean.as_ref().is_some_and(|c| c.contains(&tab.name)) => {}
            Some((0, SingleVerdict::Redirect(target))) => {
                bg_reset_target = Some(target);
                break;
            }
            Some((pos, SingleVerdict::Redirect(_))) => {
                tab.stack.truncate(pos);
                redirected_any = true;
            }
        }
    }
    if let Some(target_idx) = bg_reset_target {
        let asked = orig.as_ref().unwrap_or(routes::top(&router)?);
        let target_url = guard_redirect_url(plan, asked, target_idx);
        let fresh = routes::Router {
            next: router.next,
            ..Default::default()
        };
        let (next_router, refusal) = routes::reset(&routes.table, fresh, &target_url);
        if refusal.is_some() {
            return None;
        }
        if redirected_any || !same_place(&router, &next_router) {
            router = next_router;
            redirected_any = true;
            is_reset = true;
            settled.clean = None;
        }
    } else if bg_hold && !redirected_any {
        return writes(None, true, false);
    }

    let redirect = redirected_any.then(|| routes.value(&router));
    if let Some(value) = &redirect {
        if !boot && !link.admits(plan, routes, value) {
            return None;
        }
        // A guard can read the page that the redirect opens.
        let mut changes = changes.clone();
        changes.insert(slot, value.clone());
        settled.clean = still_clean::<DATA>(plan, state, &changes, settled, &router);
    }
    writes(redirect, false, is_reset)
}
