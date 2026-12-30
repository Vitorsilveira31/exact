// forma/src/measure.rs
#include "forma.h"

#define RELATIVE_IN_CALC                                                                                     \
    TEXT("the kernel takes only px inside `calc()`, `min()`, `max()` and `clamp()`; use px values")

static bool measure_func_of(struct slice f, struct measure_quantity_list each, struct slice text,
                            struct measure_quantity *out, struct fold_error *error);

static bool measure_function(struct slice f, struct item_list_list args, struct slice text,
                             struct fold_names *names, struct measure_quantity *out,
                             struct fold_error *error) {
    if ((slice_is(f, "calc") || slice_is(f, "")) && args.count == 1) {
        struct measure_quantity q = {};
        if (!measure_sum(args.at[0], text, names, &q, error))
            return false;
        return measure_bounded(q, out, error);
    }
    // Bounded as it is made: each argument (a sum, bounded term by term),
    // the arguments together before any pick or clamp copies them, and the
    // result. A nest of functions, a chain of tokens naming one another, or
    // a sum of many such tokens never builds one past the bound.
    struct measure_quantity_list each = {};
    size_t atoms = 0;
    for (uint32_t i = 0; i < args.count; i++) {
        struct measure_quantity q = {};
        if (!measure_sum(args.at[i], text, names, &q, error))
            return false;
        if (q.kind == MEASURE_QUANTITY_BASE) {
            atoms += residual_atoms(&q.base);
            if (atoms > MAX_RESIDUAL_ATOMS)
                return measure_too_large(out, error);
        }
        PUSH(&each, q);
    }
    struct measure_quantity q = {};
    if (!measure_func_of(f, each, text, &q, error))
        return false;
    return measure_bounded(q, out, error);
}

// measure.rs:387-418
bool measure_func(struct slice f, struct item_list_list args, struct slice text, struct fold_names *names,
                  struct measure_quantity *out, struct fold_error *error) {
    // A level of the fold, counted with the tokens it follows (`bound`).
    struct deeper_option level = bound_deeper();
    if (!level.some) {
        struct slice_slice_pair why = bound_too_deep();
        return fold_fail(why.first, why.second, error);
    }
    bool ok = measure_function(f, args, text, names, out, error);
    deeper_drop(&level.value);
    return ok;
}

// measure.rs:422-427
bool measure_bounded(struct measure_quantity q, struct measure_quantity *out, struct fold_error *error) {
    if (q.kind == MEASURE_QUANTITY_BASE && residual_atoms(&q.base) > MAX_RESIDUAL_ATOMS)
        return measure_too_large(out, error);
    *out = q;
    return true;
}

// measure.rs:431-438
bool measure_too_large(struct measure_quantity *out, struct fold_error *error) {
    (void)out;
    return fold_fail(
        TEXT("forma-length-size"),
        format("this length over base names expands to more than {} terms: the tokens it names name "
               "others more than once",
               MAX_RESIDUAL_ATOMS),
        error);
}

// The residual of each operand that has one: each length, px or over base names.
static struct residual_list measure_residuals(struct measure_quantity_list each) {
    struct residual_list out = {};
    EACH (q, each) {
        struct residual_option r = measure_quantity_residual(*q);
        if (r.some)
            PUSH(&out, r.value);
    }
    return out;
}

// The value of a px or plain number operand. A base name has none.
static double measure_value(const struct measure_quantity *q) {
    switch (q->kind) {
    case MEASURE_QUANTITY_PX:
        return q->px;
    case MEASURE_QUANTITY_NUMBER:
        return q->number;
    case MEASURE_QUANTITY_BASE:
        return NAN;
    }
    UNREACHABLE("measure quantity");
}

// measure.rs:491-496
struct measure_quantity measure_with(const struct measure_quantity *q, double n) {
    if (q->kind == MEASURE_QUANTITY_NUMBER)
        return (struct measure_quantity){.kind = MEASURE_QUANTITY_NUMBER, .number = n};
    return (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = n};
}

static bool measure_pick(struct measure_quantity_list each, double (*pick)(double, double),
                         struct measure_quantity *out) {
    double n = measure_value(&each.at[0]);
    for (uint32_t i = 1; i < each.count; i++)
        n = pick(n, measure_value(&each.at[i]));
    *out = measure_with(&each.at[0], n);
    return true;
}

