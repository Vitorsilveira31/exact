// session/src/test_value.rs
#include "contract-test.h"
#include "contract-test-streams.h"
#include "../base/file.h"

static bool refuse(struct slice *error, struct slice why) {
    *error = why;
    return false;
}

static const struct sources_row *source_named(const struct plan *plan, struct slice name) {
    const struct sources_row *share = nullptr;
    EACH (source, plan->sources) {
        struct slice declared = plan_str(plan, source->name);
        if (slice_equal(declared, name))
            return source;
        if (slice_is(name, "share") && slice_equal(declared, SHARE_SEND))
            share = source;
    }
    if (share)
        return share;
    const struct sources_row *renamed = nullptr;
    EACH (module, plan->modules) {
        if (slice_equal(plan_str(plan, module->declared), name)) {
            const struct sources_row *source = &plan->sources.at[module->source];
            if (renamed && renamed != source)
                return nullptr;
            renamed = source;
        }
    }
    return renamed;
}

static const struct plan_value *root_value(struct contract_test *t, struct slice name, struct u32_option *type) {
    const struct plan *plan = t->plan;
    EACH (slot, plan->slots) {
        if (!slot->owner.some && slice_equal(plan_str(plan, slot->name), name)) {
            *type = (struct u32_option){true, slot->ty};
            return core_engine_core_engine_slot_by_name(t->engine, name);
        }
    }
    EACH (derive, plan->derives) {
        if (!derive->owner.some && !derive->unsettled && slice_equal(plan_str(plan, derive->name), name)) {
            *type = (struct u32_option){true, derive->ty};
            return core_engine_core_engine_derive_by_name(t->engine, name);
        }
    }
    EACH (resource, plan->resources) {
        if (slice_equal(plan_str(plan, resource->name), name)) {
            *type = (struct u32_option){true, resource->ty};
            return core_engine_core_engine_resource_by_name(t->engine, name);
        }
    }
    return nullptr;
}

