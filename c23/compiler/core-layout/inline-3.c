// engine/core-layout/src/inline.rs
#include "core-layout.h"

static struct slice inline_encode_glyph_lines(struct line_record_list records, float font_size_px,
                                              uint8_t default_decorations, struct slice source_text, bool rtl,
                                              struct run_presentation_list runs,
                                              const struct clamped_ellipsis *ellipsis);

// A layout unit as a pixel count.
static float glyph_layout_px(struct layout_unit value) {
    return (float)layout_unit_raw(value) / 64.0f;
}

// `f32::clamp` for a `low` that is not above `high`.
static float glyph_clamp(float x, float low, float high) {
    if (x < low)
        return low;
    if (x > high)
        return high;
    return x;
}

static uint16_t glyph_u16_or_zero(uint32_t value) {
    return value <= UINT16_MAX ? (uint16_t)value : 0;
}

static int32_t glyph_saturating_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    if (sum > INT32_MAX)
        return INT32_MAX;
    if (sum < INT32_MIN)
        return INT32_MIN;
    return (int32_t)sum;
}

// The size, colour and decorations of one EXGL run.
struct glyph_run_style {
    uint32_t size_bits;
    uint32_t color_rgba;
    uint8_t decorations;
};

// The `style_for` closure of the encoder: the run of a source position, found from the run of the
// previous position first.
struct glyph_run_lookup {
    struct run_presentation_list runs;
    size_t hint;
    struct glyph_run_style fallback;
    uint8_t default_decorations;
};

static bool glyph_run_has(const struct run_presentation *run, size_t source_start) {
    return source_start >= run->range.start && source_start < run->range.end;
}

