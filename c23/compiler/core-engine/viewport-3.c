// engine/core-engine/src/viewport.rs
#include "core-engine.h"

// The table of a scene side, which `publication_side` takes with the row.
static const struct side *row_table_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

static enum font_style viewport_font_style_of(uint8_t wire) {
    struct font_style_option font = font_style_from_wire(wire);
    return font.some ? font.value : FONT_STYLE_NORMAL;
}

// `TextAlign::from_wire(alignment - 1)`, where a zero alignment is the initial value.
static enum text_align viewport_text_align_of(uint8_t alignment) {
    struct text_align_option align =
        alignment ? text_align_from_wire(alignment - 1) : (struct text_align_option){};
    return align.some ? align.value : TEXT_ALIGN_START;
}

static enum text_overflow viewport_text_overflow_of(uint8_t wire) {
    struct text_overflow_option overflow = text_overflow_from_wire(wire);
    return overflow.some ? overflow.value : TEXT_OVERFLOW_CLIP;
}

static enum overflow_wrap viewport_overflow_wrap_of(uint8_t wire) {
    struct overflow_wrap_option wrap = overflow_wrap_from_wire(wire);
    return wrap.some ? wrap.value : OVERFLOW_WRAP_NORMAL;
}

static enum text_box_trim viewport_text_box_trim_of(struct typography_rows typography) {
    struct text_box_trim_option trim = text_box_trim_from_wire(typography_rows_text_box_trim(typography));
    return trim.some ? trim.value : TEXT_BOX_TRIM_NONE;
}

static enum text_box_edge viewport_text_box_edge_of(struct typography_rows typography) {
    struct text_box_edge_option edge = text_box_edge_from_wire(typography_rows_text_box_edge(typography));
    return edge.some ? edge.value : TEXT_BOX_EDGE_AUTO;
}

static enum writing_mode viewport_writing_mode_of(struct typography_rows typography) {
    struct writing_mode_option mode = writing_mode_from_wire(typography_rows_writing_mode(typography));
    return mode.some ? mode.value : WRITING_MODE_HORIZONTAL_TB;
}

static enum text_wrap_style viewport_text_wrap_style_of(uint8_t wire) {
    struct text_wrap_style_option style = text_wrap_style_from_wire(wire);
    return style.some ? style.value : TEXT_WRAP_STYLE_AUTO;
}

static enum white_space viewport_authored_white_space_of(uint8_t wire) {
    struct white_space_option white = white_space_from_wire(wire);
    return white.some ? white.value : WHITE_SPACE_NORMAL;
}

