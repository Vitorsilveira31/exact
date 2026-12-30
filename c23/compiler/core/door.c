// engine/core/src/door.rs
#include "core.h"

static struct scope_id completion_door_ui_scope(struct completion_door *self);
static bool completion_door_retired_index(struct completion_door *self, uint64_t op_id, size_t *out,
                                          size_t *error);
static bool completion_door_validate_completion(struct completion_door *self, struct capability_record cap,
                                                struct door_completion reply, enum door_verdict *error);

// door.rs:72-81
void door_ticket_close(struct door_ticket *self, struct capability_record cap, struct u32_option *free,
                       uint32_t *timers) {
    *timers -= cap.class == CAPABILITY_CLASS_TIMER;
    self->status = (struct completion_status_option){};
    self->live = (struct capability_record_option){};
    if (self->generation != UINT32_MAX) {
        self->generation++;
        self->free_next = *free;
        *free = (struct u32_option){true, cap.ticket_slot};
    }
}

// door.rs:108-125
struct completion_door completion_door_new(uint64_t session_id) {
    return (struct completion_door){
        .session_id = session_id,
        .lifecycle = DOOR_SESSION_LIFECYCLE_ACTIVE,
        .tickets = core_slot_pages_door_ticket_default(),
    };
}

// door.rs:129-131
static struct scope_id completion_door_ui_scope(struct completion_door *self) {
    return (struct scope_id){.kind = SCOPE_ID_UI_GENERATION, .ui_generation = self->ui_generation};
}

// door.rs:138-146
bool completion_door_owner(const struct completion_door *self, struct scope_id scope, enum door_owner_kind *out, enum door_verdict *error) {
    if (scope.kind == SCOPE_ID_UI_GENERATION && scope.ui_generation == self->ui_generation) {
        *out = DOOR_OWNER_KIND_UI;
        return true;
    }
    if (scope.kind == SCOPE_ID_DURABLE && scope.durable.session_lineage == self->session_id) {
        *out = DOOR_OWNER_KIND_DURABLE;
        return true;
    }
    *error = DOOR_VERDICT_INVALID_IDENTITY;
    return false;
}

// door.rs:147-152
static bool completion_door_retired_index(struct completion_door *self, uint64_t op_id, size_t *out,
                                          size_t *error) {
    const uint64_t *last = LAST(self->retired_ops);
    if (!last || op_id > *last) {
        *error = self->retired_ops.count;
        return false;
    }
    size_t low = 0, high = self->retired_ops.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        uint64_t at = self->retired_ops.at[middle];
        if (at == op_id) {
            *out = middle;
            return true;
        }
        if (at < op_id)
            low = middle + 1;
        else
            high = middle;
    }
    *error = low;
    return false;
}

// door.rs:153-188
bool completion_door_issue(struct completion_door *self, struct scope_id scope_id,
                           enum capability_class class, struct capability_record *out,
                           struct core_fault *error) {
    enum door_owner_kind owner_kind;
    enum door_verdict verdict;
    if (!completion_door_owner(self, scope_id, &owner_kind, &verdict)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
        return false;
    }
    if (scope_id.kind == SCOPE_ID_DURABLE) {
        size_t index, missing;
        if (completion_door_retired_index(self, scope_id.durable.op_id, &index, &missing)) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
            return false;
        }
    }
    uint32_t slot = self->free.some ? self->free.value : self->next;
    if (!core_slot_pages_door_ticket_ensure(&self->tickets, slot, error))
        return false;
    struct door_ticket *ticket = core_slot_pages_door_ticket_get_mut(&self->tickets, slot);
    if (!ticket) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct completion_status status = {BOX((struct refusal_cause_option){})};
    if (self->free.some)
        self->free = TAKE(&ticket->free_next);
    else
        self->next++;
    struct capability_record record = {
        .session_id = self->session_id,
        .ticket_slot = slot,
        .ticket_gen = ticket->generation,
        .owner_kind = owner_kind,
        .scope_id = scope_id,
        .class = class,
        .expected_seq = {class == CAPABILITY_CLASS_SUBSCRIPTION, 0},
    };
    if (class == CAPABILITY_CLASS_TIMER)
        self->live_timers++;
    ticket->live = (struct capability_record_option){true, record};
    ticket->status = (struct completion_status_option){true, status};
    *out = record;
    return true;
}

// door.rs:199-207
struct ticket_preimage completion_door_preimage(const struct completion_door *self, uint32_t slot) {
    struct ticket_preimage image = {
        .slot = slot,
        .free = self->free,
        .next = self->next,
        .timers = self->live_timers,
    };
    const struct door_ticket *old = core_slot_pages_door_ticket_get(&self->tickets, slot);
    if (old)
        image.old = (struct door_ticket_option){true, door_ticket_clone(old)};
    return image;
}

