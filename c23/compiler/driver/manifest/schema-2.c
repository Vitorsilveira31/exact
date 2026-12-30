// contract/cli/src/manifest/schema.rs
#include "../driver.h"

#define PATTERN_REMEDY TEXT("Repair the manifest schema pattern")

static struct order_option schema_exact_cmp(const struct json *a, const struct json *b);
static bool schema_is_invalid_pattern(const struct preflight_diagnostic *issue);
static bool schema_pattern_is_match(const struct schema_pattern *self, struct slice text);
static struct slice_slice_pair_option schema_split_leading_negative_lookahead(struct slice rest);
static bool schema_pattern_regex(struct slice pattern, struct schema_pattern *out, struct slice *error);
static bool schema_fits_type(const struct json *value, const struct json *node);

// The regexes of a pattern's leading negative lookaheads, and the alternatives of a oneOf or anyOf.
LIST(schema_alternatives, struct preflight_diagnostic_list);

// The number a JSON value holds, of any numeric kind.
static bool schema_as_f64(const struct json *x, double *out) {
    uint64_t whole;
    int64_t negative;
    if (json_is_u64(x, &whole)) {
        *out = (double)whole;
        return true;
    }
    if (json_is_i64(x, &negative)) {
        *out = (double)negative;
        return true;
    }
    return json_is_f64(x, out);
}

// `node[key] == wanted` for a bool.
static bool schema_flag(const struct json *node, struct slice key, bool wanted) {
    const struct json *member = json_get(node, key);
    return member && member->kind == JSON_BOOL && member->boolean == wanted;
}

// `node[key].as_str()`, or else `fallback`.
static struct slice schema_text_or(const struct json *node, struct slice key, struct slice fallback) {
    struct slice text = {};
    const struct json *member = json_get(node, key);
    return member && json_is_text(member, &text) ? text : fallback;
}

static bool schema_is_number(const struct json *x) {
    return x->kind == JSON_UNSIGNED || x->kind == JSON_SIGNED || x->kind == JSON_DOUBLE;
}

// Whether `number` lies on `side` (-1 below, 1 above) of the bound `node[bound]`.
static bool schema_past(const struct json *number, const struct json *node, struct slice bound, int side) {
    const struct json *limit = json_get(node, bound);
    if (!limit || !schema_is_number(limit))
        return false;
    struct order_option order = schema_exact_cmp(number, limit);
    return order.some && order.value == side;
}

// `form.pointer("/properties/kind/<name>")`.
static const struct json *schema_kind_member(const struct json *form, struct slice name) {
    const struct json *properties = json_get(form, TEXT("properties"));
    const struct json *kind = properties ? json_get(properties, TEXT("kind")) : nullptr;
    return kind ? json_get(kind, name) : nullptr;
}

// Whether a form accepts the value's `kind`: its enum lists it, or its const is it.
static bool schema_kind_matches(const struct json *form, const struct json *kind) {
    const struct json *choices = schema_kind_member(form, TEXT("enum"));
    const struct json_list *list = choices ? json_is_array(choices) : nullptr;
    for (uint32_t i = 0; list && i < list->count; i++) {
        if (json_equal(list->at[i], *kind))
            return true;
    }
    const struct json *constant = schema_kind_member(form, TEXT("const"));
    return constant && json_equal(*constant, *kind);
}

// Whether `value` has the manifest schema type `expected`.
static bool schema_fits_name(const struct json *value, struct slice expected) {
    double number = 0;
    if (slice_is(expected, "array"))
        return value->kind == JSON_ARRAY;
    if (slice_is(expected, "object"))
        return value->kind == JSON_OBJECT;
    if (slice_is(expected, "boolean"))
        return value->kind == JSON_BOOL;
    if (slice_is(expected, "string"))
        return value->kind == JSON_STRING;
    if (slice_is(expected, "integer"))
        return schema_as_f64(value, &number) && number - trunc(number) == 0.0;
    if (slice_is(expected, "number"))
        return schema_as_f64(value, &number);
    if (slice_is(expected, "null"))
        return value->kind == JSON_NULL;
    UNREACHABLE("unknown manifest schema type");
}

