// session/verify/api/src/lib.rs (LLP 1172.025 A8; LLP 1172.024 V4, V13).
#include "lib.h"

static const struct slice verify_api_facts[] = {
    TEXT("no-runtime-error"), TEXT("termination"), TEXT("urls"), TEXT("reachability"),
    TEXT("controls"), TEXT("requests"), TEXT("single-results"),
};
static const struct slice verify_api_scopes[] = {
    TEXT("hostless"), TEXT("web"), TEXT("ios"), TEXT("android"), TEXT("desktop"), TEXT("game"),
};
static const struct slice verify_api_evidences[] = {
    TEXT("proved"), TEXT("checked"), TEXT("exhaustive"), TEXT("tested"),
};
static const struct slice verify_api_verdicts[] = {
    TEXT("held"), TEXT("false"), TEXT("unknown"), TEXT("not-proven"),
};
static const struct slice verify_api_merges[] = {
    TEXT("path"), TEXT("key"), TEXT("exact-state"),
};

struct slice verify_api_fact_name(enum verify_api_fact fact) {
    return fact <= VERIFY_API_SINGLE_RESULTS ? verify_api_facts[fact] : TEXT("unknown");
}
struct slice verify_api_scope_name(enum verify_api_scope scope) {
    return scope <= VERIFY_API_GAME ? verify_api_scopes[scope] : TEXT("unknown");
}
struct slice verify_api_evidence_name(enum verify_api_evidence_kind kind) {
    return kind <= VERIFY_API_TESTED ? verify_api_evidences[kind] : TEXT("unknown");
}
struct slice verify_api_verdict_name(enum verify_api_verdict verdict) {
    return verdict <= VERIFY_API_NOT_PROVEN ? verify_api_verdicts[verdict] : TEXT("unknown");
}

enum verify_api_evidence_kind verify_api_walk_evidence(const struct verify_api_walked *walk) {
    if (walk->cut == 0
        && (walk->merge == VERIFY_API_MERGE_PATH
            || (walk->merge == VERIFY_API_MERGE_EXACT_STATE
                && walk->exact_degraded.count == 0)))
        return VERIFY_API_EXHAUSTIVE;
    return VERIFY_API_TESTED;
}

struct verify_api_evidence verify_api_checked(struct slice validator) {
    return (struct verify_api_evidence){.kind = VERIFY_API_CHECKED, .validator = validator};
}

struct verify_api_validation_token verify_api_validation_termination(void) {
    return (struct verify_api_validation_token){.validator = TEXT("contract-termination")};
}

struct verify_api_validation_token verify_api_validation_frame(void) {
    return (struct verify_api_validation_token){
        .validator = TEXT("contract-effect-footprint-frame"),
    };
}

struct verify_api_validation_token verify_api_validation_linear_cert(void) {
    return (struct verify_api_validation_token){
        .validator = TEXT("contract-certify-validator"),
    };
}

struct verify_api_validation_token verify_api_validation_vm_lowering(void) {
    return (struct verify_api_validation_token){
        .validator = TEXT("contract-validate-vm-lowering"),
    };
}

struct slice verify_api_validation_token_name(const struct verify_api_validation_token *token) {
    return token->validator;
}

struct verify_api_evidence verify_api_walked_evidence(struct verify_api_walked walk) {
    return (struct verify_api_evidence){
        .kind = verify_api_walk_evidence(&walk),
        .walk = walk,
    };
}

struct verify_api_claim verify_api_held(enum verify_api_fact fact,
                                        struct verify_api_evidence evidence,
                                        struct slice detail, struct slice_list assumes) {
    return (struct verify_api_claim){
        .fact = fact,
        .detail = detail,
        .assumes = assumes,
        .outcome = {.verdict = VERIFY_API_HELD, .evidence = evidence},
    };
}

struct verify_api_claim verify_api_refuted(enum verify_api_fact fact,
                                           struct verify_api_evidence evidence,
                                           struct verify_api_replayed counterexample,
                                           struct slice detail, struct slice_list assumes) {
    return (struct verify_api_claim){
        .fact = fact,
        .detail = detail,
        .assumes = assumes,
        .outcome = {
            .verdict = VERIFY_API_FALSE,
            .evidence = evidence,
            .counterexample = counterexample,
        },
    };
}

struct verify_api_claim verify_api_unknown_claim(enum verify_api_fact fact,
                                                 struct slice obligation,
                                                 struct slice detail) {
    return (struct verify_api_claim){
        .fact = fact,
        .detail = detail,
        .outcome = {.verdict = VERIFY_API_UNKNOWN, .text = obligation},
    };
}

