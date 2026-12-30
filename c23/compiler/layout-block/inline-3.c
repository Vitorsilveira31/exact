// layout/block/src/inline.rs
#include "layout-block.h"

static struct layout_unit inline_paragraph_inline_line_float_width(struct inline_paragraph *self,
                                                                   const struct step_context *ctx,
                                                                   size_t line_start, size_t line_end,
                                                                   bool include_end);

static struct inline_step inline_work(struct frame_step step) {
    return (struct inline_step){INLINE_STEP_WORK, .work = step};
}

static struct inline_step inline_continue(void) {
    return inline_work((struct frame_step){FRAME_STEP_CONTINUE});
}

static struct frame_step inline_refuse(struct layout_refusal reason) {
    return (struct frame_step){FRAME_STEP_REFUSE, .refuse = reason};
}

static const struct style_box_style *inline_style(const struct step_context *ctx, struct node_key n) {
    return ctx->tree->style(ctx->tree->self, n);
}

// The styles of the paragraph: its own list, or the root style alone while it has none.
static struct style_text_style_list inline_styles(struct inline_paragraph *self) {
    if (self->styles)
        return *self->styles;
    return (struct style_text_style_list){.at = &self->root_style, .count = 1};
}

// The gaps of a line: the shape policy of the frame, or the floats' index.
struct inline_gaps {
    const struct measured_block_frame *f;
    struct exclusion_rect_list rects;
    struct layout_point origin;
    const struct prepared_prepared *p;
    const struct float_index *index;
    struct layout_unit_option from_top;
};

static struct layout_unit_layout_unit_pair_list inline_gaps_of(const struct inline_gaps *g,
                                                               struct layout_unit top,
                                                               struct layout_unit bottom, size_t most) {
    if (g->f->shape_bands && layout_unit_compare(g->p->settings.width, LAYOUT_UNIT_ZERO) > 0)
        return g->f->shape_bands(g->rects, g->origin, top, bottom, g->p->settings.width);
    if (g->index)
        return float_index_line_gaps(g->index, g->rects, g->origin, (struct layout_unit_x2){{top, bottom}},
                                     &g->p->settings, g->from_top, most);
    struct layout_unit_layout_unit_pair_list whole = {};
    PUSH(&whole, {LAYOUT_UNIT_ZERO, g->p->settings.width});
    return whole;
}

// The first gap of `gaps(top, bottom, 1)`, when there is one.
static bool inline_first_gap(const struct inline_gaps *g, struct layout_unit top, struct layout_unit bottom,
                             struct layout_unit_layout_unit_pair *out) {
    struct layout_unit_layout_unit_pair_list list = inline_gaps_of(g, top, bottom, 1);
    if (!list.count)
        return false;
    *out = list.at[0];
    return true;
}

static bool inline_pair_equal(struct layout_unit_layout_unit_pair a, struct layout_unit_layout_unit_pair b) {
    return layout_unit_equal(a.first, b.first) && layout_unit_equal(a.second, b.second);
}

static struct layout_unit_layout_unit_pair_list inline_bands(void *context, struct layout_unit top,
                                                             struct layout_unit bottom) {
    return inline_gaps_of(context, top, bottom, LINE_GAPS);
}

// A line that holds only the places of positioned boxes: no glyph, no forced break, no box of its own.
static bool inline_placeholder_line(const struct inline_paragraph *self, const struct measured_block_frame *f,
                                    const struct lines_line *line) {
    if (!measured_block_frame_applies(f, (struct block_rule){BLOCK_RULE_PLACEHOLDER_PHANTOM_LINE})
        || line->forced || line->glyphs.count || !line->atomics.count)
        return false;
    EACH (a, line->atomics)
        if (node_key_fragment_id_map_has(self->fragments, a->node))
            return false;
    EACH (piece, line->pieces)
        if (!piece->atomic.some)
            return false;
    return true;
}

