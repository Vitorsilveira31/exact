// contract/validate/src/{lib,dag}.rs
#include "contract-validate.h"
#include "../lower/lower.h"
#include "../base/file.h"
#include <string.h>

// ---- Program loading ----------------------------------------------------------------

bool verify_program_load(struct slice app, struct verify_program *out) {
    *out = (struct verify_program){};
    struct slice entry = path_join(app, TEXT("app.contract"));
    struct slice src = {};
    struct file_error read = {};
    if (!file_read_text(entry, &src, &read))
        return false;
    struct ast_file_sources_sources_pair loaded = {};
    struct compile_error_list errors = {};
    if (!sources_load(entry, src, app, &loaded, &errors))
        return false;
    struct lower_error port_error = {};
    if (!collection_check_collection_port(&loaded.first, &port_error))
        return false;
    struct expanded_syntax_error_list_pair expansion =
        inline_expand_checked_for_verification(&loaded.first);
    if (expansion.second.count)
        return false;
    out->file = loaded.first;
    out->expanded = expansion.first;
    out->loaded = true;
    return true;
}

// ---- Symbolic observation DAG -------------------------------------------------------

enum cv_node_kind : uint8_t {
    CV_NUMBER, CV_STR, CV_BOOL, CV_NONE, CV_UNIT, CV_SLOT, CV_PARAM, CV_DERIVE,
    CV_RESOURCE, CV_SOME, CV_UNARY, CV_BINARY, CV_CONCAT, CV_TERNARY, CV_STDLIB,
    CV_LIST, CV_RECORD, CV_FIELD,
};

struct cv_node {
    enum cv_node_kind kind;
    uint64_t number;
    struct slice str;
    bool boolean;
    uint32_t a;
    uint32_t *children;
    uint32_t count;
};

struct cv_arena {
    struct cv_node *nodes;
    uint32_t count, room;
    size_t created;
};

static bool cv_node_equal(const struct cv_node *x, const struct cv_node *y) {
    if (x->kind != y->kind || x->a != y->a || x->count != y->count || x->boolean != y->boolean
        || x->number != y->number || !slice_equal(x->str, y->str))
        return false;
    for (uint32_t i = 0; i < x->count; i++)
        if (x->children[i] != y->children[i])
            return false;
    return true;
}

static uint32_t cv_mk_node(struct cv_arena *arena, struct cv_node node) {
    for (uint32_t i = 0; i < arena->count; i++)
        if (cv_node_equal(&arena->nodes[i], &node))
            return i;
    if (arena->count == arena->room) {
        uint32_t room = arena->room ? arena->room * 2 : 16;
        struct cv_node *grown = allocate(room * sizeof *grown);
        if (arena->count)
            memcpy(grown, arena->nodes, arena->count * sizeof *grown);
        arena->nodes = grown;
        arena->room = room;
    }
    uint32_t id = arena->count;
    arena->nodes[arena->count++] = node;
    arena->created++;
    return id;
}

static uint32_t cv_mk_leaf(struct cv_arena *arena, enum cv_node_kind kind) {
    struct cv_node node = {.kind = kind};
    return cv_mk_node(arena, node);
}

static uint32_t cv_mk_u32(struct cv_arena *arena, enum cv_node_kind kind, uint32_t a) {
    struct cv_node node = {.kind = kind, .a = a};
    return cv_mk_node(arena, node);
}

static uint32_t cv_mk_str(struct cv_arena *arena, struct slice str) {
    struct cv_node node = {.kind = CV_STR, .str = str};
    return cv_mk_node(arena, node);
}

static uint32_t cv_mk_bool(struct cv_arena *arena, bool value) {
    struct cv_node node = {.kind = CV_BOOL, .boolean = value};
    return cv_mk_node(arena, node);
}

static uint32_t cv_mk_number(struct cv_arena *arena, uint64_t bits) {
    struct cv_node node = {.kind = CV_NUMBER, .number = bits};
    return cv_mk_node(arena, node);
}

static uint32_t cv_mk_children(struct cv_arena *arena, enum cv_node_kind kind, uint32_t tag,
                               const uint32_t *children, uint32_t count) {
    uint32_t *copy = nullptr;
    if (count) {
        copy = allocate(count * sizeof *copy);
        memcpy(copy, children, count * sizeof *copy);
    }
    struct cv_node node = {.kind = kind, .a = tag, .children = copy, .count = count};
    return cv_mk_node(arena, node);
}

static uint32_t cv_mk1(struct cv_arena *arena, enum cv_node_kind kind, uint32_t tag, uint32_t a) {
    return cv_mk_children(arena, kind, tag, &a, 1);
}

static uint32_t cv_mk2(struct cv_arena *arena, enum cv_node_kind kind, uint32_t tag, uint32_t a,
                       uint32_t b) {
    uint32_t xs[2] = {a, b};
    return cv_mk_children(arena, kind, tag, xs, 2);
}

static uint32_t cv_mk3(struct cv_arena *arena, enum cv_node_kind kind, uint32_t tag, uint32_t a,
                       uint32_t b, uint32_t c) {
    uint32_t xs[3] = {a, b, c};
    return cv_mk_children(arena, kind, tag, xs, 3);
}

