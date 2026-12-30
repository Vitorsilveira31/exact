// engine/core-link/src/predicates.rs and paint_values.rs
#include "queries.h"
#include "active.h"

bool predicates_word_binding_active(const struct plan *, struct bindings_row, bool (*)(struct slice));
bool predicates_all_closed(uint32_t, const struct plan *, struct bindings_row, bool,
                           bool (*)(void *, struct bindings_row, const struct plan_value *), void *);

bool select_accent_color(const struct plan *plan) {
    return predicates_plan_uses_accent_color(plan);
}

bool select_color_scheme(const struct plan *plan) {
    return predicates_plan_uses_color_scheme(plan);
}

bool select_colour_roles(const struct plan *plan) {
    return predicates_plan_uses_android_palette(plan);
}

bool select_caret_color(const struct plan *plan) {
    return predicates_binds_style(plan, LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_CARET_COLOR));
}

bool select_text_decoration(const struct plan *plan) {
    EACH (b, plan->bindings)
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_TEXT_DECORATION_LINE)
            && predicates_word_binding_active(plan, *b, active_text))
            return true;
    return false;
}

bool select_box_shadows(const struct plan *plan) {
    return has_active_style(plan, GENERATED_STYLE_ID_BOX_SHADOW);
}

bool select_gradients(const struct plan *plan) {
    return has_active_style(plan, GENERATED_STYLE_ID_BACKGROUND_IMAGE);
}

static bool progressive_blur(struct slice word) {
    return slice_is(word, "progressive-blur");
}

bool select_backdrop_blur(const struct plan *plan) {
    EACH (word, plan->strings) {
        if (!progressive_blur(*word))
            continue;
        EACH (b, plan->bindings)
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_BACKGROUND_MATERIAL)
                && predicates_word_binding_active(plan, *b, progressive_blur))
                return true;
        break;
    }
    return false;
}

static bool inactive_filter(void *context, struct plan_value value) {
    (void)context;
    if ((value.kind == PLAN_VALUE_OPTION && !value.option)
        || style_unsets(GENERATED_STYLE_ID_FILTER, &value))
        return true;
    struct slice_option css = plan_value_as_str(&value);
    if (!css.some)
        return false;
    struct filter_list_option list = filter_list_parse(css.value);
    if (!list.some)
        return false;
    struct f32_option radius = paint_values_foreground_blur_radius(&list.value);
    return !radius.some || !(radius.value > 0);
}

bool select_image_blur(const struct plan *plan) {
    struct theme_scope scope = {};
    if (plan->theme.count)
        scope = theme_batch_bind(plan);
    bool needed = false;
    EACH (b, plan->bindings) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_FILTER)
            && !code_binding_closed_values_with(LINKS_GUARD_CALLS, plan, *b, true, inactive_filter, nullptr)) {
            needed = true;
            break;
        }
    }
    if (plan->theme.count)
        theme_scope_drop(&scope);
    return needed;
}

static bool scheme_command(void *context, struct slice name, uint64_t count) {
    (void)context;
    (void)count;
    return slice_is(name, "setScheme");
}

bool select_set_scheme(const struct plan *plan) {
    return queries_any_command(plan, scheme_command, nullptr);
}

static bool scroll_command(void *context, struct slice name, uint64_t count) {
    (void)context;
    return (slice_is(name, "scrollIntoView") && (count == 4 || count == 7))
           || (slice_is(name, "scrollBy") && count == 3);
}

bool select_scene_overflow(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW || node->node_type == GENERATED_NODE_TYPE_LIST)
            return true;
    return queries_any_command(plan, scroll_command, nullptr);
}

static bool plain_border(void *context, struct bindings_row b, const struct plan_value *value) {
    struct computed_declaration_option decl =
        style_parse_with_roles(context, b, value, style_roles_read((struct metrics_column_option){}));
    if (!decl.some)
        return false;
    if (decl.value.kind == COMPUTED_DECLARATION_CLEAR)
        return true;
    if (decl.value.kind != COMPUTED_DECLARATION_SET || decl.value.set.kind != VALUE_STYLE_VALUE_KEYWORD)
        return false;
    switch (decl.value.set.keyword) {
    case KERNEL_BORDER_STYLE_NONE:
    case KERNEL_BORDER_STYLE_HIDDEN:
    case KERNEL_BORDER_STYLE_SOLID:
    case KERNEL_BORDER_STYLE_INSET:
        return true;
    default:
        return false;
    }
}

