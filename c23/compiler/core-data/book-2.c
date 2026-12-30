// engine/core-data/src/book.rs
#include "core-data.h"

// The origin of the fetch of resource `index`, when it has one.
static struct str_id_option origin_of(const struct data *self, size_t index) {
    const struct fetches_row_fetch_link_pair_option *fetch = &self->resources.at[index].fetch;
    if (!fetch->some)
        return (struct str_id_option){};
    return (struct str_id_option){true, fetch->value.first.origin};
}

// The resources whose fetches have the origin of `index`.
struct same_origin {
    const struct data *self;
    size_t index;
};

static bool same_origin_as(void *context, size_t i) {
    const struct same_origin *same = context;
    return str_id_option_equal(origin_of(same->self, i), origin_of(same->self, same->index));
}

static bool resource_active(void *context, size_t index) {
    const struct data *self = context;
    return self->resources.at[index].held.active.some;
}

// book.rs:541-583
bool data_ask_feed(struct data *self, size_t index, struct core_data_work_option work, double now,
                   bool (*turn)(void *context, struct capability_record_option,
                                struct capability_record_option *out, struct core_verdict *error),
                   void *context, struct core_verdict *error) {
    if (self->next == UINT64_MAX) {
        *error = (struct core_verdict){.kind = CORE_VERDICT_RESOURCE_EXHAUSTED};
        return false;
    }
    uint64_t next = self->next + 1;
    struct core_data_capability_option old = self->resources.at[index].held.active;
    if (old.some) {
        struct core_fault fault;
        if (!retired_reserve_for(&self->retired, old.value.ticket, &fault)) {
            *error = (struct core_verdict){.kind = CORE_VERDICT_RESOURCE_EXHAUSTED};
            return false;
        }
    }
    struct capability_record_option old_record = {};
    if (old.some)
        old_record = (struct capability_record_option){true, old.value.record};
    struct capability_record_option record = {};
    if (!turn(context, old_record, &record, error))
        return false;
    if (old.some) {
        uint64_t ticket = old.value.ticket;
        u64_core_data_capability_core_data_target_pair_map_remove(&self->live, ticket, nullptr);
        retired_insert(&self->retired, ticket);
        PUSH(&self->cancelled, ticket);
        PUSH(&self->events.cancelled, ticket);
    }
    bool held = false;
    if (work.some && work.value.kind == CORE_DATA_WORK_HTTP) {
        struct http_work *http = &work.value.http;
        struct same_origin same = {self, index};
        struct slice_option tag = feeds_tag(&self->feeds, index, same_origin_as, &same);
        // The tag is sent only when the server may hold the ask: the timeout must leave room for it.
        if (tag.some && http->timeout.some && http->timeout.value < LIMIT_MS)
            tag = (struct slice_option){};
        if (tag.some) {
            held = true;
            EXTEND(&http->request.headers,
                   LIST_OF(struct slice_slice_pair_list,
                           (struct slice_slice_pair){TEXT("If-None-Match"), tag.value},
                           (struct slice_slice_pair){TEXT("Prefer"), WAIT}));
        }
    }
    struct core_data_capability_option cap = {};
    if (record.some)
        cap = (struct core_data_capability_option){true, {.ticket = self->next, .record = record.value}};
    self->resources.at[index].held.active = cap;
    if (!cap.some || !work.some) {
        feeds_let_go(&self->feeds, index, now);
        return true;
    }
    self->next = next;
    struct core_data_target target = {.kind = CORE_DATA_TARGET_RESOURCE, .resource = index};
    u64_core_data_capability_core_data_target_pair_map_put(
        &self->live, cap.value.ticket,
        (struct core_data_capability_core_data_target_pair){cap.value, target});
    data_push_work(self, cap.value, work.value, now);
    feeds_asked(&self->feeds, index, held, now);
    return true;
}

// book.rs:586-588
struct hearing_option data_feed_hearing(struct data *self, size_t index,
                                        struct u8_list_slice_option_pair_option answer, bool same) {
    return feeds_hearing(&self->feeds, index, answer, same);
}

// book.rs:591-593
struct size_option data_feed_held(struct data *self) {
    return feeds_held(&self->feeds);
}

