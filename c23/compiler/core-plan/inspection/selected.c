// engine/core-plan/src/inspection/selected.rs
#include "../core-plan.h"

enum : size_t { BOX_SLOTS = 512 };

#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_GRADIENTS
static struct slice_option selected_gradient_refusal(const struct plan *p, const struct nodes_row *n,
                                                     struct bindings_row b, bool uikit);
#endif

static struct slice_option refused(struct slice reason) {
    return (struct slice_option){true, reason};
}

// The gaps of a cached box are kept with the box, so a hit reports them again.
struct box_gap_store {
    void (*record_gap)(void *context, struct slice);
    void *record_gap_context;
    bool store;
    struct slice_list *gaps;
};

static void box_gap_store_record(void *context, struct slice key) {
    struct box_gap_store *sink = context;
    sink->record_gap(sink->record_gap_context, key);
    if (sink->store)
        PUSH(sink->gaps, key);
}

// selected.rs:8-17
struct size_list selected_child_counts(const struct plan *p) {
    struct size_list counts = {};
    for (uint32_t i = 0; i < p->nodes.count; i++)
        PUSH(&counts, 0);
    EACH (n, p->nodes) {
        if (n->parent.some)
            counts.at[n->parent.value]++;
    }
    struct u32_list mounts = sites_mount_parents(p);
    EACH (id, mounts)
        counts.at[*id] = VARIABLE_CHILDREN;
    return counts;
}

// selected.rs:50-55
struct box_cache box_cache_new(void) {
    return (struct box_cache){};
}

// selected.rs:57-101
struct box_summary box_cache_inspect_or_cached(
    struct box_cache *self, bool cacheable, struct box_kind kind, bool direct_child, struct u32_list sig,
    void (*record_gap)(void *context, struct slice), void *record_gap_context,
    struct box_summary (*build)(void *context, struct box_kind, void (*)(void *context, struct slice),
                                void *),
    void *build_context) {
    if (!cacheable)
        return build(build_context, kind, record_gap, record_gap_context);
    uint8_t kind_bits = (uint8_t)(kind.text | kind.button << 1 | kind.control << 2 | kind.field << 3
                                  | kind.image << 4 | kind.metadata << 5 | (kind.image && direct_child) << 6);
    uint64_t h = kind_bits;
    EACH (id, sig)
        h = (h ^ *id) * 0xbf58476d1ce4e5b9ull;
    size_t pos = (size_t)(h ^ (h >> 31)) & (BOX_SLOTS - 1);
    while (self->slots.at[pos] != 0) {
        const struct u8_u32_list_box_summary_slice_list_tuple *entry =
            &self->entries.at[self->slots.at[pos] - 1];
        if (entry->first == kind_bits && u32_list_equal(entry->second, sig)) {
            EACH (key, entry->fourth)
                record_gap(record_gap_context, *key);
            return entry->third;
        }
        pos = (pos + 1) & (BOX_SLOTS - 1);
    }
    bool store = self->entries.count < BOX_SLOTS / 2;
    struct slice_list gaps = {};
    struct box_gap_store sink = {record_gap, record_gap_context, store, &gaps};
    struct box_summary summary = build(build_context, kind, box_gap_store_record, &sink);
    if (store) {
        self->slots.at[pos] = (uint16_t)(self->entries.count + 1);
        PUSH(&self->entries, {kind_bits, u32_list_clone(sig), summary, gaps});
    }
    return summary;
}

// selected.rs:105-114
// A bound choice cannot replay another declaration when the guard changes.
struct size_option selected_single_writer(struct style_prop_id_option style) {
    if (!style.some)
        return (struct size_option){};
    if (style_prop_id_equal(style.value, STYLE_PROP_ID_DISPLAY))
        return (struct size_option){true, 0};
    if (style_prop_id_equal(style.value, STYLE_PROP_ID_GRID_COLUMNS))
        return (struct size_option){true, 1};
    if (style_prop_id_equal(style.value, STYLE_PROP_ID_GRID_ROWS))
        return (struct size_option){true, 2};
    return (struct size_option){};
}

// selected.rs:116-152
bool selected_needs_node_check(struct bindings_row b, struct support_lower_option rule, bool computed) {
    if (b.kind == BINDING_KIND_PROP)
        return b.id == GENERATED_PROP_ID_TRANSFORM_DRAG_FOR;
    struct generated_style_id_option style = generated_style_id_from_bit(b.id);
    if (style.some) {
        switch (style.value) {
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS || EXACT_VECTOR_CLIPS
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        case GENERATED_STYLE_ID_TRANSFORM:
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS
        case GENERATED_STYLE_ID_CLIP_PATH:
        case GENERATED_STYLE_ID_SVG_MASK:
#endif
            return rule.some;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_GRADIENTS
        case GENERATED_STYLE_ID_FILL:
        case GENERATED_STYLE_ID_STROKE:
        case GENERATED_STYLE_ID_CX:
        case GENERATED_STYLE_ID_CY:
        case GENERATED_STYLE_ID_R:
        case GENERATED_STYLE_ID_STOP_COLOR:
        case GENERATED_STYLE_ID_STOP_OPACITY:
            return rule.some && !computed;
#endif
        case GENERATED_STYLE_ID_CONTROL_SIZE:
        case GENERATED_STYLE_ID_CLIP_RULE:
        case GENERATED_STYLE_ID_SCROLL_BEHAVIOR:
        case GENERATED_STYLE_ID_FIELD_SIZING:
        case GENERATED_STYLE_ID_RESIZE:
        case GENERATED_STYLE_ID_BACKGROUND_IMAGE:
        case GENERATED_STYLE_ID_TRANSFORM_ORIGIN:
        case GENERATED_STYLE_ID_SYMBOL_RENDERING:
        case GENERATED_STYLE_ID_SYMBOL_PALETTE:
        case GENERATED_STYLE_ID_ROTATE:
        case GENERATED_STYLE_ID_ROTATE_AXIS:
        case GENERATED_STYLE_ID_LAYOUT_TRANSITION:
#if !EXACT_CORE_PRODUCT
        case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
        case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
        case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
        case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
#endif
        case GENERATED_STYLE_ID_FIT:
            return true;
        case GENERATED_STYLE_ID_OVERFLOW_X:
            return computed;
        default:
            break;
        }
    }
    struct style_prop_id_option property =
        rule.some ? support_lower_style(rule.value) : (struct style_prop_id_option){};
    if (selected_single_writer(property).some)
        return computed;
    return (rule.some && style_selection_opt_out_row(b.id)) || visibility_declaration(b);
}

