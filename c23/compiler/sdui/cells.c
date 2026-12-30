// sdui/wire/src/cells.rs and cells/reevaluate.rs (LLP 1210.000 D3, LLP 1222.000 D2)
#include "../base/flags.h"
#if EXACT_SDUI
#include "cells.h"

#define INVALID EXACT_SDUI_ERR_INVALID_DATA
#define EXCEEDED EXACT_SDUI_ERR_BUDGET_EXCEEDED
#define CHECK_STATUS(expr)                                                                                   \
    do {                                                                                                     \
        int32_t status_ = (expr);                                                                            \
        if (status_)                                                                                         \
            return status_;                                                                                  \
    } while (0)

enum { ADD, SUB, MUL, DIV, EQ, NE, LT, LE, GT, GE, AND, OR };
enum { ABSOLUTE, MINIMUM, MAXIMUM, CLAMP, FLOOR, CEIL, ROUND, POW, SQRT, LOG, EXP, MOD };

struct sdui_inputs {
    uint32_t cells;
    uint64_t calcs;
};
static_assert(SDUI_MAX_CELLS <= 32 && SDUI_MAX_CALCS <= 64);

struct sdui_series_value {
    struct sdui_point_list points;
    uint64_t hash;
    uint32_t ops;
};

bool sdui_scalar_equal(struct sdui_scalar a, struct sdui_scalar b) {
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case SDUI_NUMBER:
        return sdui_canonical_eq(a.number, b.number);
    case SDUI_BOOL:
        return a.boolean == b.boolean;
    case SDUI_STR:
        return slice_equal(a.str, b.str);
    default:
        return false;
    }
}

double sdui_as_number(struct sdui_scalar v) {
    if (v.kind == SDUI_NUMBER)
        return sdui_canonical(v.number);
    return v.kind == SDUI_BOOL ? (double)v.boolean : sdui_canonical(NAN);
}

bool sdui_as_bool(struct sdui_scalar v) {
    switch (v.kind) {
    case SDUI_NUMBER:
        return isfinite(v.number) && v.number != 0;
    case SDUI_BOOL:
        return v.boolean;
    case SDUI_STR:
        return v.str.length != 0;
    default:
        return false;
    }
}

struct slice sdui_display(struct sdui_scalar v) {
    if (v.kind == SDUI_NUMBER)
        return sdui_format_number(v.number, SDUI_PLAIN);
    if (v.kind == SDUI_BOOL)
        return v.boolean ? TEXT("true") : TEXT("false");
    return v.str;
}

static struct sdui_scalar number(double n) {
    return (struct sdui_scalar){.kind = SDUI_NUMBER, .number = sdui_canonical(n)};
}
static struct sdui_scalar boolean(bool b) {
    return (struct sdui_scalar){.kind = SDUI_BOOL, .boolean = b};
}
static struct sdui_scalar string(struct slice str) {
    return (struct sdui_scalar){.kind = SDUI_STR, .str = str};
}

const struct sdui_scalar *sdui_cell_value(const struct sdui_graph *g, uint16_t idx) {
    return idx < g->values.count ? &g->values.at[idx] : nullptr;
}
const struct sdui_scalar *sdui_calc_value(const struct sdui_graph *g, uint16_t idx) {
    return idx < g->calc_values.count ? &g->calc_values.at[idx] : nullptr;
}
struct sdui_point_list sdui_series_points(const struct sdui_graph *g, uint16_t idx) {
    return idx < g->series.count ? g->series_values[idx].points : (struct sdui_point_list){};
}
uint64_t sdui_series_hash(const struct sdui_graph *g, uint16_t idx) {
    return idx < g->series.count ? g->series_values[idx].hash : 0;
}
struct slice sdui_series_name(const struct sdui_graph *g, uint16_t idx) {
    return idx < g->series.count ? g->series.at[idx].name : TEXT("series");
}

static int32_t check_value(struct sdui_scalar value) {
    if (value.kind > SDUI_STR)
        return INVALID;
    return value.kind == SDUI_STR && value.str.length > SDUI_MAX_STRING_BYTES ? EXCEEDED : 0;
}

