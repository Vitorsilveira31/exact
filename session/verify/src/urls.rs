//! The URL portion of the walk's state key (LLP 1172 P10).
use crate::{key, replay, walk, Seed};
use exact_core_route::Routes;
use exact_plan::{Plan, SlotsId, Value};
use exact_plan_observe as persist;
use exact_route::{Entry, Router};
use exact_session::api::{Answer, Op};
use exact_session::test_driver::{Settings, TestApp};
use exact_session::{Carries, Provenance};
use exact_session_verify_api::{Claim, Counterexample, Evidence, Fact, Walked};
use std::collections::BTreeSet;
use std::panic::{catch_unwind, AssertUnwindSafe};
#[cfg(test)]
use std::path::Path;
use std::sync::Arc;

pub struct Projection<'a> {
    plan: &'a Plan,
    routing: Option<(SlotsId, Routes)>,
}

#[derive(Debug)]
struct Visit<'a> {
    index: usize,
    name: &'a str,
    path: Vec<(&'a str, &'a str)>,
}

struct Location<'a> {
    url: &'a str,
    tab: &'a str,
    tab_index: usize,
    parents: Vec<Option<Visit<'a>>>,
    leaf: Visit<'a>,
    query: Vec<(&'a str, String)>,
}

impl<'a> Projection<'a> {
    pub fn new(plan: &'a Plan) -> Result<Self, String> {
        let read = |slot| Routes::new(plan).map(|routes| (slot, routes));
        let routing = plan.router.map(read).transpose();
        let routing = routing.map_err(|e| format!("cannot read the plan router: {e}"))?;
        Ok(Self { plan, routing })
    }

    fn value<E: Provenance>(&self, engine: &E, id: SlotsId) -> Result<Value, String> {
        let slot = self.plan.slot(id);
        let name = self.plan.str(slot.name);
        let text = engine.state(&[name.into()])?.concat();
        persist::decode_observed(self.plan, slot.ty, &text, |_| {})
            .ok_or_else(|| format!("the engine's committed `{name}` has no readable value"))
    }

    fn router<E: Provenance>(&self, engine: &E) -> Result<Option<Router>, String> {
        let Some((slot, routes)) = &self.routing else { return Ok(None) };
        let router = routes.router(&self.value(engine, *slot)?);
        router.map(Some).ok_or("the engine's committed router is refused".into())
    }

    fn location<'s>(&'s self, url: &'s str, router: &'s Router) -> Result<Location<'s>, String> {
        let plan = self.plan;
        let (tab_index, tab) = router
            .tabs
            .iter()
            .enumerate()
            .find(|(_, t)| t.name == router.tab)
            .ok_or("the router has no selected tab")?;
        let (top, below) = tab.stack.split_last().ok_or("the router has no top visit")?;
        let row = self.row(&top.name).ok_or("the top visit has no route declaration")?;
        let visit = |index, entry: &'s Entry, pattern: &'s str| {
            let path = pattern
                .split('/')
                .filter_map(|part| part.strip_prefix(':'))
                .map(|name| (name, entry.params.get(name).map_or("", String::as_str)))
                .collect();
            Visit { index, name: &entry.name, path }
        };
        let leaf = visit(below.len(), top, plan.str(row.pattern));
        let query = plan
            .query_params
            .iter()
            .map(|q| {
                let name = plan.str(q.name);
                (name, exact_route::search_param(top, name))
            })
            .collect();
        let mut parents = vec![];
        let mut below = below;
        let mut parent = row.parent;
        while let Some(id) = parent {
            let row = &plan.routes[id.0 as usize];
            let name = plan.str(row.name);
            let found = below.iter().rposition(|entry| entry.name == name);
            parents.push(found.map(|index| visit(index, &below[index], plan.str(row.pattern))));
            if let Some(index) = found {
                below = &below[..index];
            }
            parent = row.parent;
        }
        Ok(Location { url, tab: &tab.name, tab_index, parents, leaf, query })
    }

    /// Whether the guards of a visit in the selected tab of `asked` send someone who opens `url`
    /// to `at`, with that address.
    fn redirects(&self, asked: &Router, url: &str, at: &Location<'_>) -> bool {
        let name = |id: exact_plan::RoutesId| self.plan.str(self.plan.routes[id.0 as usize].name);
        let visits = asked.tabs.iter().filter(|t| t.name == asked.tab).flat_map(|t| &t.stack);
        let mut from = Vec::from_iter(visits.map(|visit| visit.name.as_str()));
        let sent = self.plan.routes.iter().any(|_| {
            let guards = self.plan.route_guards.iter().filter(|g| from.contains(&name(g.route)));
            from = guards.map(|g| name(g.redirect_to)).collect();
            from.contains(&at.leaf.name)
        });
        sent && at.query.iter().all(|(key, value)| *key != "next" || value == url)
    }

    /// The `persist` values of `engine`, which a relaunched app reads.
    fn kept<E: Provenance>(&self, engine: &E) -> Result<Arc<Settings>, String> {
        let kept = Settings::default();
        for (slot, id) in self.plan.slots.iter().zip((0..).map(SlotsId)) {
            if slot.persist && slot.owner.is_none() {
                exact_core_plan::RootSettings::save(&kept, self.plan, id, &self.value(engine, id)?);
            }
        }
        Ok(Arc::new(kept))
    }

    fn row(&self, name: &str) -> Option<&exact_plan::RoutesRow> {
        self.plan.routes.iter().find(|r| self.plan.str(r.name) == name)
    }
}

