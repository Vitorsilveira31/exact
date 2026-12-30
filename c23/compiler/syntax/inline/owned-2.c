// contract/syntax/src/inline/owned.rs
#include "../syntax.h"

static struct slice_option owned_row_refusal(const struct resource_decl *r);

// owned.rs:360-401
// The pending stack holds each list with its popover flag, in two parallel lists. The seen set
// holds `index * 2 + popover` for each (component, popover) pair.
bool ctx_lifts_state(struct ctx *self, struct ast_node_list children) {
    if (children.count == 0)
        return false;
    struct ast_node_list_list pending = {};
    struct bool_list popovers = {};
    PUSH(&pending, children);
    PUSH(&popovers, self->popover_child);
    struct size_set seen = {};
    while (pending.count) {
        struct ast_node_list nodes = *POP(&pending);
        bool popover = *POP(&popovers);
        EACH (node, nodes) {
            bool child_popover =
                node->kind == AST_NODE_ELEMENT ? vnext_is_popover(node->element.attrs) : popover;
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (child, lists) {
                if (child->count) {
                    PUSH(&pending, *child);
                    PUSH(&popovers, child_popover);
                }
            }
            if (node->kind == AST_NODE_USE && !ctx_retained(self, node->use.name, node->use.span, popover)) {
                size_t *index = slice_size_map_get(self->component_index, node->use.name);
                if (!index)
                    continue;
                if (size_set_add(&seen, *index * 2 + popover)) {
                    const struct ast_component *c = &self->file->components.at[*index];
                    if (c->states.count || c->mutations.count || (c->tasks.count && owned_keyed_mount(self)))
                        return true;
                    PUSH(&pending, c->view);
                    PUSH(&popovers, popover);
                }
            } else if ((node->kind == AST_NODE_CHILDREN || node->kind == AST_NODE_SLOT) && self->fill
                       && !self->fill->unknown) {
                return true;
            }
        }
    }
    return false;
}

// owned.rs:415-421
bool owned_keyed_mount(struct ctx *ctx) {
    bool keyed = false, other = false;
    EACH (g, ctx->gates) {
        keyed |= g->kind == GATE_KEYED;
        other |= g->kind == GATE_ROW || g->kind == GATE_LOCAL || g->kind == GATE_OPTION;
    }
    return keyed && !other;
}

// owned.rs:424-437
struct expr_option_option owned_placement(struct ctx *ctx, struct syntax_span span) {
    struct expr_option shown = {};
    EACH (g, ctx->gates) {
        if (g->kind != GATE_SHOWN)
            return (struct expr_option_option){};
        struct expr gate = expr_clone(&g->shown);
        if (shown.some)
            gate = (struct expr){EXPR_BINARY, .binary = {BIN_OP_AND, BOX(shown.value), BOX(gate), span}};
        shown = (struct expr_option){true, gate};
    }
    return (struct expr_option_option){true, shown};
}

// owned.rs:439-444
struct expr_option owned_gated(struct expr_option shown, struct expr_option own, struct syntax_span span) {
    struct expr_option kept = expr_option_clone(shown);
    if (kept.some && own.some)
        return (struct expr_option){
            true, {EXPR_BINARY, .binary = {BIN_OP_AND, BOX(kept.value), BOX(own.value), span}}};
    return kept.some ? kept : own;
}

// The name of the root's request for `name`, which the caller has checked is owned.
static struct slice owned_name(struct slice_slice_map owned, struct slice name) {
    struct slice *found = slice_slice_map_get(owned, name);
    if (!found)
        UNREACHABLE("an owned name is missing from the map");
    return *found;
}

// The wrapper of a continuation's callback: `@then:name#n` or `@failedWrapper:name#n`.
struct owned_wrapper {
    struct slice mutation;
    uint32_t n;
    bool failed;
};

static struct slice owned_wrapper_name(void *context) {
    const struct owned_wrapper *wrapper = context;
    const char *kind = wrapper->failed ? "failedWrapper" : "then";
    return inline_lifted(format("@{}:{}", kind, wrapper->mutation), wrapper->n);
}

// A mutation's `then` or failed continuation, which runs a child's action in the root.
struct owned_continuation {
    const struct ast_component *c;
    struct slice_expr_map subst;
    struct ast_action_list *wrappers;
    struct slice mutation;
    uint32_t n;
};

