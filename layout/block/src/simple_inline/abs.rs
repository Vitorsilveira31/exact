//! Simple `position: absolute` child placement for the cold block fast path.
use super::super::geometry::*;
use super::{place_child, solve_childless, zero_gutter_overflow};
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use exact_layout::*;

/// Places the absolute children of `node`, whose border box is `size`, in the slots of
/// `placed` from `abs_start`. `run` is the block's serial and whether it keeps the
/// observations of its previous run.
#[inline(never)]
#[allow(clippy::too_many_arguments)]
pub(super) fn place_simple_abs_children(
    (node, sp, s): (NodeKey, &ConstraintSpace, &BoxStyle),
    size: LayoutSize,
    kids: &[NodeKey],
    abs_start: usize,
    run: (u64, bool),
    patching_list: bool,
    placed: &mut ChildList,
    overflow: &mut LayoutRect,
    mut scroll: Option<(&mut ScrollContent, LayoutRect)>,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<()> {
    let tree = ctx.tree;
    let calc = tree.calc_table();
    let border = s.border;
    let prev = cold.prev;
    let cb = LayoutRect {
        x: border.left,
        y: border.top,
        width: size.width - border.left - border.right,
        height: size.height - border.top - border.bottom,
    };
    let basis = [Some(cb.width), Some(cb.height)];
    let inset_basis = [
        Some(cb.height),
        Some(cb.width),
        Some(cb.height),
        Some(cb.width),
    ];
    let allow_leaf = cold.has_builtin_leaf();
    let mut abs_idx = 0usize;

    for &ch in kids {
        let cinfo = tree.node_info(ch);
        let cs = cinfo.style;
        if cs.display == Display::None || cs.position != Position::Absolute {
            continue;
        }
        if !cs.has_simple_absolute_sizing()
            || cs.hypothetical_inline
            || cinfo.has_text
            || cinfo.deps.nan_lengths != 0
            || !zero_gutter_overflow(cs)
            || !matches!(
                cs.display,
                Display::Block
                    | Display::Flex
                    | Display::Grid
                    | Display::GridLanes
                    | Display::Inline
            )
        {
            return None;
        }
        let insets = resolve_lengths(cs.inset, inset_basis, calc).ok()?;
        if (insets[3].is_none() && insets[1].is_none())
            || (insets[0].is_none() && insets[2].is_none())
        {
            return None;
        }
        let margin = sides(cs.margin, basis[0], calc).ok()?;
        let pad = sides(cs.padding, basis[0], calc).ok()?;
        let edges = [
            pad.left + pad.right + cs.border.left + cs.border.right,
            pad.top + pad.bottom + cs.border.top + cs.border.bottom,
        ];
        let room = simple_positioned_room(
            cb,
            insets,
            [margin.top, margin.right, margin.bottom, margin.left],
        );
        let mut child_space = ConstraintSpace {
            available: room.map(Available::Definite),
            percent_basis: basis,
            new_formatting_context: true,
            env: sp.env,
            writing: Writing::default(),
            ..Default::default()
        };
        for (axis, [lo, hi]) in [[3, 1], [0, 2]].into_iter().enumerate() {
            if cs.size[axis] != LengthValue::Auto || insets[lo].is_none() || insets[hi].is_none() {
                continue;
            }
            let [min, max] = child_space
                .border_limits(cs, axis, edges[axis], calc)
                .ok()?;
            child_space.fixed[axis] = Some((room[axis].min(max).max(min), Definite(true)));
        }
        // An automatic width with an automatic inset shrinks to fit the content.
        if cs.size[0] == LengthValue::Auto && child_space.fixed[0].is_none() {
            return None;
        }
        let slot = abs_start + abs_idx;
        abs_idx += 1;
        let (cid, child_run, in_slot, child) = if !cinfo.children.is_empty() {
            let is_grid = matches!(cs.display, Display::Grid | Display::GridLanes);
            if cinfo.has_leaf || (is_grid && !non_scrolling_overflow(cs)) {
                return None;
            }
            let prev_slot = prev.map(|pf| (pf, slot));
            let (cid, child_run, in_slot) =
                cold.layout_child(ctx, (ch, &cinfo), child_space, prev_slot, None, budget)?;
            (cid, child_run, in_slot, ctx.arena.read_child(cid, cs)?)
        } else {
            if cs.aspect_ratio.is_some()
                || cs.uses_intrinsic_keyword(0)
                || cs.uses_intrinsic_keyword(1)
                || tree.text_style(ch).properties.is_some()
                || cinfo.has_leaf
                    && (!allow_leaf
                        || cs.leaf_sizing.is_replaced()
                        || matches!(cs.leaf_sizing, LeafSizing::Block { .. }))
            {
                return None;
            }
            let (cid, child_run, child) = solve_childless((ch, &cinfo), &child_space, ctx, cold)?;
            (cid, child_run, false, child)
        };

        let x = match (insets[3], insets[1]) {
            (Some(lo), _) => cb.x + lo + margin.left,
            (None, Some(hi)) => cb.x + cb.width - hi - child.size.width - margin.right,
            (None, None) => unreachable!(),
        };
        let y = match (insets[0], insets[2]) {
            (Some(lo), _) => cb.y + lo + margin.top,
            (None, Some(hi)) => cb.y + cb.height - hi - child.size.height - margin.bottom,
            (None, None) => unreachable!(),
        };
        let offset = LayoutPoint { x, y };
        if cold.recording_obs() && !(run.1 && in_slot) {
            let solver = cs.display.child_solver();
            cold.record_obs(ColdObs::layout(
                ctx.arena,
                (node, Solver::Block, run.0),
                (ch, solver, child_run),
                cid,
            ));
        }
        if let Some((content, port)) = &mut scroll {
            content.include_positioned(child.overflow, offset, child.size, *port, [false, false]);
        } else if has_scrollable_area(child.overflow) {
            extend_overflow(overflow, child.overflow, offset);
        }
        let item = PlacedChild {
            offset,
            fragment: cid,
        };
        place_child(ctx.arena, placed, patching_list, slot, item);
    }
    Some(())
}
