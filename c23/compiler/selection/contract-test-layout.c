// session/src/{state/layout,test_driver/layout}.rs
#include "contract-test.h"
#include "contract-test-collection.h"
#include "manifest.h"
#include "../base/file.h"
#include "../driver/driver.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-scroll.h"
#include "../core-engine/development-viewport.h"

// kernel/style/src/mono_text.rs. A collapsed space belongs to the run where
// the whitespace began, even when the next word uses another font size.
static struct builder *collapse_runs(struct text_run_list runs, enum white_space mode) {
    if (mode == WHITE_SPACE_PRE || mode == WHITE_SPACE_PRE_WRAP)
        return nullptr;
    bool seen = false, space = false, collapse = false;
    EACH (run, runs) {
        for (uint32_t i = 0; i < run->text.length; i++) {
            char c = run->text.at[i];
            if (c == '\t' || c == '\n' || c == '\r' || (c == ' ' && (space || !seen))) {
                collapse = true;
                break;
            }
            space = c == ' ';
            seen |= !space;
        }
        if (collapse)
            break;
    }
    if (!collapse && !space)
        return nullptr;
    struct builder *texts = allocate(sizeof(*texts) * runs.count);
    struct builder *pending = nullptr;
    uint32_t previous = NONE;
    bool line_break = false;
    for (uint32_t i = 0; i < runs.count; i++) {
        struct slice text = runs.at[i].text;
        for (uint32_t at = 0; at < text.length;) {
            uint32_t c = next_code_point(text, &at);
            if (mode == WHITE_SPACE_PRE_LINE && c == '\n') {
                put_byte(&texts[i], '\n');
                previous = NONE;
                pending = nullptr;
            } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                if (!pending)
                    pending = &texts[i];
                line_break |= c == '\n';
            } else {
                if (pending) {
                    bool beside_zwsp = line_break && (previous == 0x200b || c == 0x200b);
                    if (previous != NONE && !beside_zwsp)
                        put_byte(pending, ' ');
                    pending = nullptr;
                    line_break = false;
                }
                put_code_point(&texts[i], c);
                previous = c;
            }
        }
    }
    return texts;
}

struct mono_line {
    float width, above, below;
};

struct mono_lines {
    struct mono_line empty, current;
    uint32_t committed, max_lines;
    float max_width, grown, baseline, trailing, limit, word;
    bool breaks_words, has_word;
    struct f32_list advances;
};

static void push_line(struct mono_lines *lines) {
    struct mono_line current = lines->current;
    if (!lines->max_lines || lines->committed < lines->max_lines) {
        if (!lines->committed)
            lines->baseline = current.above;
        lines->max_width = fmaxf(lines->max_width, current.width);
        lines->grown += (current.above - lines->empty.above) + (current.below - lines->empty.below);
        lines->committed++;
    }
    lines->current = lines->empty;
    lines->trailing = 0;
}

static void wrap_before(struct mono_lines *lines, float width) {
    if (lines->current.width > 0 && lines->current.width + width > lines->limit) {
        lines->current.width -= lines->trailing;
        push_line(lines);
    }
    lines->trailing = 0;
}

static void flush_word(struct mono_lines *lines) {
    if (!lines->has_word)
        return;
    wrap_before(lines, lines->word);
    if (lines->breaks_words && lines->word > lines->limit) {
        EACH (advance, lines->advances) {
            if (lines->current.width > 0 && lines->current.width + *advance > lines->limit)
                push_line(lines);
            lines->current.width += *advance;
        }
    } else {
        lines->current.width += lines->word;
    }
    lines->word = 0;
    lines->has_word = false;
    lines->advances.count = 0;
}

static float line_height(const struct schema_text_text_style *style) {
    return style->line_height.some ? style->line_height.value : style->font_size * 1.2f;
}

static void inline_box(struct mono_lines *lines, const struct text_run *run) {
    struct inline_box box = run->inline_.value;
    flush_word(lines);
    wrap_before(lines, box.width);
    float above = box.height;
    switch (box.align) {
    case VERTICAL_ALIGN_BASELINE:
        break;
    case VERTICAL_ALIGN_MIDDLE:
        above = (box.height + run->style.font_size * 0.5f) / 2;
        break;
    case VERTICAL_ALIGN_TEXT_TOP:
        above = line_height(&run->style) * 0.8f;
        break;
    case VERTICAL_ALIGN_TEXT_BOTTOM:
        above -= line_height(&run->style) * (1 - 0.8f);
        break;
    }
    above += box.shift;
    lines->current.width += box.width;
    lines->current.above = fmaxf(lines->current.above, above);
    lines->current.below = fmaxf(lines->current.below, box.height - above);
}