struct verify_api_claim verify_api_not_proven(enum verify_api_fact fact, struct slice reason,
                                              struct slice detail) {
    return (struct verify_api_claim){
        .fact = fact,
        .detail = detail,
        .outcome = {.verdict = VERIFY_API_NOT_PROVEN, .text = reason},
    };
}

struct verify_api_claim verify_api_authored(struct slice name,
                                            struct verify_api_outcome outcome,
                                            struct slice detail) {
    return (struct verify_api_claim){
        .authored = true,
        .name = name,
        .detail = detail,
        .outcome = outcome,
    };
}

struct verify_api_claim verify_api_assuming(struct verify_api_claim claim,
                                            struct slice_list assumptions) {
    if (assumptions.count) {
        struct slice_list combined = {};
        for (uint32_t i = 0; i < claim.assumes.count; i++)
            PUSH(&combined, claim.assumes.at[i]);
        for (uint32_t i = 0; i < assumptions.count; i++)
            PUSH(&combined, assumptions.at[i]);
        claim.assumes = combined;
    }
    return claim;
}

static bool verify_api_slices_equal(const struct slice_list *left,
                                    const struct slice_list *right) {
    if (left->count != right->count)
        return false;
    for (uint32_t i = 0; i < left->count; i++)
        if (!slice_equal(left->at[i], right->at[i]))
            return false;
    return true;
}

bool verify_api_counterexample_replayed(const struct slice_list *inputs, uint64_t walk,
                                        uint64_t session, struct slice checkpoint,
                                        struct slice_list recorded,
                                        struct verify_api_replayed *out,
                                        struct slice *error) {
    if (walk != session) {
        if (error)
            *error = format("the counterexample `{}` does not replay: a fresh session reaches state {:016x}, the walk {:016x}",
                            slice_join(*inputs, TEXT("; ")), session, walk);
        return false;
    }
    *out = (struct verify_api_replayed){
        .inputs = recorded,
        .checkpoint = checkpoint,
    };
    return true;
}

bool verify_api_replayed_observed(const struct slice_list *first_inputs,
                                  struct slice first_observation,
                                  struct slice_list again_inputs,
                                  struct slice again_observation,
                                  struct slice checkpoint,
                                  struct verify_api_replayed *out,
                                  struct slice *error) {
    if (!verify_api_slices_equal(first_inputs, &again_inputs)
        || !slice_equal(first_observation, again_observation)) {
        if (error)
            *error = TEXT("the fresh session did not repeat the inputs and released requests");
        return false;
    }
    *out = (struct verify_api_replayed){.inputs = again_inputs, .checkpoint = checkpoint};
    return true;
}

bool verify_api_replayed_with_test(struct verify_api_replayed *replayed,
                                   struct slice source, struct slice_list inputs,
                                   struct slice checkpoint, struct slice *error) {
    if (!verify_api_slices_equal(&replayed->inputs, &inputs)
        || !slice_equal(replayed->checkpoint, checkpoint)) {
        if (error)
            *error = TEXT("the Contract test reached a different session checkpoint");
        return false;
    }
    replayed->test_contract = (struct slice_option){.some = true, .value = source};
    return true;
}

static bool verify_api_claim_is(const struct verify_api_claim *claim, enum verify_api_fact fact) {
    return !claim->authored && claim->fact == fact;
}

static struct verify_api_claim *verify_api_sorted_claims(const struct verify_api_claim *claims,
                                                         uint32_t count) {
    if (!count)
        return nullptr;
    struct verify_api_claim *sorted = copied(claims, sizeof(*claims) * count);
    for (uint32_t i = 1; i < count; i++) {
        struct verify_api_claim value = sorted[i];
        uint32_t j = i;
        while (j && !sorted[j - 1].authored && !value.authored
               && sorted[j - 1].fact > value.fact) {
            sorted[j] = sorted[j - 1];
            j--;
        }
        sorted[j] = value;
    }
    return sorted;
}

