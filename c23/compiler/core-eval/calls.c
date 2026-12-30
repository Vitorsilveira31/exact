// engine/core-eval/src/calls.rs
#include "core-eval.h"

// engine/zones.c: the seconds east of UTC that a plan zone has at a time, false when it has none.
bool zone_offset(const struct plan *p, struct slice zone, double epoch_ms, int32_t *seconds);

static struct i32_option calls_zone_seconds(const struct plan *plan, double epoch_ms, struct slice name);
static bool calls_calendar_add(struct core_eval_frame *f, const struct core_eval_step *step,
                               struct trap *error);
static bool calls_format_shortcut(struct core_eval_frame *f, const struct core_eval_step *step,
                                  struct trap *error);
static bool calls_lang_of(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error);
static bool calls_performance_now(struct core_eval_frame *f, const struct core_eval_step *step,
                                  struct trap *error);
static bool calls_range_frame(struct core_eval_frame *f, const struct core_eval_step *step,
                              struct trap *error);
static bool calls_search_param(struct core_eval_frame *f, const struct core_eval_step *step,
                               struct trap *error);
static bool calls_timestamp_at(struct core_eval_frame *f, const struct core_eval_step *step,
                               struct trap *error);
static bool calls_utc_offset_at(struct core_eval_frame *f, const struct core_eval_step *step,
                                struct trap *error);
static bool args_search_param(const struct args *self, struct plan_value *out, struct trap *error);
static bool args_performance_now(struct args *self, struct plan_value *out, struct trap *error);
static bool args_range_frame(struct args *self, struct plan_value *out, struct trap *error);
static bool args_lang_of(struct args *self, struct plan_value *out, struct trap *error);
static bool args_localized_format(const struct args *self, enum stdlib function, struct plan_value *out,
                                  struct trap *error);
static bool args_format_shortcut(const struct args *self, struct plan_value *out, struct trap *error);
static bool args_calendar_add(const struct args *self, struct plan_value *out, struct trap *error);
static bool args_utc_offset_at(const struct args *self, struct plan_value *out, struct trap *error);
static bool args_timestamp_at(const struct args *self, struct plan_value *out, struct trap *error);

// calls.rs:24-29
struct trap args_mismatch(const struct args *self) {
    return (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {self->pc, OPCODE_CALL}};
}

static bool fail_mismatch(const struct args *self, struct trap *error) {
    *error = args_mismatch(self);
    return false;
}

// calls.rs:30-32
bool args_text(const struct args *self, size_t i, struct slice *out, struct trap *error) {
    struct slice_option text = plan_value_as_str(&self->values.at[i]);
    if (!text.some)
        return fail_mismatch(self, error);
    *out = text.value;
    return true;
}

// calls.rs:33-35
bool args_number(const struct args *self, size_t i, double *out, struct trap *error) {
    struct f64_option number = plan_value_as_number(&self->values.at[i]);
    if (!number.some)
        return fail_mismatch(self, error);
    *out = number.value;
    return true;
}

// calls.rs:36-42
bool args_items(const struct args *self, size_t i, struct plan_value_list *out, struct trap *error) {
    const struct plan_value *value = &self->values.at[i];
    if (value->kind != PLAN_VALUE_LIST)
        return fail_mismatch(self, error);
    *out = value->list;
    return true;
}

// calls.rs:43-50
bool args_step(struct args *self, size_t n, struct trap *error) {
    size_t steps = *self->steps;
    *self->steps = n > SIZE_MAX - steps ? SIZE_MAX : steps + n;
    if (*self->steps > MAX_LISTS) {
        *error = (struct trap){.kind = TRAP_ITERATION_LIMIT, .iteration_limit = {self->pc}};
        return false;
    }
    return true;
}

// calls.rs:51-57
bool args_bounded(const struct args *self, struct slice s, struct plan_value *out, struct trap *error) {
    if (s.length > MAX_STRING) {
        *error = (struct trap){.kind = TRAP_STRING_TOO_LONG, .string_too_long = {self->pc}};
        return false;
    }
    *out = plan_value_str(s);
    return true;
}

// calls.rs:97-125
struct plan_value_option calls_text_of(const struct plan_value *v) {
    if (v->kind == PLAN_VALUE_NUMBER) {
        double n = v->number;
        if (isfinite(n) && n >= -9999999.0 && n <= 9999999.0) {
            int32_t i = (int32_t)n;
            if ((double)i == n)
                return (struct plan_value_option){true, plan_value_str(format("{}", i))};
        }
        return (struct plan_value_option){true, plan_value_str(js(n))};
    }
    if (v->kind == PLAN_VALUE_BOOL)
        return (struct plan_value_option){true, plan_value_str(v->bool_ ? TEXT("true") : TEXT("false"))};
    if (plan_value_is_str(v))
        return (struct plan_value_option){true, *v};
    return (struct plan_value_option){};
}

// calls.rs:128-141
static struct i32_option calls_zone_seconds(const struct plan *plan, double epoch_ms, struct slice name) {
    int32_t seconds;
    if (!zone_offset(plan, name, epoch_ms, &seconds))
        return (struct i32_option){};
    return (struct i32_option){true, seconds};
}

// calls.rs:143-147
bool calls_keep_list(struct plan_value_list items, size_t pc, struct plan_value *out, struct trap *error) {
    struct plan_value value = {.kind = PLAN_VALUE_LIST, .list = items};
    TRY(bounds_check(&value, pc, error));
    *out = value;
    return true;
}