// schema.rs:197-438
void schema_validate(const struct json *value, const struct json *node, struct slice at,
                     struct issues *issues) {
    struct slice reference;
    const struct json *ref = json_get(node, TEXT("$ref"));
    if (ref && json_is_text(ref, &reference)) {
        struct slice pointer;
        if (!slice_strip_prefix(reference, TEXT("#"), &pointer))
            UNREACHABLE("local schema reference");
        const struct json *target = schema_resolve(pointer);
        if (!target)
            UNREACHABLE("schema reference resolves");
        schema_validate(value, target, at, issues);
        return;
    }

    static const struct slice keywords[] = {TEXT("oneOf"), TEXT("anyOf")};
    for (uint32_t k = 0; k < 2; k++) {
        bool exactly_one = k == 0;
        const struct json *forms_value = json_get(node, keywords[k]);
        const struct json_list *forms = forms_value ? json_is_array(forms_value) : nullptr;
        if (!forms)
            continue;

        struct json_ref_list matching = {};
        for (uint32_t i = 0; i < forms->count; i++) {
            if (schema_fits_type(value, &forms->at[i]))
                PUSH(&matching, &forms->at[i]);
        }
        const struct json *kind = json_get(value, TEXT("kind"));
        if (kind) {
            struct json_ref_list by_kind = {};
            for (uint32_t i = 0; i < matching.count; i++) {
                if (schema_kind_matches(matching.at[i], kind))
                    PUSH(&by_kind, matching.at[i]);
            }
            if (by_kind.count)
                matching = by_kind;
        }

        struct schema_alternatives alternatives = {};
        for (uint32_t i = 0; i < matching.count; i++) {
            struct preflight_diagnostic_list diagnostics = {};
            struct issues inner = issues_new(issues->path, &diagnostics);
            schema_validate(value, matching.at[i], at, &inner);
            PUSH(&alternatives, diagnostics);
        }

        bool invalid = false;
        for (uint32_t i = 0; i < alternatives.count; i++) {
            for (uint32_t j = 0; j < alternatives.at[i].count; j++)
                invalid = invalid || schema_is_invalid_pattern(&alternatives.at[i].at[j]);
        }
        if (invalid) {
            for (uint32_t i = 0; i < alternatives.count; i++) {
                for (uint32_t j = 0; j < alternatives.at[i].count; j++) {
                    if (schema_is_invalid_pattern(&alternatives.at[i].at[j]))
                        PUSH(issues->diagnostics, alternatives.at[i].at[j]);
                }
            }
            return;
        }

        uint32_t accepted = 0;
        for (uint32_t i = 0; i < alternatives.count; i++) {
            if (alternatives.at[i].count == 0)
                accepted++;
        }
        if (accepted == 0 && alternatives.count == 1) {
            EXTEND(issues->diagnostics, alternatives.at[0]);
        } else if (accepted == 0 || (exactly_one && accepted != 1)) {
            issues_add(issues, TEXT("manifest-type"), at,
                       TEXT("Use a value allowed by the manifest schema."));
        }
        return;
    }

    if (!schema_fits_type(value, node)) {
        struct slice code = schema_flag(node, TEXT("x-manifest-value"), true) ? TEXT("manifest-value")
                                                                              : TEXT("manifest-type");
        struct slice message =
            format("Write a value of type {}.", json_print(json_member(node, TEXT("type"))));
        issues_add(issues, code, at, schema_text_or(node, TEXT("x-hint"), message));
        return;
    }

    const struct json *allowed = json_get(node, TEXT("enum"));
    if (allowed) {
        bool listed = false;
        const struct json_list *choices = json_is_array(allowed);
        for (uint32_t i = 0; choices && i < choices->count && !listed; i++)
            listed = json_equal(choices->at[i], *value);
        if (!listed) {
            issues_add(issues, TEXT("manifest-value"), at,
                       format("Choose one of {} instead of {}.", json_print(*allowed), json_print(*value)));
        }
    }

    const struct json *required = json_get(node, TEXT("const"));
    if (required && !json_equal(*value, *required))
        issues_add(issues, TEXT("manifest-value"), at, format("Use {}.", json_print(*required)));

    const struct json *banned = json_get(node, TEXT("not"));
    if (banned) {
        struct preflight_diagnostic_list diagnostics = {};
        struct issues inner = issues_new(issues->path, &diagnostics);
        schema_validate(value, banned, at, &inner);
        if (diagnostics.count == 0) {
            issues_add(
                issues, TEXT("manifest-value"), at,
                schema_text_or(node, TEXT("x-hint"), TEXT("Use a value allowed by the manifest schema.")));
        } else {
            for (uint32_t i = 0; i < diagnostics.count; i++) {
                if (schema_is_invalid_pattern(&diagnostics.at[i]))
                    PUSH(issues->diagnostics, diagnostics.at[i]);
            }
        }
    }

    struct slice text;
    if (json_is_text(value, &text)) {
        uint64_t len = slice_characters(text);
        uint64_t min_length;
        const struct json *min_member = json_get(node, TEXT("minLength"));
        if (min_member && json_is_u64(min_member, &min_length) && len < min_length)
            issues_add(issues, TEXT("manifest-value"), at, TEXT("Write a longer string."));

        struct slice pattern;
        const struct json *pattern_member = json_get(node, TEXT("pattern"));
        if (pattern_member && json_is_text(pattern_member, &pattern)) {
            struct schema_pattern regex;
            struct slice regex_error;
            if (!schema_pattern_regex(pattern, &regex, &regex_error)) {
                issues_add(issues, TEXT("manifest-value"), at,
                           format("{} {}: {}", PATTERN_REMEDY, pattern, regex_error));
            } else if (!schema_pattern_is_match(&regex, text)) {
                struct slice hint = schema_text_or(node, TEXT("x-hint"), TEXT(""));
                issues_add(issues, TEXT("manifest-value"), at,
                           format("Write a string matching {}. {}", pattern, hint));
            }
        }
    }

    if (schema_is_number(value)
        && (schema_past(value, node, TEXT("minimum"), -1)
            || schema_past(value, node, TEXT("maximum"), 1))) {
        issues_add(issues, TEXT("manifest-value"), at,
                   TEXT("Use a number within the manifest schema's range."));
    }

    const struct json_list *items = json_is_array(value);
    if (items) {
        uint64_t min_items, max_items;
        const struct json *min_member = json_get(node, TEXT("minItems"));
        if (min_member && json_is_u64(min_member, &min_items) && items->count < min_items)
            issues_add(issues, TEXT("manifest-value"), at, TEXT("Add the required array entries."));
        const struct json *max_member = json_get(node, TEXT("maxItems"));
        if (max_member && json_is_u64(max_member, &max_items) && items->count > max_items) {
            issues_add(issues, TEXT("manifest-value"), at,
                       format("Use at most {} array entries.", max_items));
        }
        bool unique = schema_flag(node, TEXT("uniqueItems"), true);
        const struct json *item_schema = json_get(node, TEXT("items"));
        for (uint32_t i = 0; i < items->count; i++) {
            const struct json *item = &items->at[i];
            struct slice item_at = format("{}/{}", at, i);
            if (unique) {
                for (uint32_t j = 0; j < i; j++) {
                    if (json_equal(items->at[j], *item)) {
                        issues_add(issues, TEXT("manifest-duplicate"), item_at,
                                   format("Remove duplicate {}.", json_print(*item)));
                        break;
                    }
                }
            }
            if (item_schema)
                schema_validate(item, item_schema, item_at, issues);
        }
    }

    const struct slice_json_map *object = json_is_object(value);
    if (object) {
        const struct json *properties = json_get(node, TEXT("properties"));
        const struct slice_json_map *known = properties ? json_is_object(properties) : nullptr;
        const struct slice_schema_rule_map *top = at.length == 0 ? &SCHEMA.value.properties : nullptr;
        uint64_t max_properties;
        const struct json *max_member = json_get(node, TEXT("maxProperties"));
        if (max_member && json_is_u64(max_member, &max_properties) && object->count > max_properties)
            issues_add(issues, TEXT("manifest-value"), at, TEXT("Remove the excess object members."));

        const struct json *required_member = json_get(node, TEXT("required"));
        const struct json_list *required_list = required_member ? json_is_array(required_member) : nullptr;
        for (uint32_t i = 0; required_list && i < required_list->count; i++) {
            struct slice key;
            if (json_is_text(&required_list->at[i], &key) && !slice_json_map_has(*object, key)) {
                issues_named(issues, TEXT("manifest-required"), format("{}/{}", at, preflight_segment(key)),
                             key, format("Add the required member `{}`.", key));
            }
        }

        const struct json *additional = json_get(node, TEXT("additionalProperties"));
        EACH (member, *object) {
            struct slice pointer = format("{}/{}", at, preflight_segment(member->key));
            // The minimum also depends on the top-level world declaration.
            if (slice_equal(pointer, MANIFEST_ANDROID_MINIMUM))
                continue;
            const struct json *names = json_get(node, TEXT("propertyNames"));
            if (names) {
                struct json key_value = {.kind = JSON_STRING, .string = member->key};
                schema_validate(&key_value, names, pointer, issues);
            }
            const struct json *property = nullptr;
            struct schema_rule *rule = top ? slice_schema_rule_map_get(*top, member->key) : nullptr;
            if (rule)
                property = schema_rule_get(rule);
            else if (known)
                property = slice_json_map_get(*known, member->key);
            if (property) {
                schema_validate(&member->value, property, pointer, issues);
            } else if (schema_flag(node, TEXT("additionalProperties"), false)) {
                struct slice_list names_known = {};
                if (known) {
                    EACH (entry, *known)
                        PUSH(&names_known, entry->key);
                }
                if (top) {
                    EACH (entry, *top)
                        PUSH(&names_known, entry->key);
                }
                issues_unknown(issues, member->key, names_known, at);
            } else if (additional && additional->kind == JSON_OBJECT) {
                schema_validate(&member->value, additional, pointer, issues);
            }
        }
    }
}

