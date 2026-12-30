// engine/core-plan/src/sites/buttons.rs
#include "../core-plan.h"

static bool buttons_face_geometry(enum generated_style_id id);
static bool buttons_button_custom_face_binding(const struct plan *p, struct bindings_row b);
static bool buttons_measurable_style(const struct plan *p, struct bindings_row b);
static bool buttons_sized_face(const struct plan *p, const struct nodes_row *node);
static bool buttons_known_face_child(const struct plan *p, const struct nodes_row *child, bool titles);
static struct u32_option buttons_button_size_word(const struct plan *p, struct slice raw);

static void buttons_ignore_size(void *context, uint32_t size) {
    (void)context;
    (void)size;
}

static void buttons_ignore_word(void *context, struct slice word) {
    (void)context;
    (void)word;
}

// buttons.rs:6-8
bool buttons_control_size(struct bindings_row b) {
    return bindings_row_is_style(b, GENERATED_STYLE_ID_CONTROL_SIZE);
}

// buttons.rs:12-14
bool buttons_implicit_control_size(struct bindings_row b) {
    return !b.written && buttons_control_size(b);
}

// buttons.rs:16-18
bool buttons_button_size_binding(struct bindings_row b) {
    return b.written && buttons_control_size(b);
}

// buttons.rs:20-22
struct generated_style_id_option buttons_written_style(struct bindings_row b) {
    struct generated_style_id_option id = bindings_row_style_id(b);
    return b.written ? id : (struct generated_style_id_option){};
}

// buttons.rs:24-29
bool buttons_caption_style(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_TEXT_ALIGN || id == GENERATED_STYLE_ID_WHITE_SPACE
           || id == GENERATED_STYLE_ID_LINE_CLAMP;
}

// buttons.rs:31-49
static bool buttons_face_geometry(enum generated_style_id id) {
    if (buttons_caption_style(id))
        return true;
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
        return true;
    default:
        return false;
    }
}

// buttons.rs:53-67
// Whether a binding customizes a native button's face geometry beyond UIKit's stock
// `UIButton.Configuration` metrics (`LLP 1258.004`).
static bool buttons_button_custom_face_binding(const struct plan *p, struct bindings_row b) {
    struct generated_style_id_option written = buttons_written_style(b);
    if (!written.some)
        return false;
    switch (written.value) {
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
        return true;
    case GENERATED_STYLE_ID_FLEX_DIRECTION: {
        struct plan_value_option literal = code_binding_literal_value(p, b);
        struct slice_option text = literal.some ? plan_value_as_str(&literal.value) : (struct slice_option){};
        return !(text.some && slice_is(text.value, "row"));
    }
    default:
        return buttons_face_geometry(written.value);
    }
}

static bool buttons_measurable_value(void *context, struct plan_value value) {
    (void)context;
    struct slice_option text = plan_value_as_str(&value);
    return text.some && buttons_measured_button_style(text.value).some;
}

// buttons.rs:69-73
static bool buttons_measurable_style(const struct plan *p, struct bindings_row b) {
    if (!bindings_row_is_prop(b, GENERATED_PROP_ID_BUTTON_STYLE))
        return true;
    return code_binding_closed_values(p, b, buttons_measurable_value, nullptr);
}

static bool buttons_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        if (is_control(next_code_point(text, &i)))
            return true;
    }
    return false;
}

// buttons.rs:77-85
struct slice_slice_pair_option buttons_button_symbol(struct slice source) {
    if (slice_starts(source, BUTTON_SPINNER))
        return (struct slice_slice_pair_option){};
    struct slice role = {};
    if (!slice_strip_prefix(source, TEXT("symbol:"), &role))
        return (struct slice_slice_pair_option){};
    struct slice key = symbols_apple_symbol_name(role);
    if (!key.length || buttons_has_control(role) || buttons_has_control(key))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {role, key}};
}