static struct scene_metrics trimmed(const struct paragraph *p, struct scene_metrics metrics, float line) {
    if (p->text_box_trim == TEXT_BOX_TRIM_NONE)
        return metrics;
    float top = 0, bottom = 0;
    if (p->text_box_trim == TEXT_BOX_TRIM_TRIM_START || p->text_box_trim == TEXT_BOX_TRIM_TRIM_BOTH) {
        if (p->text_box_edge == TEXT_BOX_EDGE_CAP || p->text_box_edge == TEXT_BOX_EDGE_CAP_ALPHABETIC)
            top = metrics.baseline - 0.7f * p->strut.font_size;
        if (p->text_box_edge == TEXT_BOX_EDGE_EX || p->text_box_edge == TEXT_BOX_EDGE_EX_ALPHABETIC)
            top = metrics.baseline - 0.5f * p->strut.font_size;
    }
    if (text_box_trim_end(p->text_box_trim) && text_box_edge_under(p->text_box_edge) == UNDER_EDGE_ALPHABETIC)
        bottom = metrics.height - (metrics.height - line + line * 0.8f);
    if (isfinite(top) && isfinite(bottom)) {
        metrics.height = fmaxf(metrics.height - top - bottom, 0);
        metrics.baseline = fmaxf(metrics.baseline - top, 0);
    }
    return metrics;
}

struct scene_metrics contract_test_measure(void *, const struct text_measure_request *request) {
    const struct paragraph *p = &request->paragraph;
    struct builder *collapsed = collapse_runs(request->runs, p->white_space);
    float line = line_height(&p->strut), trim_line = line;
    EACH (run, request->runs) {
        if (!run->inline_.some)
            line = fmaxf(line, line_height(&run->style));
        trim_line = fmaxf(trim_line, line_height(&run->style));
    }
    float limit = INFINITY;
    if (p->white_space != WHITE_SPACE_NOWRAP && p->white_space != WHITE_SPACE_PRE) {
        if (request->width.kind == AXIS_OFFER_DEFINITE)
            limit = fmaxf(request->width.definite, 0);
        else if (request->width.kind == AXIS_OFFER_MIN_CONTENT)
            limit = 0;
    }
    struct mono_line empty = {.above = line * 0.8f, .below = line * (1 - 0.8f)};
    struct mono_lines lines = {.empty = empty,
                               .current = empty,
                               .max_lines = p->line_clamp,
                               .limit = limit,
                               .breaks_words = isfinite(limit) && p->overflow_wrap != OVERFLOW_WRAP_NORMAL
                                               && (request->width.kind != AXIS_OFFER_MIN_CONTENT
                                                   || p->overflow_wrap == OVERFLOW_WRAP_ANYWHERE)};
    bool any = false;
    for (uint32_t i = 0; i < request->runs.count; i++) {
        const struct text_run *run = &request->runs.at[i];
        if (run->inline_.some) {
            any = true;
            inline_box(&lines, run);
            continue;
        }
        struct slice text = collapsed ? built(&collapsed[i]) : run->text;
        float base = run->style.font_size * 0.6f + run->style.letter_spacing;
        for (uint32_t at = 0; at < text.length;) {
            any = true;
            float advance = base;
            if (!at)
                advance += run->edges.start;
            uint32_t c = next_code_point(text, &at);
            if (at == text.length)
                advance += run->edges.end;
            if (c == '\n') {
                flush_word(&lines);
                push_line(&lines);
            } else if (is_whitespace(c)) {
                flush_word(&lines);
                if (lines.current.width > 0) {
                    lines.current.width += advance;
                    lines.trailing += advance;
                }
            } else {
                lines.has_word = true;
                lines.word += advance;
                if (lines.breaks_words)
                    PUSH(&lines.advances, advance);
            }
        }
    }
    if (!any)
        return (struct scene_metrics){};
    flush_word(&lines);
    lines.current.width -= lines.trailing;
    push_line(&lines);
    struct scene_metrics metrics = {lines.max_width, line * (float)lines.committed + lines.grown,
                                    lines.baseline};
    return trimmed(p, metrics, trim_line);
}

struct measured_box {
    struct slice target;
    double x, y, width, height;
    struct f64_option baseline;
};

struct remembered_box {
    struct slice name;
    struct measured_box box;
};
LIST(contract_test_layouts, struct remembered_box);

struct box_operand {
    struct layout_box target;
    struct slice dimension;
    uint32_t node;
    double value;
};

static bool failed(struct slice *error, struct slice why) {
    *error = why;
    return false;
}

static bool resolve_node(struct contract_test *t, struct slice id, uint32_t *node, struct slice *error) {
    struct api_question q = {.kind = API_QUESTION_FIND, .find = {.test_id = id}};
    struct answered answer;
    enum verdict refusal;
    if (!core_engine_core_engine_sync(t->engine, q, &answer, &refusal) || answer.kind != ANSWERED_NODE)
        return failed(error, format("could not resolve test ID {:?}", id));
    if (!answer.node.some)
        return failed(error, format("no node has test ID {:?}", id));
    *node = answer.node.value;
    return true;
}

