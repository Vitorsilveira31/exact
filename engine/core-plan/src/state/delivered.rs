//! A fetched list from its decoder to the keyed region it feeds (LLP 1190 C9.2). A product's
//! links name the regions that can match at the places of a delivered list and the resources
//! those regions read ([`delivered_regions`]); a product whose plan has none selects none of
//! this. The decoder names, for such a resource, the places that differ from the list it
//! holds; a source of the session keeps them with the two lists until a turn commits, and the
//! turn that delivers the list shows them to its region.
use super::*;
use crate::{KeptLinks, RegionLinks, RegionOccurrences};
use exact_core::SmallSort;
use exact_core_data::{Answer, Capability, Target};
use exact_core_regions::template::{delivered, Kept, Occurrences};
use exact_plan::{Items, NodesId, RegionKind, TypeKind};

/// The plan has a region that matches at the places of a delivered list
/// ([`delivered_regions`]).
pub const DELIVERED: u32 = 2048;
const _: () = assert!((crate::UNREAD_ROWS | crate::LISTS) & DELIVERED == 0);

/// The plan's keyed regions that match at the places of a delivered list, each with the
/// resource whose list that is. A product's links name these, so it holds no rule that finds
/// them. The region's rows are kept, which an unkept region's are rendered whole; its subject
/// is the resource read whole, which a declared fetch answers with a list; and its key reads
/// nothing beyond its item and index.
#[inline]
pub fn delivered_regions(p: &Plan) -> Vec<(u32, u32)> {
    let fed = |region: u32| {
        let row = &p.regions[region as usize];
        let resource = delivered::resource(&p.code_at(row.subject))?;
        let fed = p.resources.get(resource as usize).is_some_and(|r| {
            r.each.len == 0
                && p.pagination(exact_plan::ResourcesId(resource)).is_none()
                && p.type_(r.ty).kind == TypeKind::List
                && p.fetch_named(p.str(r.source)).is_some()
        });
        (fed && delivered::own(&p.code_at(row.key))).then_some((region, resource))
    };
    let mut retained = kept(p);
    if crate::lists::uses_window(p) {
        retained.extend(p.regions.iter().enumerate().filter_map(|(id, row)| {
            (row.kind == RegionKind::Each && crate::lists::enabled(p, row.parent?))
                .then_some(id as u32)
        }));
    }
    retained.small_sort();
    retained.dedup();
    retained.into_iter().filter_map(fed).collect()
}

/// Whether the plan has a region that matches at the places of a delivered list.
#[inline]
pub fn delivers(p: &Plan) -> bool {
    !delivered_regions(p).is_empty()
}

/// The plan's one outer region, where that is a keyed one and the root's only content.
fn sole(p: &Plan) -> Option<u32> {
    let skip = p.component_regions();
    let mut outer = (0..p.regions.len() as u32)
        .filter(|&r| p.regions[r as usize].arm.is_none() && !skip[r as usize]);
    let root = outer.next()?;
    let alone = outer.next().is_none() && p.component_uses.iter().all(|u| u.arm.is_some());
    (alone && p.regions[root as usize].kind == RegionKind::Each).then_some(root)
}

/// Whether the plan's root has lists whose rows a session keeps among its other content
/// ([`crate::RegionLinks::with_rows_beside`]).
#[inline]
pub fn rows_beside(p: &Plan) -> bool {
    sole(p).is_none() && !kept(p).is_empty()
}

