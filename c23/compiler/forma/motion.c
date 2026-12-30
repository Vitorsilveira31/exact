// forma/src/motion.rs
#include "forma.h"

static const struct slice MOTION_FUNCTIONS_1[] = {TEXT("cubic-bezier"), TEXT("steps"), TEXT("linear"),
                                                  TEXT("-exact-spring")};
const struct slice_list MOTION_FUNCTIONS = {(void *)MOTION_FUNCTIONS_1, 4, 0};

// motion.rs:10-12
struct slice_option motion_keyword(struct slice name) {
    return word_keyword(name, EASING_KEYWORDS);
}

// motion.rs:19-26
struct measure_kind_option motion_inferred(struct item_list items) {
    if (items.count == 1) {
        const struct item *one = items.at;
        if (one->kind == ITEM_DIM && (slice_is(one->dim.unit, "ms") || slice_is(one->dim.unit, "s")))
            return (struct measure_kind_option){true, MEASURE_KIND_DURATION};
        if (one->kind == ITEM_IDENT && motion_keyword(one->ident).some)
            return (struct measure_kind_option){true, MEASURE_KIND_EASING};
        if (one->kind == ITEM_FUNC && slice_list_has(MOTION_FUNCTIONS, one->func.name))
            return (struct measure_kind_option){true, MEASURE_KIND_EASING};
    }
    return (struct measure_kind_option){};
}

// motion.rs:30-32
bool motion_reads(struct slice transition) {
    struct transitions parsed = {};
    struct parse_error parse_failure = {};
    if (!transitions_parse(transition, &parsed, &parse_failure))
        return false;
    struct transition_error invalid = {};
    return transitions_validate(&parsed, &invalid);
}

// motion.rs:35-66
bool motion_duration(struct item_list items, struct fold_names *names, double *out,
                     struct fold_error *error) {
    if (items.count != 1)
        return fold_fail(TEXT("forma-kind"), TEXT("a duration is one time"), error);
    const struct item *one = items.at;
    switch (one->kind) {
    case ITEM_DIM: {
        struct slice unit = one->dim.unit;
        if (slice_in(unit, "ms", "s")) {
            double ms = slice_is(unit, "s") ? one->dim.value * 1000.0 : one->dim.value;
            if (motion_reads(format("opacity {}ms", measure_num(ms)))) {
                *out = ms;
                return true;
            }
            return fold_fail(
                TEXT("forma-kind"),
                format("`{}{}` is no duration a transition takes", measure_num(one->dim.value), unit), error);
        }
        return fold_fail(TEXT("forma-kind"),
                         format("`{}{}`: a duration is in `ms` or `s`", measure_num(one->dim.value), unit),
                         error);
    }
    case ITEM_NUMBER:
        if (one->number == 0.0) {
            *out = 0.0;
            return true;
        }
        break;
    case ITEM_IDENT: {
        struct fold_named found = {};
        if (!names->named(names->self, one->ident, &found, error))
            return false;
        if (found.kind == FOLD_NAMED_DURATION) {
            *out = found.duration;
            return true;
        }
        if (found.kind == FOLD_NAMED_UNKNOWN)
            return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no duration token", one->ident),
                             error);
        return fold_fail(TEXT("forma-kind"), format("`{}` is not a duration", one->ident), error);
    }
    default:
        break;
    }
    return fold_fail(TEXT("forma-kind"), TEXT("a duration is a time, `150ms` or `0.15s`"), error);
}

// motion.rs:71-100
bool motion_easing(struct item_list items, struct fold_names *names, struct slice *out,
                   struct fold_error *error) {
    if (items.count != 1)
        return fold_fail(TEXT("forma-kind"), TEXT("an easing is one keyword or function"), error);
    const struct item *one = items.at;
    struct slice text = {};
    switch (one->kind) {
    case ITEM_IDENT: {
        struct fold_named found = {};
        if (!names->named(names->self, one->ident, &found, error))
            return false;
        if (found.kind == FOLD_NAMED_EASING) {
            *out = found.easing;
            return true;
        }
        if (found.kind != FOLD_NAMED_UNKNOWN)
            return fold_fail(TEXT("forma-kind"), format("`{}` is not an easing", one->ident), error);
        struct slice_option word = motion_keyword(one->ident);
        if (!word.some)
            return fold_fail(TEXT("forma-unknown-token"),
                             format("`{}` is no easing token or keyword", one->ident), error);
        text = word.value;
        break;
    }
    case ITEM_FUNC:
        if (!slice_list_has(MOTION_FUNCTIONS, one->func.name))
            return fold_fail(TEXT("forma-kind"), TEXT("an easing is a keyword or an easing function"), error);
        text = one->func.text;
        break;
    default:
        return fold_fail(TEXT("forma-kind"), TEXT("an easing is a keyword or an easing function"), error);
    }
    if (motion_reads(format("opacity 1s {}", text)) || motion_reads(format("opacity {}", text))) {
        *out = text;
        return true;
    }
    return fold_fail(TEXT("forma-kind"), format("`{}` is no easing a transition takes", text), error);
}
