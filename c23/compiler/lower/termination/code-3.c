// contract/lower/src/termination/code.rs
#include "../lower.h"
#include "../../../engine/real.h"

enum : uint64_t { PRINTED_SCALAR = 32 };

// Rust's `total_cmp`: the order of the bits of a double, with negative numbers reversed.
static int64_t termination_total_key(double x) {
    union {
        double d;
        int64_t i;
    } bits = {.d = x};
    return bits.i ^ (int64_t)((uint64_t)(bits.i >> 63) >> 1);
}

static struct f64_option termination_finite_trunc(struct f64_option n) {
    if (!n.some || !isfinite(n.value))
        return (struct f64_option){};
    return (struct f64_option){true, trunc(n.value)};
}

// `as u64` of a float saturates.
static uint64_t termination_saturating_u64(double x) {
    if (!(x > 0.0))
        return 0;
    if (x >= 18446744073709551616.0)
        return UINT64_MAX;
    return (uint64_t)x;
}

// code.rs:680-975
struct evaluation_bool_pair termination_pass_call(struct termination_pass *self, enum stdlib f,
                                                  struct lower_values_value_list args,
                                                  struct code_page page) {
    struct lower_values_value first = args.count ? args.at[0] : termination_pass_other(self);
    struct lower_values_value second = args.count > 1 ? args.at[1] : termination_pass_other(self);
    struct termination_input input = {.kind = TERMINATION_INPUT_PLAN_VALUE};
    EACH (arg, args)
        input = values_prefer(input, arg->input);
    struct size_option steps = {};
    struct lower_values_value value = {};
    switch (f) {
    case STDLIB_RANGE: {
        size_t count = first.size;
        struct f64_option n = lower_values_value_number(first);
        if (n.some && (!isfinite(n.value) || n.value < 0.0 || n.value - trunc(n.value) != 0.0))
            count = values_graph_input(&self->graph, input);
        steps = (struct size_option){true, count};
        struct lower_values_value item =
            lower_values_value_measured(count, (struct values_form){VALUES_FORM_NONNEGATIVE}, input);
        size_t size = values_graph_range_size(&self->graph, count);
        value = termination_pass_list(self, size, item, input);
        break;
    }
    case STDLIB_SPLIT: {
        first.size = values_graph_split_text(&self->graph, first.size);
        size_t count;
        if (second.literal.kind == VALUES_LITERAL_TEXT
            && plan_str(self->plan, second.literal.text).length == 0)
            count = first.size;
        else if (first.literal.kind == VALUES_LITERAL_TEXT && second.literal.kind == VALUES_LITERAL_TEXT) {
            if (plan_str(self->plan, first.literal.text).length
                < plan_str(self->plan, second.literal.text).length)
                count = ONE;
            else
                count = values_graph_pair(&self->graph, VALUES_OP_SUM, first.size, ONE);
        } else {
            count = values_graph_pair(&self->graph, VALUES_OP_SUM, first.size, ONE);
        }
        steps = (struct size_option){true, count};
        struct lower_values_value item =
            lower_values_value_measured(first.size, (struct values_form){VALUES_FORM_TEXT}, input);
        value = termination_pass_list(self, count, item, input);
        break;
    }
    // At most one cluster for each UTF-16 unit, and all of the text in one.
    case STDLIB_GRAPHEMES: {
        size_t count = values_graph_split_text(&self->graph, first.size);
        steps = (struct size_option){true, count};
        struct lower_values_value segment =
            lower_values_value_measured(count, (struct values_form){VALUES_FORM_TEXT}, input);
        struct lower_values_value index =
            lower_values_value_measured(count, (struct values_form){VALUES_FORM_NONNEGATIVE}, input);
        struct lower_values_value item =
            termination_pass_record(self, LIST_OF(struct lower_values_value_list, segment, index));
        value = termination_pass_list(self, count, item, input);
        break;
    }
    case STDLIB_JOIN: {
        steps = (struct size_option){true, first.size};
        struct lower_values_value item = termination_pass_element(self, first);
        size_t text;
        struct type_kind_option kind = termination_pass_kind(self, item);
        if (kind.some && kind.value == TYPE_KIND_STRING) {
            text = item.size;
        } else {
            size_t printed_scalar = values_graph_number(&self->graph, PRINTED_SCALAR);
            text = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, item.size, printed_scalar);
        }
        size_t per_item = values_graph_pair(&self->graph, VALUES_OP_SUM, text, second.size);
        size_t size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, first.size, per_item);
        value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
        break;
    }
    case STDLIB_SLICE: {
        struct f64_option start = termination_finite_trunc(lower_values_value_number(second));
        struct f64_option exact_end = args.count > 2
                                          ? termination_finite_trunc(lower_values_value_number(args.at[2]))
                                          : (struct f64_option){};
        size_t size = first.size;
        if (page.kind == CODE_PAGE_END) {
            // One more than the width: adding it to a fractional offset
            // can round up to the next integer. An offset below zero
            // counts from the tail, so an end at or above zero only
            // shortens the slice.
            size_t cap = values_graph_number(&self->graph, page.end + 1);
            size = values_graph_pair(&self->graph, VALUES_OP_MINIMUM, size, cap);
        }
        // The end is absolute if nonnegative. A negative start
        // leaves at most its distance from the tail.
        if (exact_end.some && exact_end.value >= 0.0) {
            double lower = start.some && start.value >= 0.0 ? start.value : 0.0;
            size_t cap = values_graph_number(&self->graph,
                                             termination_saturating_u64(fmax(exact_end.value - lower, 0.0)));
            size = values_graph_pair(&self->graph, VALUES_OP_MINIMUM, size, cap);
        } else if (args.count > 2 && lower_values_value_nonnegative(args.at[2])) {
            size = values_graph_pair(&self->graph, VALUES_OP_MINIMUM, size, args.at[2].size);
        }
        if (start.some && start.value < 0.0) {
            size_t cap = values_graph_number(&self->graph, termination_saturating_u64(-start.value));
            size = values_graph_pair(&self->graph, VALUES_OP_MINIMUM, size, cap);
        }
        if (lower_values_value_uses_list(first, self->plan))
            steps = (struct size_option){true, size};
        first.size = size;
        first.literal = (struct values_literal){.kind = VALUES_LITERAL_OTHER};
        value = first;
        break;
    }
    case STDLIB_CONCAT: {
        size_t size = values_graph_pair(&self->graph, VALUES_OP_SUM, first.size, second.size);
        if (lower_values_value_uses_list(first, self->plan)) {
            steps = (struct size_option){true, size};
            struct lower_values_value item = termination_pass_element(self, first);
            struct lower_values_value more = termination_pass_element(self, second);
            item = termination_pass_join(self, item, more);
            value = termination_pass_list(self, size, item, input);
        } else {
            value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
        }
        break;
    }
    case STDLIB_FLAT: {
        struct lower_values_value inner = termination_pass_element(self, first);
        size_t size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, first.size, inner.size);
        size_t steps_size = values_graph_pair(&self->graph, VALUES_OP_SUM, first.size, size);
        steps = (struct size_option){true, steps_size};
        struct lower_values_value item = termination_pass_element(self, inner);
        value = termination_pass_list(self, size, item, input);
        break;
    }
    case STDLIB_INCLUDES:
    case STDLIB_INDEX_OF: {
        if (lower_values_value_uses_list(first, self->plan))
            steps = (struct size_option){true, first.size};
        if (f == STDLIB_INDEX_OF)
            value = lower_values_value_measured(first.size, (struct values_form){VALUES_FORM_NUMBER}, input);
        else
            value = termination_pass_other(self);
        break;
    }
    case STDLIB_SUM: {
        steps = (struct size_option){true, first.size};
        struct lower_values_value item = termination_pass_element(self, first);
        size_t size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, first.size, item.size);
        value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER}, input);
        break;
    }
    case STDLIB_SORT_BY:
        value = first;
        break;
    case STDLIB_LENGTH:
        value = lower_values_value_measured(first.size, (struct values_form){VALUES_FORM_NONNEGATIVE}, input);
        break;
    case STDLIB_FIRST:
    case STDLIB_AT: {
        struct lower_values_value item = termination_pass_element(self, first);
        value = termination_pass_option(self, item);
        break;
    }
    case STDLIB_MIN:
    case STDLIB_MAX: {
        struct f64_option a = lower_values_value_number(first);
        struct f64_option b = lower_values_value_number(second);
        if (a.some && b.some) {
            double result;
            if (isnan(a.value) || isnan(b.value))
                result = NAN;
            else if (f == STDLIB_MIN)
                result = termination_total_key(a.value) <= termination_total_key(b.value) ? a.value : b.value;
            else
                result = termination_total_key(a.value) >= termination_total_key(b.value) ? a.value : b.value;
            struct lower_values_value number = termination_pass_number(self, result);
            return (struct evaluation_bool_pair){.first = {.value = number, .steps = ZERO}, .second = false};
        }
        enum values_op op = f == STDLIB_MIN ? VALUES_OP_MINIMUM : VALUES_OP_MAXIMUM;
        size_t size = values_graph_pair(&self->graph, op, first.size, second.size);
        value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER}, input);
        break;
    }
    case STDLIB_FLOOR:
    case STDLIB_ROUND:
    case STDLIB_CEIL: {
        struct f64_option n = lower_values_value_number(first);
        if (n.some) {
            double result;
            if (f == STDLIB_FLOOR) {
                result = floor(n.value);
            } else if (f == STDLIB_CEIL) {
                result = ceil(n.value);
            } else if (isfinite(n.value)) {
                // Nearest with ties toward positive infinity, keeping -0.
                double floor_value = floor(n.value);
                result = n.value - floor_value >= 0.5 ? floor_value + 1.0 : floor_value;
                if (result == 0.0)
                    result = copysign(result, n.value);
            } else {
                result = n.value;
            }
            value = termination_pass_number(self, result);
        } else {
            value = lower_values_value_measured(first.size, (struct values_form){VALUES_FORM_NUMBER}, input);
        }
        break;
    }
    case STDLIB_SQRT:
    case STDLIB_CBRT: {
        struct f64_option n = lower_values_value_number(first);
        if (n.some && f == STDLIB_CBRT)
            value = termination_pass_number(self, real_cbrt(n.value));
        else if (n.some)
            value = termination_pass_number(self, math_sqrt(n.value));
        else {
            size_t size = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, ONE, first.size);
            value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER}, input);
        }
        break;
    }
    case STDLIB_EXP:
    case STDLIB_LOG:
    case STDLIB_POW:
    case STDLIB_ATAN2: {
        struct f64_option a = lower_values_value_number(first);
        struct f64_option b = lower_values_value_number(second);
        if (f == STDLIB_EXP && a.some)
            value = termination_pass_number(self, math_exp(a.value));
        else if (f == STDLIB_LOG && a.some)
            value = termination_pass_number(self, real_log(a.value));
        else if (f == STDLIB_POW && a.some && b.some)
            value = termination_pass_number(self, real_pow(a.value, b.value));
        else if (f == STDLIB_ATAN2 && a.some && b.some)
            value = termination_pass_number(self, real_atan2(a.value, b.value));
        else if (f == STDLIB_ATAN2) {
            size_t size = values_graph_number(&self->graph, 4);
            value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER}, input);
        } else if (f == STDLIB_LOG) {
            size_t size = values_graph_number(&self->graph, 710);
            value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER}, input);
        } else {
            value =
                termination_pass_unknown_call(self, (struct values_form){VALUES_FORM_NUMBER}, args, input);
        }
        break;
    }
    case STDLIB_SIN:
    case STDLIB_COS:
        value = lower_values_value_measured(ONE, (struct values_form){VALUES_FORM_NUMBER}, input);
        break;
    case STDLIB_TRIM:
    case STDLIB_FIRST_GRAPHEMES:
    case STDLIB_CANONICAL_LOCALE:
        value = lower_values_value_measured(first.size, (struct values_form){VALUES_FORM_TEXT}, input);
        break;
    // One UTF-16 unit becomes at most three, as `ΐ` does in uppercase.
    // The accent fold keeps at most three for each of U+1D160's two.
    case STDLIB_TO_LOWER_CASE:
    case STDLIB_TO_UPPER_CASE:
    case STDLIB_FOLD_ACCENTS: {
        size_t three = values_graph_number(&self->graph, 3);
        size_t size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, first.size, three);
        value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
        break;
    }
    // UAX #15's largest expansions in UTF-16: `U+1F82` in NFD, `U+FDFA` in NFKC.
    case STDLIB_NORMALIZE: {
        uint64_t growth = 18;
        if (second.literal.kind == VALUES_LITERAL_TEXT
            && !slice_contains(plan_str(self->plan, second.literal.text), TEXT("K")))
            growth = 4;
        size_t growth_size = values_graph_number(&self->graph, growth);
        size_t size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, first.size, growth_size);
        value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
        break;
    }
    case STDLIB_REPLACE_ALL: {
        struct lower_values_value with = args.count > 2 ? args.at[2] : termination_pass_other(self);
        size_t size;
        uint32_t old_units = second.literal.kind == VALUES_LITERAL_TEXT
                                 ? utf16_length(plan_str(self->plan, second.literal.text))
                                 : 0;
        if (second.literal.kind == VALUES_LITERAL_TEXT && with.literal.kind == VALUES_LITERAL_TEXT
            && old_units > 0) {
            uint64_t new_units = utf16_length(plan_str(self->plan, with.literal.text));
            uint64_t growth = new_units / old_units + (new_units % old_units != 0);
            if (growth < 1)
                growth = 1;
            size_t growth_size = values_graph_number(&self->graph, growth);
            size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, first.size, growth_size);
        } else {
            // An empty pattern matches at both ends and between any two units.
            size_t gaps = values_graph_pair(&self->graph, VALUES_OP_SUM, first.size, ONE);
            size_t each = values_graph_pair(&self->graph, VALUES_OP_SUM, with.size, ONE);
            size = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, gaps, each);
        }
        value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
        break;
    }
    case STDLIB_STACK:
        value = termination_pass_visits(self);
        break;
    case STDLIB_TOP:
    case STDLIB_OPEN:
    case STDLIB_PUSH:
    case STDLIB_REPLACE:
    case STDLIB_BACK:
    case STDLIB_SELECT:
    case STDLIB_GO:
    case STDLIB_RESET:
    case STDLIB_DEPTH:
        value = termination_pass_opaque(self, (struct termination_input){.kind = TERMINATION_INPUT_ROUTE});
        break;
    case STDLIB_PARAMS:
    case STDLIB_SEARCH_PARAM: {
        struct str_id_option key = {};
        if (second.literal.kind == VALUES_LITERAL_TEXT)
            key = (struct str_id_option){true, second.literal.text};
        if (f == STDLIB_PARAMS) {
            struct termination_input route = {.kind = TERMINATION_INPUT_ROUTE_PARAMETER,
                                              .route_parameter = key};
            size_t size = values_graph_input(&self->graph, route);
            struct lower_values_value item =
                termination_pass_unknown(self, (struct values_form){VALUES_FORM_TEXT}, route);
            value = termination_pass_list(self, size, item, route);
        } else {
            struct termination_input query = {.kind = TERMINATION_INPUT_QUERY, .query = key};
            value = termination_pass_unknown(self, (struct values_form){VALUES_FORM_TEXT}, query);
        }
        break;
    }
    case STDLIB_FRAGMENT:
        value = termination_pass_unknown(self, (struct values_form){VALUES_FORM_TEXT},
                                         (struct termination_input){.kind = TERMINATION_INPUT_ROUTE});
        break;
    case STDLIB_PERFORMANCE_NOW:
        value = termination_pass_unknown(self, (struct values_form){VALUES_FORM_NUMBER},
                                         (struct termination_input){.kind = TERMINATION_INPUT_CLOCK});
        break;
    case STDLIB_IS_EMPTY:
    case STDLIB_STARTS_WITH:
    case STDLIB_ENDS_WITH:
    case STDLIB_IS_IDEOGRAPHIC:
        value = termination_pass_other(self);
        break;
    case STDLIB_TO_STRING: {
        struct type_kind_option kind = termination_pass_kind(self, first);
        if (kind.some && kind.value == TYPE_KIND_STRING) {
            value = first;
        } else if (kind.some && kind.value == TYPE_KIND_NUMBER) {
            size_t size = values_graph_number(&self->graph, PRINTED_SCALAR);
            value = lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
        } else {
            value = termination_pass_unknown_call(self, (struct values_form){VALUES_FORM_TEXT}, args, input);
        }
        break;
    }
    case STDLIB_FORMAT_TIME:
    case STDLIB_FORMAT_DATE:
    case STDLIB_FORMAT_DATE_RANGE:
    case STDLIB_FORMAT_DURATION:
    case STDLIB_RELATIVE_TIME:
    case STDLIB_FORMAT_NUMBER:
    case STDLIB_FORMAT_DECIMAL:
    case STDLIB_FORMAT_DAY:
    case STDLIB_FORMAT_SHORTCUT:
    case STDLIB_TO_FIXED:
    case STDLIB_T:
    case STDLIB_ENCODE_URI_COMPONENT:
    case STDLIB_ENCODE_ROUTE_SEGMENT:
    case STDLIB_ESCAPE_HTML:
        value = termination_pass_unknown_call(self, (struct values_form){VALUES_FORM_TEXT}, args, input);
        break;
    case STDLIB_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_RANGE_FRAME:
    case STDLIB_QUERY_SELECTOR_ALL:
    case STDLIB_ELEMENTS_FROM_POINT:
    case STDLIB_ELEMENT_FROM_POINT:
    case STDLIB_SCROLL_METRICS:
        value = termination_pass_opaque(self, (struct termination_input){.kind = TERMINATION_INPUT_GEOMETRY});
        break;
    case STDLIB_LANG_OF:
        value = termination_pass_unknown(self, (struct values_form){VALUES_FORM_TEXT},
                                         (struct termination_input){.kind = TERMINATION_INPUT_GEOMETRY});
        break;
    case STDLIB_SHARED_FILES:
        value =
            termination_pass_opaque(self, (struct termination_input){.kind = TERMINATION_INPUT_SHARED_FILES});
        break;
    case STDLIB_MAP:
    case STDLIB_FILTER:
    case STDLIB_CALENDAR_DIFF:
    case STDLIB_CALENDAR_ADD:
    case STDLIB_UTC_OFFSET_AT:
    case STDLIB_TIMESTAMP_AT:
    case STDLIB_PARSE_NUMBER:
        value = termination_pass_unknown_call(self, (struct values_form){VALUES_FORM_UNKNOWN}, args, input);
        break;
    }
    enum remedy remedy = REMEDY_LIST;
    if (f == STDLIB_RANGE)
        remedy = REMEDY_RANGE;
    else if (f == STDLIB_SPLIT || f == STDLIB_GRAPHEMES)
        remedy = REMEDY_SPLIT;
    else if (f == STDLIB_FLAT)
        remedy = REMEDY_FLAT;
    size_t charged = values_graph_charge(&self->graph, steps.some ? steps.value : ZERO, remedy);
    return (struct evaluation_bool_pair){.first = {.value = value, .steps = charged}, .second = steps.some};
}