static bool cv_node_is_bool(const struct cv_arena *arena, uint32_t id, bool *value) {
    const struct cv_node *node = &arena->nodes[id];
    if (node->kind != CV_BOOL)
        return false;
    *value = node->boolean;
    return true;
}

static uint32_t cv_mk_ternary(struct cv_arena *arena, uint32_t c, uint32_t t, uint32_t e) {
    if (t == e)
        return t;
    bool b;
    if (cv_node_is_bool(arena, c, &b))
        return b ? t : e;
    return cv_mk3(arena, CV_TERNARY, 0, c, t, e);
}

static uint32_t cv_mk_and(struct cv_arena *arena, uint32_t a, uint32_t b) {
    uint32_t f = cv_mk_bool(arena, false);
    bool ba, bb;
    if (cv_node_is_bool(arena, a, &ba)) {
        if (ba)
            return b;
        return f;
    }
    if (cv_node_is_bool(arena, b, &bb)) {
        if (bb)
            return a;
        return f;
    }
    return cv_mk_ternary(arena, a, b, f);
}

static uint32_t cv_mk_not(struct cv_arena *arena, uint32_t a) {
    bool value;
    if (cv_node_is_bool(arena, a, &value))
        return cv_mk_bool(arena, !value);
    return cv_mk1(arena, CV_UNARY, 1, a);
}

// ---- Maps ---------------------------------------------------------------------------

struct cv_named {
    struct slice name;
    uint32_t value;
};

struct cv_named_map {
    struct cv_named *at;
    uint32_t count, room;
};

static uint32_t *cv_named_get(struct cv_named_map *map, struct slice name) {
    for (uint32_t i = 0; i < map->count; i++)
        if (slice_equal(map->at[i].name, name))
            return &map->at[i].value;
    return nullptr;
}

static void cv_named_put(struct cv_named_map *map, struct slice name, uint32_t value) {
    uint32_t *found = cv_named_get(map, name);
    if (found) {
        *found = value;
        return;
    }
    PUSH(map, ((struct cv_named){name, value}));
}

static struct cv_named_map cv_named_copy(const struct cv_named_map *map) {
    struct cv_named_map out = {};
    for (uint32_t i = 0; i < map->count; i++)
        PUSH(&out, map->at[i]);
    return out;
}

struct cv_slot {
    uint32_t slot;
    uint32_t node;
};

struct cv_slot_map {
    struct cv_slot *at;
    uint32_t count, room;
};

static uint32_t *cv_slot_get(const struct cv_slot_map *map, uint32_t slot) {
    for (uint32_t i = 0; i < map->count; i++)
        if (map->at[i].slot == slot)
            return &map->at[i].node;
    return nullptr;
}

static void cv_slot_put(struct cv_slot_map *map, uint32_t slot, uint32_t node) {
    uint32_t at = 0;
    while (at < map->count && map->at[at].slot < slot)
        at++;
    if (at < map->count && map->at[at].slot == slot) {
        map->at[at].node = node;
        return;
    }
    if (map->count == map->room) {
        uint32_t room = map->room ? map->room * 2 : 8;
        struct cv_slot *grown = allocate(room * sizeof *grown);
        for (uint32_t i = 0; i < at; i++)
            grown[i] = map->at[i];
        grown[at] = (struct cv_slot){slot, node};
        for (uint32_t i = at; i < map->count; i++)
            grown[i + 1] = map->at[i];
        map->at = grown;
        map->room = room;
    } else {
        for (uint32_t i = map->count; i > at; i--)
            map->at[i] = map->at[i - 1];
        map->at[at] = (struct cv_slot){slot, node};
    }
    map->count++;
}

static struct cv_slot_map cv_slot_copy(const struct cv_slot_map *map) {
    struct cv_slot_map out = {};
    for (uint32_t i = 0; i < map->count; i++)
        PUSH(&out, map->at[i]);
    return out;
}

static bool cv_slot_maps_equal(const struct cv_slot_map *a, const struct cv_slot_map *b) {
    if (a->count != b->count)
        return false;
    for (uint32_t i = 0; i < a->count; i++)
        if (a->at[i].slot != b->at[i].slot || a->at[i].node != b->at[i].node)
            return false;
    return true;
}

struct cv_u32_list {
    uint32_t *at;
    uint32_t count, room;
};

static void cv_u32_push(struct cv_u32_list *list, uint32_t value) {
    if (list->count == list->room) {
        uint32_t room = list->room ? list->room * 2 : 8;
        uint32_t *grown = allocate(room * sizeof *grown);
        if (list->count)
            memcpy(grown, list->at, list->count * sizeof *grown);
        list->at = grown;
        list->room = room;
    }
    list->at[list->count++] = value;
}

struct cv_effect {
    uint32_t pc;
    enum { CV_EFFECT_SEND, CV_EFFECT_COMMAND, CV_EFFECT_REFRESH } kind;
    uint32_t mutation;
    struct slice name;
    struct cv_u32_list args;
};

struct cv_effect_list {
    struct cv_effect *at;
    uint32_t count, room;
};

