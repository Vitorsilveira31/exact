// engine/core-engine/src/data.rs
#include "dialogs.h"

static bool core_engine_core_engine_keep_window(struct core_engine_core_engine *self, bool focused,
                                                bool hidden, bool kept, uint16_t restores, bool *out,
                                                struct action_fault_u32_event_error_trap *error);

// data.rs:59-65
struct u32_option core_engine_core_engine_request_limit(struct core_engine_core_engine *self,
                                                        const struct data_capability *cap) {
    if (!plan_has_timeouts(self->plan))
        return (struct u32_option){};
    struct http_owner_option owner = core_engine_core_engine_http_owner(self, cap);
    if (!owner.some)
        return (struct u32_option){};
    struct slice name = owner.value.kind == HTTP_OWNER_MUTATION ? owner.value.mutation : owner.value.resource;
    return plan_timeout_named(self->plan, name);
}

// data.rs:128-145
struct http_owner_option core_engine_core_engine_http_owner(struct core_engine_core_engine *self,
                                                            const struct data_capability *cap) {
    enum verdict error = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_check_reply_admitted(self, cap, &error))
        return (struct http_owner_option){};
    if (!self->session.some)
        return (struct http_owner_option){};
    struct state_session *session = &self->session.value;
    if (!state_session_is_http(session, cap->record))
        return (struct http_owner_option){};
    struct core_data_target_option target = state_session_work_target(session, cap->record);
    if (!target.some)
        return (struct http_owner_option){};
    bool mutation = target.value.kind == CORE_DATA_TARGET_MUTATION;
    struct slice_size_option_pair source = state_session_work_source(session, target.value);
    struct http_owner owner = {};
    if (mutation) {
        owner.kind = HTTP_OWNER_MUTATION;
        owner.mutation = source.first;
    } else {
        owner.kind = HTTP_OWNER_RESOURCE;
        owner.resource = source.first;
    }
    return (struct http_owner_option){true, owner};
}

// data.rs:323-326
enum verdict core_engine_core_engine_set_window_focus(struct core_engine_core_engine *self, bool focused) {
    struct page_page page = core_engine_core_engine_window_page(self);
    bool changed = false;
    struct action_fault_u32_event_error_trap error = {};
    if (!core_engine_core_engine_set_window_visibility(self, focused, page.hidden, &changed, &error))
        return VERDICT_COMMIT_REFUSED;
    return VERDICT_ACCEPTED;
}

// data.rs:329-338
enum verdict core_engine_core_engine_set_window_page(struct core_engine_core_engine *self, bool focused,
                                                     bool hidden, bool kept, uint16_t restores) {
    bool changed = false;
    struct action_fault_u32_event_error_trap error = {};
    if (!core_engine_core_engine_keep_window(self, focused, hidden, kept, restores, &changed, &error))
        return VERDICT_COMMIT_REFUSED;
    return VERDICT_ACCEPTED;
}

// As `Self::set_window_page`, and whether a subscription changed.
// data.rs:341-356
static bool core_engine_core_engine_keep_window(struct core_engine_core_engine *self, bool focused,
                                                bool hidden, bool kept, uint16_t restores, bool *out,
                                                struct action_fault_u32_event_error_trap *error) {
    hidden = hidden || kept;
    struct page_page page = core_engine_core_engine_window_page(self);
    page.has_focus = focused && !hidden;
    page.hidden = hidden;
    page.persisted = kept;
    page.restores = restores;
    return core_engine_core_engine_publish_window_page(self, page, out, error);
}

// Whether an action has called `preventDefault()` since the last call.
// data.rs:477-480
bool core_engine_core_engine_take_prevented(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return false;
    return state_session_drain_named_commands(&self->session.value, TEXT("preventDefault")).count != 0;
}

// Appends one field of `surface_args`: its length as a little-endian `u32`, then its bytes.
static void core_engine_core_engine_push_surface_field(struct u8_list *out, struct slice field) {
    for (uint32_t i = 0; i < 4; i++)
        PUSH(out, (uint8_t)((uint32_t)field.length >> (8 * i)));
    for (size_t i = 0; i < field.length; i++)
        PUSH(out, (uint8_t)field.at[i]);
}