// schema.rs:442-459
// Orders two JSON numbers by their values. An integer is compared as an integer, so a bound such
// as `u64::MAX` and the integer after it, which share an `f64`, stay apart.
static struct order_option schema_exact_cmp(const struct json *a, const struct json *b) {
    bool a_whole = a->kind != JSON_DOUBLE, b_whole = b->kind != JSON_DOUBLE;
    if (a_whole && b_whole) {
        __int128 x = a->kind == JSON_SIGNED ? a->negative : (__int128)a->whole;
        __int128 y = b->kind == JSON_SIGNED ? b->negative : (__int128)b->whole;
        return (struct order_option){true, (x > y) - (x < y)};
    }
    if (!a_whole && !b_whole)
        return (struct order_option){true, (a->number > b->number) - (a->number < b->number)};
    const struct json *integer = a_whole ? a : b;
    double fraction = a_whole ? b->number : a->number;
    // A float beyond every integer that a JSON number holds is compared as the nearest of them.
    __int128 whole = fraction >= 0x1p100 ? (__int128)1 << 100 : fraction <= -0x1p100 ? -((__int128)1 << 100) : (__int128)fraction;
    __int128 y = integer->kind == JSON_SIGNED ? integer->negative : (__int128)integer->whole;
    int order = (whole > y) - (whole < y);
    if (!order)
        order = (fraction > (double)whole) - (fraction < (double)whole);
    return (struct order_option){true, a_whole ? -order : order};
}

