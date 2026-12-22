//! Synchronous cold-inline, O(1) tail-append, and checkpointed smooth-resize fast paths
//! for CSS Grid Level 3 Grid Lanes (`display: grid-lanes` / `inline-grid-lanes`).
use super::{
    advance_cursor, grid_axis_for, has_item_bit, lanes_item_geometry, pick_lane, resolve_lane_span,
    resolve_tolerance, set_item_bit, span_extent, try_resolve_definite_tracks,
};
use crate::geometry::*;
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use crate::repeat::RepeatPlan;
use crate::simple_inline::support::{
    publish_childless, solve_empty_grid_item, solve_leaf_grid_item,
};
use crate::simple_inline::{plain_item, ItemSolvers};
use crate::tracks::{unit, SmallBuf};
use alloc::rc::Rc;
use exact_layout::*;

const ZERO: LayoutUnit = LayoutUnit::ZERO;
const MAX_FAST_LANES: usize = 64;
const MAX_FAST_ITEMS: usize = 16_384;
const MAX_APPEND_BATCH: usize = 32;

struct LanesParams<'a> {
    node: NodeKey,
    info: &'a NodeInfo<'a>,
    space: &'a ConstraintSpace,
    geom: BoxGeometry,
    grid_axis: usize,
    track_starts: SmallBuf<i64, 8>,
    track_sizes: SmallBuf<LayoutUnit, 8>,
    equal_tracks: bool,
    grid_inner: LayoutUnit,
    grid_gap: LayoutUnit,
    stack_gap: LayoutUnit,
    tolerance: i64,
    tolerance_infinite: bool,
    solvers: ItemSolvers,
}

/// Where the next item can go: each lane's end, the lanes that hold an item, and the
/// auto-placement cursor.
struct LaneState {
    ends: SmallBuf<i64, 8>,
    has_item: u64,
    cursor: usize,
}

/// The lanes an item takes and its start in the stacking axis.
struct LanePlace {
    lane: usize,
    span: usize,
    explicit: bool,
    stack_pos: i64,
}

impl LanePlace {
    #[inline]
    fn record(&self, outer_stack: i64) -> LaneItemRecord {
        let clamp = |v: i64| v.clamp(i32::MIN.into(), i32::MAX.into()) as i32;
        LaneItemRecord {
            start_lane: self.lane as u16,
            span: self.span as u16,
            stack_start: clamp(self.stack_pos),
            outer_stack: clamp(outer_stack),
        }
    }
}

impl LaneState {
    fn new(ends: &[i64], has_item: u64, cursor: u32) -> Self {
        let mut buf = SmallBuf::from_elem(0, ends.len());
        buf.copy_from_slice(ends);
        LaneState {
            ends: buf,
            has_item,
            cursor: cursor as usize,
        }
    }

    /// The state after the last item of a recorded layout.
    fn tail(rec: &LanesRecord) -> Self {
        Self::new(&rec.tail_running_pos, rec.tail_has_item, rec.tail_cursor)
    }

    #[inline]
    fn pick(&self, p: &LanesParams<'_>, cs: &BoxStyle) -> LanePlace {
        let (explicit, span) = resolve_lane_span(cs, p.grid_axis, self.ends.len());
        let (lane, stack_pos) = pick_lane(
            &self.ends,
            |t| has_item_bit(self.has_item, t),
            self.cursor,
            explicit,
            span,
            i64::from(p.stack_gap.raw()),
            p.tolerance,
            p.tolerance_infinite,
        );
        LanePlace {
            lane,
            span,
            explicit: explicit.is_some(),
            stack_pos,
        }
    }

    #[inline]
    fn place(&mut self, at: &LanePlace, outer_stack: i64) {
        self.ends[at.lane..at.lane + at.span].fill(at.stack_pos + outer_stack);
        set_item_bit(&mut self.has_item, at.lane, at.span);
        let lanes = self.ends.len();
        self.cursor = advance_cursor(self.cursor, at.explicit, at.lane, at.span, lanes);
    }

    fn checkpoint(&self, item_idx: usize) -> Rc<LaneCheckpoint> {
        Rc::new(LaneCheckpoint {
            item_idx,
            cursor: self.cursor as u32,
            running_pos: self.ends.to_vec(),
            has_item: self.has_item,
        })
    }

