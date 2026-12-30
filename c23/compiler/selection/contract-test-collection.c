// engine/origin/src/lib.rs and engine/origin-state/src/answers.rs
#include "contract-test-collection-served.h"
#include "contract-test-record.h"
#include "../base/file.h"
#include "../driver/driver.h"

static bool identity(const struct compiled_collection *source, struct slice *error) {
    struct slice expected = source->plan.plan.app_id;
    struct slice name = source->plan.declaration.name;
    struct slice path = path_join(source->directory, TEXT("app.json"));
    struct json id = {};
    if (path_is_file(path)) {
        struct file_error problem;
        struct slice text;
        if (!file_read_text(path, &text, &problem)) {
            *error = problem.text;
            return false;
        }
        struct json json;
        TRY(json_parse(text, &json, error));
        struct json app = json_member(&json, TEXT("app"));
        id = json_member(&app, TEXT("id"));
    }
    if (id.kind != JSON_STRING || !id.string.length || !expected.length) {
        *error = format("the collection `{}` is kept under the app's id; state `id` in app.json", name);
        return false;
    }
    if (!slice_equal(id.string, expected)) {
        struct slice generated = path_join(source->directory, TEXT(".shells/app.json"));
        *error = format("the collection `{}` is kept under the app's id, and app.json states `{}` where the "
                        "compile read `{}` from `{}`: make both state one id", name, id.string, expected,
                        path_is_file(generated) ? generated : path);
        return false;
    }
    return true;
}

static uint32_t window_type(struct plan *plan, uint32_t shape) {
    for (uint32_t i = 0; i < plan->types.count; i++) {
        const struct types_row *ty = plan_type(plan, i);
        if (ty->kind == TYPE_KIND_LIST && ty->elem.some && ty->elem.value == shape
            && !plan_list_maximum(plan, i).some)
            return i;
    }
    uint32_t id = plan->types.count;
    if (plan->list_maxima.count) {
        while (plan->list_maxima.count <= id)
            PUSH(&plan->list_maxima, {0});
    }
    struct str_id name = plan_type(plan, shape)->name;
    PUSH(&plan->types, {.kind = TYPE_KIND_LIST, .elem = {true, shape}, .name = name});
    return id;
}

static uint32_t feed_window(struct plan *plan, const struct collection_declaration *d) {
    uint32_t list = window_type(plan, d->shape);
    struct plan_code *subject = &plan->regions.at[d->region].subject;
    struct str_id name = {plan->strings.count};
    PUSH(&plan->strings, d->name);
    uint32_t slot = plan->slots.count;
    PUSH(&plan->slots, {.name = name, .ty = list, .init = *subject});
    struct u8_list *code = plan_code_mut(plan);
    *subject = (struct plan_code){.offset = code->count, .len = 6};
    PUSH(code, OPCODE_LOAD_SLOT);
    for (unsigned shift = 0; shift < 32; shift += 8)
        PUSH(code, (uint8_t)(slot >> shift));
    PUSH(code, OPCODE_RETURN);
    return slot;
}

// plan/src/collection.rs::notebook_write_stamps
static bool stamps(const struct collection_plan *collection) {
    const struct collection_declaration *d = &collection->declaration;
    const struct plan *plan = &collection->plan;
    if (!collection->projected.some || !collection->projected.value.second
        || !slice_is(plan->app_id, "com.exact.notebook") || !slice_is(d->name, "notes")
        || !d->sites.count)
        return false;
    const struct fields_row *field = plan_field(plan, collection->projected.value.first);
    if (!slice_is(plan_str(plan, field->name), "updatedAt") || plan_type(plan, field->ty)->kind != TYPE_KIND_NUMBER)
        return false;
    EACH (site, d->sites)
        if (site->operation != COLLECTION_OPERATION_ADD && site->operation != COLLECTION_OPERATION_PUT)
            return false;
    EACH (resource, plan->resources)
        if (slice_is(plan_str(plan, resource->source), "exactTime"))
            return true;
    return false;
}