static bool calls_dispatch(enum stdlib id, struct args *self, struct plan_value *out, struct trap *error) {
    switch (id) {
    case STDLIB_TO_FIXED:
        return args_to_fixed(self, out, error);
    case STDLIB_FORMAT_TIME:
        return args_format_time(self, out, error);
    case STDLIB_TO_STRING:
        return args_to_string(self, out, error);
    case STDLIB_LENGTH:
        return args_length(self, out, error);
    case STDLIB_RANGE:
        return args_range(self, out, error);
    case STDLIB_ENCODE_ROUTE_SEGMENT:
        return args_encode_route_segment(self, out, error);
    case STDLIB_JOIN:
        return args_join(self, out, error);
    case STDLIB_SLICE:
        return args_slice(self, out, error);
    case STDLIB_INCLUDES:
        return args_includes(self, out, error);
    case STDLIB_PARSE_NUMBER:
        return args_parse_number(self, out, error);
    case STDLIB_CONCAT:
        return args_concat(self, out, error);
    case STDLIB_AT:
        return args_at(self, out, error);
    case STDLIB_FIRST:
        return args_first(self, out, error);
    case STDLIB_MAX:
        return args_max(self, out, error);
    case STDLIB_TRIM:
        return args_trim(self, out, error);
    case STDLIB_MIN:
        return args_min(self, out, error);
    case STDLIB_FLOOR:
        return args_floor(self, out, error);
    case STDLIB_IS_EMPTY:
        return args_is_empty(self, out, error);
    case STDLIB_INDEX_OF:
        return args_index_of(self, out, error);
    case STDLIB_ROUND:
        return args_round(self, out, error);
    case STDLIB_CEIL:
        return args_ceil(self, out, error);
    case STDLIB_STARTS_WITH:
        return args_starts_with(self, out, error);
    case STDLIB_REPLACE_ALL:
        return args_replace_all(self, out, error);
    case STDLIB_ESCAPE_HTML:
        return args_escape_html(self, out, error);
    case STDLIB_SORT_BY:
        return args_sort_by(self, out, error);
    case STDLIB_SPLIT:
        return args_split(self, out, error);
    case STDLIB_ENCODE_URI_COMPONENT:
        return args_encode_uri_component(self, out, error);
    case STDLIB_ENDS_WITH:
        return args_ends_with(self, out, error);
    case STDLIB_FLAT:
        return args_flat(self, out, error);
    case STDLIB_SUM:
        return args_sum(self, out, error);
    case STDLIB_TO_LOWER_CASE:
        return args_to_lower_case(self, out, error);
    case STDLIB_TO_UPPER_CASE:
        return args_to_upper_case(self, out, error);
    case STDLIB_FIRST_GRAPHEMES:
        return args_first_graphemes(self, out, error);
    case STDLIB_CANONICAL_LOCALE:
        return args_canonical_locale(self, out, error);
    case STDLIB_NORMALIZE:
        return args_normalize(self, out, error);
    case STDLIB_FOLD_ACCENTS:
        return args_fold_accents(self, out, error);
    case STDLIB_GRAPHEMES:
        return args_graphemes(self, out, error);
    case STDLIB_IS_IDEOGRAPHIC:
        return args_is_ideographic(self, out, error);
    case STDLIB_SIN:
        return args_sin(self, out, error);
    case STDLIB_COS:
        return args_cos(self, out, error);
    case STDLIB_SQRT:
        return args_sqrt(self, out, error);
    case STDLIB_CBRT:
        return args_cbrt(self, out, error);
    case STDLIB_ATAN2:
        return args_atan2(self, out, error);
    case STDLIB_EXP:
        return args_exp(self, out, error);
    case STDLIB_LOG:
        return args_log(self, out, error);
    case STDLIB_POW:
        return args_pow(self, out, error);
    case STDLIB_CALENDAR_DIFF:
        return args_calendar_diff(self, out, error);
    case STDLIB_CALENDAR_ADD:
        return args_calendar_add(self, out, error);
    case STDLIB_UTC_OFFSET_AT:
        return args_utc_offset_at(self, out, error);
    case STDLIB_TIMESTAMP_AT:
        return args_timestamp_at(self, out, error);
    case STDLIB_FORMAT_DECIMAL:
        return args_format_decimal(self, out, error);
    case STDLIB_FORMAT_SHORTCUT:
        return args_format_shortcut(self, out, error);
    case STDLIB_FORMAT_DATE:
        return args_format_date(self, out, error);
    case STDLIB_FORMAT_DATE_RANGE:
        return args_format_date_range(self, out, error);
    case STDLIB_FORMAT_NUMBER:
        return args_format_number(self, out, error);
    case STDLIB_FORMAT_DAY:
        return args_format_day(self, out, error);
    case STDLIB_FORMAT_DURATION:
        return args_format_duration(self, out, error);
    case STDLIB_RELATIVE_TIME:
        return args_relative_time(self, out, error);
    case STDLIB_TOP:
        return args_top(self, out, error);
    case STDLIB_PUSH:
        return args_push(self, out, error);
    case STDLIB_GO:
        return args_go(self, out, error);
    case STDLIB_SELECT:
        return args_select(self, out, error);
    case STDLIB_STACK:
        return args_stack(self, out, error);
    case STDLIB_OPEN:
        return args_open(self, out, error);
    case STDLIB_BACK:
        return args_back(self, out, error);
    case STDLIB_SEARCH_PARAM:
        return args_search_param(self, out, error);
    case STDLIB_REPLACE:
        return args_replace(self, out, error);
    case STDLIB_RESET:
        return args_reset(self, out, error);
    case STDLIB_PERFORMANCE_NOW:
        return args_performance_now(self, out, error);
    case STDLIB_DEPTH:
        return args_depth(self, out, error);
    case STDLIB_PARAMS:
        return args_params(self, out, error);
    case STDLIB_FRAGMENT:
        return args_fragment(self, out, error);
    case STDLIB_FRAME:
        return args_frame(self, out, error);
    case STDLIB_RANGE_FRAME:
        return args_range_frame(self, out, error);
    case STDLIB_SCROLL_METRICS:
        return args_scroll_metrics(self, out, error);
    case STDLIB_MEASURE:
        return args_measure(self, out, error);
    case STDLIB_LANG_OF:
        return args_lang_of(self, out, error);
    case STDLIB_T:
        return args_t(self, out, error);
    default:
        UNREACHABLE("a library call without a body");
    }
}