// selected.rs:154-212
struct slice_option selected_style_refusal(const struct plan *p, const struct nodes_row *n,
                                           struct bindings_row b, bool supported, bool uikit) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_CONTROL_SIZE) && supported
        && !buttons_control_sizing(p, n, b))
        return refused(TEXT("value.style.control_size"));
    struct slice_option text = bindings_row_direct_text(b, p);
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_SCROLL_BEHAVIOR) && supported
        && (n->node_type != GENERATED_NODE_TYPE_SCROLL_VIEW
            || !(text.some && slice_in(text.value, "auto", "smooth"))))
        return refused(TEXT("value.style.scroll_behavior"));
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_TRANSFORM)) {
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS
        bool clip = n->node_type == GENERATED_NODE_TYPE_SVG_CLIP_PATH;
#else
        bool clip = false;
#endif
        if (!(clip || sites_svg_part(n)) || !text.some)
            return refused(TEXT("value.style.transform"));
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS
    bool clip_path = bindings_row_is_style(b, GENERATED_STYLE_ID_CLIP_PATH);
    if ((clip_path || bindings_row_is_style(b, GENERATED_STYLE_ID_SVG_MASK))
        && (!sites_svg_part(n) || !text.some))
        return refused(clip_path ? TEXT("value.style.clip_path") : TEXT("value.style.svg_mask"));
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_GRADIENTS
    struct slice_option gradient = selected_gradient_refusal(p, n, b, uikit);
    if (gradient.some)
        return gradient;
#else
    (void)uikit;
#endif
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_CLIP_RULE)) {
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS
        struct generated_node_type_option wire = generated_node_type_from_wire(n->node_type);
        bool svg = n->node_type == GENERATED_NODE_TYPE_SVG || sites_svg_part(n)
                   || (wire.some
                       && (wire.value == GENERATED_NODE_TYPE_SVG_DEFS
                           || wire.value == GENERATED_NODE_TYPE_SVG_CLIP_PATH));
#else
        bool svg = n->node_type == GENERATED_NODE_TYPE_SVG || sites_svg_part(n);
#endif
        struct plan_value_option literal = computed_literal_value(p, b);
        bool valid = literal.some && literal.value.kind == PLAN_VALUE_STR
                     && (slice_is(literal.value.str, "nonzero") || slice_is(literal.value.str, "evenodd"));
        if (!svg || !valid)
            return refused(TEXT("value.style.clip_rule"));
    }
    return (struct slice_option){};
}

#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_GRADIENTS
static bool gradient_reference(struct slice text, const struct nodes_row *n, bool uikit) {
    struct slice head = slice_trim_start(text);
    return head.length >= 4 && slice_equal_ignore_case(slice_to(head, 4), TEXT("url("))
           && !(uikit && (sites_svg_part(n) || n->node_type == GENERATED_NODE_TYPE_SVG));
}

static bool gradient_percent(struct slice text, const struct nodes_row *n) {
    return slice_ends(slice_trim_end(text), TEXT("%"))
           && n->node_type != GENERATED_NODE_TYPE_SVG_RADIAL_GRADIENT;
}

// selected.rs:217-245
// The vector catalogue reads a gradient and its references at build, so each must be literal and
// sit where the catalogue looks for it.
static struct slice_option selected_gradient_refusal(const struct plan *p, const struct nodes_row *n,
                                                     struct bindings_row b, bool uikit) {
    struct slice_option direct = bindings_row_direct_text(b, p);
    struct slice text = direct.some ? direct.value : (struct slice){};
    struct generated_style_id_option style = bindings_row_style_id(b);
    if (!style.some)
        return (struct slice_option){};
    switch (style.value) {
    case GENERATED_STYLE_ID_FILL:
        if (gradient_reference(text, n, uikit))
            return refused(TEXT("value.style.fill"));
        break;
    case GENERATED_STYLE_ID_STROKE:
        if (gradient_reference(text, n, uikit))
            return refused(TEXT("value.style.stroke"));
        break;
    case GENERATED_STYLE_ID_CX:
        if (gradient_percent(text, n))
            return refused(TEXT("value.style.cx"));
        break;
    case GENERATED_STYLE_ID_CY:
        if (gradient_percent(text, n))
            return refused(TEXT("value.style.cy"));
        break;
    case GENERATED_STYLE_ID_R:
        if (gradient_percent(text, n))
            return refused(TEXT("value.style.r"));
        break;
    case GENERATED_STYLE_ID_STOP_COLOR:
        if (!computed_literal_value(p, b).some)
            return refused(TEXT("value.style.stop_color"));
        break;
    case GENERATED_STYLE_ID_STOP_OPACITY:
        if (!computed_literal_value(p, b).some)
            return refused(TEXT("value.style.stop_opacity"));
        break;
    default:
        break;
    }
    return (struct slice_option){};
}
#endif
