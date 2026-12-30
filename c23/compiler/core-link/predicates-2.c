// engine/core-link/src/predicates.rs
#include "core-link.h"

static bool predicates_each_expanded(const struct plan *p, struct bindings_row b,
                                     const struct plan_value *value,
                                     bool (*check)(void *context, const struct plan_value *), void *context);

// A word test of the Rust closure, passed to `predicates_any_word` as its context.
struct predicates_word_test {
    bool (*pred)(struct slice);
};

static bool predicates_word_test_call(void *context, struct slice word) {
    const struct predicates_word_test *test = context;
    return test->pred(word);
}

// predicates.rs:116-118
bool predicates_word_binding_active(const struct plan *p, struct bindings_row b, bool (*pred)(struct slice)) {
    struct predicates_word_test test = {pred};
    return !paint_values_literal_none(p, b) && predicates_any_word(p, b, predicates_word_test_call, &test);
}

// predicates.rs:211-217
bool predicates_plan_uses_android_progress(const struct plan *p) {
    EACH (n, p->nodes) {
        if (n->node_type != GENERATED_NODE_TYPE_CONTROL)
            continue;
        struct bindings_row_list bindings = sites_node_bindings(p, n);
        EACH (b, bindings) {
            if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_TYPE))
                continue;
            struct slice_option text = bindings_row_direct_text(*b, p);
            if (text.some && slice_is(text.value, "progress"))
                return true;
        }
    }
    return false;
}

// A button look that fills its control, as the palette reads it.
static bool predicates_fill_look(struct slice name) {
    struct button_style_option style = generated_button_style(name);
    return style.some && slice_in(style.value.look, "fill", "soft", "ua");
}

// predicates.rs:220-234
bool predicates_plan_uses_android_palette(const struct plan *p) {
    if (predicates_plan_uses_colour_roles(p) || predicates_plan_uses_android_progress(p)
        || sites_needs_toggle(p) || sites_needs_slider(p) || predicates_plan_uses_refresh(p))
        return true;
    EACH (b, p->bindings) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_CARET_COLOR)
            && open_colours_caret_follows_host(p, *b))
            return true;
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_BUTTON_STYLE)
            && predicates_word_binding_active(p, *b, predicates_fill_look))
            return true;
    }
    return false;
}

// predicates.rs:346-348
bool predicates_plan_uses_color_scheme(const struct plan *p) {
    return predicates_binds_style(p,
                                  LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_COLOR_SCHEME));
}

// predicates.rs:351-353
bool predicates_plan_uses_accent_color(const struct plan *p) {
    return predicates_binds_style(p,
                                  LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_ACCENT_COLOR));
}

// predicates.rs:398-402
bool predicates_binds_style(const struct plan *p, struct generated_style_id_list styles) {
    EACH (b, p->bindings) {
        EACH (style, styles) {
            if (bindings_row_is_style(*b, *style))
                return true;
        }
    }
    return false;
}

// predicates.rs:473-483
static bool predicates_each_expanded(const struct plan *p, struct bindings_row b,
                                     const struct plan_value *value,
                                     bool (*check)(void *context, const struct plan_value *), void *context) {
    struct slice_option text = plan_value_as_str(value);
    if (!b.written && text.some && metrics_sheet(text.value).some) {
        for (uint32_t i = 0; i < METRIC_COLUMNS.count; i++) {
            struct plan_value_option column = style_in_column(p, b, value, METRIC_COLUMNS.at[i]);
            if (!column.some || !check(context, &column.value))
                return false;
        }
        return true;
    }
    return check(context, value);
}

// The state of one `all_closed` call, which each closed value of the binding is checked with.
struct predicates_closed {
    const struct plan *p;
    struct bindings_row b;
    bool (*check)(void *context, struct bindings_row, const struct plan_value *);
    void *context;
};

static bool predicates_closed_check(void *context, const struct plan_value *value) {
    struct predicates_closed *closed = context;
    return closed->check(closed->context, closed->b, value);
}

static bool predicates_closed_arm(void *context, struct plan_value value) {
    struct predicates_closed *closed = context;
    return predicates_each_expanded(closed->p, closed->b, &value, predicates_closed_check, closed);
}