// measure.rs:440-489
static bool measure_func_of(struct slice f, struct measure_quantity_list each, struct slice text,
                            struct measure_quantity *out, struct fold_error *error) {
    if (each.count == 0)
        return fold_fail(TEXT("forma-syntax"), format("`{}` is empty", text), error);
    uint32_t lengths = 0;
    bool residual = false;
    EACH (q, each) {
        lengths += measure_quantity_length(q);
        residual |= q->kind == MEASURE_QUANTITY_BASE;
    }
    if (lengths != 0 && lengths != each.count)
        return fold_fail(TEXT("forma-kind"), format("`{}` mixes a length and a number", text), error);
    if (slice_is(f, "calc"))
        return fold_fail(TEXT("forma-syntax"), format("`{}`: `calc()` takes one expression", text), error);
    bool min = slice_is(f, "min");
    bool max = slice_is(f, "max");
    if ((min || max) && residual) {
        *out = measure_based(residual_pick(measure_residuals(each), max));
        return true;
    }
    if (min)
        return measure_pick(each, fmin, out);
    if (max)
        return measure_pick(each, fmax, out);
    if (slice_is(f, "clamp") && each.count == 3 && residual) {
        struct residual_list rs = measure_residuals(each);
        if (rs.count < 3)
            UNREACHABLE("three lengths");
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_BASE,
                                         .base = residual_clamp(rs.at[0], rs.at[1], rs.at[2])};
        return true;
    }
    if (slice_is(f, "clamp") && each.count == 3) {
        double lo = measure_value(&each.at[0]);
        double mid = measure_value(&each.at[1]);
        double hi = measure_value(&each.at[2]);
        *out = measure_with(&each.at[0], fmax(fmin(mid, hi), lo));
        return true;
    }
    if (slice_is(f, "clamp"))
        return fold_fail(TEXT("forma-syntax"), format("`{}`: `clamp()` takes three values", text), error);
    return fold_fail(TEXT("forma-kind"), format("`{}` is not folded", text), error);
}

// The index after the terms of `items` from `start`: the next `+` or `-`, or the end.
static uint32_t measure_term_end(struct item_list items, uint32_t start) {
    uint32_t end = start;
    while (end < items.count) {
        const struct item *item = &items.at[end];
        if (item->kind == ITEM_OP && (item->op == '+' || item->op == '-'))
            break;
        end++;
    }
    return end;
}

// measure.rs:499-528
bool measure_sum(struct item_list items, struct slice text, struct fold_names *names,
                 struct measure_quantity *out, struct fold_error *error) {
    uint32_t end = measure_term_end(items, 0);
    struct measure_quantity acc = {};
    if (!measure_product(SUBLIST(items, 0, end), text, names, &acc, error))
        return false;
    while (end < items.count) {
        bool add = items.at[end].op == '+';
        uint32_t start = end + 1;
        end = measure_term_end(items, start);
        struct measure_quantity t = {};
        if (!measure_product(SUBLIST(items, start, end), text, names, &t, error))
            return false;
        if (acc.kind == MEASURE_QUANTITY_PX && t.kind == MEASURE_QUANTITY_PX) {
            acc = (struct measure_quantity){.kind = MEASURE_QUANTITY_PX,
                                            .px = add ? acc.px + t.px : acc.px - t.px};
        } else if (acc.kind == MEASURE_QUANTITY_NUMBER && t.kind == MEASURE_QUANTITY_NUMBER) {
            acc = (struct measure_quantity){.kind = MEASURE_QUANTITY_NUMBER,
                                            .number = add ? acc.number + t.number : acc.number - t.number};
        } else if (measure_quantity_length(&acc) && measure_quantity_length(&t)) {
            // Bounded term by term: a sum of many such lengths stops as it passes the bound.
            struct residual_option a = measure_quantity_residual(acc);
            struct residual_option b = measure_quantity_residual(t);
            if (!a.some || !b.some)
                UNREACHABLE("two lengths");
            struct measure_quantity sum = measure_based(residual_plus(a.value, b.value, add ? 1.0 : -1.0));
            if (!measure_bounded(sum, &acc, error))
                return false;
        } else {
            return fold_fail(TEXT("forma-kind"), format("`{}` adds a length and a number", text), error);
        }
    }
    return measure_finite(acc, text, out, error);
}

