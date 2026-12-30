// contract/types/src/match_arms.rs
#include "types.h"

// match_arms.rs:31-93
bool match_arms_classify(const struct expr *subject, const struct outcome_subject *outcome,
                         const struct types_scope *scope, const struct types_shapes *shapes,
                         struct match_kind *out, struct type_error *error) {
    if (outcome) {
        if (outcome->gate) {
            struct types_ty gt;
            TRY(inference_infer(outcome->gate, scope, shapes, &gt, error));
            if (gt.kind != TYPES_TY_BOOL && gt.kind != TYPES_TY_UNKNOWN)
                return sink_err_for_type(
                    &gt, TEXT("type-condition"),
                    format("resource gate `when` needs a bool, given `{}`", types_ty_text(&gt)),
                    expr_span(outcome->gate), error);
        }
        struct types_ty sub_ty;
        TRY(inference_infer(subject, scope, shapes, &sub_ty, error));
        struct types_ty ok_ty = sub_ty;
        if (outcome->is_mutation)
            ok_ty = sub_ty.kind == TYPES_TY_OPTION ? *sub_ty.option : (struct types_ty){TYPES_TY_UNKNOWN};
        *out = (struct match_kind){.kind = MATCH_KIND_OUTCOME,
                                   .outcome = {.name = outcome->name,
                                               .is_mutation = outcome->is_mutation,
                                               .has_gate = outcome->gate != nullptr,
                                               .ok_ty = ok_ty}};
        return true;
    }
    struct types_ty ts;
    TRY(inference_infer(subject, scope, shapes, &ts, error));
    switch (ts.kind) {
    case TYPES_TY_UNKNOWN:
        *out = (struct match_kind){.kind = MATCH_KIND_UNKNOWN};
        return true;
    case TYPES_TY_TAGGED_ENUM:
        if (!slice_slice_slice_types_ty_pair_list_pair_list_map_has(shapes->tagged_enums, ts.tagged_enum))
            return sink_err(TEXT("type-unknown-enum"), format("unknown enum `{}`", ts.tagged_enum),
                            expr_span(subject), error);
        *out = (struct match_kind){.kind = MATCH_KIND_TAGGED_ENUM, .tagged_enum = ts.tagged_enum};
        return true;
    case TYPES_TY_ENUM:
        *out = (struct match_kind){.kind = MATCH_KIND_STRING_ENUM, .string_enum = ts.enum_};
        return true;
    case TYPES_TY_STRING:
        *out = (struct match_kind){.kind = MATCH_KIND_STRING};
        return true;
    case TYPES_TY_OPTION:
        return sink_err(TEXT("type-match-subject"),
                        format("`match` on `{}` needs `case some(x)` or `case none`", types_ty_text(&ts)),
                        expr_span(subject), error);
    default:
        return sink_err(TEXT("type-match-subject"),
                        format("exhaustive `match` needs a declared `enum`, string `enum<...>`, `string`, or "
                               "`resource`/`mutation` outcome, given `{}`",
                               types_ty_text(&ts)),
                        expr_span(subject), error);
    }
}