static struct prepared_core *inline_cache_get(void *context, struct prepared_core_cache *cache) {
    return prepared_core_cache_get(cache, *(struct prepared_cache_key *)context);
}

struct inline_cache_insert {
    struct prepared_cache_key key;
    struct prepared_core *core;
};

static struct prepared_core_shared_list inline_cache_insert_entry(void *context,
                                                                  struct prepared_core_cache *cache) {
    struct inline_cache_insert *insert = context;
    return prepared_core_cache_insert(cache, insert->key, insert->core);
}

static struct prepared_core_cache inline_cache_new(void *context) {
    (void)context;
    return prepared_core_cache_default();
}

static bool inline_zero_length(struct length_value v) {
    switch (v.kind) {
    case LENGTH_VALUE_PX:
        return v.px == 0.;
    case LENGTH_VALUE_PERCENT:
        return v.percent == 0.;
    case LENGTH_VALUE_AUTO:
        return true;
    default:
        return false;
    }
}

struct inline_step inline_paragraph_finish_pass(struct inline_paragraph *self, struct measured_block_frame *f,
                                                const struct step_context *ctx);

// inline.rs:734-1164
struct inline_step inline_paragraph_own_step(struct inline_paragraph *self, struct measured_block_frame *f,
                                             const struct step_context *ctx, struct job_budget *budget,
                                             struct bool_option (*scan)(void *context, struct layout_tree *,
                                                                        struct node_key),
                                             void *context) {
    struct shaper shaper_view = batch_shaper_as_shaper(&self->shaper);
    if (self->placing.some) {
        struct layout_block_flow_child_bool_pair placing = self->placing.value;
        self->placing = (struct layout_block_flow_child_bool_pair_option){};
        struct frame_step step = layout_block_flow_child_step(&placing.first, f, ctx);
        if (f->phase.kind == LAYOUT_BLOCK_PHASE_CHILDREN) {
            f->phase = (struct layout_block_phase){LAYOUT_BLOCK_PHASE_INLINE};
            if (placing.second) {
                // Break the line in hand again, with the float in the
                // exclusions. The lines before it stay: one without height
                // shares the float's top, but was there first.
                self->job = line_job_from_line(self->line_start);
                struct block_extras *ex = measured_block_frame_extras(f);
                ex->dirty_exclusions |= !layout_unit_option_equal(ex->bands_from, self->bands_before);
                ex->bands_from = self->bands_before;
            }
        } else {
            self->placing = (struct layout_block_flow_child_bool_pair_option){true, placing};
        }
        return inline_work(step);
    }
    if (self->emit.some) {
        if (!self->shifts.some)
            self->shifts = (struct shifts_option){true, {}};
        bool advanced = false;
        enum unit_diagnostic error = {};
        if (!shifts_advance(&self->shifts.value, f, ctx, &self->prepared.value, &advanced, &error))
            return inline_work(frame_step_from_unit_diagnostic(error));
        if (!advanced)
            return inline_continue();
        bool done = false;
        if (!line_output_step(&self->emit.value, f, ctx, self->fragments, &self->piece_indices,
                              &self->prepared.value, self->box_edges, &self->shifts.value, &shaper_view,
                              budget, &done, &error))
            return inline_work(frame_step_from_unit_diagnostic(error));
        if (done)
            self->emit = (struct line_output_option){};
        return inline_continue();
    }
    if (!self->initialized) {
        struct frame_step_option collected = {};
        enum unit_diagnostic error = {};
        if (!inline_paragraph_collect(self, f, ctx, scan, context, &collected, &error))
            return inline_work(frame_step_from_unit_diagnostic(error));
        if (collected.some)
            return inline_work(collected.value);
    }
    size_t style_count = inline_styles(self).count;
    if (self->configured < style_count) {
        if (self->configured == 0) {
            const struct style_box_style *style = inline_style(ctx, ctx->node);
            self->shaper.vertical_orientation =
                types_writing_mode_is_vertical(style->writing.mode)
                    ? (struct text_orientation_option){true, style->text_orientation}
                    : (struct text_orientation_option){};
            self->shaper.services = TAKE(&f->font_services);
            self->shaper.releases = (struct fragment_arena_option){true, fragment_arena_clone(ctx->arena)};
        }
        self->configured = batch_shaper_configure(&self->shaper, inline_styles(self), self->configured,
                                                  f->space.env, ctx->tree->epoch(ctx->tree->self, ctx->node));
        if (self->configured < style_count)
            return inline_continue();
    }
    if (self->waiting) {
        if (self->preparing) {
            if (!preparation_reply_receive(self->preparing->second, ctx->shaping))
                return inline_continue();
        } else {
            batch_shaper_deliver(&self->shaper, ctx->shaping);
        }
        self->waiting = false;
    }
    if (self->min_filter.some) {
        struct size_size_pair pair = self->min_filter.value;
        self->min_filter = (struct size_size_pair_option){};
        struct prepared_prepared *p = &self->prepared.value;
        if (prepared_prepared_switch_to_min_intrinsic_step(p, &pair.first, &pair.second, budget))
            self->job = prepared_prepared_job(p);
        else
            self->min_filter = (struct size_size_pair_option){true, pair};
        return inline_continue();
    }
    if (!self->prepared.some) {
        struct prepared_cache_key_option cache_key = inline_paragraph_cache_key(self, f, ctx);
        if (!self->preparing) {
            if ((f->has_content || f->preceding_block) && inline_styles(self).at[0].properties.some
                && !text_indent_equal(inline_styles(self).at[0].properties.value.value->values.indent,
                                      text_indent_default()))
                return inline_work(inline_refuse((struct layout_refusal){
                    .kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = TEXT("text-indent")}));
            struct layout_unit_option inner = geometry_metrics_inner(&f->metrics, 0);
            struct lines_settings settings = lines_settings_default();
            settings.width = inner.some
                                 ? inner.value
                                 : (f->space.available.at[0].kind == AVAILABLE_MIN_CONTENT ? LAYOUT_UNIT_ZERO
                                                                                           : LAYOUT_UNIT_MAX);
            settings.direction = inline_style(ctx, ctx->node)->writing.direction;
            settings.vertical_calc = self->vertical_calc;
            struct prepared_core *cached = nullptr;
            if (cache_key.some && ctx->inline_cache) {
                struct prepared_core_shared_option hit =
                    inline_cache_slot_with_if_present(ctx->inline_cache, inline_cache_get, &cache_key.value);
                struct prepared_core *core = hit.some ? hit.value : nullptr;
                if (core && style_text_style_list_equal(*core->styles, inline_styles(self))
                    && core->direction == settings.direction && core->itemization.boxes.count == 0)
                    cached = core;
            }
            if (cached) {
                if (!self->styles)
                    self->styles = SHARE(cached->styles);
                struct lines_settings resolved = {};
                struct layout_refusal reason = {};
                if (!prepared_prepared_resolve_settings(
                        inline_styles(self), settings, measured_block_frame_inline_basis(f),
                        ctx->tree->calc_table(ctx->tree->self), &resolved, &reason))
                    return inline_work(inline_refuse(reason));
                struct prepared_prepared hit_prepared =
                    prepared_prepared_from_core(cached, resolved, BREAK_FILTER_LAYOUT);
                if (measured_block_frame_intrinsic(f))
                    prepared_prepared_set_filter(&hit_prepared, self->min_pass ? BREAK_FILTER_MIN_CONTENT
                                                                               : BREAK_FILTER_MAX_CONTENT);
                (void)TAKE(&self->items);
                self->minimum_items = nullptr;
                self->deferred_text = (struct node_key_option){};
                self->prepared = (struct prepared_prepared_option){true, hit_prepared};
            } else if (self->deferred_text.some) {
                struct node_key node = self->deferred_text.value;
                self->deferred_text = (struct node_key_option){};
                self->source = 0;
                self->text_cursor = (struct node_key_size_size_triple_option){true, {node, 0, 0}};
                self->initialized = false;
                return inline_continue();
            } else {
                struct items_items items;
                if (self->min_pass) {
                    items = *self->minimum_items;
                    self->minimum_items = nullptr;
                } else {
                    items = TAKE(&self->items);
                }
                struct preparation_reply *io =
                    BOX(preparation_reply_new(ctx->node, fragment_arena_clone(ctx->arena)));
                self->shaper.preparation = SHARE(io);
                if (!self->styles) {
                    struct style_text_style_list list = {};
                    PUSH(&list, style_text_style_clone(&self->root_style));
                    self->styles = BOX(list);
                }
                struct style_text_style_list *styles = SHARE(self->styles);
                struct available_option intrinsic = {
                    measured_block_frame_intrinsic(f),
                    {.kind = self->min_pass ? AVAILABLE_MIN_CONTENT : AVAILABLE_MAX_CONTENT}};
                struct preparation_batch_shaper job = {};
                struct layout_refusal reason = {};
                if (!preparation_batch_shaper_new(items, styles, settings, TAKE(&self->shaper),
                                                  measured_block_frame_inline_basis(f),
                                                  ctx->tree->calc_table(ctx->tree->self), intrinsic,
                                                  fragment_arena_clone(ctx->arena), &job, &reason))
                    return inline_work(inline_refuse(reason));
                self->preparing =
                    BOX(((struct preparation_batch_shaper_preparation_reply_shared_pair){job, io}));
            }
        }
        if (!self->prepared.some) {
            struct preparation_batch_shaper_preparation_reply_shared_pair *pending = self->preparing;
            struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option stepped =
                preparation_batch_shaper_step(&pending->first, budget);
            if (!stepped.some) {
                struct frame_step_option post = preparation_reply_take_post(pending->second);
                if (post.some) {
                    self->waiting = true;
                    return inline_work(post.value);
                }
                return inline_continue();
            }
            self->preparing = nullptr;
            struct prepared_prepared_batch_shaper_pair_layout_refusal_result result = stepped.value;
            if (!result.ok)
                return inline_work(inline_refuse(result.error));
            struct prepared_prepared built = result.value.first;
            struct batch_shaper shaper = result.value.second;
            if (shaper.undefined_metrics)
                return inline_work(frame_step_from_unit_diagnostic(UNIT_DIAGNOSTIC_NAN_INPUT));
            self->shaper = shaper;
            self->shaper.preparation = nullptr;
            const struct prepared_core *core = prepared_prepared_deref(&built);
            if (cache_key.some && ctx->inline_cache && !core->shape_failure.some && !ctx->provisional.some
                && core->styles->count == 1 && core->itemization.boxes.count == 0) {
                struct inline_cache_insert insert = {cache_key.value, SHARE(built.core)};
                struct prepared_core_shared_list evicted = inline_cache_slot_with_or_init(
                    ctx->inline_cache, inline_cache_new, nullptr, inline_cache_insert_entry, &insert);
                if (evicted.count)
                    fragment_arena_retire_values_prepared_core_shared(ctx->arena, evicted);
            }
            self->prepared = (struct prepared_prepared_option){true, built};
        }
        self->bands_before = f->extras ? f->extras->bands_from : (struct layout_unit_option){};
    }
    struct prepared_prepared *p = &self->prepared.value;
    struct layout_point origin = geometry_translate(measured_block_frame_origin(f), self->start);
    bool has_retained = f->extras != nullptr;
    struct layout_unit_option retained_bands =
        has_retained ? f->extras->bands_from : (struct layout_unit_option){};
    bool retained_dirty = has_retained && f->extras->dirty_exclusions;
    if (f->extras && f->extras->rects.count) {
        if (block_extras_index_floats(f->extras))
            return inline_continue();
        block_extras_query_bands(f->extras, layout_unit_add_add(origin.y, self->job.block));
    }
    // A zero-width line's one interval is the float band's edge whichever
    // resolver is linked: a shape resolver has no interval of width zero.
    struct exclusion_rect_list rects = measured_block_frame_rects(f);
    const struct float_index *floats_index = nullptr;
    struct layout_unit_option floats_from = {};
    if (f->extras && f->extras->float_index) {
        floats_index = f->extras->float_index;
        floats_from = f->extras->bands_from;
    }
    struct inline_gaps gaps = {f, rects, origin, p, floats_index, floats_from};
    struct balance_policy_option policy = {};
    if (f->held.at && f->held.kind == ANY_INLINE_HELD)
        policy = ((const struct inline_held *)f->held.at)->balance;
    // Balanced lines are chosen together, which a float after the first ones would undo.
    if (policy.some
        && (measured_block_frame_intrinsic(f) || self->deferred.count
            || (self->committed != 0 && !self->balanced)
            || inline_styles(self).at[0].text_wrap != TEXT_WRAP_BALANCE || rects.count))
        policy.some = false;
    struct lines_line_option_option result = {};
    if (policy.some) {
        if (!self->balanced)
            self->balanced = NEW(struct balanced_lines);
        result = balanced_lines_next(self->balanced, p, &shaper_view, policy.value, budget);
    } else if (!rects.count) {
        result = line_job_next(&self->job, p, &shaper_view, nullptr, nullptr, budget);
    } else {
        // Inspect one band at a time. A word that fits no segment can start
        // at the next float bottom, even midway through the previous strut.
        struct layout_unit old = self->job.block;
        struct job_budget probe = job_budget_new(budget->remaining < 1 ? budget->remaining : 1);
        result = line_job_next(&self->job, p, &shaper_view, inline_bands, &gaps, &probe);
        job_budget_charge(budget, probe.spent);
        if (!result.some && layout_unit_compare(self->job.block, old) > 0) {
            self->moved = true;
            if (floats_index) {
                struct layout_unit_option next =
                    bands_next_bottom(&floats_index->bands, layout_unit_add_add(origin.y, old));
                if (next.some)
                    self->job.block = layout_unit_sub_sub(next.value, origin.y);
            }
        }
    }
    if (self->shaper.pending.count)
        return inline_paragraph_request(self, ctx);
    if (!result.some)
        return inline_continue();
    if (!result.value.some) {
        // The end of the text is no line, and leaves the gaps as they were.
        if (f->extras && has_retained) {
            f->extras->bands_from = retained_bands;
            f->extras->dirty_exclusions = retained_dirty;
        }
        struct size_node_key_pair *next = POP_FRONT(&self->deferred);
        if (!next)
            return inline_paragraph_finish_pass(self, f, ctx);
        struct node_key node = next->second;
        struct layout_block_flow_child child = {};
        enum unit_diagnostic error = {};
        if (!layout_block_flow_child_new(f, ctx, node, &child, &error))
            return inline_work(frame_step_from_unit_diagnostic(error));
        self->placing = (struct layout_block_flow_child_bool_pair_option){true, {child, false}};
        return inline_continue();
    }
    struct lines_line line = result.value.value;
    bool moved = self->moved;
    self->moved = false;
    // A line without height meets a float as one unit tall.
    struct layout_unit top = line.block;
    struct layout_unit bottom =
        layout_unit_add_add(top, MAX_OF(layout_unit_compare, line.height, layout_unit_from_raw(1)));
    // The gaps outlast a line only if it took the first of them. Each gap is wider
    // than the one before, so the line's offer tells which it took.
    struct layout_unit indent = self->committed == 0 ? p->settings.indent : LAYOUT_UNIT_ZERO;
    struct layout_unit offer = layout_unit_add_add(line.available, indent);
    bool kept = !moved;
    if (kept && floats_index) {
        bool fits = float_index_is_only_gap(floats_index, rects, layout_unit_add_add(origin.y, top),
                                            layout_unit_add_add(origin.y, bottom));
        struct layout_unit_layout_unit_pair gap = {};
        if (!fits && inline_first_gap(&gaps, top, layout_unit_add_add(top, layout_unit_from_raw(1)), &gap)) {
            struct layout_unit_layout_unit_pair at_bottom = {};
            fits = layout_unit_equal(MAX_OF(layout_unit_compare, layout_unit_sub_sub(gap.second, gap.first),
                                            LAYOUT_UNIT_ZERO),
                                     offer)
                   && inline_first_gap(&gaps, top, bottom, &at_bottom) && inline_pair_equal(at_bottom, gap);
        }
        kept = fits;
    }
    struct size_node_key_pair *front = FIRST(self->deferred);
    if (front && !measured_block_frame_intrinsic(f) && front->first >= line.source.start
        && (front->first < line.source.end || (front->first == line.source.end && !line.forced))) {
        struct node_key node = front->second;
        (void)POP_FRONT(&self->deferred);
        struct layout_block_flow_child child = {};
        enum unit_diagnostic error = {};
        if (!layout_block_flow_child_new(f, ctx, node, &child, &error))
            return inline_work(frame_step_from_unit_diagnostic(error));
        self->placing = (struct layout_block_flow_child_bool_pair_option){true, {child, true}};
        return inline_continue();
    }
    self->committed += 1;
    if (measured_block_frame_intrinsic(f)) {
        struct layout_unit first_indent = self->committed == 1 ? p->settings.indent : LAYOUT_UNIT_ZERO;
        struct layout_unit width;
        if (self->min_pass) {
            width = prepared_prepared_minimum_line_width(p, &line);
        } else {
            width = layout_unit_add_add(line.max_content_used,
                                        inline_paragraph_inline_line_float_width(
                                            self, ctx, line.source.start, line.source.end, !line.forced));
        }
        self->intrinsic_width =
            MAX_OF(layout_unit_compare, self->intrinsic_width, layout_unit_add_add(first_indent, width));
    } else {
        enum types_direction direction = prepared_prepared_line_direction(p, &line);
        // An overfull line stays aligned to the start edge of
        // its paragraph's resolved base, whatever `text-align`
        // says (CSS Text 3 §6.1). A right-to-left start is the
        // right end of the line's own offer.
        struct layout_unit inline_shift = LAYOUT_UNIT_ZERO;
        if (direction == TYPES_DIRECTION_RTL) {
            struct layout_unit rtl_offer = p->settings.width;
            if (rects.count) {
                struct layout_unit_layout_unit_pair_list widest = inline_gaps_of(&gaps, top, bottom, 0);
                if (widest.count)
                    rtl_offer = widest.at[0].second;
            }
            inline_shift = MIN_OF(layout_unit_compare,
                                  layout_unit_sub_sub(layout_unit_sub_sub(rtl_offer, line.origin), line.used),
                                  LAYOUT_UNIT_ZERO);
        }
        bool placeholders = inline_placeholder_line(self, f, &line);
        if (!kept) {
            struct block_extras *ex = measured_block_frame_extras(f);
            ex->dirty_exclusions |= ex->bands_from.some;
            ex->bands_from = (struct layout_unit_option){};
        }
        self->line_start = line_job_line_start(&self->job);
        self->bands_before = f->extras ? f->extras->bands_from : (struct layout_unit_option){};
        self->emit = (struct line_output_option){
            true, line_output_new(f, line, self->start, inline_shift, placeholders, direction)};
    }
    return inline_continue();
}