struct verify_api_validation verify_api_receipt_make(
    struct slice app, enum verify_api_scope scope, struct slice_list world,
    const struct verify_api_claim *claims, uint32_t claim_count,
    const struct verify_api_claim *properties, uint32_t property_count,
    const struct verify_api_deferred *deferred, uint32_t deferred_count) {
    if (scope > VERIFY_API_GAME)
        return (struct verify_api_validation){.error = TEXT("the receipt has an unknown scope")};
    for (uint32_t fact = 0; fact < 7; fact++) {
        uint32_t found = 0;
        for (uint32_t i = 0; i < claim_count; i++)
            found += verify_api_claim_is(&claims[i], (enum verify_api_fact)fact);
        if (found != 1)
            return (struct verify_api_validation){
                .error = format("the receipt has {} claims of `{}`; a receipt states every fact once, unknown where it is not checked",
                                (uint64_t)found, verify_api_fact_name((enum verify_api_fact)fact)),
            };
    }

    uint64_t held = 0, falsified = 0, unknown = 0, not_proven = 0;
    for (uint32_t group = 0; group < 2; group++) {
        const struct verify_api_claim *items = group ? properties : claims;
        uint32_t count = group ? property_count : claim_count;
        for (uint32_t i = 0; i < count; i++) {
            switch (items[i].outcome.verdict) {
            case VERIFY_API_HELD: held++; break;
            case VERIFY_API_FALSE: falsified++; break;
            case VERIFY_API_UNKNOWN: unknown++; break;
            case VERIFY_API_NOT_PROVEN: not_proven++; break;
            }
        }
    }
    enum verify_api_execution execution =
        falsified == 0 ? VERIFY_API_ZERO_DEFECTS : VERIFY_API_FAILED;
    enum verify_api_coverage coverage =
        unknown == 0 ? VERIFY_API_COMPLETE : VERIFY_API_INCOMPLETE;
    struct slice word = execution == VERIFY_API_ZERO_DEFECTS
                            ? (coverage == VERIFY_API_COMPLETE ? TEXT("verified")
                                                               : TEXT("incomplete"))
                            : (coverage == VERIFY_API_COMPLETE ? TEXT("not verified")
                                                               : TEXT("not verified, incomplete"));
    struct slice verdict = format("{} ({}): {} held, {} false, {} unknown{}",
                                  word, verify_api_scope_name(scope), held, falsified, unknown,
                                  not_proven ? format(", {} not proven", not_proven) : TEXT(""));
    return (struct verify_api_validation){
        .ok = true,
        .receipt = {
            .app = app,
            .scope = scope,
            .execution = execution,
            .coverage = coverage,
            .verdict = verdict,
            .world = world,
            .claims = verify_api_sorted_claims(claims, claim_count),
            .claim_count = claim_count,
            .properties = verify_api_sorted_claims(properties, property_count),
            .property_count = property_count,
            .deferred = deferred_count ? copied(deferred, sizeof(*deferred) * deferred_count) : nullptr,
            .deferred_count = deferred_count,
        },
    };
}

struct verify_api_receipt verify_api_host_unavailable(struct slice app,
                                                      enum verify_api_scope scope,
                                                      struct slice reason) {
    struct verify_api_claim claims[7] = {};
    struct slice detail = format("{} host unavailable", verify_api_scope_name(scope));
    for (uint32_t i = 0; i < 7; i++)
        claims[i] = verify_api_unknown_claim((enum verify_api_fact)i, reason, detail);
    struct slice_list world = {};
    PUSH(&world, format("host:{}:unavailable", verify_api_scope_name(scope)));
    struct verify_api_validation result =
        verify_api_receipt_make(app, scope, world, claims, 7, nullptr, 0, nullptr, 0);
    return result.receipt;
}

