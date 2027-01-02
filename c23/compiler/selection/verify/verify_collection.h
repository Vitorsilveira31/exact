// session/verify/src/lib.rs and session/test-driver/src/collection.rs.
#ifndef EXACT_SELECTION_VERIFY_COLLECTION_H
#define EXACT_SELECTION_VERIFY_COLLECTION_H
#include "../contract-test-collection.h"

// One instance and in-memory fixture are created per replay. This adapter processes the
// fixture synchronously; it does not own a durable store or an asynchronous writer inbox.
struct verify_collection_engine {
    // The session arena owns engine storage; test.engine aliases this pointer.
    struct core_engine_core_engine *engine;
    struct contract_test test;
    struct plan *plan;
    struct test_collection *collection;
    bool opened;
};

bool verify_collection_engine_new(const struct compiled_collection *source, struct slice app,
                                  struct core_plan_links links, struct verify_collection_engine **out,
                                  struct slice *error);
bool verify_collection_engine_open(struct verify_collection_engine *self, struct slice url,
                                   struct slice *error);
bool verify_collection_engine_pump(struct verify_collection_engine *self, struct slice *error);
#endif