// inline.rs:1166-1195
struct prepared_cache_key_option inline_paragraph_cache_key(struct inline_paragraph *self,
                                                            const struct measured_block_frame *f,
                                                            const struct step_context *ctx) {
    if (!self->plain_cacheable || inline_styles(self).count != 1 || self->box_edges.count
        || self->vertical_calc.count || self->deferred.count || self->fragments.count
        || self->has_varying_atomic)
        return (struct prepared_cache_key_option){};
    return (struct prepared_cache_key_option){
        true,
        {
            .block_node = ctx->node,
            .run_index = self->run_index,
            .block_epoch = ctx->tree->epoch(ctx->tree->self, ctx->node),
            .text_digest = self->text_digest,
            .source_len = self->source,
            .env_revision = f->space.env.value,
            .direction = inline_style(ctx, ctx->node)->writing.direction,
            // default 8.0 tab-size; CSS tab-size is checked via `styles[0]`
            .tab_size_bits = UINT64_C(0x4020000000000000),
        },
    };
}

// inline.rs:1197-1250
static struct layout_unit inline_paragraph_inline_line_float_width(struct inline_paragraph *self,
                                                                   const struct step_context *ctx,
                                                                   size_t line_start, size_t line_end,
                                                                   bool include_end) {
    enum types_direction dir = inline_style(ctx, ctx->node)->writing.direction;
    struct layout_unit_x2 run = {};
    struct layout_unit peak = LAYOUT_UNIT_ZERO;
    if (self->committed <= 1) {
        run = TAKE(&self->leading_float_run);
        peak = TAKE(&self->leading_float_peak);
    } else {
        run = (struct layout_unit_x2){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
    }
    peak = MAX_OF(layout_unit_compare, peak, layout_unit_add_add(run.at[0], run.at[1]));
    size_t next = 0;
    while (next < self->inline_floats.count) {
        const struct size_node_key_layout_unit_triple *entry = &self->inline_floats.at[next];
        size_t at = entry->first;
        bool on_line = at >= line_start && (at < line_end || (at == line_end && include_end));
        if (!on_line) {
            if (at < line_start) {
                next += 1;
                continue;
            }
            break;
        }
        const struct style_box_style *style = inline_style(ctx, entry->second);
        bool clear_left = geometry_clears(style->clear, true, dir);
        bool clear_right = geometry_clears(style->clear, false, dir);
        if ((clear_left && layout_unit_compare(run.at[0], LAYOUT_UNIT_ZERO) > 0)
            || (clear_right && layout_unit_compare(run.at[1], LAYOUT_UNIT_ZERO) > 0)) {
            struct layout_unit sum = layout_unit_add_add(run.at[0], run.at[1]);
            if (clear_left)
                run.at[0] = LAYOUT_UNIT_ZERO;
            if (clear_right)
                run.at[1] = LAYOUT_UNIT_ZERO;
            bool cleared = layout_unit_equal(run.at[0], LAYOUT_UNIT_ZERO)
                           && layout_unit_equal(run.at[1], LAYOUT_UNIT_ZERO);
            peak = cleared && clear_left && clear_right ? LAYOUT_UNIT_ZERO
                                                        : MAX_OF(layout_unit_compare, peak, sum);
        }
        size_t side = !geometry_left(style->float_, dir);
        run.at[side] = layout_unit_add_add(run.at[side], entry->third);
        peak = MAX_OF(layout_unit_compare, peak, layout_unit_add_add(run.at[0], run.at[1]));
        next += 1;
    }
    if (next > 0)
        REMOVE(&self->inline_floats, 0, next);
    return peak;
}

// inline.rs:1252-1278
struct inline_step inline_paragraph_finish_pass(struct inline_paragraph *self, struct measured_block_frame *f,
                                                const struct step_context *ctx) {
    if (measured_block_frame_intrinsic(f) && !self->min_pass) {
        // Floats after the last line, or all floats of a paragraph without lines.
        if (self->committed == 0 || self->inline_floats.count) {
            struct layout_unit float_width =
                inline_paragraph_inline_line_float_width(self, ctx, 0, SIZE_MAX, true);
            self->intrinsic_width = MAX_OF(layout_unit_compare, self->intrinsic_width, float_width);
        }
        f->intrinsics.max_content =
            MAX_OF(layout_unit_compare, f->intrinsics.max_content, self->intrinsic_width);
        self->min_pass = true;
        self->intrinsic_width = LAYOUT_UNIT_ZERO;
        self->committed = 0;
        self->shifts = (struct shifts_option){};
        if (self->has_varying_atomic) {
            self->prepared = (struct prepared_prepared_option){};
            self->job = (struct line_job){};
        } else {
            self->min_filter = (struct size_size_pair_option){true, {0, 0}};
        }
        return inline_continue();
    }
    if (measured_block_frame_intrinsic(f))
        f->intrinsics.min_content =
            MAX_OF(layout_unit_compare, f->intrinsics.min_content, self->intrinsic_width);
    f->font_services = TAKE(&self->shaper.services);
    return (struct inline_step){INLINE_STEP_DONE};
}

// A box with no padding, border or margin on any side, not positioned,
// none of whose inline children has an inline margin, another font or a
// shifted baseline, generates no box of its own: its rectangles are its
// contents' (the pinned browser's culled-inline controls).
// inline.rs:1284-1321
bool inline_culled(const struct step_context *ctx, struct node_key n, struct layout_sides padding,
                   struct layout_sides margin, bool *out, enum unit_diagnostic *error) {
    (void)error;
    const struct style_box_style *s = inline_style(ctx, n);
    struct layout_sides none = {};
    if (!layout_sides_equal(padding, none) || !layout_sides_equal(s->border, none)
        || !layout_sides_equal(margin, none) || s->position != STYLE_POSITION_STATIC) {
        *out = false;
        return true;
    }
    const struct style_font_style *font = &ctx->tree->text_style(ctx->tree->self, n)->font;
    struct node_key_list children = ctx->tree->children(ctx->tree->self, n);
    EACH (child, children) {
        const struct style_box_style *c = inline_style(ctx, *child);
        if (c->display != STYLE_DISPLAY_INLINE || ctx->tree->has_measured_leaf(ctx->tree->self, *child))
            continue;
        const struct style_text_style *text = ctx->tree->text_style(ctx->tree->self, *child);
        struct length_value left = c->margin.at[3];
        struct length_value right = c->margin.at[1];
        if (!inline_zero_length(left) || !inline_zero_length(right)
            || !style_font_style_equal(&text->font, font)
            || text->vertical_align.kind != STYLE_VERTICAL_ALIGN_BASELINE) {
            *out = false;
            return true;
        }
    }
    *out = true;
    return true;
}

// inline.rs:1322-1327
struct style_text_style inline_baseline(const struct style_text_style *style) {
    struct style_text_style out = style_text_style_clone(style);
    out.vertical_align = (struct style_vertical_align){.kind = STYLE_VERTICAL_ALIGN_BASELINE};
    return out;
}

// inline.rs:1330-1347
void inline_paragraph_drop(struct inline_paragraph *self) {
    self->preparing = nullptr;
    self->prepared = (struct prepared_prepared_option){};
    struct style_text_style_list *moving = TAKE(&self->moving);
    if (moving)
        fragment_arena_retire_values_style_text_style(&self->arena, *moving);
    struct style_text_style_list *styles = TAKE(&self->styles);
    if (styles && styles->count > 8 && !is_shared(styles))
        fragment_arena_retire_values_style_text_style(&self->arena, *styles);
    if (self->fragments.count) {
        struct node_key_fragment_id_map fragments = TAKE(&self->fragments);
        struct node_key_fragment_id_pair_list released = {};
        EACH (entry, fragments)
            PUSH(&released, {entry->key, entry->value});
        fragment_arena_retire_values_node_key_fragment_id_pair(&self->arena, released);
    }
}
