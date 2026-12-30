// engine/core-plan/src/lists/geometry.rs
#include "../core-plan.h"

static struct i32_option geometry_flex_units(const struct plan *p, uint32_t id, struct flex_role role);
bool geometry_positive_flex_width(const struct plan *p, uint32_t port);
bool geometry_full_strip_height(const struct plan *p, uint32_t port, uint32_t id,
                                       const struct style_unit *styles);

// Whether the text of a value is the one given.
static bool geometry_text_is(const struct plan_value *v, const char *text) {
    struct slice_option s = plan_value_as_str(v);
    return s.some && slice_is(s.value, text);
}

static bool geometry_plain(const struct plan *p, struct slice text) {
    return !theme_any_token(p, text).some;
}

static struct admission_site geometry_node_site(uint32_t id) {
    return (struct admission_site){.kind = ADMISSION_SITE_NODE, .node = id};
}

// The predicates of `every_value`, one per closure of the Rust.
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

// `absolute(v) || !window && zero(v)`, with `window` as the context.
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

struct keyword_context {
    const struct plan *p;
    struct slice word;
};

static bool value_keyword(void *context, const struct plan_value *v) {
    const struct keyword_context *c = context;
    struct slice_option text = plan_value_as_str(v);
    return text.some && slice_equal(text.value, c->word) && geometry_plain(c->p, c->word);
}

// The style `key` of the box, when every value of it is the word.
static bool geometry_keyword(const struct plan *p, uint32_t port, enum generated_style_id key,
                             struct slice word) {
    struct bindings_row_option b = lists_unique_style_binding(p, port, key);
    struct keyword_context ctx = {p, word};
    return b.some && lists_every_value(p, b.value, value_keyword, &ctx);
}

// The rows that a flex row's own width does not count.
static bool geometry_flex_ignored(enum generated_style_id key) {
    switch (key) {
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_BOX_SIZING:
    case GENERATED_STYLE_ID_OVERFLOW_Y:
        return true;
    default:
        return false;
    }
}

// geometry.rs:347-362: whether a style of a flex row or box has a value it allows, and what it
// gives to the width or the minimum.
static bool geometry_flex_style(enum generated_style_id key, struct flex_role role,
                                const struct plan_value *v, struct i32_option *width,
                                struct i32_option *minimum) {
    bool row = role.kind == FLEX_ROLE_ROW;
    switch (key) {
    case GENERATED_STYLE_ID_POSITION_TYPE:
        return geometry_text_is(v, "static") || geometry_text_is(v, "relative");
    case GENERATED_STYLE_ID_APPEARANCE:
        return geometry_text_is(v, "none");
    case GENERATED_STYLE_ID_DISPLAY:
        return row && geometry_text_is(v, "flex");
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
        return row && (geometry_text_is(v, "row") || geometry_text_is(v, "row-reverse"));
    case GENERATED_STYLE_ID_WIDTH:
        if (geometry_text_is(v, "100%")) {
            if (role.kind == FLEX_ROLE_ROW)
                return true;
            if (role.kind == FLEX_ROLE_PORT) {
                *width = (struct i32_option){true, role.port};
                return true;
            }
            return false;
        }
        *width = geometry_layout_units(v);
        return width->some;
    case GENERATED_STYLE_ID_MIN_WIDTH:
        *minimum = geometry_layout_units(v);
        return minimum->some;
    case GENERATED_STYLE_ID_FLEX_GROW: {
        if (row)
            return true;
        struct f64_option n = plan_value_as_number(v);
        return n.some && n.value == 1.0;
    }
    case GENERATED_STYLE_ID_FLEX_BASIS: {
        if (row)
            return true;
        struct i32_option units = geometry_layout_units(v);
        return (units.some && units.value == 0) || geometry_text_is(v, "0%");
    }
    default:
        return false;
    }
}

// geometry.rs:315-377
static struct i32_option geometry_flex_units(const struct plan *p, uint32_t id, struct flex_role role) {
    bool row = role.kind == FLEX_ROLE_ROW;
    struct style_mask seen = STYLE_MASK_EMPTY;
    struct i32_option width = {}, minimum = {};
    EACH (b, lists_bindings(p, id)) {
        if (b->kind == BINDING_KIND_PROP) {
            if (!geometry_placed_by_parent(*b))
                return (struct i32_option){};
            continue;
        }
        struct generated_style_id_option key = generated_style_id_from_bit(b->id);
        if (!key.some)
            return (struct i32_option){};
        if (!generated_style_id_affects_layout(key.value) || geometry_flex_ignored(key.value))
            continue;
        if (style_mask_has(seen, key.value))
            return (struct i32_option){};
        style_mask_set(&seen, key.value);
        struct plan_value_option literal = style_selection_unthemed_literal(p, *b);
        if (!literal.some)
            return (struct i32_option){};
        if (!geometry_flex_style(key.value, role, &literal.value, &width, &minimum))
            return (struct i32_option){};
    }
    if (row) {
        // A host viewport always has at least one unit of usable width.
        int32_t w = width.some ? width.value : 1;
        int32_t m = minimum.some ? minimum.value : 0;
        return (struct i32_option){true, w > m ? w : m};
    }
    bool grow = style_mask_has(seen, GENERATED_STYLE_ID_FLEX_GROW);
    bool basis = style_mask_has(seen, GENERATED_STYLE_ID_FLEX_BASIS);
    // The port's automatic minimum can only enlarge it. A sibling's
    // automatic minimum could consume the port's share.
    if (grow && basis && !width.some && minimum.some && minimum.value == 0)
        return (struct i32_option){true, 1};
    if (grow && basis && !width.some && !minimum.some && role.kind != FLEX_ROLE_SIBLING)
        return (struct i32_option){true, 1};
    bool no_minimum = !minimum.some || minimum.value == 0;
    if (!grow && !basis && width.some && no_minimum && (width.value > 0 || role.kind == FLEX_ROLE_SIBLING))
        return (struct i32_option){true, width.value};
    return (struct i32_option){};
}

