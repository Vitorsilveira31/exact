//! Synchronous cold inline fast path for horizontal sparse-row CSS Grids with
//! definite inline size and fixed/flexible columns (no auto-repeat, no
//! `fr` rows that share space, no baselines, no out-of-flow children).
mod patch;
mod patch_env;
mod placer;
pub(crate) mod support;
use crate::geometry::*;
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use crate::sizing::finalize_simple_tracks;
use crate::tracks::{unit, Breadth, SmallBuf, Track, ONE_FR};
use exact_layout::*;
use placer::{search_cells, Cell, Placer};
use support::{
    accumulate_simple_col, can_reuse_prebuilt, check_auto_min_col, col_span_area_x, fits_unwrapped,
    follows_content, grid_columns, grow_flexible_track, init_simple_cols,
    insert_or_reuse_childless, is_simple_space, knows_image_widths, least_height, least_row_height,
    least_width, max_content_sum, positioned_item_offset, record_grid_child_obs,
    room_for_only_column, simple_item_geometry, solve_childless_item, widths_read, ItemNat,
    PlacedGridItem, PrebuiltGuard,
};
use support::{by_order, has_equal_columns, is_square_tile, tiles_fill_rows, tiles_width};

const MAX_SIMPLE_COLS: usize = 32;
const MAX_SIMPLE_ITEMS: usize = 4096;

// Sparse placement advances in row order. Dense placement starts at the
// origin but can backfill earlier holes after placing the last baseline item.
fn record_baselines(
    lines: &mut Baselines,
    index: usize,
    [first, last]: [usize; 2],
    origin: i64,
    height: LayoutUnit,
    child: Baselines,
) {
    let line = |end| unit(origin + i64::from(child.for_alignment(end).unwrap_or(height).raw()));
    if index == first {
        lines.first = Some(line(false));
    }
    if index == last {
        lines.last = Some(line(true));
    }
}

impl BoxGeometry {
    fn simple_gaps(&self, style: &BoxStyle, calc: &CalcTable) -> Option<[LayoutUnit; 2]> {
        if self.basis[1].is_none() && style.gap[1].reads_basis(calc) {
            return None;
        }
        Some(
            resolve_lengths(style.gap, self.basis, calc)
                .ok()?
                .map(|gap| gap.unwrap_or_default().max(LayoutUnit::ZERO)),
        )
    }

    fn simple_row(&self, style: &BoxStyle, row: usize, calc: &CalcTable) -> Option<Track> {
        let limited = self.limits[1] != [LayoutUnit::ZERO, LayoutUnit::MAX];
        self.row_track(style, row, limited, calc)
    }

    /// The one flexible row of a grid with limits of its height, or with a height that is no basis
    /// for percentages, which is both limits at once. The row takes all that the content lacks of
    /// the lower limit, and loses what it has over the upper one (CSS Grid 2 §12.7.1), so no other
    /// stretches.
    fn row_that_fills(&self, style: &BoxStyle) -> Option<usize> {
        if self.basis[1].is_some() || self.limits[1] == [LayoutUnit::ZERO, LayoutUnit::MAX] {
            return None;
        }
        let row = style.grid.rows.iter().position(is_flexible)?;
        only_flexible_row(style, row).then_some(row)
    }

    /// `limited`: the rows may share a height, or a limit of it.
    fn row_track(
        &self,
        style: &BoxStyle,
        row: usize,
        limited: bool,
        calc: &CalcTable,
    ) -> Option<Track> {
        use Breadth::{Auto, Fixed, Flex, MaxContent, MinContent};
        let (mut track, cyclic) = Track::new(
            row as i64,
            (style.grid.rows.len(), style.grid.rows.get(row)),
            &style.grid_container.auto_tracks[1],
            self.basis[1],
            calc,
        )
        .ok()?;
        // Rows stretch and share space only in a grid with a height or a limit of it (CSS Grid 2
        // §12.7.1, §12.8). Elsewhere every row that is as high as its content is an `auto` row.
        if self.basis[1].is_none() && !limited {
            if matches!(track.min, MinContent | MaxContent) {
                track.min = Auto;
            }
            if match track.max {
                MinContent | MaxContent => true,
                Flex(factor) => i128::from(factor) >= ONE_FR && only_flexible_row(style, row),
                _ => false,
            } {
                track.max = Auto;
            }
        }
        // A fixed maximum can cap a content-based automatic minimum.
        match (track.min, track.max) {
            (Auto, Auto) | (Fixed(_), Fixed(_) | Auto) if !cyclic => Some(track),
            _ => None,
        }
    }

    /// A flexible row of a grid with a height. An edit of one item changes the others' share.
    #[cold]
    fn flexible_row(&self, style: &BoxStyle, row: usize, calc: &CalcTable) -> Option<Track> {
        self.basis[1]?;
        let explicit = (style.grid.rows.len(), style.grid.rows.get(row));
        let implicit = &style.grid_container.auto_tracks[1];
        let (track, _) = Track::new(row as i64, explicit, implicit, self.basis[1], calc).ok()?;
        (matches!(track.min, Breadth::Auto | Breadth::Fixed(_))
            && matches!(track.max, Breadth::Flex(_)))
        .then_some(track)
    }

    fn natural_height_suffices(&self, item: &BoxStyle, calc: &CalcTable) -> bool {
        // A row in a definite grid can shrink below the natural height when
        // the item's preferred height depends on the row.
        self.basis[1].is_none()
            || item.automatic_content_minimum(1)
            || matches!(resolve_length(item.size[1], None, calc), Ok(Some(_)))
    }
}

fn is_flexible(track: &GridTrackSize) -> bool {
    match track {
        GridTrackSize::MinMax(pair) => matches!(pair.1, GridTrackSize::Fr(_)),
        track => matches!(track, GridTrackSize::Fr(_)),
    }
}