// viewport.rs:945-1075
struct f32_x3 viewport_measure_points(struct styled_platform *platform, const struct text_request *arg1) {
    const struct text_request *r = arg1;
    struct schema_text_text_style base = viewport_measure_style();
    struct paragraph plain = viewport_measure_paragraph(base);
    struct schema_text_text_style style = base;
    style.font_size = r->size;
    style.font_weight = r->weight;
    style.font_style = viewport_font_style_of(r->face.slant);
    style.font_family = r->face.family;
    style.font_variant_numeric = r->face.numeric;
    style.line_height = r->leading;
    style.letter_spacing = bits_float(r->typography.spacing);
    // An editor draws what a person types in the system's language.
    style.language = r->field ? (struct text_language){}
                              : text_language_from_bytes(language_bytes(r->typography.language));
    enum generated_direction direction =
        r->direction == VALUE_DIRECTION_RTL ? GENERATED_DIRECTION_RTL : GENERATED_DIRECTION_LTR;
    enum text_align alignment = text_align_physical(viewport_text_align_of(r->alignment), direction);
    enum hyphens hyphens = viewport_paragraph_hyphens(r->typography.hyphens);
    struct text_run_list runs = {};
    struct text_run single[1];
    if (!r->runs.count) {
        struct slice displayed = r->markdown ? carried_markdown_text(r->text) : r->text;
        single[0] = text_run_new(hyphens_shown(hyphens, displayed), style);
        runs = (struct text_run_list){.at = single, .count = 1};
    } else {
        EACH (run, r->runs) {
            struct schema_text_text_style run_style = base;
            run_style.font_size = run->size;
            run_style.font_weight = run->weight;
            run_style.font_style = viewport_font_style_of(run->face.slant);
            run_style.font_family = run->face.family;
            run_style.font_variant_numeric = run->face.numeric;
            run_style.line_height = run->leading.some ? run->leading : r->leading;
            run_style.letter_spacing = run->letter_spacing;
            run_style.language = text_language_from_bytes(language_bytes(run->language));
            PUSH(&runs, text_run_new(hyphens_shown(hyphens, run->text), run_style));
        }
    }
    struct paragraph paragraph = plain;
    paragraph.strut = style;
    paragraph.direction = direction;
    paragraph.text_align = alignment;
    paragraph.line_clamp = r->typography.clamp;
    if (r->typography.overflow)
        paragraph.text_overflow = viewport_text_overflow_of(r->typography.overflow);
    else if (r->text_overflow == 1)
        paragraph.text_overflow = TEXT_OVERFLOW_ELLIPSIS;
    else
        paragraph.text_overflow = plain.text_overflow;
    paragraph.overflow_wrap = viewport_overflow_wrap_of(r->typography.overflow_wrap);
    paragraph.text_box_trim = viewport_text_box_trim_of(r->typography);
    paragraph.text_box_edge = viewport_text_box_edge_of(r->typography);
    paragraph.writing_mode = viewport_writing_mode_of(r->typography);
    paragraph.text_wrap_style = viewport_text_wrap_style_of(r->typography.text_wrap_style);
    paragraph.hyphens = hyphens;
    enum white_space authored = r->typography.whitespace
                                    ? viewport_authored_white_space_of(r->typography.whitespace)
                                    : viewport_compact_white_space(r->white_space);
    paragraph.white_space = viewport_text_white_space(r->field, r->markdown, authored);
    struct axis_offer width = {AXIS_OFFER_MAX_CONTENT};
    if (r->min_content)
        width.kind = AXIS_OFFER_MIN_CONTENT;
    else if (isfinite(r->width)) {
        width.kind = AXIS_OFFER_DEFINITE;
        width.definite = r->width;
    }
    struct text_measure_request request = {
        .runs = runs,
        .paragraph = paragraph,
        .width = width,
        .height = {AXIS_OFFER_MAX_CONTENT},
    };
    struct scene_metrics m;
    if (r->single_line_field)
        m = platform->measure_single_line_field(platform->self, &request);
    else if (r->bare_field)
        m = platform->measure_bare_field(platform->self, &request);
    else if (r->field)
        m = platform->measure_field(platform->self, &request);
    else
        m = platform->measure(platform->self, &request);
    return (struct f32_x3){{m.width, m.height, m.baseline}};
}

// viewport.rs:1120-1125
void viewport_release_room_api_turn(struct api_turn_list *list) {
    (void)list;
}

// viewport.rs:1120-1125
void viewport_release_room_u64_refusal_reason_pair(struct u64_refusal_reason_pair_list *list) {
    (void)list;
}

// viewport.rs:1129-1135
struct model_refusal viewport_layout_refusal(enum layout_refusal_key key) {
    return (struct model_refusal){REASON_TABLE, layout_refusal_key_key(key), layout_refusal_key_fix(key)};
}

struct viewport_after_pair {
    bool (*first)(void *context);
    void *first_context;
    bool (*then)(void *context);
    void *then_context;
};

static bool viewport_after_both(void *context) {
    struct viewport_after_pair *pair = context;
    return pair->first(pair->first_context) && pair->then(pair->then_context);
}

