//! Intrinsic inline contributions are separate resumable questions (§9.9).
use crate::fast_path::in_flow;
use crate::geometry::*;
use crate::item::{child_answer, intrinsic_input, Item};
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use exact_layout::*;

pub(crate) struct Intrinsic {
    input: IntrinsicInput,
    c: Container,
    children: BoxChildren,
    pending: Option<Item>,
    sums: [LayoutSum; 2],
    count: usize,
    measuring_columns: bool,
    has_baseline_item: bool,
    has_column_child: bool,
}

impl Intrinsic {
    pub fn new(
        node: NodeKey,
        input: IntrinsicInput,
        ctx: &StepContext<'_>,
        children: BoxChildren,
    ) -> Result<Self, UnitDiagnostic> {
        let space = input.content_space();
        Ok(Self {
            input,
            c: Container::new(ctx.tree.style(node), &space, ctx.tree.calc_table())?,
            children,
            pending: None,
            sums: [LayoutSum::ZERO; 2],
            count: 0,
            measuring_columns: false,
            has_baseline_item: false,
            has_column_child: false,
        })
    }
    fn accumulate(&mut self, mut item: Item, s: &BoxStyle, parent: &BoxStyle, sizes: MinMaxSizes) {
        let c = &self.c;
        let replaced = s.leaf_sizing.is_replaced();
        let orthogonal = item.axis != c.main;
        let child_inline_axis = usize::from(orthogonal);
        // A ratio transfer supplies a content basis for distribution. Only a
        // resolved basis length can clamp the preferred contribution (§9.9.3).
        let basis = item
            .base
            .filter(|_| c.main == 0 && item.basis_from_length)
            .filter(|_| !replaced || !s.has_intrinsic_bounds(1 - child_inline_axis))
            .map(|v| v + item.metrics.edges[item.axis]);
        let mut contribution = sizes;
        if c.main == 0 && !orthogonal {
            let fitted = item.resolve_inline_keywords(s, sizes.max_content, sizes);
            if !s.ratio_can_grow_to_content(0) {
                contribution = fitted;
            }
        }
        if c.main == 0 {
            item.supply_content(s, sizes.min_content, sizes.max_content);
        }
        let sizes = item.column_sizes(s, c, contribution);
        let pref_kw = item.keywords.preferred(child_inline_axis);
        let gap = if self.count == 0 { ZERO } else { c.gap[0] };
        for (i, contribution) in [sizes.min_content, sizes.max_content]
            .into_iter()
            .enumerate()
        {
            let mut value = match pref_kw {
                Some(IntrinsicSizeKeyword::MinContent) => sizes.min_content,
                Some(IntrinsicSizeKeyword::MaxContent) => sizes.max_content,
                Some(IntrinsicSizeKeyword::FitContent) => contribution,
                None => item.metrics.size[child_inline_axis].unwrap_or(contribution),
            };
            let sum = c.main == 0 && (i == 1 || parent.flex_wrap == FlexWrap::Nowrap);
            if let Some(base) = basis {
                if s.flex_grow == 0. && sum {
                    value = value.min(base);
                }
                if s.flex_shrink == 0. {
                    value = value.max(base);
                }
            }
            if c.main == 1 && !orthogonal {
                item.fit_width_limits(s, contribution, sizes);
            }
            let mut border = item.metrics.clamp(child_inline_axis, value);
            if c.main == 0 {
                border = border.max(item.minimum.unwrap_or(ZERO) + item.metrics.edges[item.axis]);
            } else if s.display == Display::Table {
                border = border.max(sizes.min_content);
            }
            let outer = i64::from(border.raw()) + item.margin_sum(c, 0);
            self.sums[i] = LayoutSum::from_raw(if sum {
                self.sums[i].raw() + outer + i64::from(gap.raw())
            } else {
                self.sums[i].raw().max(outer)
            });
        }
        self.has_baseline_item |=
            matches!(item.align, AlignItems::Baseline | AlignItems::LastBaseline);
        self.has_column_child |= s.establishes_columns();
        self.count += 1;
    }
    pub fn step(
        &mut self,
        ctx: &StepContext<'_>,
        #[cfg(debug_assertions)] budget: &mut Budget,
    ) -> FrameStep {
        let parent = ctx.tree.style(ctx.node);
        if let Some(mut item) = self.pending.take() {
            let s = ctx.tree.style(item.node);
            let sizes = match child_answer(ctx) {
                // A row needs the orthogonal item's fitted inline size to
                // know how many lines contribute to its block size.
                FrameAnswer::Intrinsic(sizes) if item.axis != self.c.main => {
                    let offer = item.cross_offer(&self.c).unwrap_or(U::MAX);
                    let preferred = item.cross_preference(s, offer, sizes);
                    item.cross = Some(item.metrics.clamp(0, preferred));
                    let space = item.base_space(s, &self.c, self.input.env);
                    let question = item.question(s, QuestionKind::Measure(space));
                    self.pending = Some(item);
                    return FrameStep::Ask(question);
                }
                FrameAnswer::Intrinsic(sizes) => sizes,
                FrameAnswer::Layout(id) => {
                    let inline_sz = logical_size(self.c.writing, ctx.arena.with(id, |f| f.size))[0];
                    MinMaxSizes::fixed(inline_sz)
                }
            };
            self.accumulate(item, s, parent, sizes);
            return FrameStep::Continue;
        }
        if let Some(key) = self.children.step(ctx.tree) {
            if let Some(node) = key {
                #[cfg(debug_assertions)]
                {
                    budget.layout_work.flex_items += 1;
                }
                let s = ctx.tree.style(node);
                if in_flow(s) {
                    let item =
                        match Item::new(node, parent, s, &self.c, ctx.tree.calc_table(), false) {
                            Ok(item) => item,
                            Err(error) => return error.into(),
                        };
                    let orthogonal = item.axis != self.c.main;
                    let can_skip = item.metrics.size[0].is_some()
                        && s.display != Display::Table
                        && !orthogonal
                        && !item.has_keywords(s, 0)
                        && s.aspect_ratio.is_none()
                        && s.leaf_sizing == LeafSizing::Intrinsic
                        && !ctx.tree.has_measured_leaf(node)
                        && ctx.tree.hints(node).intrinsic_depends_on_block == 0
                        && (self.c.main == 1 || (item.base.is_some() && item.minimum.is_some()));
                    if can_skip {
                        self.accumulate(item, s, parent, MinMaxSizes::default());
                        return FrameStep::Continue;
                    }
                    let mut question = if !orthogonal && self.c.main == 0 && item.minimum.is_none()
                    {
                        item.content_question(s, &self.c, ctx, self.input.env, None)
                    } else {
                        let mut space = item.base_space(s, &self.c, self.input.env);
                        let kind = if orthogonal && !item.fits_inline_bounds() {
                            QuestionKind::Measure(space)
                        } else {
                            item.use_preferred_height(s, &mut space);
                            QuestionKind::Intrinsic(intrinsic_input(ctx.tree, node, &space))
                        };
                        item.question(s, kind)
                    };
                    // A lower bound for each minimum keeps the minimum sums lower bounds
                    // and leaves the maximum sums exact. Only keywords read the minimum.
                    if let QuestionKind::Intrinsic(input) = &mut question.kind {
                        input.max_content_only = self.input.max_content_only
                            && !parent.uses_intrinsic_keyword(0)
                            && item.max_content_suffices(s, &self.c);
                    }
                    self.pending = Some(item);
                    return FrameStep::Ask(question);
                }
            }
            return FrameStep::Continue;
        }
        let edges = self.c.metrics.edges[0];
        // Measure content before the parent transfers an orthogonal item's
        // main limits or uses this width to resolve intrinsic height limits.
        let intrinsic_bound = !self.input.ignore_inline_bounds && parent.has_intrinsic_bounds(0);
        let content_only = self.input.ignore_preferred_inline_size
            && (self.input.definite_block.is_none()
                || !in_flow(parent)
                || intrinsic_bound
                || parent.size[1].is_intrinsic_keyword()
                || parent.has_intrinsic_bounds(1) && !parent.has_intrinsic_bounds(0)
                || parent.flex_item_keywords.preferred(1).is_some());
        let transferred = self.c.inner[1]
            .filter(|_| !content_only)
            .and_then(|v| self.c.metrics.ratio(parent, 0, v + self.c.metrics.edges[1]));
        let min =
            (self.sums[0].saturate_to_unit().max(ZERO) + edges).max(transferred.unwrap_or(edges));
        let mut max = self.sums[1].saturate_to_unit().max(ZERO) + edges;
        if self.c.main == 1
            && self.count > 1
            && parent.flex_wrap != FlexWrap::Nowrap
            && (self.c.inner[1].is_some()
                || self.c.metrics.max[1].is_some()
                || (self.has_baseline_item && !self.has_column_child))
        {
            if !self.measuring_columns {
                let space = self.input.content_space();
                self.measuring_columns = true;
                return FrameStep::Ask(Question {
                    node: ctx.node,
                    solver: Solver::Flex,
                    kind: QuestionKind::Measure(space),
                });
            }
            let FrameAnswer::Layout(id) = child_answer(ctx) else {
                panic!("expected column measurement")
            };
            max = logical_size(self.c.writing, ctx.arena.with(id, |f| f.size))[0];
        }
        let metrics = self.c.metrics;
        let limits = [metrics.min[0], metrics.max[0].unwrap_or(U::MAX)];
        let mut raw = MinMaxSizes {
            min_content: min,
            max_content: max.max(min),
        };
        if !parent.uses_intrinsic_keyword(0) {
            let sizes = raw.constrained(limits, None, None);
            return FrameStep::Finish(FrameAnswer::Intrinsic(sizes));
        }
        // A parent-assigned height sets a floor on the content range.
        // With a definite inline preference it supplies both intrinsic limits.
        let limit = transferred.filter(|_| {
            self.input.ignore_preferred_inline_size
                && parent.has_intrinsic_bounds(0)
                && self.c.metrics.size[0].is_some()
        });
        // With automatic height the block limits still constrain the range
        // used to resolve an intrinsic inline bound (CSS Sizing 4 §4.4).
        // Only the layout pass knows which margins reduce a stretch limit.
        if let Some(size) = limit {
            raw = MinMaxSizes::fixed(size);
        } else if !self.input.ignore_preferred_inline_size
            && self.input.definite_block.is_none()
            && !self.input.ignore_inline_bounds
        {
            if let Some(fit) = self.c.inline_transfer(parent) {
                raw = fit.apply(raw);
            }
        } else if transferred.is_none()
            && !content_only
            && self.input.ignore_inline_bounds
            && parent.has_intrinsic_bounds(0)
            && !parent.uses_stretch(1)
        {
            raw = raw.constrained(metrics.ratio_inline_limits(parent), None, None);
        }
        let out = self
            .input
            .inline_contribution(parent, raw, limits, metrics.size[0]);
        FrameStep::Finish(FrameAnswer::Intrinsic(out))
    }
}
