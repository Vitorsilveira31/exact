// engine/core-link/src/style.rs
#include "core-link.h"

static struct computed_declaration_option style_decl_set_option(struct value_style_value_option set) {
    if (!set.some)
        return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_SET, .set = set.value}};
}

static struct computed_declaration_option style_decl_paint(struct paint_op op) {
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_PAINT, .paint = op}};
}

static struct computed_declaration_option style_decl_clear(void) {
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_CLEAR}};
}

static bool style_value_is_none(const struct plan_value *value) {
    return value->kind == PLAN_VALUE_OPTION && !value->option;
}

// The `Rotate` row of `set`.
static struct computed_declaration_option style_set_rotate(struct bindings_row binding,
                                                           const struct plan_value *value) {
    struct f32_x3_f32_pair_option rotation = paint_rotation(value);
    if (!rotation.some)
        return (struct computed_declaration_option){};
    if (style_unsets(binding.id, value))
        return style_decl_paint(paint_op_clear_rotation());
    const float *axis = rotation.value.first.at;
    struct u32_x3 bits = {{float_bits(axis[0]), float_bits(axis[1]), float_bits(axis[2])}};
    return style_decl_paint(paint_op_rotation(bits, float_bits(rotation.value.second)));
}

// The `Transition` and `LayoutTransition` rows of `set`.
static struct computed_declaration_option style_set_transition(const struct plan *plan,
                                                               struct bindings_row binding,
                                                               const struct plan_value *value,
                                                               enum generated_style_id id) {
    struct slice_option text = presentation_transition_text(value);
    if (!text.some)
        return (struct computed_declaration_option){};
    if (slice_is(text.value, "none"))
        return style_decl_paint(paint_op_skip_transition(id == GENERATED_STYLE_ID_LAYOUT_TRANSITION));
    if (id == GENERATED_STYLE_ID_TRANSITION)
        return presentation_css_declaration(plan, binding, value);
    struct f32_option duration = presentation_layout_duration(text.value);
    if (!duration.some)
        return style_decl_clear();
    return style_decl_paint(paint_op_layout_duration(float_bits(duration.value)));
}

// The `GridColumn` and `GridRow` rows of `set`.
static struct computed_declaration_option style_set_grid_placement(struct bindings_row binding,
                                                                   const struct plan_value *value) {
    if (style_value_is_none(value) || style_unsets(binding.id, value))
        return style_decl_clear();
    struct u32_x2_option pair = {};
    if (value->kind == PLAN_VALUE_NUMBER) {
        struct builder text = {};
        shortest_push_to((struct shortest){value->number}, &text);
        pair = style_pack_grid_placement(built(&text));
    } else {
        struct slice_option word = plan_value_as_str(value);
        if (!word.some)
            return (struct computed_declaration_option){};
        pair = style_pack_grid_placement(word.value);
    }
    if (!pair.some)
        return (struct computed_declaration_option){};
    return style_decl_set_option((struct value_style_value_option){
        true, {VALUE_STYLE_VALUE_GRID_PLACEMENT, .grid_placement = pair.value}});
}

// A grid template row of `set`.
static struct computed_declaration_option style_set_grid_tracks(const struct plan *plan,
                                                                struct bindings_row binding,
                                                                const struct plan_value *value) {
    struct slice_option word = plan_value_as_str(value);
    if (!word.some)
        return (struct computed_declaration_option){};
    struct u32_option offset = style_selection_grid_template_id(plan, binding, word.value);
    if (!offset.some)
        return (struct computed_declaration_option){};
    if (!grid_tracks(word.value).some)
        return (struct computed_declaration_option){};
    return style_decl_set_option((struct value_style_value_option){
        true, {VALUE_STYLE_VALUE_GRID_TRACKS, .grid_tracks = offset.value}});
}

