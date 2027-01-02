// session/verify/api/src/lib.rs (LLP 1172.025 A8; LLP 1172.024 V4, V13).
#ifndef EXACT_SELECTION_VERIFY_API_LIB_H
#define EXACT_SELECTION_VERIFY_API_LIB_H
#include "../../../base/common.h"

enum verify_api_fact : uint8_t {
    VERIFY_API_NO_RUNTIME_ERROR,
    VERIFY_API_TERMINATION,
    VERIFY_API_URLS,
    VERIFY_API_REACHABILITY,
    VERIFY_API_CONTROLS,
    VERIFY_API_REQUESTS,
    VERIFY_API_SINGLE_RESULTS,
};
enum verify_api_merge : uint8_t {
    VERIFY_API_MERGE_PATH,
    VERIFY_API_MERGE_KEY,
    VERIFY_API_MERGE_EXACT_STATE,
};
enum verify_api_evidence_kind : uint8_t {
    VERIFY_API_PROVED,
    VERIFY_API_CHECKED,
    VERIFY_API_EXHAUSTIVE,
    VERIFY_API_TESTED,
};
enum verify_api_verdict : uint8_t {
    VERIFY_API_HELD,
    VERIFY_API_FALSE,
    VERIFY_API_UNKNOWN,
    VERIFY_API_NOT_PROVEN,
};
enum verify_api_scope : uint8_t {
    VERIFY_API_HOSTLESS,
    VERIFY_API_WEB,
    VERIFY_API_IOS,
    VERIFY_API_ANDROID,
    VERIFY_API_DESKTOP,
    VERIFY_API_GAME,
};
enum verify_api_execution : uint8_t {
    VERIFY_API_ZERO_DEFECTS,
    VERIFY_API_FAILED,
};
enum verify_api_coverage : uint8_t {
    VERIFY_API_COMPLETE,
    VERIFY_API_INCOMPLETE,
};

struct verify_api_walked {
    struct slice_list roots;
    uint32_t depth;
    uint64_t budget, states, events, cut;
    uint32_t deepest;
    enum verify_api_merge merge;
    struct slice_list exact_degraded, varied, fixed;
    uint64_t elapsed_ms;
};
struct verify_api_evidence {
    enum verify_api_evidence_kind kind;
    struct slice validator;
    struct verify_api_walked walk;
};
struct verify_api_replayed {
    struct slice_list inputs;
    struct slice checkpoint;
    struct slice_option test_contract;
};
struct verify_api_outcome {
    enum verify_api_verdict verdict;
    struct verify_api_evidence evidence;
    struct verify_api_replayed counterexample;
    struct slice text;
};
struct verify_api_claim {
    bool authored;
    bool preserve_json;
    enum verify_api_fact fact;
    struct slice name, detail;
    struct slice_list assumes;
    struct verify_api_outcome outcome;
    struct json source_json;
};
struct verify_api_deferred {
    enum verify_api_scope scope;
    struct slice check, reason;
};
struct verify_api_game_arch_leg {
    struct slice arch;
    struct slice_option digest, reason;
};
struct verify_api_validation_token {
    struct slice validator;
};
struct verify_api_receipt {
    struct slice app;
    enum verify_api_scope scope;
    enum verify_api_execution execution;
    enum verify_api_coverage coverage;
    struct slice verdict;
    struct slice_list world;
    struct verify_api_claim *claims;
    uint32_t claim_count;
    struct verify_api_claim *properties;
    uint32_t property_count;
    struct verify_api_deferred *deferred;
    uint32_t deferred_count;
    struct json extensions;
};

struct verify_api_validation {
    bool ok;
    struct slice error;
    struct verify_api_receipt receipt;
};

struct verify_api_validation_token verify_api_validation_termination(void);
struct verify_api_validation_token verify_api_validation_frame(void);
struct verify_api_validation_token verify_api_validation_linear_cert(void);
struct verify_api_validation_token verify_api_validation_vm_lowering(void);
struct slice verify_api_validation_token_name(const struct verify_api_validation_token *token);

struct verify_api_evidence verify_api_checked(struct slice validator);
struct verify_api_evidence verify_api_walked_evidence(struct verify_api_walked walk);
struct verify_api_claim verify_api_held(enum verify_api_fact fact,
                                        struct verify_api_evidence evidence,
                                        struct slice detail, struct slice_list assumes);
struct verify_api_claim verify_api_refuted(enum verify_api_fact fact,
                                           struct verify_api_evidence evidence,
                                           struct verify_api_replayed counterexample,
                                           struct slice detail, struct slice_list assumes);
struct verify_api_claim verify_api_not_proven(enum verify_api_fact fact, struct slice reason,
                                              struct slice detail);
struct verify_api_claim verify_api_authored(struct slice name,
                                            struct verify_api_outcome outcome,
                                            struct slice detail);
struct verify_api_claim verify_api_assuming(struct verify_api_claim claim,
                                            struct slice_list assumptions);
bool verify_api_counterexample_replayed(const struct slice_list *inputs, uint64_t walk,
                                        uint64_t session, struct slice checkpoint,
                                        struct slice_list recorded,
                                        struct verify_api_replayed *out,
                                        struct slice *error);
bool verify_api_replayed_observed(const struct slice_list *first_inputs,
                                  struct slice first_observation,
                                  struct slice_list again_inputs,
                                  struct slice again_observation,
                                  struct slice checkpoint,
                                  struct verify_api_replayed *out,
                                  struct slice *error);
bool verify_api_replayed_with_test(struct verify_api_replayed *replayed,
                                   struct slice source, struct slice_list inputs,
                                   struct slice checkpoint, struct slice *error);
struct slice verify_api_fact_name(enum verify_api_fact fact);
struct slice verify_api_scope_name(enum verify_api_scope scope);
struct slice verify_api_evidence_name(enum verify_api_evidence_kind kind);
struct slice verify_api_verdict_name(enum verify_api_verdict verdict);
enum verify_api_evidence_kind verify_api_walk_evidence(const struct verify_api_walked *walk);
struct verify_api_validation verify_api_receipt_make(
    struct slice app, enum verify_api_scope scope, struct slice_list world,
    const struct verify_api_claim *claims, uint32_t claim_count,
    const struct verify_api_claim *properties, uint32_t property_count,
    const struct verify_api_deferred *deferred, uint32_t deferred_count);
struct verify_api_claim verify_api_unknown_claim(enum verify_api_fact fact,
                                                 struct slice obligation,
                                                 struct slice detail);
struct verify_api_receipt verify_api_host_unavailable(struct slice app,
                                                      enum verify_api_scope scope,
                                                      struct slice reason);
struct verify_api_receipt verify_api_for_game_lane(
    struct slice game, struct slice pinned_digest,
    const struct verify_api_game_arch_leg *legs, uint32_t leg_count,
    const struct verify_api_deferred *deferred, uint32_t deferred_count);
struct verify_api_bridge_result {
    bool ok;
    struct slice error;
    struct verify_api_receipt receipt;
    struct json json;
};
struct verify_api_bridge_result verify_api_receipt_bridge(
    struct slice app, struct slice_list world, struct json claims,
    struct json properties, bool properties_complete, struct slice properties_error,
    struct json extensions);
struct json verify_api_receipt_json(const struct verify_api_receipt *receipt);
struct slice verify_api_receipt_text(const struct verify_api_receipt *receipt);

#endif
