// engine/core-data/src/lib.rs
#include "core-data.h"

static bool resource_eval_args(struct resource *self, const struct plan *plan,
                               bool (*run)(struct core_eval_step_list, const struct plan *,
                                           struct core_eval_scope *, struct plan_value *out,
                                           struct trap *error),
                               struct core_eval_scope *scope, struct plan_value_x4 *stack,
                               struct plan_value_list *heap, struct plan_value_list *out, struct trap *error);
static struct plan_value_list core_data_take_items(size_t n, struct plan_value_x4 *stack,
                                                   struct plan_value_list heap);

static void push_u64_le(struct u8_list *out, uint64_t value) {
    for (int i = 0; i < 8; i++)
        PUSH(out, (uint8_t)(value >> (8 * i)));
}

// lib.rs:20-23
void core_data_push_bytes(struct u8_list *out, struct u8_list bytes) {
    push_u64_le(out, bytes.count);
    EXTEND(out, bytes);
}

// lib.rs:26-31
void core_data_push_opt_bytes(struct u8_list *out, struct u8_list_option bytes) {
    PUSH(out, (uint8_t)bytes.some);
    if (bytes.some)
        core_data_push_bytes(out, bytes.value);
}

// lib.rs:34-38
void core_data_push_ticket(struct u64_u64_map *ticket_map, uint64_t ticket, struct u8_list *out) {
    uint64_t next = ticket_map->count;
    bool fresh = false;
    uint64_t *mapped = u64_u64_map_entry(ticket_map, ticket, &fresh);
    if (fresh)
        *mapped = next;
    push_u64_le(out, *mapped);
}

// lib.rs:40-48
struct u8_list core_data_encode_list(struct plan_value_list args) {
    struct bytes_writer w = {};
    bytes_writer_u8(&w, 6);
    bytes_writer_u32(&w, args.count);
    EACH (v, args)
        plan_value_encode(v, &w);
    return bytes_writer_into_vec(w);
}

// lib.rs:54-57
// The bits grow in `retired_insert`, and the reservation only saves time: nothing to do here.
bool retired_reserve_for(struct retired *self, uint64_t max_ticket, struct core_fault *error) {
    (void)self;
    (void)max_ticket;
    (void)error;
    return true;
}

// lib.rs:58-64
void retired_insert(struct retired *self, uint64_t ticket) {
    size_t word = ticket >> 6;
    while (self->value.count <= word)
        PUSH(&self->value, (uint64_t)0);
    self->value.at[word] |= (uint64_t)1 << (ticket & 63);
}

// lib.rs:65-69
bool retired_contains(const struct retired *self, size_t ticket) {
    size_t word = ticket >> 6;
    return word < self->value.count && ((self->value.at[word] >> (ticket & 63)) & 1) != 0;
}

// lib.rs:125-127
struct core_data_failure core_data_failure_retired(void) {
    return (struct core_data_failure){{.kind = CORE_DATA_CAUSE_RETIRED}, false};
}

// lib.rs:129-131
struct core_data_failure core_data_failure_page_limit(void) {
    return (struct core_data_failure){{.kind = CORE_DATA_CAUSE_PAGE_LIMIT}, false};
}

// lib.rs:133-142
struct core_data_failure core_data_failure_new(struct slice code, struct slice message, struct slice reason) {
    struct plan_value detail = plan_value_str(reason);
    struct plan_value exposed = reason.length == 0 ? plan_value_str(code) : detail;
    struct plan_value fields =
        plan_value_record(LIST_OF(struct plan_value_list, exposed, plan_value_str(message), detail));
    struct core_data_cause cause = {.kind = CORE_DATA_CAUSE_REPORT, .report = fields};
    return (struct core_data_failure){cause, false};
}

// lib.rs:144-149
const struct plan_value *core_data_failure_report(const struct core_data_failure *self) {
    if (self->first.kind == CORE_DATA_CAUSE_REPORT)
        return &self->first.report;
    return nullptr;
}

// lib.rs:151-153
struct core_data_failure core_data_failure_unspecified(void) {
    return core_data_failure_new(TEXT("error"), TEXT("it failed"), TEXT(""));
}

// lib.rs:155-160
struct plan_value core_data_failure_option(const struct core_data_failure *cause) {
    const struct plan_value *report = cause ? core_data_failure_report(cause) : nullptr;
    if (!report)
        return (struct plan_value){.kind = PLAN_VALUE_OPTION};
    return plan_value_some(plan_value_clone(report));
}

