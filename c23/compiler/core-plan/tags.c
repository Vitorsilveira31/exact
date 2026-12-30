// engine/core-plan/src/tags.rs
#include "core-plan.h"

static enum generated_style_id FIXED_EFFECTS_1[] = {
    GENERATED_STYLE_ID_TRANSFORM,       GENERATED_STYLE_ID_TRANSLATE,   GENERATED_STYLE_ID_ROTATE,
    GENERATED_STYLE_ID_SCALE,           GENERATED_STYLE_ID_PERSPECTIVE, GENERATED_STYLE_ID_FILTER,
    GENERATED_STYLE_ID_BACKDROP_FILTER,
};
const struct generated_style_id_list FIXED_EFFECTS = {FIXED_EFFECTS_1, 7, 0};

static bool tags_known_margin(const struct plan *p, struct bindings_row b);
static struct style_prop_id_option tags_inline_start(bool regional, const struct plan *p,
                                                     const struct nodes_row *n);

// The position of a value in a sorted list, as `binary_search` finds it.
static bool tags_sorted_index(const struct u32_list *list, uint32_t value, uint32_t *index) {
    uint32_t low = 0, high = list->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (list->at[middle] == value) {
            *index = middle;
            return true;
        }
        if (list->at[middle] < value)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

// tags.rs:12-14
struct slice_option tags_literal(const struct plan *p, struct bindings_row b) {
    struct u32_option id = bytecode_direct(plan_code_at(p, b.expr), OPCODE_STR);
    if (!id.some)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(p, (struct str_id){id.value})};
}

// tags.rs:16-21
struct bindings_row_list tags(const struct plan *p, const struct nodes_row *n) {
    struct bindings_row_list out = {};
    EACH (id, bindings_range_iter(n->bindings)) {
        struct bindings_row b = plan_binding(p, *id);
        if (bindings_row_is_prop(b, GENERATED_PROP_ID_SEMANTIC_TAG))
            PUSH(&out, b);
    }
    return out;
}

// tags.rs:33-57
bool tags_conditional_scope(const struct plan *p, const struct nodes_row *n, struct slice word) {
    // A retained row republishes only changed fields. A second tag could leave stale margins.
    if (tags(p, n).count > 1 || (slice_is(word, "dd") && !tags_inline_start(true, p, n).some))
        return false;
    EACH (b, sites_node_bindings(p, n))
        if (!tags_known_margin(p, *b))
            return false;
    if (n->arm.some) {
        enum region_kind kind = plan_region(p, plan_arm(p, n->arm.value)->region)->kind;
        if (kind != REGION_KIND_WHEN && kind != REGION_KIND_EACH)
            return false;
    }
    // A shared body can inherit a different direction at each use.
    struct u32_option arm = n->arm;
    while (arm.some) {
        uint32_t id = plan_arm(p, arm.value)->region;
        if (plan_is_component_region(p, id))
            return false;
        arm = plan_region(p, id)->arm;
    }
    return true;
}

// The generated row can restore a margin only for values covered by its declarations.
static bool tags_is_margin(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_MARGIN_TOP || id == GENERATED_STYLE_ID_MARGIN_RIGHT
           || id == GENERATED_STYLE_ID_MARGIN_BOTTOM || id == GENERATED_STYLE_ID_MARGIN_LEFT
           || id == GENERATED_STYLE_ID_MARGIN_INLINE_START || id == GENERATED_STYLE_ID_MARGIN_INLINE_END;
}

// A margin value is fixed unless it is a theme token.
static bool tags_fixed_margin(const struct plan *p, struct plan_value value) {
    struct slice_option text = plan_value_as_str(&value);
    return !text.some || !theme_any_token(p, text.value).some;
}

struct tags_margin_context {
    const struct plan *p;
};

static bool tags_fixed_margin_add(void *context, struct plan_value value) {
    return tags_fixed_margin(((struct tags_margin_context *)context)->p, value);
}