// calls.rs:82-94
// The arguments are the top `stdlib_arity` values. The result replaces them, or is pushed when
// the call takes none.
static bool calls_call(struct core_eval_frame *f, const struct core_eval_step *step, enum stdlib id,
                       struct trap *error) {
    size_t n = stdlib_arity(id);
    struct size_option start = core_eval_frame_arguments(f, n);
    if (!start.some) {
        *error = (struct trap){.kind = TRAP_ARITY, .arity = {step->pc, n}};
        return false;
    }
    size_t at = start.value;
    struct args self = {
        .plan = f->plan,
        .values = SUBLIST(f->stack, at, f->stack.count),
        .scope = f->scope,
        .pc = step->pc,
        .steps = &f->fuel->lists,
    };
    struct plan_value value = {};
    if (!calls_dispatch(id, &self, &value, error))
        return false;
    if (n > 0) {
        f->stack.at[at] = value;
        f->stack.count = (uint32_t)(at + 1);
    } else {
        PUSH(&f->stack, value);
    }
    return true;
}

// Each handler of the roster is the same function: it runs the call named by its id.
// calls.rs:148-220
bool calls_to_fixed(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_TO_FIXED, error);
}

// calls.rs:148-220
bool calls_format_time(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_TIME, error);
}

// calls.rs:148-220
bool calls_to_string(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_TO_STRING, error);
}

// calls.rs:148-220
bool calls_length(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_LENGTH, error);
}

// calls.rs:148-220
bool calls_range(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_RANGE, error);
}

// calls.rs:148-220
bool calls_encode_route_segment(struct core_eval_frame *f, const struct core_eval_step *step,
                                struct trap *error) {
    return calls_call(f, step, STDLIB_ENCODE_ROUTE_SEGMENT, error);
}

// calls.rs:148-220
bool calls_join(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_JOIN, error);
}

// calls.rs:148-220
bool calls_slice(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SLICE, error);
}

// calls.rs:148-220
bool calls_includes(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_INCLUDES, error);
}

// calls.rs:148-220
bool calls_parse_number(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_PARSE_NUMBER, error);
}

// calls.rs:148-220
bool calls_concat(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_CONCAT, error);
}

// calls.rs:148-220
bool calls_at(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_AT, error);
}

// calls.rs:148-220
bool calls_first(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FIRST, error);
}

// calls.rs:148-220
bool calls_max(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_MAX, error);
}

// calls.rs:148-220
bool calls_trim(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_TRIM, error);
}

// calls.rs:148-220
bool calls_min(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_MIN, error);
}

// calls.rs:148-220
bool calls_floor(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FLOOR, error);
}

// calls.rs:148-220
bool calls_is_empty(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_IS_EMPTY, error);
}

// calls.rs:148-220
bool calls_index_of(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_INDEX_OF, error);
}

// calls.rs:148-220
bool calls_round(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_ROUND, error);
}

// calls.rs:148-220
bool calls_ceil(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_CEIL, error);
}

// calls.rs:148-220
bool calls_starts_with(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_STARTS_WITH, error);
}

// calls.rs:148-220
bool calls_replace_all(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_REPLACE_ALL, error);
}

// calls.rs:148-220
bool calls_escape_html(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_ESCAPE_HTML, error);
}

// calls.rs:148-220
bool calls_sort_by(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SORT_BY, error);
}

// calls.rs:148-220
bool calls_split(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SPLIT, error);
}

// calls.rs:148-220
bool calls_encode_uri_component(struct core_eval_frame *f, const struct core_eval_step *step,
                                struct trap *error) {
    return calls_call(f, step, STDLIB_ENCODE_URI_COMPONENT, error);
}

// calls.rs:148-220
bool calls_ends_with(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_ENDS_WITH, error);
}

// calls.rs:148-220
bool calls_flat(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FLAT, error);
}

// calls.rs:148-220
bool calls_sum(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SUM, error);
}

// calls.rs:148-220
bool calls_to_lower_case(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_TO_LOWER_CASE, error);
}

// calls.rs:148-220
bool calls_to_upper_case(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_TO_UPPER_CASE, error);
}

// calls.rs:148-220
bool calls_first_graphemes(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FIRST_GRAPHEMES, error);
}

// calls.rs:148-220
bool calls_canonical_locale(struct core_eval_frame *f, const struct core_eval_step *step,
                            struct trap *error) {
    return calls_call(f, step, STDLIB_CANONICAL_LOCALE, error);
}

// calls.rs:148-220
bool calls_normalize(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_NORMALIZE, error);
}

// calls.rs:148-220
bool calls_fold_accents(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FOLD_ACCENTS, error);
}

// calls.rs:148-220
bool calls_graphemes(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_GRAPHEMES, error);
}

// calls.rs:148-220
bool calls_is_ideographic(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_IS_IDEOGRAPHIC, error);
}

// calls.rs:148-220
bool calls_sin(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SIN, error);
}

// calls.rs:148-220
bool calls_cos(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_COS, error);
}

// calls.rs:148-220
bool calls_sqrt(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SQRT, error);
}

// calls.rs:148-220
bool calls_cbrt(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_CBRT, error);
}

// calls.rs:148-220
bool calls_atan2(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_ATAN2, error);
}

// calls.rs:148-220
bool calls_exp(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_EXP, error);
}

// calls.rs:148-220
bool calls_log(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_LOG, error);
}

// calls.rs:148-220
bool calls_pow(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_POW, error);
}

