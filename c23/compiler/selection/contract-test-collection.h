#ifndef EXACT_SELECTION_CONTRACT_TEST_COLLECTION_H
#define EXACT_SELECTION_CONTRACT_TEST_COLLECTION_H
#include "contract-test.h"
#include "../origin-state/origin-state.h"

struct test_collection {
    struct test_served *served;
    const struct collection_declaration *declaration;
    struct core_eval_step_list *arguments;
    uint32_t window, limit, key;
    uint64_t ticket;
    struct fold_order order;
    bool projected, stamp, account;
    struct plan_value_list rows, staged, preview;
    struct origin_state_named_list named, pending;
    uint32_t points;
    struct slice reason, message;
    bool posted;
};

bool contract_test_collection_prepare(const struct compiled_collection *source, struct test_collection **out,
                                      struct plan **plan, struct slice *error);
bool contract_test_collection_open(struct contract_test *test, struct slice *error);
bool contract_test_collection_pump(struct contract_test *test, bool *changed, struct slice *error);
struct action_hook contract_test_collection_hook(struct test_collection *store);
struct plan_value contract_test_window(struct test_collection *store, struct plan_value_list rows);
#endif
