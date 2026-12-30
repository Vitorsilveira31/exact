#ifndef EXACT_SELECTION_CONTRACT_TEST_STREAMS_H
#define EXACT_SELECTION_CONTRACT_TEST_STREAMS_H
#include "contract-test.h"

bool contract_test_stream_arm(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_stream_turn(struct contract_test *t, bool *changed, struct slice *error);
double contract_test_stream_due(const struct contract_test *t, double until);
bool contract_test_stream_finish(const struct contract_test *t, struct slice *error);
#endif