static bool read_box(const struct snapshot_snapshot *scene, struct u32_f64_x2_pair_list offsets,
                     const struct box_operand *input, struct measured_box *out, struct slice *error) {
    uint32_t node = input->node;
    struct f32_f32_f32_f32_tuple_option frame = snapshot_snapshot_window_frame(scene, node);
    if (!frame.some)
        return failed(error, format("{:?} has no layout box", input->target.live));
    if (snapshot_snapshot_navigation_covered(scene, node))
        return failed(error, format("{:?} is covered by another route", input->target.live));
    *out = (struct measured_box){.target = input->target.live,
                                 .x = frame.value.first,
                                 .y = frame.value.second,
                                 .width = frame.value.third,
                                 .height = frame.value.fourth};
    struct u32_option parent = snapshot_snapshot_parent(scene, node);
    while (parent.some) {
        EACH (offset, offsets) {
            if (offset->first == parent.value) {
                out->x -= offset->second.at[0];
                out->y -= offset->second.at[1];
                break;
            }
        }
        parent = snapshot_snapshot_parent(scene, parent.value);
    }
#if EXACT_TYPOGRAPHY
    if (u64_scene_text_slice_pair_map_get(scene->sides.texts, node)) {
        const struct scene_text_style_slice_pair *style =
            u64_scene_text_style_slice_pair_map_get(scene->sides.typography, node);
        if (style && style->first.baseline > 0)
            out->baseline = (struct f64_option){true, out->y + style->first.baseline};
    }
#endif
    return true;
}

static struct slice box_name(struct layout_box box) {
    if (box.kind == LAYOUT_BOX_LIVE)
        return format("{:?}", box.live);
    return format("the remembered `{}`", box.remembered);
}

static bool dimension(struct box_operand *input, const struct measured_box *box, struct slice *error) {
    struct slice key = input->dimension;
    if (slice_is(key, "width"))
        input->value = box->width;
    else if (slice_is(key, "height"))
        input->value = box->height;
    else if (slice_in(key, "x", "left"))
        input->value = box->x;
    else if (slice_in(key, "y", "top"))
        input->value = box->y;
    else if (slice_is(key, "right"))
        input->value = box->x + box->width;
    else if (slice_is(key, "bottom"))
        input->value = box->y + box->height;
    else if (slice_is(key, "centerX"))
        input->value = box->x + box->width / 2;
    else if (slice_is(key, "centerY"))
        input->value = box->y + box->height / 2;
    else if (slice_is(key, "baseline")) {
        if (!box->baseline.some) {
            struct slice why = format("{:?} has no reported text baseline", box->target);
            if (input->target.kind == LAYOUT_BOX_REMEMBERED)
                why = format("{}: {}", box_name(input->target), why);
            return failed(error, why);
        }
        input->value = box->baseline.value;
    } else {
        return failed(error, format("unknown layout measurement {:?}", key));
    }
    return true;
}

static bool measurable(struct contract_test *t, const struct box_operand *input, struct slice *error);

static bool read_live(struct contract_test *t, struct box_operand *inputs, unsigned count,
                      struct measured_box *remember, struct slice *error) {
    bool live = false;
    for (unsigned i = 0; i < count; i++) {
        if (inputs[i].target.kind == LAYOUT_BOX_LIVE) {
            TRY(resolve_node(t, inputs[i].target.live, &inputs[i].node, error));
            live = true;
        }
    }
    if (!live)
        return true;
    for (unsigned i = 0; i < count; i++)
        if (inputs[i].target.kind == LAYOUT_BOX_LIVE)
            TRY(measurable(t, &inputs[i], error));
    struct snapshot_snapshot scene;
    TRY(dev_read_scene(t->engine, &scene, error));
    struct u32_f64_x2_pair_list offsets = dev_scroll_offsets(t->engine);
    for (unsigned i = 0; i < count; i++) {
        if (inputs[i].target.kind != LAYOUT_BOX_LIVE)
            continue;
        struct measured_box box;
        TRY(read_box(&scene, offsets, &inputs[i], &box, error));
        if (remember)
            *remember = box;
        else
            TRY(dimension(&inputs[i], &box, error));
    }
    return true;
}

