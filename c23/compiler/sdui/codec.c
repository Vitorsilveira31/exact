// sdui/wire/src/codec.rs and style_preset.rs (LLP 1210.000, 1219.000)
#include "../base/flags.h"
#if EXACT_SDUI
#include "codec-read.h"
#include "../base/file.h"

static bool within(struct sdui_reader *r, size_t value, size_t limit) {
    if (value > limit)
        refuse(r, EXACT_SDUI_ERR_BUDGET_EXCEEDED);
    return !r->error;
}

static bool charge(struct sdui_reader *r, size_t *used, size_t count, size_t limit) {
    if (!within(r, *used, limit) || !within(r, count, limit - *used))
        return false;
    *used += count;
    return true;
}

static bool items(struct sdui_reader *r, size_t count) {
    size_t limit = r->profile == SDUI_SANDBOXED ? 512 : 4096;
    return within(r, count, r->input.length) && charge(r, &r->budget->items_used, count, limit);
}

static struct slice field(struct sdui_reader *r, uint32_t limit, bool text) {
    uint32_t size = text ? half(r) : word(r);
    size_t cap = r->profile == SDUI_SANDBOXED ? 262144 : 2097152;
    if (!within(r, size, limit)
        || (text && !within(r, size, r->profile == SDUI_SANDBOXED ? 1024 : 16384))
        || !within(r, size, (uint64_t)r->input.length * 64)
        || !charge(r, &r->budget->alloc_used, size, cap))
        return (struct slice){};
    if (text)
        r->budget->strings_used += size;
    struct slice value = take(r, size);
    if (!r->error && text && !valid_utf8(value.at, value.length))
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    // The owner may reuse its stream buffer as soon as this frame returns.
    return r->error ? (struct slice){} : slice_copy(value);
}

static struct slice string(struct sdui_reader *r, uint32_t limit) {
    return field(r, limit, true);
}

static struct sdui_scalar scalar(struct sdui_reader *r) {
    struct sdui_scalar s = {.kind = byte(r)};
    switch (s.kind) {
    case SDUI_NUMBER:
        s.number = sdui_canonical(bits_double(little(r, 8)));
        break;
    case SDUI_BOOL:
        s.boolean = byte(r) != 0;
        break;
    case SDUI_STR:
        s.str = string(r, SDUI_MAX_STRING_BYTES);
        break;
    default:
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    }
    return s;
}

static uint8_t tag(struct sdui_reader *r, uint8_t max) {
    uint8_t value = byte(r);
    if (value > max)
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    return value;
}

static void expression(struct sdui_reader *r, struct sdui_formula *expr, unsigned depth) {
    if (depth > SDUI_MAX_EXPR_DEPTH) {
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        return;
    }
    expr->kind = tag(r, SDUI_TABLE_COUNT);
    if (r->error)
        return;
    switch (expr->kind) {
    case SDUI_LIT:
        expr->literal = scalar(r);
        return;
    case SDUI_CELL:
    case SDUI_CALC:
        expr->index = half(r);
        return;
    case SDUI_LOOP_VAR:
        return;
    case SDUI_UNARY:
        expr->op = tag(r, 1);
        expr->argc = 1;
        break;
    case SDUI_BINARY:
        expr->op = tag(r, 11);
        expr->argc = 2;
        break;
    case SDUI_TERNARY:
        expr->argc = 3;
        break;
    case SDUI_MATH_FN:
        expr->op = tag(r, 11);
        expr->argc = tag(r, 3);
        break;
    case SDUI_FORMAT:
        expr->op = tag(r, SDUI_COMPACT);
        expr->argc = 1;
        break;
    case SDUI_INTERP: {
        uint8_t count = byte(r);
        if (!within(r, count, 32))
            return;
        for (uint8_t i = 0; i < count && !r->error; ++i) {
            struct sdui_interp part = {};
            if (tag(r, 1)) {
                part.expr = NEW(struct sdui_formula);
                expression(r, part.expr, depth + 1);
            } else
                part.literal = string(r, 256);
            PUSH(&expr->parts, part);
        }
        return;
    }
    case SDUI_TABLE_LOOKUP:
    case SDUI_TABLE_COUNT:
        expr->index = half(r);
        expr->col = half(r);
        if (expr->kind == SDUI_TABLE_COUNT)
            expr->op = tag(r, 11);
        expr->argc = 1;
        break;
    }
    if (!expr->argc || r->error)
        return;
    expr->args = allocate(expr->argc * sizeof *expr->args);
    for (uint8_t i = 0; i < expr->argc && !r->error; ++i)
        expression(r, &expr->args[i], depth + 1);
}

