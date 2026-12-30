// engine/core-plan/src/lists/geometry.rs
#include "../core-plan.h"

bool geometry_matching_height_limit(const struct plan *p, uint32_t id, enum generated_style_id limit);
bool geometry_block_binding(const struct plan *p, uint32_t id, struct bindings_row b);
bool geometry_flow_block(const struct plan *p, uint32_t id);
struct i32_list_option geometry_exact_block_heights(const struct plan *p, uint32_t id);
bool geometry_eager_height_value(const struct plan_value *v, struct i32_list bases);
bool geometry_local_values(const struct plan *p, uint32_t site, struct bindings_row b,
                                  bool (*allows)(void *context, const struct plan_value *), void *context);

static int geometry_i32_order(const void *a, const void *b) {
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return (x > y) - (x < y);
}

static bool geometry_is_fixed(void *context, const struct plan_value *v) {
    (void)context;
    return lists_fixed(v).some;
}

// geometry.rs:4-6
bool geometry_fixed_height(const struct plan *p, uint32_t id) {
    struct bindings_row_option b = lists_style(p, id, GENERATED_STYLE_ID_HEIGHT);
    return b.some && lists_every_value(p, b.value, geometry_is_fixed, nullptr);
}

static struct i32_option geometry_key_units(const struct plan *p, uint32_t id, enum generated_style_id key) {
    struct bindings_row_option b = lists_unique_style_binding(p, id, key);
    if (!b.some || !b.value.written)
        return (struct i32_option){};
    struct plan_value_option literal = style_selection_unthemed_literal(p, b.value);
    if (!literal.some)
        return (struct i32_option){};
    return geometry_layout_units(&literal.value);
}

// geometry.rs:8-14
bool geometry_matching_height_limit(const struct plan *p, uint32_t id, enum generated_style_id limit) {
    struct i32_option limit_units = geometry_key_units(p, id, limit);
    if (!limit_units.some)
        return false;
    struct i32_option height = geometry_key_units(p, id, GENERATED_STYLE_ID_HEIGHT);
    return height.some && height.value == limit_units.value;
}

// geometry.rs:16-27
bool geometry_placed_by_parent(struct bindings_row b) {
    if (b.kind != BINDING_KIND_PROP)
        return true;
    struct generated_prop_id_option prop = generated_prop_id_from_wire(b.id);
    if (!prop.some)
        return true;
    switch (prop.value) {
    case GENERATED_PROP_ID_SEMANTIC_TAG:
    case GENERATED_PROP_ID_POPOVER:
    case GENERATED_PROP_ID_NAVIGATION_KEY:
    case GENERATED_PROP_ID_NAVIGATION_SPLIT:
        return false;
    default:
        return true;
    }
}

static bool geometry_is_block(void *context, const struct plan_value *v) {
    (void)context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && slice_is(text.value, "block");
}

// geometry.rs:29-35
bool geometry_block_binding(const struct plan *p, uint32_t id, struct bindings_row b) {
    if (b.kind == BINDING_KIND_PROP)
        return geometry_placed_by_parent(b);
    return b.id != GENERATED_STYLE_ID_DISPLAY || geometry_local_values(p, id, b, geometry_is_block, nullptr);
}

static bool geometry_is_static_or_relative(void *context, const struct plan_value *v) {
    (void)context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && (slice_is(text.value, "static") || slice_is(text.value, "relative"));
}