// tags.rs:60-95
static bool tags_known_margin(const struct plan *p, struct bindings_row b) {
    if (b.kind != BINDING_KIND_STYLE)
        return true;
    struct generated_style_id_option id = generated_style_id_from_bit(b.id);
    if (!id.some || !tags_is_margin(id.value))
        return true;
    struct plan_value_option value = computed_literal_value(p, b);
    if (value.some)
        return tags_fixed_margin(p, value.value);
    struct plan_code_option expr = domain_value_expr(p, b);
    if (expr.some) {
        struct u32_option slot = bytecode_direct(plan_code_at(p, expr.value), OPCODE_LOAD_SLOT);
        if (slot.some) {
            struct u32_option hold = plan_route_hold_slot(p);
            if (domain_external_slot(p, slot.value) || (hold.some && hold.value == slot.value))
                return false;
        }
    }
    struct tags_margin_context context = {p};
    return code_binding_closed_values(p, b, tags_fixed_margin_add, &context);
}

// tags.rs:98-125
// The inline start side of a description whose inherited direction is fixed.
static struct style_prop_id_option tags_inline_start(bool regional, const struct plan *p,
                                                     const struct nodes_row *n) {
    struct nodes_row node = *n;
    for (;;) {
        struct bindings_row_list directions = {};
        EACH (b, sites_node_bindings(p, &node))
            if (bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION))
                PUSH(&directions, *b);
        if (directions.count) {
            // The last writer of the direction decides; a lone writer is the last one.
            struct slice_option word = tags_literal(p, *LAST(directions));
            if (!word.some)
                return (struct style_prop_id_option){};
            // A theme token or a second writer can change direction after the region fixes the side.
            if (regional && (directions.count > 1 || theme_any_token(p, word.value).some))
                return (struct style_prop_id_option){};
            if (slice_is(word.value, "ltr"))
                return (struct style_prop_id_option){true, STYLE_PROP_ID_MARGIN_LEFT};
            if (slice_is(word.value, "rtl"))
                return (struct style_prop_id_option){true, STYLE_PROP_ID_MARGIN_RIGHT};
            return (struct style_prop_id_option){};
        }
        struct u32_option parent = regional ? sites_enclosing_row(p, &node) : node.parent;
        if (!parent.some)
            return (struct style_prop_id_option){true, STYLE_PROP_ID_MARGIN_LEFT};
        node = plan_node(p, parent.value);
    }
}

// The state of a walk over the tags of one node, for `tags_inspect_word`.
struct tags_inspect_state {
    const struct plan *p;
    const struct nodes_row *n;
    const struct description_margins *descriptions;
    bool (*in_region)(void *context, struct nodes_row);
    void *in_region_context;
    void (*missing)(void *context, struct slice, size_t);
    void *missing_context;
    // Whether the tag is a literal, as opposed to one of the words that its values can be.
    bool literal_known;
    bool regional_description;
};

// One word that a tag can take: whether the node refuses it.
static void tags_inspect_word(void *context, struct slice word) {
    struct tags_inspect_state *s = context;
    const struct nodes_row *n = s->n;
    if (n->node_type != GENERATED_NODE_TYPE_VIEW)
        return;
    bool refused = false;
    if (slice_in(word, "table", "caption", "thead", "tbody", "tfoot", "tr", "th", "td")) {
        refused = !s->literal_known;
    } else if (slice_in(word, "dl", "dd")) {
        bool regional = s->in_region(s->in_region_context, *n);
        s->regional_description |= regional;
        refused = !s->literal_known
                  || (regional ? !(s->descriptions && s->descriptions->accepts(s->p, n, word))
                               : (slice_is(word, "dd") && !tags_inline_start(false, s->p, n).some));
    }
    if (refused)
        s->missing(s->missing_context, format("value.prop.semanticTag.{}", word), 1);
}