static bool drag_touch(struct contract_test *t, struct slice target, uint32_t node, uint32_t mount,
                       enum touch_phase phase, double x, double y,
                       double left, double top, struct slice *error) {
    struct api_event event = {
        .kind = API_EVENT_TOUCH,
        .touch = {.node = node,
                  .mount = mount,
                  .phase = phase,
                  .offset = {{x, y}},
                  .client = {{x + left, y + top}}},
    };
    enum verdict verdict = core_engine_core_engine_post(t->engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(t->engine);
    if (verdict != VERDICT_ACCEPTED) {
        struct slice name = phase == TOUCH_PHASE_DOWN ? TEXT("Down")
                            : phase == TOUCH_PHASE_MOVE ? TEXT("Move") : TEXT("Up");
        if (verdict == VERDICT_DROPPED || verdict == VERDICT_COMMIT_REFUSED) {
            PUSH(&t->result->assertions, {*t->active, format("touch {} refused on {:?}", name, target)});
            return false;
        }
        return failed(error, format("could not deliver touch {} to {:?}", name, target));
    }
    return contract_test_data_turn(t, error);
}

bool contract_test_drag(struct contract_test *t, const struct test_steps_step *step,
                        struct slice *error) {
    const typeof(step->drag) *drag = &step->drag;
    if (drag->to.some || drag->into.some || drag->mouse || drag->path.count || drag->during.count) {
        t->result->unknown = format("line {} requires a host for this drag", drag->span.line);
        return false;
    }

    struct api_question question = {.kind = API_QUESTION_FIND,
                                    .find = {.test_id = drag->target}};
    struct answered answer;
    enum verdict refusal;
    if (!core_engine_core_engine_sync(t->engine, question, &answer, &refusal)
        || answer.kind != ANSWERED_NODE)
        return failed(error, format("could not resolve drag target {:?}", drag->target));
    if (!answer.node.some) {
        PUSH(&t->result->assertions, {drag->span, format("the Contract test found no drag target {:?}", drag->target)});
        return false;
    }

    struct u32_option mount;
    if (!dev_pointer_mount(t->engine, answer.node.value, &mount, &refusal)) {
        if (refusal == VERDICT_DROPPED)
            PUSH(&t->result->assertions, {drag->span, format("drag target {:?} is unavailable", drag->target)});
        else
            *error = TEXT("the Contract test's drag was refused");
        return false;
    }
    if (!mount.some) {
        t->result->unknown =
            format("line {}: drag on {:?} needs a host, explicit pointer handlers or a local view drag",
                   drag->span.line, drag->target);
        return false;
    }

    struct box_operand input = {
        .target = {.kind = LAYOUT_BOX_LIVE, .live = drag->target},
    };
    input.node = answer.node.value;
    TRY(measurable(t, &input, error));
    struct snapshot_snapshot scene;
    TRY(dev_read_scene(t->engine, &scene, error));
    struct u32_f64_x2_pair_list offsets = dev_scroll_offsets(t->engine);
    struct measured_box box;
    TRY(read_box(&scene, offsets, &input, &box, error));
    double x = drag->from.some ? drag->from.value.first : box.width / 2.;
    double y = drag->from.some ? drag->from.value.second : box.height / 2.;
    double end_x = x + drag->dx, end_y = y + drag->dy;
    if (!isfinite(x) || !isfinite(y) || !isfinite(end_x) || !isfinite(end_y))
        return failed(error, TEXT("drag coordinates must be finite"));

    struct f64_option delays[] = {drag->press, drag->over, drag->hold};
    for (unsigned i = 0; i < 3; i++)
        if (delays[i].some && (!isfinite(delays[i].value) || delays[i].value < 0))
            return failed(error, TEXT("drag durations must be finite and nonnegative"));
    TRY(drag_touch(t, drag->target, input.node, mount.value, TOUCH_PHASE_DOWN, x, y, box.x, box.y, error));
    for (unsigned i = 0; i < 2; i++)
        if (delays[i].some)
            TRY(contract_test_advance(t, delays[i].value, error));
    TRY(drag_touch(t, drag->target, input.node, mount.value, TOUCH_PHASE_MOVE, end_x, end_y, box.x, box.y, error));
    if (drag->hold.some)
        TRY(contract_test_advance(t, drag->hold.value, error));
    return drag_touch(t, drag->target, input.node, mount.value, TOUCH_PHASE_UP, end_x, end_y,
                      box.x, box.y, error);
}

static bool read_saved(struct contract_test *t, struct box_operand *input, struct slice *error) {
    if (input->target.kind == LAYOUT_BOX_LIVE)
        return true;
    if (t->layouts) {
        EACH_BACK (saved, *t->layouts) {
            if (slice_equal(saved->name, input->target.remembered))
                return dimension(input, &saved->box, error);
        }
    }
    return failed(error, TEXT("the layout measurement is incomplete"));
}

bool contract_test_layout(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    if (step->kind == TEST_STEPS_STEP_REMEMBER_LAYOUT) {
        struct remembered_box saved = {.name = step->remember_layout.name};
        struct box_operand live = {.target = {.kind = LAYOUT_BOX_LIVE, .live = step->remember_layout.target}};
        TRY(read_live(t, &live, 1, &saved.box, error));
        if (!t->layouts)
            t->layouts = NEW(struct contract_test_layouts);
        PUSH(t->layouts, saved);
        return true;
    }
    const typeof(step->expect_layout) *check = &step->expect_layout;
    const struct layout_operand *value = &check->value;
    struct box_operand inputs[2] = {{check->target, check->dimension, 0, 0}};
    bool gap = value->kind == LAYOUT_OPERAND_BOX_MEASURE;
    if (gap) {
        inputs[1].target = value->box_measure.target;
        inputs[1].dimension = value->box_measure.dimension;
    }
    TRY(read_live(t, inputs, gap ? 2 : 1, nullptr, error));
    TRY(read_saved(t, &inputs[0], error));
    if (gap)
        TRY(read_saved(t, &inputs[1], error));
    // Keep small offsets independent of the magnitude of either coordinate.
    double actual = gap ? inputs[0].value - inputs[1].value : inputs[0].value;
    double expected =
        gap ? (value->box_measure.offset.some ? value->box_measure.offset.value : 0) : value->points;
    double tolerance = check->tolerance.some ? check->tolerance.value : 0;
    struct slice sign;
    switch (check->comparison) {
    case STATE_COMPARISON_EQUAL:
        if (expected >= actual - tolerance && expected <= actual + tolerance)
            return true;
        sign = TEXT("==");
        break;
    case STATE_COMPARISON_AT_LEAST:
        if (actual + tolerance >= expected)
            return true;
        sign = TEXT(">=");
        break;
    case STATE_COMPARISON_AT_MOST:
        if (actual - tolerance <= expected)
            return true;
        sign = TEXT("<=");
        break;
    default:
        return failed(error, TEXT("layout requires a numeric comparison"));
    }
    struct slice left = format("{} {}", box_name(check->target), check->dimension);
    if (gap)
        left = format("the gap from {} {} to {}", box_name(inputs[1].target), inputs[1].dimension, left);
    return failed(error, format("expected {} {} {} within {} points, measured {}", left, sign, expected,
                                tolerance, actual));
}

// engine/core-engine/src/development/unlaid.rs. A fixed clipping ancestor
// isolates its content unless the content can change a sibling's baseline.
struct surroundings {
    struct core_engine_core_engine *engine;
    const struct core_session *core;
    struct reader_projection reader;
    struct slot_id measured;
    struct slot_id_set above;
};

static bool collect_ancestor(void *context, struct slot_id id) {
    slot_id_set_add(context, id);
    return false;
}

static bool aligns_baseline(void *context, struct slot_id id) {
    const struct surroundings *s = context;
    const struct computed_style *style = core_session_computed_style(s->core, id);
    return style && (style->align == VALUE_ALIGN_BASELINE || style->align_self == 8);
}

static bool fixed_box(void *context, struct slot_id id) {
    const struct surroundings *s = context;
    const struct computed_style *style = core_session_computed_style(s->core, id);
    if (!style || style->width.kind != VALUE_STYLE_VALUE_LENGTH
        || style->height.kind != VALUE_STYLE_VALUE_LENGTH)
        return false;
    for (uint32_t i = 0; i < 2; i++)
        if (style->overflow.at[i] < 1 || style->overflow.at[i] > 3)
            return false;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&s->engine->view.sites, s->core, id);
    if (!site.some || site.value.second.declaration >= s->engine->plan->nodes.count)
        return false;
    const struct nodes_row *node = &s->engine->plan->nodes.at[site.value.second.declaration];
    EACH (binding, sites_node_bindings(s->engine->plan, node)) {
        struct generated_style_id_option style_id = bindings_row_style_id(*binding);
        if (!style_id.some)
            continue;
        switch (style_id.value) {
        case GENERATED_STYLE_ID_POSITION_TYPE:
        case GENERATED_STYLE_ID_MIN_WIDTH:
        case GENERATED_STYLE_ID_MIN_HEIGHT:
        case GENERATED_STYLE_ID_MAX_WIDTH:
        case GENERATED_STYLE_ID_MAX_HEIGHT:
        case GENERATED_STYLE_ID_FLEX_GROW:
        case GENERATED_STYLE_ID_FLEX_SHRINK:
        case GENERATED_STYLE_ID_FLEX_BASIS:
        case GENERATED_STYLE_ID_ALIGN_SELF:
            return false;
        default:
            break;
        }
    }
    return !reader_projection_ancestor(&s->reader, id, aligns_baseline, context).some;
}