// measure.rs:531-543
bool measure_finite(struct measure_quantity q, struct slice text, struct measure_quantity *out,
                    struct fold_error *error) {
    bool finite = false;
    switch (q.kind) {
    case MEASURE_QUANTITY_PX:
        finite = isfinite(q.px);
        break;
    case MEASURE_QUANTITY_NUMBER:
        finite = isfinite(q.number);
        break;
    case MEASURE_QUANTITY_BASE:
        finite = residual_finite(&q.base);
        break;
    }
    if (!finite)
        return fold_fail(TEXT("forma-kind"), format("`{}` does not fold to a finite value", text), error);
    *out = q;
    return true;
}

// The quotient or product of two operands, `op` being `*` or `/`, as measure.rs has the arms.
static bool measure_combine(struct measure_quantity a, struct measure_quantity b, uint32_t op,
                            struct slice text, struct measure_quantity *out, struct fold_error *error) {
    bool times = op == '*';
    if (a.kind == MEASURE_QUANTITY_NUMBER && b.kind == MEASURE_QUANTITY_NUMBER) {
        double n = times ? a.number * b.number : a.number / b.number;
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_NUMBER, .number = n};
        return true;
    }
    if (times && a.kind == MEASURE_QUANTITY_PX && b.kind == MEASURE_QUANTITY_NUMBER) {
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = a.px * b.number};
        return true;
    }
    if (times && a.kind == MEASURE_QUANTITY_NUMBER && b.kind == MEASURE_QUANTITY_PX) {
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = b.px * a.number};
        return true;
    }
    if (!times && a.kind == MEASURE_QUANTITY_PX && b.kind == MEASURE_QUANTITY_NUMBER) {
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = a.px / b.number};
        return true;
    }
    if (!times && a.kind == MEASURE_QUANTITY_PX && b.kind == MEASURE_QUANTITY_PX) {
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_NUMBER, .number = a.px / b.px};
        return true;
    }
    if (times && a.kind == MEASURE_QUANTITY_BASE && b.kind == MEASURE_QUANTITY_NUMBER) {
        *out = measure_based(residual_times(a.base, b.number));
        return true;
    }
    if (times && a.kind == MEASURE_QUANTITY_NUMBER && b.kind == MEASURE_QUANTITY_BASE) {
        *out = measure_based(residual_times(b.base, a.number));
        return true;
    }
    if (!times && a.kind == MEASURE_QUANTITY_BASE && b.kind == MEASURE_QUANTITY_NUMBER) {
        *out = measure_based(residual_over(a.base, b.number));
        return true;
    }
    if (a.kind == MEASURE_QUANTITY_NUMBER && b.kind == MEASURE_QUANTITY_BASE)
        return fold_fail(TEXT("forma-kind"), format("`{}`: a number over a length is no length", text),
                         error);
    // A length times a length is an area. A base name is a length the
    // host resolves, so its ratio to another is not known here.
    return fold_fail(TEXT("forma-kind"), format("`{}`: a length times or over a length is no length", text),
                     error);
}

// measure.rs:547-615
bool measure_product(struct item_list items, struct slice text, struct fold_names *names,
                     struct measure_quantity *out, struct fold_error *error) {
    struct measure_quantity acc = {};
    bool has_acc = false;
    // The operator before the next operand; none before the first, and one
    // between each two.
    struct u32_option op = {};
    for (uint32_t i = 0; i < items.count; i++) {
        const struct item *item = &items.at[i];
        bool times = item->kind == ITEM_OP && item->op == '*';
        bool slash = item->kind == ITEM_SLASH;
        if (times || slash) {
            if (has_acc && !op.some) {
                op = (struct u32_option){true, slash ? '/' : '*'};
                continue;
            }
            return fold_fail(TEXT("forma-syntax"), format("`{}`: an operand is missing", text), error);
        }
        if (has_acc && !op.some)
            return fold_fail(TEXT("forma-syntax"),
                             format("`{}`: two operands need an operator between them", text), error);
        uint32_t current = op.some ? op.value : '*';
        op = (struct u32_option){};
        struct measure_quantity q = {};
        if (!measure_operand(item, text, names, &q, error))
            return false;
        if (has_acc) {
            if (!measure_combine(acc, q, current, text, &acc, error))
                return false;
        } else {
            acc = q;
        }
        has_acc = true;
        // Each step finite: `x / 0 * 0` is refused, as in px.
        if (!measure_finite(acc, text, &acc, error))
            return false;
    }
    if (op.some)
        return fold_fail(TEXT("forma-syntax"), format("`{}`: an operand is missing", text), error);
    if (!has_acc)
        return fold_fail(TEXT("forma-syntax"), format("`{}`: an operand is missing", text), error);
    return measure_finite(acc, text, out, error);
}