static void cv_effect_push(struct cv_effect_list *list, struct cv_effect effect) {
    if (list->count == list->room) {
        uint32_t room = list->room ? list->room * 2 : 8;
        struct cv_effect *grown = allocate(room * sizeof *grown);
        if (list->count)
            memcpy(grown, list->at, list->count * sizeof *grown);
        list->at = grown;
        list->room = room;
    }
    list->at[list->count++] = effect;
}

static struct cv_effect_list cv_effect_copy(const struct cv_effect_list *list) {
    struct cv_effect_list out = {};
    for (uint32_t i = 0; i < list->count; i++)
        cv_effect_push(&out, list->at[i]);
    return out;
}

struct cv_body {
    uint32_t return_val;
    struct cv_slot_map writes;
    struct cv_effect_list effects;
    bool allowlist_ok;
    size_t instructions;
    size_t dag_nodes;
};

// ---- Plan index and AST evaluation --------------------------------------------------

struct cv_plan_idx {
    const struct ast_file *file;
    const struct plan *plan;
    struct slice platform;
};

struct cv_ctx {
    const struct cv_plan_idx *px;
    struct cv_named_map params;
    struct cv_u32_list param_types;
    struct cv_named_map locals;
    struct cv_slot_map slot_vals;
};

static bool cv_has_fn(const struct cv_plan_idx *px, struct slice name) {
    EACH (fn, px->file->fns)
        if (slice_equal(fn->name, name))
            return true;
    return false;
}

static bool cv_lookup_derives(const struct plan *plan, struct slice name, uint32_t *out) {
    for (uint32_t i = 0; i < plan->derives.count; i++)
        if (slice_equal(plan_str(plan, plan->derives.at[i].name), name)) {
            *out = i;
            return true;
        }
    return false;
}

static bool cv_lookup_slots(const struct plan *plan, struct slice name, uint32_t *out) {
    for (uint32_t i = 0; i < plan->slots.count; i++)
        if (slice_equal(plan_str(plan, plan->slots.at[i].name), name)) {
            *out = i;
            return true;
        }
    return false;
}

static bool cv_lookup_resources(const struct plan *plan, struct slice name, uint32_t *out) {
    for (uint32_t i = 0; i < plan->resources.count; i++)
        if (slice_equal(plan_str(plan, plan->resources.at[i].name), name)) {
            *out = i;
            return true;
        }
    return false;
}

static bool cv_lookup_mutations(const struct plan *plan, struct slice name, uint32_t *out) {
    for (uint32_t i = 0; i < plan->mutations.count; i++)
        if (slice_equal(plan_str(plan, plan->mutations.at[i].name), name)) {
            *out = i;
            return true;
        }
    return false;
}

static bool cv_is_str(const struct cv_arena *arena, const struct cv_ctx *ctx, uint32_t id) {
    const struct plan *plan = ctx->px->plan;
    const struct cv_node *node = &arena->nodes[id];
    switch (node->kind) {
    case CV_STR:
    case CV_CONCAT:
        return true;
    case CV_PARAM:
        if (node->a < ctx->param_types.count)
            return plan->types.at[ctx->param_types.at[node->a]].kind == TYPE_KIND_STRING;
        return false;
    case CV_SLOT:
        return node->a < plan->slots.count
               && plan->types.at[plan->slots.at[node->a].ty].kind == TYPE_KIND_STRING;
    case CV_DERIVE:
        return node->a < plan->derives.count
               && plan->types.at[plan->derives.at[node->a].ty].kind == TYPE_KIND_STRING;
    case CV_TERNARY:
        return cv_is_str(arena, ctx, node->children[1]);
    case CV_STDLIB: {
        struct slice returns = stdlib_returns((enum stdlib)node->a);
        if (slice_is(returns, "any"))
            return node->count && cv_is_str(arena, ctx, node->children[0]);
        return slice_is(returns, "string");
    }
    default:
        return false;
    }
}

static uint32_t cv_text(const struct cv_arena *arena, const struct cv_ctx *ctx, uint32_t id) {
    struct cv_arena *mut = (struct cv_arena *)arena;
    if (cv_is_str(arena, ctx, id))
        return id;
    return cv_mk1(mut, CV_STDLIB, STDLIB_TO_STRING, id);
}

static bool cv_eval_expr(struct cv_arena *arena, struct cv_ctx *ctx, const struct expr *expr,
                         uint32_t *out, struct slice *error);

static bool cv_eval_list(struct cv_arena *arena, struct cv_ctx *ctx, struct expr_list xs,
                         struct cv_u32_list *out, struct slice *error) {
    for (uint32_t i = 0; i < xs.count; i++) {
        uint32_t id;
        if (!cv_eval_expr(arena, ctx, &xs.at[i], &id, error))
            return false;
        cv_u32_push(out, id);
    }
    return true;
}

