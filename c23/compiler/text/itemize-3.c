// text/engine/src/itemize.rs
#include "text.h"

// Defined in itemize-2.c; no header declares it.
bool itemize_same_metrics(const struct style_text_style *a, const struct style_text_style *b);

static bool itemize_fallback_runs(const struct items_flow *flow, const struct scripts *scripts,
                                  struct size_range cells, const struct grapheme_bounds *paragraph_bounds,
                                  struct itemize_run run, const struct style_text_style *style,
                                  struct shaper *shaper, struct work_parts_itemize_run *runs,
                                  struct work_work *work, struct layout_refusal *error);
static struct grapheme_bounds_size_pair itemize_run_boundaries(const struct grapheme_bounds *paragraph,
                                                               size_t start, struct slice text,
                                                               size_t scalars, struct work_work *work);

// The level of a cell that the given levels do not reach: the paragraph's base level.
static uint8_t itemize_level_at(struct u8_list levels, uint8_t base, size_t idx) {
    return idx < levels.count ? levels.at[idx] : base;
}

// The number of items of a sorted list that are at most `cut`, as `partition_point` gives.
static uint32_t itemize_partition_point(struct size_list v, size_t cut) {
    uint32_t low = 0, high = v.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (v.at[mid] <= cut)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

// itemize.rs:319-491
bool itemize_steps(const struct items_flow *flow, struct style_text_style_list styles,
                   const struct bidi_paragraph *bidi, const struct grapheme_bounds *bounds,
                   struct shaper *shaper, struct work_work *work, struct itemization *out,
                   struct layout_refusal *error) {
    struct scripts_size_pair scripted = itemize_scripts(flow, work);
    struct scripts scripts = scripted.first;
    size_t committed_through = scripted.second;
    struct itemize_edge_list edges = itemize_edges(flow, work);
    struct size_list splits = {};
    EACH (edge, edges) {
        if (edge->split)
            PUSH(&splits, edge->byte);
    }
    struct work_parts_itemize_inline_box boxes = work_parts_itemize_inline_box_default();
    struct size_option_list contexts = {};
    struct size_option active = {};
    EACH (edge, flow->edges) {
        size_t at = items_flow_index(flow, edge->bytes.start);
        work_grow_size_option(work, &contexts, active, at);
        const struct items_item_kind *kind = &edge->kind;
        switch (kind->kind) {
        case ITEMS_ITEM_KIND_INLINE_BOX_START: {
            size_t key = work_parts_itemize_inline_box_len(&boxes);
            struct inline_edge start_edge = {
                layout_unit_add_add(kind->inline_box_start.padding_start,
                                    kind->inline_box_start.border_start),
                kind->inline_box_start.margin_start,
            };
            work_parts_itemize_inline_box_push(
                &boxes, (struct itemize_inline_box){
                            .culled = kind->inline_box_start.paint_only,
                            .parent = active,
                            .node = kind->inline_box_start.node,
                            .align = kind->inline_box_start.vertical_align,
                            .style = edge->style,
                            .direction = kind->inline_box_start.direction,
                            .cells = {at, flow->cells.count},
                            .boundaries = {{!kind->inline_box_start.continuation, false}},
                            .edges = {{start_edge, {}}},
                        });
            active = (struct size_option){true, key};
            break;
        }
        case ITEMS_ITEM_KIND_INLINE_BOX_END: {
            if (active.some) {
                struct itemize_inline_box *bx = work_parts_itemize_inline_box_get_mut(&boxes, active.value);
                bx->cells.end = at;
                bx->boundaries.at[1] = true;
                bx->edges.at[1] = (struct inline_edge){
                    layout_unit_add_add(kind->inline_box_end.padding_end, kind->inline_box_end.border_end),
                    kind->inline_box_end.margin_end,
                };
                active = bx->parent;
            }
            break;
        }
        default:
            break;
        }
    }
    if (flow->edges.count)
        work_grow_size_option(work, &contexts, active, flow->cells.count);
    struct itemize_inline_box_list box_list = work_parts_itemize_inline_box_gather(boxes, work);
    if (!box_list.count)
        contexts = (struct size_option_list){};
    struct work_parts_itemize_run runs = work_parts_itemize_run_with_capacity(1);
    // Removed format characters belong to the surrounding shaping run. In
    // particular, a discretionary hyphen inside a joining word stays invisible.
    uint8_t preceding = bidi->base;
    struct u8_list levels = {};
    EACH (level, bidi->levels) {
        preceding = level->some ? level->value : preceding;
        PUSH(&levels, preceding);
    }
    size_t i = 0, split_at = 0;
    bool uniform_single = levels.count == 0 && styles.count == 1 && splits.count == 0;
    while (i < flow->cells.count) {
        size_t start = i;
        const struct items_cell *c = &flow->cells.at[i];
        size_t c_style = items_flow_style(flow, i);
        const struct style_text_style *style = &styles.at[c_style];
        struct bidi_level level = {itemize_level_at(levels, bidi->base, i)};
        i += 1;
        if (!itemize_special(*c) && uniform_single) {
            while (i < flow->cells.count) {
                size_t end = flow->cells.count < i + 256 ? flow->cells.count : i + 256;
                size_t special_at = i;
                while (special_at < end && !itemize_special(flow->cells.at[special_at]))
                    special_at++;
                if (special_at < end) {
                    i = special_at;
                    break;
                }
                i = end;
            }
        } else if (!itemize_special(*c)) {
            while (i < flow->cells.count) {
                const struct items_cell *next = &flow->cells.at[i];
                size_t next_byte = items_cell_byte(*next);
                while (split_at < splits.count && splits.at[split_at] < next_byte)
                    split_at++;
                if (itemize_special(*next) || itemize_level_at(levels, bidi->base, i) != level.value
                    || (items_flow_style(flow, i) != c_style
                        && !itemize_same_metrics(style, &styles.at[items_flow_style(flow, i)]))
                    || (split_at < splits.count && splits.at[split_at] == next_byte))
                    break;
                i++;
            }
        }
        struct itemize_run run = {
            .bytes = {items_cell_byte(*c), items_flow_byte(flow, i)},
            .level = level,
            .script = scripts_get(&scripts, start),
            .font = style->font.font,
            .style = c_style,
        };
        TRY(itemize_fallback_runs(flow, &scripts, (struct size_range){start, i}, bounds, run, style, shaper,
                                  &runs, work, error));
    }
    *out = (struct itemization){
        .runs = work_parts_itemize_run_gather(runs, work),
        .committed_through = committed_through,
        .edges = edges,
        .boxes = box_list,
        .contexts = contexts,
    };
    return true;
}

// The state of `fallback_runs` that its closure for one font adds segments with.
struct fallback_sink {
    struct work_parts_itemize_run *runs;
    struct itemize_run run;
    struct font_instance font;
    // A window's edge or an absorbed mark leaves two ranges of one face side by side.
    bool stitch_first;
};

// The closure `push_segment` of `fallback_runs`.
static void fallback_push_segment(struct fallback_sink *sink, struct size_range bytes,
                                  enum gen_script_script script) {
    bool stitch = sink->stitch_first;
    sink->stitch_first = false;
    if (stitch) {
        struct itemize_run *prev = work_parts_itemize_run_last_mut(sink->runs);
        if (prev && font_instance_equal(prev->font, sink->font) && prev->script == script) {
            prev->bytes.end = bytes.end;
            return;
        }
    }
    struct itemize_run segment = sink->run;
    segment.bytes = bytes;
    segment.font = sink->font;
    segment.script = script;
    work_parts_itemize_run_push(sink->runs, segment);
}

// itemize.rs:498-641
// Own the fallback cursor in the preparation task. A reply is read before the next target is
// posted, so only one window's reply is retained here. Coalesces font fallback across consecutive
// same-(style, level) script runs and splits each returned `(range, font)` back into
// uniform-script `Run`s.
static bool itemize_fallback_runs(const struct items_flow *flow, const struct scripts *scripts,
                                  struct size_range cells, const struct grapheme_bounds *paragraph_bounds,
                                  struct itemize_run run, const struct style_text_style *style,
                                  struct shaper *shaper, struct work_parts_itemize_run *runs,
                                  struct work_work *work, struct layout_refusal *error) {
    struct slice paragraph = shape_paragraph_as_str(&flow->text);
    struct slice text = slice_range(paragraph, run.bytes.start, run.bytes.end);
    size_t scalars = cells.end - cells.start;
    size_t host_limit = shaper->fallback_window_limit(shaper->self);
    size_t limit = host_limit < FALLBACK_BYTES_PER_POLL ? host_limit : FALLBACK_BYTES_PER_POLL;
    struct grapheme_bounds_size_pair bounds = {};
    bool has_bounds = false;
    if (text.length > limit) {
        bounds = itemize_run_boundaries(paragraph_bounds, run.bytes.start, text, scalars, work);
        has_bounds = true;
    }
    size_t cell_cursor = cells.start;
    size_t at = 0;
    while (at < text.length) {
        size_t target_end, next;
        if (text.length - at > limit) {
            size_t cut = bounds.second + at + limit;
            size_t last, after;
            if (bounds.first.kind == GRAPHEME_BOUNDS_EVERY_BYTE) {
                last = cut;
                after = cut + 1;
            } else {
                struct size_list v = bounds.first.explicit;
                uint32_t i = itemize_partition_point(v, cut);
                if (i == 0 || i >= v.count)
                    UNREACHABLE("grapheme boundary index out of range");
                last = v.at[i - 1];
                after = v.at[i];
            }
            size_t end = last - bounds.second;
            if (end == at) {
                // A grapheme can outgrow a window. Select its font using its
                // first scalar and keep the whole grapheme in that font.
                uint32_t scalar_end = at;
                next_code_point(text, &scalar_end);
                if (scalar_end - at > limit) {
                    *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF,
                                                     .leaf = LEAF_FAILURE_UNAVAILABLE};
                    return false;
                }
                size_t after_end = after - bounds.second;
                target_end = scalar_end;
                next = after_end < text.length ? after_end : text.length;
            } else {
                target_end = end;
                next = end;
            }
        } else {
            target_end = text.length;
            next = text.length;
        }
        struct size_range target = {run.bytes.start + at, run.bytes.start + target_end};
        struct size_range_font_instance_pair_list fonts =
            shaper->fallback_window(shaper->self, paragraph, target, &style->font, style->lang);
        if (fonts.count > 1 && !has_bounds) {
            bounds = itemize_run_boundaries(paragraph_bounds, run.bytes.start, text, scalars, work);
            has_bounds = true;
        }
        size_t consumed = 0;
        size_t start = at;
        EACH (f, fonts) {
            struct size_range range = f->first;
            if (!(range.start == consumed && range.start < range.end && range.end <= target_end - at
                  && slice_is_boundary(text, at + range.end)))
                panic(TEXT("invalid fallback range"));
            consumed = range.end;
            // A mark takes its base's face only as far as the next style or
            // bidi split, which can fall inside the paragraph's grapheme.
            size_t end;
            if (at + range.end == target_end) {
                end = next;
            } else if (has_bounds) {
                size_t ceil =
                    grapheme_bounds_ceil(&bounds.first, bounds.second + at + range.end) - bounds.second;
                end = ceil < next ? ceil : next;
            } else {
                end = at + range.end;
            }
            if (end <= start)
                continue;
            size_t abs_start = run.bytes.start + start;
            size_t abs_end = run.bytes.start + end;
            struct fallback_sink sink = {
                .runs = runs, .run = run, .font = f->second, .stitch_first = start != 0};
            size_t seg_start = abs_start;
            enum gen_script_script seg_script;
            if (scripts->kind == SCRIPTS_UNIFORM) {
                seg_script = scripts->uniform;
            } else {
                while (cell_cursor < cells.end && items_cell_byte(flow->cells.at[cell_cursor]) < abs_start)
                    cell_cursor++;
                seg_script = cell_cursor < cells.end ? scripts_get(scripts, cell_cursor) : run.script;
                while (cell_cursor < cells.end && items_cell_byte(flow->cells.at[cell_cursor]) < abs_end) {
                    size_t c_byte = items_cell_byte(flow->cells.at[cell_cursor]);
                    enum gen_script_script c_script = scripts_get(scripts, cell_cursor);
                    if (c_script != seg_script && c_byte > seg_start) {
                        fallback_push_segment(&sink, (struct size_range){seg_start, c_byte}, seg_script);
                        seg_start = c_byte;
                        seg_script = c_script;
                    } else if (c_byte == seg_start) {
                        seg_script = c_script;
                    }
                    cell_cursor++;
                }
            }
            if (seg_start < abs_end)
                fallback_push_segment(&sink, (struct size_range){seg_start, abs_end}, seg_script);
            start = end;
        }
        if (at + consumed != target_end)
            panic(format(
                "assertion `left == right` failed: font fallback left text uncovered\n  left: {}\n right: {}",
                at + consumed, target_end));
        at = next;
    }
    return true;
}

// itemize.rs:645-660
// A style or bidi split inside a grapheme starts a run with its own initial segmentation state.
// Other runs can use the paragraph's boundary table.
static struct grapheme_bounds_size_pair itemize_run_boundaries(const struct grapheme_bounds *paragraph,
                                                               size_t start, struct slice text,
                                                               size_t scalars, struct work_work *work) {
    if (grapheme_bounds_contains(paragraph, start))
        return (struct grapheme_bounds_size_pair){*paragraph, start};
    return (struct grapheme_bounds_size_pair){
        grapheme_boundary_steps_compact(text, scalars, (struct bool_option){}, work), 0};
}