// match_arms.rs:96-339
bool match_arms_check_arm_pattern(const struct match_kind *kind, const struct match_pattern *pattern,
                                  struct syntax_span span, const struct types_shapes *shapes,
                                  struct slice_set *covered, bool *has_wildcard,
                                  struct slice_types_ty_pair_list *out, struct type_error *error) {
    *out = (struct slice_types_ty_pair_list){};
    if (*has_wildcard)
        return sink_err(TEXT("type-match-unreachable"), TEXT("match arm is unreachable after wildcard `_`"),
                        span, error);
    switch (kind->kind) {
    case MATCH_KIND_UNKNOWN:
        EACH (b, match_pattern_bindings(pattern))
            if (!slice_is(*b, "_"))
                PUSH(out, {*b, (struct types_ty){TYPES_TY_UNKNOWN}});
        return true;
    case MATCH_KIND_OUTCOME: {
        struct slice name = kind->outcome.name;
        bool is_mutation = kind->outcome.is_mutation, has_gate = kind->outcome.has_gate;
        switch (pattern->kind) {
        case MATCH_PATTERN_WILDCARD:
            *has_wildcard = true;
            return true;
        case MATCH_PATTERN_STR_LITS:
            return sink_err(TEXT("type-match-variant"),
                            format("`match` on outcome `{}` expects `Ok(v)`, `Pending`, `Failed(err)`{}",
                                   name, (is_mutation || has_gate) ? TEXT(", or `Idle`") : TEXT("")),
                            span, error);
        case MATCH_PATTERN_VARIANT: {
            struct slice_option qualifier = pattern->variant.qualifier;
            struct slice variant = pattern->variant.variant;
            struct slice_list bindings = pattern->variant.bindings;
            if (qualifier.some && !slice_equal(qualifier.value, TEXT("Outcome")))
                return sink_err(TEXT("type-match-variant"),
                                format("arm names `{}.{}`, but the match subject is an outcome `{}`",
                                       qualifier.value, variant, name),
                                span, error);
            struct types_ty_list expected = {};
            if (slice_is(variant, "Ok")) {
                PUSH(&expected, types_ty_clone(&kind->outcome.ok_ty));
            } else if (slice_is(variant, "Failed")) {
                PUSH(&expected, ((struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("Failure")}));
            } else if (slice_is(variant, "Idle")) {
                if (!is_mutation && !has_gate)
                    return sink_err(
                        TEXT("type-match-unreachable"),
                        format("ungated resource `{}` is never `Idle`; remove `case Idle` or add a `when` "
                               "gate to `{}`",
                               name, name),
                        span, error);
            } else if (!slice_is(variant, "Pending")) {
                struct slice choices = (is_mutation || has_gate) ? TEXT("`Ok`, `Pending`, `Failed`, `Idle`")
                                                                 : TEXT("`Ok`, `Pending`, `Failed`");
                return sink_err(TEXT("type-match-variant"),
                                format("unknown outcome variant `{}`; expected one of {}", variant, choices),
                                span, error);
            }
            if (!slice_set_add(covered, variant))
                return sink_err(TEXT("type-match-duplicate"),
                                format("variant `{}` is matched twice", variant), span, error);
            if (bindings.count != expected.count)
                return sink_err(
                    TEXT("type-match-arity"),
                    format("outcome variant `{}` carries {} payload value(s), but this arm binds {}", variant,
                           expected.count, bindings.count),
                    span, error);
            for (uint32_t i = 0; i < bindings.count; i++)
                if (!slice_is(bindings.at[i], "_"))
                    PUSH(out, {bindings.at[i], expected.at[i]});
            return true;
        }
        }
        UNREACHABLE("match pattern kind");
    }
    case MATCH_KIND_TAGGED_ENUM: {
        const struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(shapes->tagged_enums, kind->tagged_enum);
        switch (pattern->kind) {
        case MATCH_PATTERN_WILDCARD:
            *has_wildcard = true;
            return true;
        case MATCH_PATTERN_STR_LITS:
            return sink_err(
                TEXT("type-match-variant"),
                format("`match` on `{}` expects variant patterns, not string literals", kind->tagged_enum),
                span, error);
        case MATCH_PATTERN_VARIANT: {
            struct slice_option qualifier = pattern->variant.qualifier;
            struct slice variant = pattern->variant.variant;
            struct slice_list bindings = pattern->variant.bindings;
            if (qualifier.some && !slice_equal(qualifier.value, kind->tagged_enum))
                return sink_err(TEXT("type-match-variant"),
                                format("arm names `{}.{}`, but the match subject is `{}`", qualifier.value,
                                       variant, kind->tagged_enum),
                                span, error);
            const struct slice_slice_types_ty_pair_list_pair *found = nullptr;
            EACH (v, *variants)
                if (slice_equal(v->first, variant)) {
                    found = v;
                    break;
                }
            if (!found) {
                struct slice_list choices = {};
                EACH (v, *variants)
                    PUSH(&choices, format("`{}`", v->first));
                return sink_err(TEXT("type-match-variant"),
                                format("`{}` has no variant `{}`; declared variants: {}", kind->tagged_enum,
                                       variant, slice_join(choices, TEXT(", "))),
                                span, error);
            }
            if (!slice_set_add(covered, variant))
                return sink_err(TEXT("type-match-duplicate"),
                                format("variant `{}` is matched twice", variant), span, error);
            struct slice_types_ty_pair_list fields = found->second;
            if (bindings.count != fields.count)
                return sink_err(TEXT("type-match-arity"),
                                format("variant `{}.{}` carries {} payload value(s), but this arm binds {}",
                                       kind->tagged_enum, variant, fields.count, bindings.count),
                                span, error);
            for (uint32_t i = 0; i < bindings.count; i++)
                if (!slice_is(bindings.at[i], "_"))
                    PUSH(out, {bindings.at[i], types_ty_clone(&fields.at[i].second)});
            return true;
        }
        }
        UNREACHABLE("match pattern kind");
    }
    case MATCH_KIND_STRING:
        switch (pattern->kind) {
        case MATCH_PATTERN_WILDCARD:
            *has_wildcard = true;
            return true;
        case MATCH_PATTERN_STR_LITS:
            EACH (lit, pattern->str_lits)
                if (!slice_set_add(covered, *lit))
                    return sink_err(TEXT("type-match-duplicate"),
                                    format("value `\"{}\"` is matched twice", *lit), span, error);
            return true;
        case MATCH_PATTERN_VARIANT:
            return sink_err(TEXT("type-match-variant"),
                            format("`match` on `string` expects string literal patterns or `_`, found `{}`",
                                   pattern->variant.variant),
                            span, error);
        }
        UNREACHABLE("match pattern kind");
    case MATCH_KIND_STRING_ENUM:
        switch (pattern->kind) {
        case MATCH_PATTERN_WILDCARD:
            *has_wildcard = true;
            return true;
        case MATCH_PATTERN_STR_LITS:
            EACH (lit, pattern->str_lits) {
                if (!slice_list_has(kind->string_enum, *lit)) {
                    struct slice_list choices = {};
                    EACH (v, kind->string_enum)
                        PUSH(&choices, format("`\"{}\"`", *v));
                    return sink_err(TEXT("type-match-variant"),
                                    format("`\"{}\"` is not a member of this enum; allowed values: {}", *lit,
                                           slice_join(choices, TEXT(", "))),
                                    span, error);
                }
                if (!slice_set_add(covered, *lit))
                    return sink_err(TEXT("type-match-duplicate"),
                                    format("value `\"{}\"` is matched twice", *lit), span, error);
            }
            return true;
        case MATCH_PATTERN_VARIANT:
            return sink_err(
                TEXT("type-match-variant"),
                format("`match` on string enum expects string literal patterns or `_`, found `{}`",
                       pattern->variant.variant),
                span, error);
        }
        UNREACHABLE("match pattern kind");
    }
    UNREACHABLE("match kind");
}