static bool cv_eval_text(struct cv_arena *arena, struct cv_ctx *ctx, struct expr_list args,
                         uint32_t *out, struct slice *error) {
    const struct plan *plan = ctx->px->plan;
    if (!args.count || args.at[0].kind != EXPR_STR || !plan->locale.some) {
        *error = TEXT("a text with one language outside Stage 2");
        return false;
    }
    struct slice key = args.at[0].str.text;
    struct builder arm_builder = {};
    put(&arm_builder, key);
    put_byte(&arm_builder, 0x1f);
    struct slice arm = built(&arm_builder);
    EACH (row, plan->texts)
        if (slice_starts(plan_str(plan, row->key), arm)) {
            *error = TEXT("a text that a value chooses outside Stage 2");
            return false;
        }
    struct cv_u32_list filled = {};
    for (uint32_t i = 1; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        uint32_t value;
        if (!cv_eval_expr(arena, ctx, arg->named_arg.value, &value, error))
            return false;
        cv_u32_push(&filled, cv_mk_str(arena, arg->named_arg.name));
        cv_u32_push(&filled, cv_text(arena, ctx, value));
    }
    uint32_t locale = cv_mk_u32(arena, CV_SLOT, plan->locale.value);
    uint32_t key_node = cv_mk_str(arena, key);
    uint32_t list_node = cv_mk_children(arena, CV_LIST, 0, filled.at, filled.count);
    uint32_t parts[3] = {locale, key_node, list_node};
    *out = cv_mk_children(arena, CV_STDLIB, STDLIB_T, parts, 3);
    return true;
}

static bool cv_bin_code(enum bin_op op, uint32_t *out) {
    switch (op) {
    case BIN_OP_ADD: *out = 0; return true;
    case BIN_OP_SUB: *out = 1; return true;
    case BIN_OP_MUL: *out = 2; return true;
    case BIN_OP_DIV: *out = 3; return true;
    case BIN_OP_REM: *out = 4; return true;
    case BIN_OP_EQ: *out = 5; return true;
    case BIN_OP_NE: *out = 6; return true;
    case BIN_OP_LT: *out = 7; return true;
    case BIN_OP_LE: *out = 8; return true;
    case BIN_OP_GT: *out = 9; return true;
    case BIN_OP_GE: *out = 10; return true;
    default: return false;
    }
}

