// engine/core-plan/src/state/root_font.rs
#include "../core-plan.h"

// root_font.rs:5-13
const struct named_named *root_font_readers(struct core_plan_links links, struct slice_size_map used) {
    if (!links.styles)
        return nullptr;
    if (links.styles->named)
        return links.styles->named;
    return core_plan_sets_root_font(used) ? BODY_READERS : nullptr;
}

// root_font.rs:23-31
struct root_font_size_option root_font_size_parse(const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_NUMBER) {
        struct body_font_option font = body_font_from_points((float)value->number);
        if (!font.some)
            return (struct root_font_size_option){};
        struct root_font_size size = {.kind = ROOT_FONT_SIZE_FIXED, .fixed = font.value};
        return (struct root_font_size_option){true, size};
    }
    if (value->kind != PLAN_VALUE_STR)
        return (struct root_font_size_option){};
    if (slice_is(value->str, "medium")) {
        struct root_font_size size = {.kind = ROOT_FONT_SIZE_HOST};
        return (struct root_font_size_option){true, size};
    }
    struct f64_option share = num_css_percent(value->str);
    if (!share.some)
        return (struct root_font_size_option){};
    struct root_font_size size = {.kind = ROOT_FONT_SIZE_SHARE, .share = share.value};
    return (struct root_font_size_option){true, size};
}

// root_font.rs:33-40
bool root_font_size_resolve(struct root_font_size self, struct body_font host, struct body_font *out,
                            struct core_fault *error) {
    if (self.kind == ROOT_FONT_SIZE_HOST) {
        *out = host;
        return true;
    }
    if (self.kind == ROOT_FONT_SIZE_FIXED) {
        *out = self.fixed;
        return true;
    }
    struct body_font_option font = {};
    if (!body_font_at((float)((double)body_font_points(host) * self.share), &font, error))
        return false;
    if (!font.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    *out = font.value;
    return true;
}

// root_font.rs:51-69
struct root_font root_font_new(const struct plan *plan, struct u32_list order, struct body_font host,
                               bool forward) {
    struct root_font font = {.host = host, .size = {.kind = ROOT_FONT_SIZE_HOST}, .forward = forward};
    for (uint32_t index = 0; index < order.count; index++) {
        if (!plan_node(plan, order.at[index]).parent.some)
            PUSH(&font.roots, slot_id_initial(index));
    }
    return font;
}

// A root font command that a turn has resolved: the size it sets and the body font it makes.
struct root_font_resolved {
    bool found;
    struct root_font_size size;
    struct body_font body;
};

// root_font.rs:78-99: the test of `commands.retain`, which also records the command and the refusal.
static bool root_font_keep(const struct root_font *self, struct slice_plan_value_list_pair *command,
                           struct root_font_resolved *next, struct slice_list *journal) {
    if (!slice_equal(command->first, ROOT_FONT_COMMAND))
        return true;
    struct root_font_size_option size = {};
    if (command->second.count == 1)
        size = root_font_size_parse(&command->second.at[0]);
    struct body_font body = {};
    struct core_fault fault = {};
    if (size.some && root_font_size_resolve(size.value, self->host, &body, &fault)) {
        *next = (struct root_font_resolved){true, size.value, body};
        return self->forward;
    }
    struct builder shown = {};
    if (command->second.count == 1)
        value_untyped_json(&command->second.at[0], &shown);
    PUSH(journal, format("{}({}) refused. Use a positive size or percentage, or medium.", command->first,
                         built(&shown)));
    return false;
}

// root_font.rs:71-104
bool root_font_stage(const struct root_font *self, struct core_turn *turn,
                     struct slice_plan_value_list_pair_list *commands, struct slice_list *journal,
                     struct root_font_size_option *out, struct core_fault *error) {
    struct root_font_resolved next = {};
    RETAIN(command, commands, root_font_keep(self, command, &next, journal));
    if (next.found && !core_turn_set_body_font(turn, self->roots, next.body, error))
        return false;
    *out = next.found ? (struct root_font_size_option){true, next.size} : (struct root_font_size_option){};
    return true;
}

// root_font.rs:122-133
struct state_state_mut_root_font_mut_pair_option mounted_state_parts_mut(struct mounted_state *self) {
    if (self->value.kind != ANY_STATE_STATE_ROOT_FONT_OPTION_PAIR)
        return (struct state_state_mut_root_font_mut_pair_option){};
    struct state_state_root_font_option_pair *with = self->value.at;
    struct root_font *font = with->second.some ? &with->second.value : nullptr;
    return (struct state_state_mut_root_font_mut_pair_option){true, {&with->first, font}};
}

// root_font.rs:135-145
bool mounted_state_effective(struct mounted_state *self, struct body_font host, struct body_font *out,
                             struct action_fault_u32_event_error_trap *error) {
    struct state_state_mut_root_font_mut_pair_option parts = mounted_state_parts_mut(self);
    if (!parts.some || !parts.value.second) {
        *out = host;
        return true;
    }
    struct core_fault fault = {};
    if (!root_font_size_resolve(parts.value.second->size, host, out, &fault)) {
        struct core_verdict verdict = {.kind = CORE_VERDICT_REFUSED,
                                       .refused = {.kind = REFUSAL_CAUSE_FAULT, .fault = fault}};
        *error = (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                                            .core = verdict};
        return false;
    }
    return true;
}

// root_font.rs:147-160
bool mounted_state_resized(struct mounted_state *self, struct body_font host,
                           struct unit_action_fault_u32_event_error_trap_result result,
                           struct action_fault_u32_event_error_trap *error) {
    if (!result.ok) {
        *error = result.error;
        return false;
    }
    struct state_state_mut_root_font_mut_pair_option parts = mounted_state_parts_mut(self);
    if (parts.some && parts.value.second)
        parts.value.second->host = host;
    return true;
}
