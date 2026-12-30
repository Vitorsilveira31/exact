// engine/core-data/src/lib.rs
#include "core-data.h"

enum : uint64_t { STAND_IN_VALUES = 4096 };

// lib.rs:779-784
struct core_data_target_option data_own_target(struct data *self, struct core_data_capability cap) {
    struct core_data_capability_core_data_target_pair *entry =
        u64_core_data_capability_core_data_target_pair_map_get(self->live, cap.ticket);
    if (!entry || !core_data_capability_equal(&entry->first, &cap))
        return (struct core_data_target_option){};
    return (struct core_data_target_option){true, entry->second};
}

// lib.rs:786-930
bool data_own_prepare(struct data *self, const struct plan *plan, struct core_turn *turn,
                      struct size_core_data_question_map questions, struct mutation_changes mutations,
                      struct root_reads_option (*reads)(void *context, size_t), void *context,
                      struct core_data_prepared *out, struct core_fault *error) {
    struct core_data_prepared prepared = {
        .next = self->next,
        .member_rows = self->member_rows,
        .sent = self->sent,
    };
    // A target refreshed by two settlements of one turn is asked twice: the first
    // request is released and cancelled by the second.
    struct size_size_map repeats = {};
    EACH (refresh, mutations.refresh)
        *size_size_map_entry(&repeats, *refresh, nullptr) += 1;
    struct size_any_pair_list families = {};
    EACH (entry, questions) {
        size_t index = entry->key;
        struct core_data_question question = entry->value;
        if (question.kind == CORE_DATA_QUESTION_FAMILY) {
            PUSH(&families, {index, question.family.payload});
            continue;
        }
        bool answered = false;
        if (question.kind == CORE_DATA_QUESTION_PAGES) {
            struct core_data_question_bool_pair_option ask = {};
            if (!pages_prepare(index, &self->resources.at[index], question.pages.payload, &prepared, &ask,
                               error))
                return false;
            if (!ask.some)
                continue;
            question = ask.value.first;
            answered = ask.value.second;
        } else if (question.kind == CORE_DATA_QUESTION_REREAD) {
            struct plan_value_list_core_data_work_pair_option reread =
                data_reread(self, plan, index, question.reread);
            if (!reread.some) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            question = (struct core_data_question){
                .kind = CORE_DATA_QUESTION_ASK,
                .ask = {.args = reread.value.first, .work = reread.value.second},
            };
            answered = true;
        }
        struct resource *resource = &self->resources.at[index];
        // A request of the resource that is still open is retired, unless this one answers it.
        if (resource->held.active.some && !answered && question.kind != CORE_DATA_QUESTION_REUSE
            && !core_data_prepared_retire(&prepared, turn, resource->held.active.value, error))
            return false;
        if (question.kind == CORE_DATA_QUESTION_SAMPLE && !prepared.sample_args.some) {
            struct plan_value_list_option asked = resource->held.asked;
            prepared.sample_args = (struct plan_value_list_option){
                true, asked.some && !asked.value.count ? plan_value_list_clone(asked.value)
                                                       : (struct plan_value_list){}};
        }
        struct core_data_capability_core_data_work_pair_list early = {};
        if (repeats.count && question.kind == CORE_DATA_QUESTION_ASK) {
            size_t *repeat = size_size_map_get(repeats, index);
            size_t extra = repeat ? *repeat : 0;
            for (size_t i = 1; i < extra; i++) {
                struct core_data_capability cap = {};
                if (!core_data_prepared_issue(&prepared, turn, &cap, error))
                    return false;
                if (!core_data_prepared_retire(&prepared, turn, cap, error))
                    return false;
                PUSH(&early, {cap, core_data_work_clone(&question.ask.work)});
            }
        }
        struct core_data_capability_option cap = {};
        if (question.kind == CORE_DATA_QUESTION_ASK) {
            struct core_data_capability issued = {};
            if (!core_data_prepared_issue(&prepared, turn, &issued, error))
                return false;
            cap = (struct core_data_capability_option){true, issued};
        }
        struct http_request_option http = {};
        if (question.kind == CORE_DATA_QUESTION_ASK && question.ask.work.kind == CORE_DATA_WORK_HTTP)
            http = (struct http_request_option){true, http_request_clone(&question.ask.work.http.request)};
        PUSH(&prepared.changes, {index, question, cap, http, early});
    }
    if (!members_edit_prepare(self, plan, families, turn, &prepared, repeats, reads, context, error))
        return false;
    if (!data_prepare_mutations(self, plan, turn, mutations, &prepared, error))
        return false;
    if (prepared.cancelled.count) {
        uint64_t max_ticket = prepared.cancelled.at[0];
        EACH (ticket, prepared.cancelled)
            max_ticket = *ticket > max_ticket ? *ticket : max_ticket;
        if (!retired_reserve_for(&self->retired, max_ticket, error))
            return false;
    }
    *out = prepared;
    return true;
}