// The `SymbolPalette` row of `set`.
static struct computed_declaration_option style_set_palette(const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value) {
    struct style_props patch = {};
    enum generated_style_id written;
    if (!style_set_binding_style(&patch, binding, value, plan, &written))
        return (struct computed_declaration_option){};
    struct row_value row = style_props_get(&patch, GENERATED_STYLE_ID_SYMBOL_PALETTE);
    if (row.kind != ROW_VALUE_SYMBOL_PALETTE)
        return (struct computed_declaration_option){};
    struct u32_x3_list colors = {};
    EACH (colour, row.symbol_palette->value) {
        if (colour->kind == COLOR_VALUE_ROLE) {
            struct u32_x3_option role = style_palette_role(plan, colour->role);
            if (!role.some)
                return (struct computed_declaration_option){};
            PUSH(&colors, role.value);
            continue;
        }
        struct u32_x2_option pair = style_literal_pair(*colour);
        if (!pair.some)
            return (struct computed_declaration_option){};
        struct u32_x3 literal = {{pair.value.at[0], pair.value.at[1], 0}};
        PUSH(&colors, literal);
    }
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_PALETTE, .palette = colors}};
}

static struct computed_declaration_option style_set_control(const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value,
                                                            enum generated_style_id id) {
    (void)plan;
    (void)binding;
    struct slice_option word = plan_value_as_str(value);
    if (!word.some)
        return (struct computed_declaration_option){};
    struct style_prop_id prop = id == GENERATED_STYLE_ID_CONTROL_SIZE ? STYLE_PROP_ID_CONTROL_SIZE
                                                                      : STYLE_PROP_ID_CONTROL_CORNER_STYLE;
    struct literal_literal literal = {.kind = LITERAL_LITERAL_STR, .str = word.value};
    return style_decl_set_option(literal_value_in(prop, literal, nullptr));
}

// The colour of a shadow, from the colour that the row gives (`None` is the current colour).
static struct shadow_colour style_shadow_fixed(uint32_t c) {
    return (struct shadow_colour){SHADOW_COLOUR_FIXED, .fixed = c};
}

static struct shadow_colour style_shadow_pair(struct u32_x2 pair) {
    return (struct shadow_colour){SHADOW_COLOUR_PAIR, .pair = pair};
}

// The `platform_fallback` closure of `set`.
static struct color_value_option style_platform_fallback(struct style_roles allow_roles,
                                                         struct color_value colour) {
    if (colour.kind == COLOR_VALUE_PLATFORM && allow_roles.kind != STYLE_ROLES_SCENE) {
        const struct platform_color *platform = roles_platform(colour.platform);
        if (!platform)
            return (struct color_value_option){};
        return (struct color_value_option){true, platform->fallback};
    }
    return (struct color_value_option){true, colour};
}

static struct shadow_colour_option style_shadow_colour(const struct plan *plan,
                                                       struct style_roles allow_roles,
                                                       struct color_value_option ink) {
    if (!ink.some)
        return (struct shadow_colour_option){true, {.kind = SHADOW_COLOUR_CURRENT}};
    struct color_value colour = ink.value;
    if (colour.kind == COLOR_VALUE_ROLE && allow_roles.kind != STYLE_ROLES_SCENE) {
        struct u32_x2_option pair = style_resolve_role_pair(plan, colour.role);
        if (!pair.some)
            return (struct shadow_colour_option){};
        return (struct shadow_colour_option){true, style_shadow_pair(pair.value)};
    }
    struct color_value_option fallback = style_platform_fallback(allow_roles, colour);
    if (!fallback.some)
        return (struct shadow_colour_option){};
    return style_fixed_or_pair_shadow_colour(fallback.value, style_shadow_fixed, style_shadow_pair);
}

// The layer of a drop shadow, with its geometry as `[x, y, blur, 0]`.
static bool style_drop_shadow_layer(const struct plan *plan, struct style_roles allow_roles, float x, float y,
                                    float blur, struct color_value_option ink,
                                    struct core_plan_shadows_shadow_layer *out) {
    struct shadow_colour_option colour = style_shadow_colour(plan, allow_roles, ink);
    if (!colour.some)
        return false;
    *out = (struct core_plan_shadows_shadow_layer){
        .geometry = {{float_bits(x), float_bits(y), float_bits(blur), float_bits(0.0f)}},
        .colour = colour.value,
        .inset = false,
        .drop = true,
    };
    return true;
}

