// The library functions that an app's expressions call.
//
// While one runs, `allocate`, builders and lists take from an arena that is
// closed when it returns, so it frees none of them. It owns the values it
// makes: it gives them out or drops them.
#ifndef ENGINE_CALLS_H
#define ENGINE_CALLS_H
#include "plan.h"

// Why an evaluation stopped, which refuses the turn it is part of.
enum trap : uint8_t {
    TRAP_NONE,
    TRAP_MALFORMED,
    TRAP_STACK_UNDERFLOW,
    TRAP_UNWRAP_NONE,
    TRAP_TYPE_MISMATCH,
    TRAP_WRITE_NOT_DECLARED,
    TRAP_BAD_PARAM,
    TRAP_BAD_SCOPE,
    TRAP_BAD_FIELD,
    TRAP_BAD_JUMP,
    TRAP_STRING_TOO_LONG,
    TRAP_VALUE_TOO_LARGE,
    TRAP_VALUE_TOO_DEEP,
    TRAP_RANGE_COUNT,
    TRAP_PATH_PARAMETER,
    TRAP_ITERATION_LIMIT,
    TRAP_ARITY,
    TRAP_CALL_DEPTH,
    TRAP_CALL_LIMIT,
    TRAP_NON_FINITE_KEY,
    TRAP_NO_RESULT,
    TRAP_SLOT_VALUE,
    TRAP_MISSING_CAPABILITY,
    TRAP_NON_FINITE_ARGUMENT,
    TRAP_COUNT
};

// List steps that one evaluation can spend.
enum : uint32_t { MAX_STEPS = 65536 };

struct call {
    struct plan *plan;
    struct session *session;
    const struct value *arguments; // borrowed, as many as `call_arity` says
    uint32_t *steps;               // spent so far
    enum trap trap;                // set when the call refuses
};
// Gives an owned value, or returns false after setting `trap`.
typedef bool library_function(struct call *c, struct value *out);

static inline bool refuse_call(struct call *c, enum trap trap) {
    c->trap = trap;
    return false;
}
// An argument of one kind, or a refusal with TRAP_TYPE_MISMATCH.
static inline bool text_argument(struct call *c, uint32_t i, struct slice *out) {
    if (c->arguments[i].kind != STRING) return refuse_call(c, TRAP_TYPE_MISMATCH);
    *out = text_of(&c->arguments[i]);
    return true;
}
static inline bool number_argument(struct call *c, uint32_t i, double *out) {
    if (c->arguments[i].kind != NUMBER) return refuse_call(c, TRAP_TYPE_MISMATCH);
    *out = c->arguments[i].number;
    return true;
}
static inline bool list_argument(struct call *c, uint32_t i, const struct value **out) {
    if (c->arguments[i].kind != LIST) return refuse_call(c, TRAP_TYPE_MISMATCH);
    *out = &c->arguments[i];
    return true;
}
// Charges list steps, or refuses with TRAP_ITERATION_LIMIT.
static inline bool spend(struct call *c, uint64_t steps) {
    uint64_t spent = *c->steps + steps;
    *c->steps = spent > UINT32_MAX ? UINT32_MAX : (uint32_t)spent;
    return spent <= MAX_STEPS || refuse_call(c, TRAP_ITERATION_LIMIT);
}

// Ways to answer. A text above MAX_TEXT and a collection past the limits on
// values refuse; the collection is then dropped.
bool give_text(struct call *c, struct slice text, struct value *out);
bool give_collection(struct call *c, struct value collection, struct value *out);
// The first argument itself, which shares its storage.
static inline bool give_first(struct call *c, struct value *out) {
    *out = keep(&c->arguments[0]);
    return true;
}
static inline bool give_number(double number, struct value *out) {
    *out = number_value(number);
    return true;
}
static inline bool give_bool(bool truth, struct value *out) {
    *out = bool_value(truth);
    return true;
}
static inline bool give_option(bool some, struct value inner, struct value *out) {
    *out = some ? some_value(inner) : absent_value();
    return true;
}

#define DECLARE_CALL(name) bool call_##name(struct call *c, struct value *out)
// calls-text.c
DECLARE_CALL(to_string);
DECLARE_CALL(trim);
DECLARE_CALL(to_lower_case);
DECLARE_CALL(to_upper_case);
DECLARE_CALL(starts_with);
DECLARE_CALL(ends_with);
DECLARE_CALL(replace_all);
DECLARE_CALL(split);
DECLARE_CALL(escape_html);
DECLARE_CALL(encode_uri_component);
DECLARE_CALL(encode_route_segment);
DECLARE_CALL(normalize);
DECLARE_CALL(fold_accents);
DECLARE_CALL(graphemes);
DECLARE_CALL(first_graphemes);
DECLARE_CALL(is_ideographic);
// calls-list.c, some of which also take text
DECLARE_CALL(length);
DECLARE_CALL(is_empty);
DECLARE_CALL(includes);
DECLARE_CALL(index_of);
DECLARE_CALL(slice);
DECLARE_CALL(first);
DECLARE_CALL(at);
DECLARE_CALL(concat);
DECLARE_CALL(join);
DECLARE_CALL(flat);
DECLARE_CALL(sum);
DECLARE_CALL(range);
DECLARE_CALL(sort_by);
// calls-number.c
DECLARE_CALL(floor);
DECLARE_CALL(ceil);
DECLARE_CALL(round);
DECLARE_CALL(max);
DECLARE_CALL(min);
DECLARE_CALL(sin);
DECLARE_CALL(cos);
DECLARE_CALL(sqrt);
DECLARE_CALL(cbrt);
DECLARE_CALL(atan2);
DECLARE_CALL(exp);
DECLARE_CALL(log);
DECLARE_CALL(pow);
DECLARE_CALL(parse_number);
// calls-date.c
DECLARE_CALL(calendar_diff);
DECLARE_CALL(calendar_add);
DECLARE_CALL(utc_offset_at);
DECLARE_CALL(timestamp_at);
// format.c
DECLARE_CALL(to_fixed);
DECLARE_CALL(format_decimal);
DECLARE_CALL(format_time);
DECLARE_CALL(format_date);
DECLARE_CALL(format_date_range);
DECLARE_CALL(format_day);
DECLARE_CALL(format_number);
DECLARE_CALL(format_duration);
DECLARE_CALL(relative_time);
// calls-names.c
DECLARE_CALL(t);
DECLARE_CALL(format_shortcut);
DECLARE_CALL(canonical_locale);
// router.c
DECLARE_CALL(open);
DECLARE_CALL(push);
DECLARE_CALL(replace);
DECLARE_CALL(back);
DECLARE_CALL(select);
DECLARE_CALL(go);
DECLARE_CALL(reset);
DECLARE_CALL(stack);
DECLARE_CALL(top);
DECLARE_CALL(depth);
DECLARE_CALL(params);
DECLARE_CALL(search_param);
DECLARE_CALL(fragment);
// session.c: what only the running app and its host know
DECLARE_CALL(performance_now);
DECLARE_CALL(frame);
DECLARE_CALL(measure);
DECLARE_CALL(range_frame);
DECLARE_CALL(scroll_metrics);
DECLARE_CALL(lang_of);
DECLARE_CALL(element_from_point);
#undef DECLARE_CALL

// The function of each entry, or null for one that is not called: `map` and
// `filter` are instructions, and three have no engine step.
extern library_function *const library[CALL_COUNT];
// Operands of a call: its declared parameters and, for some, the locale, the
// platform or the page that the compiler adds.
extern const uint8_t call_arity[CALL_COUNT];
#endif
