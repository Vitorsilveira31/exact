#ifndef EXACT_CONTRACT_TEST_RECORD_H
#define EXACT_CONTRACT_TEST_RECORD_H
#include "contract-test.h"

void contract_test_between(struct contract_test *t, struct slice operation);
void contract_test_observe_delivery(struct contract_test *t, struct slice target,
                                    enum verdict verdict, bool arranged);
void contract_test_observe_refusals(struct contract_test *t);
void contract_test_observe_failure(struct contract_test *t, struct slice target, bool arranged);
struct slice contract_test_import_fetch(struct slice message);
void contract_test_delivery(struct contract_test *t, uint32_t first, struct slice input, struct slice replay);
struct slice contract_test_failure_debug(const struct api_reply *reply, struct slice kind);
void contract_test_response(struct contract_test *t, uint32_t first, uint64_t ticket,
                            const struct api_reply *reply, struct slice failure);
void contract_test_record_hit(struct contract_test *t, const struct api_work_data_capability *work,
                               const struct api_reply *reply);
void contract_test_called(struct contract_test *t, uint32_t first, uint64_t ticket, const struct api_reply *reply,
                          struct slice kind);
void contract_test_record(struct contract_test *t, struct contract_test_result *result);
#endif