// lib.rs:932-941
void data_push_work(struct data *self, struct core_data_capability capability, struct core_data_work work,
                    double _now) {
    PUSH(&self->events.released, capability.ticket);
    timeouts_limits_start(&self->limits, capability.ticket, &work, _now, self->live);
    switch (work.kind) {
    case CORE_DATA_WORK_CALL:
        PUSH(&self->issued, {capability, work.call});
        break;
    case CORE_DATA_WORK_HTTP:
        PUSH(&self->http, {capability, work.http});
        break;
    }
}

// Whether a resource has an open request, for the feeds that are written.
static bool install_resource_active(void *context, size_t index) {
    const struct data *self = context;
    return self->resources.at[index].held.active.some;
}

// lib.rs:943-1066
void data_own_install(struct data *self, struct core_data_prepared prepared, double now) {
    self->next = prepared.next;
    self->member_rows = prepared.member_rows;
    self->sent = prepared.sent;
    if (prepared.write_settled.some)
        feeds_wrote(&self->feeds, prepared.write_settled.value, install_resource_active, self, now);
    EACH (q, prepared.changes) {
        feeds_settled(&self->feeds, q->index, &q->question, now);
        struct resource *row = &self->resources.at[q->index];
        if (q->question.kind == CORE_DATA_QUESTION_REUSE) {
            core_data_asked_reuse(&row->held, q->question.reuse.args, row->context);
            continue;
        }
        row->held.reread = false;
        if (row->sample.kind == SAMPLE_KIND_STREAM) {
            row->sample.stream = 0;
            row->held.answered = (struct plan_value_list_option){};
        }
        row->held.active = q->cap;
        row->held.in_flight_http = q->http;
        row->held.closed =
            q->question.kind == CORE_DATA_QUESTION_CLOSE || q->question.kind == CORE_DATA_QUESTION_UNMOUNT;
        row->held.unmounted = q->question.kind == CORE_DATA_QUESTION_UNMOUNT;
        if (row->baked.some)
            row->baked.value.ready = q->question.kind == CORE_DATA_QUESTION_BAKED;
        row->held.failure = q->question.kind == CORE_DATA_QUESTION_REJECTED
                                ? core_data_failure_message(&q->question.rejected.cause)
                                : (struct slice_option){};
        switch (q->question.kind) {
        case CORE_DATA_QUESTION_REREAD:
            UNREACHABLE("prepared follow-up");
        case CORE_DATA_QUESTION_FAMILY:
        case CORE_DATA_QUESTION_PAGES:
        case CORE_DATA_QUESTION_REUSE:
            UNREACHABLE("question handled during preparation");
        case CORE_DATA_QUESTION_SAMPLE:
            row->held.answered = plan_value_list_option_clone(prepared.sample_args);
            row->held.asked = plan_value_list_option_clone(prepared.sample_args);
            break;
        case CORE_DATA_QUESTION_BAKED:
            row->held.answered =
                (struct plan_value_list_option){true, plan_value_list_clone(q->question.baked.args)};
            row->held.asked = (struct plan_value_list_option){true, q->question.baked.args};
            break;
        case CORE_DATA_QUESTION_CLOSE:
        case CORE_DATA_QUESTION_UNMOUNT:
            row->held.answered = (struct plan_value_list_option){};
            row->held.asked = (struct plan_value_list_option){};
            break;
        case CORE_DATA_QUESTION_REJECTED:
            row->held.asked = (struct plan_value_list_option){true, q->question.rejected.args};
            break;
        case CORE_DATA_QUESTION_ASK:
            EACH (early, q->early)
                data_push_work(self, early->first, early->second, now);
            if (!q->cap.some)
                UNREACHABLE("prepared work recorded a ticket");
            struct core_data_capability capability = q->cap.value;
            u64_core_data_capability_core_data_target_pair_map_put(
                &self->live, capability.ticket,
                (struct core_data_capability_core_data_target_pair){
                    capability, {.kind = CORE_DATA_TARGET_RESOURCE, .resource = q->index}});
            data_push_work(self, capability, q->question.ask.work, now);
            struct core_data_asked *held = &self->resources.at[q->index].held;
            held->asked = (struct plan_value_list_option){true, q->question.ask.args};
            if (q->question.ask.taken.some)
                core_data_asked_take(held, q->question.ask.taken.value.by);
            continue;
        }
    }
    EACH (change, prepared.lists) {
        struct resource *resource = &self->resources.at[change->first];
        if (resource_pages(resource)) {
            pages_install(resource, change->second);
        } else {
            struct family *family = resource_family_mut(resource);
            if (!family)
                UNREACHABLE("prepared family");
            members_writes_install(&self->writes, change->first, &family->live, change->second);
        }
    }
    EACH (ticket, prepared.cancelled) {
        u64_core_data_capability_core_data_target_pair_map_remove(&self->live, *ticket, nullptr);
        retired_insert(&self->retired, *ticket);
        PUSH(&self->cancelled, *ticket);
        PUSH(&self->events.cancelled, *ticket);
    }
    EACH (mutation, prepared.mutations) {
        if (!mutation_needs_observer(&mutation->value))
            observers_remove(&self->observers, mutation->key);
        data_install_row(self, mutation->key, mutation->value, now);
    }
    EACH (refresh, prepared.refresh_writers)
        self->refresh_writers.at[refresh->key] = refresh->value;
    EACH (entry, prepared.sends) {
        if (!retired_contains(&self->retired, entry->first.ticket))
            u64_core_data_capability_core_data_target_pair_map_put(
                &self->live, entry->first.ticket,
                (struct core_data_capability_core_data_target_pair){entry->first, entry->second});
        data_push_work(self, entry->first, entry->third, now);
    }
}