static bool resolve(struct contract_test *t, struct slice path, bool sent,
                    struct plan_value *out, struct slice *error, bool *missing) {
    struct slice_list parts = slice_split(path, TEXT("."));
    if (!parts.count)
        return refuse(error, TEXT("expected a state path"));
    struct slice root = parts.at[0];
    const struct plan *plan = t->plan;
    const struct plan_value *value;
    uint32_t ty, next = 1;
    if (sent) {
        const struct sources_row *source = source_named(plan, root);
        if (!source)
            return refuse(error, format("no source named {:?}", root));
        const struct state_state *state = t->engine->session.some
            ? mounted_state_as_ref(&t->engine->session.value.state) : nullptr;
        if (!state || (!state->sent && plan->mutations.count))
            return refuse(error, TEXT("Committed sends are unavailable"));
        const struct u64_plan_value_list_pair *send = state->sent
            ? u32_u64_plan_value_list_pair_map_get(*state->sent, source->name.value) : nullptr;
        if (next == parts.count) {
            *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = send ? (double)send->first : 0};
            return true;
        }
        uint32_t index;
        if (!slice_u32(parts.at[next++], &index))
            return refuse(error, TEXT("use a zero-based argument index"));
        if (index >= source->params.len)
            return refuse(error, format("no argument {}", index));
        if (!send || index >= send->second.count)
            return refuse(error, format("no committed send to {}", root));
        ty = plan->source_params.at[source->params.start + index].ty;
        value = &send->second.at[index];
    } else {
        struct u32_option type = {};
        value = root_value(t, root, &type);
        if (!type.some)
            return refuse(error, format("no root observation named {:?}", root));
        ty = type.value;
    }
    // A missing element does not excuse a malformed later segment of the path.
    struct slice absent = TEXT("no committed value");
    for (uint32_t depth = 0; depth <= BYTECODE_MAX_VALUE_DEPTH; depth++) {
        if (next == parts.count) {
            if (!value) {
                if (missing)
                    *missing = true;
                return refuse(error, absent);
            }
            *out = *value;
            return true;
        }
        struct slice part = parts.at[next];
        const struct types_row *type = plan_type(plan, ty);
        if (type->kind == TYPE_KIND_OPTION) {
            if (!type->elem.some || (value && value->kind != PLAN_VALUE_OPTION))
                return refuse(error, TEXT("missing option value"));
            ty = type->elem.value;
            if (value) {
                value = value->option;
                if (!value)
                    absent = format("cannot read {:?} through none", part);
            }
            continue;
        }
        next++;
        if (type->kind == TYPE_KIND_RECORD) {
            uint32_t index = 0;
            for (; index < type->fields.len; index++) {
                const struct fields_row *field = &plan->fields.at[type->fields.start + index];
                if (slice_equal(plan_str(plan, field->name), part)) {
                    ty = field->ty;
                    break;
                }
            }
            if (index == type->fields.len)
                return refuse(error, format("unknown field {:?}", part));
            if (value) {
                if (value->kind != PLAN_VALUE_RECORD || index >= value->record.count)
                    return refuse(error, TEXT("missing field value"));
                value = &value->record.at[index];
            }
            continue;
        }
        if (type->kind != TYPE_KIND_LIST)
            return refuse(error, format("cannot read {:?} through a scalar", part));
        if (value && value->kind != PLAN_VALUE_LIST)
            return refuse(error, TEXT("missing list value"));
        if (slice_is(part, "length")) {
            if (next < parts.count)
                return refuse(error, format("cannot read {:?} through a list's length", parts.at[next]));
            if (!value) {
                if (missing)
                    *missing = true;
                return refuse(error, absent);
            }
            *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = value->list.count};
            return true;
        }
        uint32_t index;
        if (!slice_u32(part, &index) || (part.length > 1 && slice_starts(part, TEXT("0")))
            || slice_starts(part, TEXT("+")))
            return refuse(error, format("invalid list index {:?}: use a position or `length`", part));
        if (!type->elem.some)
            return refuse(error, TEXT("missing list element type"));
        ty = type->elem.value;
        if (value) {
            if (index >= value->list.count) {
                absent = format("index {} outside list of length {}", index, value->list.count);
                value = nullptr;
            } else
                value = &value->list.at[index];
        }
    }
    return refuse(error, TEXT("state path exceeds the value depth limit"));
}

static bool literal(const struct expr *expr, struct plan_value *out, struct slice *error) {
    switch (expr->kind) {
    case EXPR_NUMBER:
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = expr->number.value};
        return true;
    case EXPR_BOOL:
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = expr->bool_.value};
        return true;
    case EXPR_STR:
        *out = plan_value_str(expr->str.text);
        return true;
    case EXPR_NONE:
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        return true;
    case EXPR_SOME:
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = NEW(struct plan_value)};
        return literal(expr->some.value, out->option, error);
    case EXPR_LIST:
        *out = (struct plan_value){.kind = PLAN_VALUE_LIST};
        EACH (item, expr->list.items) {
            struct plan_value member;
            TRY(literal(item, &member, error));
            PUSH(&out->list, member);
        }
        return true;
    default:
        return refuse(error, TEXT("expected a state literal"));
    }
}

static const struct plan_value *unwrapped(const struct plan_value *v) {
    while (v->kind == PLAN_VALUE_OPTION && v->option)
        v = v->option;
    return v;
}

static struct slice describe(const struct plan_value *v, bool actual) {
    switch (v->kind) {
    case PLAN_VALUE_STR:
        return format("{:?}", v->str);
    case PLAN_VALUE_NUMBER:
        return format("{}", v->number);
    case PLAN_VALUE_BOOL:
        return v->bool_ ? TEXT("true") : TEXT("false");
    case PLAN_VALUE_OPTION:
        return v->option ? format("some({})", describe(v->option, actual)) : TEXT("none");
    case PLAN_VALUE_LIST: {
        if (actual)
            return format("a list of length {}", v->list.count);
        struct slice_list values = {};
        EACH (item, v->list)
            PUSH(&values, describe(item, false));
        return format("[{}]", slice_join(values, TEXT(", ")));
    }
    case PLAN_VALUE_RECORD:
        return TEXT("a record");
    case PLAN_VALUE_UNIT:
        return TEXT("unit");
    }
}

