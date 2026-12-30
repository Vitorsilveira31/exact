// engine/core-engine/src/carried.rs
#include "core-engine.h"

// carried.rs:17-25
struct properties_properties_option core_engine_core_engine_properties(struct core_engine_core_engine *self,
                                                                       uint32_t node) {
    if (!self->session.some)
        return (struct properties_properties_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_option id = node_numbers_id(&self->view.numbers, node);
    if (!id.some)
        id = reader_projection_resolve(&reader, node);
    if (!id.some)
        return (struct properties_properties_option){};
    struct text_node_option row = reader_projection_get(&reader, id.value);
    if (!row.some)
        return (struct properties_properties_option){};
    return (struct properties_properties_option){true, row.value.properties};
}

// carried.rs:35-37
struct slice_option core_engine_core_engine_shared_element(struct core_engine_core_engine *self,
                                                           uint32_t node) {
    struct properties_properties_option props = core_engine_core_engine_properties(self, node);
    if (!props.some)
        return (struct slice_option){};
    return carried_owned_text(&props.value, GENERATED_PROP_ID_SHARED_ELEMENT);
}

// The number of an `aria-` property, truncated and saturated as Rust's `as i32` does.
static struct i32_option widget_facts_total(struct set *set, enum generated_prop_id key) {
    struct f64_option number = carried_number(set, key);
    if (!number.some)
        return (struct i32_option){};
    double n = number.value;
    int32_t total = n >= 2147483647.0 ? INT32_MAX : n <= -2147483648.0 ? INT32_MIN : (int32_t)n;
    return (struct i32_option){true, total};
}

// The number of an `aria-` property, or zero when it has none.
static int32_t widget_facts_place(struct set *set, enum generated_prop_id key) {
    struct i32_option total = widget_facts_total(set, key);
    return total.some ? total.value : 0;
}

// The `true` or `false` of an `aria-` property, as a boolean or as its text.
static struct bool_option widget_facts_flag(struct set *set, enum generated_prop_id key) {
    const struct columns_value *value = set->get(set->self, key);
    if (!value)
        return (struct bool_option){};
    if (value->kind == COLUMNS_VALUE_BOOL)
        return (struct bool_option){true, value->bool_};
    if (value->kind == COLUMNS_VALUE_STR && scene_delta_text_equal_slice(&value->str, TEXT("true")))
        return (struct bool_option){true, true};
    if (value->kind == COLUMNS_VALUE_STR && scene_delta_text_equal_slice(&value->str, TEXT("false")))
        return (struct bool_option){true, false};
    return (struct bool_option){};
}

// The role description, when it is valid text with something other than spaces.
static struct slice_option widget_facts_role_description(struct set *set) {
    const struct scene_delta_text *text =
        carried_column_text(set, GENERATED_PROP_ID_ACCESSIBILITY_ROLE_DESCRIPTION);
    struct slice role = {};
    struct core_fault ignored = {};
    if (!text || !scene_delta_text_try_string(text, &role, &ignored))
        return (struct slice_option){};
    if (slice_trim(role).length == 0)
        return (struct slice_option){};
    return (struct slice_option){true, role};
}

// carried.rs:101-127
struct widget_facts_option widget_facts_read(struct set *set) {
    struct widget_facts facts = {
        .position = widget_facts_place(set, GENERATED_PROP_ID_ACCESSIBILITY_POS_IN_SET),
        .size = widget_facts_total(set, GENERATED_PROP_ID_ACCESSIBILITY_SET_SIZE),
        .rows = widget_facts_total(set, GENERATED_PROP_ID_ACCESSIBILITY_ROW_COUNT),
        .columns = widget_facts_total(set, GENERATED_PROP_ID_ACCESSIBILITY_COL_COUNT),
        .row = widget_facts_place(set, GENERATED_PROP_ID_ACCESSIBILITY_ROW_INDEX),
        .column = widget_facts_place(set, GENERATED_PROP_ID_ACCESSIBILITY_COL_INDEX),
        .multiselectable = widget_facts_flag(set, GENERATED_PROP_ID_ACCESSIBILITY_MULTI_SELECTABLE),
        .read_only = widget_facts_flag(set, GENERATED_PROP_ID_ACCESSIBILITY_READ_ONLY),
        .role_description = widget_facts_role_description(set),
    };
    if (widget_facts_equal(&facts, &(struct widget_facts){}))
        return (struct widget_facts_option){};
    return (struct widget_facts_option){true, facts};
}

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// carried.rs:893-905
bool carried_uses_pointer(struct slice_size_map uses) {
    static const struct slice KEYS[] = {
        TEXT("style.cursor"),
        TEXT("handlers.event.pointerdown"),
        TEXT("handlers.event.pointermove"),
        TEXT("handlers.event.pointerup"),
        TEXT("handlers.event.dblclick"),
        TEXT("handlers.event.wheel"),
        TEXT("handlers.event.historyswipe"),
    };
    for (size_t i = 0; i < sizeof KEYS / sizeof *KEYS; i++) {
        if (slice_size_map_has(uses, KEYS[i]))
            return true;
    }
    return false;
}

// The side table that holds keyboard hints.
static const struct side *carried_keyboard_hints_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_KEYBOARD_HINTS)
            return side;
    }
    UNREACHABLE("no side table holds keyboard hints");
}