// lib.rs:1077-1080
bool core_data_stand_in_fits(const struct plan *plan, uint32_t ty) {
    struct u32_u64_pair_option_list measured = {};
    measured.count = plan->types.count;
    measured.at = allocate(sizeof *measured.at * plan->types.count);
    struct u32_bool_pair_list stack = {};
    return core_data_stand_in_fits_cached(plan, ty, &measured, &stack);
}

// The children of a type: its fields' types, then its element's type.
static uint32_t stand_in_child_count(const struct types_row *row) {
    return row->fields.len + row->elem.some;
}

static uint32_t stand_in_child(const struct plan *plan, const struct types_row *row, uint32_t k) {
    return k < row->fields.len ? plan_field(plan, row->fields.start + k)->ty : row->elem.value;
}

// lib.rs:1082-1132
bool core_data_stand_in_fits_cached(const struct plan *plan, uint32_t ty,
                                    struct u32_u64_pair_option_list *measured,
                                    struct u32_bool_pair_list *stack) {
    stack->count = 0;
    PUSH(stack, {ty, false});
    // Each type expands once in an acyclic graph; more expansions mean a cycle.
    size_t expansions = plan->types.count + plan->fields.count + 1;
    struct u32_bool_pair *top;
    while ((top = POP(stack))) {
        uint32_t at = top->first;
        bool ready = top->second;
        if (at >= plan->types.count)
            return false;
        if (measured->at[at].some)
            continue;
        const struct types_row *row = &plan->types.at[at];
        if (!ready) {
            if (!expansions)
                return false;
            expansions--;
            PUSH(stack, {at, true});
            for (uint32_t k = 0; k < stand_in_child_count(row); k++) {
                uint32_t child = stand_in_child(plan, row, k);
                if (child >= measured->count)
                    return false;
                if (!measured->at[child].some)
                    PUSH(stack, {child, false});
            }
            continue;
        }
        uint32_t depth = 0;
        uint64_t size = 1;
        for (uint32_t k = 0; k < stand_in_child_count(row); k++) {
            uint32_t child = stand_in_child(plan, row, k);
            if (child >= measured->count || !measured->at[child].some)
                return false;
            struct u32_u64_pair found = measured->at[child].value;
            depth = found.first > depth ? found.first : depth;
            if (row->kind == TYPE_KIND_RECORD)
                size = found.second > UINT64_MAX - size ? UINT64_MAX : size + found.second;
        }
        measured->at[at] = (struct u32_u64_pair_option){true, {depth + 1, size}};
    }
    if (ty >= measured->count || !measured->at[ty].some)
        return false;
    return measured->at[ty].value.first <= TYPE_DEPTH && measured->at[ty].value.second <= STAND_IN_VALUES;
}

