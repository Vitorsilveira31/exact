// engine/carrier/src/lib.rs and data/seam/src/source.rs
#ifndef EXACT_APPS_SOURCE_H
#define EXACT_APPS_SOURCE_H

#include "../api/api.h"
#include "../plan/plan.h"
#include "../seam/seam.h"

typedef bool app_query(struct slice source, struct plan_value_list args, struct plan_value *out,
                       struct data_error *error);
struct u8_list_api_call_failure_result app_source_answer(app_query *query, struct slice source,
                                                         struct u8_list args);
#if EXACT_CALTRAIN
extern app_query caltrain_query;
#endif
#endif