static uint8_t arity(uint8_t op) {
    switch (op) {
    case MINIMUM:
    case MAXIMUM:
    case POW:
    case MOD:
        return 2;
    case CLAMP:
        return 3;
    default:
        return 1;
    }
}

struct validation {
    size_t cells, calcs;
    struct sdui_table_list tables;
    bool series;
    size_t counts;
    struct sdui_inputs inputs;
};

static int32_t validate(struct validation *v, const struct sdui_formula *expr, size_t depth) {
    if (!expr || depth > SDUI_MAX_EXPR_DEPTH)
        return INVALID;
    unsigned count = 1;
    switch (expr->kind) {
    case SDUI_LIT:
        return check_value(expr->literal);
    case SDUI_CELL:
        if (expr->index >= v->cells || expr->index >= SDUI_MAX_CELLS)
            return INVALID;
        v->inputs.cells |= UINT32_C(1) << expr->index;
        return 0;
    case SDUI_CALC:
        if (expr->index >= v->calcs || expr->index >= SDUI_MAX_CALCS)
            return INVALID;
        v->inputs.calcs |= UINT64_C(1) << expr->index;
        return 0;
    case SDUI_LOOP_VAR:
        return v->series ? 0 : INVALID;
    case SDUI_UNARY:
        if (expr->op > 1)
            return INVALID;
        break;
    case SDUI_BINARY:
        if (expr->op > OR)
            return INVALID;
        count = 2;
        break;
    case SDUI_TERNARY:
        count = 3;
        break;
    case SDUI_MATH_FN:
        if (expr->op > MOD || expr->argc != arity(expr->op))
            return INVALID;
        count = expr->argc;
        break;
    case SDUI_FORMAT:
        if (expr->op > SDUI_COMPACT)
            return INVALID;
        break;
    case SDUI_INTERP:
        if (expr->parts.count > 32)
            return EXCEEDED;
        EACH (part, expr->parts) {
            if (part->expr)
                CHECK_STATUS(validate(v, part->expr, depth + 1));
        }
        return 0;
    case SDUI_TABLE_COUNT:
        if (v->series || expr->op > OR)
            return INVALID;
        if (++v->counts > SDUI_MAX_COUNT_NODES)
            return EXCEEDED;
        [[fallthrough]];
    case SDUI_TABLE_LOOKUP:
        if (expr->index >= v->tables.count || expr->col >= v->tables.at[expr->index].cols.count)
            return INVALID;
        break;
    default:
        return INVALID;
    }
    if (!expr->args)
        return INVALID;
    for (unsigned i = 0; i < count; ++i)
        CHECK_STATUS(validate(v, &expr->args[i], depth + 1));
    return 0;
}

int32_t sdui_validate_expr(const struct sdui_formula *expr, size_t cell_count, size_t max_calc,
                           struct sdui_table_list tables, bool in_series, size_t depth, size_t *counts) {
    struct validation v = {
        .cells = cell_count, .calcs = max_calc, .tables = tables, .series = in_series, .counts = *counts};
    int32_t status = validate(&v, expr, depth);
    *counts = v.counts;
    return status;
}

static int32_t validate_graph(struct sdui_graph *g) {
    if (g->cells.count > SDUI_MAX_CELLS || g->calcs.count > SDUI_MAX_CALCS
        || g->tables.count > SDUI_MAX_TABLES || g->series.count > SDUI_MAX_SERIES)
        return EXCEEDED;
    EACH (cell, g->cells)
        CHECK_STATUS(check_value(cell->init));
    size_t rows = 0;
    EACH (table, g->tables)
        rows += table->rows.count;
    if (rows > SDUI_MAX_TABLE_ROWS_TOTAL)
        return EXCEEDED;
    EACH (table, g->tables) {
        EACH (row, table->rows) {
            if (row->count != table->cols.count)
                return INVALID;
        }
    }
    struct validation v = {.cells = g->cells.count, .tables = g->tables};
    for (uint32_t i = 0; i < g->calcs.count; ++i) {
        // A calculation can read only its predecessors. This order also prevents cycles.
        v.calcs = i;
        CHECK_STATUS(validate(&v, &g->calcs.at[i].expr, 0));
        g->calc_inputs[i] = TAKE(&v.inputs);
    }
    v.calcs = g->calcs.count;
    v.series = true;
    size_t points = 0;
    for (uint32_t i = 0; i < g->series.count; ++i) {
        const struct sdui_series *series = &g->series.at[i];
        points += series->max_points;
        if (series->max_points > SDUI_MAX_SERIES_POINTS_PER || points > SDUI_MAX_SERIES_POINTS_TOTAL)
            return EXCEEDED;
        CHECK_STATUS(validate(&v, &series->from, 0));
        CHECK_STATUS(validate(&v, &series->to, 0));
        CHECK_STATUS(validate(&v, &series->x_expr, 0));
        CHECK_STATUS(validate(&v, &series->y_expr, 0));
        g->series_inputs[i] = TAKE(&v.inputs);
    }
    return 0;
}

