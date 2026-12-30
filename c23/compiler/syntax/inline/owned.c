// contract/syntax/src/inline/owned.rs
#include "../../driver/driver.h"

enum : size_t { MAX_COPIES = 4096 };

static bool owned_calls_around(struct ast_node_list nodes, struct syntax_span span, struct slice_list *calls);
static bool owned_fills_slot(void *context, struct ast_node_list view, struct slice_set parted);

struct owned_each_body {
    const struct ast_node_list *body;
    struct subst_expr *subst;
};

static bool owned_each_inline_body(void *context, struct ctx *ctx, struct ast_node_list *out,
                                   struct syntax_error *error) {
    struct owned_each_body *each = context;
    return inline_nodes(*each->body, each->subst, ctx, out, error);
}

// owned.rs:31-129
bool owned_inline_each(const struct ast_node *node, struct subst_expr *subst, struct ctx *ctx,
                       struct ast_node_list *out, struct syntax_error *error) {
    struct slice var = node->each.var;
    struct syntax_span span = node->each.span;
    bool keyed_use = ast_node_is_keyed_use(node);
    uint32_t tag = ctx_tag(ctx);
    struct expr list = subst_expr_expr(&node->each.list, subst);
    bool tabs = ctx->tabs;
    const struct expr *list_source = &list;
    while (list_source->kind == EXPR_CALL) {
        if (!slice_is(list_source->call.name, "slice") || !list_source->call.args.count)
            break;
        list_source = &list_source->call.args.at[0];
    }
    bool stack = ctx->file->routes.some && routes_is_stack_list(list_source, ctx->file->routes.value.slot);
    if (stack && ctx->declared_router.some)
        ctx->tabs = false;
    struct expr key = subst_expr_expr(&node->each.key, subst);
    struct slice_option index = node->each.index;
    bool receiver = ctx->fill && ctx->fill->local_ids;
    struct ast_binding_option capture = {};
    struct slice_option row_source = {};
    if (receiver) {
        struct expr_slice_option_pair row =
            local_ids_row_key(&key, keyed_use, &list, var, &index, ctx->slot_keys.count, span);
        capture = local_ids_push_key(&ctx->slot_keys, row.first, node->each.body, keyed_use, span);
        row_source = row.second;
    }
    bool can_own = !keyed_use && ctx->gates.count == 0 && !ctx->row_blocked && vnext_mounts(node->each.body);
    if (can_own)
        ctx->row = BOX((struct syntax_owned_row){
            .each = {var, expr_clone(&list), {true, expr_clone(&key)}, span},
            .index = index,
        });
    enum gate_kind kind = GATE_ROW;
    if (keyed_use)
        kind = GATE_KEYED;
    else if (stack || ctx->virtual_panel)
        kind = GATE_LOCAL;
    struct owned_each_body inline_source = {&node->each.body, subst};
    struct ast_node_list inlined = {};
    bool ok = ctx_in_arm(ctx, tag, 0, (struct gate){.kind = kind}, owned_each_inline_body, &inline_source,
                         &inlined, error);
    if (receiver)
        POP(&ctx->slot_keys);
    if (can_own) {
        struct syntax_owned_row *row = TAKE(&ctx->row);
        index = row ? row->index : (struct slice_option){};
    }
    ctx->tabs = tabs;
    if (!ok)
        return false;
    local_ids_bind_key(&inlined, capture);
    struct ast_node each = {
        .kind = AST_NODE_EACH,
        .each = {
            .tag = tag, .var = var, .index = index, .list = list, .key = key, .body = inlined, .span = span}};
    local_ids_bind_source(&each, row_source);
    PUSH(out, each);
    return true;
}

// owned.rs:132-136
struct syntax_owned_row *ctx_request_row(struct ctx *self, const struct ast_component *c) {
    if (self->row && self->gates.count == 1 && !self->row_blocked && !c->tasks.count)
        return self->row;
    return nullptr;
}

