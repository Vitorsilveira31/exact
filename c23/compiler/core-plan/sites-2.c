// engine/core-plan/src/sites.rs
#include "core-plan.h"

static bool sites_never_shrinks(const struct plan *p, struct bindings_row fit);
static bool sites_plain_text(const struct plan *p, uint32_t id, bool (*leaf)(void *context, uint32_t),
                             void *context);
static bool sites_can_say(const struct plan *p, struct bindings_row b,
                          bool (*such)(void *context, struct slice), void *context);
static struct layout_kind_option sites_table_tag(struct slice tag);
static bool sites_color_input(const struct plan *p, const struct nodes_row *n);
static struct u32_list sites_controls_of_kind(const struct plan *p, enum layout_kind kind);
static bool sites_in_alert(const struct plan *p, bool (*asks)(void *context, const struct nodes_row *),
                           void *context);
static bool sites_may_emit_none(struct u8_list code);

// The text of an option is the literal, as in Rust's `text == Some("literal")`.
static bool sites_text_is(struct slice_option text, const char *literal) {
    return text.some && slice_is(text.value, literal);
}

static bool sites_has_prop(const struct plan *p, const struct nodes_row *node, enum generated_prop_id prop) {
    EACH (b, sites_node_bindings(p, node))
        if (bindings_row_is_prop(*b, prop))
            return true;
    return false;
}

static bool sites_form_is(const struct plan *p, const struct nodes_row *node, enum layout_kind kind) {
    struct layout_kind_option found = sites_form_control(p, node);
    return found.some && found.value == kind;
}

// The callbacks of `sites_can_say` and the closed-word walks.
struct sites_say {
    bool (*such)(void *context, struct slice);
    void *such_context;
    bool known;
};

static bool sites_say_value(void *context, struct plan_value value) {
    struct sites_say *say = context;
    say->known |= value.kind == PLAN_VALUE_STR && say->such(say->such_context, value.str);
    return true;
}

static bool sites_word_middle(void *, struct slice word) {
    return slice_equal_ignore_case(slice_trim(word), TEXT("-exact-middle"));
}

static bool sites_word_concentric(void *, struct slice word) {
    uint32_t start = 0;
    for (uint32_t i = 0; i <= word.length; i++) {
        bool split = i == word.length || word.at[i] == '(' || word.at[i] == ',' || word.at[i] == ')';
        if (!split)
            continue;
        if (slice_equal_ignore_case(slice_trim(slice_range(word, start, i)), TEXT("-exact-concentric")))
            return true;
        start = i + 1;
    }
    return false;
}

static bool sites_word_gap(void *, struct slice word) {
    struct slice name = slice_trim_start(word);
    return name.length >= 11 && slice_equal_ignore_case(slice_to(name, 11), TEXT("-exact-gap("));
}

static void sites_mark_spinbutton(void *context, struct slice word) {
    if (slice_is(word, "spinbutton"))
        *(bool *)context = true;
}

static bool sites_always(void *, uint32_t, uint32_t, bool) {
    return true;
}

static bool sites_is_image(void *, const struct nodes_row *n) {
    return n->node_type == GENERATED_NODE_TYPE_IMAGE;
}

