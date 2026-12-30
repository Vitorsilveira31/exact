// engine/core-plan/src/sites.rs
#include "shared.h"

static bool sites_foreground_box(const struct plan *p, const struct nodes_row *n);
static bool sites_foreground_surface(
    const struct plan *plan, struct component_cache *index, struct nodes_row node,
    struct bool_option (*opt_out)(void *context, uint32_t, struct bindings_row), void *context);
static bool sites_owns_ink(const struct plan *plan, struct component_cache *index, struct nodes_row node);

// The shadow check's view of one declared value: whether it failed to read, and what it declares.
struct sites_shadow_read {
    const struct plan *plan;
    struct bindings_row binding;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
    bool *invalid, *drop, *blur;
};

static bool sites_shadow_read_add(void *context, struct plan_value value);
static bool sites_shares_ink(const struct nodes_row *n);
static bool sites_has_style(const struct plan *p, struct nodes_row node, enum generated_style_id style);
static bool sites_has_overflow_binding(const struct plan *p, struct nodes_row node);
static bool sites_next_is(struct bytecode_instruction_bytecode_decode_error_result_list code, uint32_t *at,
                          enum opcode op, uint64_t arg);
static struct slice_option sites_semantic_tag(const struct plan *p, uint32_t n);
static bool sites_text_style_kept(enum generated_style_id style);
static struct bool_option sites_filter_calls_input(const struct plan *p, struct bindings_row b);
static bool sites_picture_surface(const struct plan *plan, struct component_cache *index,
                                  struct nodes_row node,
                                  struct bool_option (*opt_out)(void *context, uint32_t, struct bindings_row),
                                  void *context);

// The checks of a host that blurs anything the foreground surface draws.
const struct filter_checks SITES_FOREGROUND_CHECKS = {sites_filter_calls_input, sites_foreground_surface};
// The checks of a host that blurs only decoded pictures.
static const struct filter_checks SITES_PICTURE_CHECKS = {sites_filter_calls_input, sites_picture_surface};

// sites.rs:15-17
struct bindings_row_list sites_node_bindings(const struct plan *p, const struct nodes_row *node) {
    struct bindings_row_list out = {};
    for (uint32_t i = 0; i < node->bindings.len; i++)
        PUSH(&out, plan_binding(p, node->bindings.start + i));
    return out;
}

// sites.rs:28-30
bool bindings_row_is_prop(struct bindings_row self, enum generated_prop_id key) {
    return self.kind == BINDING_KIND_PROP && self.id == key;
}

// sites.rs:31-33
bool bindings_row_is_style(struct bindings_row self, enum generated_style_id key) {
    return self.kind == BINDING_KIND_STYLE && self.id == key;
}

// sites.rs:34-40
struct generated_style_id_option bindings_row_style_id(struct bindings_row self) {
    if (self.kind == BINDING_KIND_STYLE)
        return generated_style_id_from_bit(self.id);
    return (struct generated_style_id_option){};
}

// sites.rs:41-43
struct slice_option bindings_row_direct_text(struct bindings_row self, const struct plan *p) {
    struct u32_option id = bytecode_direct(plan_code_at(p, self.expr), OPCODE_STR);
    if (!id.some)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(p, (struct str_id){id.value})};
}

// sites.rs:48-52
const struct looks_row *sites_pressed_look(const struct plan *p, uint32_t node) {
    // The looks are sorted by node: skip those before `node`, then take the held one of its run.
    uint32_t lo = 0, hi = p->looks.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (p->looks.at[mid].node < node)
            lo = mid + 1;
        else
            hi = mid;
    }
    for (uint32_t i = lo; i < p->looks.count && p->looks.at[i].node == node; i++)
        if (looks_row_held(&p->looks.at[i]) == 3)
            return &p->looks.at[i];
    return nullptr;
}

// sites.rs:55-63
struct bindings_row_option sites_pressed_row(struct bindings_row b) {
    struct generated_style_id_option style = bindings_row_style_id(b);
    if (!style.some)
        return (struct bindings_row_option){};
    switch (style.value) {
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
        b.id = GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR;
        break;
    case GENERATED_STYLE_ID_OPACITY:
        b.id = GENERATED_STYLE_ID_PRESS_OPACITY_TO;
        break;
    case GENERATED_STYLE_ID_SCALE:
        b.id = GENERATED_STYLE_ID_PRESS_SCALE;
        break;
    default:
        return (struct bindings_row_option){};
    }
    return (struct bindings_row_option){true, b};
}