enum border_part { BORDER_STYLE, BORDER_WIDTH, BORDER_INK };

static bool border_literal(const struct plan *plan, struct u64_opcode_u64_triple step, enum border_part part) {
    struct plan_value_option value = domain_literal(plan, step.second, step.third);
    if (!value.some)
        return false;
    if (part == BORDER_WIDTH) {
        if (value.value.kind != PLAN_VALUE_NUMBER)
            return false;
        double n = value.value.number;
        return n >= 0 && n <= UINT16_MAX && n == (uint16_t)n;
    }
    struct slice_option text = plan_value_as_str(&value.value);
    if (!text.some)
        return false;
    if (part == BORDER_STYLE)
        return slice_in(text.value, "solid", "none");
    if (text.value.length != 7 || text.value.at[0] != '#')
        return false;
    for (size_t i = 1; i < 7; i++)
        if (!is_ascii_hex(text.value.at[i]))
            return false;
    return true;
}

// Keep the entire guard so comparisons include the slot, item and threshold.
static bool border_guard(const struct plan *plan, struct plan_code expr, enum border_part part,
                         struct u64_opcode_u64_triple_list *guard) {
    struct u64_opcode_u64_triple_list_u64_pair_option code = domain_decode(plan_code_at(plan, expr));
    if (!code.some)
        return false;
    *guard = code.value.first;
    const struct u64_opcode_u64_triple *steps = guard->at;
    if (guard->count == 1) {
        guard->count = 0;
        return border_literal(plan, steps[0], part);
    }
    if (guard->count != 7 && guard->count != 8)
        return false;
    guard->count -= 4;
    const struct u64_opcode_u64_triple *choice = steps + guard->count;
    if (choice[0].second != OPCODE_JUMP_IF_FALSE || choice[0].third != choice[3].first
        || choice[2].second != OPCODE_JUMP || choice[2].third != code.value.second
        || !border_literal(plan, choice[1], part) || !border_literal(plan, choice[3], part))
        return false;
    if (steps[0].second != OPCODE_LOAD_SLOT || steps[0].third >= plan->slots.count)
        return false;
    const struct slots_row *slot = plan_slot(plan, steps[0].third);
    if (slot->owner.some || plan_type(plan, slot->ty)->kind != TYPE_KIND_LIST)
        return false;
    if (guard->count == 3)
        return (steps[1].second == OPCODE_STR || steps[1].second == OPCODE_LOAD_ITEM)
               && steps[2].second == OPCODE_CALL && steps[2].third == STDLIB_INCLUDES;
    return steps[1].second == OPCODE_CALL && steps[1].third == STDLIB_LENGTH
           && steps[2].second == OPCODE_NUMBER && steps[3].second == OPCODE_GT;
}

static bool same_expr(struct bindings_row_option a, struct bindings_row_option b) {
    return a.some == b.some && (!a.some || plan_code_equal(a.value.expr, b.value.expr));
}

static bool plain_list_borders(const struct plan *plan) {
    if (plan->looks.count || plan->theme.count)
        return false;
    EACH (node, plan->nodes) {
        struct predicates_edge_x4 sides = predicates_edges(plan, node).first;
        struct predicates_edge edge = sides.at[0];
        for (size_t i = 1; i < 4; i++) {
            struct predicates_edge next = sides.at[i];
            if (!same_expr(edge.style, next.style) || !same_expr(edge.width, next.width)
                || !same_expr(edge.ink, next.ink))
                return false;
        }
        if (!edge.style.some && !edge.width.some && !edge.ink.some)
            continue;
        if (!edge.style.some || !edge.width.some || !edge.ink.some)
            return false;
        struct u64_opcode_u64_triple_list style, width, ink;
        if (!border_guard(plan, edge.style.value.expr, BORDER_STYLE, &style)
            || !border_guard(plan, edge.width.value.expr, BORDER_WIDTH, &width)
            || !border_guard(plan, edge.ink.value.expr, BORDER_INK, &ink)
            || !u64_opcode_u64_triple_list_equal(width, ink)
            || (width.count && !u64_opcode_u64_triple_list_equal(width, style)))
            return false;
    }
    return true;
}

