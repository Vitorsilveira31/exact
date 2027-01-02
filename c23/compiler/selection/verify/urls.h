// session/verify/src/urls.rs (LLP 1172 P10).
#ifndef EXACT_SELECTION_VERIFY_URLS_H
#define EXACT_SELECTION_VERIFY_URLS_H
#include "../../base/common.h"
#include "../../plan/plan.h"
#include "../../route/route.h"

struct verify_url_param {
    struct slice name, value;
};
struct verify_url_visit {
    size_t stack_index;
    struct slice name;
    struct verify_url_param *params;
    uint32_t param_count;
};
struct verify_url_location {
    struct slice url, tab;
    size_t tab_index;
    struct verify_url_visit *parents;
    bool *parent_present;
    uint32_t parent_count;
    struct verify_url_visit leaf;
    struct verify_url_param *query;
    uint32_t query_count;
};
struct verify_url_difference {
    struct slice assertion_path;
    struct slice expected;
    bool has_assertion;
};

enum verify_url_claim_kind : uint8_t {
    VERIFY_URL_HELD,
    VERIFY_URL_REFUTED,
    VERIFY_URL_UNKNOWN,
};
struct verify_url_claim {
    enum verify_url_claim_kind kind;
    uint32_t reached, checked;
    uint64_t state_key;
    struct slice detail;
    struct slice assertion_path, expected;
    struct slice replay_inputs, replay_checkpoint;
    struct slice test_contract;
};

bool verify_url_location_make(const struct plan *plan, const struct router *router,
                              struct slice url, struct verify_url_location *out,
                              struct slice *error);
bool verify_url_location_equal(const struct verify_url_location *left,
                               const struct verify_url_location *right);
bool verify_url_location_difference(const struct verify_url_location *live,
                                    const struct verify_url_location *cold,
                                    struct slice router_slot,
                                    struct verify_url_difference *out);

struct verify_url_engine_ops {
    bool (*make)(void *context, void **engine, struct slice *error);
    bool (*open)(void *context, void *engine, struct slice url, struct slice *error);
    bool (*url)(void *context, void *engine, struct slice *url, struct slice *error);
    bool (*state)(void *context, void *engine, struct slice slot,
                  const struct plan **value_plan, const struct plan_value **value,
                  struct slice *error);
    bool (*decode_router)(void *context, const struct plan *plan,
                          const struct plan_value *value,
                          struct router *router, struct slice *error);
    void (*drop)(void *context, void *engine);
};
struct verify_url_checks {
    uint32_t reached, checked;
    uint64_t first_key;
    struct slice first_inputs, first_detail, first_assertion_path, first_expected;
    struct slice gap;
};

void verify_url_checks_init(struct verify_url_checks *checks);
bool verify_url_checks_check(struct verify_url_checks *checks, const struct plan *plan,
                             struct slice observed_url, uint64_t state_key,
                             struct slice replay_inputs, void *live_engine,
                             void *context, const struct verify_url_engine_ops *ops);
struct verify_url_claim verify_url_checks_claim(const struct verify_url_checks *checks);
void verify_url_checks_gap(struct verify_url_checks *checks, struct slice reason);
struct verify_url_claim verify_url_claim_replay(
    const struct verify_url_claim *claim, void *context,
    bool (*replay)(void *context, struct slice inputs, uint64_t expected_key,
                   struct u64_option *actual_key, struct slice *actual_inputs,
                   struct slice *checkpoint,
                   struct slice *error),
    bool (*contract_test)(void *context, struct slice inputs, struct slice assertion_path,
                         struct slice expected, struct slice *test_inputs,
                         struct slice *checkpoint, bool *assertion_held, struct slice *error));
#endif