// sites.rs:66-70
struct u32_bindings_row_pair_list sites_pressed_rows(const struct plan *p) {
    struct u32_bindings_row_pair_list out = {};
    for (uint32_t i = 0; i < p->looks.count; i++) {
        const struct looks_row *look = &p->looks.at[i];
        if (looks_row_held(look) != 3)
            continue;
        for (uint32_t k = 0; k < look->bindings.len; k++) {
            uint32_t id = look->bindings.start + k;
            struct bindings_row_option pressed = sites_pressed_row(plan_binding(p, id));
            if (pressed.some)
                PUSH(&out, {id, pressed.value});
        }
    }
    return out;
}

// sites.rs:73-79
struct u32_list sites_mount_parents(const struct plan *p) {
    struct u32_list out = {};
    for (uint32_t i = 0; i < p->regions.count; i++)
        if (p->regions.at[i].parent.some)
            PUSH(&out, p->regions.at[i].parent.value);
    for (uint32_t i = 0; i < p->component_uses.count; i++)
        if (p->component_uses.at[i].parent.some)
            PUSH(&out, p->component_uses.at[i].parent.value);
    for (uint32_t i = 0; i < p->component_slots.count; i++)
        if (p->component_slots.at[i].parent.some)
            PUSH(&out, p->component_slots.at[i].parent.value);
    return out;
}

// sites.rs:81-83
bool sites_svg_part(const struct nodes_row *n) {
    struct generated_node_type_option ty = generated_node_type_from_wire(n->node_type);
    return ty.some
           && (ty.value == GENERATED_NODE_TYPE_SVG_GROUP || generated_node_type_is_svg_shape(ty.value));
}

// sites.rs:87-89
bool sites_in_svg(const struct nodes_row *n) {
    struct generated_node_type_option ty = generated_node_type_from_wire(n->node_type);
    return ty.some && ty.value != GENERATED_NODE_TYPE_SVG && generated_node_type_svg_tag(ty.value).some;
}

// sites.rs:92-100
struct u16_option sites_clock_minutes(struct slice value) {
    if (value.length != 5 || value.at[2] != ':')
        return (struct u16_option){};
    unsigned char a = value.at[0], b = value.at[1], c = value.at[3], d = value.at[4];
    if (a < '0' || a > '2' || b < '0' || b > '9' || c < '0' || c > '5' || d < '0' || d > '9')
        return (struct u16_option){};
    uint32_t hours = (a - '0') * 10 + (b - '0');
    if (hours >= 24)
        return (struct u16_option){};
    return (struct u16_option){true, (uint16_t)(hours * 60 + (c - '0') * 10 + (d - '0'))};
}

// sites.rs:103-105
struct u32_option sites_enclosing(const struct plan *p, uint32_t n) {
    struct nodes_row node = plan_node(p, n);
    return sites_enclosing_row(p, &node);
}

// sites.rs:107-109
struct u32_option sites_enclosing_row(const struct plan *p, const struct nodes_row *node) {
    return sites_enclosing_site(p, node->parent, node->arm);
}

// sites.rs:111-121
struct u32_option sites_enclosing_site(const struct plan *p, struct u32_option parent,
                                       struct u32_option arm) {
    while (!parent.some) {
        if (!arm.some)
            return (struct u32_option){};
        const struct regions_row *region = plan_region(p, plan_arm(p, arm.value)->region);
        parent = region->parent;
        arm = region->arm;
    }
    return parent;
}

// sites.rs:123-128
struct generated_style_id_bindings_row_pair_list sites_styles(const struct plan *p,
                                                              const struct nodes_row *node) {
    struct generated_style_id_bindings_row_pair_list out = {};
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        struct bindings_row b = plan_binding(p, node->bindings.start + i);
        struct generated_style_id_option style = bindings_row_style_id(b);
        if (style.some)
            PUSH(&out, {style.value, b});
    }
    return out;
}