// lib.rs:1136-1144
bool core_data_answers(const struct plan *plan, uint32_t source, uint32_t ty) {
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    const struct types_row *row = plan_type(plan, ty);
    if (row->kind == TYPE_KIND_OPTION && row->elem.some && core_data_same_type(plan, source, row->elem.value))
        return true;
#endif
    return core_data_same_type(plan, source, ty);
}

// lib.rs:1146-1163
bool core_data_same_type(const struct plan *plan, uint32_t a, uint32_t b) {
    if (a == b)
        return true;
    const struct types_row *ta = plan_type(plan, a);
    const struct types_row *tb = plan_type(plan, b);
    if (ta->kind != tb->kind || ta->name.value != tb->name.value || ta->fields.len != tb->fields.len)
        return false;
    if (ta->elem.some != tb->elem.some)
        return false;
    if (ta->elem.some && !core_data_same_type(plan, ta->elem.value, tb->elem.value))
        return false;
    for (uint32_t i = 0; i < ta->fields.len; i++) {
        const struct fields_row *fa = plan_field(plan, ta->fields.start + i);
        const struct fields_row *fb = plan_field(plan, tb->fields.start + i);
        if (fa->name.value != fb->name.value || !core_data_same_type(plan, fa->ty, fb->ty))
            return false;
    }
    return true;
}

// The zero value of a record's field, for `viewport_collect_record`.
static struct plan_value_option zero_record_field(void *context, uint32_t field) {
    const struct plan *plan = context;
    return core_data_zero(plan, plan_field(plan, field)->ty);
}

// lib.rs:1165-1183
struct plan_value_option core_data_zero(const struct plan *plan, uint32_t ty) {
    const struct types_row *row = plan_type(plan, ty);
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = 0}};
    case TYPE_KIND_STRING: {
        struct slice text =
            row->fields.len ? plan_str(plan, plan_field(plan, row->fields.start)->name) : (struct slice){};
        return (struct plan_value_option){true, plan_value_str(text)};
    }
    case TYPE_KIND_BOOL:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = false}};
    case TYPE_KIND_UNIT:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_UNIT}};
    case TYPE_KIND_OPTION:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_OPTION}};
    case TYPE_KIND_LIST:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_LIST}};
    case TYPE_KIND_RECORD:
        return viewport_collect_record(16, row->fields, zero_record_field, (void *)plan);
    }
    UNREACHABLE("unknown type kind");
}