/// The keyed regions whose rows a session keeps: the plan's one outer region, and in each
/// node inside it every region that can render as the first whose rows are the node's
/// children, directly or in conditions, where every keyed region around that node is kept
/// too. A root with other content keeps each of its lists, in its nodes and conditions too,
/// unless the plan has a panel or a window. Two conditions count as independent of each other. In a plan
/// with panels such a region must be its node's only content. A window's rows hold no region
/// but the rows of a section. A region reached through a panel is none of these: it is made
/// with the occurrence that holds the panel, or not at all while the panel waits.
#[inline]
fn kept(p: &Plan) -> Vec<u32> {
    let keyed = |r: u32| p.regions[r as usize].kind == RegionKind::Each;
    let skip = p.component_regions();
    let root = sole(p);
    let around = |r: u32| Some(p.arm(p.regions[r as usize].arm?).region.0);
    let panels = if crate::needs_columns(p) {
        crate::tabs::panel_sites(p)
    } else {
        Vec::new()
    };
    // A panel's contents are one arm or a list's rows, so a region of either has it for parent.
    let panel = |r: u32| {
        p.regions[r as usize]
            .parent
            .is_some_and(|at| panels.contains(&at.0))
    };
    let reached = |r: u32| core::iter::successors(Some(r), |&r| around(r)).any(panel);
    let own = match root {
        Some(root) => !reached(root),
        None => panels.is_empty() && !crate::lists::uses_window(p),
    };
    if !own {
        return Vec::new();
    }
    if let (Some(root), 1) = (root, p.regions.len()) {
        return vec![root];
    }
    let mut children = vec![0u32; p.nodes.len()];
    let nodes = p.nodes.iter().map(|n| n.parent);
    let others = (p.component_uses.iter().map(|u| u.parent))
        .chain(p.component_slots.iter().map(|s| s.parent))
        .chain(p.regions.iter().map(|r| r.parent));
    for parent in nodes.chain(others).flatten() {
        children[parent.0 as usize] += 1;
    }
    let choice = |&r: &u32| !keyed(r) && !skip[r as usize];
    // The root keeps each of its lists where it has other content.
    let of_root = |r: u32| root.is_none() && !super::rows::beside::in_row(p, r);
    let window = |r: u32| {
        p.regions[r as usize]
            .parent
            .is_some_and(|at| crate::lists::enabled(p, at))
    };
    let windowed = |r: u32| core::iter::successors(around(r), |&r| around(r)).any(window);
    // The regions before this one, by the node or else the arm that holds each directly.
    let mut in_node = vec![false; p.nodes.len()];
    let mut in_arm = vec![false; p.arms.len()];
    let mut kept = vec![false; p.regions.len()];
    for r in (0..p.regions.len() as u32).filter(|&r| root != Some(r) && keyed(r) && !reached(r)) {
        // From the region through the conditions around it to the node that holds its rows.
        let mut at = Some(r);
        let mut first = true;
        let held = loop {
            let Some(here) = at else { break false };
            let row = &p.regions[here as usize];
            if let Some(node) = row.parent {
                first &= !in_node[node.0 as usize];
                break true;
            }
            first &= row.arm.is_none_or(|arm| !in_arm[arm.0 as usize]);
            at = around(here).filter(choice);
        };
        let row = &p.regions[r as usize];
        let sole = row.parent.is_some_and(|at| children[at.0 as usize] == 1);
        kept[r as usize] = held
            && match windowed(r) {
                true => sole && crate::lists::windows_section(p, r),
                false if panels.is_empty() => first || of_root(r),
                false => sole,
            };
        // A condition with such a region in each arm always renders one.
        let mut at = row;
        loop {
            if let Some(node) = at.parent {
                in_node[node.0 as usize] = true;
                break;
            }
            let Some(arm) = at.arm else { break };
            in_arm[arm.0 as usize] = true;
            at = &p.regions[p.arm(arm).region.0 as usize];
            if at.arms.len < 2 || at.arms.iter().any(|a| !in_arm[a.0 as usize]) {
                break;
            }
        }
    }
    let nested = |&r: &u32| {
        kept[r as usize]
            && core::iter::successors(around(r), |&r| around(r))
                .all(|r| root == Some(r) || kept[r as usize] || choice(&r))
    };
    root.into_iter()
        .chain((0..p.regions.len() as u32).filter(nested))
        .collect()
}

/// A region a product's links name, as the product's own plan has it: its number, and the
/// bodies of its subject and its key.
pub type DeliveredRegion = (u32, &'static [u8], &'static [u8]);

/// [`crate::RegionLinks::interval`] of a product whose links name `regions`: the interval of a
/// plan in which each of them is as the links have it, and none of one that has another
/// subject or key under its number. A region the plan does not have is matched nowhere.
pub fn delivered_interval(
    p: &Plan,
    regions: &[DeliveredRegion],
) -> Option<exact_core::keyed::schedule::Interval<NodesId>> {
    let same = |&(region, subject, key): &DeliveredRegion| {
        (p.regions.get(region as usize))
            .is_none_or(|row| p.code_at(row.subject) == subject && p.code_at(row.key) == key)
    };
    let own = regions.iter().all(same);
    own.then(|| exact_core_regions::template::interval(p))?
}