// The background image, shadow and filter rows of `set`.
static struct computed_declaration_option style_set_shadows(const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value,
                                                            struct style_roles allow_roles,
                                                            enum generated_style_id id) {
    if (style_value_is_none(value) || (id == GENERATED_STYLE_ID_FILTER && style_unsets(binding.id, value)))
        return style_decl_clear();
    struct style_props patch = {};
    enum generated_style_id written;
    if (!style_set_binding_style(&patch, binding, value, plan, &written))
        return (struct computed_declaration_option){};
    const struct cold_rows *cold = cold_deref(&style_props_deref(&patch)->cold);
    if (id == GENERATED_STYLE_ID_BACKGROUND_IMAGE) {
        struct linear_fill_shared_option gradient = paint_values_gradient(&cold->background_image);
        if (!gradient.some)
            return (struct computed_declaration_option){};
        return (struct computed_declaration_option){
            true, {COMPUTED_DECLARATION_GRADIENT, .gradient = gradient.value}};
    }
    if (!style_mask_has(patch.mask, id))
        return (struct computed_declaration_option){};
    struct core_plan_shadows_shadow_layer layer = {};
    if (id == GENERATED_STYLE_ID_FILTER) {
        struct f32_option radius = paint_values_foreground_blur_radius(&cold->filter);
        if (radius.some)
            return style_decl_paint(paint_op_foreground_blur(float_bits(radius.value)));
        const struct filter_fn_list *fns = &cold->filter.value;
        if (fns->count != 1 || fns->at[0].kind != FILTER_FN_DROP_SHADOW)
            return (struct computed_declaration_option){};
        const struct filter_fn *fn = &fns->at[0];
        if (!style_drop_shadow_layer(plan, allow_roles, fn->drop_shadow.x, fn->drop_shadow.y,
                                     fn->drop_shadow.blur, fn->drop_shadow.color, &layer))
            return (struct computed_declaration_option){};
        struct core_plan_shadows_shadow_layer_list layers = {};
        PUSH(&layers, layer);
        return (struct computed_declaration_option){
            true, {COMPUTED_DECLARATION_SHADOWS, .shadows = shadow_list_new(layers)}};
    }
    if (id == GENERATED_STYLE_ID_TEXT_SHADOW) {
        const struct glyph_shadow *shadow = text_shadow_shadow(&style_props_deref(&patch)->text_shadow);
        if (!shadow)
            return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_EMPTY_SHADOW}};
        if (!style_drop_shadow_layer(plan, allow_roles, shadow->offset.x, shadow->offset.y,
                                     shadow->blur * 0.5f, shadow->color, &layer))
            return (struct computed_declaration_option){};
        struct core_plan_shadows_shadow_layer_list layers = {};
        PUSH(&layers, layer);
        return (struct computed_declaration_option){
            true, {COMPUTED_DECLARATION_SHADOWS, .shadows = shadow_list_text(layers)}};
    }
    struct box_shadow_list boxes = box_shadows_shadows(&cold->box_shadow);
    if (boxes.count == 0)
        return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_EMPTY_SHADOW}};
    struct core_plan_shadows_shadow_layer_list layers = {};
    EACH (box, boxes) {
        struct shadow_colour_option colour =
            style_shadow_colour(plan, allow_roles, (struct color_value_option){true, box->color});
        if (!colour.some)
            return (struct computed_declaration_option){};
        struct core_plan_shadows_shadow_layer one = {
            .geometry = {{float_bits(box->offset.x), float_bits(box->offset.y), float_bits(box->blur),
                          float_bits(box->spread)}},
            .colour = colour.value,
            .inset = box->inset,
            .drop = false,
        };
        PUSH(&layers, one);
    }
    return (struct computed_declaration_option){
        true, {COMPUTED_DECLARATION_SHADOWS, .shadows = shadow_list_new(layers)}};
}

// The keyword of a row whose value is one of a fixed list of words, as `StyleProps` stores it.
static bool style_keyword_of(enum generated_style_id id, const struct style_props *patch, uint16_t *out) {
    const struct ordinary_rows *p = style_props_deref(patch);
    const struct cold_rows *cold = cold_deref(&p->cold);
    switch (id) {
    case GENERATED_STYLE_ID_WHITE_SPACE:
        *out = p->white_space;
        return true;
    case GENERATED_STYLE_ID_TEXT_OVERFLOW:
        *out = cold->text_overflow;
        return true;
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE:
        *out = p->text_decoration_line;
        return true;
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
        *out = p->overflow_wrap;
        return true;
    case GENERATED_STYLE_ID_HYPHENS:
        *out = p->hyphens;
        return true;
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
        *out = p->text_wrap_style;
        return true;
    case GENERATED_STYLE_ID_WRITING_MODE:
        *out = cold->writing_mode;
        return true;
    case GENERATED_STYLE_ID_FIELD_SIZING:
        *out = p->field_sizing;
        return true;
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
        *out = p->text_box_trim;
        return true;
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
        *out = p->text_box_edge;
        return true;
    case GENERATED_STYLE_ID_FONT_STYLE:
        *out = p->font_style;
        return true;
    case GENERATED_STYLE_ID_FONT_FAMILY:
        *out = p->font_family;
        return true;
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
        *out = p->font_variant_numeric;
        return true;
    case GENERATED_STYLE_ID_TEXT_ALIGN:
        *out = (uint16_t)p->text_align + 1;
        return true;
    default:
        return false;
    }
}