static void read_attr(struct sdui_reader *r, struct sdui_attr *attr) {
    attr->kind = tag(r, SDUI_VECTOR_SCENE);
    switch (attr->kind) {
    case SDUI_TEXT_SINK:
        attr->sink = byte(r);
        expression(r, &attr->expr, 0);
        break;
    case SDUI_NUMERIC_PROP:
        attr->prop = byte(r);
        attr->value = bits_double(little(r, 8));
        if (!isfinite(attr->value))
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        break;
    case SDUI_BINDING_CELL:
        attr->cell_idx = half(r);
        break;
    case SDUI_FORMAT_HINT:
        attr->fmt = tag(r, SDUI_COMPACT);
        break;
    case SDUI_CHART_SPEC:
        attr->mark = tag(r, 5);
        attr->series_idx = half(r);
        break;
    case SDUI_EACH_TABLE:
        attr->table_idx = half(r);
        break;
    case SDUI_VISIBILITY:
        expression(r, &attr->expr, 0);
        break;
    case SDUI_ISLAND_REF:
        attr->component_id = string(r, 64);
        attr->slot_name = string(r, 64);
        attr->fallback_node = half(r);
        break;
    case SDUI_FORBIDDEN_STRING_SINK:
        attr->bytes = string(r, 64);
        break;
    case SDUI_MATH_AST:
    case SDUI_DIAGRAM_SPEC:
        attr->bytes = field(r, 16384, false);
        break;
    case SDUI_VECTOR_SCENE:
        attr->bytes = field(r, 65536, false);
        break;
    }
}

static void read_action(struct sdui_reader *r, struct sdui_action *action) {
    action->kind = tag(r, SDUI_SERVER_ACTION);
    if (action->kind == SDUI_SERVER_ACTION) {
        action->action_name = string(r, 64);
        action->envelope_digest = little(r, 8);
        if (r->profile == SDUI_SANDBOXED)
            refuse(r, EXACT_SDUI_ERR_PROFILE_MISMATCH);
        return;
    }
    if (action->kind != SDUI_LOCAL)
        return;
    uint8_t count = byte(r);
    if (!within(r, count, SDUI_MAX_ASSIGNMENTS_PER_EVENT))
        return;
    for (uint8_t i = 0; i < count && !r->error; ++i) {
        struct sdui_assign op = {.target_cell = half(r)};
        expression(r, &op.expr, 0);
        PUSH(&action->assignments, op);
    }
    action->emit = byte(r) != 0;
    if (!action->emit)
        return;
    action->action_name = string(r, 64);
    count = byte(r);
    if (!within(r, count, 16))
        return;
    for (uint8_t i = 0; i < count && !r->error; ++i) {
        struct sdui_field field = {.key = string(r, 64)};
        EACH (prior, action->fields)
            if (slice_equal(prior->key, field.key))
                refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        expression(r, &field.expr, 0);
        PUSH(&action->fields, field);
    }
}

static void read_node(struct sdui_reader *r, struct sdui_node *node) {
    node->parent = half(r);
    node->kind = byte(r);
    if ((node->kind >= SDUI_SELECT && node->kind <= SDUI_EACH)
        || (node->kind > SDUI_PREVIEW_CARD && node->kind != SDUI_COMPONENT_ISLAND
            && node->kind != SDUI_DEFERRED_SLOT)) {
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        return;
    }
    node->template_id = word(r);
    node->style_rule = half(r);
    uint8_t count = byte(r);
    if (!within(r, count, 16))
        return;
    for (uint8_t i = 0; i < count && !r->error; ++i) {
        struct sdui_attr attr = {};
        read_attr(r, &attr);
        PUSH(&node->attrs, attr);
    }
    read_action(r, &node->action);
}

static void validate_expr(struct sdui_reader *r, const struct sdui_skeleton *s,
                          const struct sdui_formula *expr, bool series, size_t *counts) {
    if (!r->error)
        r->error = sdui_validate_expr(expr, s->cells.count, s->calcs.count, s->tables, series, 0, counts);
}