bool select_border_patterns(const struct plan *plan) {
    EACH (b, plan->bindings) {
        struct generated_style_id_option id = bindings_row_style_id(*b);
        if (!id.some)
            continue;
        struct style_prop_id_option prop = style_selection_style_operand(id.value);
        if (prop.some && style_prop_id_border_style_side(prop.value).some
            && !predicates_all_closed(0, plan, *b, true, plain_border, (void *)plan))
            return !plain_list_borders(plan);
    }
    return false;
}

static bool named_button(struct slice word) {
    return generated_button_style(word).some;
}

static bool button_face_style(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_CONTROL_CORNER_STYLE:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
    case GENERATED_STYLE_ID_CONTROL_SIZE:
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
    case GENERATED_STYLE_ID_GLASS_TINT:
        return true;
    default:
        return buttons_caption_style(id);
    }
}

static bool button_face_child(void *context, size_t owner, const struct nodes_row *child, bool trailing) {
    const struct plan *plan = context;
    if (!sites_button(plan, &plan->nodes.at[owner]))
        return false;
    if (trailing)
        return true;
    if (child->node_type == GENERATED_NODE_TYPE_TEXT) {
        EACH (b, sites_node_bindings(plan, child)) {
            struct generated_style_id_option id = buttons_written_style(*b);
            if (id.some && buttons_caption_style(id.value))
                return true;
        }
    }
    return false;
}

static bool needs_button_face(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (!sites_button(plan, node))
            continue;
        EACH (b, sites_node_bindings(plan, node)) {
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_BUTTON_STYLE)
                && predicates_word_binding_active(plan, *b, named_button))
                return true;
            struct generated_style_id_option id = buttons_written_style(*b);
            if (id.some && button_face_style(id.value))
                return true;
        }
    }
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    return buttons_any_button_child(&mounts, button_face_child, (void *)plan);
}

static bool zero_radius(void *context, struct bindings_row b, const struct plan_value *value) {
    struct computed_declaration_option decl =
        style_parse_with_roles(context, b, value, style_roles_read((struct metrics_column_option){}));
    if (!decl.some)
        return false;
    if (decl.value.kind == COMPUTED_DECLARATION_CLEAR)
        return true;
    if (decl.value.kind != COMPUTED_DECLARATION_PAINT)
        return false;
    struct paint_value paint = decl.value.paint.value;
    switch (paint.kind) {
    case PAINT_VALUE_POINTS:
        return bits_float(paint.points) == 0;
    case PAINT_VALUE_PERCENT:
        return bits_float(paint.percent) == 0;
    case PAINT_VALUE_EM:
        return bits_float(paint.em) == 0;
    case PAINT_VALUE_REM:
        return bits_float(paint.rem) == 0;
    default:
        return false;
    }
}

static bool can_clip(const struct plan *plan, const struct nodes_row *node) {
    struct bool_x2 axes = CLIPS.axes(plan, node);
    if (axes.at[0] || axes.at[1])
        return true;
    EACH (b, sites_node_bindings(plan, node))
        if ((bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_X)
             || bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_Y))
            && !bindings_row_direct_text(*b, plan).some)
            return true;
    return false;
}

bool select_rounded_clips(const struct plan *plan) {
    bool checked_buttons = false;
    EACH (node, plan->nodes) {
        if (!can_clip(plan, node))
            continue;
        // A native button face or checked radio can supply corners at presentation time.
        bool button = sites_button(plan, node);
        if (button && !checked_buttons) {
            checked_buttons = true;
            if (needs_button_face(plan))
                return true;
        }
        EACH (b, sites_node_bindings(plan, node)) {
            if (button && bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)) {
                struct slice_option role = bindings_row_direct_text(*b, plan);
                if (!role.some || slice_is(role.value, "radio"))
                    return true;
            }
            struct generated_style_id_option id = bindings_row_style_id(*b);
            if (!id.some)
                continue;
            struct paint_field_option field = paint_field(generated_style_id_name(id.value));
            if (field.some && field.value.kind == PAINT_FIELD_CORNER
                && !predicates_all_closed(0, plan, *b, true, zero_radius, (void *)plan))
                return true;
        }
    }
    return false;
}