// lib.rs:162-167
struct slice_option core_data_failure_message(const struct core_data_failure *self) {
    if (self->first.kind != CORE_DATA_CAUSE_REPORT || self->first.report.kind != PLAN_VALUE_RECORD
        || self->first.report.record.count < 2)
        return (struct slice_option){};
    return plan_value_as_str(&self->first.report.record.at[1]);
}

// lib.rs:188-190
uint64_t core_data_capability_ticket(const struct core_data_capability *self) {
    return self->ticket;
}

// lib.rs:191-193
struct capability_record core_data_capability_record(const struct core_data_capability *self) {
    return self->record;
}

// lib.rs:282-287
uint64_t *resource_stream(struct resource *self) {
    if (self->sample.kind == SAMPLE_KIND_STREAM)
        return &self->sample.stream;
    return nullptr;
}

// lib.rs:289-291
struct family *resource_family(struct resource *self) {
    return self->family.kind == ANY_FAMILY ? self->family.at : nullptr;
}

// lib.rs:292-294
struct family *resource_family_mut(struct resource *self) {
    return self->family.kind == ANY_FAMILY ? self->family.at : nullptr;
}

// lib.rs:296-320
bool resource_ask(struct resource *self, const struct plan *plan,
                  bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                              struct plan_value *out, struct trap *error),
                  struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior,
                  struct plan_value_option sample, struct slice_option seal,
                  struct core_data_question_option *out, struct trap *error) {
    struct core_data_pages_pages *pages = resource_pages(self);
    if (pages)
        return core_data_pages_pages_ask(pages, self, plan, run, scope, demand, prior, seal, out, error);
    bool force = demand == DEMAND_REFRESH;
    struct family *family = resource_family(self);
    if (family) {
        struct land *reply = prior && prior->kind == CORE_DATA_QUESTION_FAMILY
                                 ? list_change_get_land(&prior->family)
                                 : nullptr;
        return family_ask(family, self, plan, run, scope, force, reply, seal, out, error);
    }
    return resource_ask_one(self, &self->held, plan, run, scope, force, sample, seal, out, error);
}

// lib.rs:321-378
bool resource_ask_one(struct resource *self, const struct core_data_asked *held, const struct plan *plan,
                      bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                                  struct plan_value *out, struct trap *error),
                      struct core_eval_scope *scope, bool force, struct plan_value_option sample,
                      struct slice_option seal, struct core_data_question_option *out, struct trap *error) {
    if (self->gate.some) {
        struct plan_value value;
        struct trap cause;
        if (!run(self->gate.value, plan, scope, &value, &cause)) {
            *error = trap_asking(cause, (struct question_site){.kind = QUESTION_SITE_GATE});
            return false;
        }
        if (value.kind != PLAN_VALUE_BOOL || !value.bool_) {
            bool unmounted = false;
            if (self->mount.some) {
                struct plan_value mounted;
                if (!run(self->mount.value, plan, scope, &mounted, &cause)) {
                    *error = trap_asking(cause, (struct question_site){.kind = QUESTION_SITE_GATE});
                    return false;
                }
                unmounted = mounted.kind != PLAN_VALUE_BOOL || !mounted.bool_;
            }
            struct core_data_question question = {.kind = CORE_DATA_QUESTION_CLOSE};
            if (unmounted)
                question = (struct core_data_question){.kind = CORE_DATA_QUESTION_UNMOUNT,
                                                       .unmount = plan_value_clone(&self->placeholder)};
            *out = (struct core_data_question_option){unmounted ? !held->unmounted : !held->closed, question};
            return true;
        }
    }
    struct plan_value_x4 stack = {};
    struct plan_value_list heap = {};
    struct plan_value_list slice;
    TRY(resource_eval_args(self, plan, run, scope, &stack, &heap, &slice, error));
    if (sample.some) {
        *out = (struct core_data_question_option){
            force || !held->asked.some, {.kind = CORE_DATA_QUESTION_SAMPLE, .sample = sample.value}};
        return true;
    }
    if (!force && held->asked.some && plan_value_list_equal(held->asked.value, slice)) {
        *out = (struct core_data_question_option){};
        return true;
    }
    bool baked_hit = !force && !held->asked.some && self->baked.some
                     && plan_value_list_equal(self->baked.value.args, slice);
    struct plan_value_list args = core_data_take_items(self->args.count, &stack, heap);
    if (baked_hit) {
        struct plan_value value;
        struct plan_error refusal;
        if (plan_value_from_bytes(plan_bytes(plan, self->baked.value.bytes), &value, &refusal)
            && plan_value_conforms(&value, plan, self->ty)) {
            *out = (struct core_data_question_option){
                true, {.kind = CORE_DATA_QUESTION_BAKED, .baked = {args, value}}};
            return true;
        }
    }
    const struct http_request *in_flight = held->in_flight_http.some ? &held->in_flight_http.value : nullptr;
    *out = (struct core_data_question_option){
        true, resource_request(self, plan, args, in_flight, force || held->closed, seal)};
    return true;
}

