// engine/core-data/src/book.rs
#include "core-data.h"

// The declaration and instance of one owned send or write, in the order of the sends and then of the
// assigned slots (book.rs:1063-1079).
static bool book_own_mutation(struct data *self, const struct plan *plan,
                              const struct instances_context_plan_value *context,
                              struct size_slice_pair_list *observing, size_t *index,
                              struct core_fault *error) {
    uint32_t slot = plan->mutations.at[*index].slot;
    if (!plan_slot(plan, slot)->owner.some)
        return true;
    struct slice_option address = instances_context_plan_value_owner_address(context, slot);
    if (!address.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
        return false;
    }
    EACH (seen, *observing) {
        if (data_declaration(self, seen->first) == *index) {
            *index = seen->first;
            return true;
        }
    }
    if (plan_mutation_status(plan, *index).some)
        TRY(data_instance(self, plan, *index, address.value, index, error));
    PUSH(observing, ((struct size_slice_pair){*index, address.value}));
    return true;
}

// The declaration of a mutation's index, for the keys of its sends (book.rs:1082).
static size_t book_declaration(void *context, size_t index) {
    return data_declaration(context, index);
}

// Eight bytes of a number, least significant first (`to_le_bytes`).
static void book_push_u64(struct u8_list *out, uint64_t n) {
    for (uint32_t i = 0; i < 8; i++)
        PUSH(out, (uint8_t)(n >> (8 * i)));
}

// The encoded arguments of a question that is asked (book.rs:1126-1127).
static struct u8_list_option book_encode_asked(struct plan_value_list_option args) {
    if (!args.some)
        return (struct u8_list_option){};
    return (struct u8_list_option){true, core_data_encode_list(args.value)};
}

// The text of an option as bytes (book.rs:1134).
static struct u8_list_option book_text_bytes(struct slice_option text) {
    if (!text.some)
        return (struct u8_list_option){};
    return (struct u8_list_option){true, bytes_of_text(text.value)};
}

// book.rs:881-896
struct size_plan_value_map_option data_indexed_changes(struct data *self, const struct plan *plan,
                                                       uint32_t region,
                                                       struct size_core_data_question_map questions) {
    struct size_option family = members_indexed_family(plan, region);
    if (!family.some)
        return (struct size_plan_value_map_option){};
    struct core_data_question *question = size_core_data_question_map_get(questions, family.value);
    if (!question || question->kind != CORE_DATA_QUESTION_FAMILY)
        return (struct size_plan_value_map_option){};
    struct family *member_family = resource_family(&self->resources.at[family.value]);
    if (!member_family)
        return (struct size_plan_value_map_option){};
    struct land *land = list_change_get_land(&question->family);
    if (!land)
        return (struct size_plan_value_map_option){};
    return (struct size_plan_value_map_option){true, land_positions(land, &member_family->live)};
}

// book.rs:898-912
const struct plan_value *data_aggregate(struct data *self, size_t family,
                                        const struct core_data_question *question) {
    struct core_data_pages_pages *pages = resource_pages(&self->resources.at[family]);
    if (pages)
        return core_data_pages_pages_aggregate(pages, question);
    struct family *member_family = resource_family(&self->resources.at[family]);
    if (!member_family)
        return nullptr;
    if (question && question->kind == CORE_DATA_QUESTION_FAMILY)
        return list_change_aggregate(&question->family, &member_family->live);
    return members_live_aggregate(&member_family->live);
}

// book.rs:914-919
bool data_member_call_write(struct data *self, size_t index, struct builder *out) {
    struct family *member_family = resource_family(&self->resources.at[index]);
    return member_family && members_writes_call_write(&self->writes, index, &member_family->live, out);
}

// book.rs:921-927
const struct plan_value *data_member_value(struct data *self, size_t family, size_t id) {
    if (family >= self->resources.count)
        return nullptr;
    struct family *member_family = resource_family(&self->resources.at[family]);
    if (!member_family)
        return nullptr;
    return members_live_value(&member_family->live, id);
}

// book.rs:929-942
struct core_data_failure data_body_failure(struct data *self, const struct plan *plan,
                                           struct core_data_target target, struct u8_list body) {
    if (!self->fetch_link.some || !self->fetch_link.value.failure)
        return core_data_failure_unspecified();
    const struct fetch_failures *diagnostic = self->fetch_link.value.failure;
    const struct fetches_row *row = nullptr;
    if (target.kind == CORE_DATA_TARGET_MUTATION) {
        struct size_option fetch = target.mutation.fetch;
        if (fetch.some && fetch.value < plan->fetches.count)
            row = &plan->fetches.at[fetch.value];
    } else {
        size_t index = target.kind == CORE_DATA_TARGET_RESOURCE ? target.resource : target.member.family;
        struct fetches_row_fetch_link_pair_option *fetch = &self->resources.at[index].fetch;
        if (fetch->some)
            row = &fetch->value.first;
    }
    if (!row)
        return core_data_failure_unspecified();
    return diagnostic->decode(plan, row, data_reply_type(self, plan, target), body);
}

// book.rs:944-946
struct issued_list data_take_calls(struct data *self) {
    return TAKE(&self->issued);
}