    fn is_at(&self, checkpoint: &LaneCheckpoint) -> bool {
        checkpoint.cursor as usize == self.cursor
            && checkpoint.has_item == self.has_item
            && checkpoint.running_pos.as_slice() == &*self.ends
    }
}

#[inline]
fn is_explicit_placement(cs: &BoxStyle, grid_axis: usize) -> bool {
    let [a, b] = cs.grid_item.placement[grid_axis];
    matches!(a, GridLine::Line(_)) || matches!(b, GridLine::Line(_))
}

#[inline]
fn record_matches(
    rec: &LanesRecord,
    pf: FragmentId,
    p: &LanesParams<'_>,
    arena: &FragmentArena,
) -> bool {
    if rec.fragment != pf
        || rec.grid_axis as usize != p.grid_axis
        || rec.grid_gap != p.grid_gap
        || rec.stack_gap != p.stack_gap
        || rec.tolerance != p.tolerance
        || rec.tolerance_infinite != p.tolerance_infinite
        || rec.content_start.x != p.geom.start[0]
        || rec.content_start.y != p.geom.start[1]
        || rec.padding != p.geom.padding
        || rec.border != p.info.style.border
        || rec.justify_items != p.info.style.grid_container.justify_items
        || rec.align_items != p.info.style.align_items
        || rec.track_starts.as_slice() != &*p.track_starts
        || rec.track_sizes.as_slice() != &*p.track_sizes
    {
        return false;
    }
    let norm = p.space.normalize_for(p.info.deps, p.info.hints);
    arena.space(rec.space) == norm
}

struct SolvedChild {
    id: FragmentId,
    child: ChildSummary,
    outer_stack: i64,
    offset: LayoutPoint,
    flow_y: i64,
    child_run: u64,
    contained: bool,
}

impl SolvedChild {
    /// The line this item gives its container at one end of the stacking axis.
    fn baseline(&self, last: bool) -> LayoutUnit {
        let line = self.child.baselines.for_alignment(last);
        unit(self.flow_y) + line.unwrap_or(self.child.size.height)
    }
}

