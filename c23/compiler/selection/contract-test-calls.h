#ifndef EXACT_CONTRACT_TEST_CALLS_H
#define EXACT_CONTRACT_TEST_CALLS_H
#include "contract-test.h"

bool contract_test_check_calls(const struct plan *plan, struct test_steps_step_list steps, struct slice *error);
bool contract_test_call_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_call_pump(struct contract_test *t, bool *changed, struct slice *error);
void contract_test_call_finish(struct contract_test *t);
void contract_test_call_reload(struct contract_test *t);
void contract_test_script_actor_release(struct contract_test *t, uint64_t request, const struct api_reply *reply);
bool contract_test_actor_waiting(struct contract_test *t, uint64_t request);
void contract_test_retire_actor_reply(struct contract_test *t, struct test_send_reply *answer);
#endif