// The first run that ends after `source_start`: `partition_point` of the runs, which are sorted.
static size_t glyph_run_partition(struct run_presentation_list runs, size_t source_start) {
    size_t low = 0;
    size_t high = runs.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (runs.at[mid].range.end <= source_start)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

static struct glyph_run_style glyph_style_for(struct glyph_run_lookup *lookup, size_t source_start) {
    struct run_presentation_list runs = lookup->runs;
    if (!(lookup->hint < runs.count && glyph_run_has(&runs.at[lookup->hint], source_start))) {
        if (lookup->hint + 1 < runs.count && glyph_run_has(&runs.at[lookup->hint + 1], source_start))
            lookup->hint++;
        else
            lookup->hint = glyph_run_partition(runs, source_start);
    }
    if (!(lookup->hint < runs.count && glyph_run_has(&runs.at[lookup->hint], source_start)))
        return lookup->fallback;
    const struct run_presentation *run = &runs.at[lookup->hint];
    uint8_t decorations = run->decorations != 0 ? run->decorations : lookup->default_decorations;
    return (struct glyph_run_style){float_bits(run->size), run->color_rgba, decorations};
}

static bool glyph_style_equal(struct glyph_run_style a, struct glyph_run_style b) {
    return a.size_bits == b.size_bits && a.color_rgba == b.color_rgba && a.decorations == b.decorations;
}

// `split_off_last` of a glyph slice: it removes the last glyph and returns it.
static const struct line_glyph *glyph_split_off_last(struct line_glyph_list *visible) {
    if (!visible->count)
        UNREACHABLE("split_off_last of an empty glyph slice");
    visible->count--;
    return &visible->at[visible->count];
}

// inline.rs:333-501
// Encode settled `LineRecord`s into a UTF-8 Base64 `EXGL` v3 glyph-line payload via the
// single-source `exact_scene::exgl` codec generated from `scene/tables/exgl.json` (`P11`, `P15`,
// `LLP 1236.000` D2).
static struct slice inline_encode_glyph_lines(struct line_record_list records, float font_size_px,
                                              uint8_t default_decorations, struct slice source_text, bool rtl,
                                              struct run_presentation_list runs,
                                              const struct clamped_ellipsis *ellipsis) {
    uint32_t default_size_bits = float_bits(font_size_px);
    struct glyph_run_style default_style = {default_size_bits, 0, default_decorations};
    struct glyph_run_lookup lookup = {runs, 0, default_style, default_decorations};
    size_t last_line_index = records.count ? records.count - 1 : 0;
    struct exgl_line_list lines = {};
    for (size_t line_idx = 0; line_idx < records.count; line_idx++) {
        const struct line_record *line = &records.at[line_idx];
        float origin_x = glyph_layout_px(line->origin.x);
        float origin_y = glyph_layout_px(line->origin.y);
        float baseline = glyph_layout_px(line->baseline);
        float used = glyph_layout_px(line->used);
        struct line_glyph_list visible = line->glyphs;
        float shift = 0.;
        const struct clamped_ellipsis *marker = line_idx == last_line_index ? ellipsis : nullptr;
        struct f32_option content_left = marker ? marker->content_left : (struct f32_option){};
        if (marker && content_left.some) {
            // Keep the glyph at the start edge even when it and the marker need clipping.
            // Positions, unlike advances, include the spacing between glyphs.
            float left = content_left.value;
            float start = rtl ? origin_x + used : origin_x;
            while (visible.count > 1 && used + marker->advance > marker->width) {
                if (rtl) {
                    visible = SUBLIST(visible, 1, visible.count);
                    used = fmaxf(start - glyph_layout_px(visible.at[0].position.x), 0.f);
                } else {
                    const struct line_glyph *edge = glyph_split_off_last(&visible);
                    used = fmaxf(glyph_layout_px(edge->position.x) - start, 0.f);
                }
            }
            float width = used + marker->advance;
            float x = rtl ? start - width : start;
            float end = left + fmaxf(marker->width - width, rtl ? -FLT_MAX : 0.f);
            origin_x = glyph_clamp(x, fminf(end, left), end);
            shift = origin_x - x;
        }
        struct exgl_run_list exgl_runs = {};
        uint32_t i = 0;
        while (i < visible.count) {
            uint32_t face = visible.at[i].face;
            struct glyph_run_style style =
                runs.count == 0 ? default_style : glyph_style_for(&lookup, visible.at[i].source.start);
            uint32_t end = i + 1;
            while (end < visible.count && visible.at[end].face == face
                   && (runs.count == 0
                       || glyph_style_equal(glyph_style_for(&lookup, visible.at[end].source.start), style)))
                end++;
            struct exgl_glyph_list glyphs = {};
            for (uint32_t k = i; k < end; k++) {
                const struct line_glyph *g = &visible.at[k];
                uint32_t source_start = g->source.start <= UINT32_MAX ? (uint32_t)g->source.start : 0;
                struct exgl_glyph glyph = {
                    .gid = glyph_u16_or_zero(g->glyph.id),
                    .x = glyph_layout_px(g->position.x) + g->glyph.x_offset,
                    .y = glyph_layout_px(g->position.y) - g->glyph.y_offset,
                    .advance = g->glyph.advance,
                    .source_start = source_start,
                    .source_end = g->source.end <= UINT32_MAX ? (uint32_t)g->source.end : source_start,
                };
                PUSH(&glyphs, glyph);
            }
            struct exgl_run run = {
                .face_index = face,
                .size_bits = style.size_bits,
                .color_rgba = style.color_rgba,
                .decorations = style.decorations,
                .glyphs = glyphs,
            };
            PUSH(&exgl_runs, run);
            i = end;
        }
        if (marker) {
            if (!content_left.some && marker->width > 0. && used + marker->advance > marker->width) {
                // Drop glyphs from the end, and the runs they empty, until the marker fits.
                while (exgl_runs.count) {
                    struct exgl_run *run = &exgl_runs.at[exgl_runs.count - 1];
                    while (POP(&run->glyphs)) {
                        const struct line_glyph *edge = glyph_split_off_last(&visible);
                        used = fmaxf(glyph_layout_px(edge->position.x) - origin_x, 0.f);
                        if (used + marker->advance <= marker->width)
                            goto trimmed;
                    }
                    (void)POP(&exgl_runs);
                }
trimmed:;
            }
            if (shift != 0.) {
                for (uint32_t r = 0; r < exgl_runs.count; r++)
                    for (uint32_t g = 0; g < exgl_runs.at[r].glyphs.count; g++)
                        exgl_runs.at[r].glyphs.at[g].x += shift;
            }
            float el_x = rtl ? origin_x : origin_x + used;
            used += marker->advance;
            uint32_t el_src =
                (uint32_t)(line->source.end < source_text.length ? line->source.end : source_text.length);
            struct exgl_glyph glyph = {
                .gid = marker->gid,
                .x = el_x + marker->x_offset,
                .y = origin_y + baseline - marker->y_offset,
                .advance = marker->advance,
                .source_start = el_src,
                .source_end = el_src,
            };
            struct exgl_run *edge = rtl ? FIRST(exgl_runs) : LAST(exgl_runs);
            if (edge && edge->face_index == marker->face && edge->size_bits == default_size_bits) {
                INSERT(&edge->glyphs, rtl ? 0 : edge->glyphs.count, glyph);
            } else {
                struct exgl_run run = {
                    .face_index = marker->face,
                    .size_bits = default_size_bits,
                    .color_rgba = 0,
                    .decorations = default_decorations,
                    .glyphs = LIST_OF(struct exgl_glyph_list, glyph),
                };
                INSERT(&exgl_runs, rtl ? 0 : exgl_runs.count, run);
            }
        }
        struct exgl_line out_line = {
            .origin_x = origin_x,
            .origin_y = origin_y,
            .baseline = baseline,
            .used = used,
            .height = glyph_layout_px(line->height),
            .runs = exgl_runs,
        };
        PUSH(&lines, out_line);
    }
    struct exgl_document doc = {
        .version = MAX_VERSION,
        .rtl = rtl,
        .source_text = source_text,
        .lines = lines,
    };
    return exgl_encode_base64(exgl_encode_v3(&doc));
}

// inline.rs:777-814
struct i32_option core_layout_driver_compute_tight_text_width(struct core_layout_driver *self,
                                                              struct slot_id id, int32_t max_width,
                                                              int32_t precision) {
    struct inline_state *inline_ = self->inline_;
    if (!inline_)
        return (struct i32_option){};
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta)
        return (struct i32_option){};
    if (meta->kind != LAYOUT_KIND_TEXT || driver_text_deref(&meta->text).length == 0
        || !core_layout_driver_is_tier2_text(self, meta->kind, meta->style))
        return (struct i32_option){};
    struct layout_unit max_w = layout_unit_from_raw(max_width < 0 ? 0 : max_width);
    struct layout_unit prec = layout_unit_from_raw(precision < 1 ? 1 : precision);
    enum types_direction direction =
        meta->style->direction == VALUE_DIRECTION_RTL ? TYPES_DIRECTION_RTL : TYPES_DIRECTION_LTR;
    struct lang lang = core_layout_driver_language(self, computed_style_typography(meta->style).language);
    struct style_text_style style = inline_text_style(meta->kind, meta->style, lang);
    struct items_items items = items_items_plain(driver_text_deref(&meta->text));
    struct lines_settings settings = lines_settings_default();
    settings.width = max_w;
    settings.direction = direction;
    struct prepared_prepared prepared = {};
    struct layout_refusal refusal = {};
    if (!prepared_prepared_new(&items, LIST_OF(struct style_text_style_list, style), settings,
                               inline_->shaper, &prepared, &refusal))
        return (struct i32_option){};
    struct layout_unit tight = {};
    struct tight_width_needs_shaper needs_shaper = {};
    if (!prepared_core_tight_width_exact(prepared.core, max_w, prec, inline_->shaper, &tight, &needs_shaper))
        return (struct i32_option){};
    return (struct i32_option){true, layout_unit_raw(tight)};
}