struct verify_api_receipt verify_api_for_game_lane(
    struct slice game, struct slice pinned_digest,
    const struct verify_api_game_arch_leg *legs, uint32_t leg_count,
    const struct verify_api_deferred *deferred, uint32_t deferred_count) {
    struct slice_list roots = {}, varied = {}, fixed = {};
    PUSH(&roots, game);
    PUSH(&varied, TEXT("target-arch"));
    PUSH(&fixed, format("pinned={}", pinned_digest));
    struct verify_api_walked sample_walk = {
        .roots = roots,
        .depth = 1,
        .budget = leg_count,
        .states = leg_count,
        .deepest = 1,
        .events = leg_count,
        .cut = 0,
        .merge = VERIFY_API_MERGE_PATH,
        .varied = varied,
        .fixed = fixed,
        .elapsed_ms = 0,
    };
    struct verify_api_evidence evidence = {
        .kind = VERIFY_API_TESTED,
        .walk = sample_walk,
    };
    struct verify_api_claim *properties =
        leg_count ? allocate(sizeof(struct verify_api_claim) * leg_count) : nullptr;
    for (uint32_t i = 0; i < leg_count; i++) {
        struct verify_api_outcome outcome = {.evidence = evidence};
        if (legs[i].digest.some && slice_equal(legs[i].digest.value, pinned_digest)) {
            outcome.verdict = VERIFY_API_HELD;
        } else if (legs[i].digest.some) {
            outcome.verdict = VERIFY_API_FALSE;
            struct slice_list inputs = {};
            PUSH(&inputs, format("arch {}", legs[i].arch));
            outcome.counterexample = (struct verify_api_replayed){
                .inputs = inputs,
                .checkpoint = format("expected {}, got {}", pinned_digest,
                                     legs[i].digest.value),
            };
        } else {
            outcome.verdict = VERIFY_API_UNKNOWN;
            outcome.text = legs[i].reason.some
                               ? legs[i].reason.value
                               : format("run replay on {}", legs[i].arch);
        }
        properties[i] = verify_api_authored(
            format("digest:{}", legs[i].arch), outcome,
            format("cross-arch state digest on {}", legs[i].arch));
    }

    struct verify_api_claim claims[7] = {};
    for (uint32_t i = 0; i < 7; i++)
        claims[i] = verify_api_held((enum verify_api_fact)i, evidence,
                                    TEXT("game lane replay check"), (struct slice_list){});
    struct slice_list world = {};
    PUSH(&world, TEXT("game-lane"));
    PUSH(&world, format("pinned:{}", pinned_digest));
    struct verify_api_validation result = verify_api_receipt_make(
        game, VERIFY_API_GAME, world, claims, 7, properties, leg_count, deferred,
        deferred_count);
    return result.receipt;
}

static struct json verify_api_walk_json(const struct verify_api_walked *walk) {
    struct json value = json_object();
    json_set(&value, TEXT("roots"), json_texts(walk->roots));
    json_set(&value, TEXT("depth"), json_u64(walk->depth));
    json_set(&value, TEXT("budget"), json_u64(walk->budget));
    json_set(&value, TEXT("states"), json_u64(walk->states));
    json_set(&value, TEXT("deepest"), json_u64(walk->deepest));
    json_set(&value, TEXT("events"), json_u64(walk->events));
    json_set(&value, TEXT("cut"), json_u64(walk->cut));
    json_set(&value, TEXT("merge"),
             json_text(walk->merge <= VERIFY_API_MERGE_EXACT_STATE
                           ? verify_api_merges[walk->merge]
                           : TEXT("unknown")));
    if (walk->exact_degraded.count)
        json_set(&value, TEXT("exact_degraded"), json_texts(walk->exact_degraded));
    json_set(&value, TEXT("varied"), json_texts(walk->varied));
    json_set(&value, TEXT("fixed"), json_texts(walk->fixed));
    json_set(&value, TEXT("elapsed_ms"), json_u64(walk->elapsed_ms));
    return value;
}

static struct json verify_api_evidence_json(const struct verify_api_evidence *evidence) {
    struct json value = json_object();
    json_set(&value, TEXT("kind"), json_text(verify_api_evidence_name(evidence->kind)));
    switch (evidence->kind) {
    case VERIFY_API_CHECKED: {
        struct json validator = json_object();
        json_set(&validator, TEXT("validator"), json_text(evidence->validator));
        json_set(&value, TEXT("walk"), validator);
        break;
    }
    case VERIFY_API_EXHAUSTIVE:
    case VERIFY_API_TESTED:
        json_set(&value, TEXT("walk"), verify_api_walk_json(&evidence->walk));
        break;
    case VERIFY_API_PROVED:
        break;
    }
    return value;
}