// calls.rs:148-220
bool calls_calendar_diff(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_CALENDAR_DIFF, error);
}

// calls.rs:148-220
static bool calls_calendar_add(struct core_eval_frame *f, const struct core_eval_step *step,
                               struct trap *error) {
    return calls_call(f, step, STDLIB_CALENDAR_ADD, error);
}

// calls.rs:148-220
static bool calls_utc_offset_at(struct core_eval_frame *f, const struct core_eval_step *step,
                                struct trap *error) {
    return calls_call(f, step, STDLIB_UTC_OFFSET_AT, error);
}

// calls.rs:148-220
static bool calls_timestamp_at(struct core_eval_frame *f, const struct core_eval_step *step,
                               struct trap *error) {
    return calls_call(f, step, STDLIB_TIMESTAMP_AT, error);
}

// calls.rs:148-220
bool calls_format_decimal(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_DECIMAL, error);
}

// calls.rs:148-220
static bool calls_format_shortcut(struct core_eval_frame *f, const struct core_eval_step *step,
                                  struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_SHORTCUT, error);
}

// calls.rs:148-220
bool calls_format_date(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_DATE, error);
}

// calls.rs:148-220
bool calls_format_date_range(struct core_eval_frame *f, const struct core_eval_step *step,
                             struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_DATE_RANGE, error);
}

// calls.rs:148-220
bool calls_format_number(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_NUMBER, error);
}

// calls.rs:148-220
bool calls_format_day(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_DAY, error);
}

// calls.rs:148-220
bool calls_format_duration(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FORMAT_DURATION, error);
}

// calls.rs:148-220
bool calls_relative_time(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_RELATIVE_TIME, error);
}

// calls.rs:148-220
bool calls_top(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_TOP, error);
}

// calls.rs:148-220
bool calls_push(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_PUSH, error);
}

// calls.rs:148-220
bool calls_go(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_GO, error);
}

// calls.rs:148-220
bool calls_select(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SELECT, error);
}

// calls.rs:148-220
bool calls_stack(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_STACK, error);
}

// calls.rs:148-220
bool calls_open(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_OPEN, error);
}

// calls.rs:148-220
bool calls_back(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_BACK, error);
}

// calls.rs:148-220
static bool calls_search_param(struct core_eval_frame *f, const struct core_eval_step *step,
                               struct trap *error) {
    return calls_call(f, step, STDLIB_SEARCH_PARAM, error);
}

// calls.rs:148-220
bool calls_replace(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_REPLACE, error);
}

// calls.rs:148-220
bool calls_reset(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_RESET, error);
}

// calls.rs:148-220
static bool calls_performance_now(struct core_eval_frame *f, const struct core_eval_step *step,
                                  struct trap *error) {
    return calls_call(f, step, STDLIB_PERFORMANCE_NOW, error);
}

// calls.rs:148-220
bool calls_depth(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_DEPTH, error);
}

// calls.rs:148-220
bool calls_params(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_PARAMS, error);
}

// calls.rs:148-220
bool calls_fragment(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FRAGMENT, error);
}

// calls.rs:148-220
bool calls_frame(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_FRAME, error);
}

// calls.rs:148-220
static bool calls_range_frame(struct core_eval_frame *f, const struct core_eval_step *step,
                              struct trap *error) {
    return calls_call(f, step, STDLIB_RANGE_FRAME, error);
}

// calls.rs:148-220
bool calls_scroll_metrics(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_SCROLL_METRICS, error);
}

// calls.rs:148-220
bool calls_measure(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_MEASURE, error);
}

// calls.rs:148-220
static bool calls_lang_of(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_LANG_OF, error);
}

// calls.rs:148-220
bool calls_t(struct core_eval_frame *f, const struct core_eval_step *step, struct trap *error) {
    return calls_call(f, step, STDLIB_T, error);
}

// calls.rs:148-220
bool calls_pure(enum stdlib call) {
    switch (call) {
    case STDLIB_TO_FIXED:
    case STDLIB_FORMAT_TIME:
    case STDLIB_TO_STRING:
    case STDLIB_LENGTH:
    case STDLIB_RANGE:
    case STDLIB_ENCODE_ROUTE_SEGMENT:
    case STDLIB_JOIN:
    case STDLIB_SLICE:
    case STDLIB_INCLUDES:
    case STDLIB_PARSE_NUMBER:
    case STDLIB_CONCAT:
    case STDLIB_AT:
    case STDLIB_FIRST:
    case STDLIB_MAX:
    case STDLIB_TRIM:
    case STDLIB_MIN:
    case STDLIB_FLOOR:
    case STDLIB_IS_EMPTY:
    case STDLIB_INDEX_OF:
    case STDLIB_ROUND:
    case STDLIB_CEIL:
    case STDLIB_STARTS_WITH:
    case STDLIB_REPLACE_ALL:
    case STDLIB_ESCAPE_HTML:
    case STDLIB_SORT_BY:
    case STDLIB_SPLIT:
    case STDLIB_ENCODE_URI_COMPONENT:
    case STDLIB_ENDS_WITH:
    case STDLIB_FLAT:
    case STDLIB_SUM:
    case STDLIB_TO_LOWER_CASE:
    case STDLIB_TO_UPPER_CASE:
    case STDLIB_FIRST_GRAPHEMES:
    case STDLIB_CANONICAL_LOCALE:
    case STDLIB_NORMALIZE:
    case STDLIB_FOLD_ACCENTS:
    case STDLIB_GRAPHEMES:
    case STDLIB_IS_IDEOGRAPHIC:
    case STDLIB_SIN:
    case STDLIB_COS:
    case STDLIB_SQRT:
    case STDLIB_CBRT:
    case STDLIB_ATAN2:
    case STDLIB_EXP:
    case STDLIB_LOG:
    case STDLIB_POW:
    case STDLIB_CALENDAR_DIFF:
    case STDLIB_CALENDAR_ADD:
    case STDLIB_UTC_OFFSET_AT:
    case STDLIB_TIMESTAMP_AT:
    case STDLIB_FORMAT_DECIMAL:
    case STDLIB_FORMAT_SHORTCUT:
    case STDLIB_FORMAT_DATE:
    case STDLIB_FORMAT_DATE_RANGE:
    case STDLIB_FORMAT_NUMBER:
    case STDLIB_FORMAT_DAY:
    case STDLIB_FORMAT_DURATION:
    case STDLIB_RELATIVE_TIME:
        return true;
    default:
        return false;
    }
}