/// The admission of a plan by `links`: refused where the links are another plan's and a region
/// they name is not as they have it, since matching trusts the region's number. Each body of a
/// plan asked here is linked, and its regions have an interval.
#[inline(always)]
pub(crate) fn admitted<const SELECT: u32>(
    p: &Plan,
    links: &crate::Links,
    mut a: crate::Admission,
) -> crate::Admission {
    if SELECT & DELIVERED != 0
        && links.property_mask & DELIVERED != 0
        && links.product.is_some()
        && !p.regions.is_empty()
        && a.missing.is_empty()
        && links.regions.is_some_and(|r| (r.interval)(p).is_none())
    {
        a.count("regions.delivered-unlinked".into(), 1, false);
    }
    a
}

/// `links`, with the occurrences its plan's links name: [`delivered_rows`] or
/// [`delivered_tabs`], told its [`delivered_regions`].
pub const fn delivering(links: RegionLinks, occurrences: RegionOccurrences) -> RegionLinks {
    match links.kept {
        Some(kept) => RegionLinks {
            kept: Some(KeptLinks {
                occurrences,
                ..kept
            }),
            ..links
        },
        None => links,
    }
}
/// The occurrences of a region of [`crate::KEYED_REGIONS`], where `from` names the resource
/// whose delivered list it matches at its places.
#[inline]
pub fn delivered_rows(
    program: &dyn core::any::Any,
    p: &Plan,
    region: u32,
    scope: &mut dyn Scope,
    kept: &dyn Kept,
    from: fn(&Plan, u32) -> Option<u32>,
) -> Result<Occurrences, Trap> {
    crate::forest(program)?.delivered(region, p, scope, kept, from)
}
/// [`delivered_rows`] of a region of [`crate::TAB_REGIONS`].
#[inline]
pub fn delivered_tabs(
    program: &dyn core::any::Any,
    p: &Plan,
    region: u32,
    scope: &mut dyn Scope,
    kept: &dyn Kept,
    from: fn(&Plan, u32) -> Option<u32>,
) -> Result<Occurrences, Trap> {
    crate::tabs::forest(program)?.delivered(region, p, scope, kept, from)
}

/// What a decode left for the turn that delivers it, as its source holds it: the decoder's
/// answer to the ask, which is the reply, its places, and the held list and resource.
struct Landing<'a> {
    reply: &'a Items,
    held: &'a Items,
    resource: f64,
}
impl<'a> Landing<'a> {
    fn of(source: &'a Value) -> Option<Self> {
        let Value::Record(landing) = source else {
            return None;
        };
        let &[Value::List(ref reply), _, Value::List(ref held), Value::Number(resource), ..] =
            &landing[..]
        else {
            return None;
        };
        Some(Landing {
            reply,
            held,
            resource,
        })
    }
}

/// What the source holds with no landing in a session whose links name the plan's lists,
/// and so whose decoder answers an ask. It holds `false` where the links do not.
const NAMED: Value = Value::Bool(true);

impl State {
    /// The source of a landing: after those of the plan's mutations, before the derives'. No
    /// instruction reads it.
    fn landing_source(&self, plan: &Plan) -> usize {
        data::mutation_cell(self.mutation_start, plan.mutations.len(), false)
    }
    fn landing(&self, plan: &Plan) -> &Value {
        &self.graph.slots[self.landing_source(plan)].value
    }
    fn set_landing(&mut self, plan: &Plan, landing: Value) {
        let source = self.landing_source(plan);
        self.graph.slots[source].value = landing;
    }
    /// Keep no landing.
    fn rest(&mut self, plan: &Plan) {
        if let Value::Record(_) = self.landing(plan) {
            self.set_landing(plan, NAMED);
        }
    }
    /// Whether `answer` to `target` is what its decoder read, against the list its resource
    /// holds still: each list is known by its allocation.
    fn lands(&self, plan: &Plan, target: Option<Target>, answer: &Answer) -> bool {
        let (Some(Target::Resource(index)), Ok(Value::List(answer))) = (target, answer) else {
            return false;
        };
        let cell = exact_core_data::cell(plan, index, exact_core_eval::ResourcePart::Value);
        let Value::List(held) = &self.graph.slots[cell].value else {
            return false;
        };
        Landing::of(self.landing(plan)).is_some_and(|landing| {
            landing.resource == index as f64
                && Items::ptr_eq(landing.held, held)
                && Items::ptr_eq(landing.reply, answer)
        })
    }
}