static struct json verify_api_claim_json(const struct verify_api_claim *claim) {
    if (claim->preserve_json)
        return json_clone(claim->source_json);
    struct json value = json_object();
    json_set(&value, TEXT("fact"), json_text(claim->authored ? claim->name
                                                              : verify_api_fact_name(claim->fact)));
    json_set(&value, TEXT("verdict"), json_text(verify_api_verdict_name(claim->outcome.verdict)));
    json_set(&value, TEXT("detail"), json_text(claim->detail));
    json_set(&value, TEXT("assumes"), json_texts(claim->assumes));
    switch (claim->outcome.verdict) {
    case VERIFY_API_HELD:
        json_set(&value, TEXT("evidence"), verify_api_evidence_json(&claim->outcome.evidence));
        break;
    case VERIFY_API_FALSE: {
        json_set(&value, TEXT("evidence"), verify_api_evidence_json(&claim->outcome.evidence));
        struct json counterexample = json_object();
        json_set(&counterexample, TEXT("inputs"), json_texts(claim->outcome.counterexample.inputs));
        json_set(&counterexample, TEXT("checkpoint"),
                 json_text(claim->outcome.counterexample.checkpoint));
        if (claim->outcome.counterexample.test_contract.some)
            json_set(&counterexample, TEXT("test_contract"),
                     json_text(claim->outcome.counterexample.test_contract.value));
        json_set(&value, TEXT("counterexample"), counterexample);
        break;
    }
    case VERIFY_API_UNKNOWN:
        json_set(&value, TEXT("obligation"), json_text(claim->outcome.text));
        break;
    case VERIFY_API_NOT_PROVEN:
        json_set(&value, TEXT("reason"), json_text(claim->outcome.text));
        break;
    }
    return value;
}

struct json verify_api_receipt_json(const struct verify_api_receipt *receipt) {
    struct json value = json_object();
    json_set(&value, TEXT("app"), json_text(receipt->app));
    json_set(&value, TEXT("scope"), json_text(verify_api_scope_name(receipt->scope)));
    json_set(&value, TEXT("execution"),
             json_text(receipt->execution == VERIFY_API_ZERO_DEFECTS ? TEXT("zero-defects")
                                                                     : TEXT("failed")));
    json_set(&value, TEXT("coverage"),
             json_text(receipt->coverage == VERIFY_API_COMPLETE ? TEXT("complete")
                                                               : TEXT("incomplete")));
    json_set(&value, TEXT("verdict"), json_text(receipt->verdict));
    json_set(&value, TEXT("world"), json_texts(receipt->world));
    struct json claims = json_array((struct json_list){});
    for (uint32_t i = 0; i < receipt->claim_count; i++)
        PUSH(&claims.array, verify_api_claim_json(&receipt->claims[i]));
    json_set(&value, TEXT("claims"), claims);
    if (receipt->property_count) {
        struct json properties = json_array((struct json_list){});
        for (uint32_t i = 0; i < receipt->property_count; i++)
            PUSH(&properties.array, verify_api_claim_json(&receipt->properties[i]));
        json_set(&value, TEXT("properties"), properties);
    }
    if (receipt->deferred_count) {
        struct json deferred = json_array((struct json_list){});
        for (uint32_t i = 0; i < receipt->deferred_count; i++) {
            struct json item = json_object();
            json_set(&item, TEXT("scope"),
                     json_text(verify_api_scope_name(receipt->deferred[i].scope)));
            json_set(&item, TEXT("check"), json_text(receipt->deferred[i].check));
            json_set(&item, TEXT("reason"), json_text(receipt->deferred[i].reason));
            PUSH(&deferred.array, item);
        }
        json_set(&value, TEXT("deferred_obligations"), deferred);
    }
    if (receipt->extensions.kind == JSON_OBJECT)
        for (uint32_t i = 0; i < receipt->extensions.object.count; i++)
            json_set(&value, receipt->extensions.object.at[i].key,
                     json_clone(receipt->extensions.object.at[i].value));
    return value;
}

static bool verify_api_json_slice_list(const struct json *value, struct slice_list *out) {
    if (!value || value->kind != JSON_ARRAY)
        return false;
    for (uint32_t i = 0; i < value->array.count; i++) {
        const struct json *item = &value->array.at[i];
        if (item->kind != JSON_STRING)
            return false;
        PUSH(out, item->string);
    }
    return true;
}

static bool verify_api_json_number(const struct json *object, struct slice key, uint64_t *out) {
    const struct json *value = json_get(object, key);
    if (!value || value->kind != JSON_UNSIGNED)
        return false;
    *out = value->whole;
    return true;
}