static struct core_eval_operation_slice_pair_option calls_entry(bool (*call)(struct core_eval_frame *,
                                                                             const struct core_eval_step *,
                                                                             struct trap *error),
                                                                struct slice name) {
    return (struct core_eval_operation_slice_pair_option){true, {{call}, name}};
}

// calls.rs:148-220
struct core_eval_operation_slice_pair_option calls_resolve_call(enum stdlib f) {
    switch (f) {
    case STDLIB_TO_FIXED:
        return calls_entry(calls_to_fixed, TEXT("calls::to_fixed"));
    case STDLIB_FORMAT_TIME:
        return calls_entry(calls_format_time, TEXT("calls::format_time"));
    case STDLIB_TO_STRING:
        return calls_entry(calls_to_string, TEXT("calls::to_string"));
    case STDLIB_LENGTH:
        return calls_entry(calls_length, TEXT("calls::length"));
    case STDLIB_RANGE:
        return calls_entry(calls_range, TEXT("calls::range"));
    case STDLIB_ENCODE_ROUTE_SEGMENT:
        return calls_entry(calls_encode_route_segment, TEXT("calls::encode_route_segment"));
    case STDLIB_JOIN:
        return calls_entry(calls_join, TEXT("calls::join"));
    case STDLIB_SLICE:
        return calls_entry(calls_slice, TEXT("calls::slice"));
    case STDLIB_INCLUDES:
        return calls_entry(calls_includes, TEXT("calls::includes"));
    case STDLIB_PARSE_NUMBER:
        return calls_entry(calls_parse_number, TEXT("calls::parse_number"));
    case STDLIB_CONCAT:
        return calls_entry(calls_concat, TEXT("calls::concat"));
    case STDLIB_AT:
        return calls_entry(calls_at, TEXT("calls::at"));
    case STDLIB_FIRST:
        return calls_entry(calls_first, TEXT("calls::first"));
    case STDLIB_MAX:
        return calls_entry(calls_max, TEXT("calls::max"));
    case STDLIB_TRIM:
        return calls_entry(calls_trim, TEXT("calls::trim"));
    case STDLIB_MIN:
        return calls_entry(calls_min, TEXT("calls::min"));
    case STDLIB_FLOOR:
        return calls_entry(calls_floor, TEXT("calls::floor"));
    case STDLIB_IS_EMPTY:
        return calls_entry(calls_is_empty, TEXT("calls::is_empty"));
    case STDLIB_INDEX_OF:
        return calls_entry(calls_index_of, TEXT("calls::index_of"));
    case STDLIB_ROUND:
        return calls_entry(calls_round, TEXT("calls::round"));
    case STDLIB_CEIL:
        return calls_entry(calls_ceil, TEXT("calls::ceil"));
    case STDLIB_STARTS_WITH:
        return calls_entry(calls_starts_with, TEXT("calls::starts_with"));
    case STDLIB_REPLACE_ALL:
        return calls_entry(calls_replace_all, TEXT("calls::replace_all"));
    case STDLIB_ESCAPE_HTML:
        return calls_entry(calls_escape_html, TEXT("calls::escape_html"));
    case STDLIB_SORT_BY:
        return calls_entry(calls_sort_by, TEXT("calls::sort_by"));
    case STDLIB_SPLIT:
        return calls_entry(calls_split, TEXT("calls::split"));
    case STDLIB_ENCODE_URI_COMPONENT:
        return calls_entry(calls_encode_uri_component, TEXT("calls::encode_uri_component"));
    case STDLIB_ENDS_WITH:
        return calls_entry(calls_ends_with, TEXT("calls::ends_with"));
    case STDLIB_FLAT:
        return calls_entry(calls_flat, TEXT("calls::flat"));
    case STDLIB_SUM:
        return calls_entry(calls_sum, TEXT("calls::sum"));
    case STDLIB_TO_LOWER_CASE:
        return calls_entry(calls_to_lower_case, TEXT("calls::to_lower_case"));
    case STDLIB_TO_UPPER_CASE:
        return calls_entry(calls_to_upper_case, TEXT("calls::to_upper_case"));
    case STDLIB_FIRST_GRAPHEMES:
        return calls_entry(calls_first_graphemes, TEXT("calls::first_graphemes"));
    case STDLIB_CANONICAL_LOCALE:
        return calls_entry(calls_canonical_locale, TEXT("calls::canonical_locale"));
    case STDLIB_NORMALIZE:
        return calls_entry(calls_normalize, TEXT("calls::normalize"));
    case STDLIB_FOLD_ACCENTS:
        return calls_entry(calls_fold_accents, TEXT("calls::fold_accents"));
    case STDLIB_GRAPHEMES:
        return calls_entry(calls_graphemes, TEXT("calls::graphemes"));
    case STDLIB_IS_IDEOGRAPHIC:
        return calls_entry(calls_is_ideographic, TEXT("calls::is_ideographic"));
    case STDLIB_SIN:
        return calls_entry(calls_sin, TEXT("calls::sin"));
    case STDLIB_COS:
        return calls_entry(calls_cos, TEXT("calls::cos"));
    case STDLIB_SQRT:
        return calls_entry(calls_sqrt, TEXT("calls::sqrt"));
    case STDLIB_CBRT:
        return calls_entry(calls_cbrt, TEXT("calls::cbrt"));
    case STDLIB_ATAN2:
        return calls_entry(calls_atan2, TEXT("calls::atan2"));
    case STDLIB_EXP:
        return calls_entry(calls_exp, TEXT("calls::exp"));
    case STDLIB_LOG:
        return calls_entry(calls_log, TEXT("calls::log"));
    case STDLIB_POW:
        return calls_entry(calls_pow, TEXT("calls::pow"));
    case STDLIB_CALENDAR_DIFF:
        return calls_entry(calls_calendar_diff, TEXT("calls::calendar_diff"));
    case STDLIB_CALENDAR_ADD:
        return calls_entry(calls_calendar_add, TEXT("calls::calendar_add"));
    case STDLIB_UTC_OFFSET_AT:
        return calls_entry(calls_utc_offset_at, TEXT("calls::utc_offset_at"));
    case STDLIB_TIMESTAMP_AT:
        return calls_entry(calls_timestamp_at, TEXT("calls::timestamp_at"));
    case STDLIB_FORMAT_DECIMAL:
        return calls_entry(calls_format_decimal, TEXT("calls::format_decimal"));
    case STDLIB_FORMAT_SHORTCUT:
        return calls_entry(calls_format_shortcut, TEXT("calls::format_shortcut"));
    case STDLIB_FORMAT_DATE:
        return calls_entry(calls_format_date, TEXT("calls::format_date"));
    case STDLIB_FORMAT_DATE_RANGE:
        return calls_entry(calls_format_date_range, TEXT("calls::format_date_range"));
    case STDLIB_FORMAT_NUMBER:
        return calls_entry(calls_format_number, TEXT("calls::format_number"));
    case STDLIB_FORMAT_DAY:
        return calls_entry(calls_format_day, TEXT("calls::format_day"));
    case STDLIB_FORMAT_DURATION:
        return calls_entry(calls_format_duration, TEXT("calls::format_duration"));
    case STDLIB_RELATIVE_TIME:
        return calls_entry(calls_relative_time, TEXT("calls::relative_time"));
    case STDLIB_TOP:
        return calls_entry(calls_top, TEXT("calls::top"));
    case STDLIB_PUSH:
        return calls_entry(calls_push, TEXT("calls::push"));
    case STDLIB_GO:
        return calls_entry(calls_go, TEXT("calls::go"));
    case STDLIB_SELECT:
        return calls_entry(calls_select, TEXT("calls::select"));
    case STDLIB_STACK:
        return calls_entry(calls_stack, TEXT("calls::stack"));
    case STDLIB_OPEN:
        return calls_entry(calls_open, TEXT("calls::open"));
    case STDLIB_BACK:
        return calls_entry(calls_back, TEXT("calls::back"));
    case STDLIB_SEARCH_PARAM:
        return calls_entry(calls_search_param, TEXT("calls::search_param"));
    case STDLIB_REPLACE:
        return calls_entry(calls_replace, TEXT("calls::replace"));
    case STDLIB_RESET:
        return calls_entry(calls_reset, TEXT("calls::reset"));
    case STDLIB_PERFORMANCE_NOW:
        return calls_entry(calls_performance_now, TEXT("calls::performance_now"));
    case STDLIB_DEPTH:
        return calls_entry(calls_depth, TEXT("calls::depth"));
    case STDLIB_PARAMS:
        return calls_entry(calls_params, TEXT("calls::params"));
    case STDLIB_FRAGMENT:
        return calls_entry(calls_fragment, TEXT("calls::fragment"));
    case STDLIB_FRAME:
        return calls_entry(calls_frame, TEXT("calls::frame"));
    case STDLIB_RANGE_FRAME:
        return calls_entry(calls_range_frame, TEXT("calls::range_frame"));
    case STDLIB_SCROLL_METRICS:
        return calls_entry(calls_scroll_metrics, TEXT("calls::scroll_metrics"));
    case STDLIB_MEASURE:
        return calls_entry(calls_measure, TEXT("calls::measure"));
    case STDLIB_LANG_OF:
        return calls_entry(calls_lang_of, TEXT("calls::lang_of"));
    case STDLIB_T:
        return calls_entry(calls_t, TEXT("calls::t"));
    default:
        return (struct core_eval_operation_slice_pair_option){};
    }
}

