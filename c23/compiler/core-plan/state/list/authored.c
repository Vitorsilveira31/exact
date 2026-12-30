// engine/core-plan/src/state/list/feedback.rs
#include "authored.h"

#if EXACT_ENGINE_DEVELOPMENT
static bool keyed(void *context, struct slice name, size_t count) {
    (void)context;
    return count == 7 && slice_is(name, "scrollIntoView");
}

struct window_anchor {
    struct slot_id id;
    bool opening;
};

static struct f64_option target_offset(void *context, struct state_session *session) {
    const struct window_anchor *anchor = context;
    struct f64_f64_pair_option position = state_session_window_position(session, anchor->id);
    if (!position.some)
        return (struct f64_option){};
    double maximum = position.value.second;
    return (struct f64_option){true, anchor->opening ? maximum : fmin(position.value.first, maximum)};
}

bool state_session_place_authored_lists(struct state_session *self, bool *moved,
                                        struct action_fault_u32_event_error_trap *error) {
    struct slice_plan_value_list_pair_list reveals = state_session_drain_command_overloads(self, keyed, nullptr);
    bool changed = reveals.count != 0;
    EACH (command, reveals) {
        const struct plan_value *args = command->second.at;
        struct slice_option id = plan_value_as_str(&args[0]);
        if (!id.some)
            continue;
        const struct plan_value *outer = args[5].kind == PLAN_VALUE_OPTION && !args[5].option ? nullptr : &args[5];
        struct slice_option block = plan_value_as_str(&args[2]);
        struct slot_id_f64_option_pair_option result;
        TRY(state_session_seek_row(self, id.value, &args[1], block.some ? block.value : TEXT("start"), outer,
                                   plan_value_as_number(&args[6]), SEEK_PREPARED, &result, error));
    }
    EACH (id, state_session_virtualized_list_slots(self)) {
        struct list_list *list = state_session_list(self, *id);
        if (!list)
            continue;
        struct window_anchor anchor = {*id, !list->port.some};
        if (anchor.opening) {
            if (!state_session_list_preparation(self, *id).some)
                continue;
        } else if (!list->remeasure && list->offset + size_index_leading(list->index) == list->observed_offset
                   && !state_session_window_preparation(self, *id).some) {
            continue;
        }
        TRY(state_session_settle_window(self, *id, target_offset, &anchor, error));
        changed = true;
    }
    *moved = changed;
    return true;
}
#endif
