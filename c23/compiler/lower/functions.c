// contract/lower/src/functions.rs
#include "lower.h"

static struct size_option functions_arithmetic_bytes(const struct fn_decl *f,
                                                     const struct types_shapes *shapes);
static struct slice_slice_pair fn_budget_spenders(const struct fn_budget *self);

// The calls of one candidate `fn` before the budget is set: its inline size, the bytes that
// sharing it saves per call, and its calls in the components that are emitted.
struct fn_candidate {
    size_t bytes;
    size_t saving;
    size_t count;
};
MAP(fn_candidate_map, struct slice, struct fn_candidate, slice_order);
LIST(spent_entry_list, struct slice_u32_u32_pair_map_entry);

static bool is_param(const struct fn_decl *f, struct slice name) {
    EACH (p, f->params)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

// Size of the inline arithmetic, excluding arguments and their bindings.
// functions.rs:10-29
static struct size_option functions_arithmetic_bytes(const struct fn_decl *f,
                                                     const struct types_shapes *shapes) {
    struct types_ty_list_types_ty_pair *signature =
        slice_types_ty_list_types_ty_pair_map_get(shapes->fns, f->name);
    if (!signature)
        return (struct size_option){};
    struct types_ty_list params = signature->first;
    if (!params.count || params.count > UINT16_MAX || signature->second.kind != TYPES_TY_NUMBER)
        return (struct size_option){};
    EACH (p, params)
        if (p->kind != TYPES_TY_NUMBER)
            return (struct size_option){};
    size_t bytes = 0;
    struct expr_ref_list nodes = expr_walk(&f->body);
    EACH (node, nodes) {
        const struct expr *e = *node;
        if (e->kind == EXPR_NUMBER) {
            bytes += 9;
        } else if (e->kind == EXPR_IDENT && is_param(f, e->ident.name)) {
            bytes += 3;
        } else if (e->kind == EXPR_UNARY && e->unary.op == UN_OP_NEG) {
            bytes += 1;
        } else if (e->kind == EXPR_BINARY
                   && (e->binary.op == BIN_OP_ADD || e->binary.op == BIN_OP_SUB || e->binary.op == BIN_OP_MUL
                       || e->binary.op == BIN_OP_DIV || e->binary.op == BIN_OP_REM)) {
            bytes += 1;
        } else {
            return (struct size_option){};
        }
    }
    return (struct size_option){true, bytes};
}

// The component of `prep.called` named `name`. As the map that Rust builds from `called`, a later
// component of the same name replaces an earlier one.
static const struct ast_component *called_component(const struct components_admit_prepared *prep,
                                                    struct slice name) {
    const struct ast_component *found = nullptr;
    EACH (c, prep->called)
        if (slice_equal(c->name, name))
            found = c;
    if (!found)
        UNREACHABLE("a definition's component is among the called components");
    return found;
}

// Whether sharing a candidate's body pays: its `count` calls save `saving` bytes each, more than
// the body's own `bytes` plus the 41 bytes that the shared copy costs.
static bool fn_candidate_shares(const struct fn_candidate *c) {
    size_t saved = c->count && c->saving > SIZE_MAX / c->count ? SIZE_MAX : c->count * c->saving;
    return saved > c->bytes + 41;
}

// functions.rs:32-78
struct fn_budget fn_budget_new(const struct ast_file *file, const struct ast_component *root,
                               const struct components_admit_prepared *compiled,
                               const struct types_shapes *shapes) {
    // EXCL readers admit only the collection body tables.
    if (ast_file_collections(file).count)
        return (struct fn_budget){};
    struct fn_candidate_map candidates = {};
    EACH (f, file->fns) {
        struct size_option bytes = functions_arithmetic_bytes(f, shapes);
        if (!bytes.some)
            continue;
        // A forwarded argument can cost a LoadLocal where inlining reused the local.
        size_t fixed = 5 + 3 * f->params.count;
        if (bytes.value < fixed)
            continue;
        struct fn_candidate candidate = {bytes.value, bytes.value - fixed, 0};
        fn_candidate_map_put(&candidates, f->name, candidate);
    }
    struct fn_budget budget = {};
    if (candidates.count) {
        // Count a retained component once per emitted body, regardless of its use count.
        struct ast_component_ref_list bodies = {};
        PUSH(&bodies, root);
        if (compiled) {
            EACH (d, compiled->defs)
                PUSH(&bodies, called_component(compiled, d->first));
        }
        struct expr_ref_list exprs = routes_component_expressions(bodies);
        EACH (e, exprs) {
            const struct expr *x = *e;
            struct fn_candidate *candidate = nullptr;
            if (x->kind == EXPR_CALL)
                candidate = fn_candidate_map_get(candidates, x->call.name);
            if (candidate)
                candidate->count += 1;
        }
        // Budget for the whole extension even when another table already pays for the 17-byte
        // header. Directory, digest, row and Return cost another 4 + 9 + 10 + 1 bytes.
        EACH (c, candidates)
            if (fn_candidate_shares(&c->value))
                slice_u32_u32_pair_option_map_put(&budget.shared, c->key, (struct u32_u32_pair_option){});
    }
    return budget;
}

// Count one more call of `name`, inside the `fn`s that are being expanded.
// functions.rs:81-106
bool fn_budget_enter(struct fn_budget *self, struct slice name, struct syntax_span span,
                     struct lower_error *error) {
    if (!self->chain.count) {
        self->expansions = 0;
        self->steps = 0;
        self->spent.count = 0;
    }
    uint32_t depth = self->chain.count;
    PUSH(&self->chain, name);
    if (depth > MAX_FN_DEPTH) {
        struct slice_slice_pair spenders = fn_budget_spenders(self);
        POP(&self->chain);
        return error_err(
            TEXT("lower-fn-depth"),
            format("{} calls go more than {} deep. The most steps so far: {}. Give a value that several "
                   "places read its own `derive`, and move a long calculation to `app.ts` behind a "
                   "`resource`",
                   spenders.first, MAX_FN_DEPTH, spenders.second),
            span, error);
    }
    if (self->expansions >= MAX_FN_EXPANSIONS) {
        bool refused = fn_budget_too_large(self, format("{} calls", MAX_FN_EXPANSIONS), span, error);
        POP(&self->chain);
        return refused;
    }
    self->expansions += 1;
    struct u32_u32_pair *spent = slice_u32_u32_pair_map_entry(&self->spent, name, nullptr);
    spent->second += 1;
    return true;
}

// functions.rs:108-116
bool fn_budget_charge(struct fn_budget *self, uint32_t steps, struct syntax_span span,
                      struct lower_error *error) {
    if (steps > MAX_FN_STEPS - self->steps)
        return fn_budget_too_large(self, format("{} steps", MAX_FN_STEPS), span, error);
    self->steps += steps;
    const struct slice *innermost = LAST(self->chain);
    struct u32_u32_pair *spent = innermost ? slice_u32_u32_pair_map_get(self->spent, *innermost) : nullptr;
    if (!spent)
        UNREACHABLE("a charge is inside a `fn`");
    spent->first += steps;
    return true;
}

// functions.rs:118-125
bool fn_budget_too_large(const struct fn_budget *self, struct slice limit, struct syntax_span span,
                         struct lower_error *error) {
    struct slice_slice_pair spenders = fn_budget_spenders(self);
    return error_err(
        TEXT("lower-fn-size"),
        format("{} expands past {}. The most steps so far: {}. Give a value that several places read "
               "its own `derive`, and move a long calculation to `app.ts` behind a `resource`",
               spenders.first, limit, spenders.second),
        span, error);
}

// Most steps first. The sort is stable, so equal counts keep the order of the map's keys.
static int most_steps_first(const void *a, const void *b) {
    const struct slice_u32_u32_pair_map_entry *x = a;
    const struct slice_u32_u32_pair_map_entry *y = b;
    if (x->value.first == y->value.first)
        return 0;
    return x->value.first > y->value.first ? -1 : 1;
}

// The calls that led here, and the three `fn`s with the most steps of their own.
// functions.rs:128-143
static struct slice_slice_pair fn_budget_spenders(const struct fn_budget *self) {
    struct spent_entry_list spent = {};
    EACH (e, self->spent)
        PUSH(&spent, *e);
    SORT(&spent, most_steps_first);
    struct slice_list largest = {};
    for (uint32_t i = 0; i < spent.count && i < 3; i++) {
        const struct slice_u32_u32_pair_map_entry *entry = &spent.at[i];
        PUSH(&largest, format("`{}` {} in {} call{}", entry->key, entry->value.first, entry->value.second,
                              entry->value.second == 1 ? "" : "s"));
    }
    return (struct slice_slice_pair){
        format("`{}`", slice_join(self->chain, TEXT("` → `"))),
        slice_join(largest, TEXT(", ")),
    };
}

// Where a body reads a parameter that holds `ty`.
// functions.rs:147-154
struct opcode_u16_type_kind_triple functions_read_at(struct ref at, const struct types_ty *ty) {
    enum opcode op;
    uint32_t id;
    switch (at.kind) {
    case REF_PARAM:
        op = OPCODE_LOAD_PARAM;
        id = at.param;
        break;
    case REF_LOCAL:
        op = OPCODE_LOAD_LOCAL;
        id = at.local;
        break;
    default:
        UNREACHABLE("an argument is a local or an action's parameter");
    }
    return (struct opcode_u16_type_kind_triple){op, (uint16_t)id, functions_kind(ty)};
}

// functions.rs:156-167
enum type_kind functions_kind(const struct types_ty *ty) {
    if (ty->kind == TYPES_TY_NUMBER || (ty->kind == TYPES_TY_ID && ty->id.carrier == ID_CARRIER_NUMBER))
        return TYPE_KIND_NUMBER;
    if (ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_ENUM
        || (ty->kind == TYPES_TY_ID && ty->id.carrier == ID_CARRIER_STRING))
        return TYPE_KIND_STRING;
    if (ty->kind == TYPES_TY_BOOL)
        return TYPE_KIND_BOOL;
    if (ty->kind == TYPES_TY_OPTION)
        return TYPE_KIND_OPTION;
    if (ty->kind == TYPES_TY_LIST || ty->kind == TYPES_TY_BOUNDED_LIST)
        return TYPE_KIND_LIST;
    return TYPE_KIND_RECORD;
}

// functions.rs:169-200
bool functions_call(struct lower_lowerer *l, struct asm_ *asm_, const struct fn_decl *f,
                    struct syntax_span span, struct types_ty *out, struct lower_error *error) {
    struct u32_u32_pair_option *shared = slice_u32_u32_pair_option_map_get(l->fn_budget.shared, f->name);
    if (!shared)
        UNREACHABLE("a call's `fn` has an entry in the budget");
    uint32_t id;
    if (shared->some) {
        TRY(fn_budget_charge(&l->fn_budget, shared->value.second, span, error));
        id = shared->value.first;
    } else {
        struct slice_ref_types_ty_triple_list params = {};
        for (uint32_t i = 0; i < f->params.count; i++) {
            struct slice_ref_types_ty_triple param = {
                f->params.at[i].name,
                {.kind = REF_LOCAL, .local = i},
                {.kind = TYPES_TY_NUMBER},
            };
            PUSH(&params, param);
        }
        struct types_scope scope = types_scope_default();
        types_scope_push(&scope, params);
        uint16_t arity = f->params.count;
        struct asm_ body = asm__new();
        uint32_t before = l->fn_budget.steps;
        uint16_t locals = arity;
        struct types_ty result = {};
        TRY(expr_compile_value(l, &body, &f->body, &scope, &locals, false, &result, error));
        struct plan_code code = plan_builder_code(&l->b, body);
        id = plan_builder_function(&l->b, arity, code);
        uint32_t cost = l->fn_budget.steps - before;
        slice_u32_u32_pair_option_map_put(&l->fn_budget.shared, f->name,
                                          (struct u32_u32_pair_option){true, {id, cost}});
    }
    asm__call_fn(asm_, id);
    *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
    return true;
}

// Whether an expression reads the `html` of a value.
static bool expr_reads_html(const struct expr *e) {
    return e->kind == EXPR_MEMBER && slice_is(e->member.field, "html");
}

// Whether the app can read the HTML of a paste: some value's `html`, or an event that it sends to
// a source, whole or inside another value. A host reads the clipboard's HTML only where the plan's
// `ClipboardEvent` has the field.
// functions.rs:205-213
bool functions_reads_paste_html(const struct ast_file *file, const struct types *types) {
    struct ast_component_ref_list components = {};
    EACH (c, file->components)
        PUSH(&components, c);
    if (file->members.some)
        PUSH(&components, &file->members.value);
    struct expr_ref_list exprs = routes_component_expressions(components);
    EACH (e, exprs) {
        if (expr_reads_html(*e))
            return true;
    }
    EACH (f, file->fns) {
        struct expr_ref_list walked = expr_walk(&f->body);
        EACH (w, walked) {
            if (expr_reads_html(*w))
                return true;
        }
    }
    EACH (c, types->components) {
        EACH (source, c->sources) {
            EACH (ty, source->value.first) {
                if (sites_carries(TEXT("ClipboardEvent"), ty, &types->shapes))
                    return true;
            }
        }
    }
    return false;
}
