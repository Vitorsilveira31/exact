// layout/api/src/calculation.rs
#include "layout.h"

enum : size_t { MAX_NODES = 64 };

static int8_t calc_value_length_power(const struct calc_value *self);
static bool calculation_is_header(struct calc_expression entry);
static double calculation_result(double px);
static double calculation_resolve_comparison(const struct calc_table *table, struct calc_id id,
                                             struct layout_unit basis);

// calculation.rs:17-19
struct calc_value calc_value_from_calc_expression(struct calc_expression expression) {
    return (struct calc_value){.kind = CALC_VALUE_LINEAR, .linear = expression};
}

// calculation.rs:56-64
bool calc_value_own_compare(enum calc_function function, struct calc_value_list arguments,
                            struct calc_value *out, struct slice *error) {
    if (!arguments.count) {
        *error = TEXT("calc");
        return false;
    }
    int8_t power = calc_value_length_power(&arguments.at[0]);
    bool mismatch = false;
    EACH (argument, arguments)
        if (calc_value_length_power(argument) != power) {
            mismatch = true;
            break;
        }
    if (mismatch || (function == CALC_FUNCTION_CLAMP && arguments.count != 3)) {
        *error = TEXT("calc");
        return false;
    }
    return calc_value_operation((struct operation){.kind = OPERATION_FUNCTION, .function = function}, power,
                                arguments, out, error);
}

// calculation.rs:68-77
bool calc_value_binary(enum calc_operator op, struct calc_value left, struct calc_value right,
                       struct calc_value *out, struct slice *error) {
    int8_t a = calc_value_length_power(&left), b = calc_value_length_power(&right);
    int8_t power;
    if (op == CALC_OPERATOR_MULTIPLY) {
        power = (int8_t)(a + b);
    } else if (op == CALC_OPERATOR_DIVIDE) {
        power = (int8_t)(a - b);
    } else {
        if (a != b) {
            *error = TEXT("calc-type");
            return false;
        }
        power = a;
    }
    return calc_value_operation((struct operation){.kind = OPERATION_BINARY, .binary = op}, power,
                                LIST_OF(struct calc_value_list, left, right), out, error);
}

// calculation.rs:78-84
static int8_t calc_value_length_power(const struct calc_value *self) {
    if (self->kind == CALC_VALUE_LINEAR)
        return 1;
    if (self->kind == CALC_VALUE_NUMBER)
        return 0;
    return self->compare.length_power;
}

// calculation.rs:85-102
bool calc_value_operation(struct operation operation, int8_t length_power, struct calc_value_list arguments,
                          struct calc_value *out, struct slice *error) {
    size_t nodes = 1;
    EACH (argument, arguments) {
        size_t n = calc_value_nodes(argument);
        nodes = nodes > SIZE_MAX - n ? SIZE_MAX : nodes + n;
    }
    if (nodes > MAX_NODES) {
        *error = TEXT("calc");
        return false;
    }
    *out = (struct calc_value){
        .kind = CALC_VALUE_COMPARE,
        .compare = {.operation = operation,
                    .length_power = length_power,
                    .arguments = arguments,
                    .nodes = nodes},
    };
    return true;
}

// calculation.rs:105-110
size_t calc_value_nodes(const struct calc_value *self) {
    if (self->kind == CALC_VALUE_COMPARE)
        return self->compare.nodes;
    return 1;
}

// calculation.rs:113-119
bool calc_value_reads_basis(const struct calc_value *self) {
    if (self->kind == CALC_VALUE_LINEAR)
        return calc_expression_reads_basis(self->linear);
    if (self->kind == CALC_VALUE_NUMBER)
        return false;
    EACH (argument, self->compare.arguments)
        if (calc_value_reads_basis(argument))
            return true;
    return false;
}

// calculation.rs:122-128
bool calc_value_invalid(const struct calc_value *self) {
    if (self->kind == CALC_VALUE_NUMBER)
        return false;
    if (self->kind == CALC_VALUE_LINEAR)
        return calc_expression_has_nan(self->linear) || isinf(self->linear.fraction);
    EACH (argument, self->compare.arguments)
        if (calc_value_invalid(argument))
            return true;
    return false;
}

// calculation.rs:133-144
void calc_value_flatten(const struct calc_value *self, void (*push)(void *context, struct calc_expression),
                        void *context) {
    if (self->kind == CALC_VALUE_LINEAR) {
        push(context, self->linear);
        return;
    }
    if (self->kind == CALC_VALUE_NUMBER) {
        push(context, calc_expression_pixels(self->number));
        return;
    }
    push(context, calculation_header(self->compare.operation, self->compare.arguments.count));
    EACH (argument, self->compare.arguments)
        calc_value_flatten(argument, push, context);
}