impl Location<'_> {
    fn key(&self) -> String {
        let mut text = String::new();
        let parents = self.parents.iter().rev().map(Option::as_ref);
        for visit in parents.chain([Some(&self.leaf)]) {
            match visit {
                Some(visit) => text += &format!(" {:?} {:?}", visit.name, visit.path),
                None => text += " absent",
            }
        }
        format!("{:?} {:?}{text} {:?}", self.url, self.tab, self.query)
    }

    fn assertion(&self, cold: &Self, slot: &str) -> Option<Assertion> {
        let assertion = |path, value: &str| Some(Assertion { path, value: value.into() });
        if self.tab != cold.tab {
            return assertion(format!("{slot}.tab"), cold.tab);
        }
        let field = |index, name| format!("{slot}.tabs.{}.stack.{index}.{name}", self.tab_index);
        if self.leaf.name != cold.leaf.name {
            return assertion(field(self.leaf.index, "name"), cold.leaf.name);
        }
        for (live, cold) in self.parents.iter().zip(&cold.parents) {
            if let (None, Some(cold)) = (live, cold) {
                return assertion(field(self.leaf.index, "name"), cold.name);
            }
        }
        for (live, cold) in self
            .parents
            .iter()
            .zip(&cold.parents)
            .filter_map(|(live, cold)| Some((live.as_ref()?, cold.as_ref()?)))
            .chain([(&self.leaf, &cold.leaf)])
        {
            for ((name, value), (_, expected)) in live.path.iter().zip(&cold.path) {
                if value != expected {
                    return assertion(field(live.index, &format!("params.{name}")), expected);
                }
            }
        }
        if self.url != cold.url || self.query != cold.query {
            return assertion(field(self.leaf.index, "url"), cold.url);
        }
        None
    }
}

struct Assertion {
    path: String,
    value: String,
}

struct Difference {
    path: Vec<walk::Input>,
    key: u64,
    assertion: Option<Assertion>,
    detail: String,
    /// A guard sent the cold open to the page that it names.
    redirected: bool,
}

#[derive(Default)]
pub struct Checks {
    first: Option<Difference>,
    /// The addresses that a guard still refuses at a cold open with the state's `persist` values.
    redirected: BTreeSet<String>,
    gap: Option<String>,
    #[cfg(test)]
    opens: u64,
    #[cfg(test)]
    projections: u64,
}