// book.rs:948-950
struct issued_list data_take_calls_to(struct data *self, struct slice source) {
    struct issued_list taken = {}, kept = {};
    EACH (issued, self->issued) {
        if (slice_equal(issued->call.source, source))
            PUSH(&taken, *issued);
        else
            PUSH(&kept, *issued);
    }
    self->issued = kept;
    return taken;
}

// book.rs:952-954
struct issued_http_list data_take_http(struct data *self) {
    return TAKE(&self->http);
}

// book.rs:956-958
struct u64_list data_take_cancelled(struct data *self) {
    return TAKE(&self->cancelled);
}

// book.rs:960-962
struct events data_take_events(struct data *self) {
    return TAKE(&self->events);
}

// book.rs:964-966
bool data_reserve_failure(struct data *self, struct core_fault *error) {
    // The arena has no limit, so growing the list cannot be refused.
    (void)self;
    (void)error;
    return true;
}

// book.rs:968-970
struct core_data_target_u64_core_data_failure_triple_list data_pending_failures(struct data *self) {
    return self->pending_failures;
}

// book.rs:972-974
void data_settled_failures(struct data *self) {
    self->pending_failures = (struct core_data_target_u64_core_data_failure_triple_list){};
}

// book.rs:976-1026
void data_spent(struct data *self, struct core_data_capability cap, struct core_data_failure_option refused,
                struct unit_slice_option_result outcome) {
    struct core_data_capability_core_data_target_pair removed = {};
    if (!u64_core_data_capability_core_data_target_pair_map_remove(&self->live, cap.ticket, &removed))
        return;
    struct core_data_target target = removed.second;
    self->heard = true;
    if (target.kind == CORE_DATA_TARGET_RESOURCE) {
        size_t index = target.resource;
        if (refused.some) {
            PUSH(&self->pending_failures,
                 ((struct core_data_target_u64_core_data_failure_triple){target, 0, refused.value}));
        } else if (!resource_pages(&self->resources.at[index])) {
            struct core_data_asked *held = &self->resources.at[index].held;
            if (outcome.ok) {
                // Items are shared in Rust: the answer is the same allocation, so `items_ptr_eq` still holds.
                if (held->asked.some)
                    mark_shared(held->asked.value.at);
                held->answered = held->asked;
                held->by = cap.ticket;
            }
            held->failure = outcome.ok ? (struct slice_option){} : outcome.error;
        }
        struct resource *row = &self->resources.at[index];
        if (row->sample.kind == SAMPLE_KIND_STREAM)
            row->sample.stream = 0;
        row->held.active = (struct core_data_capability_option){};
        row->held.in_flight_http = (struct http_request_option){};
    } else if (target.kind == CORE_DATA_TARGET_MEMBER) {
        if (refused.some)
            PUSH(&self->pending_failures,
                 ((struct core_data_target_u64_core_data_failure_triple){target, 0, refused.value}));
    } else if (refused.some) {
        struct u64_option seq = mutation_take_sequence(&self->mutations.at[target.mutation.index], cap);
        PUSH(&self->pending_failures, ((struct core_data_target_u64_core_data_failure_triple){
                                          target, seq.some ? seq.value : 0, refused.value}));
    }
}

// book.rs:1028-1087
bool data_book_mutations(struct data *self, const struct plan *plan,
                         const struct instances_context_plan_value *context,
                         struct size_slice_pair_list *observing, struct send_list sends,
                         struct u32_plan_value_pair_list *writes, struct size_option head,
                         struct core_data_capability_plan_value_core_data_failure_result_pair_option landed,
                         struct mutation_effects_option *out, struct core_fault *error) {
    struct size_list assigned = {};
    if (self->mutation_by_slot.count) {
        EACH (write, *writes) {
            size_t *slot_index = u32_size_map_get(self->mutation_by_slot, write->first);
            if (slot_index)
                PUSH(&assigned, *slot_index);
        }
        SORT(&assigned, size_order);
        DEDUP(&assigned, size_order);
    }
    bool pending_mutation = false;
    EACH (failure, self->pending_failures)
        pending_mutation |= failure->first.kind == CORE_DATA_TARGET_MUTATION;
    if (!assigned.count && !head.some && !sends.count && !landed.some && !pending_mutation) {
        *out = (struct mutation_effects_option){};
        return true;
    }
    EACH (sent, sends)
        TRY(book_own_mutation(self, plan, context, observing, &sent->index, error));
    EACH (index, assigned)
        TRY(book_own_mutation(self, plan, context, observing, index, error));
    struct mutation_changes changes = {};
    TRY(data_own_mutations(self, plan, sends, assigned, writes, head, landed, &changes, error));
    struct size_plan_value_pair_list keys = mutation_changes_keys(&changes, plan, book_declaration, self);
    struct mutation_effects effects = mutation_effects_from_changes(changes);
    effects.keys = keys;
    *out = (struct mutation_effects_option){true, effects};
    return true;
}