// calculation.rs:151-161
struct calc_expression calculation_header(struct operation operation, size_t arguments) {
    size_t tag =
        operation.kind == OPERATION_FUNCTION ? (size_t)operation.function + 1 : (size_t)operation.binary + 4;
    return (struct calc_expression){.px = (double)(tag + 8 * arguments), .fraction = INFINITY};
}

// calculation.rs:164-166
static bool calculation_is_header(struct calc_expression entry) {
    return isinf(entry.fraction) && entry.px >= 1.;
}

// Comparisons use the captured precision of their terms. Arithmetic outside a comparison keeps
// the authored fraction.
// calculation.rs:170-196
struct f64_size_pair calculation_walk(struct calc_expression_list entries, size_t at, bool comparison,
                                      double (*leaf)(void *context, struct calc_expression, bool),
                                      void *leaf_context,
                                      double (*apply)(void *context, uint8_t, double, double),
                                      void *apply_context) {
    struct calc_expression entry = entries.at[at];
    if (!calculation_is_header(entry))
        return (struct f64_size_pair){leaf(leaf_context, entry, comparison), at + 1};
    size_t code = (size_t)entry.px;
    uint8_t tag = (uint8_t)(code % 8);
    size_t count = code / 8;
    comparison = comparison || tag <= 3;
    struct f64_size_pair first =
        calculation_walk(entries, at + 1, comparison, leaf, leaf_context, apply, apply_context);
    double value = first.first;
    size_t next = first.second;
    for (size_t i = 1; i < count; i++) {
        struct f64_size_pair argument =
            calculation_walk(entries, next, comparison, leaf, leaf_context, apply, apply_context);
        next = argument.second;
        if (tag == 3 && i == 1)
            value = argument.first;
        else if (tag == 3 && i == 2)
            value = apply(apply_context, 2, first.first, apply(apply_context, 1, value, argument.first));
        else
            value = apply(apply_context, tag, value, argument.first);
    }
    return (struct f64_size_pair){value, next};
}

// calculation.rs:197-210
double calculation_scalar(uint8_t tag, double a, double b) {
    if (isnan(a) || isnan(b))
        return NAN;
    switch (tag) {
    case 1:
        return fmin(a, b);
    case 2:
        return fmax(a, b);
    case 4:
        return a + b;
    case 5:
        return a - b;
    case 6:
        return a * b;
    case 7:
        return a / b;
    default:
        UNREACHABLE("invalid calculation tag");
    }
}

// The scalar operator in the form `calculation_walk` takes.
static double calculation_apply_scalar(void *context, uint8_t tag, double a, double b) {
    (void)context;
    return calculation_scalar(tag, a, b);
}

// CSS Values 4 §10.9: constrain the result only after the whole calculation.
// calculation.rs:212-218
static double calculation_result(double px) {
    if (isnan(px))
        return 0.;
    double low = layout_unit_to_f64(LAYOUT_UNIT_MIN), high = layout_unit_to_f64(LAYOUT_UNIT_MAX);
    return px < low ? low : px > high ? high : px;
}

struct evaluate_leaf {
    double (*linear)(void *context, struct calc_expression);
    void *context;
};

static double evaluate_leaf_term(void *context, struct calc_expression term, bool comparison) {
    (void)comparison;
    const struct evaluate_leaf *leaf = context;
    return leaf->linear(leaf->context, term);
}

// calculation.rs:219-225
struct f64_size_pair calculation_evaluate(struct calc_expression_list entries, size_t at,
                                          double (*linear)(void *context, struct calc_expression),
                                          void *context) {
    struct evaluate_leaf leaf = {linear, context};
    return calculation_walk(entries, at, false, evaluate_leaf_term, &leaf, calculation_apply_scalar, nullptr);
}

struct calculation_fill {
    struct calc_expression *entries;
    size_t len;
};

static void calculation_fill_entry(void *context, struct calc_expression entry) {
    struct calculation_fill *fill = context;
    fill->entries[fill->len++] = entry;
}

static void calculation_push_entry(void *context, struct calc_expression entry) {
    struct calc_expression_list *list = context;
    PUSH(list, entry);
}

static double calculation_term_pixels(void *context, struct calc_expression term) {
    (void)context;
    return term.px;
}