static bool reaches(struct surroundings *s, const struct text_node *row) {
    if (!row->layout.some || !row->layout.value.parent.some)
        return true;
    struct slot_id_option edge =
        reader_projection_ancestor(&s->reader, row->layout.value.parent.value, fixed_box, s);
    return !edge.some || (!slot_id_equal(edge.value, s->measured) && slot_id_set_has(s->above, edge.value));
}

static struct slice style_name(enum generated_style_id style) {
    struct slice name = slice_trim_start_of(generated_style_id_name(style), TEXT("_"));
    return format("`{}`", slice_replace(name, TEXT("_"), TEXT("-")));
}

static struct slice with_places(const struct source_map *map, struct slice text,
                                struct generated_style_id_option style, struct u32_set declarations) {
    if (!map || !map->sites || !map->sources || !map->sources->paths.count)
        return text;
    struct slice_list paths = map->sources->paths;
    struct slice_option directory = path_parent(paths.at[0]);
    struct slice_u32_pair_set places = {};
    EACH (id, declarations) {
        if (*id >= map->sites->nodes.count)
            continue;
        const struct node_site *node = &map->sites->nodes.at[*id];
        struct syntax_span span = node->span;
        if (style.some) {
            EACH (row, node->rows) {
                if (row->first == style.value) {
                    const struct sites_written *written = sites_origin_written(&row->second);
                    if (written)
                        span = written->span;
                    break;
                }
            }
        }
        if (span.source_id >= paths.count || !span.line)
            continue;
        struct slice file = paths.at[span.source_id];
        if (directory.some) {
            struct slice_option relative = path_strip_prefix(file, directory.value);
            if (relative.some)
                file = relative.value;
        }
        slice_u32_pair_set_add(&places, (struct slice_u32_pair){file, span.line});
    }
    struct slice_list labels = {};
    EACH (place, places)
        PUSH(&labels, format("{}:{}", place->first, place->second));
    return labels.count ? format("{} ({})", text, slice_join(labels, TEXT(", "))) : text;
}

