// engine/core-plan/src/lists/geometry.rs
#include "../core-plan.h"

static bool geometry_block_binding_false(const struct plan *p, uint32_t id, struct bindings_row b);
static bool geometry_flow_block_false(const struct plan *p, uint32_t id);
static struct i32_list_option geometry_exact_block_heights_false(const struct plan *p, uint32_t id);
static bool geometry_full_column_height_false(const struct plan *p, uint32_t id,
                                              bool (*fixed_children)(void *context, size_t, size_t),
                                              void *context);
static bool geometry_exact_eager_height_false(const struct plan *p, uint32_t id);
static bool geometry_local_values_false(const struct plan *p, uint32_t site, struct bindings_row b,
                                        bool (*allows)(void *context, const struct plan_value *),
                                        void *context);
static bool geometry_keyed_min_width_false(const struct plan *p, uint32_t port);

static int geometry_i32_order(const void *a, const void *b) {
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return (x > y) - (x < y);
}

static bool geometry_is_block(void *context, const struct plan_value *v) {
    (void)context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && slice_is(text.value, "block");
}

// geometry.rs:29-35
static bool geometry_block_binding_false(const struct plan *p, uint32_t id, struct bindings_row b) {
    if (b.kind == BINDING_KIND_PROP)
        return geometry_placed_by_parent(b);
    return b.id != GENERATED_STYLE_ID_DISPLAY
           || geometry_local_values_false(p, id, b, geometry_is_block, nullptr);
}

static bool geometry_is_static_or_relative(void *context, const struct plan_value *v) {
    (void)context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && (slice_is(text.value, "static") || slice_is(text.value, "relative"));
}

// geometry.rs:37-49
static bool geometry_flow_block_false(const struct plan *p, uint32_t id) {
    struct generated_node_type_option type = generated_node_type_from_wire(plan_node(p, id).node_type);
    if (!type.some || (type.value != GENERATED_NODE_TYPE_VIEW && type.value != GENERATED_NODE_TYPE_LIST))
        return false;
    if (lists_enabled(p, id))
        return false;
    struct bindings_row_list rows = lists_bindings(p, id);
    EACH (b, rows) {
        struct generated_style_id_option style = bindings_row_style_id(*b);
        if (style.some && style.value == GENERATED_STYLE_ID_SAFE_AREA)
            return false;
        if (style.some && style.value == GENERATED_STYLE_ID_POSITION_TYPE) {
            if (!geometry_local_values_false(p, id, *b, geometry_is_static_or_relative, nullptr))
                return false;
        } else if (!geometry_block_binding_false(p, id, *b)) {
            return false;
        }
    }
    return true;
}

static bool geometry_collect_height(void *context, const struct plan_value *v) {
    struct i32_list *heights = context;
    struct i32_option units = geometry_layout_units(v);
    if (units.some)
        PUSH(heights, units.value);
    return units.some;
}

// geometry.rs:52-81
static struct i32_list_option geometry_exact_block_heights_false(const struct plan *p, uint32_t id) {
    // A border style alone can consume the default width inside the declared height.
    struct u32_option outer = sites_enclosing(p, id);
    bool in_flow;
    if (outer.some) {
        in_flow = geometry_flow_block_false(p, outer.value);
    } else {
        // A component body or slot fill can mount in a flex container without a declared parent.
        in_flow = !plan_node(p, id).arm.some;
    }
    if (!in_flow || !geometry_flow_block_false(p, id))
        return (struct i32_list_option){};
    struct i32_list heights = {};
    struct generated_style_id_bindings_row_pair_list pairs = lists_style_bindings(p, id);
    EACH (pair, pairs) {
        enum generated_style_id key = pair->first;
        if (key == GENERATED_STYLE_ID_HEIGHT) {
            if (!geometry_local_values_false(p, id, pair->second, geometry_collect_height, &heights))
                return (struct i32_list_option){};
        } else if (key == GENERATED_STYLE_ID_MIN_HEIGHT || key == GENERATED_STYLE_ID_MAX_HEIGHT) {
            if (!geometry_matching_height_limit(p, id, key))
                return (struct i32_list_option){};
        } else if (key == GENERATED_STYLE_ID_PADDING_TOP || key == GENERATED_STYLE_ID_PADDING_BOTTOM
                   || key == GENERATED_STYLE_ID_BORDER_WIDTH_TOP
                   || key == GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM
                   || key == GENERATED_STYLE_ID_BORDER_STYLE_TOP
                   || key == GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM) {
            return (struct i32_list_option){};
        }
    }
    SORT(&heights, geometry_i32_order);
    DEDUP(&heights, geometry_i32_order);
    if (!heights.count)
        return (struct i32_list_option){};
    return (struct i32_list_option){true, heights};
}