// viewport.rs:1138-1146
struct pending_step viewport_after(bool (*first)(void *context), void *first_context,
                                   bool (*then)(void *context), void *then_context) {
    if (first && then)
        return (struct pending_step){
            viewport_after_both, BOX((struct viewport_after_pair){first, first_context, then, then_context})};
    if (first)
        return (struct pending_step){first, first_context};
    return (struct pending_step){then, then_context};
}

// viewport.rs:1151-1160
bool viewport_sample(struct api_viewport v, struct constraints_body_font_pair_option *out,
                     enum layout_refusal_key *error) {
    struct constraints_option space = constraints_from_points(v.width, v.height);
    if (!space.some) {
        *out = (struct constraints_body_font_pair_option){};
        return true;
    }
    struct body_font_option body = {};
    struct core_fault fault = {};
    if (body_font_at(v.font, &body, &fault)) {
        *out = body.some ? (struct constraints_body_font_pair_option){true, {space.value, body.value}}
                         : (struct constraints_body_font_pair_option){};
        return true;
    }
    if (fault.kind == CORE_FAULT_LAYOUT_REFUSED) {
        *error = fault.layout_refused;
        return false;
    }
    *out = (struct constraints_body_font_pair_option){};
    return true;
}

// The scroll extent of an overflowing owner, as `publish` gives it to the sides.
struct viewport_scroll_extent {
    uint32_t node;
    uint32_t dismissal;
    uint32_t report_axis;
    bool drags;
    uint8_t overscroll_y;
};

static void viewport_publish_extent(struct scene_sides *sides, const struct viewport_scroll_extent *scroll,
                                    float width, float height) {
    if (scroll->dismissal || scroll->report_axis || scroll->drags || scroll->overscroll_y || width > 0.f
        || height > 0.f) {
        struct scroll_extent row =
            scroll_extent_new(scroll->node, width, height, scroll->dismissal, scroll->report_axis);
#if EXACT_NATIVE
        row.drag_start = scroll->drags;
        row.overscroll_y = scroll->overscroll_y;
#endif
        publication_side(row_table_side(SCENE_TABLE_SCROLL_EXTENT), sides, &row);
    }
}

// The keyboard dismissal mode of a row, as the host numbers it.
static uint32_t viewport_dismissal_mode(void *context, struct slice name) {
    (void)context;
    if (slice_is(name, "on-drag"))
        return 1;
    if (slice_is(name, "interactive"))
        return 2;
    if (slice_is(name, "on-drag-with-accessory"))
        return 3;
    if (slice_is(name, "interactive-with-accessory"))
        return 4;
    return 0;
}

static float viewport_span(float owner, double travel) {
    return travel > 0. ? owner + (float)travel : 0.f;
}

static bool viewport_clipped(const struct computed_style *style, size_t axis) {
    return style && (style->overflow.at[axis] == 1 || style->overflow.at[axis] == 4);
}