// Whether a keyword list names the row: 1 for a row that has a keyword, 0 for a row that a later
// arm reads, and -1 for any other row.
static int style_keyword_class(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_DIRECTION:
    case GENERATED_STYLE_ID_PLACEHOLDER_COLOR:
    case GENERATED_STYLE_ID_POINTER_EVENTS:
    case GENERATED_STYLE_ID_SCROLLBAR_WIDTH:
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y:
    case GENERATED_STYLE_ID_SCROLL_SNAP_TYPE:
    case GENERATED_STYLE_ID_SCROLL_SNAP_STOP:
    case GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN:
    case GENERATED_STYLE_ID_ASPECT_RATIO:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_LINE_CLAMP:
    case GENERATED_STYLE_ID_FIT:
        return 0;
    case GENERATED_STYLE_ID_WHITE_SPACE:
    case GENERATED_STYLE_ID_TEXT_OVERFLOW:
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE:
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
    case GENERATED_STYLE_ID_HYPHENS:
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
    case GENERATED_STYLE_ID_WRITING_MODE:
    case GENERATED_STYLE_ID_FIELD_SIZING:
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_TEXT_ALIGN:
        return 1;
    default:
        return -1;
    }
}

static struct value_style_value_option style_line_height_value(const struct line_height *height) {
    switch (height->kind) {
    case LINE_HEIGHT_NORMAL:
        return (struct value_style_value_option){true, {VALUE_STYLE_VALUE_AUTO}};
    case LINE_HEIGHT_NUMBER:
        if (!isfinite(height->number) || height->number < 0.0f)
            return (struct value_style_value_option){};
        return (struct value_style_value_option){
            true, {VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(height->number)}};
    case LINE_HEIGHT_LENGTH:
        return literal_pixel_line_height(height->length);
    default:
        return (struct value_style_value_option){};
    }
}

static struct value_style_value style_colour_fixed_value(uint32_t colour) {
    return (struct value_style_value){VALUE_STYLE_VALUE_COLOR, .color = colour};
}

static struct value_style_value style_value_color_pair(struct u32_x2 pair) {
    return (struct value_style_value){VALUE_STYLE_VALUE_COLOR_PAIR, .color_pair = pair};
}

static struct value_style_value_option style_value_keyword(uint16_t keyword) {
    return (struct value_style_value_option){true, {VALUE_STYLE_VALUE_KEYWORD, .keyword = keyword}};
}