// calculation.rs:240-265
struct calc_id calc_table_insert_value(struct calc_table *self, struct calc_value value) {
    if (calc_value_length_power(&value) != 1 || calc_value_invalid(&value))
        return calc_table_insert(self, calc_expression_pixels(NAN));
    if (value.kind == CALC_VALUE_LINEAR)
        return calc_table_insert(self, value.linear);
    if (!calc_value_reads_basis(&value)) {
        struct calc_expression entries[MAX_NODES] = {};
        struct calculation_fill fill = {entries, 0};
        calc_value_flatten(&value, calculation_fill_entry, &fill);
        struct calc_expression_list list = {entries, (uint32_t)fill.len, MAX_NODES};
        double px = calculation_result(calculation_evaluate(list, 0, calculation_term_pixels, nullptr).first);
        return calc_table_insert(self, calc_expression_pixels(px));
    }
    struct calc_id id = calc_table_next_id(self);
    // The entries go in directly: `insert` refuses a header.
    calc_value_flatten(&value, calculation_push_entry, &self->expressions);
    self->compare = calculation_resolve_comparison;
    return id;
}

// calculation.rs:269-277
struct calc_id calc_table_find(struct calc_table *self, struct calc_id added) {
    uint32_t stored = added.value;
    uint32_t width = self->expressions.count - stored;
    if (!width)
        UNREACHABLE("window size must be non-zero");
    for (uint32_t at = 0; at + width <= stored; at++) {
        bool same = true;
        for (uint32_t i = 0; same && i < width; i++)
            same =
                u64_u64_authored_percentage_triple_equal(calculations_bits(self->expressions.at[at + i]),
                                                         calculations_bits(self->expressions.at[stored + i]));
        if (same) {
            self->expressions.count = stored;
            return (struct calc_id){at};
        }
    }
    return added;
}

// A released edge refers to the original comparison, even at MAX_NODES.
// Negative infinity marks a one-based root index followed by its pixel
// offset and floor. Fold repeated releases into the same two values.
// calculation.rs:282-304
struct calc_id calc_table_add_to_comparison(struct calc_table *self, struct calc_id id,
                                            struct layout_unit extra, struct layout_unit least) {
    struct calc_id_f64_f64_triple adjustment = calc_table_adjustment(self, id);
    struct calc_expression root_entry = {.px = (double)adjustment.first.value + 1., .fraction = -INFINITY};
    struct calc_expression offset_entry = {
        .px = adjustment.second + layout_unit_to_f64(extra),
        .fraction = fmax(adjustment.third, layout_unit_to_f64(least) - adjustment.second),
    };
    struct calc_id out = calc_table_next_id(self);
    PUSH(&self->expressions, root_entry);
    PUSH(&self->expressions, offset_entry);
    return out;
}

// The comparison `id` adjusts, or itself, with the pixels added to it and its floor.
// calculation.rs:307-319
struct calc_id_f64_f64_triple calc_table_adjustment(const struct calc_table *self, struct calc_id id) {
    struct calc_expression entry = calc_table_get(self, id);
    if (entry.fraction == -INFINITY && calculation_is_header(entry)) {
        struct calc_expression adjustment = self->expressions.at[id.value + 1];
        return (struct calc_id_f64_f64_triple){
            {(uint32_t)(entry.px - 1.)}, adjustment.px, adjustment.fraction};
    }
    return (struct calc_id_f64_f64_triple){id, 0., -INFINITY};
}

// The pixels of the comparison `id` against `basis`, one term at a time. A term of a comparison
// is evaluated in single precision, as the pinned browser does.
// Adding an absent percentage would turn a negative zero divisor positive.
static double calc_table_at_term(void *context, struct calc_expression term, bool comparison) {
    struct layout_unit basis = *(const struct layout_unit *)context;
    if (!comparison)
        return calc_expression_reads_basis(term) ? calc_expression_at(term, basis) : term.px;
    if (!calc_expression_reads_basis(term))
        return (double)(float)term.px;
    float basis_px = (float)layout_unit_to_f64(basis);
    float percent = (float)(authored_percentage_fraction(term.percent) * 100.);
    float px = (float)term.px;
    float fraction = (float)term.fraction;
    return (double)(px + percent / 100.f * basis_px + fraction * basis_px);
}

// calculation.rs:325-356
double calc_table_at(const struct calc_table *self, struct calc_id id, struct layout_unit basis) {
    struct calc_id_f64_f64_triple adjustment = calc_table_adjustment(self, id);
    double result = calculation_walk(self->expressions, adjustment.first.value, false, calc_table_at_term,
                                     &basis, calculation_apply_scalar, nullptr)
                        .first;
    if (isnan(result))
        return result;
    return fmax(result, adjustment.third) + adjustment.second;
}

// The pixels of the comparison `id` against `basis`, rounded once by the caller; not a number for
// an entry that is not a comparison.
// calculation.rs:400-405
static double calculation_resolve_comparison(const struct calc_table *table, struct calc_id id,
                                             struct layout_unit basis) {
    if (!calculation_is_header(table->expressions.at[id.value]))
        return NAN;
    return calculation_result(calc_table_at(table, id, basis));
}