// book.rs:1089-1104
bool data_book_prepare(struct data *self, const struct plan *plan, struct core_turn *turn,
                       struct size_core_data_question_map questions, struct mutation_effects_option mutations,
                       struct root_reads_option (*reads)(void *context, size_t), void *context,
                       struct any *out, struct core_fault *error) {
    struct mutation_changes bits = {};
    if (mutations.some) {
        if (mutations.value.prepared.kind != ANY_MUTATION_CHANGES) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        bits = *(struct mutation_changes *)mutations.value.prepared.at;
    }
    struct core_data_prepared prepared = {};
    TRY(data_own_prepare(self, plan, turn, questions, bits, reads, context, &prepared, error));
    *out = (struct any){BOX(prepared), ANY_CORE_DATA_PREPARED};
    return true;
}

// book.rs:1106-1114
void data_book_install(struct data *self, struct any prepared, double now) {
    if (prepared.kind != ANY_CORE_DATA_PREPARED)
        panic(TEXT("same source work book"));
    data_own_install(self, *(struct core_data_prepared *)prepared.at, now);
}

// book.rs:1117-1195
struct u64_u64_map data_canonical_encode(struct data *self, bool omit_cached, struct u8_list *out) {
    struct u64_u64_map ticket_map = {};
    book_push_u64(out, self->resources.count);
    EACH (row, self->resources) {
        PUSH(out, (uint8_t)row->held.closed);
        PUSH(out, (uint8_t)row->held.unmounted);
        PUSH(out, (uint8_t)row->held.reread);
        if (!omit_cached) {
            core_data_push_opt_bytes(out, book_encode_asked(row->held.asked));
            core_data_push_opt_bytes(out, book_encode_asked(row->held.answered));
        }
        PUSH(out, (uint8_t)row->held.active.some);
        if (row->held.active.some)
            core_data_push_ticket(&ticket_map, row->held.active.value.ticket, out);
        core_data_push_opt_bytes(out, book_text_bytes(row->held.failure));
        struct core_data_pages_pages *pages = resource_pages(row);
        struct family *member_family = pages ? nullptr : resource_family(row);
        if (pages) {
            PUSH(out, (uint8_t)2);
            core_data_pages_pages_canonical_encode(pages, omit_cached, out);
        } else if (member_family) {
            PUSH(out, (uint8_t)1);
            members_live_canonical_encode(&member_family->live, omit_cached, &ticket_map, out);
        } else if (row->sample.kind == SAMPLE_KIND_STREAM) {
            PUSH(out, (uint8_t)3);
            book_push_u64(out, row->sample.stream);
        } else {
            PUSH(out, (uint8_t)0);
        }
    }
    book_push_u64(out, self->mutations.count);
    EACH (entry, self->mutations)
        mutation_canonical_encode(entry, &ticket_map, out);
    EACH (observer, self->observers.second.at[0])
        book_push_u64(out, observer->first);
    EACH (live, self->live) {
        uint64_t next = ticket_map.count;
        bool fresh = false;
        uint64_t *mapped = u64_u64_map_entry(&ticket_map, live->key, &fresh);
        if (fresh)
            *mapped = next;
    }
    book_push_u64(out, self->pending_failures.count);
    EACH (failure, self->pending_failures) {
        uint8_t tag = 0;
        uint64_t a = 0, b = 0;
        bool has_b = false;
        switch (failure->first.kind) {
        case CORE_DATA_TARGET_RESOURCE:
            tag = 1;
            a = failure->first.resource;
            break;
        case CORE_DATA_TARGET_MEMBER:
            tag = 2;
            a = failure->first.member.family;
            b = failure->first.member.id;
            has_b = true;
            break;
        case CORE_DATA_TARGET_MUTATION:
            tag = 3;
            a = failure->first.mutation.index;
            break;
        }
        PUSH(out, tag);
        book_push_u64(out, a);
        if (has_b)
            book_push_u64(out, b);
        const struct plan_value *report = core_data_failure_report(&failure->third);
        core_data_push_bytes(out, plan_value_to_bytes(report ? report : &PLAN_VALUE_NONE));
    }
    struct f64_due_pair_option due = data_due(self);
    PUSH(out, (uint8_t)due.some);
    if (due.some) {
        book_push_u64(out, double_bits(due.value.first));
        uint8_t tag = 0;
        uint64_t idx = 0;
        switch (due.value.second.kind) {
        case DUE_THEN:
            tag = 1;
            idx = due.value.second.then;
            break;
        case DUE_COMPLETION:
            tag = 6;
            idx = due.value.second.completion.first;
            break;
        case DUE_QUEUE:
            tag = 2;
            idx = due.value.second.queue;
            break;
        case DUE_TIMER:
            tag = 3;
            idx = due.value.second.timer;
            break;
        case DUE_POLL:
            tag = 4;
            idx = due.value.second.poll;
            break;
        case DUE_LIVE_TIME:
            tag = 5;
            break;
        case DUE_FEED:
            tag = 7;
            idx = due.value.second.feed;
            break;
        case DUE_TIMEOUT:
            tag = 8;
            idx = due.value.second.timeout;
            break;
        }
        PUSH(out, tag);
        book_push_u64(out, idx);
    }
    return ticket_map;
}