static bool unknown(struct contract_test *t, struct slice target, struct slice name, bool unread,
                    struct slice *error) {
    t->unknown = true;
    struct slice why = unread ? TEXT("the core cannot read its value") : TEXT("only a host applies it");
    return failed(
        error, format("{} can change this layout, and {}. Measure {:?} in a browser with `exact test web`.",
                      name, why, target));
}

static bool measurable(struct contract_test *t, const struct box_operand *input, struct slice *error) {
    struct core_engine_core_engine *engine = t->engine;
    const struct dev_state *dev = engine->inspect.dev;
    if (!dev || !dev->authored || !engine->session.some)
        return true;
    struct state_session *session = &engine->session.value;
    struct surroundings s = {
        .engine = engine, .core = state_session_core(session), .reader = state_session_reader(session)};
    struct slot_id_option measured = reader_projection_resolve(&s.reader, input->node);
    if (!measured.some)
        return true;
    s.measured = measured.value;
    reader_projection_ancestor(&s.reader, s.measured, collect_ancestor, &s.above);
    struct text_node_slot_id_list_pair_core_fault_result_list mounted =
        reader_projection_preorder(&s.reader, engine->view.sites.roots);
    EACH (item, dev->unlaid) {
        if (!item->nodes.count)
            return unknown(t, input->target.live, item->text, false, error);
        EACH (entry, mounted) {
            if (!entry->ok)
                continue;
            const struct text_node *row = &entry->value.first;
            struct scene_kind_sites_site_pair_option site =
                publication_sites_site(&engine->view.sites, s.core, row->id);
            if (site.some && u32_set_has(item->nodes, site.value.second.declaration) && reaches(&s, row))
                return unknown(t, input->target.live, item->text, false, error);
        }
    }
    if (dev->map) {
        EACH (entry, mounted) {
            if (!entry->ok)
                continue;
            const struct text_node *row = &entry->value.first;
            const struct set *set = properties_properties_carried(&row->properties);
            struct scene_kind_sites_site_pair_option site =
                publication_sites_site(&engine->view.sites, s.core, row->id);
            if (!set || !site.some)
                continue;
            EACH (style, GENERATED_STYLE_ID_ALL) {
                if (set->get(set->self, AUTHORED_UNREAD | (uint16_t)*style)
                    && generated_style_id_affects_layout(*style)) {
                    if (reaches(&s, row)) {
                        struct u32_set nodes = {};
                        u32_set_add(&nodes, site.value.second.declaration);
                        struct generated_style_id_option key = {true, *style};
                        struct slice name = with_places(dev->map, style_name(*style), key, nodes);
                        return unknown(t, input->target.live, name, true, error);
                    }
                    break;
                }
            }
        }
    }
    return true;
}

struct located_key {
    struct admission_site site;
    struct slice key, written;
};
LIST(located_keys, struct located_key);

struct admission_places {
    const struct plan *plan;
    struct located_keys sites;
};

static void record_site(void *context, struct admission_site site, struct slice key) {
    bool package_site = site.kind == ADMISSION_SITE_MODULE_SOURCE || site.kind == ADMISSION_SITE_SEND
                        || site.kind == ADMISSION_SITE_RESOURCE;
    if (!package_site && !authored_inert(key))
        return;
    struct admission_places *places = context;
    struct slice written = key;
    if (slice_ends(key, TEXT("style-binding.computed"))
        && (site.kind == ADMISSION_SITE_BINDING || site.kind == ADMISSION_SITE_NODE_BINDING)) {
        uint32_t binding = site.kind == ADMISSION_SITE_BINDING ? site.binding : site.node_binding.second;
        struct generated_style_id_option style = bindings_row_style_id(plan_binding(places->plan, binding));
        if (style.some)
            written = format("style.{}", generated_style_id_name(style.value));
    }
    PUSH(&places->sites, {site, key, written});
}

struct package_call {
    struct str_id source;
    struct admission_site_set sites;
};
LIST(package_calls, struct package_call);