// viewport.rs:1243-1399
bool viewport_publish_overflow(const struct core_plan_paint_reader *core, struct scene_sides *sides,
                               const struct host_row *host, bool clips, bool drags,
                               struct extended_option extended, const struct scene_node *item,
                               const struct computed_style *style, struct slice *error) {
    const struct text_node *row = &host->row;
    uint32_t node = host->node;
    float width = item->width, height = item->height;
    if ((item->flags & SCROLL_OWNERS) == 0) {
        // An overflow clip can have no scrollport. Its padding edge is
        // the inner edge of each painted border, even without travel.
        // Text paints its own ink. Module children live in the platform view tree.
        if (host->children.count || item->kind == SCENE_KIND_TEXT
            || (EXACT_NATIVE && item->kind == SCENE_KIND_NATIVE_VIEW)) {
            struct border_paint border = extended.some ? extended.value.border : (struct border_paint){};
            float top = bits_float(border.widths.at[0]);
            float right = bits_float(border.widths.at[1]);
            float bottom = bits_float(border.widths.at[2]);
            float left = bits_float(border.widths.at[3]);
            struct clip_rect clip = clip_rect_new(node, left, top, fmaxf(width - left - right, 0.f),
                                                  fmaxf(height - top - bottom, 0.f));
            publication_side(row_table_side(SCENE_TABLE_CLIP_RECT), sides, &clip);
        }
        return true;
    }
    uint32_t dismissal = 0;
    struct set *props = properties_properties_carried(&row->properties);
    const struct columns_value *mode =
        props ? props->get(props->self, GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE) : nullptr;
    if (mode && mode->kind == COLUMNS_VALUE_STR)
        dismissal = scene_delta_text_with_str_u32(&mode->str, viewport_dismissal_mode, nullptr);
    // A native offset is scalar. Send the same axis that will interpret it,
    // even when all travel comes from insets and the layout has no overflow.
    uint32_t report_axis;
    if ((item->flags & (SCROLLCHANGES | SCROLLCOMPLETION)) == 0)
        report_axis = 0;
    else if (extended.some && extended_horizontal_scroll(&extended.value)
             && !core_plan_paint_reader_list_total_count(core, row->id).some)
        report_axis = 1;
    else
        report_axis = 2;
    // A scrollport without travel can still stop a gesture from reaching its parent.
    uint8_t overscroll_y = extended.some ? extended_overscroll_y(&extended.value) : 0;
    struct viewport_scroll_extent scroll = {node, dismissal, report_axis, drags, overscroll_y};
    if (!clips || !host->children.count) {
        viewport_publish_extent(sides, &scroll, 0.f, 0.f);
        return true;
    }
    if (!row->layout.some) {
        *error = TEXT("missing scrollport layout");
        return false;
    }
    struct scroll_port p = layout_output_scroll_port(row->layout.value, extended);
    struct clip_rect port = clip_rect_new(node, p.left, p.top, p.width, p.height);
    publication_side(row_table_side(SCENE_TABLE_CLIP_RECT), sides, &port);
#if EXACT_SCROLL_CLIP || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    struct set *carried = properties_properties_carried(&row->properties);
    struct f64_option margin =
        carried ? carried_number(carried, GENERATED_PROP_ID_SCROLL_CLIP_MARGIN) : (struct f64_option){};
    float margin_px = margin.some ? (float)margin.value : 0.f;
    if (margin.some && margin_px > 0.f) {
        bool horizontal = extended.some && extended_horizontal_scroll(&extended.value);
        struct scroll_clip clip =
            scroll_clip_new(node, horizontal ? 0.f : margin_px, horizontal ? margin_px : 0.f);
        publication_side(row_table_side(SCENE_TABLE_SCROLL_CLIP), sides, &clip);
    }
#endif
    // A short document can be smaller than the owner. Filling the port
    // there would turn UIKit's adjusted insets into extra travel.
    // Zero lets the host infer horizontal travel from clipped descendants.
    float content_width = viewport_clipped(style, 0) ? width : viewport_span(width, p.horizontal_maximum);
    // Bound hidden overflow without stretching short content under native insets.
    float content_height =
        p.maximum > 0. && viewport_clipped(style, 1) ? height : viewport_span(height, p.maximum);
    viewport_publish_extent(sides, &scroll, content_width, content_height);
    // The host clamps the offset to its trailing edge. The request goes out once there is
    // something to scroll and then stays the same, so later content leaves the reader in place.
#if EXACT_NATIVE
    if (content_width > width && lists_scroll_opens_at_end(&row->properties)
        && !core_plan_paint_reader_list_total_count(core, row->id).some) {
        bool left = style && computed_style_scrolls_left(style);
        float end = left ? -FLT_MAX : FLT_MAX;
        struct scene_scroll_position position = scene_scroll_position_new(node, 1, end, 0.f);
        publication_side(row_table_side(SCENE_TABLE_SCROLL_POSITION), sides, &position);
    }
#endif
    return true;
}