static bool matches(const struct plan_value *actual, const struct plan_value *want) {
    // An explicit some and the elements of a literal list preserve their option wrappers.
    return plan_value_equal(want->kind == PLAN_VALUE_OPTION && want->option ? actual : unwrapped(actual), want);
}

static bool compare(struct contract_test *t, struct slice path, bool sent, enum state_comparison comparison,
                    const struct expr *expr, struct slice *error) {
    struct plan_value observed, expected;
    TRY(resolve(t, path, sent, &observed, error, nullptr));
    const struct plan_value *value = unwrapped(&observed);
    if (!sent && comparison == STATE_COMPARISON_EQUAL && expr->kind == EXPR_IDENT) {
        struct slice other = expr->ident.name;
        if (!resolve(t, other, false, &expected, error, nullptr))
            return refuse(error, format("{}: {}", other, *error));
        const struct plan_value *right = unwrapped(&expected);
        if (value->kind == PLAN_VALUE_LIST || right->kind == PLAN_VALUE_LIST
            || value->kind == PLAN_VALUE_RECORD || right->kind == PLAN_VALUE_RECORD
            || value->kind == PLAN_VALUE_UNIT || right->kind == PLAN_VALUE_UNIT)
            return refuse(error, TEXT("compare scalar state paths"));
        if (plan_value_equal(value, right))
            return true;
        return refuse(error, format("expected {} ({}) == state {} ({})", path, describe(value, true),
                                    other, describe(right, true)));
    }
    TRY(literal(expr, &expected, error));
    struct slice wanted;
    switch (comparison) {
    case STATE_COMPARISON_EQUAL:
        if (matches(&observed, &expected))
            return true;
        if (expected.kind == PLAN_VALUE_LIST && value->kind == PLAN_VALUE_LIST) {
            if (expected.list.count != value->list.count)
                return refuse(error, format("expected a list of length {}, got {}", expected.list.count,
                                            describe(value, true)));
            for (uint32_t i = 0; i < value->list.count; i++)
                if (!plan_value_equal(&expected.list.at[i], &value->list.at[i]))
                    return refuse(error, format("index {}: expected {}, got {}", i,
                                                describe(&expected.list.at[i], false),
                                                describe(&value->list.at[i], true)));
        }
        wanted = format("== {}", describe(&expected, false));
        break;
    case STATE_COMPARISON_IN: {
        if (expected.kind != PLAN_VALUE_LIST)
            return refuse(error, TEXT("invalid state comparison"));
        struct slice_list alternatives = {};
        EACH (item, expected.list) {
            if (matches(&observed, item))
                return true;
            PUSH(&alternatives, describe(item, false));
        }
        wanted = format("one of {}", slice_join(alternatives, TEXT(", ")));
        break;
    }
    case STATE_COMPARISON_AT_LEAST:
    case STATE_COMPARISON_AT_MOST: {
        if (expected.kind != PLAN_VALUE_NUMBER)
            return refuse(error, TEXT("invalid state comparison"));
        if (value->kind != PLAN_VALUE_NUMBER)
            return refuse(error, format("expected a number, got {}", describe(value, true)));
        bool lower = comparison == STATE_COMPARISON_AT_LEAST;
        if (lower ? value->number >= expected.number : value->number <= expected.number)
            return true;
        wanted = format("{} {}", lower ? TEXT(">=") : TEXT("<="), expected.number);
        break;
    }
    }
    return refuse(error, format("expected {}, got {}", wanted, describe(&observed, true)));
}