// lib.rs:379-398
static bool resource_eval_args(struct resource *self, const struct plan *plan,
                               bool (*run)(struct core_eval_step_list, const struct plan *,
                                           struct core_eval_scope *, struct plan_value *out,
                                           struct trap *error),
                               struct core_eval_scope *scope, struct plan_value_x4 *stack,
                               struct plan_value_list *heap, struct plan_value_list *out,
                               struct trap *error) {
    uint32_t n = self->args.count;
    struct plan_value_list dst = {stack->at, n, 0};
    if (n > 4) {
        heap->count = 0;
        for (uint32_t i = 0; i < n; i++)
            PUSH(heap, (struct plan_value){PLAN_VALUE_UNIT});
        dst = *heap;
    }
    for (uint32_t i = 0; i < n; i++) {
        struct trap cause;
        if (!run(self->args.at[i], plan, scope, &dst.at[i], &cause)) {
            *error =
                trap_asking(cause, (struct question_site){.kind = QUESTION_SITE_ARGUMENT, .argument = i});
            return false;
        }
    }
    TRY(core_data_arguments(dst, (struct size_option){}, error));
    *out = dst;
    return true;
}

// lib.rs:399-403
bool resource_arguments(struct resource *self, const struct plan *plan,
                        bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                                    struct plan_value *out, struct trap *error),
                        struct core_eval_scope *scope, struct plan_value_list *out, struct trap *error) {
    struct plan_value_x4 stack = {};
    struct plan_value_list heap = {};
    struct plan_value_list values;
    TRY(resource_eval_args(self, plan, run, scope, &stack, &heap, &values, error));
    *out = core_data_take_items(self->args.count, &stack, heap);
    return true;
}

// lib.rs:420-433
// The cache rule of a request: a GET without a body, or a POST that reads a query no one can change.
static bool request_cacheable(const struct plan *plan, const struct fetches_row *row,
                              const struct http_request *request, struct plan_value_list args) {
    if (slice_is(request->method, "GET"))
        return request->body.count == 0;
    if (!slice_is(request->method, "POST"))
        return false;
    struct slice body = plan_str(plan, row->body);
    if (slice_is(body, "graphql"))
        return launch_set_is_readonly_graphql_document(plan_str(plan, row->document));
    if (!slice_is(body, "json"))
        return false;
    struct slice_slice_pair_list parts = plan_fetch_parts(plan, row->params);
    for (uint32_t i = 0; i < parts.count; i++) {
        if (!slice_is(parts.at[i].first, "query"))
            continue;
        if (i >= args.count)
            return false;
        struct slice_option query = plan_value_as_str(&args.at[i]);
        return query.some && launch_set_is_readonly_graphql_document(query.value);
    }
    return false;
}

// lib.rs:404-456
struct core_data_question resource_request(struct resource *self, const struct plan *plan,
                                           struct plan_value_list args, const struct http_request *in_flight,
                                           bool forced, struct slice_option seal) {
    struct core_data_work work;
    if (self->fetch.some) {
        const struct fetches_row *row = &self->fetch.value.first;
        const struct fetch_link *fetch = &self->fetch.value.second;
        struct http_request request;
        struct core_data_failure cause;
        if (!fetch->request(plan, row, args, seal, &request, &cause))
            return (struct core_data_question){.kind = CORE_DATA_QUESTION_REJECTED,
                                               .rejected = {args, cause}};
        if (!forced && in_flight && http_request_equal(in_flight, &request))
            return (struct core_data_question){.kind = CORE_DATA_QUESTION_REUSE, .reuse = {args}};
        bool cacheable = request_cacheable(plan, row, &request, args);
        work = (struct core_data_work){
            .kind = CORE_DATA_WORK_HTTP,
            .http = {self->name, request, forced, cacheable, plan_request_timeout(plan, row->source)}};
    } else {
        work =
            (struct core_data_work){.kind = CORE_DATA_WORK_CALL,
                                    .call = {forced, self->name, self->source, core_data_encode_list(args)}};
    }
    return (struct core_data_question){.kind = CORE_DATA_QUESTION_ASK, .ask = {args, work, {}}};
}

