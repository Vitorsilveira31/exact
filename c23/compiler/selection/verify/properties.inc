// session/verify/src/properties.rs; values and temporary collections use the session arena.
#include "properties.h"
#include <math.h>

#include "properties-eval.h"
#include "properties-arrival.h"
#include "../cli-verify-collection.h"

struct json verify_property_unknown_claim(const struct property_decl *property,
                                                 struct slice obligation, struct slice detail) {
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("detail"), json_text(detail));
    json_set(&claim, TEXT("fact"), json_text(property->name));
    json_set(&claim, TEXT("obligation"), json_text(obligation));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("unknown")));
    return claim;
}
static struct json verify_property_walk_evidence(const struct verify_walk *walk) {
    struct json evidence = json_object();
    struct json inner = json_object();
    json_set(&inner, TEXT("budget"), json_u64(walk->budget));
    json_set(&inner, TEXT("cut"), json_u64(walk->cut));
    json_set(&inner, TEXT("deepest"), json_u64(walk->deepest));
    json_set(&inner, TEXT("depth"), json_u64(walk->depth));
    json_set(&inner, TEXT("elapsed_ms"), json_u64((uint64_t)walk->elapsed_ms));
    json_set(&inner, TEXT("events"), json_u64(walk->events));
    json_set(&inner, TEXT("fixed"), json_texts(walk->fixed));
    json_set(&inner, TEXT("merge"), json_text(walk->merge_word));
    json_set(&inner, TEXT("roots"), json_texts(walk->roots));
    json_set(&inner, TEXT("states"), json_u64(walk->states.count));
    json_set(&inner, TEXT("varied"), json_texts(walk->varied));
    json_set(&evidence, TEXT("kind"), json_text(TEXT("tested")));
    json_set(&evidence, TEXT("walk"), inner);
    return evidence;
}

static bool verify_test_replayed(const struct contract_test_result *first,
                                 const struct contract_test_result *again) {
    if (!slice_equal(first->checkpoint, again->checkpoint)
        || first->inputs.count != again->inputs.count
        || first->failures.count != again->failures.count)
        return false;
    for (uint32_t i = 0; i < first->inputs.count; i++)
        if (!slice_equal(first->inputs.at[i], again->inputs.at[i]))
            return false;
    for (uint32_t i = 0; i < first->failures.count; i++)
        if (!slice_equal(first->failures.at[i].second, again->failures.at[i].second))
            return false;
    return true;
}

static struct json verify_test_evidence(const struct contract_test_result *result,
                                        int64_t elapsed_ms) {
    struct verify_walk walk = {
        .depth = result->inputs.count ? result->inputs.count - 1 : 0,
        .budget = result->inputs.count,
        .deepest = result->inputs.count ? result->inputs.count - 1 : 0,
        .events = result->inputs.count ? result->inputs.count - 1 : 0,
        .elapsed_ms = elapsed_ms,
        .states = {.count = result->inputs.count},
        .merge_kind = 2,
        .merge_word = TEXT("path"),
        .fixed = result->inputs,
    };
    if (result->inputs.count) {
        struct slice root = {};
        if (slice_strip_prefix(result->inputs.at[0], TEXT("open "), &root))
            PUSH(&walk.roots, root);
    }
    return verify_property_walk_evidence(&walk);
}

static struct json verify_authored_false_claim(const struct test_decl *test,
                                               const struct contract_test_result *result,
                                               int64_t elapsed_ms) {
    struct json witness = json_object();
    json_set(&witness, TEXT("inputs"), json_texts(result->inputs));
    json_set(&witness, TEXT("checkpoint"), json_text(result->checkpoint));
    struct slice_list details = {};
    EACH (failure, result->failures)
        PUSH(&details, failure->second);
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("counterexample"), witness);
    json_set(&claim, TEXT("detail"), json_text(verify_join_slices(&details, TEXT("; "))));
    json_set(&claim, TEXT("evidence"), verify_test_evidence(result, elapsed_ms));
    json_set(&claim, TEXT("fact"), json_text(test->name));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("false")));
    return claim;
}

struct verify_property_target {
    const struct verify_state *state;
    const struct verify_state *old_state;
    struct verify_state counterexample;
};
LIST(verify_property_target_list, struct verify_property_target);

enum verify_property_cert_status : uint8_t {
    VERIFY_PROPERTY_CERT_NOT_APPLICABLE,
    VERIFY_PROPERTY_CERT_CHECKED,
    VERIFY_PROPERTY_CERT_UNKNOWN,
    VERIFY_PROPERTY_CERT_INVALID,
};
struct verify_property_cert_result {
    enum verify_property_cert_status status;
    struct json claim;
    struct slice reason;
};

static struct json verify_property_cert_evidence(void) {
    struct json evidence = json_object();
    struct json validator = json_object();
    json_set(&validator, TEXT("validator"), json_text(TEXT("contract-certify-validator")));
    json_set(&evidence, TEXT("kind"), json_text(TEXT("checked")));
    json_set(&evidence, TEXT("walk"), validator);
    return evidence;
}

static struct json verify_property_checked_claim(const struct property_decl *property,
                                                 struct slice assumption,
                                                 struct slice detail,
                                                 struct slice_list additional_assumptions) {
    struct slice_list assumptions = {};
    if (assumption.length)
        PUSH(&assumptions, assumption);
    EXTEND(&assumptions, additional_assumptions);
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts(assumptions));
    json_set(&claim, TEXT("detail"), json_text(detail));
    json_set(&claim, TEXT("evidence"), verify_property_cert_evidence());
    json_set(&claim, TEXT("fact"), json_text(property->name));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("held")));
    return claim;
}