// schema.rs:463-465
static bool schema_is_invalid_pattern(const struct preflight_diagnostic *issue) {
    return slice_starts(issue->remedy, PATTERN_REMEDY);
}

// schema.rs:473-475
static bool schema_pattern_is_match(const struct schema_pattern *self, struct slice text) {
    if (!regex_is_match(self->positive, text))
        return false;
    EACH (forbidden, self->forbidden)
        if (regex_is_match(*forbidden, text))
            return false;
    return true;
}

// schema.rs:478-511
static struct slice_slice_pair_option schema_split_leading_negative_lookahead(struct slice rest) {
    struct slice body;
    if (!slice_strip_prefix(rest, TEXT("(?!"), &body))
        return (struct slice_slice_pair_option){};
    uint32_t depth = 1;
    bool escaped = false, in_class = false;
    for (uint32_t index = 0; index < body.length; index++) {
        char byte = body.at[index];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (byte == '\\') {
            escaped = true;
            continue;
        }
        if (in_class) {
            if (byte == ']')
                in_class = false;
            continue;
        }
        if (byte == '[') {
            in_class = true;
        } else if (byte == '(') {
            depth++;
        } else if (byte == ')') {
            depth--;
            if (depth == 0)
                return (struct slice_slice_pair_option){true,
                                                        {slice_to(body, index), slice_from(body, index + 1)}};
        }
    }
    return (struct slice_slice_pair_option){};
}