// tags.rs:128-171
// Report tag refusals and identify regional descriptions whose style writers must agree.
bool tags_inspect(const struct plan *p, const struct nodes_row *n,
                  const struct description_margins *descriptions,
                  bool (*in_region)(void *context, struct nodes_row), void *in_region_context,
                  void (*missing)(void *context, struct slice, size_t), void *missing_context) {
    struct tags_inspect_state state = {
        p, n, descriptions, in_region, in_region_context, missing, missing_context};
    EACH (b, tags(p, n)) {
        struct slice_option fixed = tags_literal(p, *b);
        state.literal_known = fixed.some;
        if (fixed.some)
            tags_inspect_word(&state, fixed.value);
        else if (!code_closed_words(p, *b, tags_inspect_word, &state))
            missing(missing_context, TEXT("value.prop.semanticTag"), 1);
    }
    return state.regional_description;
}

// tags.rs:173-190
bool tags_mount(const struct plan *p, struct core_turn *turn, struct slot_id node,
                const struct plan_value *value, struct core_fault *error) {
    struct slice_option word = value ? plan_value_as_str(value) : (struct slice_option){};
    if (!word.some || !slice_in(word.value, "dl", "dd"))
        return true;
    struct u32_option declared = core_turn_declaration(turn, node);
    if (!declared.some) {
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct nodes_row row = plan_node(p, declared.value);
    if (row.node_type != GENERATED_NODE_TYPE_VIEW)
        return true;
    struct style_rule_list rules = {};
    PUSH(&rules, style_rule_initial_content_box());
    tags_defaults(true, p, &row, &rules);
    struct style_ir ir = {};
    if (!style_ir_compile(rules, &ir, error))
        return false;
    return core_turn_set_layout_style(turn, node, style_site_new(ir), error);
}

// tags.rs:192-199
void tags_implied(struct style_rule_list *rules, struct style_prop_id property,
                  struct value_style_value value) {
    struct style_rule rule = style_rule_initial_content_box();
    rule.order = rules->count;
    rule.property = property;
    rule.operand = (struct style_operand){.kind = STYLE_OPERAND_IMPLIED, .implied = value};
    PUSH(rules, rule);
}

// tags.rs:214-222
bool tags_fixed_transition(const struct transitions *rows) {
    EACH (t, rows->value) {
        enum transition_property_kind kind = t->property.kind;
        if (kind == TRANSITION_PROPERTY_ALL || kind == TRANSITION_PROPERTY_FILTER
            || kind == TRANSITION_PROPERTY_TRANSFORM)
            return true;
        if (kind == TRANSITION_PROPERTY_PROPERTY) {
            enum property_property property = t->property.property;
            if (property == PROPERTY_PROPERTY_TRANSLATE || property == PROPERTY_PROPERTY_ROTATE
                || property == PROPERTY_PROPERTY_SCALE)
                return true;
        }
    }
    return false;
}

// The transitions of a text that the result of a binding can be.
static bool tags_fixed_transition_text(void *context, struct slice text) {
    (void)context;
    struct transitions parsed = {};
    struct parse_error error = {};
    return transitions_parse(text, &parsed, &error) && tags_fixed_transition(&parsed);
}

// One binding of a boundary node, for `tags_fixed_boundary`.
static bool tags_fixed_boundary_binding(const struct plan *p, struct bindings_row b) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_TRANSITION))
        return domain_result_has(p, b.expr, tags_fixed_transition_text, nullptr);
    if (bindings_row_is_prop(b, GENERATED_PROP_ID_NAVIGATION_PRESENTATION)) {
        struct slice_option text = tags_literal(p, b);
        return text.some && slice_in(text.value, "sheet", "modal");
    }
    if (bindings_row_is_prop(b, GENERATED_PROP_ID_POPOVER))
        return true;
    struct slice_option text = tags_literal(p, b);
    return bindings_row_is_prop(b, GENERATED_PROP_ID_SEMANTIC_TAG) && text.some
           && slice_is(text.value, "dialog");
}

// tags.rs:227-240
bool tags_fixed_boundary(const struct plan *p, const struct nodes_row *n) {
    EACH (b, sites_node_bindings(p, n))
        if (tags_fixed_boundary_binding(p, *b))
            return true;
    return false;
}