static double math_result(uint8_t op, double a, double b, double c) {
    switch (op) {
    case ABSOLUTE:
        return fabs(a);
    case FLOOR:
        return floor(a);
    case CEIL:
        return ceil(a);
    case ROUND:
        return floor(a + 0.5);
    case SQRT:
        return a >= 0 ? sqrt(a) : NAN;
    case LOG:
        return a > 0 ? log(a) : NAN;
    case EXP:
        return exp(a);
    case MINIMUM:
        return isnan(a) || isnan(b) ? NAN : a <= b ? a : b;
    case MAXIMUM:
        return isnan(a) || isnan(b) ? NAN : a >= b ? a : b;
    case POW:
        return pow(a, b);
    case MOD:
        return b == 0 || !isfinite(a) || !isfinite(b) ? NAN : fmod(a, b);
    case CLAMP:
        if (isnan(a) || isnan(b) || isnan(c) || b > c)
            return NAN;
        return a < b ? b : a > c ? c : a;
    default:
        return NAN;
    }
}

static struct sdui_scalar binary(uint8_t op, struct sdui_scalar lhs, struct sdui_scalar rhs) {
    double a = sdui_as_number(lhs), b = sdui_as_number(rhs), r;
    switch (op) {
    case ADD:
        r = a + b;
        break;
    case SUB:
        r = a - b;
        break;
    case MUL:
        r = a * b;
        break;
    case DIV:
        r = b != 0 && isfinite(b) ? a / b : NAN;
        break;
    case EQ:
        return boolean(sdui_scalar_equal(lhs, rhs));
    case NE:
        return boolean(!sdui_scalar_equal(lhs, rhs));
    case LT:
        return boolean(a < b);
    case LE:
        return boolean(a <= b);
    case GT:
        return boolean(a > b);
    case GE:
        return boolean(a >= b);
    case AND:
        return boolean(sdui_as_bool(lhs) && sdui_as_bool(rhs));
    case OR:
        return boolean(sdui_as_bool(lhs) || sdui_as_bool(rhs));
    default:
        return number(NAN);
    }
    return number(isfinite(r) ? r : NAN);
}

struct evaluation {
    const struct sdui_graph *graph;
    uint32_t budget;
    struct f64_option loop;
};

static int32_t spend(struct evaluation *ev, uint32_t n) {
    if (n > ev->budget)
        return EXCEEDED;
    ev->budget -= n;
    return 0;
}