static bool geometry_has_layout_units(void *context, const struct plan_value *v) {
    (void)context;
    return geometry_layout_units(v).some;
}

static bool geometry_is_word(void *context, const struct plan_value *v) {
    struct slice *word = context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && slice_equal(text.value, *word);
}

static bool geometry_keyword_false(const struct plan *p, uint32_t node, struct bindings_row b,
                                   struct slice word) {
    return geometry_local_values_false(p, node, b, geometry_is_word, &word);
}

static bool geometry_column_binding_false(const struct plan *p, uint32_t track, uint32_t id, uint32_t node,
                                          struct bindings_row b) {
    if (b.kind == BINDING_KIND_PROP)
        return geometry_block_binding_false(p, node, b);
    struct generated_style_id_option style = generated_style_id_from_bit(b.id);
    if (!style.some)
        return true;
    switch (style.value) {
    case GENERATED_STYLE_ID_DISPLAY:
        return geometry_keyword_false(p, node, b, TEXT("flex"));
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
        return geometry_keyword_false(p, node, b, TEXT("column"));
    case GENERATED_STYLE_ID_HEIGHT:
        if (node == id)
            return geometry_keyword_false(p, node, b, TEXT("100%"));
        return geometry_local_values_false(p, node, b, geometry_has_layout_units, nullptr);
    case GENERATED_STYLE_ID_POSITION_TYPE:
        return geometry_keyword_false(p, node, b, TEXT("static"))
               || geometry_keyword_false(p, node, b, TEXT("relative"));
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
        return node == track && geometry_matching_height_limit(p, track, style.value);
    case GENERATED_STYLE_ID_SAFE_AREA:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
        return false;
    default:
        return true;
    }
}

static bool geometry_all_blocks_false(const struct plan *p, uint32_t id) {
    struct bindings_row_list rows = lists_bindings(p, id);
    EACH (b, rows) {
        if (!geometry_block_binding_false(p, id, *b))
            return false;
    }
    return true;
}

// geometry.rs:112-157
static bool geometry_full_column_height_false(const struct plan *p, uint32_t id,
                                              bool (*fixed_children)(void *context, size_t, size_t),
                                              void *context) {
    // With no other flex items or insets, the whole track is available to the fill.
    struct u32_option parent = plan_node(p, id).parent;
    if (!parent.some)
        return false;
    uint32_t track = parent.value;
    bool required = lists_style(p, track, GENERATED_STYLE_ID_DISPLAY).some
                    && lists_style(p, track, GENERATED_STYLE_ID_FLEX_DIRECTION).some
                    && lists_style(p, track, GENERATED_STYLE_ID_HEIGHT).some;
    if (!fixed_children(context, track, 1) || !fixed_children(context, id, 0))
        return false;
    struct u32_option outer = sites_enclosing(p, track);
    if (!outer.some || !geometry_flow_block_false(p, outer.value) || !required)
        return false;
    uint32_t nodes[2] = {track, id};
    for (size_t i = 0; i < 2; i++) {
        uint32_t node = nodes[i];
        if (plan_node(p, node).node_type != GENERATED_NODE_TYPE_VIEW)
            return false;
        struct bindings_row_list rows = lists_bindings(p, node);
        EACH (b, rows) {
            if (!geometry_column_binding_false(p, track, id, node, *b))
                return false;
        }
    }
    return true;
}