// predicates.rs:485-495
bool predicates_all_closed(uint32_t select, const struct plan *p, struct bindings_row b,
                           bool allow_identical_arms,
                           bool (*check)(void *context, struct bindings_row, const struct plan_value *),
                           void *context) {
    struct predicates_closed closed = {p, b, check, context};
    return code_binding_closed_values_with(select, p, b, allow_identical_arms, predicates_closed_arm,
                                           &closed);
}

// Admission and palette selection both need the winning declarations on each side.
// predicates.rs:505-522
struct predicates_edge_x4_bindings_row_option_pair predicates_edges(const struct plan *p,
                                                                    const struct nodes_row *node) {
    struct predicates_edge_x4_bindings_row_option_pair out = {};
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        struct generated_style_id_option id = bindings_row_style_id(*b);
        if (!id.some)
            continue;
        if (id.value == GENERATED_STYLE_ID_TEXT_COLOR) {
            out.second = (struct bindings_row_option){true, *b};
            continue;
        }
        struct style_prop_id_option prop = style_selection_style_operand(id.value);
        struct size_option style_side =
            prop.some ? style_prop_id_border_style_side(prop.value) : (struct size_option){};
        struct size_option width_side =
            prop.some ? style_prop_id_border_width_side(prop.value) : (struct size_option){};
        struct paint_field_option field = paint_field(generated_style_id_name(id.value));
        if (style_side.some)
            out.first.at[style_side.value].style = (struct bindings_row_option){true, *b};
        else if (width_side.some)
            out.first.at[width_side.value].width = (struct bindings_row_option){true, *b};
        else if (field.some && field.value.kind == PAINT_FIELD_BORDER)
            out.first.at[field.value.border].ink = (struct bindings_row_option){true, *b};
    }
    return out;
}

// The colour roles of `predicates_plan_uses_colour_roles`: each helper is one closure of that function.

// Whether a theme row names `name`, or a role of the theme, and keeps a colour a binding must not
// decide (`theme_needs_role` of predicates.rs).
static bool predicates_theme_row_needs_role(const struct plan *p, const struct theme_row *row,
                                            struct slice name) {
    struct slice role = plan_str(p, row->role);
    bool matches_row = slice_equal_ignore_case(plan_str(p, row->name), name)
                       || (role.length && slice_equal_ignore_case(role, name));
    if (!matches_row)
        return false;
    if (modes_follows(p, row)) {
        struct slice_list texts = modes_slices(p, row);
        EACH (text, texts)
            if (!style_own_colour(*text))
                return true;
        return false;
    }
    struct slice_option fixed =
        row->kind == 0 ? style_theme_colour_value(p, name) : theme_fixed_literal(p, name);
    return row->slices.len != 0 || role.length != 0 || !fixed.some;
}

static bool predicates_theme_needs_role(const struct plan *p, struct slice raw) {
    struct slice name = slice_trim(raw);
    EACH (row, p->theme)
        if (predicates_theme_row_needs_role(p, row, name))
            return true;
    return false;
}

// The declaration of a value that the colour-role check keeps, or none (`parse_checked` of predicates.rs).
static struct computed_declaration_option predicates_roles_parse(const struct plan *p, struct bindings_row b,
                                                                 const struct plan_value *v) {
    if (v->kind == PLAN_VALUE_OPTION && !v->option)
        return (struct computed_declaration_option){true, {.kind = COMPUTED_DECLARATION_CLEAR}};
    struct slice_option text = plan_value_as_str(v);
    if (text.some && predicates_theme_needs_role(p, text.value))
        return (struct computed_declaration_option){};
    struct computed_declaration_slice_list_pair_option parsed =
        style_parse_with_roles_and_themes(p, b, v, (struct style_roles){STYLE_ROLES_SCENE});
    if (!parsed.some)
        return (struct computed_declaration_option){};
    EACH (name, parsed.value.second)
        if (predicates_theme_needs_role(p, *name))
            return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, parsed.value.first};
}

static bool predicates_roles_ink(const struct computed_declaration *d) {
    if (d->kind != COMPUTED_DECLARATION_SET)
        return false;
    switch (d->set.kind) {
    case VALUE_STYLE_VALUE_COLOR:
    case VALUE_STYLE_VALUE_COLOR_PAIR:
        return true;
    case VALUE_STYLE_VALUE_MODE_COLOR:
        return !d->set.mode_color.second;
    default:
        return false;
    }
}