// carried.rs:908-951
bool carried_keyboard_hints(struct set *carried, uint32_t node, uint32_t role, struct scene_sides *sides,
                            struct core_fault *error) {
    const struct columns_value *tab = carried->get(carried->self, GENERATED_PROP_ID_TAB_INDEX);
    bool has_rank = tab && tab->kind == COLUMNS_VALUE_INT;
    int64_t rank = has_rank ? tab->int_ : 0;
    const struct columns_value *retain_value = carried->get(carried->self, GENERATED_PROP_ID_RETAIN_FOCUS);
    bool retain = retain_value && retain_value->kind == COLUMNS_VALUE_BOOL && retain_value->bool_;
    const struct columns_value *return_presses =
        carried->get(carried->self, GENERATED_PROP_ID_RETURN_PRESSES);
    uint32_t activation = 0;
    if (return_presses && return_presses->kind == COLUMNS_VALUE_STR) {
        if (scene_delta_text_equal_slice(&return_presses->str, TEXT("descendants")))
            activation = 2;
        else if (scene_delta_text_equal_slice(&return_presses->str, TEXT("none")))
            activation = 1;
    }
    bool search = bar_search_control(carried);
    uint32_t flags =
        (uint32_t)has_rank | ((uint32_t)search << 5) | ((uint32_t)retain << 1) | (activation << 2);
#if EXACT_MAC_KEY_GROUPS
    const struct columns_value *orientation =
        carried->get(carried->self, GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION);
    bool vertical = orientation && orientation->kind == COLUMNS_VALUE_STR
                    && slice_equal_ignore_case(orientation->str.value, TEXT("vertical"));
    bool toolbar = role == SCENE_ROLE_TOOLBAR;
    flags |= (uint32_t)(vertical && toolbar) << 6;
#else
    (void)role;
#endif
    struct keyboard_hints hints = keyboard_hints_new(node, flags, rank);
#if EXACT_MAC_TYPE_SELECT
    const struct scene_delta_text *reading = carried_column_text(carried, GENERATED_PROP_ID_TYPE_SELECT);
    if (reading && reading->value.length) {
        struct slice text = {};
        if (!scene_delta_text_try_string(reading, &text, error))
            return false;
        publication_insert(carried_keyboard_hints_side(), sides, &hints, text);
        return true;
    }
#endif
    if (flags != 0)
        publication_side(carried_keyboard_hints_side(), sides, &hints);
    return true;
}

// The side table that holds pointer targets.
static const struct side *carried_pointer_target_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_POINTER_TARGET)
            return side;
    }
    UNREACHABLE("no side table holds pointer targets");
}

// carried.rs:954-993
void carried_pointer_target(const struct plan *plan, struct sites_site site, uint32_t node,
                            enum cursor cursor, bool pressable, struct scene_sides *sides) {
    if (site.declaration == VIEW)
        return;
    struct nodes_row item = plan_node(plan, site.declaration);
    uint32_t flags[5] = {};
    struct u32_list handlers = handlers_range_iter(item.handlers);
    EACH (id, handlers) {
        const struct handlers_row *handler = plan_handler(plan, *id);
        switch (handler->event) {
        case EVENT_KIND_POINTERDOWN:
            flags[0] = 1;
            break;
        case EVENT_KIND_POINTERMOVE:
            flags[1] = 1;
            break;
        case EVENT_KIND_POINTERUP:
            flags[2] |= 1;
            break;
        // A pressed element hears its double-click after the press.
        case EVENT_KIND_DBLCLICK:
            if (!pressable)
                flags[2] |= 2;
            break;
        case EVENT_KIND_WHEEL: {
            struct bool_option veto = wheel_consumption(plan, handler->action);
            if (!veto.some)
                UNREACHABLE("conditional wheel veto refused at admission");
            flags[3] = 1 + (uint32_t)veto.value;
            break;
        }
        case EVENT_KIND_HISTORYSWIPE:
            flags[4] = 1;
            break;
        default:
            break;
        }
    }
    struct slice cursor_text = cursor == CURSOR_AUTO ? (struct slice){} : cursor_name(cursor);
    uint32_t down = flags[0], motion = flags[1], up = flags[2], wheel = flags[3], history = flags[4];
    if ((down | motion | up | wheel | history) != 0 || cursor_text.length != 0) {
        struct pointer_target row = pointer_target_new(node, down, motion, up, wheel, 0, 0);
        publication_insert(carried_pointer_target_side(), sides, &row, cursor_text);
    }
}
#endif
