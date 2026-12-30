// engine/core-plan/src/runs.rs
#include "core-plan.h"

static bool runs_any_in_text(const struct plan *p, bool (*test)(void *context, const struct nodes_row *),
                             void *context);
static bool runs_reader_run(const struct plan *p, const struct nodes_row *n);

// A boundary that never stops the walk to the ancestors of a node.
static bool runs_never_boundary(void *, uint32_t, uint32_t, bool) {
    return false;
}

static bool runs_is_text(const struct plan *p, uint32_t id) {
    return plan_node(p, id).node_type == GENERATED_NODE_TYPE_TEXT;
}

// Admits only the walks whose first node is text.
static bool runs_first_text(void *context, uint32_t id) {
    return runs_is_text(context, id);
}

static bool runs_outside_text(void *context, uint32_t id, uint32_t, bool) {
    return !runs_is_text(context, id);
}

// runs.rs:8-12
// Whether the test holds for a node inside a paragraph.
static bool runs_any_in_text(const struct plan *p, bool (*test)(void *context, const struct nodes_row *),
                             void *context) {
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &cache);
    EACH (node, p->nodes) {
        if (test(context, node) && runs_in_text(&mounts, node))
            return true;
    }
    return false;
}

// runs.rs:14-20
bool runs_in_text(const struct mounts_mounts *mounts, const struct nodes_row *node) {
    struct u32_list ancestors = mounts_mounts_ancestors_until(UINT32_MAX, mounts, node->parent, node->arm,
                                                              nullptr, nullptr, runs_never_boundary, nullptr);
    EACH (ancestor, ancestors) {
        if (plan_node(mounts->plan, *ancestor).node_type == GENERATED_NODE_TYPE_TEXT)
            return true;
    }
    return false;
}

// A test on a node of a paragraph, for `runs_any_run`.
struct runs_test {
    bool (*test)(void *context, const struct nodes_row *);
    void *context;
};

static bool runs_text_test(void *context, const struct nodes_row *node) {
    struct runs_test *t = context;
    return node->node_type == GENERATED_NODE_TYPE_TEXT && t->test(t->context, node);
}

// runs.rs:23-27
bool runs_any_run(const struct plan *p, bool (*test)(void *context, const struct nodes_row *),
                  void *context) {
    struct runs_test t = {test, context};
    return runs_any_in_text(p, runs_text_test, &t);
}

// The node has a binding that the test accepts, for `runs_run_binds`.
struct runs_binds_test {
    const struct plan *p;
    bool (*test)(void *context, struct bindings_row);
    void *context;
};

static bool runs_node_binds(void *context, const struct nodes_row *node) {
    struct runs_binds_test *t = context;
    EACH (b, sites_node_bindings(t->p, node)) {
        if (t->test(t->context, *b))
            return true;
    }
    return false;
}

// runs.rs:31-42
bool runs_sized_runs(const struct mounts_mounts *mounts, uint32_t id) {
    const struct plan *p = mounts->plan;
    EACH (node, p->nodes) {
        bool plain = node->node_type == GENERATED_NODE_TYPE_TEXT;
        EACH (b, sites_node_bindings(p, node)) {
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_MARKUP))
                plain = false;
        }
        if (plain)
            continue;
        struct u32_list above = mounts_mounts_ancestors_until(UINT32_MAX, mounts, node->parent, node->arm,
                                                              nullptr, nullptr, runs_never_boundary, nullptr);
        EACH (ancestor, above) {
            if (*ancestor == id)
                return false;
        }
    }
    return true;
}

// runs.rs:45-47
bool runs_run_binds(const struct plan *p, bool (*test)(void *context, struct bindings_row), void *context) {
    struct runs_binds_test t = {p, test, context};
    return runs_any_run(p, runs_node_binds, &t);
}

static bool runs_image_test(void *, const struct nodes_row *node) {
    return node->node_type == GENERATED_NODE_TYPE_IMAGE;
}

// runs.rs:50-53
bool runs_symbol_runs(const struct plan *p) {
    return runs_any_in_text(p, runs_image_test, nullptr);
}

// The size of an image in pixels, when the binding gives a positive one.
static bool runs_symbol_pixels(const struct plan *p, struct bindings_row b) {
    struct plan_value_option value = computed_literal_value(p, b);
    if (!value.some)
        return false;
    struct f64_option length = plan_value_as_number(&value.value);
    if (!length.some) {
        struct slice_option text = plan_value_as_str(&value.value);
        struct slice digits;
        double number;
        if (text.some && slice_strip_suffix(text.value, TEXT("px"), &digits) && slice_f64(digits, &number))
            length = (struct f64_option){true, number};
    }
    return length.some && length.value > 0.;
}