// lib.rs:458-472
bool resource_decode(struct resource *self, const struct plan *plan, struct u8_list body,
                     const struct plan_value *held, struct plan_value_option *out,
                     struct core_data_failure *error) {
    if (!self->fetch.some) {
        *error = core_data_failure_unspecified();
        return false;
    }
    const struct fetches_row *row = &self->fetch.value.first;
    const struct fetch_link *fetch = &self->fetch.value.second;
    struct core_data_pages_pages *pages = resource_pages(self);
    if (pages) {
        if (!fetch->page) {
            *error = core_data_failure_unspecified();
            return false;
        }
        struct plan_value_core_data_failure_result decoded =
            fetch->page(plan, row, self->ty, body, core_data_pages_pages_remaining(pages));
        if (!decoded.ok) {
            *error = decoded.error;
            return false;
        }
        *out = (struct plan_value_option){true, decoded.value};
        return true;
    }
    *out = fetch->reply(plan, row, self->ty, body, held);
    return true;
}

// lib.rs:475-485
static struct plan_value_list core_data_take_items(size_t n, struct plan_value_x4 *stack,
                                                   struct plan_value_list heap) {
    if (n > 4)
        return heap;
    struct plan_value_list items = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&items, REPLACE(&stack->at[i], (struct plan_value){PLAN_VALUE_UNIT}));
    return items;
}

// lib.rs:487-492
bool core_data_arguments(struct plan_value_list args, struct size_option pc, struct trap *error) {
    for (uint32_t i = 0; i < args.count; i++) {
        if (!core_data_finite(&args.at[i])) {
            *error =
                (struct trap){.kind = TRAP_NON_FINITE_SOURCE_ARGUMENT, .non_finite_source_argument = {pc, i}};
            return false;
        }
    }
    return true;
}

// lib.rs:495-502
bool core_data_finite(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return isfinite(value->number);
    case PLAN_VALUE_OPTION:
        return !value->option || core_data_finite(value->option);
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        struct plan_value_list items = value->kind == PLAN_VALUE_LIST ? value->list : value->record;
        EACH (item, items)
            if (!core_data_finite(item))
                return false;
        return true;
    }
    default:
        return true;
    }
}

// lib.rs:509-518
size_t core_data_cell(const struct plan *plan, size_t resource, enum resource_part part) {
    if ((size_t)part >= 4) {
        size_t low = 0, high = plan->resource_pages.count;
        while (low < high) {
            size_t mid = low + (high - low) / 2;
            size_t found = plan->resource_pages.at[mid].resource;
            if (found == resource)
                return pages_cell(plan->slots.count, plan->resources.count, mid, part);
            if (found < resource)
                low = mid + 1;
            else
                high = mid;
        }
        UNREACHABLE("tail predicate on a paginated resource");
    }
    return plan->slots.count + resource * 4 + part;
}

// lib.rs:531-533
struct land *list_change_get_land(const struct list_change *self) {
    return self->payload.kind == ANY_LAND ? self->payload.at : nullptr;
}

// lib.rs:531-533
struct members_edit *list_change_get_members_edit(const struct list_change *self) {
    return self->payload.kind == ANY_MEMBERS_EDIT ? self->payload.at : nullptr;
}

// lib.rs:531-533
struct pages_change *list_change_get_pages_change(const struct list_change *self) {
    return self->payload.kind == ANY_PAGES_CHANGE ? self->payload.at : nullptr;
}

// lib.rs:576-583
bool core_data_question_pending(const struct core_data_question *self) {
    switch (self->kind) {
    case CORE_DATA_QUESTION_FAMILY:
        return self->family.pending;
    case CORE_DATA_QUESTION_PAGES:
        return self->pages.pending;
    case CORE_DATA_QUESTION_REREAD:
    case CORE_DATA_QUESTION_ASK:
    case CORE_DATA_QUESTION_REUSE:
        return true;
    default:
        return false;
    }
}