impl Checks {
    pub fn check<E, M>(
        &mut self,
        engine: &E,
        seen: &walk::Seen,
        make: &M,
        world: &mut crate::world::World,
        context: &walk::Context<'_>,
        seed: Option<Seed>,
    ) where
        E: Carries + Provenance,
        M: Fn() -> Result<E, String>,
    {
        let projection = context.urls;
        let url = &seen.observed.url;
        let cold_path = [walk::Input::Open(url.clone())];
        let mut check = |kept: Option<Arc<Settings>>| -> Result<Option<Difference>, String> {
            let fork = format!("URL cold open {url}{}", kept.as_ref().map_or("", |_| " again"));
            if let Some(why) = context.journal.panicked(&fork) {
                return Err(format!("cold open panicked: {why}"));
            }
            let mut open = || -> Result<E, String> {
                #[cfg(test)]
                {
                    self.opens += 1;
                }
                let mut cold = make()?;
                if let Some(kept) = &kept {
                    cold.keep_settings(kept.clone());
                }
                drop(walk::drive(&mut cold, world, &cold_path)??);
                Ok(cold)
            };
            context.journal.fork(&fork);
            let opened = catch_unwind(AssertUnwindSafe(|| {
                #[cfg(test)]
                if seed == Some(Seed::UrlExtraOpen) {
                    open()?;
                }
                open()
            }));
            context.journal.done();
            let cold = opened.map_err(|_| "cold open panicked")??;
            let draws = |e: &E| context.schema.read(e.read_engine()).map(|shown| shown.draws());
            if draws(&cold) == Ok(false) && draws(engine) == Ok(true) {
                return Err("a cold open draws nothing".into());
            }
            let (live_router, cold_router) = (projection.router(engine), projection.router(&cold));
            #[cfg(test)]
            if projection.routing.is_some() {
                self.projections += 2;
            }
            let (live_router, cold_router) = (live_router?, cold_router?);
            let cold_url = cold.url();
            let (Some(live_router), Some(cold_router)) = (live_router, cold_router) else {
                if url == &cold_url {
                    return Ok(None);
                }
                return Err(format!("undelared route reopened at {cold_url}"));
            };
            let live = projection.location(url, &live_router)?;
            let cold = projection.location(&cold_url, &cold_router)?;
            let live_key = live.key();
            let cold_key = cold.key();
            if seed == Some(Seed::UrlUsesLive)
                || key::digest(live_key.as_bytes()) == key::digest(cold_key.as_bytes())
            {
                return Ok(None);
            }
            let slot = projection.plan.router.ok_or("the plan has no router slot")?;
            let slot = projection.plan.str(projection.plan.slot(slot).name);
            Ok(Some(Difference {
                path: seen.path.clone(),
                key: seen.observed.key,
                assertion: live.assertion(&cold, slot),
                detail: format!(
                    "opening {url} cold changes the URL state from {live_key} to {cold_key}"
                ),
                redirected: projection.redirects(&live_router, url, &cold),
            }))
        };
        // A guard, or a page that needs kept state, is judged as the app's next launch shows it.
        let reopened = match check(None) {
            Ok(Some(Difference { redirected: true, .. })) | Err(_) => {
                projection.kept(engine).and_then(|kept| check(Some(kept)))
            }
            settled => settled,
        };
        match reopened {
            Ok(Some(difference)) if difference.redirected => {
                self.redirected.insert(url.clone());
            }
            Ok(Some(difference)) if self.first.is_none() => self.first = Some(difference),
            Err(why) if self.gap.is_none() => self.gap = Some(format!("at {url}: {why}")),
            _ => {}
        }
    }

    pub fn claim(
        &self,
        walked: &Walked,
        replay: crate::facts::Replay<'_>,
        app: TestApp<'_>,
        plan: &Plan,
    ) -> Claim {
        let mut walked = walked.clone();
        walked.varied.push("a cold open at every reached state's URL".into());
        walked.fixed.push("URL projection: selected tab, destination, declared parent path parameters and declared query values; visit history, local state, requests, scene and node identities are omitted".into());
        let states = walked.states;
        let evidence = Evidence::of(walked);
        let Some(first) = &self.first else {
            if states == 0 {
                return Claim::unknown(
                    Fact::Urls,
                    "a URL the walk can open from launch".into(),
                    "no reached states".into(),
                );
            }
            if let Some(why) = &self.gap {
                return Claim::unknown(
                    Fact::Urls,
                    format!("a readable cold URL round trip ({why})"),
                    format!("cold opened the URLs of {states} reached states"),
                );
            }
            let mut detail =
                format!("all {states} reached states agree with a cold open on declared URL state");
            if !self.redirected.is_empty() {
                let urls = Vec::from_iter(self.redirected.iter().map(String::as_str)).join(", ");
                detail += &format!(", or a guard redirects it as declared. Not shown to reopen, because `persist` keeps nothing that lets a guard admit them: {urls}");
            }
            return Claim::held(Fact::Urls, evidence, detail, vec![]);
        };
        let attempted = || {
            let again = replay(&first.path, false)?;
            let assertion =
                first.assertion.as_ref().ok_or("the difference has no Contract assertion")?;
            let counterexample =
                Counterexample { inputs: first.path.iter().map(walk::Input::to_string).collect() };
            let reached = counterexample.replayed(
                first.key,
                again.key,
                again.checkpoint,
                again.inputs.clone(),
            )?;
            let source = test_contract(&again.inputs, assertion)?;
            let run = replay_test(app, plan, &source, assertion)?;
            Ok::<_, String>(reached.with_test_contract(source, &run.0, &run.1)?)
        };
        match attempted() {
            Ok(counterexample) => {
                Claim::refuted(Fact::Urls, evidence, counterexample, first.detail.clone(), vec![])
            }
            Err(why) => Claim::unknown(
                Fact::Urls,
                format!("a URL counterexample that replays as a Contract test ({why})"),
                first.detail.clone(),
            ),
        }
    }
}