// sites.rs:132-169
// UIKit paints these fills directly on one box. A border or unequal radii would put part of the
// paint in a separate layer.
static bool sites_foreground_box(const struct plan *p, const struct nodes_row *n) {
    if (n->handlers.len)
        return false;
    struct plan_value_option corner = {};
    uint32_t count = 0;
    for (uint32_t i = 0; i < n->bindings.len; i++) {
        struct bindings_row b = plan_binding(p, n->bindings.start + i);
        if (!b.written)
            continue;
        struct generated_style_id_option style = bindings_row_style_id(b);
        if (!style.some) {
            if (bindings_row_is_prop(b, GENERATED_PROP_ID_TEST_ID)
                || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN))
                continue;
            return false;
        }
        switch (style.value) {
        case GENERATED_STYLE_ID_FILTER:
            if (bindings_row_direct_text(b, p).some)
                continue;
            return false;
        case GENERATED_STYLE_ID_WIDTH:
        case GENERATED_STYLE_ID_HEIGHT:
        case GENERATED_STYLE_ID_BACKGROUND_COLOR:
        case GENERATED_STYLE_ID_ALIGN_SELF:
        case GENERATED_STYLE_ID_OPACITY:
            continue;
        case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
        case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
        case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
        case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT: {
            // Percentages resolve against each axis and can produce an ellipse.
            struct plan_value_option radius = computed_literal_value(p, b);
            if (!radius.some)
                return false;
            struct slice_option text = plan_value_as_str(&radius.value);
            if (text.some && (slice_contains(text.value, TEXT("%")) || theme_any_token(p, text.value).some))
                return false;
            if (corner.some && !plan_value_equal(&corner.value, &radius.value))
                return false;
            corner = radius;
            count++;
            break;
        }
        default:
            return false;
        }
    }
    return count == 0 || count == 4;
}

// sites.rs:185-205
struct paint_unit paint_unit_filter_checks(struct paint_unit self) {
    self.filter = &SITES_FOREGROUND_CHECKS;
    return self;
}

// sites.rs:208-221
struct paint_unit paint_unit_picture_filters(struct paint_unit self) {
    self.filter = &SITES_PICTURE_CHECKS;
    return self;
}

// sites.rs:225-294
// A filter draws an image, the box’s own fill or the label’s own ink.
static bool sites_foreground_surface(
    const struct plan *plan, struct component_cache *index, struct nodes_row node,
    struct bool_option (*opt_out)(void *context, uint32_t, struct bindings_row), void *context) {
    if (node.node_type == GENERATED_NODE_TYPE_IMAGE)
        return true;
    if (node.node_type == GENERATED_NODE_TYPE_VIEW)
        return sites_foreground_box(plan, &node);
    if (node.node_type != GENERATED_NODE_TYPE_TEXT || node.handlers.len)
        return false;
    for (uint32_t i = 0; i < node.bindings.len; i++) {
        uint32_t id = node.bindings.start + i;
        struct bindings_row b = plan_binding(plan, id);
        bool blocks;
        if (b.kind == BINDING_KIND_PROP) {
            blocks = b.id == GENERATED_PROP_ID_HREF;
        } else if (b.kind == BINDING_KIND_STYLE && b.written && style_selection_opt_out_row(b.id)) {
            // A missing opt-out row already has its own admission key.
            struct bool_option out = opt_out(context, id, b);
            blocks = out.some && !out.value;
        } else if (b.kind == BINDING_KIND_STYLE && b.written) {
            struct generated_style_id_option style = generated_style_id_from_bit(b.id);
            blocks = !(style.some && sites_text_style_kept(style.value));
        } else {
            blocks = false;
        }
        if (blocks)
            return false;
    }
    return sites_owns_ink(plan, index, node);
}

// sites.rs:296-362
struct slice_option sites_shadow_refusal(
    const struct plan *plan, struct component_cache *index, struct nodes_row node, struct u16_u32_pair arg3,
    bool text, bool leaf, const struct filter_checks *filters,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    struct bool_option (*linked)(void *context, uint32_t, struct bindings_row), void *context) {
    bool glyph = arg3.first == GENERATED_STYLE_ID_TEXT_SHADOW;
    bool drop = false, blur = false;
    if (arg3.first == GENERATED_STYLE_ID_FILTER) {
        if (!filters)
            return (struct slice_option){};
        if (sites_has_style(plan, node, GENERATED_STYLE_ID_TEXT_SHADOW))
            return (struct slice_option){true, TEXT("value.style.shadow_pair")};
        if (parse) {
            struct bindings_row binding = plan_binding(plan, arg3.second);
            // A drop shadow can cover children. A blur needs its own drawing surface.
            bool invalid = false;
            struct sites_shadow_read read = {plan, binding, parse, &invalid, &drop, &blur};
            bool closed = code_binding_closed_values_with(UINT32_MAX, plan, binding, true,
                                                          sites_shadow_read_add, &read);
            // The binding diagnostic already names an unsupported value.
            if (closed && invalid)
                return (struct slice_option){};
        }
    } else if (!glyph) {
        return (struct slice_option){};
    }
    if (glyph || drop) {
        struct bool_x2 clip = scroll_clip_axes(plan, &node);
        if (clip.at[0] || clip.at[1] || sites_has_overflow_binding(plan, node))
            return (struct slice_option){true, TEXT("value.style.shadow_clip")};
        if ((glyph && (!text || !leaf)) || !sites_owns_ink(plan, index, node))
            return (struct slice_option){true, TEXT("value.style.text_shadow")};
        if (!blur)
            return (struct slice_option){};
    }
    if (!filters)
        return (struct slice_option){};
    bool supported = leaf && filters->surface(plan, index, node, linked, context);
    if (supported)
        return (struct slice_option){};
    return (struct slice_option){true, TEXT("value.style.filter")};
}

