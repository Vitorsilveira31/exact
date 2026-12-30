// engine/core-plan/src/state/modals.rs
#include "../core-plan.h"

// modals.rs:36-38
struct slice_list modals_open(const struct modals *self) {
    if (!self->value)
        return (struct slice_list){};
    return self->value->open;
}

// modals.rs:40-48
void modals_show(struct modals *self, struct slice id) {
    modals_close(self, id);
    if (!self->value)
        self->value = NEW(struct lists);
    PUSH(&self->value->open, id);
#if !EXACT_CORE_PRODUCT
    EACH (closed, self->value->closed) {
        if (slice_equal(closed->id, id))
            closed->reopened = true;
    }
#endif
}

// modals.rs:51-58
bool modals_close(struct modals *self, struct slice id) {
    if (!self->value)
        return false;
    uint32_t before = self->value->open.count;
    RETAIN(open, &self->value->open, !slice_equal(*open, id));
    return self->value->open.count != before;
}

// modals.rs:61-70
void modals_close_from_action(struct modals *self, struct slice id, [[maybe_unused]] bool _keep) {
    [[maybe_unused]] bool was_open = modals_close(self, id);
#if !EXACT_CORE_PRODUCT
    if (self->value && was_open && _keep)
        PUSH(&self->value->closed, {id, false});
#endif
}

#if !EXACT_CORE_PRODUCT
// modals.rs:73-76
struct closed_dialog_list modals_take_closed(struct modals *self) {
    if (!self->value)
        return (struct closed_dialog_list){};
    return TAKE(&self->value->closed);
}
#endif