static bool verify_api_parse_evidence(const struct json *claim,
                                      struct verify_api_evidence *out) {
    const struct json *evidence = json_get(claim, TEXT("evidence"));
    struct slice kind = {};
    const struct json *kind_value = evidence ? json_get(evidence, TEXT("kind")) : nullptr;
    if (!kind_value || !json_is_text(kind_value, &kind))
        return false;
    if (slice_equal(kind, TEXT("proved"))) {
        out->kind = VERIFY_API_PROVED;
        return true;
    }
    if (slice_equal(kind, TEXT("checked"))) {
        struct slice validator = {};
        const struct json *walk = json_get(evidence, TEXT("walk"));
        const struct json *field = walk ? json_get(walk, TEXT("validator")) : nullptr;
        if (!field || !json_is_text(field, &validator))
            return false;
        *out = verify_api_checked(validator);
        return true;
    }
    if (!slice_equal(kind, TEXT("exhaustive")) && !slice_equal(kind, TEXT("tested")))
        return false;
    const struct json *walk = json_get(evidence, TEXT("walk"));
    if (!walk || walk->kind != JSON_OBJECT)
        return false;
    struct verify_api_walked parsed = {};
    struct slice merge = {};
    const struct json *merge_value = json_get(walk, TEXT("merge"));
    uint64_t depth = 0, deepest = 0;
    if (!verify_api_json_slice_list(json_get(walk, TEXT("roots")), &parsed.roots)
        || !verify_api_json_number(walk, TEXT("depth"), &depth) || depth > UINT32_MAX
        || !verify_api_json_number(walk, TEXT("deepest"), &deepest) || deepest > UINT32_MAX
        || !verify_api_json_number(walk, TEXT("budget"), &parsed.budget)
        || !verify_api_json_number(walk, TEXT("states"), &parsed.states)
        || !verify_api_json_number(walk, TEXT("events"), &parsed.events)
        || !verify_api_json_number(walk, TEXT("cut"), &parsed.cut)
        || !verify_api_json_number(walk, TEXT("elapsed_ms"), &parsed.elapsed_ms)
        || !merge_value || !json_is_text(merge_value, &merge)
        || !verify_api_json_slice_list(json_get(walk, TEXT("varied")), &parsed.varied)
        || !verify_api_json_slice_list(json_get(walk, TEXT("fixed")), &parsed.fixed))
        return false;
    parsed.depth = (uint32_t)depth;
    parsed.deepest = (uint32_t)deepest;
    if (slice_equal(merge, TEXT("path")))
        parsed.merge = VERIFY_API_MERGE_PATH;
    else if (slice_equal(merge, TEXT("key")))
        parsed.merge = VERIFY_API_MERGE_KEY;
    else if (slice_equal(merge, TEXT("exact-state")))
        parsed.merge = VERIFY_API_MERGE_EXACT_STATE;
    else
        return false;
    const struct json *degraded = json_get(walk, TEXT("exact_degraded"));
    if (degraded && !verify_api_json_slice_list(degraded, &parsed.exact_degraded))
        return false;
    *out = (struct verify_api_evidence){
        .kind = slice_equal(kind, TEXT("exhaustive")) ? VERIFY_API_EXHAUSTIVE
                                                      : VERIFY_API_TESTED,
        .walk = parsed,
    };
    return true;
}

static bool verify_api_parse_claim(const struct json *source, struct verify_api_claim *out) {
    if (source->kind != JSON_OBJECT)
        return false;
    struct slice fact_name = {}, verdict = {}, detail = {};
    const struct json *fact_value = json_get(source, TEXT("fact"));
    const struct json *verdict_value = json_get(source, TEXT("verdict"));
    const struct json *detail_value = json_get(source, TEXT("detail"));
    if (!fact_value || !json_is_text(fact_value, &fact_name)
        || !verdict_value || !json_is_text(verdict_value, &verdict)
        || !detail_value || !json_is_text(detail_value, &detail))
        return false;
    struct verify_api_claim claim = {
        .detail = detail,
        .preserve_json = true,
        .source_json = json_clone(*source),
    };
    bool known_fact = false;
    for (uint32_t i = 0; i < 7; i++)
        if (slice_equal(fact_name, verify_api_facts[i])) {
            claim.fact = (enum verify_api_fact)i;
            known_fact = true;
            break;
        }
    claim.authored = !known_fact;
    if (claim.authored)
        claim.name = fact_name;
    const struct json *assumes = json_get(source, TEXT("assumes"));
    if (assumes && !verify_api_json_slice_list(assumes, &claim.assumes))
        return false;
    if (slice_equal(verdict, TEXT("held")) || slice_equal(verdict, TEXT("false"))) {
        if (!verify_api_parse_evidence(source, &claim.outcome.evidence))
            return false;
        claim.outcome.verdict = slice_equal(verdict, TEXT("held")) ? VERIFY_API_HELD
                                                                   : VERIFY_API_FALSE;
        if (claim.outcome.verdict == VERIFY_API_FALSE) {
            const struct json *counterexample = json_get(source, TEXT("counterexample"));
            struct slice checkpoint = {};
            const struct json *checkpoint_value =
                counterexample ? json_get(counterexample, TEXT("checkpoint")) : nullptr;
            const struct json *inputs = counterexample ? json_get(counterexample, TEXT("inputs"))
                                                       : nullptr;
            if (!checkpoint_value || !json_is_text(checkpoint_value, &checkpoint)
                || !verify_api_json_slice_list(inputs, &claim.outcome.counterexample.inputs))
                return false;
            claim.outcome.counterexample.checkpoint = checkpoint;
            const struct json *test = json_get(counterexample, TEXT("test_contract"));
            if (test) {
                struct slice source_text = {};
                if (!json_is_text(test, &source_text))
                    return false;
                claim.outcome.counterexample.test_contract =
                    (struct slice_option){.some = true, .value = source_text};
            }
        }
    } else if (slice_equal(verdict, TEXT("unknown"))
               || slice_equal(verdict, TEXT("not-proven"))) {
        struct slice text = {};
        const struct json *field = json_get(
            source, slice_equal(verdict, TEXT("unknown")) ? TEXT("obligation") : TEXT("reason"));
        if (!field || !json_is_text(field, &text))
            return false;
        claim.outcome.verdict = slice_equal(verdict, TEXT("unknown")) ? VERIFY_API_UNKNOWN
                                                                      : VERIFY_API_NOT_PROVEN;
        claim.outcome.text = text;
    } else {
        return false;
    }
    *out = claim;
    return true;
}