// door.rs:208-222
bool completion_door_issue_ui(struct completion_door *self, enum capability_class class,
                              struct txn_journal *journal, struct capability_record *out,
                              struct core_fault *error) {
    if (!txn_journal_reserve_one(journal, error))
        return false;
    uint32_t slot = self->free.some ? self->free.value : self->next;
    struct ticket_preimage image = completion_door_preimage(self, slot);
    bool had_page = image.old.some;
    bool issued = completion_door_issue(self, completion_door_ui_scope(self), class, out, error);
    if (issued || (!had_page && core_slot_pages_door_ticket_get(&self->tickets, slot)))
        txn_journal_record(journal, (struct journal_undo){.kind = JOURNAL_UNDO_TICKET, .ticket = image});
    return issued;
}

// door.rs:223-233
bool completion_door_cancel_in_turn(struct completion_door *self, struct capability_record cap,
                                    struct txn_journal *journal, struct core_fault *error) {
    struct capability_record current;
    enum door_verdict verdict;
    if (!completion_door_current(self, cap, &current, &verdict)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
        return false;
    }
    if (!txn_journal_reserve_one(journal, error))
        return false;
    txn_journal_record(journal, (struct journal_undo){
                                    .kind = JOURNAL_UNDO_TICKET,
                                    .ticket = completion_door_preimage(self, cap.ticket_slot),
                                });
    completion_door_close(self, current);
    return true;
}

// door.rs:234-247
bool completion_door_restore(struct completion_door *self, struct ticket_preimage image,
                             struct core_fault *error) {
    if (image.old.some) {
        struct door_ticket *ticket = core_slot_pages_door_ticket_get_mut(&self->tickets, image.slot);
        if (!ticket) {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            return false;
        }
        *ticket = image.old.value;
    } else if (!core_slot_pages_door_ticket_discard_page(&self->tickets, image.slot, error)) {
        return false;
    }
    self->next = image.next;
    self->free = image.free;
    self->live_timers = image.timers;
    return true;
}

// door.rs:248-256
void completion_door_close(struct completion_door *self, struct capability_record cap) {
    struct door_ticket *ticket = core_slot_pages_door_ticket_get_mut(&self->tickets, cap.ticket_slot);
    if (!ticket)
        return;
    if (!ticket->live.some || ticket->generation != cap.ticket_gen)
        return;
    door_ticket_close(ticket, cap, &self->free, &self->live_timers);
}

// door.rs:309-327
bool completion_door_current(const struct completion_door *self, struct capability_record cap, struct capability_record *out, enum door_verdict *error) {
    const struct door_ticket *ticket = core_slot_pages_door_ticket_get(&self->tickets, cap.ticket_slot);
    if (!ticket || ticket->generation != cap.ticket_gen || !ticket->live.some) {
        *error = DOOR_VERDICT_INVALID_IDENTITY;
        return false;
    }
    struct capability_record live = ticket->live.value;
    struct capability_record expected = cap;
    expected.expected_seq = live.expected_seq;
    if (!capability_record_equal(&live, &expected)) {
        *error = DOOR_VERDICT_INVALID_IDENTITY;
        return false;
    }
    enum door_owner_kind owner;
    if (!completion_door_owner(self, cap.scope_id, &owner, error))
        return false;
    if (owner != cap.owner_kind) {
        *error = DOOR_VERDICT_INVALID_IDENTITY;
        return false;
    }
    *out = live;
    return true;
}

// door.rs:328-346
bool completion_door_validate(struct completion_door *self, struct capability_record cap,
                              struct door_completion reply, enum door_verdict *error) {
    if (self->writer) {
        *error = DOOR_VERDICT_BUSY;
        return false;
    }
    return completion_door_validate_completion(self, cap, reply, error);
}

// door.rs:347-363
static bool completion_door_validate_completion(struct completion_door *self, struct capability_record cap,
                                                struct door_completion reply, enum door_verdict *error) {
    if (self->lifecycle == DOOR_SESSION_LIFECYCLE_SUSPENDED) {
        *error = DOOR_VERDICT_SUSPENDED;
        return false;
    }
    struct capability_record live;
    if (!completion_door_current(self, cap, &live, error))
        return false;
    if (reply.class != live.class) {
        *error = DOOR_VERDICT_WRONG_CLASS;
        return false;
    }
    if (!u64_option_equal(live.expected_seq, cap.expected_seq)
        || !u64_option_equal(live.expected_seq, reply.seq)) {
        *error = DOOR_VERDICT_WRONG_SEQUENCE;
        return false;
    }
    return true;
}

// door.rs:364-391
bool completion_door_finish(struct completion_door *self, struct capability_record cap,
                            struct refusal_cause_option cause, enum door_verdict *error) {
    struct door_completion reply = {cap.class, cap.expected_seq};
    if (!completion_door_validate_completion(self, cap, reply, error))
        return false;
    struct door_ticket *ticket = core_slot_pages_door_ticket_get_mut(&self->tickets, cap.ticket_slot);
    if (!ticket || !ticket->status.some) {
        *error = DOOR_VERDICT_INVALID_IDENTITY;
        return false;
    }
    *ticket->status.value.value = cause;
    if (!cause.some && cap.expected_seq.some && cap.expected_seq.value != UINT64_MAX) {
        struct capability_record next = cap;
        next.expected_seq = (struct u64_option){true, cap.expected_seq.value + 1};
        ticket->live = (struct capability_record_option){true, next};
        return true;
    }
    completion_door_close(self, cap);
    return true;
}
