// engine/core-eval/src/calls.rs
#include "core-eval.h"

static bool args_mapped_ascii(const struct args *self, bool (*needs)(uint8_t), uint8_t (*conv)(uint8_t),
                              struct slice_option (*fallback)(struct slice, size_t), struct plan_value *out,
                              struct trap *error);
static bool args_same_or(const struct args *self, struct slice_option made, struct plan_value *out,
                         struct trap *error);

static struct plan_value number_value(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value bool_value(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

static bool fail_mismatch(const struct args *self, struct trap *error) {
    *error = args_mismatch(self);
    return false;
}

static bool fail_too_long(const struct args *self, struct trap *error) {
    *error = (struct trap){.kind = TRAP_STRING_TOO_LONG, .string_too_long = {self->pc}};
    return false;
}

// Whether every byte of `text` is ASCII.
static bool ascii_only(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((uint8_t)text.at[i] >= 0x80)
            return false;
    return true;
}

// The length of `text` in UTF-16 code units, as `encode_utf16().count()` gives it.
static size_t utf16_units(struct slice text) {
    size_t units = 0;
    for (uint32_t i = 0; i < text.length;) {
        units += next_code_point(text, &i) >= 0x10000 ? 2 : 1;
    }
    return units;
}

static bool byte_is_upper(uint8_t b) {
    return is_ascii_upper(b);
}
static bool byte_is_lower(uint8_t b) {
    return is_ascii_lower(b);
}
static uint8_t byte_to_lower(uint8_t b) {
    return (uint8_t)ascii_lower(b);
}
static uint8_t byte_to_upper(uint8_t b) {
    return (uint8_t)ascii_upper(b);
}

// The values of a `t` call's named placeholders. A name given twice is a mismatch.
MAP(args_t_values, struct slice, struct slice, slice_order);

static struct slice_option args_t_lookup(void *context, struct slice name) {
    const struct args_t_values *values = context;
    const struct slice *value = args_t_values_get(*values, name);
    return value ? (struct slice_option){true, *value} : (struct slice_option){};
}

// calls.rs:438-442
bool args_calendar_diff(const struct args *self, struct plan_value *out, struct trap *error) {
    struct slice from, to;
    enum calendar_unit unit;
    TRY(args_text(self, 0, &from, error));
    TRY(args_text(self, 1, &to, error));
    TRY(args_calendar_unit(self, &unit, error));
    struct i64_option n = time_calendar_diff(from, to, unit);
    *out = n.some ? plan_value_some(number_value((double)n.value)) : PLAN_VALUE_NONE;
    return true;
}

// calls.rs:444-477
// A mapping that changes nothing answers with its argument, as the current engine does.
static bool args_mapped_ascii(const struct args *self, bool (*needs)(uint8_t), uint8_t (*conv)(uint8_t),
                              struct slice_option (*fallback)(struct slice, size_t), struct plan_value *out,
                              struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    if (ascii_only(text)) {
        if (text.length > MAX_STRING)
            return fail_too_long(self, error);
        bool changes = false;
        for (uint32_t i = 0; i < text.length && !changes; i++)
            changes = needs((uint8_t)text.at[i]);
        if (!changes) {
            *out = plan_value_clone(&self->values.at[0]);
            return true;
        }
        struct u8_list bytes = {};
        for (uint32_t i = 0; i < text.length; i++)
            PUSH(&bytes, conv((uint8_t)text.at[i]));
        *out = plan_value_str(text_of_bytes(bytes));
        return true;
    }
    struct slice_option made = fallback(text, MAX_STRING);
    if (!made.some)
        return fail_too_long(self, error);
    *out = slice_equal(made.value, text) ? plan_value_clone(&self->values.at[0]) : plan_value_str(made.value);
    return true;
}

// calls.rs:478-484
bool args_to_lower_case(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_mapped_ascii(self, byte_is_upper, byte_to_lower, text_lowercase_bounded, out, error);
}

// calls.rs:485-491
bool args_to_upper_case(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_mapped_ascii(self, byte_is_lower, byte_to_upper, text_uppercase_bounded, out, error);
}

// calls.rs:492-494
bool args_sin(const struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(sin(x));
    return true;
}

// calls.rs:495-497
bool args_cos(const struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(cos(x));
    return true;
}

// calls.rs:498-500
bool args_sqrt(const struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(sqrt(x));
    return true;
}

// calls.rs:501-503
bool args_cbrt(const struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(cbrt(x));
    return true;
}

// calls.rs:504-506
bool args_atan2(const struct args *self, struct plan_value *out, struct trap *error) {
    double y, x;
    TRY(args_number(self, 0, &y, error));
    TRY(args_number(self, 1, &x, error));
    *out = number_value(atan2(y, x));
    return true;
}

// calls.rs:507-509
bool args_exp(const struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(exp(x));
    return true;
}

// calls.rs:510-512
bool args_log(const struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(log(x));
    return true;
}

// calls.rs:513-515
bool args_pow(const struct args *self, struct plan_value *out, struct trap *error) {
    double x, y;
    TRY(args_number(self, 0, &x, error));
    TRY(args_number(self, 1, &y, error));
    *out = number_value(pow(x, y));
    return true;
}

// calls.rs:516-518
bool args_depth(const struct args *self, struct plan_value *out, struct trap *error) {
    struct router r;
    TRY(args_router(self, &r, error));
    *out = number_value((double)router_depth(&r));
    return true;
}

// calls.rs:519-523
bool args_params(const struct args *self, struct plan_value *out, struct trap *error) {
    struct router r;
    TRY(args_router(self, &r, error));
    struct slice name;
    TRY(args_text(self, 1, &name, error));
    struct plan_value_list items = {};
    EACH (value, router_params(&r, name))
        PUSH(&items, plan_value_str(*value));
    return calls_keep_list(items, self->pc, out, error);
}

// calls.rs:524-526
bool args_fragment(const struct args *self, struct plan_value *out, struct trap *error) {
    struct route_entry entry;
    TRY(args_entry(self, &entry, error));
    *out = plan_value_str(entry.fragment);
    return true;
}

// calls.rs:527-529
bool args_to_string(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_option text = calls_text_of(&self->values.at[0]);
    if (!text.some)
        return fail_mismatch(self, error);
    *out = text.value;
    return true;
}

// calls.rs:530-539
bool args_length(struct args *self, struct plan_value *out, struct trap *error) {
    size_t n;
    if (self->values.at[0].kind == PLAN_VALUE_LIST) {
        n = self->values.at[0].list.count;
    } else {
        struct slice text;
        TRY(args_text(self, 0, &text, error));
        n = ascii_only(text) ? text.length : text_length(text);
    }
    *out = number_value((double)n);
    return true;
}

// calls.rs:540-551
bool args_range(struct args *self, struct plan_value *out, struct trap *error) {
    double count;
    TRY(args_number(self, 0, &count, error));
    size_t n;
    bool non_finite = false;
    if (!number_range_count(count, &n, &non_finite)) {
        *error = (struct trap){.kind = TRAP_RANGE_COUNT, .range_count = {self->pc, non_finite}};
        return false;
    }
    TRY(args_step(self, n, error));
    struct plan_value_list items = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&items, number_value((double)i));
    *out = plan_value_list(items);
    return true;
}

// calls.rs:552-556
bool args_encode_route_segment(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    struct slice encoded = {};
    struct path_error path = {};
    if (!table_encode_route_segment(text, &encoded, &path)) {
        *error = (struct trap){.kind = TRAP_PATH_PARAMETER, .path_parameter = {self->pc}};
        return false;
    }
    return args_bounded(self, encoded, out, error);
}

// calls.rs:557-574
bool args_join(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_list items;
    TRY(args_items(self, 0, &items, error));
    TRY(args_step(self, items.count, error));
    struct slice separator;
    TRY(args_text(self, 1, &separator, error));
    if (items.count == 1 && plan_value_is_str(&items.at[0])) {
        if (plan_value_text_len(&items.at[0]) > MAX_STRING)
            return fail_too_long(self, error);
        *out = plan_value_clone(&items.at[0]);
        return true;
    }
    struct builder text = {};
    enum join_error failure = JOIN_ERROR_TYPE;
    if (!lists_join_into(items, separator, MAX_STRING, &text, &failure))
        return failure == JOIN_ERROR_TYPE ? fail_mismatch(self, error) : fail_too_long(self, error);
    *out = plan_value_str(built(&text));
    return true;
}

// calls.rs:575-598
bool args_slice(struct args *self, struct plan_value *out, struct trap *error) {
    double start, end;
    TRY(args_number(self, 1, &start, error));
    TRY(args_number(self, 2, &end, error));
    if (self->values.at[0].kind == PLAN_VALUE_LIST) {
        struct plan_value_list kept = {};
        EACH (value, lists_slice(self->values.at[0].list, start, end))
            PUSH(&kept, plan_value_clone(value));
        TRY(args_step(self, kept.count, error));
        return calls_keep_list(kept, self->pc, out, error);
    }
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    if (!ascii_only(text)) {
        *out = plan_value_str(strings_slice(text, start, end));
        return true;
    }
    size_t from = strings_clamp(start, text.length);
    size_t to = strings_clamp(end, text.length);
    if (from >= to)
        *out = plan_value_str(TEXT(""));
    else if (from == 0 && to == text.length)
        *out = plan_value_clone(&self->values.at[0]);
    else
        *out = plan_value_str(slice_range(text, (uint32_t)from, (uint32_t)to));
    return true;
}

// calls.rs:599-607
bool args_includes(struct args *self, struct plan_value *out, struct trap *error) {
    if (self->values.at[0].kind == PLAN_VALUE_LIST) {
        struct plan_value_list xs = self->values.at[0].list;
        struct size_option at = lists_position(xs, &self->values.at[1]);
        TRY(args_step(self, at.some ? at.value + 1 : xs.count, error));
        *out = bool_value(at.some);
        return true;
    }
    struct slice text, needle;
    TRY(args_text(self, 0, &text, error));
    TRY(args_text(self, 1, &needle, error));
    *out = bool_value(slice_contains(text, needle));
    return true;
}

// calls.rs:608-611
bool args_parse_number(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    struct f64_option parsed = number_parse_number(text);
    *out = parsed.some ? plan_value_some(number_value(parsed.value)) : PLAN_VALUE_NONE;
    return true;
}

// calls.rs:612-615
bool args_concat(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_list left, right;
    TRY(args_items(self, 0, &left, error));
    TRY(args_items(self, 1, &right, error));
    TRY(args_step(self, (size_t)left.count + right.count, error));
    return calls_keep_list(lists_concat(left, right), self->pc, out, error);
}

// calls.rs:616-620
bool args_at(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_list xs;
    TRY(args_items(self, 0, &xs, error));
    double index;
    TRY(args_number(self, 1, &index, error));
    struct size_option at = number_at_index(xs.count, index);
    *out = at.some ? plan_value_some(plan_value_clone(&xs.at[at.value])) : PLAN_VALUE_NONE;
    return true;
}

// calls.rs:621-624
bool args_first(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_list xs;
    TRY(args_items(self, 0, &xs, error));
    *out = xs.count ? plan_value_some(plan_value_clone(&xs.at[0])) : PLAN_VALUE_NONE;
    return true;
}

// calls.rs:625-628
bool args_max(struct args *self, struct plan_value *out, struct trap *error) {
    double a, b;
    TRY(args_number(self, 0, &a, error));
    TRY(args_number(self, 1, &b, error));
    *out = number_value(number_js_max(a, b));
    return true;
}

// calls.rs:629-631
bool args_trim(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    return args_part(self, text_trim(text), out, error);
}

// calls.rs:632-635
bool args_first_graphemes(struct args *self, struct plan_value *out, struct trap *error) {
    double count;
    TRY(args_number(self, 1, &count, error));
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    return args_part(self, text_first_graphemes(text, count), out, error);
}

// calls.rs:636-639
bool args_canonical_locale(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    struct slice_option tag = locale_canonical(text);
    *out = plan_value_str(tag.some ? tag.value : (struct slice){});
    return true;
}

// calls.rs:640-644
bool args_normalize(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice name;
    TRY(args_text(self, 1, &name, error));
    struct unicode_form_option form = unicode_form_from_name(name);
    if (!form.some)
        return fail_mismatch(self, error);
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    return args_same_or(self, unicode_normalize(text, form.value, MAX_STRING), out, error);
}

// calls.rs:645-650
bool args_fold_accents(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    return args_same_or(self, unicode_fold_accents(text, MAX_STRING), out, error);
}

// calls.rs:651-663
bool args_graphemes(struct args *self, struct plan_value *out, struct trap *error) {
    // Read from `values` and not `self`, which the steps change.
    struct plan_value_list values = self->values;
    struct slice_option text = plan_value_as_str(&values.at[0]);
    if (!text.some)
        return fail_mismatch(self, error);
    struct plan_value_list segments = {};
    size_t index = 0;
    EACH (segment, text_graphemes(text.value)) {
        TRY(args_step(self, 1, error));
        struct plan_value_list fields = {};
        PUSH(&fields, plan_value_str(*segment));
        PUSH(&fields, number_value((double)index));
        PUSH(&segments, plan_value_record(fields));
        index += utf16_units(*segment);
    }
    return calls_keep_list(segments, self->pc, out, error);
}

// calls.rs:664-668
bool args_is_ideographic(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    *out = bool_value(unicode_is_ideographic(text));
    return true;
}

// calls.rs:670-677
// Text made from the first argument within `MAX_STRING`. An equal text keeps its storage.
static bool args_same_or(const struct args *self, struct slice_option made, struct plan_value *out,
                         struct trap *error) {
    if (!made.some)
        return fail_too_long(self, error);
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    *out = slice_equal(made.value, text) ? plan_value_clone(&self->values.at[0]) : plan_value_str(made.value);
    return true;
}

// calls.rs:679-685
bool args_part(const struct args *self, struct slice part, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    *out = part.length == text.length ? plan_value_clone(&self->values.at[0]) : plan_value_str(part);
    return true;
}

// calls.rs:686-689
bool args_min(struct args *self, struct plan_value *out, struct trap *error) {
    double a, b;
    TRY(args_number(self, 0, &a, error));
    TRY(args_number(self, 1, &b, error));
    *out = number_value(number_js_min(a, b));
    return true;
}

// calls.rs:690-692
bool args_floor(struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(floor(x));
    return true;
}

// calls.rs:693-698
bool args_is_empty(struct args *self, struct plan_value *out, struct trap *error) {
    if (self->values.at[0].kind == PLAN_VALUE_LIST) {
        *out = bool_value(self->values.at[0].list.count == 0);
        return true;
    }
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    *out = bool_value(text.length == 0);
    return true;
}

// calls.rs:699-708
bool args_index_of(struct args *self, struct plan_value *out, struct trap *error) {
    double result;
    if (self->values.at[0].kind == PLAN_VALUE_LIST) {
        struct plan_value_list xs = self->values.at[0].list;
        struct size_option found = lists_index_of(xs, &self->values.at[1]);
        TRY(args_step(self, found.some ? found.value + 1 : xs.count, error));
        result = found.some ? (double)found.value : -1.0;
    } else {
        struct slice text, needle;
        TRY(args_text(self, 0, &text, error));
        TRY(args_text(self, 1, &needle, error));
        result = strings_index_of(text, needle);
    }
    *out = number_value(result);
    return true;
}

// calls.rs:709-712
bool args_round(struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(number_js_round(x));
    return true;
}

// calls.rs:713-715
bool args_ceil(struct args *self, struct plan_value *out, struct trap *error) {
    double x;
    TRY(args_number(self, 0, &x, error));
    *out = number_value(ceil(x));
    return true;
}

// calls.rs:716-718
bool args_starts_with(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text, prefix;
    TRY(args_text(self, 0, &text, error));
    TRY(args_text(self, 1, &prefix, error));
    *out = bool_value(slice_starts(text, prefix));
    return true;
}

// calls.rs:719-726
bool args_escape_html(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    struct slice_option escaped = {};
    struct too_long overflow = {};
    if (!strings_escape_html(text, MAX_STRING, &escaped, &overflow))
        return fail_too_long(self, error);
    *out = escaped.some ? plan_value_str(escaped.value) : plan_value_clone(&self->values.at[0]);
    return true;
}

// calls.rs:727-735
bool args_replace_all(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text, find, with;
    TRY(args_text(self, 0, &text, error));
    TRY(args_text(self, 1, &find, error));
    TRY(args_text(self, 2, &with, error));
    struct slice_option result = {};
    struct too_long overflow = {};
    if (!strings_replace_all_opt(text, find, with, MAX_STRING, &result, &overflow))
        return fail_too_long(self, error);
    *out = result.some ? plan_value_str(result.value) : plan_value_clone(&self->values.at[0]);
    return true;
}

// calls.rs:736-741
bool args_sort_by(struct args *self, struct plan_value *out, struct trap *error) {
    struct bool_option descending = plan_value_as_bool(&self->values.at[2]);
    if (!descending.some)
        return fail_mismatch(self, error);
    struct plan_value_list items, keys;
    TRY(args_items(self, 0, &items, error));
    TRY(args_items(self, 1, &keys, error));
    struct plan_value_list_option sorted = lists_sort_by(items, keys, descending.value);
    if (!sorted.some)
        return fail_mismatch(self, error);
    return calls_keep_list(sorted.value, self->pc, out, error);
}

// calls.rs:742-751
bool args_split(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text, separator;
    TRY(args_text(self, 0, &text, error));
    TRY(args_text(self, 1, &separator, error));
    TRY(args_step(self, core_eval_strings_pieces(text, separator), error));
    struct plan_value_list items = {};
    EACH (part, strings_split(text, separator))
        PUSH(&items, plan_value_str(*part));
    return calls_keep_list(items, self->pc, out, error);
}

// calls.rs:752-754
bool args_encode_uri_component(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text;
    TRY(args_text(self, 0, &text, error));
    return args_bounded(self, url_encode_uri_component(text), out, error);
}

// calls.rs:755-757
bool args_ends_with(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice text, suffix;
    TRY(args_text(self, 0, &text, error));
    TRY(args_text(self, 1, &suffix, error));
    *out = bool_value(slice_ends(text, suffix));
    return true;
}

// calls.rs:758-763
bool args_flat(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_list xs;
    TRY(args_items(self, 0, &xs, error));
    struct size_option depth = lists_flat_len(xs);
    if (!depth.some)
        return fail_mismatch(self, error);
    size_t n = depth.value;
    size_t cost = n > SIZE_MAX - xs.count ? SIZE_MAX : xs.count + n;
    TRY(args_step(self, cost, error));
    return calls_keep_list(lists_flat_with_cap(xs, n), self->pc, out, error);
}

// calls.rs:764-769
bool args_sum(struct args *self, struct plan_value *out, struct trap *error) {
    struct plan_value_list xs;
    TRY(args_items(self, 0, &xs, error));
    TRY(args_step(self, xs.count, error));
    struct f64_option total = lists_sum(xs);
    if (!total.some)
        return fail_mismatch(self, error);
    *out = number_value(total.value);
    return true;
}

// calls.rs:772-792
// The compiler converts placeholder values to strings before calling `t` (LLP 1060 §3).
bool args_t(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice locale, key;
    TRY(args_text(self, 0, &locale, error));
    TRY(args_text(self, 1, &key, error));
    struct plan_value_list pairs;
    TRY(args_items(self, 2, &pairs, error));
    struct slice_option text = plan_localized(self->plan, locale, key);
    if (!text.some)
        return fail_mismatch(self, error);
    struct args_t_values values = {};
    for (uint32_t i = 0; i < pairs.count; i += 2) {
        if (i + 1 == pairs.count)
            return fail_mismatch(self, error);
        struct slice_option name = plan_value_as_str(&pairs.at[i]);
        if (!name.some)
            return fail_mismatch(self, error);
        struct slice_option value = plan_value_as_str(&pairs.at[i + 1]);
        if (!value.some)
            return fail_mismatch(self, error);
        bool fresh = false;
        struct slice *place = args_t_values_entry(&values, name.value, &fresh);
        if (!fresh)
            return fail_mismatch(self, error);
        *place = value.value;
    }
    struct slice_option filled = strings_fill(text.value, args_t_lookup, &values, MAX_STRING);
    if (!filled.some)
        return fail_too_long(self, error);
    *out = plan_value_str(filled.value);
    return true;
}