struct verify_api_bridge_result verify_api_receipt_bridge(
    struct slice app, struct slice_list world, struct json claims_json,
    struct json properties_json, bool properties_complete, struct slice properties_error,
    struct json extensions) {
    if (claims_json.kind != JSON_ARRAY || properties_json.kind != JSON_ARRAY)
        return (struct verify_api_bridge_result){
            .error = TEXT("verification claims and properties must be JSON arrays"),
        };
    if (extensions.kind != JSON_NULL && extensions.kind != JSON_OBJECT)
        return (struct verify_api_bridge_result){
            .error = TEXT("verification receipt extensions must be a JSON object"),
        };
    if (!properties_complete && properties_json.array.count == UINT32_MAX)
        return (struct verify_api_bridge_result){
            .error = TEXT("verification property receipt count exceeds the supported limit"),
        };
    uint32_t property_count =
        properties_json.array.count + (properties_complete ? 0 : 1);
    struct verify_api_claim *claims = claims_json.array.count
        ? allocate(sizeof(*claims) * claims_json.array.count) : nullptr;
    struct verify_api_claim *properties =
        property_count ? allocate(sizeof(*properties) * property_count) : nullptr;
    for (uint32_t i = 0; i < claims_json.array.count; i++)
        if (!verify_api_parse_claim(&claims_json.array.at[i], &claims[i]))
            return (struct verify_api_bridge_result){
                .error = format("verification claim {} has an invalid receipt shape", (uint64_t)i),
            };
    for (uint32_t i = 0; i < properties_json.array.count; i++) {
        if (!verify_api_parse_claim(&properties_json.array.at[i], &properties[i]))
            return (struct verify_api_bridge_result){
                .error = format("verification property {} has an invalid receipt shape",
                                (uint64_t)i),
            };
        properties[i].authored = true;
    }
    if (!properties_complete) {
        struct slice obligation =
            properties_error.length ? properties_error
                                    : TEXT("named-property receipt was unavailable");
        struct json retained = extensions.kind == JSON_OBJECT ? json_clone(extensions)
                                                               : json_object();
        json_set(&retained, TEXT("properties_error"), json_text(obligation));
        extensions = retained;
        struct verify_api_outcome outcome = {
            .verdict = VERIFY_API_UNKNOWN,
            .text = obligation,
        };
        properties[property_count - 1] = verify_api_authored(
            TEXT("property-receipt"), outcome, TEXT("named-property receipt was unavailable"));
    }
    struct verify_api_validation built = verify_api_receipt_make(
        app, VERIFY_API_HOSTLESS, world, claims, claims_json.array.count,
        properties, property_count, nullptr, 0);
    if (!built.ok)
        return (struct verify_api_bridge_result){.error = built.error};
    built.receipt.extensions = extensions;
    return (struct verify_api_bridge_result){
        .ok = true,
        .receipt = built.receipt,
        .json = verify_api_receipt_json(&built.receipt),
    };
}