// calls.rs:148-220
bool calls_supports(enum stdlib f) {
    return calls_resolve_call(f).some;
}

// calls.rs:226-228
bool args_routing(const struct args *self, struct core_route_routes **out, struct trap *error) {
    struct core_route_routes *routes = self->scope->routes(self->scope->self);
    if (!routes)
        return fail_mismatch(self, error);
    *out = routes;
    return true;
}

// calls.rs:229-233
bool args_router(const struct args *self, struct router *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct router_option found = core_route_routes_router(routes, &self->values.at[0]);
    if (!found.some)
        return fail_mismatch(self, error);
    *out = found.value;
    return true;
}

// calls.rs:234-238
bool args_top(const struct args *self, struct plan_value *out, struct trap *error) {
    struct router r;
    TRY(args_router(self, &r, error));
    const struct route_entry *entry = router_top(&r);
    if (!entry)
        return fail_mismatch(self, error);
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    *out = core_route_routes_entry_value(routes, entry);
    return true;
}

// calls.rs:239-249
bool args_stack(const struct args *self, struct plan_value *out, struct trap *error) {
    struct router r;
    TRY(args_router(self, &r, error));
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct route_entry_list entries = router_stack(&r);
    struct plan_value_list items = {};
    EACH (e, entries)
        PUSH(&items, core_route_routes_entry_value(routes, e));
    return calls_keep_list(items, self->pc, out, error);
}