// book.rs:596-598
bool data_feed_hides(struct data *self, size_t index, bool same) {
    return feeds_hides(&self->feeds, index, same);
}

// book.rs:601-611
void data_feed_heard(struct data *self, size_t index, struct heard heard, double now) {
    if (heard.kind == HEARD_ANSWER) {
        struct same_origin same = {self, index};
        feeds_answered(&self->feeds, index, same_origin_as, &same, now);
    }
    // Settling the reply can close the resource or ask it something else.
    const struct core_data_asked *held = &self->resources.at[index].held;
    if (held->asked.some && !held->active.some)
        feeds_heard(&self->feeds, index, heard, now);
}

// book.rs:614-617
bool data_show_feeds(struct data *self, bool hidden, bool focused, double now) {
    bool moved = feeds_set_hidden(&self->feeds, hidden, resource_active, self, now);
    return moved | feeds_set_focused(&self->feeds, focused, now);
}

// book.rs:621-626
struct core_data_capability_option data_time_out(struct data *self, uint64_t ticket, double now,
                                                 bool running) {
    struct core_data_capability_core_data_target_pair *live =
        u64_core_data_capability_core_data_target_pair_map_get(self->live, ticket);
    if (!live)
        return (struct core_data_capability_option){};
    struct core_data_capability cap = live->first;
    bool ends = timeouts_limits_ends(&self->limits, ticket, now, running);
    if (ends)
        PUSH(&self->cancelled, ticket);
    return ends ? (struct core_data_capability_option){true, cap} : (struct core_data_capability_option){};
}

// book.rs:628-634
void data_set_follow(struct data *self, size_t index, bool armed, double now) {
    struct mutation row = REPLACE(&self->mutations.at[index], mutation_default());
    row.follow = armed;
    data_install_row(self, index, row, now);
}

// book.rs:636-638
const struct plan_value *data_next_outcome(struct data *self, size_t index) {
    return mutation_next_outcome(&self->mutations.at[index]);
}

// book.rs:641-643
const struct plan_value *data_next_outcome_key(struct data *self, size_t index) {
    return mutation_next_outcome_key(&self->mutations.at[index]);
}

// book.rs:645-647
void data_book_finish_follow(struct data *self, size_t index, double now) {
    data_own_finish_follow(self, index, now);
}

// book.rs:649-661
bool data_defer(struct data *self, size_t index, bool deferred) {
    struct mutation *row = &self->mutations.at[index];
    if (row->deferred == deferred || (deferred && !row->armed.some))
        return false;
    row->deferred = deferred;
    due_deadlines_set(&self->due, index, deferred ? (struct u64_due_pair_option){} : row->armed);
    return true;
}

// book.rs:664-666
bool data_sending(struct data *self) {
    EACH (row, self->mutations) {
        if (row->active.count || row->waiting.count)
            return true;
    }
    return false;
}

// book.rs:668-674
size_t data_waiting(struct data *self, size_t index) {
    return self->mutations.at[index].waiting.count;
}

// book.rs:676-678
size_t data_binding(struct data *self, size_t index) {
    return self->resources.at[index].binding;
}

// book.rs:680-682
void data_bind(struct data *self, size_t index, size_t binding) {
    self->resources.at[index].binding = binding;
}

// book.rs:684-690
size_t data_cell(struct data *self, size_t index, enum resource_part part) {
    if (part >= RESOURCE_PART_HAS_MORE) {
        struct core_data_pages_pages *pages = resource_pages(&self->resources.at[index]);
        if (!pages)
            panic(TEXT("page cell"));
        return pages_cell(self->local_slots, self->resources.count, pages->ordinal, part);
    }
    return self->local_slots + index * 4 + part;
}

// book.rs:692-710
bool data_is_current(struct data *self, size_t index) {
    struct resource *row = &self->resources.at[index];
    struct core_data_pages_pages *pages = resource_pages(row);
    if (pages)
        return core_data_pages_pages_current(pages);
    struct family *family = resource_family(row);
    if (family)
        return members_live_current(&family->live);
    uint64_t *sequence = resource_stream(row);
    if (sequence && row->held.active.some)
        return *sequence != 0;
    return core_data_asked_is_current_asked(&row->held, row->context);
}