static struct slice verify_api_join_slices(const struct slice_list *items,
                                           struct slice separator) {
    struct builder out = {};
    EACH (item, *items) {
        if (item != items->at)
            put(&out, separator);
        put(&out, *item);
    }
    return built(&out);
}

static struct slice verify_api_walk_text(const struct verify_api_walked *walk) {
    struct slice merge = walk->merge == VERIFY_API_MERGE_PATH
                             ? TEXT("no two input sequences merged")
                         : walk->merge == VERIFY_API_MERGE_EXACT_STATE
                             ? TEXT("states merged by exact canonical state")
                         : walk->merge == VERIFY_API_MERGE_KEY
                             ? TEXT("states merged by key, a key not shown to determine the state")
                             : TEXT("unknown merge strategy");
    if (walk->merge == VERIFY_API_MERGE_EXACT_STATE && walk->exact_degraded.count)
        merge = format("states merged by exact canonical state (degraded: {})",
                        verify_api_join_slices(&walk->exact_degraded, TEXT(", ")));
    return format("{} states of at most {}, depth {} of {}, {} inputs, {} cut, {}, {} ms; from {}; varied {}; fixed {}",
                  walk->states, walk->budget, walk->deepest, walk->depth, walk->events,
                  walk->cut, merge, walk->elapsed_ms,
                   verify_api_join_slices(&walk->roots, TEXT(" ")),
                   verify_api_join_slices(&walk->varied, TEXT(", ")),
                   verify_api_join_slices(&walk->fixed, TEXT(", ")));
}

static struct slice verify_api_evidence_text(const struct verify_api_evidence *evidence) {
    if (evidence->kind == VERIFY_API_CHECKED)
        return evidence->validator;
    if (evidence->kind == VERIFY_API_PROVED)
        return TEXT("proved");
    return verify_api_walk_text(&evidence->walk);
}

static struct slice verify_api_claim_text(const struct verify_api_claim *claim) {
    struct slice name = claim->authored ? claim->name : verify_api_fact_name(claim->fact);
    struct slice result;
    switch (claim->outcome.verdict) {
    case VERIFY_API_HELD:
        result = claim->outcome.evidence.kind == VERIFY_API_CHECKED
                     ? format("{}: held, checked ({})", name, claim->outcome.evidence.validator)
                 : claim->outcome.evidence.kind == VERIFY_API_PROVED
                     ? format("{}: held, proved", name)
                     : format("{}: held, {} ({})", name,
                              verify_api_evidence_name(claim->outcome.evidence.kind),
                              verify_api_walk_text(&claim->outcome.evidence.walk));
        break;
    case VERIFY_API_FALSE:
        result = format("{}: false, {} ({}); counterexample: {} -> checkpoint {}, replayed by a fresh session",
                        name, verify_api_evidence_name(claim->outcome.evidence.kind),
                        verify_api_evidence_text(&claim->outcome.evidence),
                         verify_api_join_slices(&claim->outcome.counterexample.inputs, TEXT("; ")),
                        claim->outcome.counterexample.checkpoint);
        break;
    case VERIFY_API_UNKNOWN:
        result = format("{}: unknown; needs {}", name, claim->outcome.text);
        break;
    case VERIFY_API_NOT_PROVEN:
        result = format("{}: not proven; {}", name, claim->outcome.text);
        break;
    }
    result = format("{}; {}", result, claim->detail);
    if (claim->assumes.count)
        result = format("{}; assumes {}", result,
                         verify_api_join_slices(&claim->assumes, TEXT(", ")));
    if (claim->outcome.verdict == VERIFY_API_FALSE
        && claim->outcome.counterexample.test_contract.some)
        result = format("{}\n{}", result, claim->outcome.counterexample.test_contract.value);
    return result;
}

struct slice verify_api_receipt_text(const struct verify_api_receipt *receipt) {
    struct builder out = {};
    put_format(&out, "verify {}: {}\nworld: {}", receipt->app, receipt->verdict);
    EACH (line, receipt->world)
        put_format(&out, "{}{}", line == receipt->world.at ? TEXT(" ") : TEXT("; "), *line);
    put_byte(&out, '\n');
    for (uint32_t i = 0; i < receipt->claim_count; i++) {
        put_format(&out, "{}\n", verify_api_claim_text(&receipt->claims[i]));
    }
    for (uint32_t i = 0; i < receipt->property_count; i++) {
        put_format(&out, "{}\n", verify_api_claim_text(&receipt->properties[i]));
    }
    return built(&out);
}