static int32_t evaluate(struct evaluation *ev, const struct sdui_formula *expr, unsigned depth,
                        struct sdui_scalar *out) {
    if (!expr || depth > SDUI_MAX_EXPR_DEPTH)
        return INVALID;
    CHECK_STATUS(spend(ev, 1));
    const struct sdui_graph *g = ev->graph;
    const struct sdui_formula *args = expr->args;
    struct sdui_scalar a, b;
    if (expr->kind > SDUI_LOOP_VAR && expr->kind != SDUI_INTERP && !args)
        return INVALID;
    switch (expr->kind) {
    case SDUI_LIT:
        *out = expr->literal;
        return 0;
    case SDUI_CELL:
    case SDUI_CALC: {
        const struct sdui_scalar *ref =
            expr->kind == SDUI_CELL ? sdui_cell_value(g, expr->index) : sdui_calc_value(g, expr->index);
        if (!ref)
            return INVALID;
        *out = *ref;
        return 0;
    }
    case SDUI_LOOP_VAR:
        if (!ev->loop.some)
            return INVALID;
        *out = number(ev->loop.value);
        return 0;
    case SDUI_UNARY:
        CHECK_STATUS(evaluate(ev, args, depth + 1, &a));
        *out = expr->op == 0 ? number(-sdui_as_number(a)) : boolean(!sdui_as_bool(a));
        return 0;
    case SDUI_BINARY:
        CHECK_STATUS(evaluate(ev, args, depth + 1, &a));
        if ((expr->op == AND && !sdui_as_bool(a)) || (expr->op == OR && sdui_as_bool(a))) {
            *out = boolean(expr->op == OR);
            return 0;
        }
        CHECK_STATUS(evaluate(ev, args + 1, depth + 1, &b));
        *out = binary(expr->op, a, b);
        return 0;
    case SDUI_TERNARY:
        CHECK_STATUS(evaluate(ev, args, depth + 1, &a));
        return evaluate(ev, args + (sdui_as_bool(a) ? 1 : 2), depth + 1, out);
    case SDUI_MATH_FN: {
        if (expr->op > MOD || expr->argc != arity(expr->op))
            return INVALID;
        double vals[3] = {};
        for (uint8_t i = 0; i < expr->argc; ++i) {
            CHECK_STATUS(evaluate(ev, args + i, depth + 1, &a));
            vals[i] = sdui_as_number(a);
        }
        double n = math_result(expr->op, vals[0], vals[1], vals[2]);
        *out = number(isfinite(n) ? n : NAN);
        return 0;
    }
    case SDUI_FORMAT:
        CHECK_STATUS(evaluate(ev, args, depth + 1, &a));
        *out = string(sdui_format_number(sdui_as_number(a), expr->op));
        return 0;
    case SDUI_INTERP: {
        struct builder buf = {};
        EACH (part, expr->parts) {
            struct slice piece = part->literal;
            char digits[64];
            if (part->expr) {
                const struct sdui_formula *e = part->expr;
                if (e->kind == SDUI_FORMAT) {
                    CHECK_STATUS(spend(ev, 1));
                    CHECK_STATUS(evaluate(ev, e->args, depth + 2, &a));
                    piece = sdui_format_buffer(sdui_as_number(a), e->op, digits);
                } else {
                    CHECK_STATUS(evaluate(ev, e, depth + 1, &a));
                    piece = a.kind == SDUI_NUMBER ? sdui_format_buffer(a.number, SDUI_PLAIN, digits)
                                                  : sdui_display(a);
                }
            }
            if (piece.length > SDUI_MAX_INTERP_BYTES - buf.length)
                return EXCEEDED;
            put(&buf, piece);
        }
        *out = string(built(&buf));
        return 0;
    }
    case SDUI_TABLE_LOOKUP:
    case SDUI_TABLE_COUNT: {
        if (expr->index >= g->tables.count)
            return INVALID;
        const struct sdui_table *table = &g->tables.at[expr->index];
        if (expr->kind == SDUI_TABLE_LOOKUP && !table->rows.count) {
            *out = string(TEXT("—"));
            return 0;
        }
        CHECK_STATUS(evaluate(ev, args, depth + 1, &a));
        if (expr->kind == SDUI_TABLE_LOOKUP) {
            double n = sdui_as_number(a);
            uint32_t idx = !(n > 0) ? 0 : n >= table->rows.count ? table->rows.count - 1 : (uint32_t)n;
            struct sdui_scalar_list row = table->rows.at[idx];
            if (expr->col >= row.count)
                return INVALID;
            *out = row.at[expr->col];
            return 0;
        }
        uint32_t count = 0;
        EACH (row, table->rows) {
            CHECK_STATUS(spend(ev, 1));
            if (expr->col >= row->count)
                return INVALID;
            if (sdui_as_bool(binary(expr->op, row->at[expr->col], a)))
                ++count;
        }
        *out = number(count);
        return 0;
    }
    default:
        return INVALID;
    }
}