// Appended nodes have no skeleton in this frame. Only the stateless checks apply to them.
static void validate_node(struct sdui_reader *r, const struct sdui_node *node, const struct sdui_skeleton *s) {
    if (r->profile == SDUI_SANDBOXED && node->kind >= SDUI_COMPONENT_ISLAND)
        refuse(r, EXACT_SDUI_ERR_PROFILE_MISMATCH);
    EACH (attr, node->attrs) {
        if (attr->kind == SDUI_ISLAND_REF && r->profile == SDUI_SANDBOXED)
            refuse(r, EXACT_SDUI_ERR_PROFILE_MISMATCH);
        if (attr->kind == SDUI_FORBIDDEN_STRING_SINK || (attr->kind == SDUI_TEXT_SINK && attr->sink > 5))
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    }
    EACH (op, node->action.assignments)
        for (const struct sdui_assign *prev = node->action.assignments.at; prev < op; ++prev)
            if (prev->target_cell == op->target_cell)
                refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    if (!s || r->error)
        return;
    size_t counts = 0;
    EACH (attr, node->attrs) {
        if (attr->kind == SDUI_TEXT_SINK || attr->kind == SDUI_VISIBILITY)
            validate_expr(r, s, &attr->expr, false, &counts);
        if ((attr->kind == SDUI_BINDING_CELL && attr->cell_idx >= s->cells.count)
            || (attr->kind == SDUI_CHART_SPEC && attr->series_idx >= s->series.count)
            || (attr->kind == SDUI_EACH_TABLE && attr->table_idx >= s->tables.count))
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    }
    EACH (op, node->action.assignments) {
        if (op->target_cell >= s->cells.count)
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        validate_expr(r, s, &op->expr, false, &counts);
    }
    EACH (field, node->action.fields)
        validate_expr(r, s, &field->expr, false, &counts);
}

static void tables(struct sdui_reader *r, struct sdui_skeleton *s) {
    uint16_t count = half(r);
    if (!within(r, count, SDUI_MAX_TABLES))
        return;
    uint32_t total_rows = 0;
    for (uint16_t i = 0; i < count && !r->error; ++i) {
        struct sdui_table table = {.name = string(r, 64)};
        uint16_t columns = half(r);
        if (!columns || columns > SDUI_MAX_TABLE_COLUMNS) {
            refuse(r, EXACT_SDUI_ERR_BUDGET_EXCEEDED);
            return;
        }
        for (uint16_t col = 0; col < columns; ++col)
            PUSH(&table.cols, string(r, 64));
        uint16_t rows = half(r);
        total_rows += rows;
        if (!within(r, total_rows, SDUI_MAX_TABLE_ROWS_TOTAL))
            return;
        for (uint16_t j = 0; j < rows && items(r, 1); ++j) {
            struct sdui_scalar_list row = {};
            for (uint16_t col = 0; col < columns; ++col)
                PUSH(&row, scalar(r));
            PUSH(&table.rows, row);
        }
        PUSH(&s->tables, table);
    }
}

static void definitions(struct sdui_reader *r, struct sdui_skeleton *s) {
    uint16_t count = half(r);
    if (!within(r, count, SDUI_MAX_CELLS))
        return;
    for (uint16_t i = 0; i < count && items(r, 1); ++i) {
        struct sdui_cell cell = {.name = string(r, 64)};
        cell.init = scalar(r);
        PUSH(&s->cells, cell);
    }
    tables(r, s);
    size_t counts = 0;
    count = half(r);
    if (!within(r, count, SDUI_MAX_CALCS))
        return;
    for (uint16_t i = 0; i < count && items(r, 1); ++i) {
        struct sdui_calc calc = {.name = string(r, 64)};
        expression(r, &calc.expr, 0);
        validate_expr(r, s, &calc.expr, false, &counts);
        PUSH(&s->calcs, calc);
    }
    count = half(r);
    if (!within(r, count, SDUI_MAX_SERIES))
        return;
    for (uint16_t i = 0; i < count && items(r, 1); ++i) {
        struct sdui_series series = {.name = string(r, 64)};
        expression(r, &series.from, 0);
        expression(r, &series.to, 0);
        series.max_points = half(r);
        expression(r, &series.x_expr, 0);
        expression(r, &series.y_expr, 0);
        validate_expr(r, s, &series.from, true, &counts);
        validate_expr(r, s, &series.to, true, &counts);
        validate_expr(r, s, &series.x_expr, true, &counts);
        validate_expr(r, s, &series.y_expr, true, &counts);
        PUSH(&s->series, series);
    }
}

static void styles(struct sdui_reader *r, struct sdui_skeleton *s) {
    s->style_ir = field(r, r->profile == SDUI_SANDBOXED ? 16384 : 65536, false);
    if (r->error)
        return;
    if (s->style_ir.length) {
        if (!slice_starts(s->style_ir, TEXT("SPT1"))) {
            if (r->profile == SDUI_SANDBOXED)
                refuse(r, EXACT_SDUI_ERR_PROFILE_MISMATCH);
            else if (!sdui_valid_style_ir(s->style_ir))
                refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
            return;
        }
        struct sdui_reader packed = {.input = slice_from(s->style_ir, 4)};
        uint8_t count = byte(&packed);
        if (!within(r, count, SDUI_MAX_STYLE_PRESETS))
            return;
        if (packed.error || packed.input.length != 4u * count) {
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
            return;
        }
        for (uint8_t i = 0; i < count; ++i) {
            uint32_t w = word(&packed);
            struct sdui_style style = {
                w & 15, (w >> 4) & 15, (w >> 8) & 15,
                (w >> 12) & 15, (w >> 16) & 15, (w >> 20) & 15, w,
            };
            if (w >> 24 || style.surface > 7 || style.tone > 6 || style.emphasis > 6
                || style.padding > 5 || style.gap > 5 || style.align > 4) {
                refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
                return;
            }
            PUSH(&s->style_presets, style);
        }
    }
    EACH (node, s->nodes)
        if (node->style_rule > s->style_presets.count)
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
}

