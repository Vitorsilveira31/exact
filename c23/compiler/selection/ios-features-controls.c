// apple/kinds.rs, apple/tool/src/selection/fields.rs and build/field_hooks.rs
#include "ios-features.h"

struct scene_kind_option ios_native_kind(const struct plan *p, const struct nodes_row *node) {
    struct generated_node_type_option kind = generated_node_type_from_wire(node->node_type);
    if (!kind.some)
        return (struct scene_kind_option){};
    struct slice_option type = ios_literal(p, node, GENERATED_PROP_ID_TYPE);
    struct slice_option role = ios_literal(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    bool has_value = ios_has_prop(p, node, GENERATED_PROP_ID_VALUE) || ios_has_prop(p, node, GENERATED_PROP_ID_START);
    return scene_kind_of_schema(kind.value, control_kind_from_parts(kind.value, type, role, has_value));
}

static bool inset(const struct plan *p, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(p, node)) {
        struct generated_style_id_option style = bindings_row_style_id(*b);
        if (!style.some)
            continue;
        struct slice name = generated_style_id_name(style.value);
        if (slice_starts(name, TEXT("border_width_")) || slice_starts(name, TEXT("padding_")))
            return true;
    }
    return false;
}

static void search_type(void *context, struct slice type) {
    if (slice_equal_ignore_case(type, TEXT("search")))
        *(bool *)context = true;
}

static bool boolean_is(const struct plan *p, struct bindings_row_option b, bool expected) {
    if (!b.some)
        return false;
    struct plan_value_option literal = computed_literal_value(p, b.value);
    if (!literal.some)
        return false;
    struct bool_option value = plan_value_as_bool(&literal.value);
    return value.some && value.value == expected;
}

static bool editable_markdown(const struct plan *p, const struct nodes_row *node) {
    struct bindings_row_option markup = ios_last_prop(p, node, GENERATED_PROP_ID_MARKUP);
    if (!markup.some)
        return false;
    struct slice_option word = native_tables_literal_string(p, markup.value.expr);
    if ((word.some && slice_is(word.value, "none"))
        || boolean_is(p, ios_last_prop(p, node, GENERATED_PROP_ID_DISABLED), true)
        || boolean_is(p, ios_last_prop(p, node, GENERATED_PROP_ID_INERT), true))
        return false;
    struct bindings_row_option editable = ios_last_prop(p, node, GENERATED_PROP_ID_EDITABLE);
    if (editable.some) {
        const uint8_t readonly[] = {OPCODE_BOOL, 1, OPCODE_NOT, OPCODE_RETURN};
        struct u8_list code = plan_code_at(p, editable.value.expr);
        return !boolean_is(p, editable, false) && (code.count != sizeof readonly || memcmp(code.at, readonly, sizeof readonly));
    }
    struct bindings_row_option value = ios_last_prop(p, node, GENERATED_PROP_ID_VALUE);
    return sites_handles(p, node, EVENT_KIND_INPUT) || sites_handles(p, node, EVENT_KIND_CHANGE)
        || sites_handles(p, node, EVENT_KIND_COMPOSITIONEND) || !value.some
        || unsettled_is_literal(p, plan_code_at(p, value.value.expr));
}

static void field(struct ios_links *h, struct ios_scan *scan, const struct nodes_row *node) {
    const struct plan *p = h->plan;
    bool area = false, line = true;
    h->field = true;
    h->padded_fields |= inset(p, node);
    h->field_policy |= node->handlers.len != 1 || !sites_handles(p, node, EVENT_KIND_INPUT)
        || !ios_has_prop(p, node, GENERATED_PROP_ID_VALUE) || ios_has_prop(p, node, GENERATED_PROP_ID_EDITABLE);
    EACH (binding, sites_node_bindings(p, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE)) {
            struct slice_option type = native_tables_literal_string(p, binding->expr);
            h->field_policy |= !type.some || slice_equal_ignore_case(type.value, TEXT("password"));
            if (!code_closed_words(p, *binding, search_type, &h->search_field))
                h->search_field = true;
        } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_SEMANTIC_TAG)) {
            struct slice_option tag = native_tables_literal_string(p, binding->expr);
            area |= !tag.some || slice_equal_ignore_case(tag.value, TEXT("textarea"));
            line &= !tag.some || !slice_is(tag.value, "textarea");
        }
    }
    bool spacing = ios_node_style(p, node, GENERATED_STYLE_ID_LETTER_SPACING);
    h->spaced_fields |= line && spacing;
    h->textarea |= area;
    h->growing_textarea |= area && (spacing || h->font_lines);
    h->field_submit |= sites_handles(p, node, EVENT_KIND_SUBMIT);
    h->field_selection |= sites_handles(p, node, EVENT_KIND_SELECTIONCHANGE);
    h->field_change |= sites_handles(p, node, EVENT_KIND_CHANGE);
    h->field_input |= sites_handles(p, node, EVENT_KIND_INPUT);
    h->composition |= sites_handles(p, node, EVENT_KIND_COMPOSITIONSTART)
        || sites_handles(p, node, EVENT_KIND_COMPOSITIONEND);
    h->paste |= sites_handles(p, node, EVENT_KIND_PASTE);
    scan->field_markup |= editable_markdown(p, node);
    EACH (id, handlers_range_iter(node->handlers)) {
        const struct handlers_row *handler = plan_handler(p, *id);
        if (handler->event == EVENT_KIND_INPUT)
            scan->marked_input |= plan_action(p, handler->action)->params.len > handler->args.len + 1;
    }
}