static bool cv_eval_expr(struct cv_arena *arena, struct cv_ctx *ctx, const struct expr *expr,
                         uint32_t *out, struct slice *error) {
    const struct plan *plan = ctx->px->plan;
    switch (expr->kind) {
    case EXPR_NUMBER: {
        uint64_t bits;
        memcpy(&bits, &expr->number.value, sizeof bits);
        *out = cv_mk_number(arena, bits);
        return true;
    }
    case EXPR_BOOL:
        *out = cv_mk_bool(arena, expr->bool_.value);
        return true;
    case EXPR_STR:
        *out = cv_mk_str(arena, expr->str.text);
        return true;
    case EXPR_NONE:
        *out = cv_mk_leaf(arena, CV_NONE);
        return true;
    case EXPR_SOME: {
        uint32_t v;
        if (!cv_eval_expr(arena, ctx, expr->some.value, &v, error))
            return false;
        *out = cv_mk1(arena, CV_SOME, 0, v);
        return true;
    }
    case EXPR_TYPED:
        return cv_eval_expr(arena, ctx, expr->typed.value, out, error);
    case EXPR_PARSE_ID:
        return cv_eval_expr(arena, ctx, expr->parse_id.expr, out, error);
    case EXPR_IDENT: {
        uint32_t *local = cv_named_get(&ctx->locals, expr->ident.name);
        if (local) {
            *out = *local;
            return true;
        }
        uint32_t *param = cv_named_get(&ctx->params, expr->ident.name);
        if (param) {
            *out = cv_mk_u32(arena, CV_PARAM, *param);
            return true;
        }
        uint32_t index;
        if (cv_lookup_slots(plan, expr->ident.name, &index)) {
            uint32_t *slot = cv_slot_get(&ctx->slot_vals, index);
            *out = slot ? *slot : cv_mk_u32(arena, CV_SLOT, index);
            return true;
        }
        if (cv_lookup_derives(plan, expr->ident.name, &index)) {
            *out = cv_mk_u32(arena, CV_DERIVE, index);
            return true;
        }
        if (cv_lookup_resources(plan, expr->ident.name, &index)) {
            *out = cv_mk_u32(arena, CV_RESOURCE, index);
            return true;
        }
        *error = format("unresolved `{}` in Stage 2", expr->ident.name);
        return false;
    }
    case EXPR_UNARY: {
        uint32_t v;
        if (!cv_eval_expr(arena, ctx, expr->unary.operand, &v, error))
            return false;
        uint32_t tag = expr->unary.op == UN_OP_NOT;
        *out = cv_mk1(arena, CV_UNARY, tag, v);
        return true;
    }
    case EXPR_BINARY: {
        uint32_t a, b;
        if (!cv_eval_expr(arena, ctx, expr->binary.left, &a, error))
            return false;
        if (!cv_eval_expr(arena, ctx, expr->binary.right, &b, error))
            return false;
        if (expr->binary.op == BIN_OP_AND) {
            *out = cv_mk_ternary(arena, a, b, a);
            return true;
        }
        if (expr->binary.op == BIN_OP_OR) {
            uint32_t negated = cv_mk1(arena, CV_UNARY, 1, a);
            *out = cv_mk_ternary(arena, negated, b, a);
            return true;
        }
        if (expr->binary.op == BIN_OP_ADD && (cv_is_str(arena, ctx, a) || cv_is_str(arena, ctx, b))) {
            *out = cv_mk2(arena, CV_CONCAT, 0, a, b);
            return true;
        }
        uint32_t code;
        if (!cv_bin_code(expr->binary.op, &code)) {
            *error = TEXT("unsupported op");
            return false;
        }
        *out = cv_mk2(arena, CV_BINARY, code, a, b);
        return true;
    }
    case EXPR_TERNARY: {
        uint32_t c, t, e;
        if (!cv_eval_expr(arena, ctx, expr->ternary.condition, &c, error)
            || !cv_eval_expr(arena, ctx, expr->ternary.yes, &t, error)
            || !cv_eval_expr(arena, ctx, expr->ternary.no, &e, error))
            return false;
        *out = cv_mk_ternary(arena, c, t, e);
        return true;
    }
    case EXPR_TEMPLATE: {
        bool all_literal = true;
        for (uint32_t i = 0; i < expr->template.parts.count; i++) {
            const struct template_part *part = &expr->template.parts.at[i];
            if (part->kind == TEMPLATE_PART_TEXT || part->expr.kind == EXPR_STR)
                continue;
            if (part->expr.kind == EXPR_NUMBER && isfinite(part->expr.number.value))
                continue;
            all_literal = false;
            break;
        }
        if (all_literal) {
            struct builder text = {};
            for (uint32_t i = 0; i < expr->template.parts.count; i++) {
                const struct template_part *part = &expr->template.parts.at[i];
                if (part->kind == TEMPLATE_PART_TEXT)
                    put(&text, part->text);
                else if (part->expr.kind == EXPR_STR)
                    put(&text, part->expr.str.text);
                else
                    js_push_js(part->expr.number.value, &text);
            }
            *out = cv_mk_str(arena, built(&text));
            return true;
        }
        bool any = false;
        uint32_t acc = 0;
        for (uint32_t i = 0; i < expr->template.parts.count; i++) {
            const struct template_part *part = &expr->template.parts.at[i];
            uint32_t piece;
            if (part->kind == TEMPLATE_PART_TEXT) {
                piece = cv_mk_str(arena, part->text);
            } else {
                uint32_t v;
                if (!cv_eval_expr(arena, ctx, &part->expr, &v, error))
                    return false;
                piece = cv_text(arena, ctx, v);
            }
            if (!any) {
                acc = piece;
                any = true;
            } else {
                acc = cv_mk2(arena, CV_CONCAT, 0, acc, piece);
            }
        }
        *out = any ? acc : cv_mk_str(arena, TEXT(""));
        return true;
    }
    case EXPR_CALL: {
        if (slice_is(expr->call.name, "t") && !cv_has_fn(ctx->px, expr->call.name))
            return cv_eval_text(arena, ctx, expr->call.args, out, error);
        struct stdlib_option function = stdlib_from_name(expr->call.name);
        if (!function.some || cv_has_fn(ctx->px, expr->call.name)) {
            *error = format("call `{}` outside Stage 2", expr->call.name);
            return false;
        }
        struct cv_u32_list args = {};
        if (!cv_eval_list(arena, ctx, expr->call.args, &args, error))
            return false;
        struct stdlib_default_list defaults = stdlib_omitted(function.value, expr->call.args.count);
        EACH (def, defaults) {
            uint64_t bits = 0;
            if (def->kind == STDLIB_DEFAULT_NUMBER)
                memcpy(&bits, &def->number, sizeof bits);
            cv_u32_push(&args, def->kind == STDLIB_DEFAULT_NUMBER
                                   ? cv_mk_number(arena, bits)
                                   : cv_mk_str(arena, def->str));
        }
        if (stdlib_paged(function.value)) {
            *error = format("call `{}` outside Stage 2", expr->call.name);
            return false;
        }
        if (stdlib_platform(function.value))
            cv_u32_push(&args, cv_mk_str(arena, ctx->px->platform));
        if (stdlib_localized(function.value))
            cv_u32_push(&args, plan->format.some ? cv_mk_u32(arena, CV_SLOT, plan->format.value)
                                                 : cv_mk_str(arena, TEXT("")));
        *out = cv_mk_children(arena, CV_STDLIB, (uint32_t)function.value, args.at, args.count);
        return true;
    }
    case EXPR_LIST: {
        struct cv_u32_list items = {};
        if (!cv_eval_list(arena, ctx, expr->list.items, &items, error))
            return false;
        *out = cv_mk_children(arena, CV_LIST, 0, items.at, items.count);
        return true;
    }
    default:
        *out = cv_mk_leaf(arena, CV_UNIT);
        *error = TEXT("expr outside Stage 2");
        return false;
    }
}

