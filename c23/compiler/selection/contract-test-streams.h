#ifndef EXACT_SELECTION_CONTRACT_TEST_STREAMS_H
#define EXACT_SELECTION_CONTRACT_TEST_STREAMS_H
#include "contract-test.h"

bool contract_test_stream_arm(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_local_stream(const struct plan *plan, struct slice source);
uint32_t contract_test_stream_subscription_count(const struct contract_test *t, struct slice source);
bool contract_test_stream_module_call(struct contract_test *t, const struct api_call_data_capability *call,
                                      struct slice *error);
bool contract_test_stream_turn(struct contract_test *t, bool *changed, struct slice *error);
double contract_test_stream_due(const struct contract_test *t, double until);
bool contract_test_stream_finish(const struct contract_test *t, struct slice *error);
#endif