static bool geometry_is_eager_height(void *context, const struct plan_value *v) {
    struct i32_list *bases = context;
    return geometry_eager_height_value(v, *bases);
}

// geometry.rs:159-177
static bool geometry_exact_eager_height_false(const struct plan *p, uint32_t id) {
    if (plan_node(p, id).node_type != GENERATED_NODE_TYPE_VIEW || !geometry_flow_block_false(p, id))
        return false;
    struct u32_option parent = sites_enclosing(p, id);
    if (!parent.some)
        return false;
    struct i32_list_option bases = geometry_exact_block_heights_false(p, parent.value);
    if (!bases.some)
        return false;
    // An implied limit can clamp the height between grid points.
    struct generated_style_id_bindings_row_pair_list pairs = lists_style_bindings(p, id);
    EACH (pair, pairs) {
        if (pair->first == GENERATED_STYLE_ID_HEIGHT) {
            if (!geometry_local_values_false(p, id, pair->second, geometry_is_eager_height, &bases.value))
                return false;
        } else if (pair->first == GENERATED_STYLE_ID_MIN_HEIGHT
                   || pair->first == GENERATED_STYLE_ID_MAX_HEIGHT) {
            if (!geometry_local_values_false(p, id, pair->second, geometry_has_layout_units, nullptr))
                return false;
        }
    }
    return true;
}

static bool geometry_sibling(uint32_t port, uint32_t arm, struct u32_option parent, struct u32_option owner) {
    if (parent.some)
        return parent.value == port;
    return owner.some && owner.value == arm;
}

static bool geometry_text_is(const struct plan_value *v, const char *text) {
    struct slice_option s = plan_value_as_str(v);
    return s.some && slice_is(s.value, text);
}

struct geometry_accept {
    const struct plan *p;
    bool (*allows)(void *context, const struct plan_value *);
    void *context;
};

// A value that names a theme token is not a literal here, whatever `allows` says.
static bool geometry_accepted(struct geometry_accept *accept, const struct plan_value *v) {
    struct slice_option text = plan_value_as_str(v);
    if (text.some && theme_any_token(accept->p, text.value).some)
        return false;
    return accept->allows(accept->context, v);
}

static bool geometry_accept_value(void *context, struct plan_value v) {
    return geometry_accepted(context, &v);
}

static bool geometry_instruction_scoped_false(const struct plan *p, struct u32_option arm, bool direct,
                                              const struct bytecode_instruction *step) {
    switch (step->op) {
    // A derive can hide a caller's argument or alias a slot supplied by the host.
    case OPCODE_LOAD_DERIVE:
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_LOCAL:
    case OPCODE_BIND_LOCAL:
    case OPCODE_DROP_LOCAL:
        return false;
    // List geometry requires an item in the row's own arm chain.
    case OPCODE_LOAD_BOUND:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_INDEX:
        return display_scope_guard_payload_false(true, p, nullptr, arm, step->args.at[0], step->op)
               != nullptr;
    case OPCODE_LOAD_SLOT: {
        uint32_t slot = (uint32_t)step->args.at[0];
        return display_scope_guard_slot(false, p, arm, slot, false).some
               && (!direct || !domain_external_slot(p, slot));
    }
    default:
        return true;
    }
}