// Whether a value of `perspective` is set: any value but zero, as the Rust compares it.
static bool tags_perspective_set(const struct plan *p, struct bindings_row b) {
    struct plan_value_option value = computed_literal_value(p, b);
    if (!value.some)
        return true;
    if (value.value.kind == PLAN_VALUE_NUMBER)
        return value.value.number != 0.;
    struct slice_option text = plan_value_as_str(&value.value);
    if (!text.some)
        return false;
    struct slice s = slice_trim(text.value);
    struct slice number = s;
    slice_strip_suffix(s, TEXT("px"), &number);
    float parsed;
    bool zero = slice_f32(number, &parsed) && parsed == 0.0f;
    return !slice_equal_ignore_case(s, TEXT("none")) && !slice_is(s, "unset") && !zero;
}

static bool tags_is_fixed_effect(enum generated_style_id id) {
    EACH (effect, FIXED_EFFECTS)
        if (*effect == id)
            return true;
    return false;
}

// One binding of a node that contains a fixed element, for `tags_contains_fixed`.
static bool tags_contains_fixed_binding(const struct plan *p, struct bindings_row b) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_PERSPECTIVE))
        return tags_perspective_set(p, b);
    struct generated_style_id_option id = bindings_row_style_id(b);
    if (!id.some || !tags_is_fixed_effect(id.value))
        return false;
    struct slice_option text = tags_literal(p, b);
    return !text.some || !slice_in(text.value, "none", "unset");
}

// tags.rs:243-261
bool tags_contains_fixed(const struct plan *p, const struct nodes_row *n) {
    if (tags_fixed_boundary(p, n))
        return true;
    EACH (b, sites_node_bindings(p, n))
        if (tags_contains_fixed_binding(p, *b))
            return true;
    return false;
}

// tags.rs:263-280
void tags_defaults(bool regional, const struct plan *p, const struct nodes_row *n,
                   struct style_rule_list *rules) {
    if (n->node_type != GENERATED_NODE_TYPE_VIEW)
        return;
    struct bindings_row_list tag_list = tags(p, n);
    struct bindings_row *last = LAST(tag_list);
    struct slice_option tag = last ? tags_literal(p, *last) : (struct slice_option){};
    if (tag.some && slice_is(tag.value, "dl")) {
        tags_implied(rules, STYLE_PROP_ID_MARGIN_TOP,
                     (struct value_style_value){.kind = VALUE_STYLE_VALUE_EM, .em = float_bits(1.0f)});
        tags_implied(rules, STYLE_PROP_ID_MARGIN_BOTTOM,
                     (struct value_style_value){.kind = VALUE_STYLE_VALUE_EM, .em = float_bits(1.0f)});
    } else if (tag.some && slice_is(tag.value, "dd")) {
        struct style_prop_id_option side = tags_inline_start(regional, p, n);
        if (side.some)
            tags_implied(rules, side.value,
                         (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 40 * 64});
    }
}

// The text of a literal property of a node.
static struct slice_option tags_sheet_word(const struct plan *p, const struct nodes_row *node,
                                           enum generated_prop_id prop) {
    struct str_id_option id = sites_literal_prop(p, node, prop);
    return id.some ? (struct slice_option){true, plan_str(p, id.value)} : (struct slice_option){};
}

static bool tags_sheet_word_is(const struct plan *p, const struct nodes_row *node,
                               enum generated_prop_id prop, struct slice text) {
    struct slice_option word = tags_sheet_word(p, node, prop);
    return word.some && slice_equal(word.value, text);
}

// Whether a node has no style and no font of its own that a platform layout would replace.
static bool tags_sheet_plain(const struct plan *p, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(p, node))
        if (b->written
            && (b->kind == BINDING_KIND_STYLE || bindings_row_is_prop(*b, GENERATED_PROP_ID_FONT_SHORTHAND)))
            return false;
    return true;
}

