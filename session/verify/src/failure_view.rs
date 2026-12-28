//! Observe a failure load through the engine's committed frames.
use crate::walk::{self, Context, Input};
use crate::world::World;
use contract::resolved_use::UseViews;
use exact_core_engine::CoreEngine;
use exact_plan::{bytecode, Code, Opcode, Plan, RegionKind};
use exact_session::{Carries, Provenance};
use std::collections::BTreeSet;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Target {
    Resource(u64),
    Tail(u64),
    Mutation(u64),
}

impl Target {
    pub fn of(plan: &Plan, name: &str) -> Option<Self> {
        if let Some(index) = plan.resources.iter().position(|r| plan.str(r.name) == name) {
            return Some(Self::Resource(index as u64));
        }
        plan.mutations
            .iter()
            .position(|m| plan.str(m.name) == name)
            .map(|index| Self::Mutation(index as u64))
    }

    pub fn at_release(self, engine: &CoreEngine, name: &str) -> Self {
        match self {
            Self::Resource(i) if engine.pending_more(name) => Self::Tail(i),
            _ => self,
        }
    }

    fn guards(self, op: Opcode, index: u64) -> bool {
        match self {
            Self::Resource(i) => i == index && op == Opcode::FailedResource,
            Self::Tail(i) => i == index && op == Opcode::FailedMoreResource,
            Self::Mutation(i) => i == index && op == Opcode::FailedMutation,
        }
    }
}

pub fn failure_read(
    engine: &CoreEngine,
    target: Target,
    schema: crate::key::Schema,
) -> Result<bool, String> {
    let shown = schema.read(engine)?;
    let visible = shown.visible();
    let (resource, mutation) = match target {
        Target::Resource(index) | Target::Tail(index) => (Some(index as usize), None),
        Target::Mutation(index) => (None, Some(index as usize)),
    };
    engine.failure_read(&visible, resource, mutation)
}

/// Whether the screen shows what `on failed` wrote after the last input of `path`.
///
/// The states it wrote are read again with their values from before that input, and something
/// on screen must differ. So a handler that only sets its waiting flag back shows no failure.
///
/// When a send before that input failed too, the handler can write what is there already, which
/// is no write of the turn. The comparison then starts before the input that began the series.
/// A state counts only if the handler was the last action to write it. `world` is driven again.
pub(crate) fn handler_shown<E, M>(
    engine: &E,
    target: Target,
    path: &[Input],
    make: &M,
    world: &mut World,
    ctx: &Context<'_>,
) -> Result<bool, String>
where
    E: Carries + Provenance,
    M: Fn() -> Result<E, String>,
{
    let Target::Mutation(index) = target else { return Ok(false) };
    let index = index as usize;
    let Some(handler) = ctx.plan.failure_action(index) else { return Ok(false) };
    let writes = ctx.plan.action(handler).writes;
    if writes.is_empty() {
        return Ok(false);
    }
    // An action sends, and the open that starts a path runs none, so that prefix has no failure.
    let mut before = None;
    for sent in (1..path.len()).rev() {
        let mut earlier = make()?;
        walk::drive(&mut earlier, world, &path[..sent])??;
        if !earlier.read_engine().mutation_failed(index) {
            before = Some(earlier);
            break;
        }
    }
    let Some(before) = before else { return Ok(false) };
    let mut handled = BTreeSet::new();
    for turn in engine.turns(before.turns(0).len() as u64) {
        let writers = engine.detail(turn.index).map(|detail| detail.writers).unwrap_or_default();
        for write in turn.writes {
            match writers.get(&write.slot) == Some(&handler) {
                true => handled.insert(write.slot),
                false => handled.remove(&write.slot),
            };
        }
    }
    let engine = engine.read_engine();
    let before: Vec<_> = (writes.iter().map(|write| ctx.plan.write(write).slot))
        .filter(|&id| handled.contains(ctx.plan.str(ctx.plan.slot(id).name)))
        .filter_map(|id| Some((id, before.read_engine().root_state(id)?)))
        .collect();
    engine.shows_change_from(&ctx.schema.read(engine)?.visible(), &before)
}

/// A literal test ID under the positive arm of a declared failure guard.
pub fn witness(plan: &Plan, target: Target) -> Option<String> {
    let positive = |code: Code| {
        let mut reader = exact_plan::bytes::Reader::new(plan.code(code));
        let first = bytecode::decode(&mut reader).ok()?;
        let last = bytecode::decode(&mut reader).ok()?;
        let exact = target.guards(first.op, first.args[0])
            && last.op == Opcode::Return
            && reader.is_empty();
        exact.then_some(())
    };
    UseViews::new(plan).nodes().find_map(|node| {
        let id = node.test_id()?;
        node.arms()
            .iter()
            .any(|arm| {
                let region = plan.region(plan.arm(arm.id).region);
                region.kind == RegionKind::When
                    && region.arms.iter().next() == Some(arm.id)
                    && (positive(region.subject).is_some()
                        || (arm.use_id.is_some()
                            && node
                                .argument_alias_in(region.subject, region.arm)
                                .is_some_and(|(_, code)| positive(code).is_some())))
            })
            .then_some(id)
    })
}