// The typed value of a row, once the patch holds its authored value.
static struct value_style_value_option style_typed_value(const struct plan *plan,
                                                         const struct plan_value *value,
                                                         struct style_roles allow_roles,
                                                         enum generated_style_id id,
                                                         const struct style_props *patch) {
    const struct ordinary_rows *p = style_props_deref(patch);
    switch (id) {
    case GENERATED_STYLE_ID_TEXT_COLOR: {
        struct color_value colour = p->text_color;
        if (colour.kind == COLOR_VALUE_ROLE && style_roles_keeps(allow_roles, plan, colour.role))
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_COLOR_ROLE, .color_role = colour.role + 1}};
        if (colour.kind == COLOR_VALUE_ROLE) {
            struct u32_x2_option pair = style_resolve_role_pair(plan, colour.role);
            if (!pair.some)
                return (struct value_style_value_option){};
            return (struct value_style_value_option){true, style_value_color_pair(pair.value)};
        }
        struct color_value_option fallback = style_platform_fallback(allow_roles, colour);
        if (!fallback.some)
            return (struct value_style_value_option){};
        return style_fixed_or_pair_value_style_value(fallback.value, style_colour_fixed_value,
                                                     style_value_color_pair);
    }
    case GENERATED_STYLE_ID_POINTER_EVENTS: {
        struct row_value row = style_props_get(patch, id);
        if (row.kind != ROW_VALUE_ENUM)
            return (struct value_style_value_option){};
        if (slice_is(row.enum_, "auto"))
            return style_value_keyword(1);
        if (slice_is(row.enum_, "none"))
            return style_value_keyword(0);
        return (struct value_style_value_option){};
    }
    case GENERATED_STYLE_ID_SCROLLBAR_WIDTH:
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y:
    case GENERATED_STYLE_ID_SCROLL_SNAP_TYPE:
    case GENERATED_STYLE_ID_SCROLL_SNAP_STOP:
    case GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN: {
        struct row_value row = style_props_get(patch, id);
        if (row.kind != ROW_VALUE_ENUM)
            return (struct value_style_value_option){};
        struct style_prop_id_option operand = style_selection_style_operand(id);
        if (!operand.some)
            return (struct value_style_value_option){};
        struct literal_literal word = {.kind = LITERAL_LITERAL_STR, .str = row.enum_};
        return literal_value_in(operand.value, word, nullptr);
    }
    case GENERATED_STYLE_ID_ASPECT_RATIO: {
        struct literal_literal raw = {};
        bool has_raw = false;
        if (value->kind == PLAN_VALUE_NUMBER) {
            raw = (struct literal_literal){.kind = LITERAL_LITERAL_NUMBER, .number = value->number};
            has_raw = true;
        } else {
            struct slice_option text = plan_value_as_str(value);
            if (text.some) {
                raw = (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = text.value};
                has_raw = true;
            }
        }
        if (has_raw) {
            struct value_style_value_option ratio =
                literal_value_in(STYLE_PROP_ID_ASPECT_RATIO, raw, nullptr);
            if (ratio.some)
                return ratio;
        }
        struct row_value row = style_props_get(patch, id);
        if (row.kind != ROW_VALUE_ASPECT_RATIO)
            return (struct value_style_value_option){};
        struct aspect_ratio ratio = row.aspect_ratio;
        if (ratio.auto_ && !ratio.ratio.some)
            return (struct value_style_value_option){true, {VALUE_STYLE_VALUE_AUTO}};
        if (!ratio.auto_ && ratio.ratio.some) {
            const float *wh = ratio.ratio.value.at;
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_RATIO, .ratio = {{float_bits(wh[0]), float_bits(wh[1])}}}};
        }
        if (ratio.auto_ && ratio.ratio.some) {
            const float *wh = ratio.ratio.value.at;
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_AUTO_RATIO, .auto_ratio = {{float_bits(wh[0]), float_bits(wh[1])}}}};
        }
        return (struct value_style_value_option){};
    }
    case GENERATED_STYLE_ID_LETTER_SPACING: {
        struct relative_unit_f32_pair_option rel = relative_get(&patch->relative, id);
        if (rel.some && rel.value.first.kind == RELATIVE_UNIT_REM && isfinite(rel.value.second))
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_REM, .rem = float_bits(rel.value.second)}};
        if (rel.some && rel.value.first.kind == RELATIVE_UNIT_EM)
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_EM, .em = float_bits(rel.value.second)}};
        if (rel.some)
            return (struct value_style_value_option){};
        return (struct value_style_value_option){
            true, {VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(p->letter_spacing)}};
    }
    case GENERATED_STYLE_ID_LINE_CLAMP:
        return (struct value_style_value_option){true, {VALUE_STYLE_VALUE_INTEGER, .integer = p->line_clamp}};
    case GENERATED_STYLE_ID_FIT:
        return (struct value_style_value_option){
            true, {VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(cold_deref(&p->cold)->fit)}};
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_FONT_SIZE: {
        struct relative_unit_f32_pair_option rel = relative_get(&patch->relative, id);
        if (!rel.some) {
            if (id == GENERATED_STYLE_ID_LINE_HEIGHT)
                return style_line_height_value(&p->line_height);
            return literal_value_in(
                STYLE_PROP_ID_FONT_SIZE,
                (struct literal_literal){.kind = LITERAL_LITERAL_NUMBER, .number = (double)p->font_size},
                nullptr);
        }
        struct relative_unit unit = rel.value.first;
        float amount = rel.value.second;
        if (unit.kind == RELATIVE_UNIT_FONT_MATH)
            return (struct value_style_value_option){
                true,
                {VALUE_STYLE_VALUE_MATH,
                 .math = math_intern((struct dimension){DIMENSION_COMPARE, .compare = unit.font_math})}};
        if (unit.kind == RELATIVE_UNIT_VIEWPORT)
            return (struct value_style_value_option){
                true,
                {VALUE_STYLE_VALUE_MATH, .math = math_intern((struct dimension){
                                             DIMENSION_VIEWPORT, .viewport = {unit.viewport, amount}})}};
        if (unit.kind == RELATIVE_UNIT_REM && amount >= 0.0f && isfinite(amount))
            return (struct value_style_value_option){true,
                                                     {VALUE_STYLE_VALUE_REM, .rem = float_bits(amount)}};
        if (unit.kind == RELATIVE_UNIT_EM && amount >= 0.0f && isfinite(amount)) {
            if (id == GENERATED_STYLE_ID_LINE_HEIGHT)
                return (struct value_style_value_option){true,
                                                         {VALUE_STYLE_VALUE_EM, .em = float_bits(amount)}};
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(amount)}};
        }
        if (unit.kind == RELATIVE_UNIT_LINE_GAP)
            return literal_line_gap(amount);
        if (id == GENERATED_STYLE_ID_LINE_HEIGHT)
            return style_line_height_value(&p->line_height);
        if (unit.kind == RELATIVE_UNIT_TEXT_STYLE && amount == 1.0f)
            return (struct value_style_value_option){
                true, {VALUE_STYLE_VALUE_NAMED_FONT, .named_font = unit.text_style}};
        if (unit.kind == RELATIVE_UNIT_TEXT_STYLE_AT_MOST)
            return (struct value_style_value_option){
                true,
                {VALUE_STYLE_VALUE_CAPPED_FONT,
                 .capped_font = {unit.text_style_at_most, float_bits(amount)}}};
        return (struct value_style_value_option){};
    }
    case GENERATED_STYLE_ID_FONT_WEIGHT:
        if (p->font_weight >= 1 && p->font_weight <= 1000)
            return style_value_keyword(p->font_weight);
        return (struct value_style_value_option){};
    case GENERATED_STYLE_ID_DIRECTION:
        return (struct value_style_value_option){
            true,
            {VALUE_STYLE_VALUE_DIRECTION, .direction = p->direction == GENERATED_DIRECTION_LTR
                                                           ? VALUE_DIRECTION_LTR
                                                           : VALUE_DIRECTION_RTL}};
    default: {
        uint16_t keyword = 0;
        if (!style_keyword_of(id, patch, &keyword))
            return (struct value_style_value_option){};
        return style_value_keyword(keyword);
    }
    }
}