// Whether a declaration of one mode keeps a role out of the paint.
static bool predicates_roles_free(const struct computed_declaration *d) {
    if (d->kind == COMPUTED_DECLARATION_CLEAR)
        return true;
    if (d->kind == COMPUTED_DECLARATION_PAINT) {
        const struct paint_op *op = &d->paint;
        bool fill_or_stroke = op->field.kind == PAINT_FIELD_FILL || op->field.kind == PAINT_FIELD_STROKE;
        return op->value.kind == PAINT_VALUE_PAIR || op->value.kind == PAINT_VALUE_NONE
               || (fill_or_stroke && op->value.kind == PAINT_VALUE_CURRENT);
    }
    return predicates_roles_ink(d);
}

static bool predicates_roles_free_arm(void *context, struct bindings_row b, const struct plan_value *v) {
    const struct plan *p = context;
    struct computed_declaration_option declared = predicates_roles_parse(p, b, v);
    if (!declared.some)
        return false;
    struct computed_declaration_list modes = computed_declaration_in_modes(&declared.value);
    EACH (m, modes)
        if (!predicates_roles_free(m))
            return false;
    return true;
}

static bool predicates_roles_shadow_arm(void *context, struct bindings_row b, const struct plan_value *v) {
    return predicates_roles_parse(context, b, v).some;
}

static bool predicates_roles_literal_ink(const struct plan *p, struct bindings_row b,
                                         const struct plan_value *v) {
    struct computed_declaration_option declared = predicates_roles_parse(p, b, v);
    return declared.some && predicates_roles_ink(&declared.value);
}

// The text binding's literal values, each checked as ink (`literal_ink` of predicates.rs).
struct predicates_roles_text {
    const struct plan *p;
    struct bindings_row b;
};

static bool predicates_roles_text_ink(void *context, const struct plan_value *v) {
    const struct predicates_roles_text *text = context;
    return predicates_roles_literal_ink(text->p, text->b, v);
}

static bool predicates_roles_silent_arm(void *context, struct bindings_row b, const struct plan_value *v) {
    struct computed_declaration_option d =
        style_parse_with_roles(context, b, v, (struct style_roles){STYLE_ROLES_SCENE});
    if (!d.some)
        return false;
    if (d.value.kind == COMPUTED_DECLARATION_CLEAR)
        return true;
    return d.value.kind == COMPUTED_DECLARATION_SET && d.value.set.kind == VALUE_STYLE_VALUE_KEYWORD
           && d.value.set.keyword <= 1;
}

// A width that is a literal zero (`zero` of predicates.rs).
static bool predicates_roles_zero(const struct plan *p, struct bindings_row b) {
    struct plan_value_option literal = code_binding_literal_value(p, b);
    if (!literal.some)
        return false;
    struct computed_declaration_option d = predicates_roles_parse(p, b, &literal.value);
    if (!d.some || d.value.kind != COMPUTED_DECLARATION_SET || d.value.set.kind != VALUE_STYLE_VALUE_FACTOR)
        return false;
    float number;
    memcpy(&number, &d.value.set.factor, sizeof number);
    return number == 0.0f;
}

// A shading that is a literal inset keyword (`inset` of predicates.rs).
static bool predicates_roles_inset(const struct plan *p, struct bindings_row b) {
    struct plan_value_option literal = code_binding_literal_value(p, b);
    if (!literal.some)
        return false;
    struct computed_declaration_option d =
        style_parse_with_roles(p, b, &literal.value, (struct style_roles){STYLE_ROLES_SCENE});
    return d.some && d.value.kind == COMPUTED_DECLARATION_SET && d.value.set.kind == VALUE_STYLE_VALUE_KEYWORD
           && d.value.set.keyword == 3;
}

// The state of the `safe` closure: the fallback and the inset of one side (predicates.rs).
struct predicates_roles_safe {
    const struct plan *p;
    bool fallback;
    bool inset;
};

