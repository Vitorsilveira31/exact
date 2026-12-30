// engine/origin/src/served.rs. A served read and its replacement have distinct tickets.
#include "contract-test-collection-served.h"
#include "../core-fetch/core-fetch.h"

bool contract_test_served_prepare(struct test_collection *store, const struct collection_plan *collection,
                                  struct slice *error) {
    const struct collection_declaration *d = store->declaration;
    const struct plan *plan = &collection->plan;
    if (!d->served.some || d->served.value.source >= plan->fetches.count || d->sites.count) {
        *error = TEXT("the served collection requires a declared read-only source");
        return false;
    }
    const struct fetches_row *fetch = &plan->fetches.at[d->served.value.source];
    const struct sources_row *declared = plan_source(plan, fetch->source);
    struct slice name = plan_str(plan, declared->name);
    const struct types_row *row = plan_type(plan, declared->ty);
    if (row->kind != TYPE_KIND_LIST || !row->elem.some || row->elem.value != d->shape) {
        *error = format("collection {:?} is served by `{}`, which does not answer a list of the collection's rows; "
                        "serve it from a source declared `as shape {}[]`", d->name, name,
                        plan_str(plan, plan_type(plan, d->shape)->name));
        return false;
    }
    struct http_request request = {};
    struct core_data_failure why = {};
    if (!core_fetch_request(plan, fetch, (struct plan_value_list){}, (struct slice_option){}, &request, &why)) {
        *error = format("collection {:?} is served by `{}`, whose request cannot be sent; "
                        "a served collection's source names no kept secret in this slice", d->name, name);
        return false;
    }
    EACH (header, request.headers) {
        if (slice_equal_ignore_case(header->first, TEXT("Authorization"))) {
            *error = format("collection {:?}: remove the `{}` header from source `{}`", d->name, header->first, name);
            return false;
        }
    }
    store->served = NEW(struct test_served);
    *store->served = (struct test_served){.plan = plan, .paging = collection->paging, .fetch = fetch,
                                          .name = name, .ty = declared->ty, .first = request};
    return true;
}

static bool ask(struct contract_test *test, struct slice url, struct slice *error) {
    struct test_collection *store = test->collection;
    struct test_served *s = store->served;
    s->url = url;
    s->page++;
    s->ticket = ++store->ticket;
    struct api_work_data_capability work = {
        .capability.info.ticket = s->ticket, .target = store->declaration->name,
        .method = s->first.method, .url = url, .headers = s->first.headers, .body = s->first.body};
    return contract_test_served_fetch(test, work, error);
}

bool contract_test_served_start(struct contract_test *test, struct slice *error) {
    struct test_served *s = test->collection->served;
    s->page = 0;
    s->ready = false;
    s->seen = (struct slice_set){};
    s->staged = (struct plan_value_list){};
    s->next = (struct slice_option){};
    return ask(test, s->first.url, error);
}

bool contract_test_served_deliver(struct contract_test *test, uint64_t ticket, const struct api_reply *reply,
                                  struct slice *error) {
    struct test_collection *store = test->collection;
    const struct collection_declaration *d = store->declaration;
    struct test_served *s = store->served;
    if (!s->ticket || ticket != s->ticket) {
        *error = TEXT("the served collection has no outstanding request for this reply");
        return false;
    }
    s->ticket = 0;
    struct plan_value_list rows = {};
    struct plan_value failure = contract_test_served_decode(store, reply, &rows);
    struct u32_plan_value_pair_list writes = {};
    if (failure.option) {
        PUSH(&writes, {d->pending, {.kind = PLAN_VALUE_BOOL, .bool_ = false}});
        PUSH(&writes, {d->failure, failure});
        s->next = (struct slice_option){};
    } else {
        s->ready = true;
        s->staged = rows;
        if (!s->paging)
            PUSH(&writes, {d->current, {.kind = PLAN_VALUE_BOOL, .bool_ = false}});
    }
    return contract_test_collection_publish(test, ticket, writes, (struct slice_list){}, error);
}

bool contract_test_served_pump(struct contract_test *test, bool *changed, struct slice *error) {
    struct test_collection *store = test->collection;
    const struct collection_declaration *d = store->declaration;
    struct test_served *s = store->served;
    *changed = true;
    s->ready = false;
    // A reload keeps its previous complete load on screen until the last page.
    if (!s->loaded || !s->next.some)
        store->rows = s->staged;
    if (!s->next.some)
        s->loaded = true;
    if (!s->paging)
        TRY(contract_test_collection_publish(test, ++store->ticket, (struct u32_plan_value_pair_list){},
                                             (struct slice_list){}, error));
    struct u32_plan_value_pair_list writes = {};
    PUSH(&writes, {store->window, contract_test_window(store, store->rows)});
    PUSH(&writes, {d->current, {.kind = PLAN_VALUE_BOOL, .bool_ = true}});
    if (!s->next.some) {
        PUSH(&writes, {d->pending, {.kind = PLAN_VALUE_BOOL, .bool_ = false}});
        PUSH(&writes, {d->failure, {.kind = PLAN_VALUE_OPTION}});
    }
    TRY(contract_test_collection_publish(test, ++store->ticket, writes, (struct slice_list){}, error));
    if (s->next.some) {
        struct slice url = s->next.value;
        s->next = (struct slice_option){};
        return ask(test, url, error);
    }
    return true;
}
