// engine/core-data/src/members.rs
#include "core-data.h"

enum : size_t { WRITE_BLOCK = 16 };

static void push_u64_le(struct u8_list *out, uint64_t n) {
    for (int i = 0; i < 8; i++)
        PUSH(out, (uint8_t)(n >> (8 * i)));
}

// members.rs:20-36
bool member_key_from_value(struct plan_value keyed, size_t pc, struct member_key *out, struct trap *error) {
    if (keyed.kind == PLAN_VALUE_NUMBER && isfinite(keyed.number)) {
        *out = (struct member_key){.kind = MEMBER_KEY_NUMBER,
                                   .number = keyed.number == 0. ? 0 : double_bits(keyed.number)};
        return true;
    }
    if (keyed.kind == PLAN_VALUE_BOOL) {
        *out = (struct member_key){.kind = MEMBER_KEY_BOOL, .bool_ = keyed.bool_};
        return true;
    }
    if (plan_value_is_str(&keyed)) {
        struct slice text = plan_value_text(&keyed);
        if (text.length <= 14) {
            *out = (struct member_key){.kind = MEMBER_KEY_SHORT};
            out->short_.first = (uint8_t)text.length;
            for (uint32_t i = 0; i < text.length; i++)
                out->short_.second.at[i] = (uint8_t)text.at[i];
        } else {
            *out =
                (struct member_key){.kind = MEMBER_KEY_LONG, .long_ = plan_value_to_shared_str(&keyed).value};
        }
        return true;
    }
    *error = (struct trap){.kind = TRAP_NON_FINITE_KEY, .non_finite_key = {pc}};
    return false;
}

// members.rs:48-50
size_t members_positions_first(const struct members_positions *self) {
    return members_positions_as_slice(self).at[0];
}

// members.rs:51-57
void members_positions_push(struct members_positions *self, size_t pos) {
    switch (self->kind) {
    case MEMBERS_POSITIONS_EMPTY:
        self->kind = MEMBERS_POSITIONS_ONE;
        self->one = pos;
        return;
    case MEMBERS_POSITIONS_ONE: {
        size_t first = self->one;
        self->kind = MEMBERS_POSITIONS_MANY;
        self->many = BOX(LIST_OF(struct size_list, first, pos));
        return;
    }
    case MEMBERS_POSITIONS_MANY:
        PUSH(self->many, pos);
        return;
    }
    UNREACHABLE("members positions");
}

// members.rs:58-64
struct size_list members_positions_as_slice(const struct members_positions *self) {
    switch (self->kind) {
    case MEMBERS_POSITIONS_EMPTY:
        return (struct size_list){};
    case MEMBERS_POSITIONS_ONE:
        return (struct size_list){.at = (size_t *)&self->one, .count = 1, .room = 1};
    case MEMBERS_POSITIONS_MANY:
        return *self->many;
    }
    UNREACHABLE("members positions");
}

// members.rs:109-117
struct core_data_question list_change_reply(struct land *land) {
    return (struct core_data_question){
        .kind = CORE_DATA_QUESTION_FAMILY,
        .family = {land->pending != 0, land->failed != 0, land->stale == 0, land->changed,
                   (struct any){land, ANY_LAND}},
    };
}

// members.rs:118-124
const struct core_data_failure *list_change_cause(const struct list_change *self, struct members_live *live) {
    if (self->payload.kind == ANY_MEMBERS_EDIT) {
        const struct members_edit *edit = self->payload.at;
        const struct size_core_data_failure_map_entry *first = FIRST(edit->live.failed);
        return first ? &first->value : nullptr;
    }
    return land_cause(self->payload.at, live);
}

// members.rs:125-131
const struct plan_value *list_change_aggregate(const struct list_change *self, struct members_live *live) {
    if (self->payload.kind == ANY_MEMBERS_EDIT)
        return members_live_aggregate(&((struct members_edit *)self->payload.at)->live);
    return land_aggregate(self->payload.at, live);
}

// members.rs:134-139
void members_install(struct members_live *live, struct any payload) {
    if (payload.kind == ANY_MEMBERS_EDIT) {
        *live = ((struct members_edit *)payload.at)->live;
        return;
    }
    members_live_install_reply(live, *(struct land *)payload.at);
}