// geometry.rs:224-263
static bool geometry_local_values_false(const struct plan *p, uint32_t site, struct bindings_row b,
                                        bool (*allows)(void *context, const struct plan_value *),
                                        void *context) {
    struct geometry_accept accept = {p, allows, context};
    struct plan_value_option literal = computed_literal_value(p, b);
    if (literal.some)
        return geometry_accepted(&accept, &literal.value);
    struct u8_list code = plan_code_at(p, b.expr);
    bool direct = bytecode_direct(code, OPCODE_LOAD_SLOT).some;
    struct u32_option arm = plan_node(p, site).arm;
    struct bytecode_instruction_list steps = code_scan_instructions(code);
    EACH (step, steps) {
        if (!geometry_instruction_scoped_false(p, arm, direct, step))
            return false;
    }
    bool minimum = b.id == GENERATED_STYLE_ID_MIN_WIDTH;
    return domain_values(0, p, b, (struct u32_option){}, minimum, false, geometry_accept_value, &accept);
}

static bool geometry_is_positive_width(void *context, const struct plan_value *v) {
    (void)context;
    struct i32_option units = geometry_layout_units(v);
    return units.some && units.value > 0;
}

static bool geometry_is_static(void *context, const struct plan_value *v) {
    (void)context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && slice_is(text.value, "static");
}

// geometry.rs:265-303
static bool geometry_keyed_min_width_false(const struct plan *p, uint32_t port) {
    struct u32_u32_pair row_template = {};
    struct slice error = {};
    if (!geometry_single_row_template(p, port, &row_template, &error))
        return false;
    uint32_t arm = row_template.first;
    uint32_t row = row_template.second;
    if (plan_node(p, row).node_type != GENERATED_NODE_TYPE_VIEW)
        return false;
    // Uses and slot outlets contribute children outside the node table.
    EACH (use, p->component_uses) {
        if (geometry_sibling(port, arm, use->parent, use->arm))
            return false;
    }
    EACH (slot, p->component_slots) {
        if (geometry_sibling(port, arm, slot->parent, slot->arm))
            return false;
    }
    if (!geometry_all_blocks_false(p, port) || !geometry_all_blocks_false(p, row))
        return false;
    bool positive = false;
    struct generated_style_id_bindings_row_pair_list pairs = lists_style_bindings(p, row);
    EACH (pair, pairs) {
        enum generated_style_id key = pair->first;
        if (key == GENERATED_STYLE_ID_MIN_WIDTH) {
            if (!pair->second.written
                || !geometry_local_values_false(p, row, pair->second, geometry_is_positive_width, nullptr))
                return false;
            positive = true;
        } else if (key == GENERATED_STYLE_ID_POSITION_TYPE) {
            if (!geometry_local_values_false(p, row, pair->second, geometry_is_static, nullptr))
                return false;
        } else if (key == GENERATED_STYLE_ID_MARGIN_LEFT || key == GENERATED_STYLE_ID_MARGIN_RIGHT
                   || key == GENERATED_STYLE_ID_MARGIN_INLINE_START
                   || key == GENERATED_STYLE_ID_MARGIN_INLINE_END || key == GENERATED_STYLE_ID_TRANSLATE
                   || key == GENERATED_STYLE_ID_TRANSLATE_PERCENT || key == GENERATED_STYLE_ID_TRANSLATE_Z
                   || key == GENERATED_STYLE_ID_SCALE) {
            return false;
        }
    }
    return positive;
}

static bool value_absolute(void *context, const struct plan_value *v) {
    (void)context;
    return geometry_absolute(v);
}

static bool value_zero(void *context, const struct plan_value *v) {
    (void)context;
    struct f64_option n = lists_fixed(v);
    return (n.some && n.value == 0.0) || geometry_text_is(v, "auto") || geometry_text_is(v, "0")
           || geometry_text_is(v, "0%");
}

static bool value_absolute_or_zero(void *context, const struct plan_value *v) {
    return value_absolute(context, v) || value_zero(context, v);
}

static bool value_absolute_or_unwindowed_zero(void *context, const struct plan_value *v) {
    return value_absolute(context, v) || (!*(const bool *)context && value_zero(context, v));
}

static bool value_corner(void *context, const struct plan_value *v) {
    (void)context;
    return lists_fixed(v).some || geometry_text_is(v, "0%");
}