/// Whether no other row of the grid is flexible. A size for implicit rows can give several.
fn only_flexible_row(style: &BoxStyle, row: usize) -> bool {
    let rows = &style.grid.rows;
    let sizes = rows.iter().chain(&style.grid_container.auto_tracks[1]);
    row < rows.len() && sizes.filter(|track| is_flexible(track)).count() == 1
}

/// Whether an item in flow has none of the features that need the general solver.
#[inline]
pub(crate) fn plain_item(info: &NodeInfo<'_>) -> bool {
    let style = info.style;
    matches!(style.position, Position::Static | Position::Relative)
        && style.writing == Writing::default()
        && style.block.is_none()
        && !info.has_text
        && info.deps.nan_lengths == 0
}

/// Whether the ratio of a leaf gives it a height from a width of its own, and nothing else.
fn ratio_gives_height(style: &BoxStyle) -> bool {
    !style.size[0].is_auto()
        && !style.uses_intrinsic_keyword(0)
        && !style.leaf_sizing.is_replaced()
        && [style.size[1], style.min_size[1], style.max_size[1]] == [LengthValue::Auto; 3]
}

/// The initial layout and a patch must agree on which items can be
/// solved without measuring intrinsic keywords or reviewing columns.
pub(crate) struct ItemSolvers {
    block: bool,
    flex: bool,
    leaf: bool,
    /// Whether a column can take its size from an item. An item with a ratio then reads its row.
    sizes_columns: bool,
    /// Whether the caller declines a row that is higher than the column of a square tile in it.
    admits_tiles: bool,
    default_align: [(AlignSelf, bool); 2],
}

impl ItemSolvers {
    pub(crate) fn new(cold: &mut ColdContext<'_>, parent: &BoxStyle, sizes_columns: bool) -> Self {
        Self {
            block: cold.has_builtin(Solver::Block),
            flex: cold.has_builtin(Solver::Flex),
            leaf: cold.has_builtin_leaf(),
            sizes_columns,
            admits_tiles: false,
            default_align: default_item_alignment(parent),
        }
    }

    /// Whether the item has a cold solver: `(has_kids, is_leaf)` when it does.
    #[inline]
    pub(crate) fn supports(
        &self,
        tree: &dyn LayoutTree,
        node: NodeKey,
        info: &NodeInfo<'_>,
    ) -> Option<(bool, bool)> {
        let style = info.style;
        let has_kids = !info.children.is_empty();
        let is_leaf = !has_kids && info.has_leaf;
        let solver = match style.display {
            Display::Block => self.block,
            Display::Flex => self.flex,
            Display::Grid | Display::GridLanes => true,
            _ => return None,
        };
        let supported = if has_kids {
            solver && !info.has_leaf
        } else if is_leaf {
            self.leaf
                && (!style.uses_ratio() || ratio_gives_height(style))
                && tree.text_style(node).properties.is_none()
                && tree.leaf_source(node).flatten().is_some_and(|src| {
                    is_simple_leaf(style, src.as_ref())
                        || is_image_of_given_width(style, src.as_ref())
                })
        } else {
            solver
                && (!style.uses_ratio() || matches!(style.display, Display::Block | Display::Flex))
                && !childless_needs_tracks(style)
        };
        let scrolls = || has_kids && !style.has_gutter();
        (supported && (non_scrolling_overflow(style) || scrolls())).then_some((has_kids, is_leaf))
    }

    /// What [`Self::supports`] says of an item, and its alignment in each axis.
    fn eligible(
        &self,
        (tree, arena): (&dyn LayoutTree, &FragmentArena),
        parent: &BoxStyle,
        calc: &CalcTable,
        node: NodeKey,
        info: &NodeInfo<'_>,
    ) -> Option<((bool, bool), [(AlignSelf, bool); 2])> {
        let style = info.style;
        if !plain_item(info)
            || style.grid_container.projected_subgrid
            || style.uses_intrinsic_keyword(0)
            || style.has_intrinsic_bounds(1)
            || (self.sizes_columns || style.size[0].is_auto())
                && row_dependent_ratio(style, calc).ok()?.is_some()
                && !(self.admits_tiles && is_square_tile(style))
            || info.hints.intrinsic_depends_on_block != 0
                && stretches_a_ratio(tree, arena, node, false)
        {
            return None;
        }
        let solved = self.supports(tree, node, info)?;
        let auto = GridAlignment::default();
        let mut alignments = if style.grid_item.justify_self == auto
            && style.grid_item.align_self == auto
            && style.align_self == AlignSelf::Auto
        {
            self.default_align
        } else {
            [
                item_alignment(parent, style, 0),
                item_alignment(parent, style, 1),
            ]
        };
        for (align, _) in alignments {
            if matches!(align, AlignSelf::Baseline | AlignSelf::LastBaseline) {
                return None;
            }
        }
        if style.leaf_sizing.is_replaced() && style.size[1].is_auto() {
            match alignments[1].0 {
                // The height of the row gives the image a width.
                AlignSelf::Stretch => return None,
                // Unlike other boxes, it keeps its height in a higher row (CSS Grid 2 §6.2).
                AlignSelf::Normal => alignments[1].0 = AlignSelf::Start,
                _ => {}
            }
        }
        Some((solved, alignments))
    }
}