// The values of the closure of `encode_slot_glyph_lines` that the job's `with_lines` calls.
struct slot_glyph_read {
    struct core_layout_driver *self;
    const struct node_meta *meta;
    struct inline_state *inline_;
    struct slice source_text;
    struct run_presentation_list run_styles;
    float size;
    uint8_t default_decorations;
    bool rtl;
    size_t clamp_limit;
    bool single_line_ellipsis;
    float width;
    int32_t left;
    int32_t insets;
};

static struct slice slot_glyph_read_lines(void *context, struct line_record_list records) {
    struct slot_glyph_read *read = context;
    bool clamped_truncated = read->clamp_limit > 0 && records.count == read->clamp_limit
                             && records.at[records.count - 1].source.end < read->source_text.length;
    bool single_line_overflow = read->single_line_ellipsis && read->width > 0. && records.count == 1
                                && glyph_layout_px(records.at[0].used) > read->width;
    struct clamped_ellipsis ellipsis = {};
    bool has_ellipsis = false;
    if (clamped_truncated || single_line_overflow) {
        struct lang lang =
            core_layout_driver_language(read->self, computed_style_typography(read->meta->style).language);
        struct style_text_style style = inline_text_style(read->meta->kind, read->meta->style, lang);
        struct shape_input input = shaping_block_ellipsis(&style, read->inline_->env_revision);
        struct shape_request request = shape_input_request(&input);
        struct shaped_run run = read->inline_->shaper->shape(read->inline_->shaper->self, &request);
        if (run.glyphs.count) {
            const struct glyph *first = &run.glyphs.at[0];
            ellipsis = (struct clamped_ellipsis){
                .face = run.font.first,
                .gid = glyph_u16_or_zero(first->id),
                .advance = first->advance,
                .x_offset = first->x_offset,
                .y_offset = first->y_offset,
                .content_left = read->rtl || read->insets > 0
                                    ? (struct f32_option){true, (float)read->left / 64.0f}
                                    : (struct f32_option){},
                .width = read->width,
            };
            has_ellipsis = true;
        }
    }
    return inline_encode_glyph_lines(records, read->size, read->default_decorations, read->source_text,
                                     read->rtl, read->run_styles, has_ellipsis ? &ellipsis : nullptr);
}

