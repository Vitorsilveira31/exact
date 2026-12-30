// layout/block/src/flow.rs
#include "layout-block.h"

// `Ord::max` and `Ord::min` of a layout unit: `max` keeps the first only when it is greater, `min`
// keeps the first unless it is greater.
static struct layout_unit flow_unit_max(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) > 0 ? a : b;
}

static struct layout_unit flow_unit_min(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) <= 0 ? a : b;
}

// `unwrap_or` of a layout unit option.
static struct layout_unit flow_unit_or(struct layout_unit_option x, struct layout_unit fallback) {
    return x.some ? x.value : fallback;
}

// `get_or_insert_default` of the float index of a frame.
static struct float_index *flow_float_index(struct measured_block_frame *f) {
    struct block_extras *ex = measured_block_frame_extras(f);
    if (!ex->float_index) {
        struct float_index index = float_index_default();
        ex->float_index = BOX(index);
    }
    return ex->float_index;
}

// flow.rs:529-604
void layout_block_flow_child_fit_band(struct layout_block_flow_child *self, struct measured_block_frame *f,
                                      struct logical_margins lm, struct writing parent) {
    struct layout_point origin = measured_block_frame_origin(f);
    struct layout_unit start = self->float_ ? lm.block_start : LAYOUT_UNIT_ZERO;
    struct layout_unit height =
        self->float_ ? layout_unit_add_add(layout_unit_add_add(self->probe_height, start), lm.block_end)
                     : self->probe_height;
    struct layout_unit y = layout_unit_sub_sub(layout_unit_add_add(origin.y, self->y), start);
    bool rtl = measured_block_frame_rtl_placement(f, parent);
    struct block_extras *ex = f->extras;
    if (!ex)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    block_extras_query_bands(ex, y);
    if (!ex->float_index)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    struct float_index *index = ex->float_index;
    struct bands *bands = &index->bands;
    struct layout_unit low = f->metrics.start.x;
    struct layout_unit high =
        layout_unit_add_add(low, flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX));
    height = flow_unit_max(height, layout_unit_from_raw(1));
    struct layout_unit bottom = layout_unit_add_add(y, height);
    struct bands_edges active = bands_edges(bands, y, bottom);
    struct layout_unit_layout_unit_pair lr = bands_edges_clipped(active, origin.x, low, high);
    self->l = lr.first;
    self->r = lr.second;
    self->band_closed = bands_edges_crossed(active);
    if (!self->float_ && !self->band_closed) {
        if (layout_unit_compare(self->l, self->r) > 0) {
            struct bands_edges edges = bands_edges(bands, y, LAYOUT_UNIT_MAX);
            self->band_closed = bands_edges_crossed(edges);
            lr = bands_edges_clipped(edges, origin.x, low, high);
            self->l = lr.first;
            self->r = lr.second;
        } else {
            const struct exclusion_rect *last = LAST(ex->rects);
            if (last && layout_unit_compare(last->rect.y, bottom) >= 0
                && float_starts_can_narrow(&index->starts, active)) {
                struct layout_rect area = {
                    .x = layout_unit_add_add(origin.x, low),
                    .y = y,
                    .width = layout_unit_sub_sub(high, low),
                    .height = height,
                };
                struct layout_unit minimum = flow_unit_max(self->required, index->search.min);
                struct bands_edges_option opened =
                    float_index_opening(index, ex->rects, area, minimum, active, ex->bands_from);
                if (opened.some) {
                    lr = bands_edges_clipped(opened.value, origin.x, low, high);
                    struct layout_unit l = lr.first;
                    struct layout_unit r = lr.second;
                    struct layout_unit width = layout_unit_sub_sub(r, l);
                    if ((!layout_unit_equal(l, self->l) || !layout_unit_equal(r, self->r))
                        && layout_unit_compare(width, minimum) >= 0) {
                        self->l = l;
                        self->r = r;
                        struct layout_unit_option tried = index->search.tried;
                        if (!tried.some || layout_unit_compare(tried.value, width) < 0)
                            index->search.tried = (struct layout_unit_option){true, width};
                    }
                } else {
                    self->band_closed = true;
                }
            }
        }
    }
    // Inline-end cannot push the available point past inline-start.
    if (rtl) {
        self->l = flow_unit_min(self->l, self->float_ ? self->r : high);
    } else {
        self->r = flow_unit_max(self->r, self->float_ ? self->l : low);
    }
    self->band_closed =
        self->band_closed
        || layout_unit_compare(flow_unit_max(layout_unit_sub_sub(self->r, self->l), LAYOUT_UNIT_ZERO),
                               index->search.min)
               < 0;
    if (self->band_closed || layout_unit_compare(self->l, low) > 0
        || layout_unit_compare(self->r, high) < 0) {
        struct layout_unit_option next = bands_next_bottom(bands, y);
        self->next =
            next.some
                ? (struct layout_unit_option){true, layout_unit_add_add(
                                                        layout_unit_sub_sub(next.value, origin.y), start)}
                : (struct layout_unit_option){};
    }
}