// geometry.rs:379-425
bool geometry_positive_flex_width(const struct plan *p, uint32_t port) {
    struct u32_option parent = plan_node(p, port).parent;
    if (!parent.some)
        return false;
    uint32_t row = parent.value;
    struct nodes_row root = plan_node(p, row);
    // A region, component call or slot can add items outside the node table.
    if (root.parent.some || root.arm.some || root.node_type != GENERATED_NODE_TYPE_VIEW)
        return false;
    EACH (r, p->regions)
        if (r->parent.some && r->parent.value == row)
            return false;
    EACH (u, p->component_uses)
        if (u->parent.some && u->parent.value == row)
            return false;
    EACH (s, p->component_slots)
        if (s->parent.some && s->parent.value == row)
            return false;
    struct i32_option row_width = geometry_flex_units(p, row, (struct flex_role){FLEX_ROLE_ROW});
    if (!row_width.some)
        return false;
    int32_t available = row_width.value;
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *node = &p->nodes.at[i];
        if (!node->parent.some || node->parent.value != row)
            continue;
        uint32_t id = i;
        struct flex_role role = {FLEX_ROLE_SIBLING};
        if (id == port)
            role = (struct flex_role){.kind = FLEX_ROLE_PORT, .port = row_width.value};
        struct generated_node_type_option type = generated_node_type_from_wire(node->node_type);
        if (!type.some || (type.value != GENERATED_NODE_TYPE_VIEW && type.value != GENERATED_NODE_TYPE_LIST))
            return false;
        struct i32_option required = geometry_flex_units(p, id, role);
        if (!required.some)
            return false;
        available -= required.value;
        if (available < 0)
            return false;
    }
    return true;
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
void geometry_box_shape(const struct plan *p, uint32_t id, bool window,
                        void (*count)(void *context, struct slice, struct admission_site), void *context) {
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
            rows_have_width = geometry_keyed_min_width(p, id);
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

// The context of the style values of a full strip height.
struct strip_value_context {
    const struct plan *p;
    uint32_t port;
    uint32_t box;
    struct bindings_row b;
    const struct style_unit *styles;
};

static bool strip_value_allowed(void *context, const struct plan_value *v) {
    const struct strip_value_context *c = context;
    struct slice_option text = plan_value_as_str(v);
    if (text.some) {
        bool hundred = slice_is(text.value, "100%");
        if (!geometry_plain(c->p, text.value)
            || (!hundred
                && (slice_contains(text.value, TEXT("%")) || slice_contains(text.value, TEXT("var(")))))
            return false;
        if (hundred)
            return c->box != c->port;
    }
    struct i32_option units = geometry_layout_units(v);
    if (units.some && units.value > 0)
        return true;
    if (!c->styles)
        return false;
    struct computed_declaration_option d = c->styles->parse(c->p, c->b, v);
    return d.some && d.value.kind == COMPUTED_DECLARATION_SET
           && (d.value.set.kind == VALUE_STYLE_VALUE_MATH || d.value.set.kind == VALUE_STYLE_VALUE_INSET
               || d.value.set.kind == VALUE_STYLE_VALUE_LENGTH);
}

// A full cross size copies the strip's resolved height without rounding
// another fraction per card. Every intervening box must supply a basis.
// geometry.rs:524-572
bool geometry_full_strip_height(const struct plan *p, uint32_t port, uint32_t id,
                                       const struct style_unit *styles) {
    if (!geometry_keyword(p, port, GENERATED_STYLE_ID_DISPLAY, TEXT("flex"))
        || (lists_style(p, port, GENERATED_STYLE_ID_FLEX_DIRECTION).some
            && !geometry_keyword(p, port, GENERATED_STYLE_ID_FLEX_DIRECTION, TEXT("row")))
        || !geometry_plain(p, TEXT("100%")))
        return false;
    EACH (box, lists_ancestors(p, id)) {
        struct bindings_row_option height = lists_unique_style_binding(p, *box, GENERATED_STYLE_ID_HEIGHT);
        if (!height.some)
            return false;
        struct strip_value_context ctx = {p, port, *box, height.value, styles};
        if (!lists_every_value(p, height.value, strip_value_allowed, &ctx))
            return false;
        if (*box == port)
            return true;
    }
    return false;
}

// The context of the row's inset test of a percentage padding or margin.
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
void geometry_row_geometry(const struct plan *p, uint32_t port, bool window, bool images,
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
                         || (!geometry_exact_eager_height(p, id)
                             && !geometry_full_column_height(p, id, fixed_children, fixed_children_context))))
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
