//! The flexible lengths of a line (CSS Flexbox 1 §9.7), and the automatic minimums (§4.5) that
//! are measured only where the line needs them.
use super::grower::holds_zero_basis;
use super::images::settle_images;
use super::support::{
    fill_deferred_minimums, height_sets_width, resolve_line_flex, reveal_held_bases,
    ContainerMetrics, OptU, SimpleItem, SimpleLine,
};
use crate::distribution::{factor, PhaseShares};
use crate::geometry::*;
use crate::intrinsic::content_width_over;
use exact_layout::*;

/// The automatic minimum of a row item whose flex base size is given, or `None` where the
/// general solver has to answer. In a line that `grows` it, `resolve_line` measures what
/// the line needs of it later, and this returns zero.
#[inline(never)]
#[allow(clippy::too_many_arguments)]
pub(super) fn auto_min_for_opt_base(
    base: U,
    it: &mut SimpleItem,
    grows: bool,
    m: &ContainerMetrics,
    env: EnvRevision,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
) -> Option<U> {
    if m.a == 1 || it.is_container() && height_sets_width(m, ctx, cold, it.node) {
        return None;
    }
    if grows {
        it.tried = OptU::some(U::MAX);
        return Some(ZERO);
    }
    let min = minimum_over(base, it, (env, m.item_basis[0]), ctx, cold, budget, depth)?;
    if min <= base {
        return Some(ZERO);
    }
    // After an edit the general solver takes the row: what it records of such a container lets
    // later edits stop inside it.
    (it.is_leaf() || !cold.edits()).then_some(min)
}

/// The automatic minimum of an item where that is over `enough`, else a size from it to
/// `enough`.
fn minimum_over(
    enough: U,
    it: &SimpleItem,
    given: (EnvRevision, Option<U>),
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
) -> Option<U> {
    let edges = it.edges[0];
    if it.is_container() {
        let enough = enough + edges;
        let width = content_width_over(it.node, given, enough, ctx, cold, budget, depth)?;
        return Some(it.content_minimum(0, width));
    }
    let (tree, memos) = (ctx.tree, &mut *cold.leaf_memos);
    let src = tree.leaf_source(it.node).flatten()?;
    let src = src.as_ref();
    // The minimum may be bounded to `enough` whatever the text is.
    let bounded = it.content_minimum(0, U::MAX) <= enough;
    let enough = if bounded { U::MAX } else { enough };
    let min = measure_leaf_over(tree, it.node, src, given.0, enough, memos)?.0;
    Some(it.content_minimum(0, min + edges))
}

/// Resolves the targets of the items of a line, with the minimums it needs.
#[inline(never)]
#[allow(clippy::too_many_arguments)]
pub(super) fn resolve_line(
    line: &mut SimpleLine,
    items: &mut [SimpleItem],
    capacity: i64,
    m: &ContainerMetrics,
    env: EnvRevision,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
) -> Option<()> {
    // Below negative margins, a column as tall as its content has room for its items to grow, and
    // they share it from a basis of zero otherwise than from their contents.
    if line.hyp_sum < 0 && m.c_inner[m.a].is_none() && holds_zero_basis(items, ctx.tree) {
        return None;
    }
    flex_line(line, items, capacity, m, env, ctx, cold, budget, depth)?;
    if m.has_image {
        line.reads_height = !settle_images(m, items, ctx.tree, env, cold.leaf_memos)?;
    }
    Some(())
}