struct button_child_visit {
    bool (*check)(void *context, size_t, const struct nodes_row *, bool);
    void *context;
    struct bool_list *seen_text;
    const struct nodes_row *child;
    bool text;
};

static bool buttons_visit_owner(struct button_child_visit *visit, uint32_t owner) {
    visit->seen_text->at[owner] = visit->seen_text->at[owner] || visit->text;
    return visit->check(visit->context, owner, visit->child, !visit->text && visit->seen_text->at[owner]);
}

// buttons.rs:89-114
bool buttons_any_button_child(const struct mounts_mounts *mounts,
                              bool (*check)(void *context, size_t, const struct nodes_row *, bool),
                              void *context) {
    const struct plan *p = mounts->plan;
    struct bool_list seen_text = {allocate(p->nodes.count * sizeof(bool)), p->nodes.count, p->nodes.count};
    for (uint32_t idx = 0; idx < p->nodes.count; idx++) {
        const struct nodes_row *child = &p->nodes.at[idx];
        bool text = child->node_type == GENERATED_NODE_TYPE_TEXT;
        if (!text && child->node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        struct button_child_visit visit = {check, context, &seen_text, child, text};
        struct u32_option parent = sites_enclosing_row(p, child);
        if (parent.some) {
            if (buttons_visit_owner(&visit, parent.value))
                return true;
            continue;
        }
        struct u32_list owners = mounts_mounts_ancestors(mounts, child);
        EACH (owner, owners)
            if (*owner != idx && buttons_visit_owner(&visit, *owner))
                return true;
    }
    return false;
}

// buttons.rs:154-156
struct bool_list buttons_button_metrics_eligible_nodes(const struct plan *p) {
    struct component_cache components = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &components);
    return mounts_mounts_button_metrics_eligible_nodes(&mounts, true);
}

// buttons.rs:159-170
// A button with a size and style known in advance and no custom face.
static bool buttons_sized_face(const struct plan *p, const struct nodes_row *node) {
    bool sized = false;
    if (!sites_button(p, node))
        return false;
    struct bindings_row_list rows = sites_node_bindings(p, node);
    EACH (b, rows) {
        if (buttons_button_size_binding(*b)) {
            sized = true;
            if (!buttons_button_sizes(p, *b, buttons_ignore_size, nullptr))
                return false;
            continue;
        }
        if (buttons_button_custom_face_binding(p, *b) || !buttons_measurable_style(p, *b))
            return false;
    }
    return sized;
}

static bool buttons_symbol_value(void *context, struct plan_value value) {
    (void)context;
    struct slice_option text = plan_value_as_str(&value);
    return text.some && buttons_button_symbol(text.value).some;
}

// Whether one binding of a child is known in advance.
static bool buttons_known_face_binding(const struct plan *p, struct bindings_row b, bool text, bool titles) {
    if (text && bindings_row_is_prop(b, GENERATED_PROP_ID_TEXT_RESERVATION)) {
        // A blank first title keeps the button on the shared measurement.
        struct slice_option literal = bindings_row_direct_text(b, p);
        return !titles || (literal.some && !slice_starts(literal.value, TEXT("\n")));
    }
    if (text && bindings_row_is_prop(b, GENERATED_PROP_ID_TEXT))
        return code_closed_string_words(p, b, buttons_ignore_word, nullptr);
    if (!text && bindings_row_is_prop(b, GENERATED_PROP_ID_IMAGE_SOURCE))
        return code_binding_closed_values(p, b, buttons_symbol_value, nullptr);
    return !buttons_button_custom_face_binding(p, b);
}

// buttons.rs:173-190
// A title or symbol known in advance. `titles` includes the titles a caption names for its
// button.
static bool buttons_known_face_child(const struct plan *p, const struct nodes_row *child, bool titles) {
    bool text = child->node_type == GENERATED_NODE_TYPE_TEXT;
    struct bindings_row_list rows = sites_node_bindings(p, child);
    EACH (b, rows)
        if (!buttons_known_face_binding(p, *b, text, titles))
            return false;
    return true;
}