// flow.rs:780-1055
struct frame_step layout_block_flow_child_answer(struct layout_block_flow_child *self,
                                                 struct measured_block_frame *f,
                                                 const struct step_context *ctx) {
    if (!ctx->child.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    if (!ctx->child.value.ok)
        UNREACHABLE("completed block child answer");
    struct frame_answer answer = ctx->child.value.value;
    if (answer.kind != FRAME_ANSWER_LAYOUT)
        UNREACHABLE("internal error: entered unreachable code");
    struct fragment_id id = answer.layout;
    // The fields the fragment contributes, copied out before the arena can change.
    const struct fragment *frag = fragment_arena_borrow(ctx->arena, id);
    struct layout_size size = frag->size;
    struct layout_unit_option bfc_block_offset = frag->bfc_block_offset;
    struct exclusion_space_id_option exclusions_out = frag->exclusions_out;
    bool self_collapsing = frag->self_collapsing;
    struct margin_strut end_margin_strut = frag->end_margin_strut;
    enum height_proof proof = frag->proof;
    struct baselines baselines = frag->baselines;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, self->node);
    struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    struct logical_margins lm = logical_margins_from_physical(parent_writing, self->m);
    struct layout_unit_x2 logical = types_logical_size(parent_writing, size);
    struct layout_unit child_inline = logical.at[0];
    struct layout_unit child_block = logical.at[1];
    bool legend = style->part.some && style->part.value == BOX_PART_RENDERED_LEGEND;
    if (self->bfc && layout_unit_compare(child_block, self->probe_height) > 0
        && measured_block_frame_rects(f).count > 0) {
        bool prev_band_closed = self->band_closed;
        struct layout_unit prev_l = self->l;
        struct layout_unit prev_r = self->r;
        size_t axis = self->space.orthogonal_flow;
        bool fluid = !self->float_
                     && (length_value_is_auto_or_intrinsic(style->size.at[axis])
                         || style_box_style_has_intrinsic_bounds(style, axis)
                         || style_box_style_uses_stretch(style, axis));
        if (fluid) {
            struct float_index *index = flow_float_index(f);
            if (!index->search.own_height.some)
                index->search.own_height = (struct layout_unit_option){true, self->probe_height};
        }
        self->probe_height = child_block;
        layout_block_flow_child_fit_band(self, f, lm, parent_writing);
        if (!layout_unit_equal(self->l, prev_l) || !layout_unit_equal(self->r, prev_r)
            || self->band_closed != prev_band_closed) {
            struct layout_unit top = layout_unit_add_add(measured_block_frame_origin(f).y, self->y);
            struct float_index *index = flow_float_index(f);
            // The box can be shorter in a wider gap, and those come before the one
            // that no later float ends.
            if (fluid && index->search.tried.some && !self->band_closed
                && float_index_is_open(index, top, layout_unit_add_add(top, child_block))) {
                index->search.open_left = true;
                layout_block_flow_child_reject_band(self, f, self->y, LAYOUT_UNIT_ZERO);
            } else {
                layout_block_flow_child_reset_band(self, f);
            }
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
    }
    // CSS 2 §9.5. A float fits its margin box. An in-flow formatting
    // context must keep its aligned border box clear of the floats.
    struct layout_unit x;
    if (self->float_) {
        if (!geometry_left(style->float_, parent_writing.direction))
            self->x = layout_unit_sub_sub(layout_unit_sub_sub(self->r, lm.inline_high), child_inline);
        x = self->x;
    } else {
        x = layout_block_flow_child_inline_offset(self, f, ctx, child_inline);
    }
    if (self->next.some) {
        struct layout_unit start = f->metrics.start.x;
        struct layout_unit end =
            layout_unit_add_add(start, flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX));
        bool inverted = layout_unit_compare(self->r, self->l) < 0;
        bool too_wide =
            layout_unit_compare(child_inline, layout_block_flow_child_band_capacity(self, lm)) > 0;
        bool crosses_start = (layout_unit_compare(self->l, start) > 0 || inverted)
                             && layout_unit_compare(x, flow_unit_min(self->l, self->r)) < 0;
        bool crosses_end =
            (layout_unit_compare(self->r, end) < 0 || inverted)
            && layout_unit_compare(layout_unit_add_add(x, child_inline), flow_unit_max(self->r, self->l)) > 0;
        if (too_wide || (!self->float_ && (crosses_start || crosses_end))) {
            layout_block_flow_child_reject_band(self, f, self->next.value, child_inline);
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
    }
    struct layout_point origin = measured_block_frame_origin(f);
    bool probing = self->space.leading_margin_only;
    struct layout_point_option placed = probing ? (struct layout_point_option){} : self->space.bfc_offset;
    struct layout_unit lead =
        (!self->bfc && bfc_block_offset.some) ? bfc_block_offset.value : geometry_sum(self->strut);
    struct margin_strut_option collapsed = self_collapsing
                                               ? (struct margin_strut_option){true, end_margin_strut}
                                               : (struct margin_strut_option){};
    struct stage_option cleared =
        layout_block_flow_child_resolve_clearance(self, f, lead, lm.block_start, collapsed);
    if (cleared.some) {
        self->stage = cleared.value;
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    // An independent box can clear an inherited float at the collapsed
    // origin. Dropping to a later band for width ends that collapse.
    bool adjoins =
        f->adjoins && !self->float_
        && (self->clearance.some
                ? (self->bfc && !self->separates && layout_unit_equal(self->y, self->clearance.value))
                : (layout_unit_equal(self->y, self->base) || measured_block_frame_hypothetical(f)));
    bool through = f->adjoins && self_collapsing && !self->separates;
    struct layout_unit offset;
    if (through) {
        offset = self->base;
    } else if (self->bfc || f->adjoins) {
        offset = self->y;
    } else if (placed.some) {
        offset = layout_unit_sub_sub(placed.value.y, origin.y);
    } else if (self->clearance.some) {
        // Both signs can reach the first content, even when they sum to zero.
        struct margin_strut top =
            (self_collapsing || probing) ? geometry_join(f->pending, end_margin_strut) : self->strut;
        offset = flow_unit_max(self->clearance.value, layout_unit_add_add(self->base, geometry_sum(top)));
    } else {
        offset = layout_unit_add_add(self->base, lead);
    }
    if (!self->bfc && !through && f->space.clearance_floor.some && f->space.bfc_offset.some) {
        offset = flow_unit_max(
            offset, layout_unit_sub_sub(f->space.clearance_floor.value, f->space.bfc_offset.value.y));
    }
    if (adjoins && !placed.some) {
        f->resolved_leading = lead;
        if (measured_block_frame_margin_probe(f) && !self_collapsing)
            f->leading = probing ? end_margin_strut : self->strut;
    }
    if (probing && !measured_block_frame_margin_probe(f)) {
        struct layout_unit y = layout_unit_add_add(origin.y, offset);
        if (self->space.bfc_offset.some) {
            struct layout_point at = self->space.bfc_offset.value;
            // Losing a margin can expose another float. If the box now
            // fits above a float, restoring that margin would undo the fit.
            if (layout_unit_option_equal(self->previous_origin, (struct layout_unit_option){true, y}))
                y = at.y;
            self->space.leading_margin_only =
                layout_unit_compare(y, at.y) < 0 && self->margin_probes < measured_block_frame_rects(f).count;
            self->previous_origin = (struct layout_unit_option){true, at.y};
            self->margin_probes += 1;
        }
        if (self_collapsing && self->clearance.some && !self->space.leading_margin_only)
            layout_block_flow_child_separate_margin(self, lm.block_start);
        self->space.bfc_offset =
            (struct layout_point_option){true, geometry_point(layout_unit_add_add(origin.x, x), y)};
        self->stage = STAGE_LAYOUT;
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    struct layout_unit block_offset;
    struct layout_unit advance;
    if (legend) {
        struct layout_sides border = ctx->tree->style(ctx->tree->self, ctx->node)->border;
        struct layout_unit start = logical_physical_axis_sides(parent_writing, border).at[1].at[0];
        struct layout_unit_layout_unit_pair placed_legend =
            geometry_metrics_reserve_legend(&f->metrics, start, child_block);
        block_offset = placed_legend.first;
        advance = placed_legend.second;
    } else {
        block_offset = offset;
        advance = child_block;
    }
    struct layout_point p = geometry_point(x, block_offset);
    struct layout_point visual = p;
    if (style->position == STYLE_POSITION_RELATIVE) {
        struct layout_unit_option_x2 basis = measured_block_frame_child_percent_basis(f);
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct layout_point shift;
        enum unit_diagnostic error = {};
        if (!positioned_relative_offset(style->inset, basis, parent_writing, calc, &shift, &error))
            return frame_step_from_unit_diagnostic(error);
        visual = geometry_translate(p, logical_physical_shift_to_logical(parent_writing, shift));
    }
    measured_block_frame_place(f, ctx, id, visual);
    struct layout_sides parent_padding = f->metrics.padding;
    struct scroll_content *scroll = measured_block_frame_scroll_content_mut(f);
    if (scroll) {
        struct layout_sides sides = logical_flow_sides(parent_writing, self->m);
        if (self_collapsing && !self->float_) {
            sides.top = LAYOUT_UNIT_ZERO;
            sides.bottom = LAYOUT_UNIT_ZERO;
        } else {
            sides.bottom = geometry_sum(geometry_margin(end_margin_strut, sides.bottom));
        }
        scroll_content_include_flow(scroll, p, (struct layout_size){child_inline, child_block}, sides,
                                    logical_flow_sides(parent_writing, parent_padding),
                                    logical_flow_reverse(parent_writing));
    }
    f->width = flow_unit_max(
        f->width,
        layout_unit_sub_sub(layout_unit_add_add(layout_unit_add_add(self->x, child_inline), lm.inline_high),
                            f->metrics.start.x));
    if (self->float_) {
        struct layout_rect rect = {
            .x = layout_unit_sub_sub(layout_unit_add_add(origin.x, p.x), lm.inline_low),
            .y = layout_unit_sub_sub(layout_unit_add_add(origin.y, p.y), lm.block_start),
            .width = flow_unit_max(
                layout_unit_add_add(layout_unit_add_add(child_inline, lm.inline_low), lm.inline_high),
                LAYOUT_UNIT_ZERO),
            .height = flow_unit_max(
                layout_unit_add_add(layout_unit_add_add(child_block, lm.block_start), lm.block_end),
                LAYOUT_UNIT_ZERO),
        };
        enum float_side side =
            geometry_left(style->float_, parent_writing.direction) ? FLOAT_SIDE_LEFT : FLOAT_SIDE_RIGHT;
        struct exclusion_rect exclusion = {rect, side};
        block_extras_add_float(measured_block_frame_extras(f), exclusion, origin.y);
    } else {
        if (f->independent) {
            struct layout_unit inner_w =
                flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_ZERO);
            struct layout_unit left_edge = f->metrics.start.x;
            f->independent = resume_child_placed_ok(fragment_arena_borrow(ctx->arena, id), style, self->m, x,
                                                    inner_w, left_edge);
        }
        f->measured = f->measured && proof != HEIGHT_PROOF_UNPROVED;
        if (!legend && parent_writing.mode == style->writing.mode) {
            struct layout_unit_option last = layout_block_alignment_baseline(style->display, baselines);
            measured_block_frame_baseline(f, baselines.first, last, p.y);
        }
        if (self_collapsing && !self->separates) {
            f->pending = geometry_margin(geometry_join(self->strut, end_margin_strut), lm.block_end);
            if (adjoins) {
                f->leading = f->pending;
                f->resolved_leading = geometry_sum(f->leading);
            }
        } else {
            f->has_content = true;
            f->adjoins = false;
            // A self-collapsing box with clearance has its border edge at
            // the clearance. The margins collapsed through it (its own top
            // and its descendants') are measured back from that edge, and
            // they and its bottom margin follow it collapsed together
            // (CSS 2 §8.3.1; the pinned browser's cleared-empty-block
            // controls and margins seed 10094).
            f->cleared_end_margin = self_collapsing;
            struct layout_sum cursor =
                layout_sum_add_unit(f->cursor, layout_unit_sub_sub(offset, self->base));
            cursor = layout_sum_add_unit(cursor, advance);
            f->cursor = layout_sum_sub_unit(cursor, f->cleared_end_margin ? geometry_sum(end_margin_strut)
                                                                          : LAYOUT_UNIT_ZERO);
            f->pending = geometry_margin(end_margin_strut, lm.block_end);
        }
        if (self_collapsing) {
            struct layout_sum end = layout_sum_add_unit(f->cursor, geometry_sum(f->pending));
            struct layout_unit padding_end =
                logical_physical_axis_sides(parent_writing, parent_padding).at[1].at[1];
            struct scroll_content *content = measured_block_frame_scroll_content_mut(f);
            if (content)
                scroll_content_include_block_flow_end(content, layout_sum_add_unit(end, padding_end));
        }
        if (!self->bfc && !exclusion_space_id_option_equal(exclusions_out, self->space.exclusions)
            && exclusions_out.some) {
            struct exclusion_space exported = fragment_arena_exclusions(ctx->arena, exclusions_out.value);
            self->exports = exported.rects;
            self->scan = self->space.exclusions.some ? measured_block_frame_rects(f).count : 0;
            self->export_origin = geometry_translate(origin, p);
            struct block_extras *ex = measured_block_frame_extras(f);
            if (exported.bands_from.some) {
                struct layout_unit from = exported.bands_from.value;
                if (!self->space.exclusions.some && !layout_unit_equal(from, LAYOUT_UNIT_MIN))
                    from = layout_unit_add_add(from, self->export_origin.y);
                if (!layout_unit_option_equal(ex->bands_from, (struct layout_unit_option){true, from})) {
                    ex->bands_from = (struct layout_unit_option){true, from};
                    ex->dirty_exclusions = true;
                }
            } else if (TAKE(&ex->bands_from).some) {
                ex->dirty_exclusions = true;
            }
            self->stage = STAGE_EXPORT;
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
    }
    f->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}