bool contract_test_collection_prepare(const struct compiled_collection *source, struct test_collection **out,
                                      struct plan **plan, struct slice *error) {
    TRY(identity(source, error));
    const struct collection_plan *collection = &source->plan;
    const struct collection_declaration *d = &collection->declaration;
    if (d->authority != ORIGIN && d->authority != SERVED) {
        *error = TEXT("the test runner requires an origin or served collection");
        return false;
    }
    if (collection->account.some && collection->account.value.policy != ACCOUNT_POLICY_KEEP_SEALED) {
        *error = TEXT("the test runner requires keep-sealed for an account partition");
        return false;
    }
    if (!collection->account.some) {
        struct slice_option call = plan_account_call(&collection->plan);
        if (call.some) {
            *error = format("the collection `{}` uses `{}`. Declare `partition account keep-sealed` and "
                            "select a host with account support.", d->name, call.value);
            return false;
        }
    }
    if (!collection->projected.some && !collection_declaration_is_in_served_order(d)
        && (d->order.count != 1 || d->order.at[0] != KEY_ASCENDING)) {
        *error = TEXT("the test runner cannot read this collection's order");
        return false;
    }
    // Each test has one isolated fixture account. Only its reloads share the rows.
    *plan = BOX(plan_clone(&collection->plan));
    struct test_collection *store = NEW(struct test_collection);
    store->declaration = d;
    store->account = collection->account.some;
    store->key = d->key - plan_type(*plan, d->shape)->fields.start;
    if (d->authority == SERVED)
        TRY(contract_test_served_prepare(store, collection, error));
    if (collection->projected.some) {
        store->projected = true;
        store->order.index = collection->projected.value.first - plan_type(*plan, d->shape)->fields.start;
        store->order.descending = collection->projected.value.second;
        store->stamp = stamps(collection);
    }
    store->window = feed_window(*plan, d);
    store->arguments = allocate(sizeof(*store->arguments) * d->sites.count);
    for (uint32_t i = 0; i < d->sites.count; i++)
        TRY(steps_lower(plan_code_at(*plan, d->sites.at[i].argument), &store->arguments[i], error));
    *out = store;
    return true;
}

static int compare_projection(void *context, const void *a, const void *b) {
    const struct fold_order *order = context;
    const struct plan_value *left = a, *right = b;
    const struct plan_value *x = &left->record.at[order->index], *y = &right->record.at[order->index];
    int cmp = x->kind == PLAN_VALUE_NUMBER
        ? (x->number > y->number) - (x->number < y->number)
        : slice_order(&x->str, &y->str);
    return order->descending ? -cmp : cmp;
}

struct plan_value contract_test_window(struct test_collection *store, struct plan_value_list rows) {
    // The stable sort keeps key order when two projected values compare equal.
    if (store->projected) {
        rows = COPY(rows);
        SORT_WITH(&rows, compare_projection, &store->order);
    }
    if (rows.count > store->limit)
        rows.count = store->limit;
    return plan_value_list(store->projected ? rows : COPY(rows));
}

// An origin answer settles through the session even when it changes no slots.
// Only an answer actually applied to the session contributes a delivery.
bool contract_test_collection_publish(struct contract_test *test, uint64_t ticket,
                                      struct u32_plan_value_pair_list writes, struct slice_list journal,
                                      struct slice *error) {
    struct core_engine_core_engine *engine = test->engine;
    uint32_t first = engine->log.turns.count;
    core_engine_core_engine_start_password_turn(engine);
    struct u32_list changed = {};
    struct action_fault_u32_event_error_trap fault = {};
    if (!state_session_write_slots(&engine->session.value, writes, journal, &changed, &fault)) {
        *error = TEXT("the session refused the collection reply");
        return false;
    }
    core_engine_core_engine_sample_passwords(engine);
    struct window_commit windows = core_engine_core_engine_project_changes(engine, changed, false);
    struct api_write_list recorded = {};
    core_engine_core_engine_append_writes(engine, changed, &recorded);
    struct api_cause cause = {.kind = API_CAUSE_DELIVER, .deliver = ticket};
    core_engine_core_engine_record(engine, cause, VERDICT_ACCEPTED, recorded);
    core_engine_core_engine_apply_changes(engine, windows);
    contract_test_delivery(test, first, TEXT("reply absent"), format("Deliver({}, None)", ticket));
    return true;
}