// sites.rs:467-510
struct sites_site sites_site_with_styles(
    const struct plan *p, uint32_t id,
    struct computed_declaration_option (*styles)(const struct plan *, struct bindings_row,
                                                 const struct plan_value *),
    struct clip_unit_option clips) {
    struct nodes_row node = plan_node(p, id);
    struct bool_x2 scrolled = scroll_axes(clips, p, &node);
    // The last placeholder binding decides; a null `styles` is the Rust `None` of the style link.
    struct bindings_row placeholder = {};
    bool has_placeholder = false;
    EACH (b, sites_node_bindings(p, &node))
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_PLACEHOLDER_COLOR)) {
            placeholder = *b;
            has_placeholder = true;
        }
    struct u32_x2_option placeholder_colour = {};
    if (has_placeholder && styles) {
        struct u32_option text = bytecode_direct(plan_code_at(p, placeholder.expr), OPCODE_STR);
        if (text.some) {
            struct plan_value value = {.kind = PLAN_VALUE_STR,
                                       .str = plan_str(p, (struct str_id){text.value})};
            struct computed_declaration_option declared = styles(p, placeholder, &value);
            if (declared.some && declared.value.kind == COMPUTED_DECLARATION_PLACEHOLDER_COLOUR)
                placeholder_colour = (struct u32_x2_option){true, declared.value.placeholder_colour};
        }
    }
    // The product does not set exact_core_product, so the composition events always count.
    return (struct sites_site){
        .declaration = id,
        .node_type = node.node_type,
        .hidden = false,
        .clips = scrolled.at[0] && scrolled.at[1],
#if EXACT_NATIVE
        .content_sizing = sites_site_growing_textarea(p, &node),
        .selection_change = node.node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                            && sites_handles(p, &node, EVENT_KIND_SELECTIONCHANGE),
#if !EXACT_CORE_PRODUCT || EXACT_COMPOSITION
        .composition_start = node.node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                             && sites_handles(p, &node, EVENT_KIND_COMPOSITIONSTART),
        .composition_end = node.node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                           && sites_handles(p, &node, EVENT_KIND_COMPOSITIONEND),
#endif
        .paste = PASTES && node.node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                 && sites_handles(p, &node, EVENT_KIND_PASTE),
#endif
        .placeholder_colour = placeholder_colour,
        .root = !node.parent.some && !node.arm.some,
        .press = sites_press_handler(p, &node),
        .control = sites_literal_prop(p, &node, GENERATED_PROP_ID_TYPE),
    };
}

#if EXACT_NATIVE
// sites.rs:514-530
bool sites_site_implicit_background(const struct sites_site *self, const struct plan *p) {
    if ((p->route_inspectors.count == 0 && p->route_splits.count == 0) || self->declaration == VIEW)
        return false;
    struct nodes_row node = plan_node(p, self->declaration);
    bool found = false;
    EACH (b, sites_node_bindings(p, &node))
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_BACKGROUND_COLOR)) {
            if (b->written)
                return false;
            found = true;
        }
    return found;
}
#endif

// sites.rs:533-535
struct slice_option sites_site_control(const struct sites_site *self, const struct plan *p) {
    if (!self->control.some)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(p, self->control.value)};
}

// sites.rs:538-540
bool sites_press_handler(const struct plan *p, const struct nodes_row *node) {
    return sites_handles(p, node, EVENT_KIND_PRESS);
}

// sites.rs:542-544
bool sites_handles(const struct plan *p, const struct nodes_row *node, enum event_kind event) {
    EACH (id, handlers_range_iter(node->handlers))
        if (plan_handler(p, *id)->event == event)
            return true;
    return false;
}

// sites.rs:547-551
bool sites_computes_translate(const struct plan *p) {
    EACH (b, p->bindings) {
        struct generated_style_id_option style = bindings_row_style_id(*b);
        if (style.some && style.value == GENERATED_STYLE_ID_TRANSLATE && !computed_literal_value(p, *b).some)
            return true;
    }
    return false;
}

// sites.rs:575-577
bool sites_vertical_input(const struct plan *plan, const struct nodes_row *node) {
    return sites_has_prop(plan, node, GENERATED_PROP_ID_TEXT_AXIS);
}

// sites.rs:579-596
bool sites_editor_sizing(const struct plan *plan, const struct nodes_row *node, struct bindings_row binding) {
    bool textarea = native_tables_editor(plan, node, false);
    if (!textarea && !sites_vertical_input(plan, node))
        return false;
    struct slice_option value = bindings_row_direct_text(binding, plan);
    if (binding.id == GENERATED_STYLE_ID_RESIZE)
        return textarea && sites_text_is(value, "none");
    if (sites_text_is(value, "fixed"))
        return true;
    if (sites_text_is(value, "content"))
        return sites_has_prop(plan, node, GENERATED_PROP_ID_VALUE)
               && sites_handles(plan, node, EVENT_KIND_INPUT);
    return false;
}

// sites.rs:599-606
bool sites_shrinks_one_line(const struct plan *p, uint32_t id, struct bindings_row fit,
                            bool (*leaf)(void *context, uint32_t), void *context) {
    return sites_never_shrinks(p, fit) || sites_plain_line(p, id, leaf, context);
}

// sites.rs:610-617
bool sites_shrinks_lines(const struct plan *p, uint32_t id, struct bindings_row fit,
                         bool (*leaf)(void *context, uint32_t), void *context) {
    return sites_never_shrinks(p, fit) || sites_plain_text(p, id, leaf, context);
}