// geometry.rs:37-49
bool geometry_flow_block(const struct plan *p, uint32_t id) {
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
            if (!geometry_local_values(p, id, *b, geometry_is_static_or_relative, nullptr))
                return false;
        } else if (!geometry_block_binding(p, id, *b)) {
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
struct i32_list_option geometry_exact_block_heights(const struct plan *p, uint32_t id) {
    // A border style alone can consume the default width inside the declared height.
    struct u32_option outer = sites_enclosing(p, id);
    bool in_flow;
    if (outer.some) {
        in_flow = geometry_flow_block(p, outer.value);
    } else {
        // A component body or slot fill can mount in a flex container without a declared parent.
        in_flow = !plan_node(p, id).arm.some;
    }
    if (!in_flow || !geometry_flow_block(p, id))
        return (struct i32_list_option){};
    struct i32_list heights = {};
    struct generated_style_id_bindings_row_pair_list pairs = lists_style_bindings(p, id);
    EACH (pair, pairs) {
        enum generated_style_id key = pair->first;
        if (key == GENERATED_STYLE_ID_HEIGHT) {
            if (!geometry_local_values(p, id, pair->second, geometry_collect_height, &heights))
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

// geometry.rs:83-85
bool geometry_absolute(const struct plan_value *v) {
    struct slice_option text = plan_value_as_str(v);
    return !text.some || !slice_contains(text.value, TEXT("%"));
}

// geometry.rs:87-109
bool geometry_eager_height_value(const struct plan_value *v, struct i32_list bases) {
    if (geometry_layout_units(v).some)
        return true;
    struct slice_option value = plan_value_as_str(v);
    struct slice text;
    if (!value.some || !slice_strip_suffix(value.value, TEXT("%"), &text))
        return false;
    struct f64_option percent = num_css_f64(text);
    struct i32_option bp = literal_basis_points(text);
    if (!percent.some || !bp.some)
        return false;
    // The baker stores the percentage in f32. Large adjacent hundredths can alias.
    struct i32_option rounded = num_roundtrip_basis_points((float)percent.value);
    if (!rounded.some || rounded.value != bp.value)
        return false;
    for (uint32_t i = 0; i < bases.count; i++) {
        int64_t product = (int64_t)bases.at[i] * bp.value;
        int64_t units = product / 10000;
        if (product % 10000 != 0 || units > INT32_MAX || (double)(float)units != (double)units)
            return false;
    }
    return true;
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

static bool geometry_keyword(const struct plan *p, uint32_t node, struct bindings_row b, struct slice word) {
    return geometry_local_values(p, node, b, geometry_is_word, &word);
}

static bool geometry_column_binding(const struct plan *p, uint32_t track, uint32_t id, uint32_t node,
                                    struct bindings_row b) {
    if (b.kind == BINDING_KIND_PROP)
        return geometry_block_binding(p, node, b);
    struct generated_style_id_option style = generated_style_id_from_bit(b.id);
    if (!style.some)
        return true;
    switch (style.value) {
    case GENERATED_STYLE_ID_DISPLAY:
        return geometry_keyword(p, node, b, TEXT("flex"));
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
        return geometry_keyword(p, node, b, TEXT("column"));
    case GENERATED_STYLE_ID_HEIGHT:
        if (node == id)
            return geometry_keyword(p, node, b, TEXT("100%"));
        return geometry_local_values(p, node, b, geometry_has_layout_units, nullptr);
    case GENERATED_STYLE_ID_POSITION_TYPE:
        return geometry_keyword(p, node, b, TEXT("static")) || geometry_keyword(p, node, b, TEXT("relative"));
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

static bool geometry_all_blocks(const struct plan *p, uint32_t id) {
    struct bindings_row_list rows = lists_bindings(p, id);
    EACH (b, rows) {
        if (!geometry_block_binding(p, id, *b))
            return false;
    }
    return true;
}

// geometry.rs:112-157
bool geometry_full_column_height(const struct plan *p, uint32_t id,
                                 bool (*fixed_children)(void *context, size_t, size_t), void *context) {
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
    if (!outer.some || !geometry_flow_block(p, outer.value) || !required)
        return false;
    uint32_t nodes[2] = {track, id};
    for (size_t i = 0; i < 2; i++) {
        uint32_t node = nodes[i];
        if (plan_node(p, node).node_type != GENERATED_NODE_TYPE_VIEW)
            return false;
        struct bindings_row_list rows = lists_bindings(p, node);
        EACH (b, rows) {
            if (!geometry_column_binding(p, track, id, node, *b))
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
bool geometry_exact_eager_height(const struct plan *p, uint32_t id) {
    if (plan_node(p, id).node_type != GENERATED_NODE_TYPE_VIEW || !geometry_flow_block(p, id))
        return false;
    struct u32_option parent = sites_enclosing(p, id);
    if (!parent.some)
        return false;
    struct i32_list_option bases = geometry_exact_block_heights(p, parent.value);
    if (!bases.some)
        return false;
    // An implied limit can clamp the height between grid points.
    struct generated_style_id_bindings_row_pair_list pairs = lists_style_bindings(p, id);
    EACH (pair, pairs) {
        if (pair->first == GENERATED_STYLE_ID_HEIGHT) {
            if (!geometry_local_values(p, id, pair->second, geometry_is_eager_height, &bases.value))
                return false;
        } else if (pair->first == GENERATED_STYLE_ID_MIN_HEIGHT
                   || pair->first == GENERATED_STYLE_ID_MAX_HEIGHT) {
            if (!geometry_local_values(p, id, pair->second, geometry_has_layout_units, nullptr))
                return false;
        }
    }
    return true;
}

static bool geometry_is_not_flex(void *context, const struct plan_value *v) {
    (void)context;
    struct slice_option text = plan_value_as_str(v);
    return !(text.some && slice_is(text.value, "flex"));
}

// geometry.rs:179-184
bool geometry_indefinite_flex_row(const struct plan *p, uint32_t id) {
    struct bindings_row_option display = lists_style(p, id, GENERATED_STYLE_ID_DISPLAY);
    return display.some && !lists_every_value(p, display.value, geometry_is_not_flex, nullptr)
           && lists_horizontal_direction(p, id) && !geometry_fixed_height(p, id);
}

static bool geometry_sibling(uint32_t port, uint32_t arm, struct u32_option parent, struct u32_option owner) {
    if (parent.some)
        return parent.value == port;
    return owner.some && owner.value == arm;
}

// geometry.rs:186-213
bool geometry_single_row_template(const struct plan *p, uint32_t port, struct u32_u32_pair *out,
                                  struct slice *error) {
    const struct regions_row *first = nullptr, *second = nullptr;
    EACH (region, p->regions) {
        if (!region->parent.some || region->parent.value != port)
            continue;
        if (!first) {
            first = region;
        } else {
            second = region;
            break;
        }
    }
    if (!first || first->kind != REGION_KIND_EACH || first->arms.len != 1) {
        *error = TEXT("list.window-content");
        return false;
    }
    uint32_t arm = first->arms.start;
    if (second) {
        *error = TEXT("list.window-content");
        return false;
    }
    EACH (node, p->nodes) {
        if (node->parent.some && node->parent.value == port) {
            *error = TEXT("list.window-content");
            return false;
        }
    }
    uint32_t roots = 0, root = 0;
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *node = &p->nodes.at[i];
        if (node->arm.some && node->arm.value == arm && !node->parent.some) {
            roots++;
            root = i;
        }
    }
    bool loose = roots != 1;
    EACH (region, p->regions) {
        if (region->arm.some && region->arm.value == arm && !region->parent.some)
            loose = true;
    }
    if (loose) {
        *error = TEXT("list.row-root");
        return false;
    }
    *out = (struct u32_u32_pair){arm, root};
    return true;
}

static int32_t geometry_saturate_i32(double v) {
    if (v != v)
        return 0;
    if (v >= 2147483647.0)
        return INT32_MAX;
    if (v <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)v;
}

// geometry.rs:215-222
struct i32_option geometry_layout_units(const struct plan_value *v) {
    struct f64_option number = plan_value_as_number(v);
    if (!number.some) {
        struct slice_option text = plan_value_as_str(v);
        struct slice rest;
        if (!text.some || !slice_strip_suffix(text.value, TEXT("px"), &rest))
            return (struct i32_option){};
        number = num_css_f64(rest);
        if (!number.some)
            return (struct i32_option){};
    }
    double n = number.value;
    double units = n * 64.;
    int32_t whole = geometry_saturate_i32(units);
    if (!(n >= 0. && units == (double)whole && n == (double)(float)n))
        return (struct i32_option){};
    return (struct i32_option){true, whole};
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

static bool geometry_instruction_scoped(const struct plan *p, struct u32_option arm, bool direct,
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
        return display_scope_guard_payload(true, p, nullptr, arm, step->args.at[0], step->op) != nullptr;
    case OPCODE_LOAD_SLOT: {
        uint32_t slot = (uint32_t)step->args.at[0];
        return display_scope_guard_slot(true, p, arm, slot, false).some
               && (!direct || !domain_external_slot(p, slot));
    }
    default:
        return true;
    }
}

// geometry.rs:224-263
bool geometry_local_values(const struct plan *p, uint32_t site, struct bindings_row b,
                                  bool (*allows)(void *context, const struct plan_value *), void *context) {
    struct geometry_accept accept = {p, allows, context};
    struct plan_value_option literal = computed_literal_value(p, b);
    if (literal.some)
        return geometry_accepted(&accept, &literal.value);
    struct u8_list code = plan_code_at(p, b.expr);
    bool direct = bytecode_direct(code, OPCODE_LOAD_SLOT).some;
    struct u32_option arm = plan_node(p, site).arm;
    struct bytecode_instruction_list steps = code_scan_instructions(code);
    EACH (step, steps) {
        if (!geometry_instruction_scoped(p, arm, direct, step))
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
bool geometry_keyed_min_width(const struct plan *p, uint32_t port) {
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
    if (!geometry_all_blocks(p, port) || !geometry_all_blocks(p, row))
        return false;
    bool positive = false;
    struct generated_style_id_bindings_row_pair_list pairs = lists_style_bindings(p, row);
    EACH (pair, pairs) {
        enum generated_style_id key = pair->first;
        if (key == GENERATED_STYLE_ID_MIN_WIDTH) {
            if (!pair->second.written
                || !geometry_local_values(p, row, pair->second, geometry_is_positive_width, nullptr))
                return false;
            positive = true;
        } else if (key == GENERATED_STYLE_ID_POSITION_TYPE) {
            if (!geometry_local_values(p, row, pair->second, geometry_is_static, nullptr))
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