// data.rs:508-538
struct u8_list_option core_engine_core_engine_surface_args(struct core_engine_core_engine *self,
                                                           uint32_t node, uint32_t generation) {
    if (!self->session.some)
        return (struct u8_list_option){};
    struct slot_id_option slot =
        state_session_shown_target(&self->session.value, &self->view.numbers, node, generation);
    if (!slot.some)
        return (struct u8_list_option){};
    struct slice_set surfaces = {};
    for (uint32_t i = 0; i < self->plan->surfaces.count; i++)
        slice_set_add(&surfaces, plan_str(self->plan, self->plan->surfaces.at[i].name));
    struct slot_id_list roots = {};
    PUSH(&roots, slot.value);
    struct slot_id_slice_slice_list_plan_value_list_tuple_list shown =
        state_session_evaluate_canvas_surfaces(&self->session.value, roots, surfaces);
    const struct slot_id_slice_slice_list_plan_value_list_tuple *found = nullptr;
    EACH (item, shown) {
        if (slot_id_bits(item->first) == slot_id_bits(slot.value)) {
            found = item;
            break;
        }
    }
    if (found == nullptr)
        return (struct u8_list_option){};
    struct slice_list names = found->third;
    struct plan_value_list values = found->fourth;
    struct u8_list out = {};
    uint32_t count = names.count < values.count ? names.count : values.count;
    for (uint32_t i = 0; i < count; i++) {
        struct slice name = names.at[i];
        const struct plan_value *value = &values.at[i];
        uint8_t number[8] = {};
        struct slice kind = TEXT("unit");
        struct slice bytes = {};
        if (value->kind == PLAN_VALUE_NUMBER) {
            kind = TEXT("number");
            uint64_t bits = double_bits(value->number);
            for (uint32_t b = 0; b < 8; b++)
                number[b] = (uint8_t)(bits >> (8 * b));
            bytes = (struct slice){(const char *)number, sizeof number};
        } else if (value->kind == PLAN_VALUE_BOOL) {
            kind = TEXT("boolean");
        } else if (value->kind == PLAN_VALUE_OPTION) {
            kind = TEXT("value that may be absent");
        } else if (value->kind == PLAN_VALUE_LIST) {
            kind = TEXT("list");
        } else if (value->kind == PLAN_VALUE_RECORD) {
            kind = TEXT("record");
        } else {
            struct slice_option text = plan_value_as_str(value);
            if (text.some) {
                kind = TEXT("string");
                bytes = text.value;
            }
        }
        core_engine_core_engine_push_surface_field(&out, name);
        core_engine_core_engine_push_surface_field(&out, kind);
        core_engine_core_engine_push_surface_field(&out, bytes);
    }
    return (struct u8_list_option){true, out};
}

// data.rs:552-566
struct u32_option core_engine_core_engine_surface_pans(struct core_engine_core_engine *self, uint32_t node,
                                                       uint32_t generation) {
    if (!self->session.some)
        return (struct u32_option){};
    struct slot_id_option slot =
        state_session_shown_target(&self->session.value, &self->view.numbers, node, generation);
    if (!slot.some)
        return (struct u32_option){};
    struct u32_option site = state_session_node_site(&self->session.value, slot.value);
    if (!site.some)
        return (struct u32_option){};
    struct bindings_range bindings = plan_node(self->plan, site.value).bindings;
    EACH (id, bindings_range_iter(bindings)) {
        struct bindings_row action = plan_binding(self->plan, *id);
        if (action.kind != BINDING_KIND_STYLE || action.id != GENERATED_STYLE_ID_TOUCH_ACTION)
            continue;
        struct plan_value_option value = computed_literal_value(self->plan, action);
        if (!value.some)
            return (struct u32_option){};
        struct slice_option text = plan_value_as_str(&value.value);
        if (!text.some)
            return (struct u32_option){};
        if (slice_equal(text.value, TEXT("auto")))
            return (struct u32_option){true, 3};
        if (slice_equal(text.value, TEXT("pan-x")))
            return (struct u32_option){true, 1};
        if (slice_equal(text.value, TEXT("pan-y")))
            return (struct u32_option){true, 2};
        return (struct u32_option){};
    }
    return (struct u32_option){};
}

// data.rs:569-575
struct surface_message_option core_engine_core_engine_pop_surface_message(
    struct core_engine_core_engine *self) {
    if (self->window.surface_messages.count == 0)
        return (struct surface_message_option){};
    struct surface_message first = self->window.surface_messages.at[0];
    REMOVE(&self->window.surface_messages, 0, 1);
    return (struct surface_message_option){true, first};
}

// The new value of `surfaces[name]` for a `set_surface_record` update, or its removal.
struct surface_record_update {
    struct slice name;
    struct slice_option json;
};

static void core_engine_core_engine_write_surface_record(void *context, struct host_facts *facts) {
    const struct surface_record_update *update = context;
    if (update->json.some)
        *slice_slice_map_entry(&facts->surfaces, update->name, nullptr) = update->json.value;
    else
        slice_slice_map_remove(&facts->surfaces, update->name, nullptr);
}

// data.rs:1405-1431
enum verdict core_engine_core_engine_set_surface_record(struct core_engine_core_engine *self,
                                                        struct slice name, struct slice_option json) {
    if (json.some && json.value.length > MAX_SURFACE_BYTES)
        return VERDICT_APP_REFUSED;
    if (!host_facts_plan_reads_surface(self->plan, name))
        return VERDICT_ACCEPTED;
    if (json.some && !host_facts_validate_surface_record(self->plan, name, json.value))
        return VERDICT_APP_REFUSED;
    struct surface_record_update update = {name, json};
    return core_engine_core_engine_update_host_facts(self, core_engine_core_engine_write_surface_record,
                                                     &update);
}

static void core_engine_core_engine_write_delivery(void *context, struct host_facts *facts) {
    facts->delivery = *(const struct delivery_facts *)context;
}

// data.rs:1449-1454
enum verdict core_engine_core_engine_set_delivery(struct core_engine_core_engine *self,
                                                  struct delivery_facts delivery) {
    return core_engine_core_engine_update_host_facts(self, core_engine_core_engine_write_delivery, &delivery);
}