// calls.rs:250-254
bool args_entry(const struct args *self, struct route_entry *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct route_entry_option found = core_route_routes_entry(routes, &self->values.at[0]);
    if (!found.some)
        return fail_mismatch(self, error);
    *out = found.value;
    return true;
}

// calls.rs:255-261
static bool args_search_param(const struct args *self, struct plan_value *out, struct trap *error) {
    struct route_entry entry;
    TRY(args_entry(self, &entry, error));
    struct slice name;
    TRY(args_text(self, 1, &name, error));
    *out = plan_value_str(location_search_param(&entry, name));
    return true;
}

// calls.rs:262-279
bool args_verb(struct args *self, struct slice intent,
               struct router_route_refusal_option_pair (*change)(void *context, const struct route_table *,
                                                                 struct router),
               void *context, struct plan_value *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct router r;
    TRY(args_router(self, &r, error));
    const struct route_tables *tables = core_route_routes_deref(routes);
    struct router_route_refusal_option_pair result = change(context, checked_table_deref(&tables->table), r);
    if (result.second.some) {
        self->scope->refuse(self->scope->self, intent, result.second.value.message);
        *out = plan_value_clone(&self->values.at[0]);
        return true;
    }
    struct plan_value value = core_route_routes_value(routes, &result.first);
    TRY(bounds_check(&value, self->pc, error));
    *out = value;
    return true;
}

struct calls_replace_context {
    struct slice location;
    struct slice_list identity_queries;
};

struct calls_reset_context {
    struct slice location;
    bool ok;
};

static struct router_route_refusal_option_pair calls_change_back(void *context,
                                                                 const struct route_table *table,
                                                                 struct router r) {
    (void)context;
    return router_back(table, r);
}

static struct router_route_refusal_option_pair calls_change_push(void *context,
                                                                 const struct route_table *table,
                                                                 struct router r) {
    return router_push(table, r, *(const struct slice *)context);
}

static struct router_route_refusal_option_pair calls_change_go(void *context, const struct route_table *table,
                                                               struct router r) {
    return router_go(table, r, *(const struct slice *)context);
}

static struct router_route_refusal_option_pair calls_change_select(void *context,
                                                                   const struct route_table *table,
                                                                   struct router r) {
    return router_select(table, r, *(const struct slice *)context);
}

static struct router_route_refusal_option_pair calls_change_open(void *context,
                                                                 const struct route_table *table,
                                                                 struct router r) {
    return router_open(table, r, *(const struct slice *)context);
}

static struct router_route_refusal_option_pair calls_change_replace(void *context,
                                                                    const struct route_table *table,
                                                                    struct router r) {
    const struct calls_replace_context *c = context;
    return router_replace_entity(table, r, c->location, c->identity_queries);
}

static struct router_route_refusal_option_pair calls_change_reset(void *context,
                                                                  const struct route_table *table,
                                                                  struct router r) {
    struct calls_reset_context *c = context;
    struct router_route_refusal_option_pair result = router_reset(table, r, c->location);
    c->ok = !result.second.some;
    return result;
}

// calls.rs:280-282
bool args_back(struct args *self, struct plan_value *out, struct trap *error) {
    return args_verb(self, TEXT("back"), calls_change_back, nullptr, out, error);
}

// calls.rs:283-288
bool args_push(struct args *self, struct plan_value *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct slice text;
    TRY(args_text(self, 1, &text, error));
    struct slice arg = core_route_routes_resolve_redirect(routes, text);
    return args_verb(self, TEXT("push"), calls_change_push, &arg, out, error);
}

// calls.rs:289-292
bool args_go(struct args *self, struct plan_value *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct slice text;
    TRY(args_text(self, 1, &text, error));
    struct slice arg = core_route_routes_resolve_redirect(routes, text);
    return args_verb(self, TEXT("go"), calls_change_go, &arg, out, error);
}

// calls.rs:293-298
bool args_select(struct args *self, struct plan_value *out, struct trap *error) {
    struct slice arg;
    TRY(args_text(self, 1, &arg, error));
    return args_verb(self, TEXT("select"), calls_change_select, &arg, out, error);
}

// calls.rs:299-304
bool args_open(struct args *self, struct plan_value *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct slice text;
    TRY(args_text(self, 1, &text, error));
    struct slice arg = core_route_routes_resolve_redirect(routes, text);
    return args_verb(self, TEXT("open"), calls_change_open, &arg, out, error);
}

// calls.rs:305-313
bool args_replace(struct args *self, struct plan_value *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct slice text;
    TRY(args_text(self, 1, &text, error));
    struct calls_replace_context context = {
        .location = core_route_routes_resolve_redirect(routes, text),
        .identity_queries = core_route_routes_identity_queries(routes),
    };
    return args_verb(self, TEXT("replace"), calls_change_replace, &context, out, error);
}

// calls.rs:314-326
bool args_reset(struct args *self, struct plan_value *out, struct trap *error) {
    struct core_route_routes *routes;
    TRY(args_routing(self, &routes, error));
    struct slice text;
    TRY(args_text(self, 1, &text, error));
    struct calls_reset_context context = {.location = core_route_routes_resolve_redirect(routes, text)};
    TRY(args_verb(self, TEXT("reset"), calls_change_reset, &context, out, error));
    if (context.ok)
        self->scope->note_route_reset(self->scope->self);
    return true;
}

// calls.rs:327-332
static bool args_performance_now(struct args *self, struct plan_value *out, struct trap *error) {
    struct f64_option now = self->scope->clock(self->scope->self);
    if (!now.some)
        return fail_mismatch(self, error);
    *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = now.value};
    return true;
}

