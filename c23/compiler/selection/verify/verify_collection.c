// session/verify/src/lib.rs and session/test-driver/src/collection.rs
#include "verify_collection.h"
#include "../../core-engine/development-state.h"
#include "../../core-plan/admit.h"

// Included in the verifier translation unit after prepare_verify_links and
// contract_test_measure. The in-memory fixture is isolated to this replay.
bool verify_collection_engine_new(const struct compiled_collection *source, struct slice app,
                                  bool offline_images, struct verify_collection_engine **out,
                                  struct slice *error) {
    if (!source || !out || !error) {
        if (error)
            *error = TEXT("missing collection source, output, or error destination");
        return false;
    }
    *out = nullptr;
    struct plan *plan = nullptr;
    struct test_collection *collection = nullptr;
    TRY(contract_test_collection_prepare(source, &collection, &plan, error));

    struct verify_collection_engine *made = NEW(struct verify_collection_engine);
    *made = (struct verify_collection_engine){
        .engine = NEW(struct core_engine_core_engine),
        .plan = plan,
        .collection = collection,
    };
    struct source_map *map = NEW(struct source_map);
    *map = source->map;
    made->test = (struct contract_test){
        .collection = collection,
        .engine = made->engine,
        .plan = plan,
        .map = map,
    };

    struct core_plan_links links = {};
    TRY(prepare_verify_links(plan, map, offline_images, &links, error));
    if (source->plan.account.some && links.data) {
        struct source_links *account_links = NEW(struct source_links);
        *account_links = source_links_with_accounts(links.data);
        links.data = account_links;
    }
    struct api_viewport viewport = {390, 844, 17};
    struct styled_platform platform = {
        .measure = contract_test_measure,
        .measure_field = contract_test_measure,
        .measure_bare_field = contract_test_measure,
        .measure_single_line_field = contract_test_measure,
    };
    struct host_inputs host = {viewport, BOX(platform), METRICS_COLUMN_WEB};
    if (links.style_column.some)
        host.column = links.style_column.value;
    if (!core_engine_core_engine_product_with(
            (struct plan_input){.plan = plan}, session_digest(0, app) >> 1 | 1, host, links,
            boot_admitted_new, nullptr, made->engine, error))
        return false;
    struct locations *locations = NEW(struct locations);
    struct u8_list encoded = plan_encode(plan);
    if (!dev_locations_read(map, encoded, locations, error))
        return false;
    struct dev_state dev = dev_state_new(locations, viewport);
    dev.map = map;
    dev.directory = app;
    TRY(dev_install_state(made->engine, &dev, false, (struct unlaid_list){}, error));
    *out = made;
    return true;
}

bool verify_collection_engine_open(struct verify_collection_engine *self, struct slice url,
                                   struct slice *error) {
    if (!self || !self->engine || !error) {
        if (error)
            *error = TEXT("missing collection engine or error destination");
        return false;
    }
    if (self->opened) {
        *error = TEXT("the collection replay was opened more than once");
        return false;
    }
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(self->engine, url, &opened, &refusal)) {
        *error = model_refusal_text(&refusal);
        return false;
    }
    TRY(contract_test_collection_open(&self->test, error));
    TRY(verify_collection_engine_pump(self, error));
    self->opened = true;
    return true;
}

bool verify_collection_engine_pump(struct verify_collection_engine *self, struct slice *error) {
    if (!self || !error) {
        if (error)
            *error = TEXT("missing collection fixture or error destination");
        return false;
    }
    // This drains the synchronous in-memory fixture only; it is not a writer inbox or timeout.
    for (uint32_t turn = 0; turn < 65536; turn++) {
        bool changed = false;
        if (!contract_test_collection_pump(&self->test, &changed, error))
            return false;
        if (!changed)
            return true;
    }
    *error = TEXT("The collection did not settle");
    return false;
}