/// The mutations whose sources a session reserves: the plan's, and after them one for a
/// landing.
#[inline(always)]
pub(super) fn mutations<const DATA: bool, const SELECT: u32>(p: &Plan) -> usize {
    match (DATA, SELECT & DELIVERED) {
        (false, _) => 0,
        (true, 0) => p.mutations.len(),
        (true, _) => p.mutations.len() + 1,
    }
}
/// A new session's source of a landing, where `mask` is of the links that name its lists.
pub(super) fn named(state: &mut State, plan: &Plan, mask: u32) {
    if mask & DELIVERED != 0 {
        state.set_landing(plan, NAMED);
    }
}

/// A reply at the door, where a development build counts each element of a list as its
/// conformance reads it.
#[cfg(not(debug_assertions))]
#[inline(always)]
pub(super) fn door<'a, T>(reply: &'a T, _: &CoreSession) -> &'a T {
    reply
}
#[cfg(debug_assertions)]
pub(super) fn door<'a>(
    reply: &'a Option<(Capability, Answer)>,
    core: &'a CoreSession,
) -> Option<(Capability, Result<Door<'a>, &'a exact_core_data::Failure>)> {
    let (cap, answer) = reply.as_ref()?;
    Some((*cap, answer.as_ref().map(|value| Door { value, core })))
}
#[cfg(debug_assertions)]
pub(super) struct Door<'a> {
    value: &'a Value,
    core: &'a CoreSession,
}
#[cfg(debug_assertions)]
impl Door<'_> {
    pub fn conforms(&self, plan: &Plan, ty: exact_plan::TypesId) -> bool {
        let row = plan.type_(ty);
        match (row.kind, self.value, row.elem) {
            (TypeKind::List, Value::List(items), Some(elem)) => {
                let read = |item: &Value| {
                    self.core.table_work().count(|c| c.rows_visited += 1);
                    item.conforms(plan, elem)
                };
                plan.list_length_violation(ty, items.len()).is_none() && items.iter().all(read)
            }
            _ => self.value.conforms(plan, ty),
        }
    }
}