// Whether UIKit and AppKit can place a binding of an image in a line of text.
static bool runs_symbol_known(const struct plan *p, struct bindings_row b) {
    struct generated_style_id_option style = bindings_row_style_id(b);
    if (!style.some) {
        if (bindings_row_is_prop(b, GENERATED_PROP_ID_IMAGE_SOURCE)) {
            struct slice_option direct = bindings_row_direct_text(b, p);
            if (direct.some && slice_starts(direct.value, TEXT("symbol:")))
                return true;
        }
        return bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_LABEL)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_TEST_ID);
    }
    switch (style.value) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
        return runs_symbol_pixels(p, b);
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_TINT_COLOR:
    case GENERATED_STYLE_ID_SYMBOL_RENDERING:
    case GENERATED_STYLE_ID_SYMBOL_PALETTE:
    case GENERATED_STYLE_ID_OPACITY:
        return true;
    default:
        return false;
    }
}

static bool runs_node_has_style(const struct plan *p, const struct nodes_row *n,
                                enum generated_style_id side) {
    EACH (b, sites_node_bindings(p, n)) {
        if (bindings_row_is_style(*b, side))
            return true;
    }
    return false;
}

// runs.rs:57-85
bool runs_run_symbol(const struct plan *p, const struct nodes_row *n) {
    if (n->handlers.len != 0 || !runs_node_has_style(p, n, GENERATED_STYLE_ID_WIDTH)
        || !runs_node_has_style(p, n, GENERATED_STYLE_ID_HEIGHT))
        return false;
    EACH (b, sites_node_bindings(p, n)) {
        if (!runs_symbol_known(p, *b))
            return false;
    }
    return true;
}

// Whether a style binding pads or borders an odd-numbered side.
static bool runs_pads_test(void *, struct bindings_row b) {
    if (b.kind != BINDING_KIND_STYLE)
        return false;
    struct support_lower_option rule = support_binding(b.kind, b.id);
    if (!rule.some)
        return false;
    struct style_prop_id_option style = support_lower_style(rule.value);
    if (!style.some)
        return false;
    struct size_option side = style_prop_id_padding_side(style.value);
    if (!side.some)
        side = style_prop_id_border_width_side(style.value);
    return side.some && side.value % 2 == 1;
}

// runs.rs:89-98
bool runs_pads_runs(const struct plan *p) {
    bool padded = runs_run_binds(p, runs_pads_test, nullptr);
    return padded || runs_symbol_runs(p);
}

// The style bindings that draw a background or a border.
static bool runs_pill_test(void *, struct bindings_row b) {
    struct generated_style_id_option style = bindings_row_style_id(b);
    if (!style.some)
        return false;
    switch (style.value) {
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
        return true;
    default:
        return false;
    }
}

// runs.rs:101-115
bool runs_inline_pills(const struct plan *p) {
    return runs_run_binds(p, runs_pill_test, nullptr);
}

// Whether every promotion of a node is an overflow-wrap.
static bool runs_only_wrap(const struct plan *p, const struct nodes_row *node) {
    EACH (promotion, tier2_promotions(p, node)) {
        if (promotion->first != GENERATED_STYLE_ID_OVERFLOW_WRAP)
            return false;
    }
    return true;
}

// Whether a node of the paragraph is one that a native paragraph cannot hold.
static bool runs_interactive_type(uint8_t node_type) {
    struct generated_node_type_option type = generated_node_type_from_wire(node_type);
    return type.some
           && (type.value == GENERATED_NODE_TYPE_CONTROL || type.value == GENERATED_NODE_TYPE_PRESSABLE
               || type.value == GENERATED_NODE_TYPE_TEXT || type.value == GENERATED_NODE_TYPE_TEXT_INPUT);
}

// Whether a node has an overflow-wrap or text-align that is not written as text.
static bool runs_wrap_or_align_unwritten(const struct plan *p, const struct nodes_row *node) {
    EACH (style, sites_styles(p, node)) {
        bool wrap_or_align =
            style->first == GENERATED_STYLE_ID_OVERFLOW_WRAP || style->first == GENERATED_STYLE_ID_TEXT_ALIGN;
        if (wrap_or_align && !bindings_row_direct_text(style->second, p).some)
            return true;
    }
    return false;
}