// lib.rs:585-590
bool core_data_question_failed(const struct core_data_question *self) {
    switch (self->kind) {
    case CORE_DATA_QUESTION_FAMILY:
        return self->family.failed;
    case CORE_DATA_QUESTION_PAGES:
        return self->pages.failed;
    case CORE_DATA_QUESTION_REJECTED:
        return true;
    default:
        return false;
    }
}

// lib.rs:591-596
bool core_data_question_list_changed(const struct core_data_question *self) {
    switch (self->kind) {
    case CORE_DATA_QUESTION_FAMILY:
        return self->family.changed;
    case CORE_DATA_QUESTION_PAGES:
        return self->pages.changed;
    default:
        return false;
    }
}

// lib.rs:612-622
void core_data_samples_core_data_terminal_surface_sample_callback_register(
    struct core_data_samples_core_data_terminal_surface_sample_callback **slot, size_t index,
    struct core_data_terminal_surface_sample sample,
    struct plan_value_option (*project)(const struct plan *, uint32_t,
                                        const struct core_data_terminal_surface_sample *)) {
    if (!*slot) {
        *slot = NEW(struct core_data_samples_core_data_terminal_surface_sample_callback);
        (*slot)->sample = sample;
        (*slot)->project = project;
    }
    PUSH(&(*slot)->rows, index);
}

// lib.rs:612-622
void core_data_samples_core_data_viewport_sample_callback_register(
    struct core_data_samples_core_data_viewport_sample_callback **slot, size_t index,
    struct core_data_viewport_sample sample,
    struct plan_value_option (*project)(const struct plan *, uint32_t,
                                        const struct core_data_viewport_sample *)) {
    if (!*slot) {
        *slot = NEW(struct core_data_samples_core_data_viewport_sample_callback);
        (*slot)->sample = sample;
        (*slot)->project = project;
    }
    PUSH(&(*slot)->rows, index);
}

// lib.rs:612-622
void core_data_samples_host_facts_callback_register(
    struct core_data_samples_host_facts_callback **slot, size_t index, struct host_facts sample,
    struct plan_value_option (*project)(const struct plan *, const struct resources_row *,
                                        const struct host_facts *)) {
    if (!*slot) {
        *slot = NEW(struct core_data_samples_host_facts_callback);
        (*slot)->sample = sample;
        (*slot)->project = project;
    }
    PUSH(&(*slot)->rows, index);
}

// lib.rs:688-699
struct account_state account_state_fresh(void) {
    uint64_t first = random_u64();
    uint64_t second = random_u64();
    return (struct account_state){.seal = format("{:016x}{:016x}", first, second)};
}

// lib.rs:735-745
bool core_data_prepared_issue(struct core_data_prepared *self, struct core_turn *turn,
                              struct core_data_capability *out, struct core_fault *error) {
    struct capability_record record;
    TRY(core_turn_issue_work(turn, &record, error));
    *out = (struct core_data_capability){self->next, record};
    if (self->next == UINT64_MAX) {
        *error = (struct core_fault){.kind = CORE_FAULT_RESOURCE_EXHAUSTED};
        return false;
    }
    self->next++;
    return true;
}

// lib.rs:747-753
// A ticket fits in `usize` on this target and the list grows on push, so only the cancel is left.
bool core_data_prepared_retire(struct core_data_prepared *self, struct core_turn *turn,
                               struct core_data_capability cap, struct core_fault *error) {
    TRY(core_turn_cancel_work(turn, cap.record, error));
    PUSH(&self->cancelled, cap.ticket);
    return true;
}

// lib.rs:767-776
struct plan_value_list_core_data_work_pair_option data_reread(struct data *self, const struct plan *plan,
                                                              size_t index, struct plan_value_list args) {
    struct slice_option seal = data_account_seal(self);
    struct core_data_question question =
        resource_request(&self->resources.at[index], plan, args, nullptr, true, seal);
    if (question.kind != CORE_DATA_QUESTION_ASK)
        return (struct plan_value_list_core_data_work_pair_option){};
    return (struct plan_value_list_core_data_work_pair_option){true, {question.ask.args, question.ask.work}};
}