static bool package_call_source(const struct plan *plan, struct admission_site site, struct str_id *out) {
    struct str_id source;
    switch (site.kind) {
    case ADMISSION_SITE_MODULE_SOURCE:
        source = site.module_source;
        break;
    case ADMISSION_SITE_SEND:
        source = site.send;
        break;
    case ADMISSION_SITE_RESOURCE:
        if (site.resource >= plan->resources.count)
            return false;
        source = plan->resources.at[site.resource].source;
        break;
    default:
        return false;
    }
    *out = source;
    return true;
}

static const struct modules_row *package_call_module(const struct plan *plan, struct str_id source) {
    for (uint32_t i = 0; i < plan->modules.count; i++) {
        const struct modules_row *module = &plan->modules.at[i];
        if (module->source < plan->sources.count
            && slice_equal(plan_str(plan, plan->sources.at[module->source].name), plan_str(plan, source)))
            return module;
    }
    return nullptr;
}

static struct slice package_call_places(const struct source_map *map, const struct plan *plan,
                                        struct admission_site_set sites, struct slice text) {
    if (!map)
        return text;
    struct slice_u32_pair_set places = {};
    EACH (site, sites) {
        struct slice_syntax_span_pair_option source = source_map_admission_source(map, plan, *site);
        if (source.some && source.value.second.line)
            slice_u32_pair_set_add(&places, (struct slice_u32_pair){source.value.first,
                                                                   source.value.second.line});
    }
    struct slice_list labels = {};
    EACH (place, places)
        PUSH(&labels, format("{}:{}", place->first, place->second));
    return labels.count ? format("{} ({})", text, slice_join(labels, TEXT(", "))) : text;
}

static struct support_lower_option lookup(void *context, struct slice key) {
    return core_plan_links_lookup(*(struct core_plan_links *)context, key);
}

static struct generated_style_id_option key_style(struct slice key) {
    if (slice_starts(key, TEXT("value.")))
        key = slice_from(key, TEXT("value.").length);
    if (!slice_starts(key, TEXT("style.")))
        return (struct generated_style_id_option){};
    return generated_style_id_from_name(slice_from(key, TEXT("style.").length));
}

static void ignored_declarations(const struct contract_test *t, struct slice key, struct slice written,
                                 struct located_keys sites, struct unlaid_list *out) {
    const struct plan *plan = t->plan;
    struct generated_style_id_option style = key_style(key);
    struct unlaid ignored = {};
    struct u32_set bindings = {};
    EACH (located, sites) {
        if (!slice_equal(located->key, key) || !slice_equal(located->written, written))
            continue;
        struct admission_site site = located->site;
        if (site.kind == ADMISSION_SITE_NODE)
            u32_set_add(&ignored.nodes, site.node);
        if (site.kind == ADMISSION_SITE_NODE_BINDING)
            u32_set_add(&ignored.nodes, site.node_binding.first);
        if (site.kind == ADMISSION_SITE_BINDING)
            u32_set_add(&bindings, site.binding);
    }
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        for (uint32_t j = 0; j < node->bindings.len; j++) {
            uint32_t b = node->bindings.start + j;
            if (u32_set_has(bindings, b)
                || (style.some && bindings_row_is_style(plan_binding(plan, b), style.value)))
                u32_set_add(&ignored.nodes, i);
        }
    }
    style = key_style(written);
    ignored.text = style.some                         ? style_name(style.value)
                   : slice_starts(key, TEXT("list.")) ? TEXT("`list`")
                                                      : format("a construct that Exact names `{}`", key);
    ignored.text = with_places(t->map, ignored.text, style, ignored.nodes);
    PUSH(out, ignored);
}

bool session_model_admit(const struct plan *plan, const struct source_map *map,
                         struct core_plan_links links, struct slice *reason, struct slice *error) {
    *reason = (struct slice){};
    struct vm_admission admission = {};
    struct code_scan scan = {};
    struct admission_places places = {.plan = plan};
    TRY(admission_support_inspect_selected((struct plan_view){.plan = plan}, lookup, &links,
                                           core_plan_links_admission_host(links), &scan, links,
                                           record_site, &places, &admission, error));
    if (!admission.missing.count)
        return true;
    struct contract_test t = {.plan = plan, .map = map};
    struct slice_list names = {};
    struct package_calls calls = {};
    EACH (entry, admission.missing) {
        bool called = false;
        EACH (located, places.sites) {
            if (!slice_equal(located->key, entry->key))
                continue;
            struct str_id source;
            if (!package_call_source(plan, located->site, &source) || !package_call_module(plan, source))
                continue;
            called = true;
            bool found = false;
            EACH (call, calls) {
                if (slice_equal(plan_str(plan, call->source), plan_str(plan, source))) {
                    admission_site_set_add(&call->sites, located->site);
                    found = true;
                    break;
                }
            }
            if (!found) {
                struct package_call call = {.source = source};
                admission_site_set_add(&call.sites, located->site);
                PUSH(&calls, call);
            }
        }
        if (called)
            continue;
        struct slice_set written = {};
        EACH (site, places.sites)
            if (slice_equal(site->key, entry->key))
                slice_set_add(&written, site->written);
        if (!written.count)
            slice_set_add(&written, entry->key);
        EACH (name, written) {
            struct unlaid_list items = {};
            ignored_declarations(&t, entry->key, *name, places.sites, &items);
            EACH (item, items)
                PUSH(&names, item->text);
        }
    }
    EACH (call, calls) {
        const struct modules_row *module = package_call_module(plan, call->source);
        if (!module)
            continue;
        struct slice text = format("the call to `{}` from `{}`", plan_str(plan, module->declared),
                                   plan_str(plan, module->package));
        PUSH(&names, package_call_places(map, plan, call->sites, text));
    }
    *reason = format("{}.", slice_join(names, TEXT(", ")));
    return true;
}