// inline.rs:816-904
struct slice_option core_layout_driver_encode_slot_glyph_lines(struct core_layout_driver *self,
                                                               struct slot_id id, uint8_t extra_decorations) {
    struct inline_state *inline_ = self->inline_;
    if (!inline_)
        return (struct slice_option){};
    struct lines_id *found = slot_id_lines_id_map_get(inline_->lines, id);
    if (!found)
        return (struct slice_option){};
    struct lines_id lines_id = *found;
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta || !core_layout_driver_is_tier2_text(self, meta->kind, meta->style))
        return (struct slice_option){};
    struct owned_text_run_list *runs = slot_id_owned_text_run_list_map_get(self->text_runs, id);
    if (runs && !runs->count)
        runs = nullptr;
    if (meta->kind != LAYOUT_KIND_TEXT && !(meta->kind == LAYOUT_KIND_ABSENT_TEXT && runs))
        return (struct slice_option){};
    float size = font_size_points(points_font_size(meta->kind, meta->style));
    uint8_t default_decorations = computed_style_text_decoration_line(meta->style) | extra_decorations;
    bool rtl = meta->style->direction == VALUE_DIRECTION_RTL;
    struct run_presentation_list run_styles = {};
    struct slice source_text;
    if (runs) {
        struct builder owned_source = {};
        for (uint32_t r = 0; r < runs->count; r++) {
            const struct owned_text_run *run = &runs->at[r];
            size_t start = owned_source.length;
            put(&owned_source, run->text);
            struct run_presentation presentation = {
                .range = {start, owned_source.length},
                .size = run->size,
                .color_rgba = run->color_rgba,
                .decorations = run->decorations,
            };
            PUSH(&run_styles, presentation);
        }
        source_text = built(&owned_source);
    } else {
        uint8_t transform = computed_style_text_transform(meta->style);
        source_text = typography_apply_text_transform(driver_text_deref(&meta->text), transform);
    }
    struct typography_rows typo = computed_style_typography(meta->style);
    // The host cuts a line in its middle, and needs the whole text for that.
    if (typo.overflow == 2)
        return (struct slice_option){};
    size_t clamp_limit = typo.clamp;
    bool single_line_ellipsis =
        clamp_limit == 0 && typo.whitespace == 2 && meta->style->overflow.at[0] == 1 && typo.overflow == 1;
    int32_t left = 0;
    int32_t right = 0;
    if (meta->interior && meta->interior->kind == LAYOUT_INTERIOR_FIELD_INSETS) {
        right = meta->interior->field_insets.at[1];
        left = meta->interior->field_insets.at[3];
    }
    int32_t insets = glyph_saturating_add(left, right);
    int32_t content_width = (int32_t)((uint32_t)layout_unit_raw(meta->size.width) - (uint32_t)insets);
    float width = (float)(content_width > 0 ? content_width : 0) / 64.0f;
    struct slot_glyph_read read = {
        .self = self,
        .meta = meta,
        .inline_ = inline_,
        .source_text = source_text,
        .run_styles = run_styles,
        .size = size,
        .default_decorations = default_decorations,
        .rtl = rtl,
        .clamp_limit = clamp_limit,
        .single_line_ellipsis = single_line_ellipsis,
        .width = width,
        .left = left,
        .insets = insets,
    };
    struct layout_job *job = live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
    return (struct slice_option){true, layout_job_with_lines(job, lines_id, slot_glyph_read_lines, &read)};
}