static struct cv_slot_map cv_merge_writes(struct cv_arena *arena, uint32_t cond,
                                          const struct cv_slot_map *base,
                                          const struct cv_slot_map *tw,
                                          const struct cv_slot_map *ew) {
    struct cv_slot_map merged = cv_slot_copy(base);
    for (int pass = 0; pass < 2; pass++) {
        const struct cv_slot_map *map = pass == 0 ? tw : ew;
        for (uint32_t i = 0; i < map->count; i++) {
            uint32_t sid = map->at[i].slot;
            uint32_t tv = 0, ev = 0;
            bool have_t = false, have_e = false;
            for (uint32_t j = 0; j < tw->count; j++)
                if (tw->at[j].slot == sid) {
                    tv = tw->at[j].node;
                    have_t = true;
                    break;
                }
            if (!have_t) {
                uint32_t *base_v = cv_slot_get(base, sid);
                tv = base_v ? *base_v : cv_mk_u32(arena, CV_SLOT, sid);
            }
            for (uint32_t j = 0; j < ew->count; j++)
                if (ew->at[j].slot == sid) {
                    ev = ew->at[j].node;
                    have_e = true;
                    break;
                }
            if (!have_e) {
                uint32_t *base_v = cv_slot_get(base, sid);
                ev = base_v ? *base_v : cv_mk_u32(arena, CV_SLOT, sid);
            }
            cv_slot_put(&merged, sid, cv_mk_ternary(arena, cond, tv, ev));
        }
    }
    return merged;
}

static bool cv_eval_stmts(struct cv_arena *arena, struct cv_ctx *ctx, struct stmt_list stmts,
                          uint32_t pc, struct cv_effect_list *effects, struct slice *error) {
    const struct plan *plan = ctx->px->plan;
    struct cv_named_map saved = cv_named_copy(&ctx->locals);
    for (uint32_t i = 0; i < stmts.count; i++) {
        const struct stmt *stmt = &stmts.at[i];
        switch (stmt->kind) {
        case STMT_LET: {
            uint32_t v;
            if (!cv_eval_expr(arena, ctx, &stmt->let.expr, &v, error))
                return false;
            cv_named_put(&ctx->locals, stmt->let.name, v);
            break;
        }
        case STMT_ASSIGN: {
            uint32_t sid;
            if (!cv_lookup_slots(plan, stmt->assign.target, &sid)) {
                *error = format("unknown slot `{}`", stmt->assign.target);
                return false;
            }
            uint32_t v;
            if (!cv_eval_expr(arena, ctx, &stmt->assign.expr, &v, error))
                return false;
            cv_slot_put(&ctx->slot_vals, sid, v);
            break;
        }
        case STMT_IF: {
            uint32_t c;
            if (!cv_eval_expr(arena, ctx, &stmt->if_.cond, &c, error))
                return false;
            struct cv_slot_map before = cv_slot_copy(&ctx->slot_vals);
            uint32_t tc = cv_mk_and(arena, pc, c);
            uint32_t nc = cv_mk_not(arena, c);
            if (!cv_eval_stmts(arena, ctx, stmt->if_.then, tc, effects, error))
                return false;
            struct cv_slot_map then_w = cv_slot_copy(&ctx->slot_vals);
            ctx->slot_vals = cv_slot_copy(&before);
            uint32_t ec = cv_mk_and(arena, pc, nc);
            if (!cv_eval_stmts(arena, ctx, stmt->if_.otherwise, ec, effects, error))
                return false;
            struct cv_slot_map else_w = cv_slot_copy(&ctx->slot_vals);
            ctx->slot_vals = cv_merge_writes(arena, c, &before, &then_w, &else_w);
            break;
        }
        case STMT_COMMAND: {
            if (slice_in(stmt->command.name, "showPane", "hidePane")) {
                if (stmt->command.args.count != 1 || stmt->command.args.at[0].kind != EXPR_STR) {
                    *error = format("{} needs the literal name of a declared split", stmt->command.name);
                    return false;
                }
                struct slice split = stmt->command.args.at[0].str.text;
                bool handled = false;
                for (uint32_t i = 0; i < plan->route_splits.count; i++) {
                    const struct route_splits_row *row = &plan->route_splits.at[i];
                    if (!slice_equal(plan_str(plan, plan->routes.at[row->route].name), split))
                        continue;
                    struct size_u32_pair_list panes = plan_pane_slots(plan);
                    for (uint32_t j = 0; j < panes.count; j++) {
                        if (panes.at[j].first == i) {
                            cv_slot_put(&ctx->slot_vals, panes.at[j].second,
                                        cv_mk_bool(arena, slice_is(stmt->command.name, "hidePane")));
                            handled = true;
                            break;
                        }
                    }
                    break;
                }
                if (!handled) {
                    *error = format("{} needs the literal name of a declared split", stmt->command.name);
                    return false;
                }
                break;
            }
            struct expr none = {.kind = EXPR_NONE};
            struct expr_ref_list arg_refs = expr_command_args(stmt->command.name, stmt->command.args);
            struct cv_u32_list vs = {};
            for (uint32_t j = 0; j < arg_refs.count; j++) {
                const struct expr *arg = arg_refs.at[j] ? arg_refs.at[j] : &none;
                uint32_t v;
                if (!cv_eval_expr(arena, ctx, arg, &v, error))
                    return false;
                cv_u32_push(&vs, v);
            }
            struct slice_expr_list_syntax_span_triple_option then =
                expr_command_then(stmt->command.args);
            if (slice_is(stmt->command.name, "motion") && then.some) {
                struct cv_u32_list held = {};
                if (!cv_eval_list(arena, ctx, then.value.second, &held, error))
                    return false;
                for (uint32_t j = 0; j < held.count; j++)
                    cv_u32_push(&vs, held.at[j]);
                struct slice command = format("{}{}", MOTION_THEN, then.value.first);
                struct cv_effect effect = {.pc = pc, .kind = CV_EFFECT_COMMAND, .name = command,
                                           .args = vs};
                cv_effect_push(effects, effect);
                break;
            }
            struct u32_option mutation = stmts_local_effect(plan, stmt->command.name);
            struct cv_effect effect = {.pc = pc,
                                       .kind = mutation.some ? CV_EFFECT_SEND : CV_EFFECT_COMMAND,
                                       .mutation = mutation.some ? mutation.value : 0,
                                       .name = stmt->command.name,
                                       .args = vs};
            cv_effect_push(effects, effect);
            if (then.some) {
                struct cv_u32_list held = {};
                if (!cv_eval_list(arena, ctx, then.value.second, &held, error))
                    return false;
                struct slice prefix = slice_is(stmt->command.name, "setSelectionRange")
                                          ? SELECTION_THEN
                                          : REVEAL_THEN;
                struct slice command = format("{}{}", prefix, then.value.first);
                cv_effect_push(effects, (struct cv_effect){.pc = pc, .kind = CV_EFFECT_COMMAND,
                                                           .name = command, .args = held});
            }
            break;
        }
        case STMT_SEND: {
            if (stmt->send.key.some) {
                *error = TEXT("keyed send outside Stage 2");
                return false;
            }
            if (slice_in(stmt->send.source, "startActivity", "updateActivity", "endActivity")) {
                *error = TEXT("activity send descriptor outside Stage 2");
                return false;
            }
            if (slice_equal(stmt->send.source, SHARE_SEND)) {
                *error = TEXT("share send outside Stage 2");
                return false;
            }
            uint32_t mid;
            if (!cv_lookup_mutations(plan, stmt->send.target, &mid)) {
                *error = format("unknown mutation `{}`", stmt->send.target);
                return false;
            }
            struct cv_u32_list vs = {};
            if (!cv_eval_list(arena, ctx, stmt->send.args, &vs, error))
                return false;
            cv_effect_push(effects, (struct cv_effect){.pc = pc, .kind = CV_EFFECT_SEND,
                                                       .mutation = mid,
                                                       .name = stmt->send.source, .args = vs});
            break;
        }
        case STMT_MORE:
        case STMT_RETRY:
            *error = TEXT("resource pagination outside Stage 2");
            return false;
        case STMT_REFRESH: {
            uint32_t rid;
            if (!cv_lookup_resources(plan, stmt->refresh.target, &rid)) {
                *error = format("unknown resource `{}`", stmt->refresh.target);
                return false;
            }
            cv_effect_push(effects, (struct cv_effect){.pc = pc, .kind = CV_EFFECT_REFRESH,
                                                       .mutation = rid});
            break;
        }
        case STMT_CALL:
            if (!cv_eval_stmts(arena, ctx, stmt->call.body, pc, effects, error))
                return false;
            break;
        case STMT_MATCH:
        case STMT_MATCH_ARMS:
            *error = TEXT("statement `match` outside Stage 2");
            return false;
        }
    }
    ctx->locals = saved;
    return true;
}