static void skeleton(struct sdui_reader *r, struct sdui_skeleton *s) {
    s->version = word(r);
    definitions(r, s);
    uint16_t count = half(r);
    if (!items(r, count))
        return;
    uint8_t *depths = count ? allocate(count) : nullptr;
    uint8_t limit = r->profile == SDUI_SANDBOXED ? SDUI_MAX_DEPTH_SANDBOXED : SDUI_MAX_DEPTH_FIRST_PARTY;
    for (uint16_t i = 0; i < count && !r->error; ++i) {
        struct sdui_node node = {};
        read_node(r, &node);
        if (r->error)
            return;
        uint16_t parent = node.parent;
        if (parent != UINT16_MAX && (parent >= i || depths[parent] >= limit)) {
            refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
            return;
        }
        depths[i] = parent == UINT16_MAX ? 0 : depths[parent] + 1;
        validate_node(r, &node, s);
        PUSH(&s->nodes, node);
    }
    styles(r, s);
}

static void frame_body(struct sdui_reader *r, struct sdui_frame *out) {
    out->kind = byte(r);
    switch (out->kind) {
    case SDUI_INIT:
        out->init.id = string(r, 64);
        out->init.title = string(r, 256);
        out->init.envelope_digest = little(r, 8);
        break;
    case SDUI_SKELETON:
        out->skeleton_id = little(r, 8);
        skeleton(r, &out->skeleton);
        break;
    case SDUI_SLOT_DELTA: {
        out->skeleton_id = little(r, 8);
        out->delta.seq = little(r, 8);
        uint16_t count = half(r);
        if (!within(r, count, SDUI_MAX_SLOT_DELTA_PATCHES) || !items(r, count))
            return;
        for (uint16_t i = 0; i < count && !r->error; ++i) {
            struct sdui_patch patch = {.cell_idx = half(r)};
            patch.value = scalar(r);
            PUSH(&out->delta.patches, patch);
        }
        break;
    }
    case SDUI_APPEND_NODE:
        if (items(r, 1)) {
            read_node(r, &out->append_node);
            validate_node(r, &out->append_node, nullptr);
        }
        break;
    case SDUI_APPEND_ROW: {
        out->append_row.table_idx = half(r);
        uint16_t count = half(r);
        if (!within(r, count, 16))
            return;
        for (uint16_t i = 0; i < count && !r->error; ++i)
            PUSH(&out->append_row.values, scalar(r));
        break;
    }
    case SDUI_WIDGET_EVENT:
        out->event.action = string(r, 64);
        out->event.payload_json = string(r, SDUI_MAX_EVENT_PAYLOAD_BYTES);
        break;
    case SDUI_DONE:
        out->skeleton_id = little(r, 8);
        break;
    default:
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
    }
}

int32_t sdui_decode_budget(enum sdui_profile profile, struct u8_list bytes, struct sdui_frame *out,
                           struct sdui_budget *budget) {
    if (!budget || !out || (!bytes.at && bytes.count)
        || (profile != SDUI_FIRST_PARTY && profile != SDUI_SANDBOXED))
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_reader r = {.input = text_of_bytes(bytes), .profile = profile, .budget = budget};
    if (!charge(&r, &budget->bytes_used, bytes.count, budget->max_bytes))
        return r.error;
    if (bytes.count < 6)
        return EXACT_SDUI_ERR_INVALID_DATA;
    if (!slice_is(take(&r, 4), profile == SDUI_FIRST_PARTY ? "X3RS" : "X3WD"))
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (byte(&r) != 1)
        return EXACT_SDUI_ERR_INVALID_DATA;
    struct sdui_frame frame = {};
    frame_body(&r, &frame);
    if (r.error)
        return r.error;
    if (r.input.length)
        return EXACT_SDUI_ERR_INVALID_DATA;
    *out = frame;
    return EXACT_SDUI_OK;
}

int32_t sdui_decode(enum sdui_profile profile, struct u8_list bytes, struct sdui_frame *out) {
    struct sdui_budget budget = {.max_bytes = profile == SDUI_SANDBOXED ? 131072 : 1048576};
    return sdui_decode_budget(profile, bytes, out, &budget);
}
#endif