// tags.rs:284-332
// Only a lone heading at the top of a sheet gets the platform layout. A
// branch or component beside the heading can introduce another child later.
struct u32_list tags_sheet_headers(const struct plan *p) {
    struct u32_list headers = {};
    EACH (title, p->nodes) {
        if (!title->parent.some)
            continue;
        uint32_t id = title->parent.value;
        if (title->order != 0 || title->node_type != GENERATED_NODE_TYPE_TEXT)
            continue;
        struct nodes_row header = plan_node(p, id);
        if (!header.parent.some)
            continue;
        struct nodes_row parent = plan_node(p, header.parent.value);
        if (header.order != 0
            || !tags_sheet_word_is(p, title, GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("heading"))
            || !tags_sheet_word_is(p, &header, GENERATED_PROP_ID_SEMANTIC_TAG, TEXT("header"))
            || !tags_sheet_plain(p, &header) || !tags_sheet_plain(p, title)
            || !native_tables_sheet_dialog(p, &parent))
            continue;
        PUSH(&headers, id);
    }
    if (headers.count) {
        SORT(&headers, u32_order);
        DEDUP(&headers, u32_order);
        struct u32_list parents = {};
        EACH (node, p->nodes)
            if (node->order != 0 && node->parent.some)
                PUSH(&parents, node->parent.value);
        EXTEND(&parents, sites_mount_parents(p));
        EACH (parent, parents) {
            uint32_t at;
            if (tags_sorted_index(&headers, *parent, &at)) {
                REMOVE(&headers, at, 1);
                if (!headers.count)
                    break;
            }
        }
    }
    return headers;
}

// The headings of a sheet, and the style that each one takes.
struct tags_sheet_capture {
    struct u32_list declarations;
    struct style_site style;
};

static struct style_site_option tags_sheet_site(void *context, uint32_t id) {
    struct tags_sheet_capture *capture = context;
    uint32_t at;
    if (!tags_sorted_index(&capture->declarations, id, &at))
        return (struct style_site_option){};
    return (struct style_site_option){true, style_site_clone(&capture->style)};
}

static struct style_rule tags_sheet_rule(struct style_prop_id property, struct value_style_value value) {
    struct style_rule rule = style_rule_initial_content_box();
    rule.property = property;
    rule.operand = style_operand_binding(value, property.value == STYLE_PROP_ID_TEXT_ALIGN.value);
    return rule;
}

// tags.rs:337-372
struct style_site_lookup tags_prepare_headers(const struct plan *p) {
    struct u32_list declarations = tags_sheet_headers(p);
    if (!declarations.count)
        return (struct style_site_lookup){};
    const struct value_style_value justify_center = {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 3};
    const struct value_style_value text_center = {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 2};
    const struct value_style_value border_box = {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 1};
    // Keep the heading clear of the corners when it wraps past the minimum height.
    struct style_rule_list rules = {};
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_DISPLAY, (struct value_style_value){.kind = VALUE_STYLE_VALUE_DISPLAY,
                                                                           .display = VALUE_DISPLAY_FLEX}));
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_ALIGN, (struct value_style_value){.kind = VALUE_STYLE_VALUE_ALIGN,
                                                                         .align = VALUE_ALIGN_CENTER}));
    PUSH(&rules, tags_sheet_rule(STYLE_PROP_ID_JUSTIFY, justify_center));
    // UIKit needs the alignment in the text row to centre wrapped lines.
    PUSH(&rules, tags_sheet_rule(STYLE_PROP_ID_TEXT_ALIGN, text_center));
    PUSH(&rules, tags_sheet_rule(STYLE_PROP_ID_BOX_SIZING, border_box));
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_MIN_HEIGHT,
                         (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 56 * 64}));
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_PAD_LEFT,
                         (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 20 * 64}));
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_PAD_RIGHT,
                         (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 20 * 64}));
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_PAD_TOP,
                         (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 12 * 64}));
    PUSH(&rules,
         tags_sheet_rule(STYLE_PROP_ID_PAD_BOTTOM,
                         (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 12 * 64}));
    struct style_ir ir = {};
    struct core_fault error = {};
    if (!style_ir_compile(rules, &ir, &error))
        UNREACHABLE("sheet header defaults");
    struct tags_sheet_capture capture = {declarations, style_site_new(ir)};
    struct tags_sheet_capture *boxed = BOX(capture);
    return (struct style_site_lookup){tags_sheet_site, boxed};
}