// sites.rs:619-622
static bool sites_never_shrinks(const struct plan *p, struct bindings_row fit) {
    struct slice_option text = bindings_row_direct_text(fit, p);
    return text.some && slice_equal_ignore_case(slice_trim(text.value), TEXT("none"));
}

// sites.rs:625-632
bool sites_plain_line(const struct plan *p, uint32_t id, bool (*leaf)(void *context, uint32_t),
                      void *context) {
    struct nodes_row node = plan_node(p, id);
    struct bindings_row white_space = {};
    bool found = false;
    EACH (pair, sites_styles(p, &node))
        if (pair->first == GENERATED_STYLE_ID_WHITE_SPACE) {
            white_space = pair->second;
            found = true;
        }
    if (!found)
        return false;
    struct plan_value_option value = style_selection_unthemed_literal(p, white_space);
    return value.some && value.value.kind == PLAN_VALUE_STR && slice_is(value.value.str, "nowrap")
           && sites_plain_text(p, id, leaf, context);
}

// sites.rs:635-649
// A paragraph of its own, whose elements `leaf` accepts. A native control lays out its own text.
static bool sites_plain_text(const struct plan *p, uint32_t id, bool (*leaf)(void *context, uint32_t),
                             void *context) {
    struct nodes_row node = plan_node(p, id);
    if (node.node_type != GENERATED_NODE_TYPE_TEXT || sites_has_prop(p, &node, GENERATED_PROP_ID_MARKUP))
        return false;
    if (!leaf(context, id))
        return false;
    // The compiler expands a component inside a paragraph, so its text has the paragraph around it.
    struct u32_option at = sites_enclosing(p, id);
    if (at.some) {
        struct generated_node_type_option kind =
            generated_node_type_from_wire(plan_node(p, at.value).node_type);
        if (kind.some
            && (kind.value == GENERATED_NODE_TYPE_CONTROL || kind.value == GENERATED_NODE_TYPE_TEXT
                || kind.value == GENERATED_NODE_TYPE_TEXT_INPUT))
            return false;
    }
    return true;
}

// sites.rs:652-655
bool sites_cuts_middle(const struct plan *p, struct bindings_row b) {
    return bindings_row_is_style(b, GENERATED_STYLE_ID_TEXT_OVERFLOW)
           && sites_can_say(p, b, sites_word_middle, NULL);
}

// sites.rs:658-673
bool sites_follows_box_around(const struct plan *p, struct bindings_row b) {
    bool corner = bindings_row_is_style(b, GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT)
                  || bindings_row_is_style(b, GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT)
                  || bindings_row_is_style(b, GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT)
                  || bindings_row_is_style(b, GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT);
    return corner && sites_can_say(p, b, sites_word_concentric, NULL);
}

// sites.rs:676-682
bool sites_gaps_lines(const struct plan *p, struct bindings_row b) {
    return bindings_row_is_style(b, GENERATED_STYLE_ID_LINE_HEIGHT)
           && sites_can_say(p, b, sites_word_gap, NULL);
}

// sites.rs:685-692
// Whether the binding can have such a word. An open value counts when the plan holds one.
static bool sites_can_say(const struct plan *p, struct bindings_row b,
                          bool (*such)(void *context, struct slice), void *context) {
    struct sites_say say = {such, context, false};
    bool closed = code_binding_closed_values(p, b, sites_say_value, &say);
    if (say.known)
        return true;
    if (closed)
        return false;
    EACH (s, p->strings)
        if (such(context, *s))
            return true;
    return false;
}

// sites.rs:694-700
struct str_id_option sites_literal_prop(const struct plan *p, const struct nodes_row *node,
                                        enum generated_prop_id prop) {
    struct bindings_row last = {};
    bool found = false;
    EACH (b, sites_node_bindings(p, node))
        if (bindings_row_is_prop(*b, prop)) {
            last = *b;
            found = true;
        }
    if (!found)
        return (struct str_id_option){};
    struct u32_option id = bytecode_direct(plan_code_at(p, last.expr), OPCODE_STR);
    if (!id.some)
        return (struct str_id_option){};
    return (struct str_id_option){true, {id.value}};
}

// sites.rs:704-706
struct slice_option sites_literal_text(const struct plan *p, const struct nodes_row *node,
                                       enum generated_prop_id prop) {
    struct str_id_option id = sites_literal_prop(p, node, prop);
    if (!id.some)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(p, id.value)};
}