static bool style_fixed_family_token(const struct plan *plan, struct slice text) {
    struct slice trimmed = slice_trim(text);
    EACH (r, plan->theme)
        if (r->kind == 6 && r->slices.len == 0 && plan_str(plan, r->role).length == 0
            && slice_equal(plan_str(plan, r->name), trimmed))
            return true;
    return false;
}

// The texts that `set` refuses: a colour, a family or a token of the theme.
static bool style_text_refused(const struct plan *plan, enum generated_style_id id,
                               struct style_prop_id_option box_property, struct slice text) {
    struct slice lower = slice_ascii_lower(text);
    struct slice whole = slice_trim(lower);
    bool ink = (id == GENERATED_STYLE_ID_TEXT_COLOR || id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR)
               && modes_token(plan, slice_trim(text)).some;
    bool fixed_family_token = id == GENERATED_STYLE_ID_FONT_FAMILY && style_fixed_family_token(plan, text);
    bool boxed =
        box_property.some
        && (!style_prop_id_border_width_side(box_property.value).some || !slice_is(whole, "-exact-hairline"))
        && !relative_is_system(whole);
    if (slice_contains(lower, TEXT("color(--")) || slice_contains(text, TEXT("-exact-platform-color(")))
        return true;
    if (boxed && slice_contains(lower, TEXT("-exact-")) && !slice_contains(lower, TEXT("env(-exact-"))
        && !slice_contains(lower, TEXT("var(--exact-safe-area-inset-")) && !env_reads_bar_inset(lower)
        && !env_reads_local_region(lower) && !env_reads_window_insets(lower)
        && !slice_contains(lower, KEYBOARD_BOTTOM))
        return true;
    return !fixed_family_token && !ink && theme_names(slice_trim(text)) && !roles_role(text).some;
}