// A name in a value, as an operand of a calculation. Its base names are read here too.
static bool measure_named_operand(struct slice name, struct slice text, struct fold_names *names,
                                  struct measure_quantity *out, struct fold_error *error) {
    struct fold_named found = {};
    if (!names->named(names->self, name, &found, error))
        return false;
    switch (found.kind) {
    case FOLD_NAMED_NUMBER:
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_NUMBER, .number = found.number};
        return true;
    case FOLD_NAMED_LENGTH: {
        const struct measure_length *length = &found.length;
        if (length->kind == MEASURE_LENGTH_PX) {
            *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = length->px};
            return true;
        }
        // A token over base names, an alias of one among them: inlined.
        if (length->kind == MEASURE_LENGTH_NAMED && names->base(names->self, length->named)) {
            *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_BASE,
                                             .base = residual_base(length->named)};
            return true;
        }
        if (length->kind == MEASURE_LENGTH_BASE) {
            // Its base names are read here too, whatever folding leaves.
            struct slice_list bases = residual_bases(&length->base);
            EACH (b, bases)
                names->base(names->self, *b);
            *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_BASE, .base = length->base};
            return true;
        }
        return fold_fail(TEXT("forma-kind"), format("`{}` in `{}`: {}", name, text, RELATIVE_IN_CALC), error);
    }
    case FOLD_NAMED_SHADOW:
        return fold_fail(TEXT("forma-kind"), format("`{}` is a shadow token, in `{}`", name, text), error);
    case FOLD_NAMED_DURATION:
    case FOLD_NAMED_EASING:
        return fold_fail(TEXT("forma-kind"), format("`{}` is a motion token", name), error);
    case FOLD_NAMED_TYPE:
    case FOLD_NAMED_FAMILY:
        return fold_fail(TEXT("forma-kind"), format("`{}` is a type token", name), error);
    case FOLD_NAMED_COLOR:
    case FOLD_NAMED_ROLE:
        return fold_fail(TEXT("forma-kind"), format("`{}` is a colour, in `{}`", name, text), error);
    case FOLD_NAMED_UNKNOWN:
        return fold_fail(TEXT("forma-unknown-token"), format("`{}` in `{}` is no token or dial", name, text),
                         error);
    }
    UNREACHABLE("named kind");
}

// measure.rs:617-677
bool measure_operand(const struct item *item, struct slice text, struct fold_names *names,
                     struct measure_quantity *out, struct fold_error *error) {
    switch (item->kind) {
    case ITEM_NUMBER:
        *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_NUMBER, .number = item->number};
        return true;
    case ITEM_DIM:
        if (slice_is(item->dim.unit, "px")) {
            *out = (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = item->dim.value};
            return true;
        }
        if (slice_in(item->dim.unit, "rem", "em"))
            return fold_fail(TEXT("forma-kind"), format("`{}`: {}", text, RELATIVE_IN_CALC), error);
        return fold_fail(
            TEXT("forma-kind"),
            format("`{}{}` in `{}`: a length is px here", measure_num(item->dim.value), item->dim.unit, text),
            error);
    case ITEM_FUNC:
        if (slice_in(item->func.name, "calc", "min", "max", "clamp", ""))
            return measure_func(item->func.name, item->func.args, item->func.text, names, out, error);
        break;
    case ITEM_IDENT:
        // A base name the design leaves unset: kept, each host's.
        if (names->base(names->self, item->ident)) {
            *out =
                (struct measure_quantity){.kind = MEASURE_QUANTITY_BASE, .base = residual_base(item->ident)};
            return true;
        }
        return measure_named_operand(item->ident, text, names, out, error);
    case ITEM_PERCENT:
        return fold_fail(TEXT("forma-kind"), format("`{}`: a percentage has no px at build", text), error);
    default:
        break;
    }
    return fold_fail(TEXT("forma-syntax"), format("`{}` is not a calculation", text), error);
}