int32_t sdui_eval(const struct sdui_graph *g, const struct sdui_formula *expr, struct sdui_scalar *out) {
    struct evaluation ev = {.graph = g, .budget = SDUI_MAX_EVAL_OPS_PER_TURN};
    return evaluate(&ev, expr, 0, out);
}

// PRJ1 hashes the count and each canonical coordinate as little-endian words.
static uint64_t mix(uint64_t hash, uint64_t word) {
    for (unsigned i = 0; i < 8; ++i) {
        hash ^= (uint8_t)word;
        hash *= UINT64_C(0x100000001b3);
        word >>= 8;
    }
    return hash;
}

static int32_t evaluate_series(struct evaluation *ev, const struct sdui_series *series,
                               struct sdui_series_value *out) {
    uint32_t before = ev->budget;
    struct sdui_scalar from, to;
    CHECK_STATUS(evaluate(ev, &series->from, 0, &from));
    CHECK_STATUS(evaluate(ev, &series->to, 0, &to));
    double start = sdui_as_number(from), end = sdui_as_number(to);
    uint32_t count = 0;
    if (isfinite(start) && isfinite(end) && end >= start) {
        double span = floor(end - start);
        count = span >= series->max_points ? series->max_points : (uint32_t)span + 1;
    }
    struct sdui_point_list points = {};
    uint64_t hash = mix(UINT64_C(0xcbf29ce484222325), count);
    if (out)
        points = (struct sdui_point_list){allocate(count * sizeof *points.at), count, count};
    for (uint32_t i = 0; i < count; ++i) {
        ev->loop = (struct f64_option){true, start + i};
        struct sdui_scalar x, y;
        CHECK_STATUS(evaluate(ev, &series->x_expr, 0, &x));
        CHECK_STATUS(evaluate(ev, &series->y_expr, 0, &y));
        if (out) {
            points.at[i] = (struct sdui_point){sdui_as_number(x), sdui_as_number(y)};
            hash = mix(mix(hash, double_bits(points.at[i].x)), double_bits(points.at[i].y));
        }
    }
    ev->loop.some = false;
    if (out)
        *out = (struct sdui_series_value){points, hash, before - ev->budget};
    return 0;
}

struct replacement {
    uint16_t idx;
    struct sdui_scalar value;
};
struct old_calc {
    uint32_t idx, ops;
    struct sdui_scalar value;
};
struct old_series {
    uint32_t idx;
    struct sdui_series_value value;
};
LIST(old_calcs, struct old_calc);
LIST(old_series_list, struct old_series);

struct sdui_replaced {
    uint32_t last_turn_ops, count;
    struct replacement cells[SDUI_MAX_ASSIGNMENTS_PER_EVENT];
    struct old_calcs calcs;
    struct old_series_list series;
};

void sdui_undo(struct sdui_graph *g, struct sdui_undo turn) {
    const struct sdui_replaced *old = turn.previous;
    if (!old)
        return;
    for (uint32_t i = 0; i < old->count; ++i)
        g->values.at[old->cells[i].idx] = old->cells[i].value;
    EACH (calc, old->calcs) {
        g->calc_values.at[calc->idx] = calc->value;
        g->calc_ops[calc->idx] = calc->ops;
    }
    EACH (series, old->series)
        g->series_values[series->idx] = series->value;
    g->last_turn_ops = old->last_turn_ops;
}

static bool affected(struct sdui_inputs inputs, struct sdui_inputs changed) {
    return (inputs.cells & changed.cells) || (inputs.calcs & changed.calcs);
}

