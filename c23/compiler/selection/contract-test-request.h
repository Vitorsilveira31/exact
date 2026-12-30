#ifndef EXACT_SELECTION_CONTRACT_TEST_REQUEST_H
#define EXACT_SELECTION_CONTRACT_TEST_REQUEST_H
#include "../base/common.h"

bool contract_test_request_body(struct slice text, struct json *out, bool *unsupported, struct slice *error);
#endif
