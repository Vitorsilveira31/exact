// apple/tool/src/build/captured_inputs.rs and selection/fields.rs
#include "ios-features.h"

static bool shown_event(enum event_kind event) {
    switch (event) {
    case EVENT_KIND_PRESS:
    case EVENT_KIND_INPUT:
    case EVENT_KIND_CHANGE:
    case EVENT_KIND_KEY:
    case EVENT_KIND_KEYUP:
    case EVENT_KIND_KEYCAPTURE:
    case EVENT_KIND_HOVER:
    case EVENT_KIND_SUBMIT:
    case EVENT_KIND_ACCESSIBILITYFOCUSCHANGE:
    case EVENT_KIND_INTERSECT:
    case EVENT_KIND_RESIZE:
    case EVENT_KIND_SCROLLDRAGSTART:
    case EVENT_KIND_LOAD:
    case EVENT_KIND_ERROR:
    case EVENT_KIND_MESSAGE:
    case EVENT_KIND_ATOMPRESS:
        return true;
    default:
        return false;
    }
}

struct field_words {
    bool next, number;
};

static void check_word(void *context, struct slice word) {
    struct field_words *words = context;
    words->next |= slice_is_ignore_case(word, "next");
    words->number |= slice_is_ignore_case(word, "number") || slice_is_ignore_case(word, "numeric")
        || slice_is_ignore_case(word, "decimal");
}

static bool next_on_pad(const struct plan *p, const struct nodes_row *node) {
    if (!sites_handles(p, node, EVENT_KIND_SUBMIT))
        return false;
    struct bindings_row_option hint = ios_last_prop(p, node, GENERATED_PROP_ID_ENTER_KEY_HINT);
    struct bindings_row_option mode = ios_last_prop(p, node, GENERATED_PROP_ID_INPUT_MODE);
    if (!mode.some)
        mode = ios_last_prop(p, node, GENERATED_PROP_ID_TYPE);
    if (!hint.some || !mode.some)
        return false;
    struct field_words hints = {}, modes = {};
    if (code_closed_words(p, hint.value, check_word, &hints) && !hints.next)
        return false;
    if (code_closed_words(p, mode.value, check_word, &modes) && !modes.number)
        return false;
    struct slice_option autocomplete = ios_literal(p, node, GENERATED_PROP_ID_AUTOCOMPLETE);
    if (autocomplete.some) {
        EACH (token, slice_split_ascii_whitespace(autocomplete.value))
            if (slice_is_ignore_case(*token, "one-time-code"))
                return false;
    }
    return true;
}

static void field_inputs(struct ios_links *h, const struct nodes_row *node) {
    const struct plan *p = h->plan;
    h->field_completion |= sites_handles(p, node, EVENT_KIND_INPUT) && sites_handles(p, node, EVENT_KIND_CHANGE);
    h->next_on_pad |= next_on_pad(p, node);
    EACH (binding, sites_node_bindings(p, node)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE))
            continue;
        struct slice_option type = native_tables_literal_string(p, binding->expr);
        h->secure_field |= !type.some || slice_is_ignore_case(type.value, "password");
    }
}

static bool role(const struct plan *p, struct plan_code expr, const char *wanted) {
    EACH (step, bytecode_instructions_of(plan_code_at(p, expr))) {
        if (!step->ok)
            return true;
        struct bytecode_instruction op = step->value;
        switch (op.op) {
        case OPCODE_STR: {
            struct slice value = plan_str(p, (struct str_id){op.args.at[0]});
            EACH (word, slice_split_ascii_whitespace(value))
                if (slice_is_ignore_case(*word, wanted))
                    return true;
            break;
        }
        case OPCODE_NUMBER:
        case OPCODE_BOOL:
        case OPCODE_RETURN:
            break;
        default:
            return true;
        }
    }
    return false;
}

static bool sheet(const struct plan *p, const struct nodes_row *node) {
    bool dialog = false;
    EACH (binding, sites_node_bindings(p, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_SEMANTIC_TAG))
            dialog |= role(p, binding->expr, "dialog");
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)) {
            struct slice_option name = native_tables_literal_string(p, binding->expr);
            if (name.some && slice_is(name.value, "alertdialog"))
                return false;
        }
    }
    return dialog;
}

void ios_feature_inputs(struct ios_links *h) {
    const struct plan *p = h->plan;
    bool list = false, has_sheet = false;
    bool shown = h->alerts || h->hrefs || h->native_views || h->reader || h->context_events
        || h->gesture_commits || h->refresh || h->playback.audio_reports || h->playback.video_reports
        || h->date_picker.day || h->date_picker.date_time || select_share(p);
    h->dialog_commands = queries_dialog_commands_required(p);
    h->back_guards = queries_back_guards_required(p);
    h->native_input = h->native_hints;
    EACH (handler, p->handlers) {
        shown |= shown_event(handler->event);
        h->native_input |= handler->event == EVENT_KIND_INTERSECT || handler->event == EVENT_KIND_RESIZE;
    }
    EACH (node, p->nodes) {
        list |= node->node_type == GENERATED_NODE_TYPE_LIST;
        has_sheet |= h->alerts && sheet(p, node);
        struct scene_kind_option kind = ios_native_kind(p, node);
        if (kind.some) {
            shown |= kind.value == SCENE_KIND_COLOR || kind.value == SCENE_KIND_FIELD
                || kind.value == SCENE_KIND_RANGE || kind.value == SCENE_KIND_STEPPER
                || kind.value == SCENE_KIND_SWITCH;
        }
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT && !(kind.some && kind.value == SCENE_KIND_COLOR))
            field_inputs(h, node);
        if (sites_handles(p, node, EVENT_KIND_KEY)) {
            EACH (b, sites_node_bindings(p, node))
                if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
                    h->separator_keys |= role(p, b->expr, "separator") || role(p, b->expr, "spinbutton");
        }
    }
    h->keys = h->field_keys || h->separator_keys;
    h->sheet_return = has_sheet && list;
    h->dialog_owner = has_sheet || (h->alerts && (h->popover_anchor || h->popover_side));
    h->field_commands = (h->field && select_field_commands(p)) || h->owner.element_scroll
        || h->key_surface || select_share(p) || select_set_scheme(p);
    h->wall_clock = time_reads_wall_clock(p);
    h->image_sizes = h->images && !h->image_companion;
    h->captured_shown = shown || h->dialog_commands || h->back_guards;
    h->captured_clock = h->clock;
    h->captured = !h->canvas && (h->captured_shown || h->captured_clock || h->scroll || h->reports || h->image_companion);
    h->placement = h->captured && select_list_placement(p);
}