static bool value_not_flex(void *context, const struct plan_value *v) {
    (void)context;
    return !geometry_text_is(v, "flex");
}

static bool value_is_grid(void *context, const struct plan_value *v) {
    (void)context;
    return geometry_text_is(v, "grid");
}

static bool value_not_rtl(void *context, const struct plan_value *v) {
    (void)context;
    return !geometry_text_is(v, "rtl");
}

static bool value_not_centred_or_end(void *context, const struct plan_value *v) {
    (void)context;
    return !(geometry_text_is(v, "center") || geometry_text_is(v, "end") || geometry_text_is(v, "flex-end"));
}

static bool value_scroll_overflow(void *context, const struct plan_value *v) {
    (void)context;
    return geometry_text_is(v, "auto") || geometry_text_is(v, "scroll") || geometry_text_is(v, "hidden");
}

static bool value_positive(void *context, const struct plan_value *v) {
    (void)context;
    struct f64_option n = lists_fixed(v);
    return n.some && n.value > 0.0;
}

static bool value_non_zero(void *context, const struct plan_value *v) {
    (void)context;
    struct f64_option n = lists_fixed(v);
    return !(n.some && n.value == 0.0);
}

static bool value_nonnegative(void *context, const struct plan_value *v) {
    (void)context;
    struct f64_option n = lists_fixed(v);
    return n.some && n.value >= 0.0;
}

static bool value_auto(void *context, const struct plan_value *v) {
    (void)context;
    return geometry_text_is(v, "auto");
}

static bool value_static(void *context, const struct plan_value *v) {
    (void)context;
    return geometry_text_is(v, "static");
}

// `style(p, id, Width).is_some_and(...)` for the first of `Width` and `MinWidth` that is set in
// every value to a positive fixed length.
static bool geometry_positive_width(const struct plan *p, uint32_t id) {
    enum generated_style_id keys[2] = {GENERATED_STYLE_ID_WIDTH, GENERATED_STYLE_ID_MIN_WIDTH};
    for (uint32_t i = 0; i < 2; i++) {
        struct bindings_row_option b = lists_style(p, id, keys[i]);
        if (b.some && lists_every_value(p, b.value, value_positive, NULL))
            return true;
    }
    return false;
}

static struct admission_site geometry_node_site(uint32_t id) {
    return (struct admission_site){.kind = ADMISSION_SITE_NODE, .node = id};
}

// The refusal of one style that a box writes, or empty when the box is allowed it.
static struct slice geometry_box_refusal(enum generated_style_id key, struct bindings_row b, bool window,
                                         bool root_list, bool block, bool horizontal, bool flex,
                                         const struct plan *p) {
    struct slice refusal = {};
    switch (key) {
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
        if (root_list && !lists_every_value(p, b, value_zero, NULL))
            refusal = TEXT("list.root-inset");
        break;
    case GENERATED_STYLE_ID_DIRECTION:
        if (root_list && !lists_every_value(p, b, value_not_rtl, NULL))
            refusal = TEXT("list.root-direction");
        break;
    case GENERATED_STYLE_ID_OVERFLOW_Y:
        if (!window && !lists_every_value(p, b, value_scroll_overflow, NULL))
            refusal = TEXT("list.scroll-overflow");
        break;
    case GENERATED_STYLE_ID_ALIGN_CONTENT:
        if (!lists_every_value(p, b, value_not_centred_or_end, NULL))
            refusal = TEXT("list.content-alignment");
        break;
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
        if (block && !lists_every_value(p, b, value_zero, NULL))
            refusal = TEXT("list.collapsing-margin");
        break;
    case GENERATED_STYLE_ID_FLEX_BASIS:
        if (flex && !lists_every_value(p, b, value_absolute_or_zero, NULL))
            refusal = TEXT("list.percentage-box");
        break;
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
        if (horizontal && !lists_every_value(p, b, value_absolute_or_unwindowed_zero, (void *)&window))
            refusal = TEXT("list.percentage-box");
        break;
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
        if (!lists_every_value(p, b, value_absolute, NULL)
            && (window || !lists_every_value(p, b, value_corner, NULL)))
            refusal = TEXT("list.percentage-box");
        break;
    default:
        break;
    }
    return refusal;
}