// match_arms.rs:342-425
bool match_arms_check_exhaustive(const struct match_kind *kind, struct slice_set covered, bool has_wildcard,
                                 struct syntax_span span, const struct types_shapes *shapes,
                                 struct type_error *error) {
    if (has_wildcard)
        return true;
    switch (kind->kind) {
    case MATCH_KIND_UNKNOWN:
        return true;
    case MATCH_KIND_OUTCOME: {
        struct slice_list required = (kind->outcome.is_mutation || kind->outcome.has_gate)
                                         ? TEXTS(TEXT("Ok"), TEXT("Pending"), TEXT("Failed"), TEXT("Idle"))
                                         : TEXTS(TEXT("Ok"), TEXT("Pending"), TEXT("Failed"));
        struct slice_list missing = {};
        EACH (v, required)
            if (!slice_set_has(covered, *v))
                PUSH(&missing, format("`{}`", *v));
        if (missing.count)
            return sink_err(TEXT("type-match-nonexhaustive"),
                            format("`match` on `{}` is missing outcome arm(s): {}", kind->outcome.name,
                                   slice_join(missing, TEXT(", "))),
                            span, error);
        return true;
    }
    case MATCH_KIND_TAGGED_ENUM: {
        const struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(shapes->tagged_enums, kind->tagged_enum);
        struct slice_list missing = {};
        EACH (v, *variants)
            if (!slice_set_has(covered, v->first))
                PUSH(&missing, format("`{}`", v->first));
        if (missing.count)
            return sink_err(TEXT("type-match-nonexhaustive"),
                            format("`match` on `{}` is missing variant(s): {}", kind->tagged_enum,
                                   slice_join(missing, TEXT(", "))),
                            span, error);
        return true;
    }
    case MATCH_KIND_STRING:
        return sink_err(TEXT("type-match-nonexhaustive"),
                        TEXT("`match` on `string` requires a wildcard arm: `_`"), span, error);
    case MATCH_KIND_STRING_ENUM: {
        struct slice_list missing = {};
        EACH (v, kind->string_enum)
            if (!slice_set_has(covered, *v))
                PUSH(&missing, format("`\"{}\"`", *v));
        if (missing.count)
            return sink_err(
                TEXT("type-match-nonexhaustive"),
                format("`match` on enum is missing value(s): {}", slice_join(missing, TEXT(", "))), span,
                error);
        return true;
    }
    }
    UNREACHABLE("match kind");
}