// runs.rs:119-162
bool runs_native_paragraph(const struct mounts_mounts *mounts, uint32_t id, enum admission_host host,
                           struct u32_set_option *glyph_sites) {
    const struct plan *p = mounts->plan;
    if (!glyph_sites->some) {
        struct u32_set promoted_nodes = {};
        for (uint32_t i = 0; i < p->nodes.count; i++) {
            if (tier2_promotions(p, &p->nodes.at[i]).count)
                u32_set_add(&promoted_nodes, i);
        }
        *glyph_sites = (struct u32_set_option){true, promoted_nodes};
    }
    struct u32_set promoted = glyph_sites->value;
    bool canvas = host == ADMISSION_HOST_ANDROID_CANVAS;
    struct u32_list ancestors =
        mounts_mounts_ancestors_until(UINT32_MAX, mounts, (struct u32_option){true, id},
                                      (struct u32_option){}, nullptr, nullptr, runs_never_boundary, nullptr);
    EACH (ancestor, ancestors) {
        uint32_t at = *ancestor;
        struct nodes_row node = plan_node(p, at);
        // UIKit can wrap a long token in the frame the inline solver measured.
        bool native_wrap = host == ADMISSION_HOST_UI_KIT && at == id && runs_only_wrap(p, &node);
        if ((!canvas && u32_set_has(promoted, at) && !native_wrap)
            || (at != id && runs_interactive_type(node.node_type)))
            return false;
        if (!canvas && promoted.count != 0 && runs_wrap_or_align_unwritten(p, &node))
            return false;
    }
    return true;
}

// Whether any node of the plan has a promotion.
static bool runs_any_promotion(const struct plan *p) {
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        if (tier2_promotions(p, &p->nodes.at[i]).count)
            return true;
    }
    return false;
}

// Whether a text node sits beside a run that the native reader cannot show.
static bool runs_beside(const struct plan *p, struct u32_list above) {
    EACH (ancestor, above) {
        if (runs_is_text(p, *ancestor) && !style_selection_reads_runs(p, *ancestor))
            return true;
    }
    return false;
}

// runs.rs:167-188
struct u32_set runs_split_paragraphs(const struct mounts_mounts *mounts) {
    const struct plan *p = mounts->plan;
    struct u32_set split = {};
    if (runs_any_promotion(p)) {
        for (uint32_t i = 0; i < p->nodes.count; i++)
            u32_set_add(&split, i);
        return split;
    }
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        struct u32_list above = mounts_mounts_ancestors_until(
            UINT32_MAX, mounts, n->parent, n->arm, runs_first_text, (void *)p, runs_outside_text, (void *)p);
        if (!runs_reader_run(p, n) || runs_beside(p, above)) {
            EACH (ancestor, above)
                u32_set_add(&split, *ancestor);
        }
    }
    return split;
}

// Whether a binding of a text node is one that the native reader can show.
static bool runs_reader_binding(const struct plan *p, const struct nodes_row *n, struct bindings_row b) {
    struct generated_style_id_option style = bindings_row_style_id(b);
    if (!style.some) {
        struct slice_option direct = bindings_row_direct_text(b, p);
        bool role =
            bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            && (!b.written
                || (sites_press_handler(p, n) && direct.some && slice_in(direct.value, "button", "link")));
        bool semantic = bindings_row_is_prop(b, GENERATED_PROP_ID_SEMANTIC_TAG) && direct.some
                        && slice_in(direct.value, "strong", "em");
        return bindings_row_is_prop(b, GENERATED_PROP_ID_TEXT)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_HREF)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_TEST_ID)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_FONT_SHORTHAND)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_LANG)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS) || role || semantic;
    }
    switch (style.value) {
    case GENERATED_STYLE_ID_USER_SELECT:
        return style_selection_selection_binding(p, b);
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE:
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
    case GENERATED_STYLE_ID_WHITE_SPACE:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
        return true;
    default:
        return false;
    }
}

// AppKit's reader knows the text, language, speech, font, colour, press, hover and horizontal
// padding of a run, and shows the run's background and border behind its text. It cannot hide a
// run.
static bool runs_reader_run(const struct plan *p, const struct nodes_row *n) {
    if (n->node_type == GENERATED_NODE_TYPE_IMAGE)
        return runs_run_symbol(p, n);
    if (n->node_type != GENERATED_NODE_TYPE_TEXT)
        return false;
    for (uint32_t id = n->handlers.start; id < n->handlers.start + n->handlers.len; id++) {
        enum event_kind event = plan_handler(p, id)->event;
        if (event != EVENT_KIND_PRESS && event != EVENT_KIND_HOVER)
            return false;
    }
    EACH (b, sites_node_bindings(p, n)) {
        if (!runs_reader_binding(p, n, *b))
            return false;
    }
    return true;
}