// geometry.rs:427-520
void geometry_box_shape_false(const struct plan *p, uint32_t id, bool window,
                              void (*count)(void *context, struct slice, struct admission_site),
                              void *context) {
    struct nodes_row node = plan_node(p, id);
    struct u32_option parent = template_layout_parent(p, &node);
    struct bindings_row_option display = {};
    if (parent.some)
        display = lists_style(p, parent.value, GENERATED_STYLE_ID_DISPLAY);
    bool flex = display.some && !lists_every_value(p, display.value, value_not_flex, NULL);
    bool horizontal = flex && parent.some && lists_horizontal_direction(p, parent.value);
    bool block = !flex && !(display.some && lists_every_value(p, display.value, value_is_grid, NULL));
    if (parent.some) {
        struct generated_node_type_option parent_type =
            generated_node_type_from_wire(plan_node(p, parent.value).node_type);
        if (parent_type.some
            && (parent_type.value == GENERATED_NODE_TYPE_SCROLL_VIEW
                || parent_type.value == GENERATED_NODE_TYPE_LIST))
            block = false;
    }
    struct bindings_row_option width = lists_style(p, id, GENERATED_STYLE_ID_WIDTH);
    bool possibly_zero = width.some && !lists_every_value(p, width.value, value_non_zero, NULL);
    if (!window && (horizontal || possibly_zero) && !geometry_positive_width(p, id)) {
        // A zero-area child cannot supply a scrollable overflow rectangle. Its
        // height still contributes to the current engine's eager content size.
        bool rows_have_width = true;
        bool has_region = false;
        EACH (r, p->regions)
            if (r->parent.some && r->parent.value == id)
                has_region = true;
        if (has_region) {
            rows_have_width = geometry_keyed_min_width_false(p, id);
        } else {
            for (uint32_t i = 0; i < p->nodes.count; i++) {
                const struct nodes_row *n = &p->nodes.at[i];
                if (n->parent.some && n->parent.value == id && !geometry_positive_width(p, i)) {
                    rows_have_width = false;
                    break;
                }
            }
        }
        if (!(rows_have_width || (horizontal && geometry_positive_flex_width(p, id))))
            count(context, TEXT("list.eager-cross-size"), geometry_node_site(id));
    }
    bool root_list = !parent.some;
    EACH (w, lists_written_styles(p, id)) {
        struct slice refusal =
            geometry_box_refusal(w->second, w->third, window, root_list, block, horizontal, flex, p);
        if (refusal.length)
            count(context, refusal, w->first);
    }
}

// The context of a row's inset test of a percentage padding or margin.
struct row_inset_context {
    const struct plan *p;
    bool window;
    enum generated_style_id key;
    struct bindings_row b;
};

static bool row_inset_allowed(void *context, struct slice text) {
    const struct row_inset_context *c = context;
    if (!slice_is(text, "0%"))
        return !slice_contains(text, TEXT("%"));
    // A shorthand can vary horizontally and leave both vertical arms equal.
    return !c->window
           || ((c->key == GENERATED_STYLE_ID_PADDING_TOP || c->key == GENERATED_STYLE_ID_PADDING_BOTTOM)
               && bytecode_direct(plan_code_at(c->p, c->b.expr), OPCODE_STR).some
               && !theme_any_token(c->p, TEXT("0%")).some);
}

// The context of a row's height test: the value allowed is absolute, or a full
// 100% strip height when the key is the height.
struct row_height_context {
    const struct plan *p;
    uint32_t port;
    uint32_t id;
    enum generated_style_id key;
    const struct style_unit *styles;
};