static bool predicates_roles_safe_fixed(const struct predicates_roles_safe *safe,
                                        const struct computed_declaration *d) {
    if (d->kind == COMPUTED_DECLARATION_CLEAR)
        return safe->fallback;
    if (d->kind != COMPUTED_DECLARATION_PAINT)
        return false;
    switch (d->paint.value.kind) {
    case PAINT_VALUE_PAIR:
        return true;
    case PAINT_VALUE_CURRENT:
        return safe->fallback;
    case PAINT_VALUE_NONE:
        return safe->inset;
    default:
        return false;
    }
}

static bool predicates_roles_safe_arm(void *context, struct bindings_row b, const struct plan_value *v) {
    const struct predicates_roles_safe *safe = context;
    struct computed_declaration_option declared = predicates_roles_parse(safe->p, b, v);
    if (!declared.some)
        return false;
    struct computed_declaration_list modes = computed_declaration_in_modes(&declared.value);
    EACH (m, modes)
        if (!predicates_roles_safe_fixed(safe, m))
            return false;
    return true;
}

// predicates.rs:579-710
bool predicates_plan_uses_colour_roles(const struct plan *p) {
    EACH (b, p->bindings) {
        struct generated_style_id_option id = bindings_row_style_id(*b);
        if (!id.some)
            continue;
        switch (id.value) {
        case GENERATED_STYLE_ID_BACKGROUND_COLOR:
        case GENERATED_STYLE_ID_TEXT_COLOR:
        case GENERATED_STYLE_ID_TINT_COLOR:
        case GENERATED_STYLE_ID_FILL:
        case GENERATED_STYLE_ID_STROKE:
            if (!predicates_all_closed(0, p, *b, true, predicates_roles_free_arm, (void *)p))
                return true;
            break;
        case GENERATED_STYLE_ID_ACCENT_COLOR:
            return true;
        case GENERATED_STYLE_ID_BOX_SHADOW:
        case GENERATED_STYLE_ID_TEXT_SHADOW:
        case GENERATED_STYLE_ID_FILTER:
            if (!predicates_all_closed(LINKS_GUARD_CALLS, p, *b, true, predicates_roles_shadow_arm,
                                       (void *)p))
                return true;
            break;
        default:
            break;
        }
    }

    // The box inspector can prove zero width and inset shading only from literals.
    EACH (node, p->nodes) {
        struct predicates_edge_x4_bindings_row_option_pair edges = predicates_edges(p, node);
        bool fixed_text = false;
        if (edges.second.some) {
            struct plan_value_option literal = code_binding_literal_value(p, edges.second.value);
            struct predicates_roles_text ink_text = {p, edges.second.value};
            fixed_text = literal.some
                         && predicates_each_expanded(p, edges.second.value, &literal.value,
                                                     predicates_roles_text_ink, &ink_text);
        }
        for (size_t s = 0; s < 4; s++) {
            struct predicates_edge edge = edges.first.at[s];
            if (!edge.style.some)
                continue;
            struct bindings_row style = edge.style.value;
            if ((edge.width.some && predicates_roles_zero(p, edge.width.value))
                || predicates_all_closed(0, p, style, true, predicates_roles_silent_arm, (void *)p))
                continue;
            bool inset = predicates_roles_inset(p, style);
            bool fallback = fixed_text || inset;
            if (!edge.ink.some) {
                if (!fallback)
                    return true;
                continue;
            }
            // Without a fixed fallback the product must recognise distinct colour arms.
            struct predicates_roles_safe safe = {p, fallback, inset};
            if (!predicates_all_closed(STYLE_CHOICES, p, edge.ink.value, fallback, predicates_roles_safe_arm,
                                       &safe))
                return true;
        }
    }
    return false;
}

// predicates.rs:959-968
bool predicates_plan_uses_refresh(const struct plan *p) {
    EACH (node, p->nodes) {
        if (!native_tables_is_refresh_owner(node->node_type))
            continue;
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            if (plan_handler(p, node->handlers.start + i)->event == EVENT_KIND_REFRESH)
                return true;
        }
        for (uint32_t i = 0; i < node->bindings.len; i++) {
            if (native_tables_binding_is_refreshing(p, node->bindings.start + i))
                return true;
        }
    }
    return false;
}