#[allow(clippy::too_many_arguments)]
fn solve_lanes_child(
    p: &LanesParams<'_>,
    ch: NodeKey,
    at: &LanePlace,
    child_prev: Option<FragmentId>,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<SolvedChild> {
    let tree = ctx.tree;
    let calc = tree.calc_table();
    let s = p.info.style;
    let cinfo = tree.node_info(ch);
    let cs = cinfo.style;
    if !plain_item(&cinfo) {
        return None;
    }
    let (has_kids, is_leaf) = p.solvers.supports(tree, ch, &cinfo)?;
    // The general solver decides the scroll geometry of a childless scroll container.
    if !has_kids && cs.is_scroll_container() {
        return None;
    }
    let span_size = span_extent(&p.track_starts, &p.track_sizes, at.lane, at.span);
    let mut item_geom = lanes_item_geometry(
        &p.geom,
        s,
        cs,
        cinfo.has_leaf,
        p.grid_axis,
        p.track_starts[at.lane],
        span_size,
        at.stack_pos,
        calc,
    )
    .ok()?;
    let (cid, child_run, child) = if has_kids {
        let (cid, run, _) =
            cold.layout_child(ctx, (ch, &cinfo), item_geom.space, None, child_prev, budget)?;
        (cid, run, ctx.arena.read_child(cid, cs)?)
    } else {
        let solved = if is_leaf {
            solve_leaf_grid_item(
                tree,
                ch,
                cs,
                &mut item_geom.space,
                item_geom.fit_inline,
                cold.leaf_memos,
                calc,
            )?
        } else {
            solve_empty_grid_item(cs, &item_geom.space, calc)?
        };
        publish_childless(ctx.arena, cold, (ch, &cinfo), &item_geom.space, solved)
    };
    let (f_size, f_ov) = (child.size, child.overflow);

    let stack_axis = 1 - p.grid_axis;
    let f_logical = [f_size.width, f_size.height];
    let m_before = i64::from(item_geom.margin[stack_axis][0].unwrap_or_default().raw());
    let m_after = i64::from(item_geom.margin[stack_axis][1].unwrap_or_default().raw());
    let outer_stack = m_before + i64::from(f_logical[stack_axis].raw()) + m_after;
    let grid_off = item_geom.offset(p.grid_axis, f_logical[p.grid_axis]);
    let stack_off = i64::from(p.geom.start[stack_axis].raw()) + at.stack_pos + m_before;
    let logical_off = if p.grid_axis == 0 {
        [grid_off, stack_off]
    } else {
        [stack_off, grid_off]
    };
    let flow_y = logical_off[1];
    let mut offset = LayoutPoint {
        x: unit(logical_off[0]),
        y: unit(logical_off[1]),
    };
    let is_rel = cs.position == Position::Relative && cs.inset != [LengthValue::Auto; 4];
    if is_rel {
        let Ok(delta) = relative_offset(
            cs.inset,
            [
                Some(item_geom.size[0]),
                (p.grid_axis == 1).then_some(item_geom.size[1]),
            ],
            Writing::default(),
            calc,
        ) else {
            ctx.arena.release(cid);
            return None;
        };
        offset = LayoutPoint {
            x: offset.x + delta.x,
            y: offset.y + delta.y,
        };
    }
    let total_w = p.grid_inner + p.geom.edges[0];
    let contained = p.grid_axis == 0
        && p.geom.basis[1].is_none()
        && !is_rel
        && m_before >= 0
        && m_after >= 0
        && f_ov.x >= ZERO
        && f_ov.y >= ZERO
        && f_ov.x + f_ov.width <= f_size.width
        && f_ov.y + f_ov.height <= f_size.height
        && offset.x >= ZERO
        && offset.y >= ZERO
        && offset.x + f_size.width <= total_w;
    Some(SolvedChild {
        id: cid,
        child,
        outer_stack,
        offset,
        flow_y,
        child_run,
        contained,
    })
}

#[inline]
fn record_child_obs(
    p: &LanesParams<'_>,
    my_serial: u64,
    ch: NodeKey,
    solved: &SolvedChild,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
) {
    if cold.recording_obs() {
        let solver = ctx.tree.style(ch).display.child_solver();
        cold.record_obs(ColdObs::layout(
            ctx.arena,
            (p.node, Solver::Grid, my_serial),
            (ch, solver, solved.child_run),
            solved.id,
        ));
    }
}

#[inline]
fn finish_lanes_fragment(
    p: &LanesParams<'_>,
    list: ChildList,
    lanes: LaneState,
    items: LaneItemList,
    checkpoints: Vec<Rc<LaneCheckpoint>>,
    overflow_contained: bool,
    overflow_accum: LayoutRect,
    baselines: Baselines,
    proved: bool,
    save_record: bool,
    my_serial: u64,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
) -> FragmentId {
    let stack_axis = 1 - p.grid_axis;
    let stack_content = unit(lanes.ends.iter().copied().max().unwrap_or(0));
    let [smin, smax] = p.geom.limits[stack_axis];
    let stack_inner = p.geom.basis[stack_axis].unwrap_or_else(|| stack_content.max(smin).min(smax));
    let total_size = if p.grid_axis == 0 {
        LayoutSize {
            width: p.grid_inner + p.geom.edges[0],
            height: stack_inner + p.geom.edges[1],
        }
    } else {
        LayoutSize {
            width: stack_inner + p.geom.edges[0],
            height: p.grid_inner + p.geom.edges[1],
        }
    };
    let final_overflow = if overflow_contained {
        border_box(total_size)
    } else {
        union(
            border_box(total_size),
            overflow_accum,
            LayoutPoint::default(),
        )
    };
    let proof = if p.geom.definite_block {
        HeightProof::Definite
    } else if proved {
        HeightProof::Measured
    } else {
        HeightProof::Unproved
    };
    let frag = Fragment {
        node: p.node,
        size: total_size,
        children: list,
        baselines,
        padding: p.geom.padding,
        border: p.info.style.border,
        overflow: final_overflow,
        proof,
        provisional: ctx.provisional,
        ..Default::default()
    };
    let id = ctx.arena.insert_box(ctx.key, p.space, p.info, frag);
    if save_record && p.grid_axis == 0 {
        let space_id = ctx.arena.with(id, |f| f.key.0);
        let rec = LanesRecord {
            fragment: id,
            space: space_id,
            run_serial: my_serial,
            grid_axis: 0,
            track_starts: p.track_starts.to_vec(),
            track_sizes: p.track_sizes.to_vec(),
            equal_tracks: p.equal_tracks,
            grid_gap: p.grid_gap,
            stack_gap: p.stack_gap,
            tolerance: p.tolerance,
            tolerance_infinite: p.tolerance_infinite,
            content_start: LayoutPoint {
                x: p.geom.start[0],
                y: p.geom.start[1],
            },
            padding: p.geom.padding,
            border: p.info.style.border,
            justify_items: p.info.style.grid_container.justify_items,
            align_items: p.info.style.align_items,
            checkpoints,
            overflow_contained,
            tail_cursor: lanes.cursor as u32,
            tail_running_pos: lanes.ends.into_vec(),
            tail_has_item: lanes.has_item,
            items,
        };
        ctx.arena.set_lanes_record(p.node, Some(Rc::new(rec)));
    }
    if cold.recording_obs() {
        cold.set_last_serial(my_serial);
        if save_record && p.grid_axis == 0 {
            cold.record_bookmark(p.node, id, my_serial);
        }
    }
    id
}

/// Splice any short-circuited overlay fragments in `0..limit` whose indices are outside
/// `skip_lo..skip_hi`. Returns `false` if any overlay does not match expected geometry.
fn splice_overlays(
    node: NodeKey,
    pf: FragmentId,
    kids: &[NodeKey],
    limit: usize,
    skip_lo: usize,
    skip_hi: usize,
    list: &mut ChildList,
    ctx: &StepContext<'_>,
    cold: &ColdContext<'_>,
) -> bool {
    let Some(overlays) = cold.bookmark_overlays(node, pf) else {
        return true;
    };
    for &idx in overlays {
        if idx >= limit || (idx >= skip_lo && idx < skip_hi) {
            continue;
        }
        let Some(&old_placed) = list.get(idx) else {
            return false;
        };
        let ch = kids[idx];
        let Some(new_fid) = cold.patched_fragment(ch) else {
            return false;
        };
        if new_fid != old_placed.fragment {
            let (old_sz, new_sz) = (
                ctx.arena.with(old_placed.fragment, |f| f.size),
                ctx.arena.with(new_fid, |f| f.size),
            );
            if old_sz != new_sz {
                return false;
            }
            list.replace(
                ctx.arena,
                idx,
                PlacedChild {
                    fragment: new_fid,
                    ..old_placed
                },
            );
        }
    }
    true
}

/// Fast Path A: O(1) tail append (`N -> N + delta`, `delta <= 32`) using persistent
/// chunk-shared `ChildList` + `LaneItemList` + `LanesRecord::tail_*`.
fn try_append_grid_lanes(
    p: &LanesParams<'_>,
    pf: FragmentId,
    rec: &LanesRecord,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<FragmentId> {
    let kids = p.info.children;
    let prev_len = rec.items.len();
    let delta = kids.len().checked_sub(prev_len)?;
    if prev_len == 0 || delta == 0 || delta > MAX_APPEND_BATCH {
        return None;
    }
    let rec_obs = cold.recording_obs();
    let my_serial = if rec_obs {
        cold.prev_serial(p.node)?
    } else {
        0
    };
    let prev_children = ctx.arena.with(pf, |f| f.children.clone());
    if prev_children.len() != prev_len {
        return None;
    }
    if let Some((first, _end)) = cold.bookmark_dirty(p.node, pf) {
        if first < prev_len {
            return None;
        }
    } else {
        // Non-TX fallback: verify prefix children unchanged by node + epoch.
        let tree = ctx.tree;
        for i in 0..prev_len {
            let ch = kids[i];
            let pc = prev_children.get(i)?;
            if cold.has_patched(ch) {
                return None;
            }
            let ok = ctx.arena.with(pc.fragment, |cf| {
                cf.node == ch && cf.key.1 == tree.epoch(ch)
            });
            if !ok {
                return None;
            }
        }
    }
    let needed = (delta as u32).saturating_mul(3).saturating_add(4);
    if budget.remaining < needed {
        cold.mark_transient_decline();
        return None;
    }

    let mut list = prev_children.clone_prefix(ctx.arena, prev_len);
    if !splice_overlays(
        p.node, pf, kids, prev_len, prev_len, prev_len, &mut list, ctx, cold,
    ) {
        return None;
    }
    let mut new_items = rec.items.clone();
    let mut checkpoints = rec.checkpoints.clone();
    let mut lanes = LaneState::tail(rec);
    let mut overflow_contained = rec.overflow_contained && p.geom.basis[1].is_none();
    let mut overflow_accum = if overflow_contained {
        LayoutRect::default()
    } else {
        ctx.arena.with(pf, |f| f.overflow)
    };
    let mut baselines = ctx.arena.with(pf, |f| f.baselines);
    let mut proved = ctx.arena.with(pf, |f| f.proof != HeightProof::Unproved);

    for i in prev_len..kids.len() {
        if i % LANE_CHECKPOINT_STRIDE == 0 {
            checkpoints.push(lanes.checkpoint(i));
        }
        let ch = kids[i];
        let cs = ctx.tree.style(ch);
        let at = lanes.pick(p, cs);
        let solved = solve_lanes_child(p, ch, &at, None, ctx, cold, budget)?;
        lanes.place(&at, solved.outer_stack);
        baselines.last = Some(solved.baseline(true));
        proved &= solved.child.proof != HeightProof::Unproved;
        if overflow_contained && !solved.contained {
            overflow_contained = false;
            overflow_accum = ctx.arena.with(pf, |f| f.overflow);
        }
        if !overflow_contained {
            overflow_accum = union(overflow_accum, solved.child.overflow, solved.offset);
        }
        record_child_obs(p, my_serial, ch, &solved, ctx, cold);
        list.push_retained(
            ctx.arena,
            PlacedChild {
                offset: solved.offset,
                fragment: solved.id,
            },
        );
        new_items.push(at.record(solved.outer_stack));
    }

    budget.charge(needed);
    #[cfg(debug_assertions)]
    {
        budget.layout_work.child_questions += delta as u32;
    }
    Some(finish_lanes_fragment(
        p,
        list,
        lanes,
        new_items,
        checkpoints,
        overflow_contained,
        overflow_accum,
        baselines,
        proved,
        true,
        my_serial,
        ctx,
        cold,
    ))
}

/// Fast Path B: Checkpointed smooth box resize (`N == prev_len`).
/// Jumps in O(1) to checkpoint `first_dirty / 32`, re-lays out ONLY dirty items (and any
/// item whose track span width changed on unequal tracks), re-packs clean items in pure
/// integer arithmetic with zero child relayout, and early-stops on exact lane convergence.
fn try_patch_grid_lanes(
    p: &LanesParams<'_>,
    pf: FragmentId,
    rec: &LanesRecord,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<FragmentId> {
    let kids = p.info.children;
    let n = kids.len();
    if n == 0
        || n != rec.items.len()
        || !rec.overflow_contained
        || p.geom.basis[1].is_some()
        || rec.checkpoints.is_empty()
    {
        return None;
    }
    let rec_obs = cold.recording_obs();
    let my_serial = if rec_obs {
        cold.prev_serial(p.node)?
    } else {
        0
    };
    let mut list = ctx.arena.with(pf, |f| f.children.clone());
    if list.len() != n {
        return None;
    }
    let (has_bookmark, first_dirty, end_dirty) =
        if let Some((f, e)) = cold.bookmark_dirty(p.node, pf) {
            (true, f, e)
        } else {
            // Non-TX fallback: scan epochs to locate exact dirty range.
            let tree = ctx.tree;
            let mut lo = usize::MAX;
            let mut hi = 0usize;
            for i in 0..n {
                let ch = kids[i];
                let pc = list.get(i)?;
                let clean = !cold.has_patched(ch)
                    && ctx.arena.with(pc.fragment, |cf| {
                        cf.node == ch && cf.key.1 == tree.epoch(ch)
                    });
                if !clean {
                    if lo == usize::MAX {
                        lo = i;
                    }
                    hi = i + 1;
                }
            }
            (false, lo, hi)
        };
    // Pure overlay-only turn (no item changed outer geometry): splice overlays in O(|overlays|).
    if first_dirty >= n {
        if !splice_overlays(p.node, pf, kids, n, n, n, &mut list, ctx, cold) {
            return None;
        }
        let baselines = ctx.arena.with(pf, |f| f.baselines);
        let proved = ctx.arena.with(pf, |f| f.proof != HeightProof::Unproved);
        budget.charge(2);
        return Some(finish_lanes_fragment(
            p,
            list,
            LaneState::tail(rec),
            rec.items.clone(),
            rec.checkpoints.clone(),
            true,
            LayoutRect::default(),
            baselines,
            proved,
            true,
            my_serial,
            ctx,
            cold,
        ));
    }

    let first_dirty = first_dirty.min(n);
    let end_dirty = end_dirty.min(n);
    let dirty_count = end_dirty.saturating_sub(first_dirty);
    let min_budget = (dirty_count as u32).saturating_mul(3).saturating_add(4);
    if budget.remaining < min_budget {
        cold.mark_transient_decline();
        return None;
    }

    if !splice_overlays(
        p.node,
        pf,
        kids,
        n,
        first_dirty,
        end_dirty,
        &mut list,
        ctx,
        cold,
    ) {
        return None;
    }

    // O(1) jump to the checkpoint immediately preceding `first_dirty`.
    let cp_idx = (first_dirty / LANE_CHECKPOINT_STRIDE).min(rec.checkpoints.len() - 1);
    let cp = &rec.checkpoints[cp_idx];
    let mut lanes = LaneState::new(&cp.running_pos, cp.has_item, cp.cursor);
    for j in cp.item_idx..first_dirty {
        let old = rec.items.get(j)?;
        let at = LanePlace {
            lane: old.start_lane as usize,
            span: old.span as usize,
            explicit: is_explicit_placement(ctx.tree.style(kids[j]), 0),
            stack_pos: i64::from(old.stack_start),
        };
        lanes.place(&at, i64::from(old.outer_stack));
    }

    let mut new_items = rec.items.clone();
    let mut checkpoints: Option<Vec<Rc<LaneCheckpoint>>> = None;
    let mut proved = ctx.arena.with(pf, |f| f.proof != HeightProof::Unproved);
    let mut first_bl = ctx.arena.with(pf, |f| f.baselines.first);
    let mut resolved_count = 0u32;
    let mut converged = false;

    for i in first_dirty..n {
        if i % LANE_CHECKPOINT_STRIDE == 0 {
            let slot = i / LANE_CHECKPOINT_STRIDE;
            if i >= end_dirty {
                if rec.checkpoints.get(slot).is_some_and(|cp| lanes.is_at(cp)) {
                    lanes = LaneState::tail(rec);
                    converged = true;
                    break;
                }
            }
            let updated = lanes.checkpoint(i);
            let cps = checkpoints.get_or_insert_with(|| rec.checkpoints.clone());
            if slot < cps.len() {
                cps[slot] = updated;
            } else {
                cps.push(updated);
            }
        }

        let ch = kids[i];
        let cs = ctx.tree.style(ch);
        let at = lanes.pick(p, cs);
        let old_rec = rec.items.get(i)?;
        let old_placed = *list.get(i)?;
        let in_dirty = if has_bookmark {
            i < end_dirty
        } else {
            i < end_dirty
                && (cold.has_patched(ch)
                    || ctx.arena.with(old_placed.fragment, |cf| {
                        cf.node != ch || cf.key.1 != ctx.tree.epoch(ch)
                    }))
        };
        let old_lane = old_rec.start_lane as usize;
        let old_span = old_rec.span as usize;
        let same_width = at.span == old_span
            && (p.equal_tracks
                || span_extent(&p.track_starts, &p.track_sizes, at.lane, at.span)
                    == span_extent(&p.track_starts, &p.track_sizes, old_lane, old_span));

        if !in_dirty && same_width {
            // Pure integer waterfall re-pack — zero child relayout even across lane flips!
            let dx = p.track_starts[at.lane] - p.track_starts[old_lane];
            let dy = at.stack_pos - i64::from(old_rec.stack_start);
            if dx != 0 || dy != 0 {
                let new_off = LayoutPoint {
                    x: unit(i64::from(old_placed.offset.x.raw()) + dx),
                    y: unit(i64::from(old_placed.offset.y.raw()) + dy),
                };
                list.replace(
                    ctx.arena,
                    i,
                    PlacedChild {
                        offset: new_off,
                        fragment: old_placed.fragment,
                    },
                );
                if i == 0 {
                    first_bl = first_bl.map(|b| unit(i64::from(b.raw()) + dy));
                }
            }
            let outer_stack = i64::from(old_rec.outer_stack);
            lanes.place(&at, outer_stack);
            let updated_rec = at.record(outer_stack);
            if updated_rec != old_rec {
                new_items.set(i, updated_rec);
            }
        } else {
            if budget.remaining < 4 {
                cold.mark_transient_decline();
                return None;
            }
            let solved =
                solve_lanes_child(p, ch, &at, Some(old_placed.fragment), ctx, cold, budget)?;
            if !solved.contained {
                ctx.arena.release(solved.id);
                return None;
            }
            lanes.place(&at, solved.outer_stack);
            if i == 0 {
                first_bl = Some(solved.baseline(false));
            }
            proved &= solved.child.proof != HeightProof::Unproved;
            record_child_obs(p, my_serial, ch, &solved, ctx, cold);
            list.replace(
                ctx.arena,
                i,
                PlacedChild {
                    offset: solved.offset,
                    fragment: solved.id,
                },
            );
            ctx.arena.release(solved.id);
            new_items.set(i, at.record(solved.outer_stack));
            resolved_count = resolved_count.saturating_add(1);
        }
    }

    let last_bl = if converged {
        ctx.arena.with(pf, |f| f.baselines.last)
    } else {
        let last_pc = list.get(n - 1)?;
        ctx.arena.with(last_pc.fragment, |f| {
            Some(
                last_pc.offset.y
                    + f.baselines
                        .last
                        .or(f.baselines.first)
                        .unwrap_or(f.size.height),
            )
        })
    };
    let baselines = Baselines {
        first: first_bl,
        last: last_bl,
    };

    let charge = resolved_count.saturating_mul(3).saturating_add(2);
    budget.charge(charge);
    #[cfg(debug_assertions)]
    {
        budget.layout_work.child_questions += resolved_count;
    }
    Some(finish_lanes_fragment(
        p,
        list,
        lanes,
        new_items,
        checkpoints.unwrap_or_else(|| rec.checkpoints.clone()),
        true,
        LayoutRect::default(),
        baselines,
        proved,
        true,
        my_serial,
        ctx,
        cold,
    ))
}

/// Fast Path C: Synchronous cold inline Grid Lanes pass (column or row lanes with definite
/// tracks), populating `LanesRecord` + sparse checkpoints + `Bookmark` for future O(1) turns.
fn solve_cold_grid_lanes(
    p: &LanesParams<'_>,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<FragmentId> {
    let kids = p.info.children;
    let n = kids.len();
    let needed = (n as u32).saturating_mul(3).saturating_add(4);
    if budget.remaining < needed {
        cold.mark_transient_decline();
        return None;
    }
    let my_serial = cold.alloc_serial();

    let mut lanes = LaneState {
        ends: SmallBuf::from_elem(0, p.track_starts.len()),
        has_item: 0,
        cursor: 0,
    };
    let mut list = ChildList::with_hint(n);
    let mut record_items = if p.grid_axis == 0 {
        LaneItemList::with_capacity(n)
    } else {
        LaneItemList::default()
    };
    let mut checkpoints = if p.grid_axis == 0 {
        Vec::with_capacity(n.div_ceil(LANE_CHECKPOINT_STRIDE))
    } else {
        Vec::new()
    };
    let mut overflow_contained = p.grid_axis == 0 && p.geom.basis[1].is_none();
    let mut overflow_accum = LayoutRect::default();
    let mut baselines = Baselines::default();
    let mut proved = true;

    for (i, &ch) in kids.iter().enumerate() {
        if p.grid_axis == 0 && i % LANE_CHECKPOINT_STRIDE == 0 {
            checkpoints.push(lanes.checkpoint(i));
        }
        let cs = ctx.tree.style(ch);
        let at = lanes.pick(p, cs);
        let child_prev = cold
            .prev
            .and_then(|pf| ctx.arena.prev_child_at(pf, i, ch))
            .map(|(id, _)| id);
        let solved = solve_lanes_child(p, ch, &at, child_prev, ctx, cold, budget)?;
        lanes.place(&at, solved.outer_stack);
        if baselines.first.is_none() {
            baselines.first = Some(solved.baseline(false));
        }
        baselines.last = Some(solved.baseline(true));
        proved &= solved.child.proof != HeightProof::Unproved;
        if overflow_contained && !solved.contained {
            overflow_contained = false;
        }
        overflow_accum = union(overflow_accum, solved.child.overflow, solved.offset);
        record_child_obs(p, my_serial, ch, &solved, ctx, cold);
        list.push_retained(
            ctx.arena,
            PlacedChild {
                offset: solved.offset,
                fragment: solved.id,
            },
        );
        if p.grid_axis == 0 {
            record_items.push(at.record(solved.outer_stack));
        }
    }

    budget.charge(needed);
    #[cfg(debug_assertions)]
    {
        budget.layout_work.child_questions += n as u32;
    }
    Some(finish_lanes_fragment(
        p,
        list,
        lanes,
        record_items,
        checkpoints,
        overflow_contained,
        overflow_accum,
        baselines,
        proved,
        p.grid_axis == 0,
        my_serial,
        ctx,
        cold,
    ))
}

/// The cold path of a grid-lanes container. The caller has admitted its question.
#[inline(never)]
pub(crate) fn try_answer_cold_grid_lanes(
    kind: &QuestionKind,
    sp: &ConstraintSpace,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<Result<FrameAnswer, LayoutRefusal>> {
    let tree = ctx.tree;
    let node = ctx.node;
    let info = tree.node_info(node);
    let s = info.style;
    if !s.display.is_grid_lanes()
        || s.writing != Writing::default()
        || s.aspect_ratio.is_some()
        || !non_scrolling_overflow(s)
        || s.block.is_some()
        || info.has_text
        || info.has_leaf
        || tree.text_style(node).properties.is_some()
        || info.children.len() > MAX_FAST_ITEMS
    {
        return None;
    }
    let calc = tree.calc_table();
    let geom = BoxGeometry::new(s, kind, calc).ok()?;
    let grid_axis = grid_axis_for(s);
    let stack_axis = 1 - grid_axis;
    let mut repeat = RepeatPlan::default();
    if s.grid_container.auto_repeat[grid_axis].is_some() {
        let mut done = false;
        for _ in 0..8 {
            if repeat.step(s, grid_axis, &geom, calc).ok()? {
                done = true;
                break;
            }
        }
        if !done {
            return None;
        }
    }
    let (track_starts, track_sizes, grid_gap, grid_inner) =
        try_resolve_definite_tracks(s, &geom, grid_axis, &repeat, calc)?;
    if track_starts.is_empty() || track_starts.len() > MAX_FAST_LANES {
        return None;
    }
    let stack_gap = resolve_length(s.gap[stack_axis], geom.basis[stack_axis], calc)
        .ok()?
        .unwrap_or(ZERO)
        .max(ZERO);
    let (tolerance, tolerance_infinite) =
        resolve_tolerance(s, tree.text_style(node), geom.basis[stack_axis], calc).ok()?;
    let equal_tracks = track_sizes.iter().all(|&w| w == track_sizes[0]);

    let params = LanesParams {
        node,
        info: &info,
        space: sp,
        geom,
        grid_axis,
        track_starts,
        track_sizes,
        equal_tracks,
        grid_inner,
        grid_gap,
        stack_gap,
        tolerance,
        tolerance_infinite,
        solvers: ItemSolvers::new(cold, s),
    };

    if grid_axis == 0 {
        if let Some(pf) = cold.prev {
            if let Some(rec) = ctx.arena.lanes_record(node) {
                if record_matches(&rec, pf, &params, ctx.arena) {
                    let prev_len = rec.items.len();
                    let cur_len = info.children.len();
                    if cur_len > prev_len {
                        let mark = cold.obs_mark();
                        if let Some(id) =
                            try_append_grid_lanes(&params, pf, &rec, ctx, cold, budget)
                        {
                            return Some(Ok(FrameAnswer::Layout(id)));
                        }
                        cold.truncate_obs(mark);
                    } else if cur_len == prev_len {
                        let mark = cold.obs_mark();
                        if let Some(id) = try_patch_grid_lanes(&params, pf, &rec, ctx, cold, budget)
                        {
                            return Some(Ok(FrameAnswer::Layout(id)));
                        }
                        cold.truncate_obs(mark);
                    }
                }
            }
        }
    }

    let id = solve_cold_grid_lanes(&params, ctx, cold, budget)?;
    Some(Ok(FrameAnswer::Layout(id)))
}