// sites.rs:711-713
bool sites_button_box(const struct plan *p, const struct nodes_row *n) {
    return n->node_type == GENERATED_NODE_TYPE_PRESSABLE
           && !sites_literal_prop(p, n, GENERATED_PROP_ID_HREF).some;
}

// sites.rs:714-716
bool sites_dialog_block(const struct plan *p, const struct nodes_row *n) {
    return n->node_type == GENERATED_NODE_TYPE_VIEW
           && sites_text_is(sites_literal_text(p, n, GENERATED_PROP_ID_SEMANTIC_TAG), "dialog");
}

// sites.rs:719-721
bool sites_own_window(const struct plan *p, const struct nodes_row *n) {
    return sites_dialog_block(p, n) || sites_has_prop(p, n, GENERATED_PROP_ID_POPOVER);
}

// sites.rs:724-729
bool sites_authored_scroller(const struct plan *p, const struct nodes_row *n) {
    EACH (b, sites_node_bindings(p, n)) {
        if (!bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_X)
            && !bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_Y))
            continue;
        struct slice_option text = bindings_row_direct_text(*b, p);
        if (!(text.some && slice_in(text.value, "visible", "hidden", "clip")))
            return true;
    }
    return false;
}

// sites.rs:730-750
struct layout_kind_option sites_view_kind(const struct plan *p, const struct nodes_row *n) {
    if (n->node_type != GENERATED_NODE_TYPE_VIEW)
        return (struct layout_kind_option){};
    struct slice_option tag = {};
    bool popover = false, sticky = false;
    EACH (b, sites_node_bindings(p, n)) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG))
            tag = bindings_row_direct_text(*b, p);
        else if (bindings_row_is_prop(*b, GENERATED_PROP_ID_POPOVER))
            popover = bindings_row_direct_text(*b, p).some;
        else if (b->written && bindings_row_is_style(*b, GENERATED_STYLE_ID_POSITION_TYPE))
            sticky = sites_text_is(bindings_row_direct_text(*b, p), "sticky");
    }
    if (sites_text_is(tag, "dialog"))
        return (struct layout_kind_option){true, LAYOUT_KIND_DIALOG};
    if (popover && !sticky)
        return (struct layout_kind_option){true, LAYOUT_KIND_POPOVER};
    if (tag.some)
        return sites_table_tag(tag.value);
    return (struct layout_kind_option){};
}