struct eligible_check {
    const struct plan *p;
    struct bool_list *eligible;
    bool titles;
};

static bool buttons_eligible_child(void *context, size_t owner, const struct nodes_row *child,
                                   bool trailing) {
    struct eligible_check *check = context;
    if (check->eligible->at[owner])
        check->eligible->at[owner] = !trailing && buttons_known_face_child(check->p, child, check->titles);
    return false;
}

// buttons.rs:194-206
struct bool_list mounts_mounts_button_metrics_eligible_nodes(const struct mounts_mounts *self, bool titles) {
    const struct plan *p = self->plan;
    struct bool_list eligible = {};
    EACH (node, p->nodes)
        PUSH(&eligible, buttons_sized_face(p, node));
    bool any = false;
    EACH (ok, eligible)
        any = any || *ok;
    if (any) {
        struct eligible_check check = {p, &eligible, titles};
        buttons_any_button_child(self, buttons_eligible_child, &check);
    }
    return eligible;
}

// buttons.rs:209-211
bool buttons_needs_button_metrics(const struct plan *p) {
    struct bool_list eligible = buttons_button_metrics_eligible_nodes(p);
    EACH (ok, eligible)
        if (*ok)
            return true;
    return false;
}

struct button_sizes_visit {
    const struct plan *p;
    void (*visit)(void *context, uint32_t);
    void *context;
};

static bool buttons_size_value(void *context, struct plan_value value) {
    struct button_sizes_visit *sizes = context;
    struct slice_option text = plan_value_as_str(&value);
    struct u32_option size =
        text.some ? buttons_button_size_word(sizes->p, text.value) : (struct u32_option){};
    if (!size.some)
        return false;
    sizes->visit(sizes->context, size.value);
    return true;
}

// buttons.rs:219-224
bool buttons_button_sizes(const struct plan *p, struct bindings_row b, void (*visit)(void *context, uint32_t),
                          void *context) {
    struct button_sizes_visit sizes = {p, visit, context};
    return code_binding_closed_values(p, b, buttons_size_value, &sizes);
}

// buttons.rs:226-238
static struct u32_option buttons_button_size_word(const struct plan *p, struct slice raw) {
    if (theme_any_token(p, raw).some)
        return (struct u32_option){};
    struct literal_literal literal = {.kind = LITERAL_LITERAL_STR, .str = raw};
    struct value_style_value_option value = literal_value_in(STYLE_PROP_ID_CONTROL_SIZE, literal, nullptr);
    if (!value.some || value.value.kind != VALUE_STYLE_VALUE_KEYWORD)
        return (struct u32_option){};
    return (struct u32_option){true, value.value.keyword};
}

// buttons.rs:240-245
struct u32_option buttons_measured_button_style(struct slice word) {
    for (uint32_t index = 0; index < BUTTON_STYLES.count; index++) {
        if (slice_equal(BUTTON_STYLES.at[index], word))
            return kind_measured_button_ordinal(index + 1);
    }
    return (struct u32_option){};
}

// buttons.rs:247-257
bool buttons_control_sizing(const struct plan *p, const struct nodes_row *n, struct bindings_row b) {
    if (!b.written) {
        struct layout_kind_option kind = sites_form_control(p, n);
        struct slice_option text = bindings_row_direct_text(b, p);
        return kind.some && kind.value == LAYOUT_KIND_SWITCH && text.some
               && slice_is(text.value, "-exact-grouped-switch-size");
    }
    if (!sites_button(p, n) || !buttons_button_sizes(p, b, buttons_ignore_size, nullptr))
        return false;
    struct bindings_row_list styles = sites_node_bindings(p, n);
    EACH (style, styles)
        if (!buttons_measurable_style(p, *style))
            return false;
    return true;
}