// book.rs:712-727
bool data_question_current(struct data *self, size_t index, const struct core_data_question *question) {
    struct resource *row = &self->resources.at[index];
    switch (question->kind) {
    case CORE_DATA_QUESTION_SAMPLE:
    case CORE_DATA_QUESTION_BAKED:
        return true;
    case CORE_DATA_QUESTION_CLOSE:
    case CORE_DATA_QUESTION_UNMOUNT:
        return false;
    case CORE_DATA_QUESTION_ASK:
        if (resource_stream(row))
            return false;
        if (question->ask.taken.some)
            return true;
        return core_data_asked_is_current(&row->held, question->ask.args, row->context);
    case CORE_DATA_QUESTION_FAMILY:
        return question->family.current;
    case CORE_DATA_QUESTION_PAGES:
        return question->pages.current;
    case CORE_DATA_QUESTION_REREAD:
        return core_data_asked_is_current(&row->held, question->reread, row->context);
    case CORE_DATA_QUESTION_REUSE:
        return core_data_asked_is_current(&row->held, question->reuse.args, row->context);
    case CORE_DATA_QUESTION_REJECTED:
        return core_data_asked_is_current(&row->held, question->rejected.args, row->context);
    }
    UNREACHABLE("question kind");
}

// book.rs:729-731
struct size_list data_book_failure_readers(struct data *self) {
    return self->failure_readers;
}

// book.rs:734-736
struct slice_option data_failure_message(struct data *self, size_t index) {
    if (index >= self->resources.count)
        return (struct slice_option){};
    return self->resources.at[index].held.failure;
}

// book.rs:738-747
const struct core_data_failure *data_cause(struct data *self, size_t resource,
                                           const struct core_data_question *question) {
    switch (question->kind) {
    case CORE_DATA_QUESTION_REJECTED:
        return &question->rejected.cause;
    case CORE_DATA_QUESTION_PAGES: {
        struct pages_change *change = list_change_get_pages_change(&question->pages);
        return change ? pages_change_cause(change) : nullptr;
    }
    case CORE_DATA_QUESTION_FAMILY: {
        struct family *family = resource_family(&self->resources.at[resource]);
        return family ? list_change_cause(&question->family, &family->live) : nullptr;
    }
    default:
        return nullptr;
    }
}

// The sample that a resource is asked with when the caller gives none (book.rs:760-781).
static struct plan_value_option resource_sample(struct data *self, const struct plan *plan, size_t index) {
    const struct resource *res = &self->resources.at[index];
    switch (res->sample.kind) {
    case SAMPLE_KIND_NONE:
    case SAMPLE_KIND_STREAM:
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
    case SAMPLE_KIND_SOCKET:
#endif
        return (struct plan_value_option){};
    case SAMPLE_KIND_VIEWPORT:
        if (!self->viewport)
            return (struct plan_value_option){};
        return self->viewport->project(plan, res->ty, &self->viewport->sample);
    case SAMPLE_KIND_TERMINAL_SURFACE:
        if (!self->terminal_surface)
            return (struct plan_value_option){};
        return self->terminal_surface->project(plan, res->ty, &self->terminal_surface->sample);
    case SAMPLE_KIND_HOST_FACT:
        if (!self->host_facts)
            return (struct plan_value_option){};
        return self->host_facts->project(plan, &plan->resources.at[index], &self->host_facts->sample);
    case SAMPLE_KIND_POLL:
        if (!self->polls)
            return (struct plan_value_option){};
        return (struct plan_value_option){true,
                                          plan_value_clone(&self->polls->entries.at[res->sample.poll].value)};
    case SAMPLE_KIND_ACCOUNT:
        if (!self->account)
            return (struct plan_value_option){};
        return plan_value_option_clone(self->account->cached);
    }
    UNREACHABLE("sample kind");
}