static bool gesture_dataset(const struct plan *plan, struct bindings_row b) {
    struct u64_opcode_u64_triple_list_u64_pair_option code = domain_decode(plan_read_code_at(plan, b.expr).first);
    if (!code.some || code.value.first.count != 3)
        return false;
    const struct u64_opcode_u64_triple *steps = code.value.first.at;
    return steps[0].second == OPCODE_STR && steps[1].second == OPCODE_STR
           && steps[2].second == OPCODE_NATIVE_PROPS && steps[2].third == 1
           && steps[0].third < plan->strings.count && steps[1].third < plan->strings.count
           && slice_is(plan->strings.at[steps[0].third], "exact-gesture")
           && slice_trim(plan->strings.at[steps[1].third]).length;
}

static bool standalone_translate(const struct plan *plan) {
    EACH (node, plan->nodes) {
        struct bindings_row_list bindings = sites_node_bindings(plan, node);
        bool gesture = false;
        EACH_BACK (b, bindings) {
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_DATASET)) {
                gesture = gesture_dataset(plan, *b);
                break;
            }
        }
        if (gesture)
            continue;
        EACH (b, bindings) {
            if (!(bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE)
                  || bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE_PERCENT)
                  || bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE_Z))
                || paint_values_literal_none(plan, *b))
                continue;
            struct plan_value_option value = computed_literal_value(plan, *b);
            if (!value.some)
                return true;
            struct slice_option word = plan_value_as_str(&value.value);
            if (!word.some || active_text(word.value))
                return true;
        }
    }
    return false;
}

static bool collect_percent(void *context, struct plan_value value) {
    struct slice_option text = plan_value_as_str(&value);
    if (text.some && slice_contains(text.value, TEXT("%")))
        *(bool *)context = true;
    return true;
}

// A template made only of literal pieces and formatted scalars can get a
// percentage sign only from a literal. Keep the transform for unknown sources.
static bool moves_by_percent(const struct plan *plan, struct bindings_row b) {
    bool percent = false;
    if (code_binding_closed_values(plan, b, collect_percent, &percent))
        return percent;
    struct u64_opcode_u64_triple_list_u64_pair_option code = domain_decode(plan_code_at(plan, b.expr));
    if (!code.some)
        return true;
    bool text = false;
    EACH (step, code.value.first) {
        switch (step->second) {
        case OPCODE_STR:
            if (step->third >= plan->strings.count || slice_contains(plan->strings.at[step->third], TEXT("%")))
                return true;
            text = true;
            break;
        case OPCODE_LOAD_SLOT:
        case OPCODE_LOAD_DERIVE:
        case OPCODE_LOAD_RESOURCE: {
            uint32_t ty;
            if (step->second == OPCODE_LOAD_SLOT)
                ty = plan_slot(plan, step->third)->ty;
            else if (step->second == OPCODE_LOAD_DERIVE)
                ty = plan_derive(plan, step->third)->ty;
            else
                ty = plan_resource(plan, step->third)->ty;
            enum type_kind kind = plan_type(plan, ty)->kind;
            if (kind != TYPE_KIND_NUMBER && kind != TYPE_KIND_BOOL)
                return true;
            text = false;
            break;
        }
        case OPCODE_NUMBER:
        case OPCODE_BOOL:
        case OPCODE_LOAD_INDEX:
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_REM:
        case OPCODE_NEG:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_LT:
        case OPCODE_LE:
        case OPCODE_GT:
        case OPCODE_GE:
        case OPCODE_NOT:
            text = false;
            break;
        case OPCODE_CALL:
            if (step->third != STDLIB_TO_STRING || text)
                return true;
            text = true;
            break;
        case OPCODE_CONCAT:
            text = true;
            break;
        default:
            return true;
        }
    }
    return !text;
}

bool select_transforms(const struct plan *plan) {
    if (standalone_translate(plan))
        return true;
    EACH (b, plan->bindings) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE_PERCENT) && moves_by_percent(plan, *b))
            return true;
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_ROTATE)) {
            struct angles_option angle = presentation_angles(plan, *b, true);
            if (angle.some && (angle.value == ANGLES_MOVING || angle.value == ANGLES_DEGREES))
                return true;
        }
    }
    return false;
}
