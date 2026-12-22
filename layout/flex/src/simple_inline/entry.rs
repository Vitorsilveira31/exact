//! The cold flex path's entry: which questions it takes.
use super::*;

#[inline(never)]
pub(crate) fn try_answer_simple_flex(
    kind: &QuestionKind,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<Result<FrameAnswer, LayoutRefusal>> {
    #[cfg(debug_assertions)]
    if budget.flex_paths.is_some() {
        return None;
    }
    if ctx.provisional.is_some() || !cold.has_builtin(Solver::Flex) {
        return None;
    }
    if let QuestionKind::Intrinsic(input) = kind {
        if cold.recording_obs() {
            return None;
        }
        return crate::intrinsic::try_answer_simple_intrinsic(ctx.node, input, ctx, cold, budget)
            .map(|sizes| Ok(FrameAnswer::Intrinsic(sizes)));
    }
    if cold.is_declined(ctx.node) {
        return None;
    }
    let (QuestionKind::Layout(space) | QuestionKind::Measure(space)) = kind else {
        return None;
    };
    if cold.depth() == 0 {
        return None;
    }
    let id = solve_simple_flex(
        ctx.node,
        space,
        ctx.key,
        ctx.provisional,
        ctx,
        cold,
        budget,
        cold.depth(),
        false,
    )?;
    Some(Ok(FrameAnswer::Layout(id)))
}

/// Solves a container of at most `N` items without allocating for them.
#[inline(never)]
#[allow(clippy::too_many_arguments)]
pub(super) fn solve_simple_flex_buf<const N: usize>(
    node: NodeKey,
    info: &NodeInfo<'_>,
    space: &ConstraintSpace,
    key: Option<(SpaceId, Epoch)>,
    provisional: Option<EstimateRevision>,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
    m: &ContainerMetrics,
) -> Option<FragmentId> {
    let mut items = [SimpleItem::EMPTY; N];
    let mut ids = [None; N];
    let mut guard = PrebuiltGuard::new(ctx.arena, &mut ids);
    let id = solve_simple_flex_items(
        node,
        info,
        space,
        key,
        provisional,
        ctx,
        cold,
        budget,
        depth,
        m,
        &mut items,
        &mut guard,
    );
    if id.is_none() {
        guard.keep(ctx.tree, cold);
    }
    id
}