// sites.rs:751-762
static struct layout_kind_option sites_table_tag(struct slice tag) {
    if (slice_is(tag, "table"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE};
    if (slice_is(tag, "caption"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE_CAPTION};
    if (slice_is(tag, "thead"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE_HEAD};
    if (slice_is(tag, "tbody"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE_BODY};
    if (slice_is(tag, "tfoot"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE_FOOT};
    if (slice_is(tag, "tr"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE_ROW};
    if (slice_in(tag, "th", "td"))
        return (struct layout_kind_option){true, LAYOUT_KIND_TABLE_CELL};
    return (struct layout_kind_option){};
}

// sites.rs:763-768
struct layout_kind_option sites_table_part(const struct plan *p, const struct nodes_row *n) {
    if (n->node_type != GENERATED_NODE_TYPE_VIEW)
        return (struct layout_kind_option){};
    struct slice_option tag = sites_literal_text(p, n, GENERATED_PROP_ID_SEMANTIC_TAG);
    if (!tag.some)
        return (struct layout_kind_option){};
    return sites_table_tag(tag.value);
}

// sites.rs:769-788
struct layout_kind_option sites_form_control(const struct plan *p, const struct nodes_row *n) {
    if (n->node_type != GENERATED_NODE_TYPE_CONTROL) {
        if (COLOR_WELLS && sites_color_input(p, n))
            return (struct layout_kind_option){true, LAYOUT_KIND_COLOR};
        return (struct layout_kind_option){};
    }
    struct slice_option ty = sites_literal_text(p, n, GENERATED_PROP_ID_TYPE);
    struct slice_option role = sites_literal_text(p, n, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    enum layout_kind kind;
    if (sites_text_is(ty, "button") || sites_text_is(ty, "progress"))
        return (struct layout_kind_option){};
    if (sites_text_is(ty, "file"))
        kind = LAYOUT_KIND_FILE;
    else if (sites_text_is(ty, "select"))
        kind = LAYOUT_KIND_SELECT;
    else if (sites_text_is(ty, "range") && sites_text_is(role, "spinbutton"))
        kind = LAYOUT_KIND_STEPPER;
    else if (sites_text_is(ty, "range"))
        kind = LAYOUT_KIND_RANGE;
    else if (sites_text_is(ty, "date"))
        kind = LAYOUT_KIND_DATE;
    else if (sites_text_is(ty, "time"))
        kind = LAYOUT_KIND_TIME;
    else if (sites_text_is(ty, "datetime-local"))
        kind = LAYOUT_KIND_DATE_TIME_LOCAL;
    else if (sites_text_is(ty, "radio"))
        kind = LAYOUT_KIND_CHECKBOX;
    else if (sites_text_is(role, "switch"))
        kind = LAYOUT_KIND_SWITCH;
    else
        kind = LAYOUT_KIND_CHECKBOX;
    return (struct layout_kind_option){true, kind};
}

// sites.rs:790-792
static bool sites_color_input(const struct plan *p, const struct nodes_row *n) {
    return n->node_type == GENERATED_NODE_TYPE_TEXT_INPUT
           && sites_text_is(sites_literal_text(p, n, GENERATED_PROP_ID_TYPE), "color");
}

// sites.rs:794-799
static struct u32_list sites_controls_of_kind(const struct plan *p, enum layout_kind kind) {
    struct u32_list out = {};
    for (uint32_t i = 0; i < p->nodes.count; i++)
        if (sites_form_is(p, &p->nodes.at[i], kind))
            PUSH(&out, i);
    return out;
}

// sites.rs:801-803
bool sites_needs_switch(const struct plan *p) {
    return sites_controls_of_kind(p, LAYOUT_KIND_SWITCH).count > 0;
}

// sites.rs:823-825
bool sites_alert_icon(const struct plan *p) {
    return sites_in_alert(p, sites_is_image, NULL);
}

// sites.rs:827-840
static bool sites_in_alert(const struct plan *p, bool (*asks)(void *context, const struct nodes_row *),
                           void *context) {
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &cache);
    EACH (n, p->nodes) {
        if (!asks(context, n))
            continue;
        // A button of the alert has rows of its own, so only a direct row counts.
        struct u32_list parents = mounts_mounts_ancestors_until(UINT32_MAX, &mounts, n->parent, n->arm, NULL,
                                                                NULL, sites_always, NULL);
        EACH (id, parents) {
            struct nodes_row owner = plan_node(p, *id);
            if (sites_dialog_block(p, &owner)
                && sites_text_is(sites_literal_text(p, &owner, GENERATED_PROP_ID_ACCESSIBILITY_ROLE),
                                 "alertdialog"))
                return true;
        }
    }
    return false;
}

// sites.rs:883-885
bool sites_file_input(const struct plan *p, const struct nodes_row *node) {
    return sites_form_is(p, node, LAYOUT_KIND_FILE);
}

// sites.rs:887-889
struct u32_list sites_range_inputs(const struct plan *p) {
    return sites_controls_of_kind(p, LAYOUT_KIND_RANGE);
}

// sites.rs:896-898
bool sites_needs_stepper(const struct plan *p) {
    return sites_controls_of_kind(p, LAYOUT_KIND_STEPPER).count > 0;
}

// sites.rs:906-912
bool sites_hosts_spinbutton(const struct plan *p, const struct nodes_row *node) {
    return node->node_type == GENERATED_NODE_TYPE_VIEW && sites_handles(p, node, EVENT_KIND_KEY)
           && !sites_handles(p, node, EVENT_KIND_PRESS)
           && (sites_has_prop(p, node, GENERATED_PROP_ID_TAB_INDEX)
               || sites_has_prop(p, node, GENERATED_PROP_ID_FOCUSABLE));
}

// sites.rs:915-924
bool sites_is_own_spinbutton(const struct plan *p, const struct nodes_row *node) {
    if (!sites_hosts_spinbutton(p, node))
        return false;
    EACH (b, sites_node_bindings(p, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            continue;
        bool named = false;
        bool closed = code_closed_words(p, *b, sites_mark_spinbutton, &named);
        if (named || !closed)
            return true;
    }
    return false;
}

// sites.rs:927-929
bool sites_own_spinbutton(const struct plan *p) {
    EACH (node, p->nodes)
        if (sites_is_own_spinbutton(p, node))
            return true;
    return false;
}

// sites.rs:931-935
bool sites_needs_slider_text(const struct plan *p) {
    EACH (id, sites_range_inputs(p)) {
        struct nodes_row node = plan_node(p, *id);
        if (sites_has_prop(p, &node, GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT))
            return true;
    }
    EACH (id, sites_controls_of_kind(p, LAYOUT_KIND_STEPPER)) {
        struct nodes_row node = plan_node(p, *id);
        if (sites_has_prop(p, &node, GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT))
            return true;
    }
    return false;
}

// sites.rs:1017-1019
bool sites_range_input(const struct plan *p, const struct nodes_row *node) {
    return sites_form_is(p, node, LAYOUT_KIND_RANGE);
}

// sites.rs:1032-1034
bool sites_button(const struct plan *p, const struct nodes_row *n) {
    return n->node_type == GENERATED_NODE_TYPE_CONTROL
           && sites_text_is(sites_literal_text(p, n, GENERATED_PROP_ID_TYPE), "button");
}

// sites.rs:1037-1057
struct layout_kind_option sites_progress(const struct plan *p, const struct nodes_row *n) {
    if (n->node_type != GENERATED_NODE_TYPE_CONTROL
        || !sites_text_is(sites_literal_text(p, n, GENERATED_PROP_ID_TYPE), "progress"))
        return (struct layout_kind_option){};
    bool determinate = false;
    EACH (b, sites_node_bindings(p, n))
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_VALUE)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_START)) {
            if (sites_may_emit_none(plan_code_at(p, b->expr)))
                return (struct layout_kind_option){};
            determinate = true;
        }
    if (determinate)
        return (struct layout_kind_option){true, LAYOUT_KIND_PROGRESS_BAR};
    return (struct layout_kind_option){true, LAYOUT_KIND_PROGRESS};
}

// sites.rs:1059-1061
static bool sites_may_emit_none(struct u8_list code) {
    EACH (step, bytecode_instructions(code))
        if (!step->ok || step->value.op == OPCODE_NONE)
            return true;
    return false;
}

// sites.rs:1065-1098
struct layout_kind_option sites_selected_layout_kind(bool lists, uint32_t rows, const struct plan *p,
                                                     const struct nodes_row *n) {
    struct generated_node_type_option ty = generated_node_type_from_wire(n->node_type);
    struct layout_kind_option special = {};
    if (ty.some) {
        switch (ty.value) {
        case GENERATED_NODE_TYPE_CONTROL:
            if (sites_button(p, n))
                special = (struct layout_kind_option){true, LAYOUT_KIND_BUTTON};
            else
                special = sites_progress(p, n);
            if (!special.some)
                special = sites_form_control(p, n);
            break;
        case GENERATED_NODE_TYPE_PRESSABLE:
            if (sites_button_box(p, n))
                special = (struct layout_kind_option){true, LAYOUT_KIND_BUTTON_BOX};
            break;
        case GENERATED_NODE_TYPE_VIEW:
            special = sites_view_kind(p, n);
            break;
        case GENERATED_NODE_TYPE_TEXT_INPUT:
            special = sites_form_control(p, n);
            break;
        default:
            break;
        }
    }
    if (special.some)
        return special;
    struct support_lower_option rule = support_node(n->node_type);
    if (!rule.some && ty.some) {
        if (ty.value == GENERATED_NODE_TYPE_IMAGE && slice_is(p->surface, "terminal"))
            rule = (struct support_lower_option){true,
                                                 {.kind = SUPPORT_LOWER_NODE, .node = LAYOUT_KIND_CONTAINER}};
        else if (ty.value == GENERATED_NODE_TYPE_IMAGE && (IMAGE_NODES || (rows & IMAGES) != 0))
            rule =
                (struct support_lower_option){true, {.kind = SUPPORT_LOWER_NODE, .node = LAYOUT_KIND_IMAGE}};
        else if (ty.value == GENERATED_NODE_TYPE_LIST && lists)
            rule = lists_lookup(TEXT("node.List"));
    }
    if (rule.some && rule.value.kind == SUPPORT_LOWER_NODE)
        return (struct layout_kind_option){true, rule.value.node};
    if ((rows & LINKS_CONTROLS) != 0)
        return (struct layout_kind_option){true, LAYOUT_KIND_CONTAINER};
    return (struct layout_kind_option){};
}