// schema.rs:513-554
static bool schema_pattern_regex(struct slice pattern, struct schema_pattern *out, struct slice *error) {
    struct builder translated = {};
    struct slice rest = pattern, before, escape;
    while (slice_split_once(rest, TEXT("\\"), &before, &escape)) {
        put(&translated, before);
        put_byte(&translated, '\\');
        struct slice tail;
        if (slice_strip_prefix(escape, TEXT("u"), &tail) && tail.length >= 4) {
            struct slice hex = slice_to(tail, 4);
            bool all_hex = true;
            for (uint32_t i = 0; i < 4; i++)
                all_hex = all_hex && is_ascii_hex((unsigned char)hex.at[i]);
            if (all_hex) {
                put(&translated, TEXT("u{"));
                put(&translated, hex);
                put(&translated, TEXT("}"));
                rest = slice_from(escape, 5);
                continue;
            }
        }
        if (escape.length == 0) {
            rest = (struct slice){};
            break;
        }
        uint32_t offset = 0;
        put_code_point(&translated, next_code_point(escape, &offset));
        rest = slice_from(escape, offset);
    }
    put(&translated, rest);
    struct slice text = slice_replace(built(&translated), TEXT("(?![\\s\\S])"), TEXT("\\z"));

    struct slice anchored;
    if (slice_strip_prefix(text, TEXT("^"), &anchored)) {
        struct regex_ref_list forbidden = {};
        struct slice_slice_pair_option look;
        while ((look = schema_split_leading_negative_lookahead(anchored)).some) {
            struct regex *inner;
            TRY(regex_new(format("^(?:{})", look.value.first), &inner, error));
            PUSH(&forbidden, inner);
            anchored = look.value.second;
        }
        if (forbidden.count) {
            struct regex *positive;
            TRY(regex_new(format("^{}", anchored), &positive, error));
            out->positive = positive;
            out->forbidden = forbidden;
            return true;
        }
    }
    struct regex *positive;
    TRY(regex_new(text, &positive, error));
    out->positive = positive;
    out->forbidden = (struct regex_ref_list){};
    return true;
}

// schema.rs:772-788
static bool schema_fits_type(const struct json *value, const struct json *node) {
    const struct json *type = json_get(node, TEXT("type"));
    if (!type)
        return true;
    struct slice name;
    if (json_is_text(type, &name))
        return schema_fits_name(value, name);
    const struct json_list *types = json_is_array(type);
    if (!types)
        return true;
    for (uint32_t i = 0; i < types->count; i++) {
        if (json_is_text(&types->at[i], &name) && schema_fits_name(value, name))
            return true;
    }
    return false;
}
