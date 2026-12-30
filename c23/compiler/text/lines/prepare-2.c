// text/engine/src/lines/prepare.rs
#include "../text.h"

// Defined in prepare.c: the space that measures a tab.
struct itemize_run prepare_tab_space_run(const struct itemize_run *run, const struct style_text_style *root,
                                         struct shaper *shaper, struct font_instance_option_option *tab_face);

// The closure that records each break of `for_flow`, with its state while an edit keeps them.
struct prepare_break_sink {
    struct break_state_break_state_pair_list *states;
    bool scheduled;
    struct work_parts_break_point *parts;
    struct break_point_list *breaks;
};

static void prepare_collect_break(void *context, struct css_break b) {
    struct prepare_break_sink *sink = context;
    if (sink->states) {
        struct break_state_break_state_pair state = {b.state, b.after_lookahead};
        PUSH(sink->states, state);
    }
    struct break_point point = break_point_new(b.byte, b.kind);
    if (sink->scheduled)
        work_parts_break_point_push(sink->parts, point);
    else
        PUSH(sink->breaks, point);
}

// The first run that ends after `byte`, as `partition_point` finds it in runs that are in order.
static size_t prepare_item_run_at(struct itemize_run_list runs, size_t byte) {
    size_t low = 0, high = runs.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (runs.at[middle].bytes.end <= byte)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static size_t prepare_cached_run_at(struct cached_run_list runs, size_t byte) {
    size_t low = 0, high = runs.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (runs.at[middle].run.bytes.end <= byte)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static bool prepare_safe_at(struct cached_run_list runs, size_t byte) {
    size_t at = runs.count == 1 ? 0 : prepare_cached_run_at(runs, byte);
    return at >= runs.count || lines_safe_line_edge(&runs.at[at], byte);
}

// Whether a break at `byte` keeps both of its trimmed edges on safe runs.
static bool prepare_break_safe(const struct items_flow *flow, struct style_text_style_list styles,
                               struct cached_run_list runs, struct u32_list trim_end,
                               struct u32_list trim_start, size_t byte) {
    if (!runs.count)
        return true;
    size_t end = items_flow_index(flow, byte);
    return prepare_safe_at(runs, items_flow_byte(flow, items_flow_trimmed_end(flow, styles, trim_end, end)))
           && prepare_safe_at(runs,
                              items_flow_byte(flow, items_flow_trimmed_start(flow, styles, trim_start, end)));
}

// `accepted`: a run that fails to shape is an empty run, and the failure is kept.
static struct shaped_run prepare_isolated(struct shape_failure_option *failure, struct shaper *shaper,
                                          const struct shape_paragraph *text, const struct itemize_run *run,
                                          const struct style_text_style *style, struct size_range range,
                                          struct shaping_edges edges, struct work_work *work,
                                          struct font_instance font) {
    struct shaped_run shaped = {};
    enum shape_failure error;
    if (shaping_isolated_steps(shaper, text, run, style, range, edges, work, &shaped, &error))
        return shaped;
    *failure = (struct shape_failure_option){true, error};
    return shaping_empty_run(font);
}

// A style with one face, no spacing and no bidi or justification change: a plain paragraph's header.
static bool prepare_plain_style(const struct style_text_style *style) {
    return style->vertical_align.kind == STYLE_VERTICAL_ALIGN_BASELINE
           && style->white_space != STYLE_WHITE_SPACE_BREAK_SPACES
           && whitespace_phase_two(style->white_space) != TRAILING_HANG
           && style->letter_spacing.value == LAYOUT_UNIT_ZERO.value
           && style->word_spacing.value == LAYOUT_UNIT_ZERO.value
           && style->text_align != STYLE_TEXT_ALIGN_JUSTIFY;
}

static bool prepare_no_line_heights(struct style_text_style_list styles) {
    EACH (style, styles)
        if (style_text_style_used_line_height(style).some)
            return false;
    return true;
}

static size_t prepare_add_sat(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

// prepare.rs:127-874
bool prepared_prepared_prepare_steps(struct items_items *items, struct style_text_style_list *owned_styles,
                                     struct lines_settings settings, struct shaper *shaper,
                                     struct checkpoint_ref_break_state_pair_option seed, bool editable,
                                     struct work_work work, struct prepared_prepared *out,
                                     struct layout_refusal *error) {
    struct style_text_style_list styles = *owned_styles;
    struct items_flow flow =
        whitespace_collapsed(items, styles, lines_settings_applies(&settings, PLACE_RULE_COLLAPSING),
                             lines_settings_applies(&settings, PLACE_RULE_COLLAPSED_BOX), &work);
    // Reuse the shaper's copy so each run can compare text by identity.
    bool scheduled = work.can_wait_for_shaping;
    if (scheduled) {
        struct shape_paragraph_option_option known = shaper->poll_text(shaper->self, &flow.text);
        while (!known.some)
            known = shaper->poll_text(shaper->self, &flow.text);
        if (known.value.some)
            flow.text = known.value.value;
    }
    struct slice text = shape_paragraph_as_str(&flow.text);
    uint8_t default_base = settings.direction == TYPES_DIRECTION_RTL;
    size_t cells = flow.cells.count;
    const struct style_text_style *style0 = &styles.at[0];
    struct slice open0 = {}, close0 = {};
    if (style0->unicode_bidi == UNICODE_BIDI_BIDI_OVERRIDE
        || style0->unicode_bidi == UNICODE_BIDI_ISOLATE_OVERRIDE) {
        struct slice_slice_pair controls = bidi_controls(UNICODE_BIDI_BIDI_OVERRIDE, settings.direction);
        open0 = controls.first;
        close0 = controls.second;
    }
    bool compact_pure_ltr = !editable && flow.space_or_hyphen_shapes.count == 0;
    bool all_non_bn_ascii = compact_pure_ltr && open0.length == 0 && !seed.some
                            && style0->unicode_bidi != UNICODE_BIDI_PLAINTEXT && default_base == 0
                            && items_flow_is_ascii(&flow);
    if (all_non_bn_ascii) {
        for (size_t start = 0; all_non_bn_ascii && start < text.length; start += 256) {
            size_t end = text.length - start < 256 ? text.length : start + 256;
            for (size_t k = start; k < end; k++) {
                if (!bidi_is_non_bn_ascii((uint8_t)text.at[k])) {
                    all_non_bn_ascii = false;
                    break;
                }
            }
        }
    }
    size_t start = 0;
    struct size_list parts = {};
    if (!all_non_bn_ascii) {
        if (items_flow_is_ascii(&flow)) {
            for (size_t chunk = 0; chunk < text.length; chunk += 256) {
                size_t end = text.length - chunk < 256 ? text.length : chunk + 256;
                for (size_t k = chunk; k < end; k++) {
                    uint8_t b = (uint8_t)text.at[k];
                    if (b < 0x20
                        && (b == '\n' || b == '\r' || b == 0x0B || b == 0x0C || (b >= 0x1C && b <= 0x1E)))
                        PUSH(&parts, k + 1);
                }
            }
        } else {
            for (uint32_t i = 0; i < text.length;) {
                uint32_t ch = next_code_point(text, &i);
                bool brk;
                if (ch < 0x80)
                    brk = ch == '\n' || ch == '\r' || ch == 0x0B || ch == 0x0C || (ch >= 0x1C && ch <= 0x1E);
                else
                    brk = linebreak_mandatory(text_tables_line_break_class(ch))
                          || text_tables_bidi_class(ch) == BIDI_CLASS_B;
                if (brk)
                    PUSH(&parts, i);
            }
        }
        if (text.length && (!LAST(parts) || *LAST(parts) != text.length))
            PUSH(&parts, text.length);
    }
    // Whether every character so far has the base of the first: `bases` has one for each.
    bool one_base = true;
    struct bidi_paragraph merged;
    struct u8_list bases = {};
    if (all_non_bn_ascii) {
        merged = bidi_paragraph_empty(0);
    } else if (parts.count == 1 && open0.length == 0) {
        struct slice part = slice_to(text, parts.at[0]);
        struct u8_option base = {};
        if (style0->unicode_bidi != UNICODE_BIDI_PLAINTEXT)
            base = (struct u8_option){true, default_base};
        if (seed.some)
            merged = bidi_resolve_steps(part, (struct u8_option){}, seed.value.first, editable, false, &work);
        else
            merged = bidi_resolve_steps(part, base, nullptr, editable, compact_pure_ltr, &work);
    } else {
        merged = bidi_paragraph_empty(default_base);
        for (size_t pi = 0; pi < parts.count; pi++) {
            size_t end = parts.at[pi];
            struct slice part = slice_range(text, start, end);
            start = end;
            size_t offset = items_flow_byte(&flow, bases.count);
            struct u8_option base = {};
            if (style0->unicode_bidi != UNICODE_BIDI_PLAINTEXT)
                base = (struct u8_option){true, merged.base};
            struct slice wrapped = {};
            if (open0.length)
                wrapped = format("{}{}{}", open0, part, close0);
            struct bidi_paragraph pa;
            if (seed.some && offset == 0) {
                pa = bidi_resolve_steps(part, (struct u8_option){}, seed.value.first, editable, false, &work);
            } else {
                struct slice resolved_text = open0.length == 0 ? part : wrapped;
                pa = bidi_resolve_steps(resolved_text, base, nullptr, editable, false, &work);
            }
            size_t skip = open0.length ? 1 : 0;
            size_t run_start = skip, run_end = pa.levels.count - skip;
            size_t run_length = run_end > run_start ? run_end - run_start : 0;
            size_t whole = bases.count + run_length;
            one_base = one_base && (run_length == 0 || bases.count == 0 || bases.at[0] == pa.base);
            work_grow_u8(&work, &bases, pa.base, whole);
            work_extend_u8_option(&work, &merged.levels, SUBLIST(pa.levels, run_start, run_end));
            work_extend_bidi_class(&work, &merged.original, SUBLIST(pa.original, run_start, run_end));
            work_extend_bidi_class(&work, &merged.classes, SUBLIST(pa.classes, run_start, run_end));
            EACH (checkpoint, pa.checkpoints) {
                struct checkpoint moved = *checkpoint;
                moved.byte += offset;
                PUSH(&merged.checkpoints, moved);
            }
        }
    }
    merged.base = bases.count ? bases.at[0] : merged.base;
    uint8_t resolved_default_base = merged.base;
    if (one_base)
        bases = (struct u8_list){};
    struct grapheme_bounds cluster_starts = grapheme_boundary_steps_compact(
        text, cells, (struct bool_option){true, items_flow_is_ascii(&flow)}, &work);
    struct itemization itemization = {};
    TRY(itemize_steps(&flow, styles, &merged, &cluster_starts, shaper, &work, &itemization, error));

    struct break_state_break_state_pair_list break_states = {};
    struct break_point_list breaks = {};
    struct work_parts_break_point break_parts = {};
    struct prepare_break_sink sink = {editable ? &break_states : nullptr, scheduled, &break_parts, &breaks};
    struct bool_x5 rules = {{
        lines_settings_applies(&settings, PLACE_RULE_WRAP),
        lines_settings_applies(&settings, PLACE_RULE_END_STAYS),
        lines_settings_applies(&settings, PLACE_RULE_NEWLINE_RANGE),
        lines_settings_applies(&settings, PLACE_RULE_PLACE_BETWEEN_SPACES),
        lines_settings_applies(&settings, PLACE_RULE_SEPARATED_PLACES),
    }};
    struct break_state seed_state = seed.some ? seed.value.second : (struct break_state){};
    struct segmentation_list word_segmentations =
        css_for_flow((struct items_flow_ref_grapheme_bounds_ref_pair){&flow, &cluster_starts}, styles, shaper,
                     seed_state, rules, &work, prepare_collect_break, &sink);
    if (scheduled)
        breaks = work_parts_break_point_gather(break_parts, &work);

    struct font_instance_option_option tab_face = {};
    if (scheduled && (itemization.runs.count > 1 || flow.space_or_hyphen_shapes.count)) {
        struct collect_shapes *collector = shaper->collector(shaper->self);
        if (collector) {
            collector->reserve(collector->self, itemization.runs.count);
            EACH (run, itemization.runs) {
                struct size_range span = {items_flow_index(&flow, run->bytes.start),
                                          items_flow_index(&flow, run->bytes.end)};
                if (span.end - span.start == 1 && items_cell_is_empty_inline(flow.cells.at[span.start]))
                    continue;
                shaping_collect_request(collector, &flow.text, run, &styles.at[run->style], run->bytes,
                                        (struct shaping_edges){}, &work);
            }
            for (size_t k = 0; k < flow.space_or_hyphen_shapes.count; k++) {
                size_t i = flow.space_or_hyphen_shapes.at[k];
                struct items_cell c = flow.cells.at[i];
                size_t at = prepare_item_run_at(itemization.runs, items_cell_byte(c));
                struct itemize_run *run = &itemization.runs.at[at];
                if (items_cell_is_tab(c)) {
                    struct itemize_run space = prepare_tab_space_run(run, &styles.at[0], shaper, &tab_face);
                    struct shape_paragraph space_text = shape_paragraph_from_slice(TEXT(" "));
                    shaping_collect_request(collector, &space_text, &space, &styles.at[0],
                                            (struct size_range){0, 1}, (struct shaping_edges){}, &work);
                } else if (lines_settings_applies(&settings, PLACE_RULE_HYPHEN_BEFORE_SPACE)
                           && whitespace_wraps(styles.at[items_flow_style(&flow, i)].white_space)
                           && hyphen_following(&flow, styles, merged.levels, i).some) {
                    size_t style_index = items_flow_style(&flow, i);
                    shaping_collect_request(
                        collector, &flow.text, run, &styles.at[style_index],
                        (struct size_range){items_cell_byte(c), items_flow_byte(&flow, i + 1)},
                        (struct shaping_edges){.hyphen = true}, &work);
                }
            }
            while (!collector->poll_batch(collector->self)) {
            }
        }
    }

    struct cached_runs runs = {};
    runs.releases = fragment_arena_option_clone(work.releases);
    size_t run_payload_bytes = 0;
    struct f64_list prefix = work_filled_f64(&work, 0., cells + 1);
    struct font_metrics strut = shaper->metrics(shaper->self, styles.at[0].font.font);
    struct font_metrics_list metrics = {};
    struct size_tab_stop_pair_list tabs = {};
    struct spaced_hyphen_list spaced_hyphens = {};
    struct shape_failure_option shape_failure = {};
    bool has_joining_runs = false;
    bool has_letter_spacing = false;
    // Where the runs read so far end, while they are contiguous at the base level.
    struct size_option contiguous = {true, 0};
    for (size_t run_idx = 0; run_idx < itemization.runs.count; run_idx++) {
        struct itemize_run *run = &itemization.runs.at[run_idx];
        bool joining = shaping_joining_run(run);
        has_joining_runs = joining || has_joining_runs;
        if (contiguous.some && contiguous.value == run->bytes.start
            && run->level.value == resolved_default_base)
            contiguous = (struct size_option){true, run->bytes.end};
        else
            contiguous = (struct size_option){};
        const struct style_text_style *style = &styles.at[run->style];
        has_letter_spacing = has_letter_spacing || style->letter_spacing.value != LAYOUT_UNIT_ZERO.value;
        struct size_range span = {items_flow_index(&flow, run->bytes.start),
                                  items_flow_index(&flow, run->bytes.end)};
        struct shaped_run shaped;
        if (span.end - span.start == 1 && items_cell_is_empty_inline(flow.cells.at[span.start]))
            shaped = shaping_empty_run(run->font);
        else
            shaped = prepare_isolated(&shape_failure, shaper, &flow.text, run, style, run->bytes,
                                      (struct shaping_edges){}, &work, run->font);
        if (span.end - span.start == 1) {
            struct items_cell first_cell = flow.cells.at[span.start];
            if (items_cell_is_atomic(first_cell)) {
                prefix.at[span.start + 1] = layout_unit_to_f64(items_flow_atomic(&flow, span.start)->width);
                shaped.glyphs = (struct glyph_list){};
            } else if (items_cell_is_forced_break(first_cell)) {
                shaped.glyphs = (struct glyph_list){};
            } else if (items_cell_is_tab(first_cell)) {
                // Tab stops are measured in the block container's
                // space advance (CSS Text 3 §4.2).
                const struct style_text_style *root = &styles.at[0];
                struct itemize_run space = prepare_tab_space_run(run, root, shaper, &tab_face);
                struct shape_paragraph space_text = shape_paragraph_from_slice(TEXT(" "));
                struct shaped_run space_run =
                    prepare_isolated(&shape_failure, shaper, &space_text, &space, root,
                                     (struct size_range){0, 1}, (struct shaping_edges){}, &work, space.font);
                // An empty `f64` sum is -0.0 in Rust.
                double width = -0.0;
                EACH (glyph, space_run.glyphs)
                    width += (double)glyph->advance;
                struct tab_size_option tab = {};
                if (style->properties.some)
                    tab = style->properties.value.value->values.tab_size;
                double interval;
                if (tab.some && tab.value.kind == TAB_SIZE_LENGTH)
                    interval = layout_unit_to_f64(tab.value.length);
                else if (tab.some)
                    interval = width * (double)tab.value.spaces;
                else
                    interval = width * settings.tab_size;
                struct size_tab_stop_pair stop = {span.start, {interval, width * 0.5}};
                PUSH(&tabs, stop);
                shaped.glyphs = (struct glyph_list){};
            }
        }
        EACH (glyph, shaped.glyphs)
            prefix.at[items_flow_index(&flow, glyph->cluster) + 1] += (double)glyph->advance;
        run->font = shaped.font;
        struct font_metrics m = shaper->metrics(shaper->self, shaped.font);
        if (metrics.count || !font_metrics_equal(m, strut)) {
            if (metrics.count == 0)
                work_grow_font_metrics(&work, &metrics, strut, run_idx);
            PUSH(&metrics, m);
        }
        struct cached_run cached = cached_run_build(*run, shaped, &work);
        size_t cached_bytes = cached.glyphs.count * sizeof(struct glyph);
        if (cached.clusters.some)
            cached_bytes = prepare_add_sat(cached_bytes, cached.clusters.value.count * 4);
        if (cached.safe.kind == SAFE_BITS_HEAP)
            cached_bytes = prepare_add_sat(cached_bytes, cached.safe.heap.count * 8);
        run_payload_bytes = prepare_add_sat(run_payload_bytes, cached_bytes);
        PUSH(&runs.values, cached);
    }
    if (has_letter_spacing) {
        // A mark can start another run. Classify the whole cluster by its
        // first scalar and put the gap after its rightmost visual cell.
        struct size_list boundaries = grapheme_bounds_iter(&cluster_starts);
        size_t ends = 1;
        size_t first = 0;
        EACH (run, itemization.runs) {
            while (items_flow_byte(&flow, first) < run->bytes.end) {
                if (ends >= boundaries.count)
                    UNREACHABLE("cluster boundary");
                size_t end = items_flow_index(&flow, boundaries.at[ends]);
                ends++;
                // X9 removes standalone joiners and other boundary neutrals.
                if (items_flow_is_ascii(&flow)
                    || (bidi_paragraph_level(&merged, first).some
                        && shaping_letter_spaced(run, items_cell_ch(flow.cells.at[first])))) {
                    size_t edge = run->level.value % 2 == 0 ? end - 1 : first;
                    items_cell_space_letter(&flow.cells.at[edge]);
                }
                first = end;
            }
        }
    }
    // Only inline boxes and explicit leading read the primary face of a later style.
    struct style_text_style_list later = SUBLIST(styles, 1, styles.count);
    if (itemization.boxes.count == 0 && prepare_no_line_heights(later))
        later = (struct style_text_style_list){};
    struct font_metrics_list later_fonts = {};
    EACH (style, later)
        PUSH(&later_fonts, shaper->metrics(shaper->self, style->font.font));
    struct font_metrics_list style_fonts = work_collect_font_metrics(&work, later_fonts);
    bool has_edges = itemization.edges.count != 0;
    struct f64_f64_pair_list edge_width = {};
    if (has_edges)
        edge_width = work_filled_f64_f64_pair(&work, (struct f64_f64_pair){0., 0.}, cells);
    bool has_negative_edges = false;
    EACH (e, itemization.edges) {
        has_negative_edges = e->width < 0. || has_negative_edges;
        size_t i = items_flow_index(&flow, e->byte);
        if (e->start) {
            if (i < edge_width.count)
                edge_width.at[i].first += e->width;
        } else if (i > 0) {
            edge_width.at[i - 1].second += e->width;
        }
    }
    struct size_range_list break_space_items = {};
    struct f64_list edge_prefix = {};
    if (has_edges)
        PUSH(&edge_prefix, 0.0);
    struct f64_list removed_edge_prefix = {};
    if (has_edges)
        PUSH(&removed_edge_prefix, 0.0);
    bool inline_trims = cells <= 1024 && !has_edges && !flow.has_place && !flow.has_paint_positions;
    struct u32_list trim_end = {};
    if (!inline_trims)
        PUSH(&trim_end, (uint32_t)0);
    bool trim_end_identity = true;
    bool all_text_no_shy = true;
    bool all_at_base = resolved_default_base <= 1;
    bool follows_space = false;
    for (size_t i = 0; i < flow.cells.count; i++) {
        struct items_cell c = flow.cells.at[i];
        all_text_no_shy = all_text_no_shy && items_cell_is_text(c) && items_cell_ch(c) != 0xAD;
        all_at_base = all_at_base
                      && (resolved_default_base == 0
                          || u8_option_equal(bidi_paragraph_level(&merged, i), (struct u8_option){true, 1}));
        size_t c_style = items_flow_style(&flow, i);
        struct f64_f64_pair ew = has_edges ? edge_width.at[i] : (struct f64_f64_pair){0., 0.};
        if (items_cell_is_soft_hyphen(c) && lines_settings_applies(&settings, PLACE_RULE_HYPHEN_BEFORE_SPACE)
            && whitespace_wraps(styles.at[c_style].white_space)) {
            struct size_hyphen_following_pair_option following =
                hyphen_following(&flow, styles, merged.levels, i);
            if (following.some) {
                size_t at = prepare_cached_run_at(runs.values, items_cell_byte(c));
                struct itemize_run *run = &runs.values.at[at].run;
                struct shaped_run glyphs =
                    prepare_isolated(&shape_failure, shaper, &flow.text, run, &styles.at[c_style],
                                     (struct size_range){items_cell_byte(c), items_flow_byte(&flow, i + 1)},
                                     (struct shaping_edges){.hyphen = true}, &work, run->font);
                // An empty `f64` sum is -0.0 in Rust.
                double width = -0.0;
                EACH (glyph, glyphs.glyphs)
                    width += (double)glyph->advance;
                struct spaced_hyphen spaced = {.cell = i,
                                               .end = following.value.first,
                                               .width = width,
                                               .glyphs = glyphs,
                                               .following = following.value.second};
                PUSH(&spaced_hyphens, spaced);
            }
        }
        double adv = prefix.at[i + 1] + (ew.first + ew.second);
        if (items_cell_is_text(c)) {
            if (styles.at[c_style].white_space == STYLE_WHITE_SPACE_BREAK_SPACES) {
                struct size_range *last = LAST(break_space_items);
                if (last && last->end == i && items_cell_is_text(flow.cells.at[i - 1])
                    && items_flow_style(&flow, i - 1) == c_style
                    && size_option_equal(itemization_context(&itemization, i - 1),
                                         itemization_context(&itemization, i))
                    && u8_option_equal(bidi_paragraph_level(&merged, i - 1),
                                       bidi_paragraph_level(&merged, i))) {
                    last->end += 1;
                } else {
                    struct size_range item = {i, i + 1};
                    PUSH(&break_space_items, item);
                }
            }
            items_cell_add_spacing(c, &adv, &styles.at[c_style]);
        }
        // A forced ending in the same text item terminates that item.
        // A separate forced ending leaves the space's soft break intact.
        if (items_cell_is_forced_break(c) && i > 0 && items_cell_ch(flow.cells.at[i - 1]) == ' '
            && items_flow_same_text_item(&flow, i - 1, i)) {
            struct size_range *item = LAST(break_space_items);
            if (item && item->end == i)
                item->end += 1;
        }
        prefix.at[i + 1] = prefix.at[i] + adv;
        if (!inline_trims) {
            enum trailing trailing = whitespace_phase_two(styles.at[c_style].white_space);
            bool space = items_cell_ch(c) == ' ' || items_cell_ch(c) == '\t';
            bool after_space = items_cell_is_empty_inline(c) && follows_space;
            bool after_place = trim_end.at[i] != 0 && items_cell_is_place(flow.cells.at[trim_end.at[i] - 1]);
            bool starts_hanging = space && !after_place && !follows_space && trailing == TRAILING_HANG
                                  && i > 0 && items_cell_is_undecorated_empty(flow.cells.at[i - 1]);
            follows_space = space || after_space;
            // A soft wrap can leave a removed space's edges or a following
            // empty box past the line end. Keep both in the painted advance.
            if (has_edges) {
                double edge = ew.first + ew.second;
                double next_edge = edge_prefix.at[i] + edge;
                PUSH(&edge_prefix, next_edge);
                bool removed = (after_space && !items_cell_is_closing_edge(c))
                               || (items_cell_ch(c) == ' ' && trailing == TRAILING_REMOVE);
                double next_removed = removed_edge_prefix.at[i] + (removed ? edge : 0.);
                PUSH(&removed_edge_prefix, next_removed);
            }
            bool src_nonempty = false;
            bool last_decoration_off = false;
            if (items_cell_is_empty_inline(c)
                && !(after_space || items_cell_is_undecorated_empty(c)
                     || (i + 1 < flow.cells.count && items_cell_is_place(flow.cells.at[i + 1]))
                     || after_place)) {
                struct size_range source = items_flow_source(&flow, i);
                src_nonempty = source.start < source.end;
                if (src_nonempty) {
                    struct bool_list decorations =
                        items_flow_opening_decorations_at(&flow, items_cell_byte(c));
                    last_decoration_off = decorations.count && !decorations.at[decorations.count - 1];
                }
            }
            bool trim = (items_cell_is_empty_inline(c)
                         && (after_space || items_cell_is_undecorated_empty(c)
                             || (i + 1 < flow.cells.count && items_cell_is_place(flow.cells.at[i + 1]))
                             || after_place || (src_nonempty && last_decoration_off)))
                        || (space && trailing != TRAILING_KEEP)
                        || (ew.first == 0. && ew.second == 0. && items_cell_is_forced_break(c));
            size_t te;
            if (starts_hanging)
                te = i;
            else if (trim)
                te = trim_end.at[i];
            else
                te = i + 1;
            trim_end_identity = trim_end_identity && !trim;
            PUSH(&trim_end, (uint32_t)te);
        }
    }
    struct u32_list trim_start = {};
    if (!inline_trims) {
        if (trim_end_identity)
            trim_end = (struct u32_list){};
        trim_start = work_filled_u32(&work, 0, cells + 1);
        trim_start.at[cells] = (uint32_t)cells;
        bool trim_start_identity = true;
        // Empty boxes and places do not turn leading spaces into text.
        // The line still measures the edges of each empty box.
        struct items_cell_option next = {};
        for (size_t i = cells; i-- > 0;) {
            struct items_cell c = flow.cells.at[i];
            // A break before a run of places must not scan the run again.
            if (items_cell_is_place(c))
                items_cell_mark_separator(&flow.cells.at[i], next);
            else if (!items_cell_is_undecorated_empty(c))
                next = (struct items_cell_option){true, c};
            struct f64_f64_pair ew = has_edges ? edge_width.at[i] : (struct f64_f64_pair){0., 0.};
            bool space = items_cell_ch(c) == ' '
                         && whitespace_collapses(styles.at[items_flow_style(&flow, i)].white_space);
            bool place = items_cell_is_place(c) && lines_settings_applies(&settings, PLACE_RULE_LEADING_TRIM);
            // When the opening edge wraps with its text, the new line
            // keeps that edge and drops the leading collapsible space.
            uint32_t ts;
            if (((space || place) && ew.first == 0. && ew.second == 0.)
                || (space && ew.first > 0. && i + 1 < cells && items_flow_same_text_item(&flow, i, i + 1))
                || (items_cell_is_empty_inline(c) && trim_start.at[i + 1] > i + 1))
                ts = trim_start.at[i + 1];
            else
                ts = (uint32_t)i;
            trim_start_identity = trim_start_identity && ts == i;
            trim_start.at[i] = ts;
        }
        if (trim_start_identity)
            trim_start = (struct u32_list){};
    }
    struct shaper_capabilities shaper_caps = shaper->capabilities(shaper->self);
    bool runs_contiguous_same_level =
        runs.values.count != 0 && contiguous.some && contiguous.value == text.length;
    bool plain_measure = itemization.boxes.count == 0 && tabs.count == 0 && edge_prefix.count == 0
                         && spaced_hyphens.count == 0 && !flow.has_place;
    bool simple_header = flow.cells.count == 0
                         || (shaper_caps.unsafe_to_break && shaper_caps.unsafe_to_concat && styles.count == 1
                             && all_text_no_shy && all_at_base && bases.count == 0 && plain_measure
                             && !flow.has_paint_positions && !shape_failure.some && runs_contiguous_same_level
                             && prepare_plain_style(&styles.at[0]));
    bool start_safe =
        simple_header
        && (flow.cells.count == 0 || prepare_break_safe(&flow, styles, runs.values, trim_end, trim_start, 0));
    bool all_breaks_prefix_exact = start_safe && !has_joining_runs;
    bool soft_breaks_prefix_exact = start_safe;
    if (start_safe && flow.cells.count != 0) {
        EACH (b, breaks) {
            if (b->kind != BREAK_KIND_EMERGENCY) {
                soft_breaks_prefix_exact =
                    prepare_break_safe(&flow, styles, runs.values, trim_end, trim_start, b->byte);
                all_breaks_prefix_exact = all_breaks_prefix_exact && soft_breaks_prefix_exact;
                if (!soft_breaks_prefix_exact)
                    break;
            } else if (all_breaks_prefix_exact) {
                all_breaks_prefix_exact =
                    prepare_break_safe(&flow, styles, runs.values, trim_end, trim_start, b->byte);
            }
        }
    }
    struct edit_state *edit = nullptr;
    if (editable) {
        struct u32_list cluster_list = {};
        struct size_list boundaries = grapheme_bounds_iter(&cluster_starts);
        EACH (boundary, boundaries)
            PUSH(&cluster_list, (uint32_t)*boundary);
        struct checkpoint_list checkpoints = TAKE(&merged.checkpoints);
        struct edit_state state = {checkpoints, break_states, cluster_list};
        edit = BOX(state);
    }
    bidi_paragraph_compact(&merged, false, bases.count == 0 && resolved_default_base == 0);
    struct calc_expression_list vertical_calc = calc_expression_list_clone(settings.vertical_calc);
    struct rare_data *rare = nullptr;
    if (bases.count || break_space_items.count || spaced_hyphens.count || tabs.count || has_edges
        || style_fonts.count || word_segmentations.count || vertical_calc.count) {
        struct rare_data data = {bases,
                                 break_space_items,
                                 spaced_hyphens,
                                 tabs,
                                 edge_width,
                                 edge_prefix,
                                 removed_edge_prefix,
                                 style_fonts,
                                 word_segmentations,
                                 vertical_calc};
        rare = BOX(data);
    }
    size_t estimated = sizeof(struct prepared_core);
    estimated = prepare_add_sat(estimated, text.length);
    estimated = prepare_add_sat(estimated, flow.cells.count * sizeof(struct items_cell));
    estimated = prepare_add_sat(estimated, breaks.count * sizeof(struct break_point));
    estimated = prepare_add_sat(estimated, prefix.count * sizeof(double));
    estimated = prepare_add_sat(estimated, (trim_start.count + trim_end.count) * 4);
    estimated = prepare_add_sat(estimated, runs.values.count * sizeof(struct cached_run));
    estimated = prepare_add_sat(estimated, itemization.runs.count * sizeof(struct itemize_run));
    estimated = prepare_add_sat(estimated, run_payload_bytes);
    uint32_t estimated_heap_bytes = (uint32_t)(estimated < UINT32_MAX ? estimated : UINT32_MAX);
    struct prepared_core core = {
        .flow = flow,
        .styles = owned_styles,
        .bidi = merged,
        .breaks = breaks,
        .itemization = itemization,
        .runs = runs,
        .shape_failure = shape_failure,
        .default_base = resolved_default_base,
        .direction = settings.direction,
        .joining = settings.joining,
        .shaper_caps = shaper_caps,
        .all_breaks_prefix_exact = all_breaks_prefix_exact,
        .soft_breaks_prefix_exact = soft_breaks_prefix_exact,
        .plain_prefix_header = simple_header,
        .has_joining_runs = has_joining_runs,
        .has_negative_edges = has_negative_edges,
        .plain_measure = plain_measure,
        .estimated_heap_bytes = estimated_heap_bytes,
        .tab_size = settings.tab_size,
        .prefix = prefix,
        .trim_end = trim_end,
        .trim_start = trim_start,
        .metrics = metrics,
        .strut = strut,
        .rare = rare,
        .edit = edit,
    };
    out->core = BOX(core);
    out->settings = settings;
    out->filter = BREAK_FILTER_LAYOUT;
    return true;
}