/// [`data::Staging::reply`] of the answer, or of the list whose landing the turn shows. Where
/// that is the held list, it is staged and found unchanged. The decoder of any other compared
/// the two and found that they differ, and a turn stages one value for a resource: a value of
/// another kind is staged, which no comparison reads a list for, and gives the list its place.
pub(super) fn stage_reply(
    staging: &mut data::Staging<'_>,
    turn: &mut Turn<'_>,
    resource: usize,
    answer: Answer,
) -> Result<(), CoreFault> {
    let (answer, list) = match Landing::of(staging.state.landing(staging.plan)) {
        Some(l) if Items::ptr_eq(l.reply, l.held) => (Ok(Value::List(l.reply.clone())), None),
        Some(l) => (Ok(Value::Unit), Some(l.reply.clone())),
        None => (answer, None),
    };
    staging.reply(turn, resource, answer)?;
    let cell = exact_core_data::cell(staging.plan, resource, exact_core_eval::ResourcePart::Value);
    if let (Some(list), Some(place)) = (list, staging.candidate.changes.get_mut(&cell)) {
        *place = Value::List(list);
    }
    Ok(())
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    /// What the target of a reply holds.
    #[inline(always)]
    fn held(&self, target: Target) -> Option<&Value> {
        match target {
            Target::Resource(index)
                if SELECT & crate::PAGINATED != 0
                    && self
                        .plan
                        .pagination(exact_plan::ResourcesId(index as u32))
                        .is_some() =>
            {
                None
            }
            Target::Resource(index) => self.resource_value(index),
            Target::Member { family, id } => {
                (self.state.as_ref()?.data.as_ref()?).member_value(family, id)
            }
            _ => None,
        }
    }

    /// A reply decoded against the value its resource holds. A list is asked for its places,
    /// and what the decoder answers is kept for the turn that delivers it, until one commits.
    pub fn decode_http(&mut self, cap: Capability, body: &[u8]) -> Option<Value> {
        self.http_answer(cap, body).ok()
    }

    /// The list decoder’s change record, available until the delivery turn consumes it.
    #[inline(always)]
    pub fn decoded(&self) -> Option<&Value> {
        let state = self
            .state
            .as_ref()
            .filter(|_| DATA && SELECT & DELIVERED != 0)?;
        match state.landing(&self.plan) {
            landing @ Value::Record(_) => Some(landing),
            _ => None,
        }
    }

    /// Whether `body` decodes for the target of `cap`. The session keeps nothing of it.
    pub fn reads_http(&self, cap: Capability, body: &[u8]) -> bool {
        let data = self.state.as_ref().and_then(|state| state.data.as_ref());
        (self.work_target(cap).zip(data))
            .is_some_and(|(target, data)| data.decode(&self.plan, target, body, None).is_ok())
    }

    pub fn http_answer(&mut self, cap: Capability, body: &[u8]) -> Answer {
        let missing = exact_core_data::Failure::unspecified;
        let target = self.work_target(cap).ok_or_else(missing)?;
        let held = self.held(target);
        let state = self.state.as_ref().ok_or_else(missing)?;
        let data = state.data.as_ref().ok_or_else(missing)?;
        if SELECT & DELIVERED == 0 {
            return data.decode(&self.plan, target, body, held);
        }
        let ask = match (target, held, state.landing(&self.plan)) {
            (Target::Resource(i), Some(Value::List(h)), Value::Bool(true) | Value::Record(_)) => {
                Some(Value::Record(
                    [Value::List(h.clone()), Value::Number(i as f64)].into(),
                ))
            }
            _ => None,
        };
        let answer = data.decode(&self.plan, target, body, ask.as_ref().or(held))?;
        if ask.is_none() {
            return Ok(answer);
        }
        let reply = Value::List(Landing::of(&answer).ok_or_else(missing)?.reply.clone());
        self.state.as_mut().unwrap().set_landing(&self.plan, answer);
        Ok(reply)
    }

    /// Before the turn that delivers `answer`: where it is what its decoder read, the landing
    /// stands for it, and the door reads no element of it. No other answer's turn is shown
    /// one. Answers the outcomes before that turn and whether a landing took over `answer`.
    #[inline(always)]
    pub(super) fn show(&mut self, cap: Capability, answer: &mut Answer) -> (usize, bool) {
        let mut landed = false;
        if SELECT & DELIVERED != 0 {
            let target = self.work_target(cap);
            if let Some(state) = self.state.as_mut() {
                if state.lands(&self.plan, target, answer) {
                    *answer = Err(exact_core_data::Failure::unspecified());
                    landed = true;
                } else {
                    state.rest(&self.plan);
                }
            }
        }
        (self.core.outcomes().len(), landed)
    }

    /// The lists a decode left for the turn that delivers one.
    #[cfg(test)]
    pub(super) fn landings(&self) -> usize {
        let state = self.state.as_ref().expect("a stateful session");
        usize::from(Landing::of(state.landing(&self.plan)).is_some())
    }

    /// The places a decode of `resource` left for the turn that delivers it.
    #[cfg(test)]
    pub(super) fn landed_places(&self, resource: usize) -> Option<Vec<u32>> {
        let landing = self.state.as_ref()?.landing(&self.plan);
        if Landing::of(landing)?.resource != resource as f64 {
            return None;
        }
        let Value::Record(landing) = landing else {
            return None;
        };
        let Value::List(places) = &landing[1] else {
            return None;
        };
        Some((places.iter().map(|p| p.as_number().unwrap() as u32)).collect())
    }
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    /// After a turn that wrote `written` commits: what was decoded is delivered, or is kept no
    /// longer.
    #[inline(always)]
    pub(super) fn rested<T>(&mut self, written: T) -> T {
        if DATA && SELECT & DELIVERED != 0 {
            if let Some(state) = self.state.as_mut() {
                state.rest(&self.plan);
            }
        }
        written
    }
}

impl State {
    pub(super) fn mutation_context<const SELECT: u32>(
        &self,
        index: usize,
    ) -> Option<Context<Value>> {
        let (_, address) = self
            .data
            .as_ref()?
            .observers()?
            .iter()
            .find(|(i, _)| *i == index)?;
        timers::instance_lives::<SELECT>(self, None)
            .into_iter()
            .find_map(|live| live.mounted_context(address))
    }
}