// calls.rs:333-336
static bool args_range_frame(struct args *self, struct plan_value *out, struct trap *error) {
    return self->scope->geometry(self->scope->self, STDLIB_RANGE_FRAME, self->values, self->pc, out, error);
}

// calls.rs:337-339
bool args_frame(struct args *self, struct plan_value *out, struct trap *error) {
    return self->scope->geometry(self->scope->self, STDLIB_FRAME, self->values, self->pc, out, error);
}

// calls.rs:340-342
bool args_measure(struct args *self, struct plan_value *out, struct trap *error) {
    return self->scope->geometry(self->scope->self, STDLIB_MEASURE, self->values, self->pc, out, error);
}

// calls.rs:343-346
bool args_scroll_metrics(struct args *self, struct plan_value *out, struct trap *error) {
    return self->scope->geometry(self->scope->self, STDLIB_SCROLL_METRICS, self->values, self->pc, out,
                                 error);
}

// calls.rs:347-349
static bool args_lang_of(struct args *self, struct plan_value *out, struct trap *error) {
    return self->scope->geometry(self->scope->self, STDLIB_LANG_OF, self->values, self->pc, out, error);
}

// calls.rs:354-356
bool args_formatted(const struct args *self, struct plan_value_option value, struct plan_value *out,
                    struct trap *error) {
    if (!value.some)
        return fail_mismatch(self, error);
    *out = value.value;
    return true;
}

// calls.rs:357-359
bool args_to_fixed(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_formatted(self, format_fixed(self->values), out, error);
}

// calls.rs:360-362
bool args_format_decimal(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_formatted(self, core_eval_format_decimal(self->values), out, error);
}

// calls.rs:364-366
static bool args_localized_format(const struct args *self, enum stdlib function, struct plan_value *out,
                                  struct trap *error) {
    return args_formatted(self, format_formatting(function, self->values, self->plan), out, error);
}

// calls.rs:367-372
static bool args_format_shortcut(const struct args *self, struct plan_value *out, struct trap *error) {
    struct slice chord, platform;
    TRY(args_text(self, 0, &chord, error));
    TRY(args_text(self, 1, &platform, error));
    *out = plan_value_str(shortcut_label(chord, platform));
    return true;
}

// calls.rs:373-375
bool args_format_date(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_FORMAT_DATE, out, error);
}

// calls.rs:376-378
bool args_format_date_range(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_FORMAT_DATE_RANGE, out, error);
}

// calls.rs:379-381
bool args_format_number(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_FORMAT_NUMBER, out, error);
}

// calls.rs:382-384
bool args_format_day(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_FORMAT_DAY, out, error);
}

// calls.rs:385-387
bool args_format_duration(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_FORMAT_DURATION, out, error);
}

// calls.rs:388-390
bool args_relative_time(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_RELATIVE_TIME, out, error);
}

// calls.rs:391-393
bool args_format_time(const struct args *self, struct plan_value *out, struct trap *error) {
    return args_localized_format(self, STDLIB_FORMAT_TIME, out, error);
}

// calls.rs:394-402
bool args_calendar_unit(const struct args *self, enum calendar_unit *out, struct trap *error) {
    struct slice unit;
    TRY(args_text(self, 2, &unit, error));
    if (slice_is(unit, "years")) {
        *out = CALENDAR_UNIT_YEARS;
    } else if (slice_is(unit, "months")) {
        *out = CALENDAR_UNIT_MONTHS;
    } else if (slice_is(unit, "days")) {
        *out = CALENDAR_UNIT_DAYS;
    } else {
        return fail_mismatch(self, error);
    }
    return true;
}

// calls.rs:403-407
static bool args_calendar_add(const struct args *self, struct plan_value *out, struct trap *error) {
    struct slice key;
    TRY(args_text(self, 0, &key, error));
    double n;
    TRY(args_number(self, 1, &n, error));
    enum calendar_unit unit;
    TRY(args_calendar_unit(self, &unit, error));
    struct slice_option added = time_calendar_add(key, n, unit);
    *out = added.some ? plan_value_some(plan_value_str(added.value)) : PLAN_VALUE_NONE;
    return true;
}

// calls.rs:416-421
static bool args_utc_offset_at(const struct args *self, struct plan_value *out, struct trap *error) {
    double epoch_ms;
    TRY(args_number(self, 0, &epoch_ms, error));
    struct slice zone;
    TRY(args_text(self, 1, &zone, error));
    struct i32_option seconds = calls_zone_seconds(self->plan, epoch_ms, zone);
    if (!seconds.some) {
        *out = PLAN_VALUE_NONE;
        return true;
    }
    double minutes = (double)seconds.value / 60.0;
    *out = plan_value_some((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = minutes});
    return true;
}

struct calls_timestamp_zone {
    const struct plan *plan;
    struct slice zone;
};

static struct i64_option calls_timestamp_offset(void *context, int64_t at) {
    const struct calls_timestamp_zone *c = context;
    struct i32_option seconds = calls_zone_seconds(c->plan, (double)at * 1000.0, c->zone);
    return seconds.some ? (struct i64_option){true, seconds.value} : (struct i64_option){};
}

// calls.rs:430-437
static bool args_timestamp_at(const struct args *self, struct plan_value *out, struct trap *error) {
    struct slice zone;
    TRY(args_text(self, 2, &zone, error));
    struct slice day, time;
    TRY(args_text(self, 0, &day, error));
    TRY(args_text(self, 1, &time, error));
    struct calls_timestamp_zone context = {self->plan, zone};
    struct i64_option at = time_timestamp_at(day, time, calls_timestamp_offset, &context);
    if (!at.some) {
        *out = PLAN_VALUE_NONE;
        return true;
    }
    double ms = (double)at.value * 1000.0;
    *out = plan_value_some((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = ms});
    return true;
}