static bool publish(struct contract_test *test, struct u32_plan_value_pair_list writes,
                    struct slice_list journal, struct slice *error) {
    return contract_test_collection_publish(test, ++test->collection->ticket, writes, journal, error);
}

static uint32_t window_limit(struct contract_test *test) {
    double height = core_engine_core_engine_viewport_sample(test->engine).height;
    double rows = ceil(fmax(height, 0) / test->collection->declaration->pitch);
    return (uint32_t)fmin(rows + 128, 256);
}

static bool read_window(struct contract_test *test, bool initial, struct slice *error) {
    struct test_collection *store = test->collection;
    const struct collection_declaration *d = store->declaration;
    struct u32_plan_value_pair_list writes = {};
    PUSH(&writes, {store->window, contract_test_window(store, store->rows)});
    if (initial && !store->served) {
        PUSH(&writes, {d->pending, {.kind = PLAN_VALUE_BOOL, .bool_ = false}});
        PUSH(&writes, {d->failure, {.kind = PLAN_VALUE_OPTION}});
    }
    if (initial && (!store->served || !store->served->ready || store->served->paging)) {
        PUSH(&writes, {d->current, {.kind = PLAN_VALUE_BOOL, .bool_ = true}});
    }
    return publish(test, writes, (struct slice_list){}, error);
}

bool contract_test_collection_open(struct contract_test *test, struct slice *error) {
    struct test_collection *store = test->collection;
    if (!store)
        return true;
    struct state_session_option *session = &test->engine->session;
    struct state_state *state = session->some ? mounted_state_as_mut(&session->value.state) : nullptr;
    if (!state) {
        *error = TEXT("the collection requires a mounted session");
        return false;
    }
    state->action_hook = BOX(contract_test_collection_hook(store));
    store->ticket = UINT64_C(1) << 48;
    store->limit = window_limit(test);
    if (store->served)
        TRY(contract_test_served_start(test, error));
    TRY(publish(test, (struct u32_plan_value_pair_list){}, (struct slice_list){}, error));
    return read_window(test, true, error);
}

bool contract_test_collection_pump(struct contract_test *test, bool *changed, struct slice *error) {
    struct test_collection *store = test->collection;
    if (!store || !store->ticket)
        return true;
    uint32_t previous = store->limit;
    store->limit = window_limit(test);
    if (store->served && store->served->ready)
        return contract_test_served_pump(test, changed, error);
    if (!store->posted) {
        if (previous == store->limit || (previous >= store->rows.count && store->limit >= store->rows.count))
            return true;
    } else {
        store->posted = false;
        struct u32_plan_value_pair_list writes = {};
        struct slice_list journal = {};
        bool refused = store->reason.length != 0;
        if (refused) {
            PUSH(&writes, {store->window, contract_test_window(store, store->rows)});
            if (!store->pending.count)
                PUSH(&journal, format("write to {} refused ({}): {}", store->declaration->name,
                                      store->reason, store->message));
        }
        EACH (named, store->pending) {
            PUSH(&writes, {named->pending, {.kind = PLAN_VALUE_BOOL, .bool_ = false}});
            if (refused) {
                struct plan_value_list fields = LIST_OF(struct plan_value_list,
                    plan_value_str(TEXT("collection-edit")), plan_value_str(store->message),
                    plan_value_str(store->reason));
                PUSH(&writes, {named->result, {.kind = PLAN_VALUE_OPTION, .option = BOX(plan_value_record(fields))}});
            }
        }
        store->pending = (struct origin_state_named_list){};
        store->reason = store->message = (struct slice){};
        TRY(publish(test, writes, journal, error));
        if (refused) {
            *changed = true;
            return true;
        }
    }
    *changed = true;
    return read_window(test, false, error);
}