static void ignored_boxes(const struct contract_test *t, struct slice key, struct located_keys sites,
                          struct unlaid_list *out) {
    struct generated_style_id_option style = key_style(key);
    bool computed = slice_ends(key, TEXT("style-binding.computed"));
    bool list = slice_starts(key, TEXT("list.")) && authored_inert(key);
    if (!(style.some && generated_style_id_affects_layout(style.value)) && !slice_starts(key, TEXT("layout."))
        && !list && !computed && !slice_is(key, "style-binding.duplicate-computed"))
        return;
    struct slice_set names = {};
    EACH (located, sites)
        if (slice_equal(located->key, key))
            slice_set_add(&names, located->written);
    if (!names.count)
        slice_set_add(&names, key);
    EACH (name, names)
        ignored_declarations(t, key, *name, sites, out);
}

static struct core_plan_links test_links(const struct plan *plan, enum metrics_column column, bool authored) {
    struct core_plan_links links = development_dynamic_window(column, false);
    links.property_mask = (links.property_mask & ~TABS) | panels_tabs(plan) | IMAGES | IMAGE_ERRORS;
    links = core_plan_links_with_orientationlock(links, true);
    links = core_plan_links_with_wakelock(links, true);
    if (links.regions.some)
        links.regions.value.hostless_lists = lists_uses_window(plan);
    struct column_link *columns = BOX(*links.columns);
    columns->lenient = true;
    columns->authored = authored;
    links.columns = columns;
    if (column == METRICS_COLUMN_WEB) {
        struct native_tables *native = BOX(NATIVE_TABLES_PREVIEW);
        native->unpainted = true;
        links.native = native;
    } else {
        links.native = &NATIVE_TABLES_UIKIT_TEST;
    }
    return links;
}

bool contract_test_layout_prepare(struct contract_test *t, struct core_plan_links *links,
                                  struct unlaid_list *unlaid, struct slice *error) {
    const struct plan *plan = t->plan;
    const struct sources_sources *sources = t->map ? t->map->sources : nullptr;
    struct json manifest = sources && sources->manifest.some ? sources->manifest.value.json : (struct json){};
    struct slice writer;
    TRY(select_clipboard_writer(plan, manifest, &writer, error));
    bool hides = false;
    EACH (binding, plan->bindings)
        hides |= visibility_declaration(*binding);
    // Choose a strict model before allowing host-only constructs. Record
    // exactly the boxes a lenient launch cannot measure with that model.
    struct vm_admission strict[2] = {};
    struct admission_places places[2] = {{.plan = plan}, {.plan = plan}};
    for (unsigned attempt = 0; attempt < 4; attempt++) {
        unsigned ios = attempt & 1;
        bool ignoring = attempt >= 2;
        struct core_plan_links candidate =
            test_links(plan, ios ? METRICS_COLUMN_IOS : METRICS_COLUMN_WEB, ignoring);
        if (t->collection && t->collection->account && candidate.data)
            candidate.data = BOX(source_links_with_accounts(candidate.data));
        candidate = core_plan_links_with_clipboard_writer(candidate, slice_is(writer, "1"));
        struct code_scan scan = {};
        struct vm_admission admission = {};
        struct slice reason = {};
        if (!admission_support_inspect_selected((struct plan_view){.plan = plan}, lookup, &candidate,
                                                core_plan_links_admission_host(candidate), &scan, candidate,
                                                record_site, &places[ios], &admission, &reason)
            || !admission_support_require_supported(&admission, &reason)) {
            if (!ignoring)
                strict[ios] = admission;
            if (attempt == 3)
                return failed(error, reason);
            continue;
        }
        if (ignoring) {
            EACH (entry, strict[ios].missing)
                ignored_boxes(t, entry->key, places[ios].sites, unlaid);
        }
        if (hides) {
            struct column_link *columns = BOX(*candidate.columns);
            columns->authored = true;
            candidate.columns = columns;
        }
        *links = candidate;
        return true;
    }
    UNREACHABLE("layout admission");
}
