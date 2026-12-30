#ifndef EXACT_SELECTION_CONTRACT_TEST_COLLECTION_SERVED_H
#define EXACT_SELECTION_CONTRACT_TEST_COLLECTION_SERVED_H
#include "contract-test-collection.h"

struct test_served {
    const struct plan *plan;
    const struct paging *paging;
    const struct fetches_row *fetch;
    struct slice name;
    uint32_t ty;
    struct http_request first;
    struct slice url;
    struct slice_option next;
    struct slice_set seen;
    uint64_t ticket;
    uint32_t page;
    bool ready, loaded;
    struct plan_value_list staged;
};

bool contract_test_served_prepare(struct test_collection *store, const struct collection_plan *collection,
                                  struct slice *error);
bool contract_test_served_start(struct contract_test *test, struct slice *error);
bool contract_test_served_deliver(struct contract_test *test, uint64_t ticket, const struct api_reply *reply,
                                  struct slice *error);
bool contract_test_served_pump(struct contract_test *test, bool *changed, struct slice *error);
bool contract_test_served_fetch(struct contract_test *test, struct api_work_data_capability work, struct slice *error);
bool contract_test_collection_publish(struct contract_test *test, uint64_t ticket, struct u32_plan_value_pair_list writes,
                                      struct slice_list journal, struct slice *error);
struct plan_value contract_test_served_decode(struct test_collection *store, const struct api_reply *reply,
                                              struct plan_value_list *rows);
struct plan_value contract_test_page_next(struct test_served *source, const struct api_reply *reply,
                                         const struct json *root);
const struct json *contract_test_pointer(const struct json *root, struct slice path);
struct plan_value contract_test_page_failure(struct test_served *source, struct slice reason, struct slice message);
#endif