// owned.rs:142-159
struct expr syntax_owned_row_answer(struct syntax_owned_row *self, struct slice name, struct expr fallback,
                                    struct syntax_span span) {
    if (!self->index.some)
        self->index = (struct slice_option){true, TEXT("@rowIndex")};
    struct slice index = self->index.value;
    struct expr name_expr = {.kind = EXPR_IDENT, .ident = {name, span}};
    struct expr index_expr = {.kind = EXPR_IDENT, .ident = {index, span}};
    struct expr at = {.kind = EXPR_CALL,
                      .call = {TEXT("at"), LIST_OF(struct expr_list, name_expr, index_expr), span}};
    struct expr answer = {.kind = EXPR_IDENT, .ident = {TEXT("@answer"), span}};
    return (struct expr){.kind = EXPR_MATCH,
                         .match = {BOX(at), TEXT("@answer"), BOX(answer), BOX(fallback), span}};
}

// owned.rs:164-172
struct slice_slice_map owned_names(const struct ast_component *c, uint32_t n) {
    struct slice_slice_map names = {};
    EACH (r, c->resources)
        if (!inline_reads_device(r))
            slice_slice_map_put(&names, r->name, inline_lifted(r->name, n));
    EACH (m, c->mutations)
        slice_slice_map_put(&names, m->name, inline_lifted(m->name, n));
    return names;
}

// owned.rs:183-202
struct expanded_syntax_error_list_pair owned_expand_prepared(
    const struct ast_file *file, struct bool_arms_expansion_pair flags, struct slice_set_option compiled,
    bool (*sites)(void *context, struct slice, struct syntax_span, bool), void *context, bool app_root) {
    struct expanded_syntax_error_list_syntax_span_set_option_triple shared_run =
        inline_expand_once(file, flags, compiled, sites, context, app_root, (struct syntax_span_set){});
    struct expanded shared = shared_run.first;
    struct syntax_error_list shared_errors = shared_run.second;
    struct syntax_span_set misplaced =
        shared_run.third.some ? shared_run.third.value : (struct syntax_span_set){};
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (!misplaced.count || (vnext && vnext->share_all_calls))
        return (struct expanded_syntax_error_list_pair){shared, shared_errors};
    struct expanded_syntax_error_list_syntax_span_set_option_triple limited_run =
        inline_expand_once(file, flags, compiled, sites, context, app_root, misplaced);
    if (!limited_run.third.some) {
        shared.too_large = true;
        return (struct expanded_syntax_error_list_pair){shared, shared_errors};
    }
    return (struct expanded_syntax_error_list_pair){limited_run.first, limited_run.second};
}

// owned.rs:207-218
bool owned_or_shared_lowered_plan_sites_option_pair_compile_error_list_result_compile_error_list(
    const struct ast_file *file,
    bool (*compile)(void *context, const struct ast_file *,
                    struct lowered_plan_sites_option_pair_compile_error_list_result *out,
                    struct compile_error_list *error),
    void *context, struct lowered_plan_sites_option_pair_compile_error_list_result *out,
    struct compile_error_list *error) {
    bool ok = compile(context, file, out, error);
    if (ok || !owned_inlines_shared_calls(file))
        return ok;
    struct ast_file shared = ast_file_clone(file);
    name_spans_vnext_mut(&shared.names)->share_all_calls = true;
    return compile(context, &shared, out, error);
}

// owned.rs:207-218
bool owned_or_shared_plan_compile_error_list(const struct ast_file *file,
                                             bool (*compile)(void *context, const struct ast_file *,
                                                             struct plan *out,
                                                             struct compile_error_list *error),
                                             void *context, struct plan *out,
                                             struct compile_error_list *error) {
    bool ok = compile(context, file, out, error);
    if (ok || !owned_inlines_shared_calls(file))
        return ok;
    struct ast_file shared = ast_file_clone(file);
    name_spans_vnext_mut(&shared.names)->share_all_calls = true;
    return compile(context, &shared, out, error);
}

// owned.rs:221-223
bool owned_inlines_shared_calls(const struct ast_file *file) {
    return owned_parted_slots(file).count != 0;
}

// owned.rs:226-230
struct slice_set owned_parted_slots(const struct ast_file *file) {
    return use_node_slot_components(file, owned_fills_slot, nullptr);
}

// owned.rs:234-254
bool owned_parts_fill(struct ast_node_list nodes, bool in_region, struct slice_set parted, bool *mounted) {
    EACH (node, nodes) {
        bool region = false;
        switch (node->kind) {
        case AST_NODE_CHILDREN:
        case AST_NODE_SLOT: {
            bool was_mounted = *mounted;
            *mounted = true;
            if (was_mounted || in_region)
                return true;
            continue;
        }
        case AST_NODE_WHEN:
        case AST_NODE_EACH:
        case AST_NODE_MATCH:
        case AST_NODE_MATCH_ARMS:
            region = true;
            break;
        case AST_NODE_USE:
            region = slice_set_has(parted, node->use.name);
            break;
        default:
            break;
        }
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (list, lists)
            if (owned_parts_fill(*list, in_region || region, parted, mounted))
                return true;
    }
    return false;
}