// A paint field of `set`, which the paint values read.
static struct computed_declaration_option style_set_paint(
    const struct plan *plan, struct bindings_row binding, const struct plan_value *value,
    struct style_roles allow_roles, enum generated_style_id id, struct paint_field field) {
    if (style_value_is_none(value) || style_unsets(binding.id, value))
        return style_decl_clear();
    if (field.kind == PAINT_FIELD_COLOR_SCHEME)
        return computed_parse_scalar_open(plan, binding, value);
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    // The vector catalogue has the dashes of a literal, so the scene carries none.
    if (field.kind == PAINT_FIELD_STROKE_DASHARRAY) {
        if (computed_literal_value(plan, binding).some)
            return style_decl_clear();
        return computed_parse_scalar_open(plan, binding, value);
    }
#endif
    if (paint_field_is_timeline(field)) {
        struct motion_timeline_option timeline = paint_values_timeline(plan, binding, value);
        if (!timeline.some)
            return (struct computed_declaration_option){};
        return (struct computed_declaration_option){
            true, {COMPUTED_DECLARATION_TIMELINE, .timeline = timeline.value}};
    }
    struct paint_op_option op = paint_values_parse(plan, binding, id, field, value, allow_roles);
    if (!op.some)
        return (struct computed_declaration_option){};
    return style_decl_paint(op.value);
}

static bool style_accepts_any_value(void *context, struct plan_value value);