// sites.rs:364-393
static bool sites_owns_ink(const struct plan *plan, struct component_cache *index, struct nodes_row node) {
    for (;;) {
        struct u32_option parent = sites_enclosing_row(plan, &node);
        if (!parent.some)
            break;
        node = plan_node(plan, parent.value);
        if (sites_shares_ink(&node))
            return false;
    }
    if (!node.arm.some || plan->component_uses.count == 0)
        return true;
    if (!index)
        return false;
    struct mounts_mounts mounts = {.plan = plan, .components = index};
    struct u32_list ancestors = mounts_mounts_ancestors(&mounts, &node);
    for (uint32_t i = 0; i < ancestors.count; i++) {
        struct nodes_row ancestor = plan_node(plan, ancestors.at[i]);
        if (sites_shares_ink(&ancestor))
            return false;
    }
    return true;
}

// sites.rs:422-445
bool sites_site_plain_back(const struct sites_site *self, const struct plan *p) {
    if (!p->router.some)
        return false;
    struct nodes_row node = plan_node(p, self->declaration);
    const struct handlers_row *h = nullptr;
    for (uint32_t i = 0; i < node.handlers.len && !h; i++) {
        const struct handlers_row *row = plan_handler(p, node.handlers.start + i);
        if (row->event == EVENT_KIND_PRESS)
            h = row;
    }
    if (!h)
        return false;
    const struct actions_row *action = plan_action(p, h->action);
    if (h->args.len != 0 || action->params.len != 0)
        return false;
    struct bytecode_instruction_bytecode_decode_error_result_list code =
        bytecode_instructions_of(plan_read_code_at(p, action->body).first);
    uint32_t at = 0;
    uint64_t slot = p->router.value;
    return sites_next_is(code, &at, OPCODE_LOAD_SLOT, slot)
           && sites_next_is(code, &at, OPCODE_CALL, STDLIB_BACK)
           && sites_next_is(code, &at, OPCODE_STORE_SLOT, slot) && sites_next_is(code, &at, OPCODE_RETURN, 0)
           && at >= code.count;
}

// sites.rs:448-456
bool sites_site_section_header(const struct plan *p, uint32_t id) {
    struct slice_option tag = sites_semantic_tag(p, id);
    if (!(tag.some && slice_is(tag.value, "header")))
        return false;
    struct u32_option section = sites_enclosing(p, id);
    if (!section.some)
        return false;
    struct slice_option section_tag = sites_semantic_tag(p, section.value);
    if (!(section_tag.some && slice_is(section_tag.value, "section")))
        return false;
    struct u32_option list = sites_enclosing(p, section.value);
    return list.some && plan_node(p, list.value).node_type == GENERATED_NODE_TYPE_LIST;
}

// sites.rs:459-463
bool sites_site_growing_textarea(const struct plan *p, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
        return false;
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        struct bindings_row b = plan_binding(p, node->bindings.start + i);
        if (!bindings_row_is_style(b, GENERATED_STYLE_ID_FIELD_SIZING))
            continue;
        struct slice_option text = bindings_row_direct_text(b, p);
        if (text.some && slice_is(text.value, "content"))
            return true;
    }
    return false;
}

// The semantic tag of a node: the literal text of its `SemanticTag` property.
static struct slice_option sites_semantic_tag(const struct plan *p, uint32_t n) {
    struct nodes_row node = plan_node(p, n);
    return sites_literal_text(p, &node, GENERATED_PROP_ID_SEMANTIC_TAG);
}