// ---- VM decoding and execution ------------------------------------------------------

enum cv_vm_kind : uint8_t {
    CV_VM_PUSH_NODE, CV_VM_SOME, CV_VM_LOAD_SLOT, CV_VM_FIELD, CV_VM_RECORD,
    CV_VM_LIST, CV_VM_BIN, CV_VM_CONCAT, CV_VM_UN, CV_VM_JUMP, CV_VM_JIF, CV_VM_CALL,
    CV_VM_STORE_SLOT, CV_VM_COMMAND, CV_VM_POP, CV_VM_BIND_LOCAL, CV_VM_LOAD_LOCAL,
    CV_VM_DROP_LOCAL, CV_VM_RETURN, CV_VM_SEND, CV_VM_REFRESH,
};

struct cv_vm_instr {
    size_t pc;
    enum cv_vm_kind kind;
    struct cv_node node;
    uint64_t a, b;
    struct slice slice;
    size_t arity;
};

struct cv_vm_instr_list {
    struct cv_vm_instr *at;
    uint32_t count, room;
};

static bool cv_decode(struct slice *error, const struct plan *plan, struct plan_code code,
                      struct cv_vm_instr_list *out) {
    struct u8_list bytes = plan_code_at(plan, code);
    struct bytecode_instruction_bytecode_decode_error_result_list ins =
        bytecode_instructions_of(bytes);
    for (uint32_t i = 0; i < ins.count; i++) {
        if (!ins.at[i].ok) {
            *error = format("BytecodeDecodeError {{ pc: {} }}", (uint64_t)ins.at[i].error.pc);
            return false;
        }
        const struct bytecode_instruction *raw = &ins.at[i].value;
        struct cv_vm_instr item = {.pc = raw->pc};
        switch (raw->op) {
        case OPCODE_NUMBER: {
            uint64_t bits;
            memcpy(&bits, &raw->number, sizeof bits);
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_NUMBER, .number = bits};
            break;
        }
        case OPCODE_BOOL:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_BOOL, .boolean = raw->args.at[0] != 0};
            break;
        case OPCODE_STR:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_STR,
                                         .str = plan_str(plan, (struct str_id){(uint32_t)raw->args.at[0]})};
            break;
        case OPCODE_NONE:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_NONE};
            break;
        case OPCODE_UNIT:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_UNIT};
            break;
        case OPCODE_LOAD_DERIVE:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_DERIVE, .a = (uint32_t)raw->args.at[0]};
            break;
        case OPCODE_LOAD_RESOURCE:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_RESOURCE, .a = (uint32_t)raw->args.at[0]};
            break;
        case OPCODE_LOAD_PARAM:
            item.kind = CV_VM_PUSH_NODE;
            item.node = (struct cv_node){.kind = CV_PARAM, .a = (uint32_t)raw->args.at[0]};
            break;
        case OPCODE_SOME: item.kind = CV_VM_SOME; break;
        case OPCODE_LOAD_SLOT:
            item.kind = CV_VM_LOAD_SLOT;
            item.a = raw->args.at[0];
            break;
        case OPCODE_FIELD:
            item.kind = CV_VM_FIELD;
            item.a = raw->args.at[0];
            break;
        case OPCODE_RECORD:
            item.kind = CV_VM_RECORD;
            item.a = raw->args.at[0];
            break;
        case OPCODE_LIST:
            item.kind = CV_VM_LIST;
            item.a = raw->args.at[0];
            break;
        case OPCODE_ADD: item.kind = CV_VM_BIN; item.a = 0; break;
        case OPCODE_SUB: item.kind = CV_VM_BIN; item.a = 1; break;
        case OPCODE_MUL: item.kind = CV_VM_BIN; item.a = 2; break;
        case OPCODE_DIV: item.kind = CV_VM_BIN; item.a = 3; break;
        case OPCODE_REM: item.kind = CV_VM_BIN; item.a = 4; break;
        case OPCODE_EQ: item.kind = CV_VM_BIN; item.a = 5; break;
        case OPCODE_NE: item.kind = CV_VM_BIN; item.a = 6; break;
        case OPCODE_LT: item.kind = CV_VM_BIN; item.a = 7; break;
        case OPCODE_LE: item.kind = CV_VM_BIN; item.a = 8; break;
        case OPCODE_GT: item.kind = CV_VM_BIN; item.a = 9; break;
        case OPCODE_GE: item.kind = CV_VM_BIN; item.a = 10; break;
        case OPCODE_CONCAT: item.kind = CV_VM_CONCAT; break;
        case OPCODE_NEG: item.kind = CV_VM_UN; item.a = 0; break;
        case OPCODE_NOT: item.kind = CV_VM_UN; item.a = 1; break;
        case OPCODE_JUMP:
            item.kind = CV_VM_JUMP;
            item.a = raw->args.at[0];
            break;
        case OPCODE_JUMP_IF_FALSE:
            item.kind = CV_VM_JIF;
            item.a = raw->args.at[0];
            break;
        case OPCODE_CALL: {
            uint8_t id = (uint8_t)raw->args.at[0];
            struct stdlib_option function = stdlib_from_wire(id);
            if (!function.some) {
                *error = TEXT("bad stdlib");
                return false;
            }
            item.kind = CV_VM_CALL;
            item.a = id;
            item.arity = stdlib_arity(function.value);
            break;
        }
        case OPCODE_STORE_SLOT:
            item.kind = CV_VM_STORE_SLOT;
            item.a = raw->args.at[0];
            break;
        case OPCODE_COMMAND:
            item.kind = CV_VM_COMMAND;
            item.slice = plan_str(plan, (struct str_id){(uint32_t)raw->args.at[0]});
            item.a = raw->args.at[1];
            break;
        case OPCODE_POP: item.kind = CV_VM_POP; break;
        case OPCODE_BIND_LOCAL: item.kind = CV_VM_BIND_LOCAL; break;
        case OPCODE_LOAD_LOCAL:
            item.kind = CV_VM_LOAD_LOCAL;
            item.a = raw->args.at[0];
            break;
        case OPCODE_DROP_LOCAL: item.kind = CV_VM_DROP_LOCAL; break;
        case OPCODE_RETURN: item.kind = CV_VM_RETURN; break;
        case OPCODE_SEND:
            item.kind = CV_VM_SEND;
            item.a = raw->args.at[0];
            item.slice = plan_str(plan, (struct str_id){(uint32_t)raw->args.at[1]});
            item.b = raw->args.at[2];
            break;
        case OPCODE_REFRESH:
            item.kind = CV_VM_REFRESH;
            item.a = raw->args.at[0];
            break;
        default: {
            struct builder b = {};
            opcode_debug(&b, raw->op);
            *error = format("opcode `{}` outside Stage 2", built(&b));
            return false;
        }
        }
        PUSH(out, item);
    }
    return true;
}

struct cv_vm_state {
    struct cv_u32_list stack;
    struct cv_u32_list locals;
    struct cv_slot_map writes;
    struct cv_effect_list effects;
    bool allowlist_ok;
};

#include "contract-validate-vm.inc"