bool contract_test_state(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    bool sent = step->kind == TEST_STEPS_STEP_EXPECT_SENT;
    struct slice path = sent ? step->expect_sent.path : step->expect_state.name;
    const struct expr *value = sent ? &step->expect_sent.value : &step->expect_state.value;
    if (sent) {
        struct slice source, rest;
        if (slice_split_once(path, TEXT("."), &source, &rest) && contract_test_local_stream(t->plan, source))
            return refuse(error, format("sent {}: The runner keeps no arguments for the local stream `{}`. "
                                        "Count its subscriptions with `expect sent {} times == N`.", path, source, source));
        if (value->kind == EXPR_NUMBER && contract_test_local_stream(t->plan, path)) {
            uint32_t count = contract_test_stream_subscription_count(t, path);
            return count == value->number.value
                || refuse(error, format("sent {}: expected {} subscriptions to {}, got {}",
                                        path, value->number.value, path, count));
        }
    }
    if (compare(t, path, sent, sent ? STATE_COMPARISON_EQUAL : step->expect_state.comparison, value, error))
        return true;
    *error = format("{} {}: {}", sent ? TEXT("sent") : TEXT("state"), path, *error);
    return false;
}

static struct slice last_seen(const struct plan_value *value) {
    value = unwrapped(value);
    switch (value->kind) {
    case PLAN_VALUE_LIST:
        return value->list.count ? TEXT("a nonempty list") : TEXT("[]");
    case PLAN_VALUE_RECORD:
        return TEXT("the current value is a record");
    case PLAN_VALUE_UNIT:
        return TEXT("expected a scalar or list");
    default:
        return describe(value, true);
    }
}

bool contract_test_until(struct contract_test *t, struct slice arg, struct slice *error) {
    struct slice rest, path, condition, encoded, bound;
    if (!slice_strip_prefix(arg, TEXT("until state "), &rest))
        return refuse(error, TEXT("`clock until` takes `state <path> == <literal> within <ms>`"));
    if (!slice_split_once(rest, TEXT(" == "), &path, &condition))
        return refuse(error, TEXT("`clock until` takes `state <path> == <literal> within <ms>`"));
    if (!slice_rsplit_once(condition, TEXT(" within "), &encoded, &bound))
        return refuse(error, TEXT("missing `within <ms>`"));
    uint64_t within_ms;
    if (!slice_u64(bound, &within_ms) || within_ms < 1 || within_ms > 3600000)
        return refuse(error, TEXT("`within` takes positive whole milliseconds up to an hour"));

    struct json json;
    struct slice parse_error;
    if (!json_parse(encoded, &json, &parse_error))
        return refuse(error, TEXT("`clock until state` needs a scalar literal"));
    struct plan_value expected = {};
    switch (json.kind) {
    case JSON_NULL:
        expected.kind = PLAN_VALUE_OPTION;
        break;
    case JSON_BOOL:
        expected = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = json.boolean};
        break;
    case JSON_UNSIGNED:
    case JSON_SIGNED:
    case JSON_DOUBLE:
        if (!json_is_f64(&json, &expected.number) || !isfinite(expected.number))
            return refuse(error, TEXT("expected a finite number"));
        expected.kind = PLAN_VALUE_NUMBER;
        break;
    case JSON_STRING:
        expected = plan_value_str(json.string);
        break;
    default:
        return refuse(error, TEXT("`clock until state` needs a scalar literal"));
    }

    int64_t started = clock_monotonic();
    int64_t duration = (int64_t)within_ms * 1000000;
    int64_t deadline = started > INT64_MAX - duration ? INT64_MAX : started + duration;
    for (;;) {
        struct plan_value observed;
        struct slice why = {};
        bool missing = false;
        bool read = resolve(t, path, false, &observed, &why, &missing);
        if (!read && !missing)
            return refuse(error, format("clock {}: {}", arg, why));
        if (read && matches(&observed, &expected))
            return true;
        if (t->before_data) {
            TRY(contract_test_data_turn(t, error));
            continue;
        }
        int64_t remaining = deadline - clock_monotonic();
        if (remaining <= 0)
            return refuse(error, format("clock {}: not within the bound; last seen: {}",
                                        arg, read ? last_seen(&observed) : why));
        pause_for(remaining);
    }
}
