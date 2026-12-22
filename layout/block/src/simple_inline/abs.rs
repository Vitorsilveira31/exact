//! Simple `position: absolute` child placement for the cold block fast path.
use super::super::geometry::*;
use super::zero_gutter_overflow;
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use exact_layout::*;

#[inline(never)]
#[allow(clippy::too_many_arguments)]
pub(super) fn place_simple_abs_children(
    node: NodeKey,
    sp: &ConstraintSpace,
    size: LayoutSize,
    border: LayoutSides,
    kids: &[NodeKey],
    abs_start: usize,
    prev: Option<FragmentId>,
    rec_obs: bool,
    prev_keep_serial: Option<u64>,
    my_serial: u64,
    patching_list: bool,
    placed: &mut ChildList,
    overflow: &mut LayoutRect,
    scroll_content: &mut Option<ScrollContent>,
    scroll_port: Option<LayoutRect>,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<()> {
    let tree = ctx.tree;
    let calc = tree.calc_table();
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
        let slot = abs_start + abs_idx;
        abs_idx += 1;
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
        let solver = cs.display.child_solver();
        let (cid, child_run, reused_prev, f_size, f_ov, child_space_id) =
            if !cinfo.children.is_empty() {
                let is_grid = matches!(cs.display, Display::Grid | Display::GridLanes);
                if cinfo.has_leaf || (is_grid && !non_scrolling_overflow(cs)) {
                    return None;
                }
                let reused_prev = (!cold.has_patched(ch))
                    .then(|| {
                        prev.and_then(|pf| {
                            ctx.arena.reuse_child_if_matches(
                                pf,
                                slot,
                                ch,
                                cinfo.epoch,
                                &child_space,
                                cinfo.deps,
                                cinfo.hints,
                            )
                        })
                    })
                    .flatten();
                let reused = reused_prev.or_else(|| {
                    cold.lookup_cached(
                        ctx.arena,
                        ch,
                        solver,
                        &child_space,
                        cinfo.deps,
                        cinfo.hints,
                        cinfo.epoch,
                    )
                });
                let (cid, child_run) = if let Some(id) = reused {
                    (id, None)
                } else {
                    let child_prev = prev
                        .and_then(|pf| ctx.arena.prev_child_at(pf, slot, ch))
                        .map(|(id, _)| id);
                    let child_ctx = StepContext {
                        prior: None,
                        tree,
                        arena: ctx.arena,
                        node: ch,
                        key: None,
                        child: None,
                        child_proof: None,
                        provisional: ctx.provisional,
                        shaping: &[],
                        inline_cache: None,
                    };
                    let qk = QuestionKind::Layout(child_space);
                    let Ok(FrameAnswer::Layout(id)) =
                        cold.try_answer(solver, &qk, &child_ctx, child_prev, budget)?
                    else {
                        return None;
                    };
                    (id, rec_obs.then(|| cold.last_serial()).filter(|&s| s != 0))
                };
                let (f_size, f_ov, oof_empty, child_space_id) = ctx.arena.with(cid, |f| {
                    (
                        f.size,
                        f.overflow_for_parent(cs),
                        f.out_of_flow.is_empty(),
                        f.key.0,
                    )
                });
                if !oof_empty {
                    ctx.arena.release(cid);
                    return None;
                }
                (cid, child_run, reused_prev, f_size, f_ov, child_space_id)
            } else {
                if cs.aspect_ratio.is_some()
                    || cs.uses_intrinsic_keyword(0)
                    || cs.uses_intrinsic_keyword(1)
                    || tree.text_style(ch).properties.is_some()
                {
                    return None;
                }
                let (f_size, bls, cpad, bfc_off, cproof) = if cinfo.has_leaf {
                    if !allow_leaf
                        || cs.leaf_sizing.is_replaced()
                        || matches!(cs.leaf_sizing, LeafSizing::Block { .. })
                    {
                        return None;
                    }
                    let src = tree.leaf_source(ch).flatten()?;
                    let ([w, h], bl, cproof) = measure_simple_leaf(
                        tree,
                        ch,
                        src.as_ref(),
                        &child_space,
                        edges,
                        cold.leaf_memos,
                    )?;
                    let child_bl = bl.map(|b| b + pad.top + cs.border.top);
                    (
                        LayoutSize {
                            width: w,
                            height: h,
                        },
                        Baselines {
                            first: child_bl,
                            last: child_bl,
                        },
                        pad,
                        None,
                        cproof,
                    )
                } else {
                    let cm = Metrics::new(cs, &child_space, calc).ok()?;
                    let (w, h) = (cm.used(0, Z), cm.used(1, Z));
                    let cproof = if cm.size[1].is_some_and(|v| v == h) && cm.definite[1] {
                        HeightProof::Definite
                    } else {
                        HeightProof::Measured
                    };
                    (
                        LayoutSize {
                            width: w,
                            height: h,
                        },
                        Baselines::default(),
                        cm.padding,
                        (cs.display == Display::Block).then_some(Z),
                        cproof,
                    )
                };
                let f_ov = LayoutRect {
                    width: f_size.width,
                    height: f_size.height,
                    ..Default::default()
                };
                let cid = if cinfo.has_leaf && !cs.is_scroll_container() {
                    ctx.arena.insert_leaf_in_space(
                        &child_space,
                        cinfo.deps,
                        cinfo.hints,
                        cinfo.epoch,
                        ch,
                        f_size,
                        cpad,
                        cs.border,
                        bls,
                        None,
                        cproof,
                    )
                } else {
                    let scroll = cs
                        .is_scroll_container()
                        .then(|| ScrollContent::default().finish(cs, f_size, [false; 2]))
                        .flatten();
                    ctx.arena.insert_in_space(
                        &child_space,
                        cinfo.deps,
                        cinfo.hints,
                        cinfo.epoch,
                        Fragment {
                            node: ch,
                            size: f_size,
                            padding: cpad,
                            border: cs.border,
                            baselines: bls,
                            overflow: f_ov,
                            scroll,
                            bfc_block_offset: bfc_off,
                            proof: cproof,
                            provisional: ctx.provisional,
                            ..Default::default()
                        },
                    )
                };
                let child_space_id = if rec_obs {
                    ctx.arena.with(cid, |f| f.key.0)
                } else {
                    SpaceId::default()
                };
                (
                    cid,
                    rec_obs.then(|| cold.alloc_serial()),
                    None,
                    f_size,
                    f_ov,
                    child_space_id,
                )
            };

        let x = match (insets[3], insets[1]) {
            (Some(lo), _) => cb.x + lo + margin.left,
            (None, Some(hi)) => cb.x + cb.width - hi - f_size.width - margin.right,
            (None, None) => unreachable!(),
        };
        let y = match (insets[0], insets[2]) {
            (Some(lo), _) => cb.y + lo + margin.top,
            (None, Some(hi)) => cb.y + cb.height - hi - f_size.height - margin.bottom,
            (None, None) => unreachable!(),
        };
        let offset = LayoutPoint { x, y };
        if rec_obs && (prev_keep_serial.is_none() || reused_prev.is_none()) {
            cold.record_obs(ColdObs {
                parent: node,
                parent_solver: Solver::Block,
                parent_run: my_serial,
                child: ch,
                child_solver: solver,
                child_run,
                fragment: cid,
                space: child_space_id,
                ineligible: false,
                measure_unconstrained_block: false,
                intrinsic_sizes: None,
                max_content_only: false,
            });
        }
        if let (Some(sc), Some(port)) = (scroll_content.as_mut(), scroll_port) {
            sc.include_positioned(f_ov, offset, f_size, port, [false, false]);
        } else if has_scrollable_area(f_ov) {
            extend_overflow(overflow, f_ov, offset);
        }
        let item = PlacedChild {
            offset,
            fragment: cid,
        };
        if patching_list {
            if placed.get(slot) != Some(&item) {
                placed.replace(ctx.arena, slot, item);
            }
            ctx.arena.release(cid);
        } else {
            placed.push_retained(ctx.arena, item);
        }
    }
    Some(())
}