static bool verify_property_certificate_valid(const struct property_certificate *certificate,
                                              struct slice *error) {
    struct property_cert_validated validated = {};
    return properties_cert_validate(certificate, &validated, error);
}

static struct slice_list verify_property_locality_assumptions(
    const struct ast_component *component, const struct property_decl *property,
    const struct property_program_footprints *footprints) {
    struct slice_list reads = {}, assumptions = {};
    EACH (line, property->lines)
        if (line->form.kind == PROPERTY_FORM_EXPR)
            properties_cert_expr_read_slots(component, &line->form.expr, &reads);
    struct property_locality locality = properties_cert_check_locality(footprints, reads);
    if (locality.kind == PROPERTY_LOCALITY_COMPONENT)
        PUSH(&assumptions,
             format("component-local: `{}` (closed under host props and actions)",
                    locality.component));
    return assumptions;
}

static struct verify_property_cert_result verify_property_certify(
    const struct ast_file *file, const struct expanded *expanded,
    const struct ast_component *component, const struct property_decl *property,
    struct property_cert_linear_session *linear_session,
    const struct property_program_footprints *footprints) {
    struct verify_property_cert_result result = {
        .status = VERIFY_PROPERTY_CERT_NOT_APPLICABLE,
    };
    bool all_frames = property->lines.count != 0;
    bool all_expressions = property->lines.count != 0;
    EACH (line, property->lines) {
        all_frames &= line->form.kind == PROPERTY_FORM_ONLY_WRITES;
        all_expressions &= line->form.kind == PROPERTY_FORM_EXPR;
    }

    struct slice ir_digest = {}, claim_digest = {};
    if (!properties_cert_linear_identity(component, property, &ir_digest, &claim_digest)) {
        result.status = VERIFY_PROPERTY_CERT_UNKNOWN;
        result.reason = TEXT("could not derive certificate identity");
        return result;
    }

    if (all_frames) {
        struct property_cert_linear_certificate_list certificates = {};
        struct slice action = property->kind.kind == PROPERTY_KIND_AFTER
                                  ? property->kind.after : (struct slice){};
        EACH (line, property->lines) {
            struct property_certificate certificate = {};
            struct property_cert_validated validated = {};
            struct slice error = {};
            if (!properties_cert_frame_ast_certificate(
                    file, expanded, property->kind, action,
                    line->form.only_writes, format("frame {}", property->name),
                    ir_digest, claim_digest,
                    linear_session ? linear_session->step_limit : UINT64_C(50000),
                    &certificate, &validated, &error)) {
                result.status = VERIFY_PROPERTY_CERT_UNKNOWN;
                result.reason = error.length ? error : TEXT("static write-frame property could not be certified");
                return result;
            }
            if (!verify_property_certificate_valid(&certificate, &error)) {
                result.status = VERIFY_PROPERTY_CERT_INVALID;
                result.reason = format("certificate failed independent validator: {}", error);
                return result;
            }
            PUSH(&certificates, certificate);
        }
        if (!certificates.count) {
            result.status = VERIFY_PROPERTY_CERT_INVALID;
            result.reason = TEXT("frame producer returned no certificates");
            return result;
        }
        result.status = VERIFY_PROPERTY_CERT_CHECKED;
        result.claim = verify_property_checked_claim(
            property, TEXT("static call-graph EffectFootprint closure (LLP 1196 D3a)"),
            format("statically certified frame property across {} certificate(s)",
                   (uint64_t)certificates.count), (struct slice_list){});
        return result;
    }

    if (!all_expressions) {
        result.status = VERIFY_PROPERTY_CERT_UNKNOWN;
        result.reason = TEXT("property requires static certification or an unsupported form");
        return result;
    }
    if (property->kind.kind != PROPERTY_KIND_ALWAYS
        && property->kind.kind != PROPERTY_KIND_AFTER)
        return result;

    struct slice_list capabilities = {};
    struct property_cert_linear_verdict verdict =
        properties_cert_linear_certify(linear_session, component, property, capabilities);
    if (verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN) {
        result.status = VERIFY_PROPERTY_CERT_UNKNOWN;
        result.reason = verdict.reason.length ? verdict.reason : TEXT("linear certificate unknown");
        return result;
    }
    if (verdict.kind != PROPERTY_CERT_LINEAR_CHECKED || !verdict.certificates.count) {
        result.status = VERIFY_PROPERTY_CERT_INVALID;
        result.reason = TEXT("linear producer returned checked without certificate material");
        return result;
    }
    EACH (certificate, verdict.certificates) {
        struct slice error = {};
        if (!verify_property_certificate_valid(certificate, &error)) {
            result.status = VERIFY_PROPERTY_CERT_INVALID;
            result.reason = format("certificate failed independent validator: {}", error);
            return result;
        }
    }
    result.status = VERIFY_PROPERTY_CERT_CHECKED;
    struct slice_list locality =
        verify_property_locality_assumptions(component, property, footprints);
    result.claim = verify_property_checked_claim(
        property,
        TEXT("binary64 safe-integer linear certificate validated by contract-certify-validator (LLP 1196 D3b)"),
        format("inductively certified over all reachable inputs ({} certificate(s))",
               (uint64_t)verdict.certificates.count), locality);
    return result;
}