static bool row_height_allowed(void *context, const struct plan_value *v) {
    const struct row_height_context *c = context;
    if (geometry_absolute(v))
        return true;
    return c->key == GENERATED_STYLE_ID_HEIGHT && geometry_text_is(v, "100%")
           && geometry_full_strip_height(c->p, c->port, c->id, c->styles);
}

// The nearest box above the row that is a fixed height or an indefinite flex row decides, and
// only an indefinite flex row says yes.
static bool geometry_window_flex_height(const struct plan *p, uint32_t id, uint32_t port) {
    EACH (n, lists_ancestors(p, id)) {
        if (*n == port)
            break;
        if (geometry_fixed_height(p, *n))
            return false;
        if (geometry_indefinite_flex_row(p, *n))
            return true;
    }
    return false;
}

static bool geometry_below(const struct plan *p, uint32_t id, uint32_t port) {
    EACH (n, lists_ancestors(p, id))
        if (*n == port)
            return true;
    return false;
}

// Both the flow of eager siblings and the measured index add each row's extent.
// Resolve authored nodes through region arms so conditional descendants count too.
// geometry.rs:576-661
void geometry_row_geometry_false(const struct plan *p, uint32_t port, bool window, bool images,
                                 const struct style_unit *styles,
                                 bool (*fixed_children)(void *context, size_t, size_t),
                                 void *fixed_children_context,
                                 void (*count)(void *context, struct slice, struct admission_site),
                                 void *count_context) {
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        uint32_t id = i;
        if (!geometry_below(p, id, port))
            continue;
        if (!images && p->nodes.at[i].node_type == GENERATED_NODE_TYPE_IMAGE)
            count(count_context, TEXT("list.row-image"), geometry_node_site(id));
        struct u32_option enclosing = sites_enclosing(p, id);
        bool root = enclosing.some && enclosing.value == port;
        EACH (w, lists_written_styles(p, id)) {
            enum generated_style_id key = w->second;
            struct bindings_row b = w->third;
            struct row_inset_context inset = {p, window, key, b};
            struct row_height_context height = {p, port, id, key, styles};
            bool is_margin = key == GENERATED_STYLE_ID_MARGIN_TOP || key == GENERATED_STYLE_ID_MARGIN_BOTTOM;
            bool is_height = key == GENERATED_STYLE_ID_HEIGHT || key == GENERATED_STYLE_ID_MIN_HEIGHT
                             || key == GENERATED_STYLE_ID_MAX_HEIGHT;
            struct slice reason = {};
            // The first arm whose pattern and guard both hold decides the reason.
            if ((key == GENERATED_STYLE_ID_PADDING_TOP || key == GENERATED_STYLE_ID_PADDING_BOTTOM
                 || is_margin)
                && !code_word_domain(false, p, b, row_inset_allowed, &inset))
                reason = TEXT("list.row-percentage-inset");
            else if (is_height && window && !lists_every_value(p, b, value_absolute, NULL)
                     && geometry_window_flex_height(p, id, port))
                reason = TEXT("list.window-flex-percentage-height");
            else if (is_height && !window && !lists_every_value(p, b, row_height_allowed, &height)
                     && (key != GENERATED_STYLE_ID_HEIGHT
                         || (!geometry_exact_eager_height_false(p, id)
                             && !geometry_full_column_height_false(p, id, fixed_children,
                                                                   fixed_children_context))))
                reason = TEXT("list.row-percentage-height");
            else if (is_margin && root && window && !lists_every_value(p, b, value_nonnegative, NULL))
                reason = TEXT("list.row-margin");
            else if (key == GENERATED_STYLE_ID_FLEX_BASIS && root && window
                     && !lists_every_value(p, b, value_auto, NULL))
                reason = TEXT("list.row-flex-basis");
            else if (key == GENERATED_STYLE_ID_POSITION_TYPE && root && window
                     && !lists_every_value(p, b, value_static, NULL))
                reason = TEXT("list.row-position");
            if (reason.length)
                count(count_context, reason, w->first);
        }
    }
}