/// Resolves the flexible lengths of the line.
#[allow(clippy::too_many_arguments)]
#[inline(always)]
fn flex_line(
    line: &mut SimpleLine,
    items: &mut [SimpleItem],
    capacity: i64,
    m: &ContainerMetrics,
    env: EnvRevision,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
) -> Option<()> {
    let given = (env, m.item_basis[0]);
    while line.unmeasured && items.iter().any(|it| it.tried.is_some()) {
        // Targets that all reach their minimums fit the line, so it grows with those counted
        // too (CSS Flexbox 1 §9.7 step 1).
        let grows = capacity > line.hyp_sum - line.extras;
        if grows {
            grow_line(line, items, capacity, 0)?;
        }
        if !measure_minimums(line, items, grows, given, ctx, cold, budget, depth)? && grows {
            return Some(());
        }
    }
    let free = capacity - (line.hyp_sum - line.extras);
    if free > 0 && line.grow_total > 0. {
        return grow_line(line, items, capacity, m.a);
    }
    if free >= 0 || !line.any_shrink {
        // The minimums took the room of a line that grew without them.
        for it in items.iter_mut().filter(|_| line.unmeasured) {
            it.target = it.hypothetical;
        }
        return Some(());
    }
    reveal_held_bases(items, m, env, ctx, cold, budget)?;
    if m.a == 1 {
        return resolve_line_flex(items, capacity, false, 1);
    }
    let tree = ctx.tree;
    fill_deferred_minimums(items, tree, env, cold.leaf_memos)?;
    for it in items.iter_mut() {
        if cold.recording_obs() {
            it.set_shrinks(it.shrink > 0.);
        }
        if !it.needs_auto_min() || factor(it.shrink) == 0. {
            continue;
        }
        if tree.style(it.node).leaf_sizing.is_replaced()
            || it.is_container() && height_sets_width(m, ctx, cold, it.node)
        {
            return None;
        }
        it.tried = OptU::some(U::MAX);
        it.set_needs_auto_min(false);
        it.set_obs_content_main(true);
    }
    loop {
        resolve_line_flex(items, capacity, false, 0)?;
        if !measure_minimums(line, items, true, given, ctx, cold, budget, depth)? {
            return Some(());
        }
    }
}

/// Resolves the targets of the items of a line that has room to grow them.
#[inline]
fn grow_line(line: &SimpleLine, items: &mut [SimpleItem], capacity: i64, a: usize) -> Option<()> {
    // The sole growing item takes all the room whatever its flex base size is.
    let shares = |it: &SimpleItem| {
        let g = factor(it.grow);
        g > 0. && (g < 1. || g < line.grow_total)
    };
    let free = capacity - (line.hyp_sum - line.extras);
    // A width measured up to the maximum does not show whether the content is wider: only an item
    // whose content is not takes part in the shares. A share under a unit leaves no trace of that.
    let hides_share = |it: &SimpleItem| {
        it.base_clamped() && free as f64 * factor(it.grow) < line.grow_total.max(1.)
    };
    if (items.iter()).any(|it| (it.base_held_at_minimum(a) || hides_share(it)) && shares(it)) {
        return None;
    }
    if line.grow_clamped > 0 || line.grow_total < 1. {
        return resolve_line_flex(items, capacity, true, a);
    }
    let mut shares = PhaseShares::new(free);
    for it in items.iter_mut().rev() {
        let share = shares.next(factor(it.grow), it.through);
        let raw = i64::from(it.hypothetical.raw()) + share;
        it.target = U::from_raw(raw.clamp(0, i32::MAX.into()) as i32);
        if it.tried.is_some() {
            it.tried = OptU::some(it.target);
        }
    }
    Some(())
}

/// Measures the unmeasured minimums that are over the sizes the line `tried`, or else over
/// the base sizes. Returns whether there was one: the line is then to be resolved again, as if
/// that minimum had been known.
#[allow(clippy::too_many_arguments)]
fn measure_minimums(
    line: &mut SimpleLine,
    items: &mut [SimpleItem],
    tried: bool,
    given: (EnvRevision, Option<U>),
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
    depth: u8,
) -> Option<bool> {
    let mut over = false;
    for it in items {
        let Some(size) = it.tried.get() else {
            continue;
        };
        let enough = if tried { size } else { it.base };
        let min = minimum_over(enough, it, given, ctx, cold, budget, depth)?;
        if min > enough {
            over = true;
            it.min_content_main = min;
            if it.is_container() {
                it.set_needs_auto_min(false);
                it.set_obs_content_main(true);
            }
            let hypothetical = it.hypothetical.max(min);
            line.hyp_sum += i64::from((hypothetical - it.hypothetical).raw());
            line.grow_clamped += u32::from(hypothetical != it.base);
            it.hypothetical = hypothetical;
            it.target = hypothetical;
        } else if tried {
            continue;
        }
        it.tried = OptU::NONE;
    }
    Some(over)
}