// members.rs:168-208
void members_apply_question(struct member *member, size_t id, struct core_data_question question,
                            size_t context, struct size_core_data_work_map *calls,
                            struct core_data_capability_list *cancel) {
    if (question.kind == CORE_DATA_QUESTION_REUSE) {
        core_data_asked_reuse(&member->asked, question.reuse.args, context);
        return;
    }
    member->asked.reread = false;
    struct core_data_capability_option old = TAKE(&member->asked.active);
    if (old.some)
        PUSH(cancel, old.value);
    member->asked.in_flight_http = (struct http_request_option){};
    member->asked.closed =
        question.kind == CORE_DATA_QUESTION_CLOSE || question.kind == CORE_DATA_QUESTION_UNMOUNT;
    member->failure = (struct core_data_failure_option){};
    switch (question.kind) {
    case CORE_DATA_QUESTION_CLOSE:
    case CORE_DATA_QUESTION_UNMOUNT:
        member->asked.answered = (struct plan_value_list_option){};
        member->asked.asked = (struct plan_value_list_option){};
        return;
    case CORE_DATA_QUESTION_REJECTED:
        member->failure = (struct core_data_failure_option){true, question.rejected.cause};
        member->asked.asked = (struct plan_value_list_option){true, question.rejected.args};
        return;
    case CORE_DATA_QUESTION_ASK:
        if (question.ask.work.kind == CORE_DATA_WORK_HTTP)
            member->asked.in_flight_http =
                (struct http_request_option){true, http_request_clone(&question.ask.work.http.request)};
        size_core_data_work_map_put(calls, id, question.ask.work);
        member->asked.asked = (struct plan_value_list_option){true, question.ask.args};
        return;
    default:
        UNREACHABLE("scalar member question");
    }
}

// members.rs:211-215
struct members_live members_live_clone_draft(struct members_live *self) {
    struct members_live copy = members_live_clone(self);
    copy.previous = (struct plan_value_option){};
    return copy;
}

// members.rs:220-226
const struct member *members_live_member(struct members_live *self, size_t id) {
    return self->by_id.at[id];
}

// members.rs:227-229
struct member *members_live_member_mut(struct members_live *self, size_t id) {
    OWN(&self->by_id.at[id], member_clone(self->by_id.at[id]));
    return self->by_id.at[id];
}

// members.rs:230-232
const struct plan_value *members_live_value(struct members_live *self, size_t id) {
    return &members_live_member(self, id)->value;
}

// members.rs:233-243
const struct plan_value *members_live_aggregate(struct members_live *self) {
    if (!self->aggregate.some) {
        (void)TAKE(&self->previous);
        struct plan_value_list values = {};
        EACH (id, *self->order)
            PUSH(&values, plan_value_clone(members_live_value(self, *id)));
        self->aggregate = (struct plan_value_option){true, {.kind = PLAN_VALUE_LIST, .list = values}};
    }
    return &self->aggregate.value;
}

// members.rs:244-246
bool members_live_failed(struct members_live *self) {
    return self->failed.count != 0;
}

// members.rs:247-249
bool members_live_current(struct members_live *self) {
    return self->stale == 0;
}

// members.rs:252-280
void members_live_canonical_encode(struct members_live *self, bool omit_cached,
                                   struct u64_u64_map *ticket_map, struct u8_list *out) {
    push_u64_le(out, self->order->count);
    EACH (id, *self->order) {
        if (*id >= self->by_id.count || !self->by_id.at[*id]) {
            PUSH(out, (uint8_t)0);
            continue;
        }
        const struct member *member = self->by_id.at[*id];
        PUSH(out, (uint8_t)1);
        PUSH(out, (uint8_t)member->asked.closed);
        PUSH(out, (uint8_t)member->asked.reread);
        if (!omit_cached) {
            core_data_push_bytes(out, plan_value_to_bytes(&member->value));
            struct u8_list_option encoded = {};
            if (member->asked.asked.some)
                encoded = (struct u8_list_option){true, core_data_encode_list(member->asked.asked.value)};
            core_data_push_opt_bytes(out, encoded);
        }
        PUSH(out, (uint8_t)member->asked.active.some);
        if (member->asked.active.some)
            core_data_push_ticket(ticket_map, core_data_capability_ticket(&member->asked.active.value), out);
    }
}