// An untouched formula spends the same budget as its last evaluation. Incremental
// evaluation must refuse precisely the same over-budget turns as a full evaluation.
static int32_t recompute(struct sdui_graph *g, struct sdui_replaced *old, struct sdui_inputs changed,
                         uint32_t budget) {
    struct evaluation ev = {.graph = g, .budget = budget};
    for (uint32_t i = 0; i < g->calcs.count; ++i) {
        if (old && !affected(g->calc_inputs[i], changed)) {
            CHECK_STATUS(spend(&ev, g->calc_ops[i]));
            continue;
        }
        uint32_t before = ev.budget;
        struct sdui_scalar value;
        CHECK_STATUS(evaluate(&ev, &g->calcs.at[i].expr, 0, &value));
        if (old) {
            if (!sdui_scalar_equal(value, g->calc_values.at[i]))
                changed.calcs |= UINT64_C(1) << i;
            PUSH(&old->calcs, {i, g->calc_ops[i], g->calc_values.at[i]});
        }
        g->calc_values.at[i] = value;
        g->calc_ops[i] = before - ev.budget;
    }
    for (uint32_t i = 0; i < g->series.count; ++i) {
        if (old && !affected(g->series_inputs[i], changed)) {
            CHECK_STATUS(spend(&ev, g->series_values[i].ops));
            continue;
        }
        struct sdui_series_value value;
        CHECK_STATUS(evaluate_series(&ev, &g->series.at[i], g->series_values ? &value : nullptr));
        if (old)
            PUSH(&old->series, {i, g->series_values[i]});
        if (g->series_values)
            g->series_values[i] = value;
    }
    g->last_turn_ops = SDUI_MAX_EVAL_OPS_PER_TURN - ev.budget;
    return 0;
}

static void mutable_storage(struct sdui_graph *g) {
    uint32_t cells = g->cells.count, calcs = g->calcs.count;
    g->values = (struct sdui_scalar_list){allocate(cells * sizeof *g->values.at), cells, cells};
    g->calc_values = (struct sdui_scalar_list){allocate(calcs * sizeof *g->calc_values.at), calcs, calcs};
    g->calc_ops = allocate(calcs * sizeof *g->calc_ops);
    g->series_values = allocate(g->series.count * sizeof *g->series_values);
}

static int32_t build(struct sdui_graph *g) {
    CHECK_STATUS(validate_graph(g));
    for (uint32_t i = 0; i < g->cells.count; ++i)
        g->values.at[i] = g->cells.at[i].init;
    return recompute(g, nullptr, (struct sdui_inputs){}, SDUI_MAX_EVAL_OPS_PER_TURN);
}

int32_t sdui_validate_defs(struct sdui_cell_list cells, struct sdui_table_list tables,
                           struct sdui_calc_list calcs, struct sdui_series_list series) {
    // Validation needs the preceding calculations but does not retain any point buffers.
    struct sdui_scalar values[SDUI_MAX_CELLS], computed[SDUI_MAX_CALCS];
    struct sdui_inputs calc_inputs[SDUI_MAX_CALCS], series_inputs[SDUI_MAX_SERIES];
    uint32_t ops[SDUI_MAX_CALCS];
    struct sdui_graph g = {.cells = cells,
                           .tables = tables,
                           .calcs = calcs,
                           .series = series,
                           .values = {values, cells.count, 0},
                           .calc_values = {computed, calcs.count, 0},
                           .calc_inputs = calc_inputs,
                           .series_inputs = series_inputs,
                           .calc_ops = ops};
    return build(&g);
}

int32_t sdui_graph_build(struct sdui_cell_list cells, struct sdui_table_list tables,
                         struct sdui_calc_list calcs, struct sdui_series_list series,
                         struct sdui_graph *out) {
    if (cells.count > SDUI_MAX_CELLS || calcs.count > SDUI_MAX_CALCS || series.count > SDUI_MAX_SERIES)
        return EXCEEDED;
    struct sdui_graph g = {.cells = cells, .tables = tables, .calcs = calcs, .series = series};
    mutable_storage(&g);
    g.calc_inputs = allocate(calcs.count * sizeof *g.calc_inputs);
    g.series_inputs = allocate(series.count * sizeof *g.series_inputs);
    CHECK_STATUS(build(&g));
    *out = g;
    return 0;
}

static struct sdui_scalar import_scalar(struct sdui_scalar v) {
    if (v.kind == SDUI_NUMBER)
        return number(v.number);
    if (v.kind == SDUI_STR)
        return string(slice_copy(v.str));
    return v;
}