// Whether a node shares the ink of its text with the node around it.
static bool sites_shares_ink(const struct nodes_row *n) {
    struct generated_node_type_option type = generated_node_type_from_wire(n->node_type);
    return type.some
           && (type.value == GENERATED_NODE_TYPE_CONTROL || type.value == GENERATED_NODE_TYPE_TEXT_INPUT
               || type.value == GENERATED_NODE_TYPE_TEXT);
}

static bool sites_has_style(const struct plan *p, struct nodes_row node, enum generated_style_id style) {
    for (uint32_t i = 0; i < node.bindings.len; i++)
        if (bindings_row_is_style(plan_binding(p, node.bindings.start + i), style))
            return true;
    return false;
}

// Whether a node has an overflow style that is not a literal, which can clip its children.
static bool sites_has_overflow_binding(const struct plan *p, struct nodes_row node) {
    for (uint32_t i = 0; i < node.bindings.len; i++) {
        struct bindings_row b = plan_binding(p, node.bindings.start + i);
        struct generated_style_id_option style = bindings_row_style_id(b);
        if (!style.some)
            continue;
        if ((style.value == GENERATED_STYLE_ID_OVERFLOW_X || style.value == GENERATED_STYLE_ID_OVERFLOW_Y)
            && !bindings_row_direct_text(b, p).some)
            return true;
    }
    return false;
}

// Reads the next instruction: true when it is `op` with first operand `arg`. A malformed one or
// the end of the code is false.
static bool sites_next_is(struct bytecode_instruction_bytecode_decode_error_result_list code, uint32_t *at,
                          enum opcode op, uint64_t arg) {
    if (*at >= code.count)
        return false;
    const struct bytecode_instruction_bytecode_decode_error_result *item = &code.at[(*at)++];
    return item->ok && item->value.op == op && item->value.args.at[0] == arg;
}

// A shadow's declared value: its shadows make the shadow drop, and its paint a blur unless the
// paint is zero points.
static bool sites_shadow_read_add(void *context, struct plan_value value) {
    struct sites_shadow_read *r = context;
    struct computed_declaration_option declared = r->parse(r->plan, r->binding, &value);
    if (!declared.some) {
        *r->invalid = true;
        return true;
    }
    EACH (d, computed_declaration_in_modes(&declared.value)) {
        if (d->kind == COMPUTED_DECLARATION_SHADOWS)
            *r->drop = true;
        else if (d->kind == COMPUTED_DECLARATION_PAINT)
            *r->blur |= !(d->paint.value.kind == PAINT_VALUE_POINTS && d->paint.value.points == 0);
    }
    return true;
}

// The text styles that a text node may carry without its ink being shared with another node.
static bool sites_text_style_kept(enum generated_style_id style) {
    switch (style) {
    case GENERATED_STYLE_ID_FILTER:
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_TEXT_ALIGN:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_ROTATE:
    case GENERATED_STYLE_ID_ROTATE_AXIS:
    case GENERATED_STYLE_ID_SCALE:
    case GENERATED_STYLE_ID_TRANSLATE:
    case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
    case GENERATED_STYLE_ID_TRANSLATE_Z:
    case GENERATED_STYLE_ID_TRANSFORM_ORIGIN:
    case GENERATED_STYLE_ID_TRANSITION:
    case GENERATED_STYLE_ID_LAYOUT_TRANSITION:
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_ALIGN_SELF:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
        return true;
    default:
        return false;
    }
}

// The input check of a paint filter: its calls, as `paint_filter_calls` decides them.
static struct bool_option sites_filter_calls_input(const struct plan *p, struct bindings_row b) {
    return (struct bool_option){true, paint_filter_calls(p, b)};
}

// A picture filter's surface: an image whose source is not a `symbol:` name.
static bool sites_picture_surface(const struct plan *plan, struct component_cache *index,
                                  struct nodes_row node,
                                  struct bool_option (*opt_out)(void *context, uint32_t, struct bindings_row),
                                  void *context) {
    (void)index;
    (void)opt_out;
    (void)context;
    if (node.node_type != GENERATED_NODE_TYPE_IMAGE)
        return false;
    for (uint32_t i = 0; i < node.bindings.len; i++) {
        struct bindings_row b = plan_binding(plan, node.bindings.start + i);
        if (!bindings_row_is_prop(b, GENERATED_PROP_ID_IMAGE_SOURCE))
            continue;
        struct slice_option text = bindings_row_direct_text(b, plan);
        if (text.some && slice_starts(text.value, TEXT("symbol:")))
            return false;
    }
    return true;
}