static bool panel(const struct plan *p, const struct nodes_row *node) {
    if (!ios_has_prop(p, node, GENERATED_PROP_ID_POPOVER))
        return false;
    EACH (b, sites_node_bindings(p, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            continue;
        struct slice_option role = native_tables_literal_string(p, b->expr);
        if (role.some && !slice_in(role.value, "dialog", "group", "generic", "alert", "status"))
            return false;
    }
    return true;
}

static bool hints(const struct plan *p, const struct nodes_row *node, struct scene_kind_option kind) {
    if (!ios_has_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_HINT))
        return false;
    if (kind.some) {
        switch (kind.value) {
        case SCENE_KIND_BUTTON:
        case SCENE_KIND_PRESSABLE:
        case SCENE_KIND_FIELD:
        case SCENE_KIND_SWITCH:
        case SCENE_KIND_IMAGE:
            return true;
        case SCENE_KIND_NATIVE_VIEW:
            return false;
        default:
            break;
        }
    }
    struct slice_option role = ios_literal(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    return ios_has_prop(p, node, GENERATED_PROP_ID_HREF)
        || (ios_has_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            && (!role.some || slice_in(role.value, "link", "image", "img")));
}

static void controls(struct ios_links *h, struct ios_scan *scan) {
    const struct plan *p = h->plan;
    bool group = false, item = false;
    EACH (node, p->nodes) {
        struct scene_kind_option kind = ios_native_kind(p, node);
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT && !(kind.some && kind.value == SCENE_KIND_COLOR))
            field(h, scan, node);
        if (node->node_type == GENERATED_NODE_TYPE_TEXT)
            scan->text_insets |= inset(p, node);
        if (kind.some) {
            h->button |= kind.value == SCENE_KIND_BUTTON;
            h->document_head |= kind.value == SCENE_KIND_HEAD;
            h->scroll |= kind.value == SCENE_KIND_SCROLL;
            if (!h->canvas) {
                h->color_well |= kind.value == SCENE_KIND_COLOR;
                h->slider |= kind.value == SCENE_KIND_RANGE;
                h->file_picker |= kind.value == SCENE_KIND_FILE;
                h->file_cancel |= kind.value == SCENE_KIND_FILE && sites_handles(p, node, EVENT_KIND_CANCEL);
                h->date_picker.day |= kind.value == SCENE_KIND_DATE;
                h->date_picker.time |= kind.value == SCENE_KIND_TIME;
                h->date_picker.date_time |= kind.value == SCENE_KIND_DATE_TIME_LOCAL;
            }
        }
        if (panel(p, node)) {
            h->popover_anchor |= ios_has_prop(p, node, GENERATED_PROP_ID_POSITION_ANCHOR);
            h->popover_side |= h->popover_anchor || ios_node_style(p, node, GENERATED_STYLE_ID_POSITION_AREA);
        }
        h->button_hints |= hints(p, node, kind);
        struct slice_option tag = ios_literal(p, node, GENERATED_PROP_ID_SEMANTIC_TAG);
        h->control_label |= tag.some && slice_is(tag.value, "label");
        if (ios_has_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)) {
            struct slice_option role = ios_literal(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
            group |= !role.some || slice_is(role.value, "radiogroup");
            item |= kind.some && kind.value == SCENE_KIND_BUTTON && (!role.some || slice_is(role.value, "radio"));
        }
    }
    h->radio_segments = group && item && ios_prop(p, GENERATED_PROP_ID_ACCESSIBILITY_CHECKED);
}

void ios_feature_controls(struct ios_links *h, struct ios_scan *scan) {
    const struct plan *p = h->plan;
    controls(h, scan);
    h->select_control = !h->canvas && select_select(p);
    h->live_options = select_live_options(p);
    h->option_lines = select_option_lines(p);
    h->option_groups = select_option_groups(p);
    h->stepper = !h->canvas && sites_needs_stepper(p);
    h->slider_text = sites_needs_slider_text(p) || sites_own_spinbutton(p);
    h->slider_neutral = h->slider && core_plan_slider_neutral(p);
    h->switch_control = !h->canvas && sites_needs_switch(p);
    h->field_length = h->field && native_tables_node_has(p, GENERATED_NODE_TYPE_TEXT_INPUT, GENERATED_PROP_ID_MAXLENGTH);
    h->field_policy |= h->field_length || (h->field && (ios_listens(p, EVENT_KIND_FOCUSIN) || ios_listens(p, EVENT_KIND_FOCUSOUT)));
    h->field_input |= h->field_length || h->field_change || h->composition;
    h->field_decorations = select_field_decorations(p);
    h->field_atoms = core_plan_field_atoms(p);
    h->field_presses = h->field_atoms && h->atom_press;
    h->paste_html = h->paste && queries_paste_html_required(p);
    h->smart_typing = h->field && (ios_prop(p, GENERATED_PROP_ID_SMART_QUOTES) || ios_prop(p, GENERATED_PROP_ID_SMART_DASHES));
    h->writing_suggestions = h->field && ios_prop(p, GENERATED_PROP_ID_WRITING_SUGGESTIONS);
    h->markdown = h->textarea && (h->field_atoms || scan->field_markup);
    h->access_options = core_plan_input_labels(p) || core_plan_activation_point(p) || core_plan_button_value(p);
    h->button_hints |= h->access_options;
    EACH (binding, p->bindings) {
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_FIELD_SIZING) && h->textarea) {
            struct slice_option value = native_tables_literal_string(p, binding->expr);
            h->growing_textarea |= value.some && slice_is(value.value, "content");
        }
    }
}