static struct slice_syntax_span_pair owned_continuation_run(const struct owned_continuation *k,
                                                            const struct slice_syntax_span_pair *pair,
                                                            bool failed) {
    struct owned_wrapper wrapper = {k->mutation, k->n, failed};
    struct syntax_ast_param_list params = {};
    EACH (action, k->c->actions) {
        if (slice_equal(action->name, pair->first)) {
            params = action->params;
            break;
        }
    }
    struct slice name = owned_callback(pair->first, pair->second, k->subst, owned_wrapper_name, &wrapper,
                                       params, k->wrappers);
    return (struct slice_syntax_span_pair){name, pair->second};
}

// owned.rs:451-610
struct ast_action_list_option owned_lift(const struct ast_component *c, uint32_t n,
                                         struct slice_slice_map owned, struct slice_expr_map subst,
                                         struct slice_set value_names, struct syntax_span span, bool routed,
                                         struct inline_owner state_owner, struct ctx *ctx) {
    struct slice name = c->name;
    struct syntax_owned_row *found = ctx_request_row(ctx, c);
    struct syntax_owned_row *row = found ? BOX(syntax_owned_row_clone(found)) : nullptr;
    bool reads = false;
    EACH (r, c->resources)
        reads |= slice_slice_map_has(owned, r->name);
    struct expr_option shown = {};
    if (!routed && !row && reads) {
        struct expr_option_option placed = owned_placement(ctx, span);
        if (!placed.some) {
            struct slice message =
                owned_keyed_mount(ctx)
                    ? format("`{}` owns a resource that cannot follow a component `key=`. Move the request "
                             "to the "
                             "parent and pass its value as a prop.",
                             name)
                    : format("`{}` cannot own a read here. Keep it mounted for the whole row of one "
                             "nonvirtualized "
                             "`for`, or declare the resource in the root and pass its value as a prop.",
                             name);
            ctx_refuse(ctx, TEXT("syntax-child-request-place"), message, span);
            return (struct ast_action_list_option){};
        }
        shown = placed.value;
    }
    // Check every list before lifting any request. An earlier request
    // can read state that a refused use will never lift.
    bool has_list = false;
    EACH (r, c->resources) {
        if (!r->each.some)
            continue;
        has_list = true;
        ctx_refuse(
            ctx, TEXT("syntax-child-request-place"),
            format("Declare the list resource `{}` and its input list in the root component `{}`. Pass the "
                   "results to `{}` as a prop.",
                   r->name, ast_component_declared_name(&ctx->file->components.at[0]),
                   ast_component_declared_name(c)),
            r->span);
    }
    if (has_list)
        return (struct ast_action_list_option){};
    // A state an arm instance owns, and a name a `match` arm binds, has no
    // value at the root, where a resource's arguments and gate are read.
    struct slice_set framed = {};
    EACH (state, ctx->extra_states)
        if (state->second.kind == INLINE_OWNER_ARM)
            slice_set_add(&framed, state->first.name);
    EACH (bound, ctx->binders)
        slice_set_add(&framed, *bound);
    bool state_arm = state_owner.kind == INLINE_OWNER_ARM;
    if (state_arm)
        EACH (s, c->states)
            slice_set_add(&framed, inline_lifted(s->name, n));
    EACH (arm_name, owned_arm_mutations(ctx->extra_mutations, ctx->requests))
        slice_set_add(&framed, *arm_name);
    if (state_arm)
        EACH (m, c->mutations)
            slice_set_add(&framed, owned_name(owned, m->name));
    struct subst_expr renamed = subst_expr_with_value_only(subst_expr_new(subst, ctx->records), value_names);
    struct resource_decl_list resources = {};
    EACH (r, c->resources) {
        if (!slice_slice_map_has(owned, r->name))
            continue;
        struct expr_list_resource_pages_option_pair request = subst_request(r, &renamed);
        struct expr_option own = {};
        if (r->gate.some)
            own = (struct expr_option){true, subst_expr_expr(&r->gate.value, &renamed)};
        struct resource_decl lifted = resource_decl_clone(r);
        lifted.name = owned_name(owned, r->name);
        lifted.args = request.first;
        lifted.pages = request.second;
        lifted.gate = owned_gated(shown, own, span);
        if (row) {
            struct slice_option refusal = owned_row_refusal(r);
            if (refusal.some) {
                ctx_refuse(ctx, TEXT("syntax-child-request-place"), refusal.value, r->span);
                return (struct ast_action_list_option){};
            }
            lifted.each = (struct resource_each_option){true, resource_each_clone(&row->each)};
            lifted.placeholder = (struct placeholder_option){};
        }
        struct slice_set reads_of = resource_decl_request_reads(&lifted);
        if (row && row->index.some && slice_set_has(reads_of, row->index.value)) {
            ctx_refuse(
                ctx, TEXT("syntax-child-request-state"),
                format("Row resource `{}` needs a key and inputs from the row item or the root. Use the item "
                       "instead of the row index or another row answer.",
                       r->name),
                r->span);
            return (struct ast_action_list_option){};
        }
        struct slice read = {};
        bool has_read = false;
        EACH (id, reads_of) {
            if (slice_set_has(framed, *id)) {
                read = *id;
                has_read = true;
                break;
            }
        }
        if (has_read) {
            struct slice state = read, before, after;
            if (slice_split_once(read, TEXT("#"), &before, &after))
                state = before;
            ctx_refuse(
                ctx, TEXT("syntax-child-request-state"),
                format("`{}`'s resource `{}` reads `{}`, which this use's arm owns or binds and the root "
                       "cannot read: pass the value as a prop from a component outside the arm, or use `{}` "
                       "outside every region",
                       name, r->name, state, name),
                r->span);
            if (row)
                return (struct ast_action_list_option){};
            continue;
        }
        PUSH(&resources, lifted);
    }
    // A refusal drops the whole use, including its earlier reads.
    EACH (lifted, resources) {
        PUSH(&ctx->owned, {lifted->name, name, span, expr_option_clone(shown)});
        PUSH(&ctx->extra_resources, *lifted);
    }
    struct ast_action_list wrappers = {};
    EACH (m, c->mutations) {
        bool instance = routed;
        EACH (g, ctx->gates)
            instance |= g->kind != GATE_SHOWN;
        if (instance)
            slice_set_add(&ctx->instance_mutations, owned_name(owned, m->name));
        struct slice_syntax_span_pair_list refreshes = {};
        EACH (refresh, m->refreshes) {
            struct slice root = {};
            struct slice *own_root = slice_slice_map_get(owned, refresh->first);
            if (own_root)
                root = *own_root;
            else if (routed
                     && slice_inline_owner_slice_pair_map_has(ctx->visits, inline_lifted(refresh->first, n)))
                root = inline_lifted(refresh->first, n);
            else
                root = inline_hoisted(name, refresh->first);
            PUSH(&refreshes, {root, refresh->second});
        }
        struct owned_continuation continuation = {c, subst, &wrappers, m->name, n};
        struct slice_syntax_span_pair_option on_then = {};
        if (m->then.some)
            on_then = (struct slice_syntax_span_pair_option){
                true, owned_continuation_run(&continuation, &m->then.value, false)};
        struct slice_syntax_span_pair_option on_failed = {};
        if (m->failed.some)
            on_failed = (struct slice_syntax_span_pair_option){
                true, owned_continuation_run(&continuation, &m->failed.value, true)};
        struct mutation_decl lifted = mutation_decl_clone(m);
        lifted.name = owned_name(owned, m->name);
        lifted.refreshes = refreshes;
        lifted.then = on_then;
        lifted.failed = on_failed;
        PUSH(&ctx->extra_mutations, lifted);
    }
    return (struct ast_action_list_option){true, wrappers};
}