// members.rs:282-325
void members_live_install_reply(struct members_live *self, struct land land) {
    self->pending = land.pending;
    self->stale = land.stale;
    if (land.changed) {
        struct plan_value_option old = TAKE(&self->aggregate);
        if (land.projection.some)
            self->aggregate = (struct plan_value_option){true, land.projection.value};
        else if (old.some)
            self->previous = old;
    }
    EACH (entry, land.updates) {
        struct members_update *update = &entry->value;
        size_t id = entry->key;
        OWN(&self->by_id.at[id], member_clone(self->by_id.at[id]));
        struct member *member = self->by_id.at[id];
        size_t pos = members_positions_first(&self->positions->at[id]);
        if (update->failure.some)
            size_core_data_failure_map_put(&self->failed, pos,
                                           core_data_failure_clone(&update->failure.value));
        else
            size_core_data_failure_map_remove(&self->failed, pos, nullptr);
        if (update->value.some)
            member->value = update->value.value;
        if (update->answered) {
            member->asked.answered = plan_value_list_option_clone(member->asked.asked);
            if (member->asked.active.some)
                member->asked.by = member->asked.active.value.ticket;
        }
        member->failure = update->failure;
        if (update->next.some) {
            member->asked.active = (struct core_data_capability_option){true, update->next.value};
            member->asked.reread = false;
            continue;
        }
        member->asked.active = (struct core_data_capability_option){};
        member->asked.in_flight_http = (struct http_request_option){};
    }
}

// members.rs:332-334
struct members_writes members_writes_default(void) {
    return (struct members_writes){};
}

// members.rs:338-357
void members_writes_install(struct members_writes *self, size_t index, struct members_live *live,
                            struct any payload) {
    struct size_slice_list_map *writes = &self->value.at[0];
    if (payload.kind == ANY_LAND && ((struct land *)payload.at)->failed == 0) {
        struct slice_list *blocks = size_slice_list_map_get(*writes, index);
        if (blocks)
            land_invalidate(payload.at, live, blocks);
    } else {
        size_slice_list_map_remove(writes, index, nullptr);
    }
    members_install(live, payload);
}

// members.rs:361-394
bool members_writes_call_write(struct members_writes *self, size_t index, struct members_live *live,
                               struct builder *out) {
    if (members_live_failed(live))
        return false;
    struct size_slice_list_map *writes = &self->value.at[0];
    struct size_list *order = live->order;
    if (order->count <= WRITE_BLOCK || (live->pending == 0 && !size_slice_list_map_has(*writes, index))) {
        *out = (struct builder){};
        value_untyped_json(members_live_aggregate(live), out);
        return true;
    }
    bool fresh = false;
    struct slice_list *blocks = size_slice_list_map_entry(writes, index, &fresh);
    if (fresh) {
        size_t count = (order->count + WRITE_BLOCK - 1) / WRITE_BLOCK;
        for (size_t i = 0; i < count; i++)
            PUSH(blocks, (struct slice){});
    }
    for (uint32_t i = 0; i < blocks->count; i++) {
        if (blocks->at[i].length)
            continue;
        size_t start = i * WRITE_BLOCK;
        size_t end = start + WRITE_BLOCK < order->count ? start + WRITE_BLOCK : order->count;
        struct builder block = {};
        for (size_t pos = start; pos < end; pos++) {
            put_byte(&block, pos == 0 ? '[' : ',');
            value_untyped_json(members_live_value(live, order->at[pos]), &block);
        }
        if (end == order->count)
            put_byte(&block, ']');
        blocks->at[i] = built(&block);
    }
    *out = (struct builder){};
    EACH (block, *blocks)
        put(out, *block);
    if (live->pending == 0)
        size_slice_list_map_remove(writes, index, nullptr);
    return true;
}

// members.rs:398-400
struct size_set *family_join_reads(struct family *self, struct core_eval_scope *scope) {
    if (!self->dependent_join || !scope->reads)
        return nullptr;
    return scope->reads(scope->self);
}