int32_t sdui_migrate(struct sdui_graph *g, const struct sdui_graph *old) {
    struct sdui_graph next = *g;
    mutable_storage(&next);
    for (uint32_t i = 0; i < g->cells.count; ++i) {
        const struct sdui_cell *cell = &g->cells.at[i];
        next.values.at[i] = g->values.at[i];
        for (uint32_t j = 0; j < old->cells.count; ++j) {
            struct sdui_scalar v = old->values.at[j];
            if (v.kind == cell->init.kind && slice_equal(cell->name, old->cells.at[j].name)) {
                CHECK_STATUS(check_value(v));
                next.values.at[i] = import_scalar(v);
                break;
            }
        }
    }
    CHECK_STATUS(recompute(&next, nullptr, (struct sdui_inputs){}, SDUI_MAX_EVAL_OPS_PER_TURN));
    *g = next;
    return 0;
}

static int32_t apply(struct sdui_graph *g, const struct replacement *writes, uint32_t count, uint32_t budget,
                     struct sdui_undo *out) {
    struct sdui_replaced *old = NEW(struct sdui_replaced);
    old->last_turn_ops = g->last_turn_ops;
    old->count = count;
    struct sdui_inputs changed = {};
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t idx = writes[i].idx;
        old->cells[i] = (struct replacement){idx, g->values.at[idx]};
        if (!sdui_scalar_equal(old->cells[i].value, writes[i].value))
            changed.cells |= UINT32_C(1) << idx;
        g->values.at[idx] = writes[i].value;
    }
    struct sdui_undo turn = {.changed = changed.cells != 0, .previous = old};
    int32_t status = recompute(g, old, changed, budget);
    if (status)
        sdui_undo(g, turn);
    else
        *out = turn;
    return status;
}

int32_t sdui_stage_cell(struct sdui_graph *g, uint16_t idx, struct sdui_scalar value, struct sdui_undo *out) {
    const struct sdui_scalar *current = sdui_cell_value(g, idx);
    if (!current || current->kind != value.kind)
        return INVALID;
    CHECK_STATUS(check_value(value));
    if (sdui_scalar_equal(*current, value)) {
        g->last_turn_ops = 0;
        *out = (struct sdui_undo){};
        return 0;
    }
    struct replacement write = {idx, import_scalar(value)};
    return apply(g, &write, 1, SDUI_MAX_EVAL_OPS_PER_TURN, out);
}

int32_t sdui_stage_assignments(struct sdui_graph *g, struct sdui_assign_list ops, struct sdui_undo *out) {
    if (ops.count > SDUI_MAX_ASSIGNMENTS_PER_EVENT)
        return EXCEEDED;
    uint32_t seen = 0;
    size_t counts = 0;
    EACH (op, ops) {
        if (op->target_cell >= g->values.count)
            return INVALID;
        uint32_t bit = UINT32_C(1) << op->target_cell;
        if (seen & bit)
            return INVALID;
        seen |= bit;
        CHECK_STATUS(
            sdui_validate_expr(&op->expr, g->values.count, g->calcs.count, g->tables, false, 0, &counts));
    }
    // Every right-hand side sees the state before this event.
    struct evaluation ev = {.graph = g, .budget = SDUI_MAX_EVAL_OPS_PER_TURN};
    struct replacement writes[SDUI_MAX_ASSIGNMENTS_PER_EVENT];
    for (uint32_t i = 0; i < ops.count; ++i) {
        const struct sdui_assign *op = &ops.at[i];
        struct sdui_scalar v;
        CHECK_STATUS(evaluate(&ev, &op->expr, 0, &v));
        switch (g->values.at[op->target_cell].kind) {
        case SDUI_NUMBER:
            v = number(sdui_as_number(v));
            break;
        case SDUI_BOOL:
            v = boolean(sdui_as_bool(v));
            break;
        case SDUI_STR:
            v = string(sdui_display(v));
            break;
        }
        CHECK_STATUS(check_value(v));
        writes[i] = (struct replacement){op->target_cell, v};
    }
    return apply(g, writes, ops.count, ev.budget, out);
}
#endif