// book.rs:749-795
bool data_book_ask(struct data *self, size_t index, const struct plan *plan,
                   bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                               struct plan_value *out, struct trap *error),
                   struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior,
                   struct plan_value_option layout, struct core_data_question_option *out,
                   struct trap *error) {
    struct resource *res = &self->resources.at[index];
    struct plan_value_option sample = layout.some ? layout : resource_sample(self, plan, index);
    struct slice_option seal = {};
    if (self->account)
        seal = (struct slice_option){true, self->account->seal};
    struct core_data_question_option question = {};
    TRY(resource_ask(res, plan, run, scope, demand, prior, sample, seal, &question, error));
    // A clock change can reevaluate the arguments while the old ticket is settling.
    if (prior && prior->kind == CORE_DATA_QUESTION_REREAD && question.some
        && question.value.kind == CORE_DATA_QUESTION_REUSE)
        question.value = (struct core_data_question){.kind = CORE_DATA_QUESTION_REREAD,
                                                     .reread = question.value.reuse.args};
    *out = question;
    return true;
}

// book.rs:797-807
enum ticket_state data_state(struct data *self, struct core_data_capability cap) {
    if (data_own_target(self, cap).some)
        return TICKET_STATE_LIVE;
    if (retired_contains(&self->retired, cap.ticket))
        return TICKET_STATE_CANCELLED;
    if (cap.ticket > 0 && cap.ticket < self->next)
        return TICKET_STATE_CONSUMED;
    return TICKET_STATE_UNKNOWN;
}

// book.rs:810-812
struct core_data_target_option data_book_target(struct data *self, struct core_data_capability cap) {
    return data_own_target(self, cap);
}

// book.rs:814-821
bool data_is_http(struct data *self, struct core_data_target target) {
    if (target.kind == CORE_DATA_TARGET_MUTATION)
        return target.mutation.fetch.some;
    size_t index = target.kind == CORE_DATA_TARGET_RESOURCE ? target.resource : target.member.family;
    return self->resources.at[index].fetch.some;
}

// book.rs:824-826
struct plan_value_list_option data_resource_asked(struct data *self, size_t index) {
    if (index >= self->resources.count)
        return (struct plan_value_list_option){};
    return self->resources.at[index].held.asked;
}

// book.rs:829-836
uint32_t data_reply_type(struct data *self, const struct plan *plan, struct core_data_target target) {
    if (target.kind == CORE_DATA_TARGET_MUTATION)
        return plan->mutations.at[data_declaration(self, target.mutation.index)].ty;
    size_t index = target.kind == CORE_DATA_TARGET_RESOURCE ? target.resource : target.member.family;
    return self->resources.at[index].ty;
}

// book.rs:839-858
struct plan_value_core_data_failure_result data_decode(struct data *self, const struct plan *plan,
                                                       struct core_data_target target, struct u8_list body,
                                                       const struct plan_value *held) {
    struct plan_value_option value = {};
    if (target.kind == CORE_DATA_TARGET_MUTATION) {
        if (!target.mutation.fetch.some)
            return (struct plan_value_core_data_failure_result){.ok = false,
                                                                .error = core_data_failure_unspecified()};
        if (self->fetch_link.some)
            value = self->fetch_link.value.reply(
                plan, &plan->fetches.at[target.mutation.fetch.value],
                plan->mutations.at[data_declaration(self, target.mutation.index)].ty, body, nullptr);
    } else {
        size_t index = target.kind == CORE_DATA_TARGET_RESOURCE ? target.resource : target.member.family;
        struct core_data_failure failure;
        if (!resource_decode(&self->resources.at[index], plan, body, held, &value, &failure))
            return (struct plan_value_core_data_failure_result){.ok = false, .error = failure};
    }
    if (!value.some)
        return (struct plan_value_core_data_failure_result){
            .ok = false, .error = data_body_failure(self, plan, target, body)};
    return (struct plan_value_core_data_failure_result){.ok = true, .value = value.value};
}

// book.rs:860-879
struct core_data_question data_member_answer(struct data *self, size_t family, size_t id,
                                             struct plan_value_core_data_failure_result answer,
                                             struct core_data_question_option prior) {
    struct resource *res = &self->resources.at[family];
    struct family *f = resource_family(res);
    if (!f)
        panic(TEXT("live member"));
    struct land *land = nullptr;
    if (!prior.some)
        land = BOX(land_new(&f->live));
    else if (prior.value.kind == CORE_DATA_QUESTION_FAMILY) {
        land = list_change_get_land(&prior.value.family);
        if (!land)
            panic(TEXT("member reply"));
    } else
        UNREACHABLE("member answers precede reasks");
    land_add(land, &f->live, id, answer, res->context);
    return list_change_reply(land);
}
