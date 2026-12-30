// sdui/wire/src/cells.rs and format.rs
#ifndef EXACT_SDUI_CELLS_H
#define EXACT_SDUI_CELLS_H
#include "../base/common.h"
#include "../../../sdui/include/exact_sdui.h"

enum {
    SDUI_MAX_CELLS = 32,
    SDUI_MAX_STRING_BYTES = 1024,
    SDUI_MAX_CALCS = 64,
    SDUI_MAX_EXPR_DEPTH = 16,
    SDUI_MAX_TABLES = 4,
    SDUI_MAX_TABLE_ROWS_TOTAL = 256,
    SDUI_MAX_SERIES = 4,
    SDUI_MAX_SERIES_POINTS_PER = 120,
    SDUI_MAX_SERIES_POINTS_TOTAL = 240,
    SDUI_MAX_COUNT_NODES = 8,
    SDUI_MAX_INTERP_BYTES = 256,
    SDUI_MAX_ASSIGNMENTS_PER_EVENT = 4,
    SDUI_MAX_EVAL_OPS_PER_TURN = 4096
};

enum {
    SDUI_PLAIN,
    SDUI_FIXED0,
    SDUI_FIXED1,
    SDUI_FIXED2,
    SDUI_USD,
    SDUI_USD_WHOLE,
    SDUI_PERCENT0,
    SDUI_PERCENT1,
    SDUI_PERCENT2,
    SDUI_COMPACT
};
enum { SDUI_NUMBER, SDUI_BOOL, SDUI_STR };
struct sdui_scalar {
    uint8_t kind;
    union {
        double number;
        bool boolean;
        struct slice str;
    };
};
LIST(sdui_scalar_list, struct sdui_scalar);
LIST(sdui_row_list, struct sdui_scalar_list);
struct sdui_interp {
    struct slice literal;
    struct sdui_formula *expr;
};
LIST(sdui_interp_list, struct sdui_interp);
enum {
    SDUI_LIT,
    SDUI_CELL,
    SDUI_CALC,
    SDUI_LOOP_VAR,
    SDUI_UNARY,
    SDUI_BINARY,
    SDUI_TERNARY,
    SDUI_MATH_FN,
    SDUI_FORMAT,
    SDUI_INTERP,
    SDUI_TABLE_LOOKUP,
    SDUI_TABLE_COUNT
};
struct sdui_formula {
    uint8_t kind, op, argc;
    uint16_t index, col;
    struct sdui_formula *args;
    struct sdui_scalar literal;
    struct sdui_interp_list parts;
};
struct sdui_cell {
    struct slice name;
    struct sdui_scalar init;
};
struct sdui_table {
    struct slice name;
    struct slice_list cols;
    struct sdui_row_list rows;
};
struct sdui_calc {
    struct slice name;
    struct sdui_formula expr;
};
struct sdui_series {
    struct slice name;
    struct sdui_formula from, to;
    uint16_t max_points;
    struct sdui_formula x_expr, y_expr;
};
struct sdui_assign {
    uint16_t target_cell;
    struct sdui_formula expr;
};
struct sdui_point {
    double x, y;
};
LIST(sdui_cell_list, struct sdui_cell);
LIST(sdui_table_list, struct sdui_table);
LIST(sdui_calc_list, struct sdui_calc);
LIST(sdui_series_list, struct sdui_series);
LIST(sdui_assign_list, struct sdui_assign);
LIST(sdui_point_list, struct sdui_point);

struct sdui_graph {
    struct sdui_cell_list cells;
    struct sdui_table_list tables;
    struct sdui_calc_list calcs;
    struct sdui_series_list series;
    struct sdui_scalar_list values, calc_values;
    struct sdui_inputs *calc_inputs, *series_inputs;
    uint32_t *calc_ops;
    struct sdui_series_value *series_values;
    uint32_t last_turn_ops;
};
struct sdui_undo {
    bool changed;
    struct sdui_replaced *previous;
};

double sdui_canonical(double v);
bool sdui_canonical_eq(double a, double b);
struct slice sdui_format_buffer(double v, uint8_t fmt, char buf[64]);
struct slice sdui_format_number(double v, uint8_t fmt);
bool sdui_scalar_equal(struct sdui_scalar a, struct sdui_scalar b);
bool sdui_as_bool(struct sdui_scalar v);
double sdui_as_number(struct sdui_scalar v);
struct slice sdui_display(struct sdui_scalar v);
int32_t sdui_validate_expr(const struct sdui_formula *expr, size_t cell_count, size_t max_calc,
                           struct sdui_table_list tables, bool in_series, size_t depth, size_t *counts);
int32_t sdui_validate_defs(struct sdui_cell_list cells, struct sdui_table_list tables,
                           struct sdui_calc_list calcs, struct sdui_series_list series);
int32_t sdui_graph_build(struct sdui_cell_list cells, struct sdui_table_list tables,
                         struct sdui_calc_list calcs, struct sdui_series_list series, struct sdui_graph *out);
int32_t sdui_eval(const struct sdui_graph *g, const struct sdui_formula *expr, struct sdui_scalar *out);
int32_t sdui_migrate(struct sdui_graph *g, const struct sdui_graph *old);
int32_t sdui_stage_cell(struct sdui_graph *g, uint16_t idx, struct sdui_scalar value, struct sdui_undo *out);
int32_t sdui_stage_assignments(struct sdui_graph *g, struct sdui_assign_list ops, struct sdui_undo *out);
void sdui_undo(struct sdui_graph *g, struct sdui_undo turn);
const struct sdui_scalar *sdui_cell_value(const struct sdui_graph *g, uint16_t idx);
const struct sdui_scalar *sdui_calc_value(const struct sdui_graph *g, uint16_t idx);
struct sdui_point_list sdui_series_points(const struct sdui_graph *g, uint16_t idx);
uint64_t sdui_series_hash(const struct sdui_graph *g, uint16_t idx);
struct slice sdui_series_name(const struct sdui_graph *g, uint16_t idx);
#endif