fn test_contract(inputs: &[String], assertion: &Assertion) -> Result<String, String> {
    let mut source = String::from("test \"the URL restores its declared location\"\n");
    let mut steps = replay::test_steps(inputs)?;
    steps.insert(1, "before data".into());
    for step in steps {
        source += &format!("  {step}\n");
    }
    source +=
        &format!("  expect state {} == {}\n", assertion.path, replay::quote(&assertion.value));
    Ok(source)
}

fn replay_test(
    app: TestApp<'_>,
    plan: &Plan,
    source: &str,
    assertion: &Assertion,
) -> Result<(Vec<String>, String), String> {
    use contract_syntax::{Expr, StateComparison, Step};
    let tests = contract::tests(source).map_err(|why| format!("generated Contract test: {why}"))?;
    let [test] = &tests[..] else { return Err("generated one Contract test".into()) };
    let Some((
        Step::ExpectState {
            name,
            comparison: StateComparison::Equal,
            value: Expr::Str(expected, _),
            ..
        },
        steps,
    )) = test.steps.split_last()
    else {
        return Err("the generated test has no state assertion".into());
    };
    if name != &assertion.path || expected != &assertion.value {
        return Err("the generated test changed its assertion".into());
    }
    let mode = app.verification();
    replay::with_session(app, (None, mode), |client| {
        let call = |op| client.call(op).map_err(|r| r.message);
        for step in steps {
            replay::test_step(client, step)?;
        }
        let (root, _) = name.split_once('.').ok_or("the state assertion needs a field")?;
        let slot = plan.router.ok_or("the plan has no router slot")?;
        let state = exact_session_host::StateRead {
            paths: vec![root.into()],
            schema: persist::state_schema(plan)?,
        };
        let Answer::State(state) = call(Op::State(state))? else {
            return Err("the session did not return its committed router".into());
        };
        let state = state?;
        let [value] = &state[..] else {
            return Err("the session did not return one router".into());
        };
        let ty = plan.slot(slot).ty;
        let mut value = persist::decode_observed(plan, ty, value, |_| {})
            .ok_or("cannot read the committed router")?;
        let mut ty = ty;
        for part in name.split('.').skip(1) {
            let row = plan.type_(ty);
            match &value {
                exact_plan::Value::Record(fields) => {
                    let (index, field) = row
                        .fields
                        .iter()
                        .map(|id| plan.field(id))
                        .enumerate()
                        .find(|(_, f)| plan.str(f.name) == part)
                        .ok_or("unknown router field")?;
                    value = fields.get(index).cloned().ok_or("absent router field")?;
                    ty = field.ty;
                }
                exact_plan::Value::List(items) => {
                    let index = part.parse::<usize>().map_err(|_| "invalid router list index")?;
                    value = items.get(index).cloned().ok_or("absent router list index")?;
                    ty = row.elem.ok_or("the router list has no element type")?;
                }
                _ => return Err("the router path descends through a scalar".into()),
            }
        }
        let actual = value.as_str().ok_or("the Contract test did not read a string")?;
        if actual == expected {
            return Err("the Contract test's state assertion held".into());
        }
        let Answer::Record(record) = call(Op::Record(exact_session::api::Range::Since(None)))?
        else {
            return Err("the Contract test had no session record".into());
        };
        let inputs = record
            .into_iter()
            .filter(|r| !matches!(r.input, exact_session::api::Input::Deliver { .. }))
            .map(|r| r.input.to_string())
            .collect();
        Ok(((inputs, client.checkpoint()), false))
    })
}

#[cfg(test)]
#[path = "urls_tests.rs"]
mod tests;