// style.rs:437-865
struct computed_declaration_option style_set(const struct plan *plan, struct bindings_row binding,
                                             const struct plan_value *value, struct style_roles allow_roles) {
    struct generated_style_id_option from_bit = generated_style_id_from_bit(binding.id);
    if (!from_bit.some)
        return (struct computed_declaration_option){};
    enum generated_style_id id = from_bit.value;
    if (id == GENERATED_STYLE_ID_ROTATE_AXIS)
        return (struct computed_declaration_option){};
    if (id == GENERATED_STYLE_ID_ROTATE)
        return style_set_rotate(binding, value);
    if (id == GENERATED_STYLE_ID_TRANSITION || id == GENERATED_STYLE_ID_LAYOUT_TRANSITION)
        return style_set_transition(plan, binding, value, id);
    if (id == GENERATED_STYLE_ID_MODE) {
        struct slice_option text = plan_value_as_str(value);
        if (!text.some)
            return (struct computed_declaration_option){};
        return style_decl_set_option(
            (struct value_style_value_option){true, core_plan_modes_pin(plan, text.value)});
    }
    if (id == GENERATED_STYLE_ID_CONTROL_SIZE || id == GENERATED_STYLE_ID_CONTROL_CORNER_STYLE)
        return style_set_control(plan, binding, value, id);
    if (id == GENERATED_STYLE_ID_SAFE_AREA)
        return style_safe_area(value, METRICS_COLUMN_WEB);
    if (id == GENERATED_STYLE_ID_GRID_COLUMN || id == GENERATED_STYLE_ID_GRID_ROW)
        return style_set_grid_placement(binding, value);
    if (style_selection_grid_binding(binding))
        return style_set_grid_tracks(plan, binding, value);
    if (id == GENERATED_STYLE_ID_SYMBOL_PALETTE)
        return style_set_palette(plan, binding, value);
    if (id == GENERATED_STYLE_ID_BACKGROUND_IMAGE || id == GENERATED_STYLE_ID_BOX_SHADOW
        || id == GENERATED_STYLE_ID_TEXT_SHADOW || id == GENERATED_STYLE_ID_FILTER)
        return style_set_shadows(plan, binding, value, allow_roles, id);
    if (id == GENERATED_STYLE_ID_ANIMATION || id == GENERATED_STYLE_ID_EXIT_ANIMATION)
        return paint_values_parse_keyframe_anim(plan, id, value);
    struct paint_field_option field = paint_field_field(generated_style_id_name(id));
    if (field.some)
        return style_set_paint(plan, binding, value, allow_roles, id, field.value);

    struct style_prop_id_option box_property = style_selection_style_operand(id);
    if (box_property.some && !box_values_supports(box_property.value))
        box_property = (struct style_prop_id_option){};
    if (box_property.some && generated_style_id_codec(id) == STYLE_CODEC_DIMENSION) {
        struct slice_option text = plan_value_as_str(value);
        if (text.some && slice_ends(slice_trim_end(text.value), TEXT("%"))
            && !code_binding_closed_values(plan, binding, style_accepts_any_value, nullptr))
            return computed_parse_scalar_open(plan, binding, value);
    }
    // A row outside the keyword list and the boxes has no value here.
    int keyword_class = style_keyword_class(id);
    if (keyword_class < 0 && !box_property.some)
        return (struct computed_declaration_option){};
    // A bound grid loses a text's first-line baseline. An unset or invalid keyword could change which
    // solver the product needs.
    struct slice_option authored = plan_value_as_str(value);
    if (id == GENERATED_STYLE_ID_DISPLAY
        && !(authored.some && slice_in(authored.value, "block", "flex", "none")))
        return (struct computed_declaration_option){};
    if (id == GENERATED_STYLE_ID_OVERFLOW_X && !(authored.some && slice_in(authored.value, "auto", "scroll")))
        return (struct computed_declaration_option){};

    // A placeholder keeps one pair, whatever accent is around it.
    const struct plan_value *shown = value;
    struct plan_value ink_value = {};
    if (authored.some) {
        bool named = id == GENERATED_STYLE_ID_TEXT_COLOR
                         ? !style_roles_keeps_name(allow_roles, plan, authored.value)
                         : id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR;
        struct slice_option colour =
            named ? style_theme_colour_value(plan, authored.value) : (struct slice_option){};
        if (colour.some) {
            ink_value = plan_value_str(colour.value);
            shown = &ink_value;
        }
    }
    struct slice_option text = plan_value_as_str(shown);
    if (text.some && style_text_refused(plan, id, box_property, text.value))
        return (struct computed_declaration_option){};
    if (id == GENERATED_STYLE_ID_FONT_FAMILY && text.some && computed_inherits_family(binding, text.value))
        return style_decl_set_option((struct value_style_value_option){true, {VALUE_STYLE_VALUE_AUTO}});
    // A branch that leaves no value removes the declaration, as an authored clear does.
    if (style_value_is_none(shown) || style_unsets(binding.id, shown))
        return style_decl_clear();

    math_link_segments();
    struct style_props patch = {};
    enum generated_style_id written;
    if (!style_set_binding_style(&patch, binding, shown, plan, &written)) {
        if (id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR)
            return (struct computed_declaration_option){};
        struct builder json = {};
        value_untyped_json(shown, &json);
        struct slice name = slice_replace(generated_style_id_name(id), TEXT("_"), TEXT("-"));
        return (struct computed_declaration_option){
            true,
            {COMPUTED_DECLARATION_INVALID,
             .invalid = format("invalid {} value {}; unset", name, built(&json))}};
    }
    if (!style_mask_has(patch.mask, id))
        return (struct computed_declaration_option){};
    if (id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR) {
        struct row_value row = style_props_get(&patch, id);
        if (row.kind != ROW_VALUE_COLOR_VALUE)
            return (struct computed_declaration_option){};
        struct u32_x2_option pair = style_literal_pair(row.color_value);
        if (!pair.some)
            return (struct computed_declaration_option){};
        return (struct computed_declaration_option){
            true, {COMPUTED_DECLARATION_PLACEHOLDER_COLOUR, .placeholder_colour = pair.value}};
    }
    if (box_property.some) {
        struct value_style_value_option lowered = box_values_lower(box_property.value, id, &patch, shown);
        if (lowered.some && style_prop_id_scroll_spacing(box_property.value)
            && lowered.value.kind == VALUE_STYLE_VALUE_MATH)
            lowered = (struct value_style_value_option){};
        return style_decl_set_option(lowered);
    }
    return style_decl_set_option(style_typed_value(plan, shown, allow_roles, id, &patch));
}

static bool style_accepts_any_value(void *context, struct plan_value value) {
    (void)context;
    (void)value;
    return true;
}