// owned.rs:612-646
static struct slice_option owned_row_refusal(const struct resource_decl *r) {
    struct slice name = r->name;
    if (inline_device_fact(r))
        return (struct slice_option){
            true, format("`{}` is shared by every row. Remove `when` from `{}` and test the "
                         "condition in the view.",
                         r->source, name)};
    if (r->identity.some)
        return (struct slice_option){true,
                                     format("Row resource `{}` cannot use `with`. Pass the context in the "
                                            "source call so it identifies the answer.",
                                            name)};
    if (r->tests_idle) {
        struct slice remedy = r->gate.some ? TEXT("Test the `when` condition directly.")
                                           : TEXT("Remove the test. A read without `when` is never idle.");
        return (struct slice_option){true,
                                     format("Row resource `{}` exposes only its value, so `{} is Idle` is "
                                            "unavailable. {}",
                                            name, name, remedy)};
    }
    bool custom_placeholder =
        r->placeholder.some
        && (!slice_equal(r->placeholder.value.source, TEXT("empty")) || r->placeholder.value.args.count);
    if (r->keep || r->pages.some || custom_placeholder)
        return (struct slice_option){true,
                                     format("Declare row resource `{}` without `keep`, `pages` or a custom "
                                            "placeholder. Each key starts with the shape's empty value.",
                                            name)};
    return (struct slice_option){};
}