// A slot component's view fills `children` when it mounts them in a region or twice.
static bool owned_fills_slot(void *context, struct ast_node_list view, struct slice_set parted) {
    (void)context;
    bool mounted = false;
    return owned_parts_fill(view, false, parted, &mounted);
}

// owned.rs:271-288
// The components whose calls hold the node at `span`, from the outside in.
static bool owned_calls_around(struct ast_node_list nodes, struct syntax_span span,
                               struct slice_list *calls) {
    EACH (node, nodes) {
        if (syntax_span_equal(ast_node_span(node), span))
            return true;
        uint32_t depth = calls->count;
        if (node->kind == AST_NODE_USE)
            PUSH(calls, node->use.name);
        bool found = false;
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (list, lists)
            if (owned_calls_around(*list, span, calls)) {
                found = true;
                break;
            }
        if (found)
            return true;
        calls->count = depth;
    }
    return false;
}

// Whether the component `name` draws `children` or a slot at two places in its view.
static bool owned_draws_twice(const struct ast_file *file, struct slice name) {
    struct ast_node_list view = {};
    EACH (c, file->components)
        if (slice_equal(c->name, name)) {
            view = c->view;
            break;
        }
    uint32_t draws = 0;
    EACH (node, ast_node_walk(view)) {
        if ((*node)->kind == AST_NODE_CHILDREN || (*node)->kind == AST_NODE_SLOT)
            draws++;
        if (draws == 2)
            return true;
    }
    return false;
}

// owned.rs:292-329
bool ctx_overdrawn(struct ctx *self, uint32_t instance, struct ast_node_list fill) {
    const struct ast_node *first = FIRST(fill);
    if (!first)
        return false;
    struct syntax_span span = ast_node_span(first);
    if (u32_syntax_span_pair_set_add(&self->copies.drawn, (struct u32_syntax_span_pair){instance, span}))
        return false;
    size_t *copies = syntax_span_size_map_entry(&self->copies.copies, span, nullptr);
    *copies += 1;
    if (*copies < MAX_COPIES)
        return false;
    self->copies.over = true;
    const struct ast_file *file = self->file;
    struct slice_list calls = {};
    EACH (c, file->components)
        if (owned_calls_around(c->view, span, &calls))
            break;
    bool any = false;
    EACH (name, calls)
        if (owned_draws_twice(file, *name)) {
            any = true;
            break;
        }
    // Name each call that repeats the content itself, or all when they only pass it on.
    struct slice_list names = {};
    EACH (name, calls)
        if (!any || owned_draws_twice(file, *name)) {
            struct slice quoted = format("`{}`", *name);
            if (!slice_list_has(names, quoted))
                PUSH(&names, quoted);
        }
    struct slice message = format(
        "The page holds more than {} copies of this, because the calls around it draw `children` at several "
        "places: {}. Draw `children` at one place in each and put the conditions on what surrounds it",
        MAX_COPIES, slice_join(names, TEXT(", ")));
    ctx_refuse(self, TEXT("syntax-inline-copies"), message, span);
    return true;
}

// owned.rs:332-334
size_t ctx_lifted_work(struct ctx *self) {
    return self->owned.count + self->visits.count + self->extra_mutations.count + self->extra_tasks.count;
}

// owned.rs:336-338
bool ctx_too_many_sites(struct ctx *self) {
    return self->copies.over || (self->unshared.count != 0 && self->sites > MAX_SITES);
}

// owned.rs:340-344
bool ctx_parts_fill(struct ctx *self, struct slice name) {
    if (!self->parted_slots.some)
        self->parted_slots = (struct slice_set_option){true, owned_parted_slots(self->file)};
    return slice_set_has(self->parted_slots.value, name);
}

// owned.rs:349-356
void ctx_check_fill(struct ctx *self, struct slice name, struct syntax_span span, size_t before) {
    if (ctx_lifted_work(self) == before)
        return;
    if (ctx_parts_fill(self, name))
        syntax_span_set_add(&self->misplaced, span);
}