#[inline(never)]
fn try_answer_cold_grid_intrinsic(
    input: &IntrinsicInput,
    ctx: &StepContext<'_>,
    s: &BoxStyle,
    kids: &[NodeKey],
    geom: &BoxGeometry,
    calc: &CalcTable,
    enough: LayoutUnit,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<Result<FrameAnswer, LayoutRefusal>> {
    if cold.recording_obs()
        || input.writing != Writing::default()
        || input.orthogonal_flow
        || geom.basis[0].is_some()
        || s.gap[0].reads_basis(calc)
    {
        return None;
    }
    let col_gap = resolve_length(s.gap[0], None, calc)
        .ok()?
        .unwrap_or_default()
        .max(LayoutUnit::ZERO);
    let columns = grid_columns(s);
    let ncols = columns.len();
    let mut col_tracks = SmallBuf::<Track, 4>::from_elem(Track::collapsed(), ncols);
    let cols: &mut [Track] = &mut col_tracks;
    let (_, any_auto_col) = init_simple_cols(columns, None, calc, cols)?;
    // The boxes around such a grid can each ask for its widths, as for those of a flex container.
    // So it keeps its answer, whatever width around it is given if nothing in it reads that. A
    // question that leaves out the grid's own width or its limits has another answer.
    let reads_width = ctx.tree.deps(ctx.node).reads_basis(0, false);
    let keeps = any_auto_col
        && cols.iter().any(follows_content)
        && *input
            == IntrinsicInput {
                epoch: input.epoch,
                env: input.env,
                percent_basis: [input.percent_basis[0].filter(|_| !reads_width), None],
                max_content_only: input.max_content_only,
                ignore_preferred_inline_size: input.ignore_preferred_inline_size
                    && s.size[0].is_auto(),
                ..IntrinsicInput::new(HeightKnown::First)
            };
    if keeps {
        let kept = cold.intrinsic_memos.get(&ctx.node);
        // Without the exact minimum, it holds one that is not less.
        if let Some((_, sizes)) = kept.filter(|m| !m.0 || m.1.min_content <= enough) {
            budget.charge(1);
            return Some(Ok(FrameAnswer::Intrinsic(sizes)));
        }
    }
    // Where every column starts at a length, no item sets the minimum.
    let measures_minimum = !cols.iter().all(|col| matches!(col.min, Breadth::Fixed(_)));
    let [lo, hi] = geom.limits[0];
    let gaps = i64::from(col_gap.raw()) * ncols.saturating_sub(1) as i64;
    let room = enough - geom.edges[0];
    let first = if enough == LayoutUnit::MIN || enough == LayoutUnit::MAX {
        enough
    } else {
        // Content that is wider than the greatest width does not widen the box.
        room_for_only_column(cols, col_gap, room)
            .filter(|_| hi > room)
            .unwrap_or(LayoutUnit::MAX)
    };
    let ask_again = first == LayoutUnit::MAX && any_auto_col;
    let widths = |cols: &[Track]| {
        let (mut min_sum, mut max_sum) = (LayoutSum::ZERO, LayoutSum::ZERO);
        let mut flexible = false;
        for t in cols {
            min_sum = min_sum.add_unit(t.base);
            max_sum = max_sum.add_unit(t.limit());
            flexible |= matches!(t.max, Breadth::Flex(_));
        }
        if flexible {
            max_sum = max_content_sum(cols)?;
        }
        if input.max_content_only && measures_minimum {
            // A lower bound: the minimums were not measured.
            min_sum = LayoutSum::from_raw(-gaps);
        }
        let min_content = unit(min_sum.raw() + gaps).min(hi).max(lo) + geom.edges[0];
        let max_content = unit(max_sum.raw() + gaps).min(hi).max(lo) + geom.edges[0];
        // A minimum that is not exact may not raise the maximum.
        debug_assert!(min_content <= max_content);
        let raw = MinMaxSizes {
            min_content,
            max_content,
        };
        geom.intrinsic_widths(s, input, raw, calc).ok()
    };
    let mut placer = Placer::new(s, ncols, kids.len(), any_auto_col);
    let (mut item_len, mut order) = (0usize, i32::MIN);
    for &ch in kids {
        let cinfo = ctx.tree.node_info(ch);
        let cs = cinfo.style;
        if cs.display == Display::None {
            continue;
        }
        // A table is at least as wide as its cells, whatever its own width.
        if !plain_item(&cinfo)
            || cs.display == Display::Table
            || cs.grid_container.projected_subgrid
            || cs.uses_intrinsic_keyword(0)
            || cs.leaf_sizing.is_replaced()
                && !cs.has_given_sizes()
                && !knows_image_widths(ctx.tree, ch, s, cs)
            || matches!(
                item_alignment(s, cs, 0).0,
                AlignSelf::Baseline | AlignSelf::LastBaseline
            )
        {
            return None;
        }
        if cs.order < order {
            let kids = &by_order(ctx.tree, kids);
            return try_answer_cold_grid_intrinsic(
                input, ctx, s, kids, geom, calc, enough, cold, budget,
            );
        }
        order = cs.order;
        if row_dependent_ratio(cs, calc).ok()?.is_some() {
            let widest = tiles_width(ctx, s, kids, input, cols.first()?, cold)?;
            for col in cols.iter_mut() {
                col.limit = Some(widest.max(col.base));
            }
            item_len = kids.len();
            break;
        }
        let Cell::At(_, col_start, col_end) = placer.next(&cs.grid_item)? else {
            return None;
        };
        if any_auto_col {
            accumulate_simple_col(
                ctx,
                ch,
                cs,
                input.env,
                first,
                true,
                cold,
                budget,
                &mut cols[col_start..col_end],
            )?;
        }
        item_len += 1;
        if ask_again && col_end == ncols && widths(cols)?.min_content > enough {
            break;
        }
    }
    if item_len == 0 {
        return None;
    }
    let out = widths(cols)?;
    budget.charge((item_len as u32).saturating_mul(3).saturating_add(3));
    if ask_again && out.min_content > enough {
        let exact = LayoutUnit::MIN;
        return try_answer_cold_grid_intrinsic(
            input, ctx, s, kids, geom, calc, exact, cold, budget,
        );
    }
    if keeps {
        let max_only = measures_minimum && out.min_content <= enough;
        let sizes = if max_only && input.max_content_only {
            MinMaxSizes::fixed(out.max_content)
        } else {
            out
        };
        cold.intrinsic_memos.insert(ctx.node, max_only, sizes);
    }
    Some(Ok(FrameAnswer::Intrinsic(out)))
}

#[inline(never)]
pub(crate) fn try_answer_cold_grid(
    kind: &QuestionKind,
    ctx: &StepContext<'_>,
    cold: &mut ColdContext<'_>,
    budget: &mut Budget,
) -> Option<Result<FrameAnswer, LayoutRefusal>> {
    if ctx.provisional.is_some()
        || !cold.has_builtin(Solver::Grid)
        || cold.is_declined(ctx.node, || gives_height(kind))
    {
        return None;
    }
    let sp = match kind {
        QuestionKind::Layout(sp) | QuestionKind::Measure(sp) => {
            if !is_simple_space(sp) {
                return None;
            }
            Some(sp)
        }
        QuestionKind::Intrinsic(_) => None,
    };
    let tree = ctx.tree;
    let node = ctx.node;
    let info = tree.node_info(node);
    let s = info.style;
    if let Some(sp) = sp.filter(|_| s.display.is_grid_lanes()) {
        return crate::lanes::incremental::try_answer_cold_grid_lanes(kind, sp, ctx, cold, budget);
    }
    if s.display != Display::Grid
        || s.writing != Writing::default()
        || s.uses_ratio()
        || !non_scrolling_overflow(s)
        || s.block.is_some()
        || s.has_intrinsic_bounds(0)
        || s.size[0].is_intrinsic_keyword() && !s.fits_content()
        || intrinsic_row_bounds(s, kind) != [false; 2]
        || info.has_text
        || info.has_leaf
        || tree.text_style(node).properties.is_some()
        || s.grid_container.projected_subgrid
        || s.grid_container.auto_repeat[0].is_some()
        || s.grid_container.auto_repeat[1].is_some()
        || s.grid_container.auto_flow.axis != GridFlowAxis::Row
        || s.grid.columns.len() > MAX_SIMPLE_COLS
        // The general solver's records of the items let later edits stop at more of them.
        || s.grid.columns.is_empty() && cold.edits()
    {
        cold.note_misfit(node);
        return None;
    }
    let kids = info.children;
    if kids.is_empty() || kids.len() > MAX_SIMPLE_ITEMS {
        return None;
    }
    if sp.is_some() && cold.prev.is_some() && kids.len() >= 4 {
        let obs_mark = cold.obs_mark();
        if let Some(id) = patch::try_patch_prev_grid(kind, ctx, cold, budget) {
            return Some(Ok(FrameAnswer::Layout(id)));
        }
        cold.truncate_obs(obs_mark);
    }
    let needed = (kids.len() as u32).saturating_mul(3).saturating_add(4);
    if budget.remaining < needed {
        cold.mark_transient_decline();
        return None;
    }

    let calc = tree.calc_table();
    let geom = BoxGeometry::new(s, kind, calc).ok()?;
    let Some(sp) = sp else {
        let QuestionKind::Intrinsic(input) = kind else {
            unreachable!()
        };
        let enough = cold.take_enough(input);
        return try_answer_cold_grid_intrinsic(
            input, ctx, s, kids, &geom, calc, enough, cold, budget,
        );
    };
    let basis_x = geom.basis[0]?;
    let implicit;
    let mut columns = grid_columns(s);
    let mut ncols = columns.len();

    // 1. Initialize and verify explicit column tracks.
    let mut col_tracks = SmallBuf::<Track, 8>::from_elem(Track::collapsed(), ncols);
    let mut cols: &mut [Track] = &mut col_tracks;
    let Some((any_auto_min_col, any_auto_col)) =
        init_simple_cols(columns, Some(basis_x), calc, cols)
    else {
        cold.note_misfit(node);
        return None;
    };
    let [col_gap, row_gap] = geom.simple_gaps(s, calc)?;
    let mut solvers = ItemSolvers::new(cold, s, any_auto_min_col || any_auto_col);
    solvers.admits_tiles = any_auto_min_col && has_equal_columns(s);

    // 2. Scan and place items in sparse row order (validating eligibility in one pass).
    let mut items_buf = SmallBuf::<PlacedGridItem, 4>::with_capacity(kids.len());
    let (mut has_containers, mut ordered, mut searches) = (false, false, false);
    let mut placer = Placer::new(s, ncols, kids.len(), any_auto_col);
    let mut max_row = 0usize;
    for &ch in kids {
        let cinfo = tree.node_info(ch);
        let cs = cinfo.style;
        if cs.display == Display::None {
            continue;
        }
        let placed = solvers
            .eligible((tree, ctx.arena), s, calc, ch, &cinfo)
            .and_then(|kind| Some((kind, placer.next(&cs.grid_item)?)));
        let Some((((has_kids, is_leaf), align), cell)) = placed else {
            cold.note_misfit(node);
            return None;
        };
        let (row, col_start, col_end) = match cell {
            Cell::At(row, start, end) => (row, start, end),
            Cell::Searched => {
                searches = true;
                (0, 0, 0)
            }
        };
        max_row = max_row.max(row + usize::from(placer.more_rows));
        has_containers |= has_kids;
        ordered |= cs.order != 0;
        // An item with a percentage height in it is laid out again at the height of its automatic
        // row, and one record does not hold both layouts. The general solver's records do, which
        // a resize does without.
        if has_kids
            && s.grid.rows.is_empty()
            && cold.recording_obs()
            && !cold.resizes()
            && !row_basis_independent(cinfo.deps)
        {
            return None;
        }
        items_buf.push(PlacedGridItem {
            node: ch,
            row: row as u16,
            more_rows: placer.more_rows,
            col_start: col_start as u8,
            col_end: col_end as u8,
            align,
            has_kids,
            is_leaf,
            ..PlacedGridItem::default()
        });
    }
    let item_len = items_buf.len();
    if item_len == 0 {
        return None;
    }
    let items: &mut [PlacedGridItem] = &mut items_buf;
    if ordered {
        // Items are placed and laid out in `order` (CSS Grid 2 §6.3).
        items.sort_by_cached_key(|it| tree.style(it.node).order);
        placer = Placer::new(s, ncols, kids.len(), any_auto_col);
        max_row = 0;
        searches = false;
        for it in items.iter_mut() {
            let Cell::At(row, start, end) = placer.next(&tree.style(it.node).grid_item)? else {
                searches = true;
                break;
            };
            max_row = max_row.max(row + usize::from(placer.more_rows));
            (it.row, it.more_rows) = (row as u16, placer.more_rows);
            (it.col_start, it.col_end) = (start as u8, end as u8);
        }
    }
    if searches {
        let Some([count, last]) = search_cells(tree, node, ncols, items) else {
            cold.note_misfit(node);
            return None;
        };
        max_row = last;
        if count != ncols {
            // Columns without a template are alike.
            ncols = count;
            implicit = alloc::vec![columns[0].clone(); ncols];
            columns = &implicit;
            col_tracks = SmallBuf::from_elem(Track::collapsed(), ncols);
            cols = &mut col_tracks;
            init_simple_cols(columns, Some(basis_x), calc, cols)?;
        }
    }
    let tall = placer.spans_rows;
    // The first and the last in row order (CSS Grid 2 §10.6).
    let baseline_items = if searches || placer.names_rows() {
        let cell = |&at: &usize| (items[at].row, items[at].col_start);
        [
            (0..item_len).min_by_key(cell)?,
            (0..item_len).max_by_key(|&at| (items[at].last_row(), items[at].col_start))?,
        ]
    } else {
        [0, item_len - 1]
    };

    // Asked only now that no item is declined: the general solver would ask them again.
    let mut ask = |cols: &mut [Track], items: &mut [PlacedGridItem], enough| {
        for it in items {
            let cols = &mut cols[usize::from(it.col_start)..usize::from(it.col_end)];
            let cs = tree.style(it.node);
            let Some(read) =
                accumulate_simple_col(ctx, it.node, cs, sp.env, enough, false, cold, budget, cols)
            else {
                cold.note_misfit(node);
                return None;
            };
            it.widths = read.map(|sizes| (sizes, enough));
        }
        Some(())
    };
    let spans = |it: &PlacedGridItem| it.col_end - it.col_start > 1;
    let wide = any_auto_min_col && ncols > 1 && items.iter().any(spans);
    let (mut fits, mut held) = (true, LayoutUnit::ZERO);
    if any_auto_col {
        if let Some(room) = room_for_only_column(cols, col_gap, basis_x) {
            ask(cols, items, room)?;
        } else if wide {
            // What an item over several columns adds to a flexible one follows from the exact
            // minimums of the others.
            ask(cols, items, LayoutUnit::MIN)?;
        } else {
            // The rows after one that does not fit are asked only once.
            for row in items.chunk_by_mut(|a, b| a.row == b.row) {
                ask(cols, row, LayoutUnit::MAX)?;
                (fits, held) = fits_unwrapped(cols, col_gap, basis_x);
                if !fits {
                    break;
                }
            }
        }
    }
    if wide {
        for it in items.iter().filter(|it| spans(it)) {
            let spanned = &mut cols[usize::from(it.col_start)..usize::from(it.col_end)];
            grow_flexible_track(spanned, col_gap, least_width(tree.style(it.node), calc)?);
        }
    }
    let mut inner_x = finalize_simple_tracks(cols, col_gap, &geom, 0).0;
    let is_held = |t: &Track| matches!(t.max, Breadth::Flex(_)) && t.base <= held;
    if !fits || held > LayoutUnit::ZERO && cols.iter().any(is_held) {
        init_simple_cols(columns, Some(basis_x), calc, cols)?;
        ask(cols, items, LayoutUnit::MIN)?;
        inner_x = finalize_simple_tracks(cols, col_gap, &geom, 0).0;
    }

    if any_auto_min_col {
        for it in items.iter() {
            let (c0, c1) = (usize::from(it.col_start), usize::from(it.col_end));
            // What several flexible columns would share has not been added to them.
            let shares = |t: &&Track| t.min == Breadth::Auto && matches!(t.max, Breadth::Flex(_));
            let shared = || cols[c0..c1].iter().filter(shares).count() > 1;
            let asked = c1 - c0 == 1 && any_auto_col || c1 - c0 > 1 && !shared();
            if !asked {
                check_auto_min_col(ctx, it.node, c0, c1, cols, col_gap, sp.env, cold, budget, 0)?;
            }
        }
    }

    let is_tile = |it: &PlacedGridItem| is_square_tile(tree.style(it.node));
    if solvers.admits_tiles && cols.iter().any(|col| col.base != cols[0].base) {
        // A row of squares is as high as its widest column, and gives each column that width. A
        // square that holds one column leaves the others another share.
        if tiles_fill_rows(tree, items, ncols) {
            let widest = cols.iter().map(|col| col.base).max()?;
            init_simple_cols(columns, Some(basis_x), calc, cols)?;
            for col in cols.iter_mut() {
                col.base = widest;
            }
            inner_x = finalize_simple_tracks(cols, col_gap, &geom, 0).0;
        } else if items.iter().any(is_tile) {
            return None;
        }
    }

    // 3. Initialize and verify row tracks.
    let nrows = s.grid.rows.len().max(max_row + 1);
    let fills = geom.row_that_fills(s);
    let mut rows_buf = SmallBuf::<Track, 12>::from_elem(Track::collapsed(), nrows);
    let rows: &mut [Track] = &mut rows_buf;
    if s.grid.rows.is_empty() && s.grid_container.auto_tracks[1].is_empty() {
        rows.fill(Track::simple(Breadth::Auto, Breadth::Auto));
    } else if s.grid.rows.is_empty() && s.grid_container.auto_tracks[1].len() == 1 {
        let row = geom.simple_row(s, 0, calc);
        rows.fill(row.or_else(|| geom.flexible_row(s, 0, calc))?);
    } else {
        for (r, slot) in rows.iter_mut().enumerate() {
            let row = match fills {
                None => geom.simple_row(s, r, calc),
                Some(_) => geom.row_track(s, r, false, calc),
            };
            if let Some(row) = row {
                *slot = row;
            } else if let Some(row) = geom.flexible_row(s, r, calc) {
                *slot = row;
            } else {
                cold.note_misfit(node);
                return None;
            }
        }
    }

    // 4. Measure natural heights only where they can affect the row.
    let prev = cold.prev;
    let taken = cold.answers_taken;
    let mut ids_buf = SmallBuf::<Option<FragmentId>, 4>::from_elem(
        None,
        if has_containers { items.len() } else { 0 },
    );
    let mut guard = PrebuiltGuard {
        arena: ctx.arena,
        ids: &mut ids_buf,
    };
    // Without a height, the flexible row takes what the other rows lack of the content of an item
    // over them (CSS Grid 2 §12.7.1). `row_track` has made it an `auto` row.
    let grows = match geom.basis[1] {
        None if tall => s.grid.rows.iter().position(is_flexible),
        _ => None,
    };
    // Such an item is measured after those in one row.
    for at in 0..item_len << usize::from(grows.is_some()) {
        let after = at >= item_len;
        let idx = if after { at - item_len } else { at };
        let it = &mut items[idx];
        let (mut row, mut others) = (usize::from(it.row), [LayoutUnit::ZERO; 2]);
        if tall && it.more_rows > 0 {
            let over = row..=it.last_row();
            let Some(grows) = grows.filter(|row| over.contains(row)) else {
                let spanned = &rows[over];
                let flexible = |t: &Track| matches!(t.max, Breadth::Flex(_));
                let fixed = |t: &Track| ![t.min, t.max].contains(&Breadth::Auto);
                if !spanned.iter().any(flexible) && !spanned.iter().all(fixed) {
                    cold.note_misfit(node);
                    return None;
                }
                continue;
            };
            if !after {
                continue;
            }
            let gaps = i64::from(row_gap.raw()) * i64::from(it.more_rows);
            let taken = |height: fn(&Track) -> LayoutUnit| {
                let heights = over.clone().filter(|&row| row != grows);
                let heights = heights.map(|row| i64::from(height(&rows[row]).raw()));
                unit(heights.sum::<i64>() + gaps)
            };
            // Its own sizes add to the row while the others are at their minimums (§12.5).
            (row, others) = (grows, [taken(|row| row.base), taken(Track::limit)]);
        } else if after {
            continue;
        }
        let row_track = &mut rows[row];
        if row_track.min != Breadth::Auto && row_track.max != Breadth::Auto {
            continue;
        }
        let cinfo = tree.node_info(it.node);
        let cs = cinfo.style;
        let nat_suffices = row_track.min != Breadth::Auto || geom.natural_height_suffices(cs, calc);
        if !nat_suffices && !cs.size[1].is_auto() {
            return None;
        }
        let (c0, c1) = (usize::from(it.col_start), usize::from(it.col_end));
        let (area_x, col_w) = col_span_area_x(cols, geom.start[0], c0, c1);
        let empty = !it.has_kids && !it.is_leaf;
        if solvers.admits_tiles && nat_suffices && empty && is_square_tile(cs) {
            it.nat_size = [col_w; 2];
            it.nat_proof = HeightProof::Definite;
            it.nat = ItemNat::Childless {
                padding: LayoutSides::default(),
                baseline: None,
                fixed_x: None,
                fitted: false,
            };
            row_track.base = row_track.base.max(col_w);
            row_track.limit = row_track.limit.max(Some(col_w));
            continue;
        }
        if !nat_suffices && row_track.max != Breadth::Auto {
            row_track.base = row_track.base.max(least_height(cs, col_w, calc)?);
            continue;
        }
        let mut mgeo = simple_item_geometry(
            (&geom, s),
            (cs, it.is_leaf),
            it.align,
            [(area_x, col_w), (0, LayoutUnit::ZERO)],
            true,
            None,
            calc,
        )?;
        if it.has_kids {
            if mgeo.fit_inline {
                return None;
            }
            let probe_fixed_x = mgeo.space.fixed[0];
            let (cid, serial, reused) = cold.layout_child(
                ctx,
                (it.node, &cinfo),
                mgeo.space,
                prev.map(|id| (id, idx)),
                None,
                budget,
            )?;
            it.obs_serial = serial;
            it.obs_reused_prev = reused;
            let child = ctx.arena.read_child(cid, cs)?;
            guard.set(idx, cid);
            it.nat_size = [child.size.width, child.size.height];
            it.nat_proof = child.proof;
            it.nat = ItemNat::Container {
                overflow: child.overflow,
                baselines: child.baselines,
                probe_fixed_x,
            };
        } else {
            let fitted = mgeo.fit_inline;
            let (w, h, pad, bl, pr) =
                solve_childless_item(tree, it.node, cs, &mut mgeo, it.is_leaf, cold.leaf_memos)?;
            it.nat_size = [w, h];
            it.nat_proof = pr;
            it.nat = ItemNat::Childless {
                padding: pad,
                baseline: bl,
                fixed_x: mgeo.space.fixed[0],
                fitted,
            };
        }
        let mb = mgeo.margin[1][0].unwrap_or_default() + mgeo.margin[1][1].unwrap_or_default();
        let contrib_h = it.nat_size[1] + mb - others[1];
        if row_track.min == Breadth::Auto {
            // Items over several rows, one of them flexible, have an automatic minimum of 0 (§6.6).
            // What they add depends on the exact minimums of the other rows.
            let min_h = if after || grows.is_some() && !cs.automatic_content_minimum(1) {
                least_height(cs, col_w, calc)? - others[0]
            } else if nat_suffices {
                contrib_h
            } else {
                let edges_y = box_edges(cs, Some(col_w), calc).ok()?[1];
                let min_b = resolve_minimum(cs.min_size[1], None, calc)
                    .ok()?
                    .map_or(edges_y, |v| cs.specified_border_size(v, 1, edges_y));
                min_b + mb
            };
            row_track.base = row_track.base.max(min_h);
        }
        if row_track.max == Breadth::Auto && contrib_h > row_track.limit.unwrap_or(row_track.base) {
            row_track.limit = Some(contrib_h);
        }
    }

    if tall && geom.basis[1].is_some() {
        for it in items.iter().filter(|it| it.more_rows > 0) {
            let spanned = &mut rows[usize::from(it.row)..=it.last_row()];
            let (c0, c1) = (usize::from(it.col_start), usize::from(it.col_end));
            let width = col_span_area_x(cols, geom.start[0], c0, c1).1;
            let least = least_height(tree.style(it.node), width, calc)?;
            if !grow_flexible_track(spanned, row_gap, least) {
                return None;
            }
        }
    }

    if let Some(row) = fills {
        let gaps = i64::from(row_gap.raw()) * (nrows as i64 - 1);
        let content = gaps + rows.iter().map(|t| i64::from(t.limit().raw())).sum::<i64>();
        let [least, most] = geom.limits[1].map(|limit| i64::from(limit.raw()));
        let height = i64::from(rows[row].limit().raw()) + content.clamp(least, most) - content;
        if content > most {
            if rows[row].min == Breadth::Auto {
                rows[row].base = least_row_height(tree, items, row, (cols, geom.start[0]))?;
            }
            if height < i64::from(rows[row].base.raw()) {
                return None;
            }
        }
        (rows[row].base, rows[row].limit) = (unit(height), Some(unit(height)));
    }

    // 5. Finalize row heights and positions (matching `AxisSizing`).
    let (inner_y, fill) = finalize_simple_tracks(rows, row_gap, &geom, 1);
    if let (Some(first), Some(last)) = (rows.first(), rows.last()) {
        let content = last.start + i64::from(last.base.raw()) - first.start;
        // A higher row, or one sized again in less height, would give a tile another width.
        let wider = |it: &PlacedGridItem| {
            rows[usize::from(it.row)].base > cols[usize::from(it.col_start)].base && is_tile(it)
        };
        // The general solver sizes rows above a maximum height again for content that reads them.
        let overflows = content > i64::from(inner_y.raw());
        let reads_rows = info.hints.intrinsic_depends_on_block != 0
            && (geom.has_maximum_height()
                || overflows && (solvers.admits_tiles || geom.basis[1].is_none())
                || solvers.admits_tiles && items.iter().any(wider));
        if reads_rows || geom.shrinks_rows(inner_y, content, false) {
            return None;
        }
    }
    let total_size = LayoutSize {
        width: inner_x + geom.edges[0],
        height: inner_y + geom.edges[1],
    };

    // 6. Pass 4: Finalize (re-layout only stretched/dependent containers) and place children.
    let rec_obs = cold.recording_obs();
    let (my_serial, keeps_run) = cold.start_run(ctx, (node, &info), sp, &|| item_len);
    let mut placed = ChildList::with_hint(items.len());
    let mut overflow = border_box(total_size);
    let mut scroll_content = s.is_scroll_container().then(ScrollContent::default);
    let mut baselines = Baselines::default();
    let mut proved = true;
    let mut reads_height = None;

    for (idx, it) in items.iter_mut().enumerate() {
        let cinfo = tree.node_info(it.node);
        let cs = cinfo.style;
        let (c0, c1, row_i) = (
            usize::from(it.col_start),
            usize::from(it.col_end),
            usize::from(it.row),
        );
        let (area_x, col_w) = col_span_area_x(cols, geom.start[0], c0, c1);
        let row_y = rows[row_i].start + i64::from(geom.start[1].raw());
        let row_h = if tall {
            let last = &rows[it.last_row()];
            unit(last.start + i64::from(last.base.raw()) - rows[row_i].start)
        } else {
            rows[row_i].base
        };

        let area = [(area_x, col_w), (row_y, row_h)];
        let measured_x = match it.nat {
            ItemNat::Container { probe_fixed_x, .. } => Some(probe_fixed_x),
            ItemNat::Childless { fixed_x, .. } => Some(fixed_x),
            _ => None,
        };
        let mut fgeo = simple_item_geometry(
            (&geom, s),
            (cs, it.is_leaf),
            it.align,
            area,
            false,
            measured_x,
            calc,
        )?;
        let slot = prev.map(|pf| (pf, idx));
        // A width the measuring pass fitted is fixed here.
        let fitted = fgeo.fit_inline || matches!(it.nat, ItemNat::Childless { fitted: true, .. });
        let (cid, child_run, in_slot, child) = if it.has_kids {
            if fgeo.fit_inline {
                return None;
            }
            match it.nat {
                ItemNat::Container {
                    overflow,
                    baselines,
                    probe_fixed_x,
                } if can_reuse_prebuilt(
                    (tree, ctx.arena),
                    it.node,
                    &cinfo,
                    probe_fixed_x,
                    &fgeo.space,
                    (it.nat_size[1], it.nat_proof),
                ) =>
                {
                    let child = ChildSummary {
                        size: LayoutSize {
                            width: it.nat_size[0],
                            height: it.nat_size[1],
                        },
                        overflow,
                        baselines,
                        proof: it.nat_proof,
                        ..Default::default()
                    };
                    let id = guard.take(idx).unwrap();
                    #[cfg(debug_assertions)]
                    cold.assert_stands(tree, it.node, &fgeo.space, id);
                    // A grid that is laid out again asks for it again. One that reads no height from
                    // around it seldom is, and what its plain items cost then is less than to keep
                    // each now.
                    if fgeo.space.fixed[1].is_some()
                        && (!row_basis_independent(cinfo.deps)
                            || *reads_height
                                .get_or_insert_with(|| own_reads_block_basis(s, false, calc)))
                    {
                        cold.keep_layout(it.node, cs.display.child_solver(), id);
                    }
                    (id, it.obs_serial, it.obs_reused_prev, child)
                }
                _ => {
                    let (child, space) = ((it.node, &cinfo), fgeo.space);
                    let (id, run, in_slot) = match guard.ids[idx] {
                        Some(first) => {
                            cold.note_measured(first, it.obs_serial);
                            let first = (first, cold.answers_taken != taken);
                            cold.layout_child_again(ctx, child, space, slot, first, budget)?
                        }
                        None => cold.layout_child(ctx, child, space, slot, None, budget)?,
                    };
                    (id, run, in_slot, ctx.arena.read_child(id, cs)?)
                }
            }
        } else {
            let solved = match it.nat {
                ItemNat::Childless {
                    padding,
                    baseline,
                    fixed_x,
                    ..
                } if fgeo.space.fixed[1].is_none()
                    && cs.size[1].is_auto()
                    && (it.is_leaf || cs.aspect_ratio.is_none())
                    && row_basis_independent(cinfo.deps) =>
                {
                    fgeo.space.fixed[0] = fixed_x;
                    (
                        it.nat_size[0],
                        it.nat_size[1],
                        padding,
                        baseline,
                        it.nat_proof,
                    )
                }
                _ => {
                    solve_childless_item(tree, it.node, cs, &mut fgeo, it.is_leaf, cold.leaf_memos)?
                }
            };
            let node = (it.node, &cinfo);
            insert_or_reuse_childless(ctx.arena, cold, slot, node, &fgeo.space, solved)
        };

        let Some((offset, flow)) = positioned_item_offset(&fgeo, cs, child.size, calc) else {
            ctx.arena.release(cid);
            return None;
        };
        record_baselines(
            &mut baselines,
            idx,
            baseline_items,
            flow[1],
            child.size.height,
            child.baselines,
        );
        proved &= child.proof != HeightProof::Unproved;

        if let Some(scroll) = &mut scroll_content {
            scroll.include_reachable(
                child.overflow,
                offset,
                s.scrollport(total_size),
                [false, false],
            );
        } else {
            overflow = union(overflow, child.overflow, offset);
        }
        if rec_obs {
            let reads_content = !matches!(it.nat, ItemNat::Unmeasured);
            record_grid_child_obs(
                ctx,
                cold,
                (node, my_serial),
                it.node,
                cols,
                (c0, c1, reads_content),
                (cid, child_run),
                (fitted, keeps_run && in_slot),
                widths_read(it.widths, cs, col_w, calc),
            );
        }
        placed.push_retained(
            ctx.arena,
            PlacedChild {
                offset,
                fragment: cid,
            },
        );
    }

    if let Some(scroll) = &mut scroll_content {
        let first_c = cols[0].start;
        let last_c = &cols[ncols - 1];
        let c_span = [first_c, last_c.start + i64::from(last_c.base.raw())];
        let first_r = rows[0].start;
        let last_r = &rows[nrows - 1];
        let r_span = [first_r, last_r.start + i64::from(last_r.base.raw())];
        let logical = [unit(c_span[1] - c_span[0]), unit(r_span[1] - r_span[0])];
        scroll.include_flow(
            LayoutPoint {
                x: unit(i64::from(geom.start[0].raw()) + c_span[0]),
                y: unit(i64::from(geom.start[1].raw()) + r_span[0]),
            },
            LayoutSize {
                width: logical[0],
                height: logical[1],
            },
            LayoutSides::default(),
            geom.padding,
            [false, false],
        );
    }

    budget.charge((items.len() as u32).saturating_mul(3).saturating_add(3));
    #[cfg(debug_assertions)]
    {
        budget.layout_work.child_questions += items.len() as u32;
    }

    let scroll = scroll_content.and_then(|c| c.finish(s, total_size, [false, false]));
    let final_overflow = scroll
        .as_deref()
        .map_or(overflow, |sc| sc.border_overflow(total_size));
    let proof = geom.height_proof(inner_y, fill, proved);
    let frag = Fragment {
        node,
        size: total_size,
        children: placed,
        baselines,
        padding: geom.padding,
        border: s.border,
        overflow: final_overflow,
        scroll,
        proof,
        provisional: ctx.provisional,
        ..Default::default()
    };
    let id = ctx.arena.insert_box(ctx.key, sp, &info, frag);
    if rec_obs {
        cold.set_last_serial(my_serial);
    }
    Some(Ok(FrameAnswer::Layout(id)))
}
