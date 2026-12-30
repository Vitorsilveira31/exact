// contract/syntax/src/scope/local_ids.rs
#include "../syntax.h"

static bool local_ids_private_ids(struct ast_file *file, bool whole, struct slice_set *out,
                                  struct syntax_error *error);
static void local_ids_pass_paths(struct ast_file *file, struct slice_set needed);

// local_ids.rs:5-11
struct syntax_error local_ids_error(struct syntax_span span, struct slice message) {
    return (struct syntax_error){TEXT("syntax-local-id"), message, span};
}

// local_ids.rs:17-27
uint8_t local_ids_placements(struct slice_slice_u8_map_map slots, struct slice receiver,
                             const struct ast_node *child) {
    struct slice slot = child->kind == AST_NODE_SECTION ? child->section.name : (struct slice){};
    struct slice_u8_map *counts = slice_slice_u8_map_map_get(slots, receiver);
    uint8_t *count = counts ? slice_u8_map_get(*counts, slot) : nullptr;
    return count ? *count : 0;
}

// local_ids.rs:30-36
uint8_t local_ids_copies(const struct ast_node *node, const struct ast_node *child,
                         struct slice_slice_u8_map_map slots) {
    switch (node->kind) {
    case AST_NODE_USE:
        return local_ids_placements(slots, node->use.name, child);
    case AST_NODE_EACH:
        return ast_node_is_keyed_use(node) ? 1 : 2;
    default:
        return 1;
    }
}

// local_ids.rs:39-55, the nested `visit`
static void local_ids_visit(const struct ast_node *node, uint8_t count, struct slice_slice_u8_map_map slots,
                            struct slice_u8_map *out) {
    if (node->kind != AST_NODE_CHILDREN && node->kind != AST_NODE_SLOT) {
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (list, lists)
            EACH (child, *list) {
                uint8_t copies = local_ids_copies(node, child, slots);
                if (copies) {
                    uint8_t times = count * copies;
                    local_ids_visit(child, times > 2 ? 2 : times, slots, out);
                }
            }
        return;
    }
    struct slice slot = {};
    if (node->kind == AST_NODE_SLOT && node->slot.name.some)
        slot = node->slot.name.value;
    uint8_t *n = slice_u8_map_entry(out, slot, nullptr);
    uint8_t total = *n + count;
    *n = total > 2 ? 2 : total;
}

// local_ids.rs:38-71
struct slice_slice_u8_map_map local_ids_slot_counts(const struct ast_file *file) {
    struct slice_slice_u8_map_map slots = {};
    for (;;) {
        struct slice_slice_u8_map_map next = {};
        EACH (c, file->components) {
            if (!c->slot)
                continue;
            struct slice_u8_map counts = {};
            EACH (node, c->view)
                local_ids_visit(node, 1, slots, &counts);
            slice_slice_u8_map_map_put(&next, c->name, counts);
        }
        if (slice_slice_u8_map_map_equal(next, slots))
            return slots;
        slots = next;
    }
}

// local_ids.rs:82-94
bool rewriter_region_nodes(struct rewriter *self, struct slice_option receiver, struct ast_node_list *nodes,
                           struct syntax_error *error) {
    if (!self->targets.some)
        return rewriter_nodes(self, nodes, error);
    uint8_t outer = self->targets.value.copies;
    struct slice_slice_u8_map_map slots = self->targets.value.slots;
    for (uint32_t i = 0; i < nodes->count; i++) {
        uint8_t copies = receiver.some ? local_ids_placements(slots, receiver.value, &nodes->at[i]) : 2;
        uint8_t times = outer * copies;
        self->targets.value.copies = times > 2 ? 2 : times;
        struct ast_node_list one = SUBLIST(*nodes, i, i + 1);
        TRY(rewriter_nodes(self, &one, error));
    }
    self->targets.value.copies = outer;
    return true;
}

// local_ids.rs:96-123
bool rewriter_private_target(struct rewriter *self, const struct expr *expr, bool declare, bool *out,
                             struct syntax_error *error) {
    if (expr->kind != EXPR_IDENT || !self->targets.some) {
        *out = false;
        return true;
    }
    struct slice name = expr->ident.name;
    struct syntax_span span = expr->ident.span;
    struct local_ids_targets *targets = &self->targets.value;
    struct syntax_span_bool_pair *target = slice_syntax_span_bool_pair_map_get(targets->ids, name);
    size_t *bound = slice_size_map_get(self->bound, name);
    if (!target || !bound || *bound != 1) {
        *out = false;
        return true;
    }
    if (declare && targets->copies == 0) {
        *out = true;
        return true;
    }
    if (declare && targets->copies > 1) {
        *error = local_ids_error(span, TEXT("A localId needs one element per instance. "
                                            "Declare it in a component inside the loop or repeated slot."));
        return false;
    }
    if (declare) {
        bool seen = target->second;
        target->second = true;
        if (seen) {
            *error = local_ids_error(span, format("A localId target appears once. Give the other element its "
                                                  "own derive and id instead of `id={}`.",
                                                  name));
            return false;
        }
    }
    *out = true;
    return true;
}

// local_ids.rs:128-141
bool rewriter_reads_private_target(struct rewriter *self, struct slice call, struct expr_list args, bool *out,
                                   struct syntax_error *error) {
    bool standard = self->targets.some && slice_is(call, "langOf") && !self->targets.value.own_lang_of;
    if (!standard || rewriter_local(self, call) || args.count != 1) {
        *out = false;
        return true;
    }
    return rewriter_private_target(self, &args.at[0], false, out, error);
}

// local_ids.rs:144-156
struct expr local_ids_path(bool root, struct syntax_span at, struct slice suffix) {
    if (root)
        return (struct expr){EXPR_STR, .str = {format("_exact_local{}", suffix), at}};
    struct template_part_list parts = {};
    PUSH(&parts, {TEMPLATE_PART_EXPR, .expr = {EXPR_IDENT, .ident = {LOCAL_ID_PATH, at}}});
    PUSH(&parts, {TEMPLATE_PART_TEXT, .text = suffix});
    return (struct expr){EXPR_TEMPLATE, .template = {parts, at}};
}

// local_ids.rs:158-163
bool local_ids_expand(struct ast_file *file, bool whole, struct syntax_error *error) {
    struct slice_set needed = view_targets_qualify(file);
    struct slice_set ids = {};
    TRY(local_ids_private_ids(file, whole, &ids, error));
    EACH (id, ids)
        slice_set_add(&needed, *id);
    local_ids_pass_paths(file, needed);
    return true;
}

static bool local_ids_declared(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    EACH (s, file->shapes)
        if (slice_equal(s->name, name))
            return true;
    return false;
}

// local_ids.rs:166-230
// Resolve each `localId`. Returns the components that declare one.
static bool local_ids_private_ids(struct ast_file *file, bool whole, struct slice_set *out,
                                  struct syntax_error *error) {
    if (local_ids_declared(file, TEXT("localId")))
        return true;
    bool own_lang_of = local_ids_declared(file, TEXT("langOf"));
    struct slice_slice_u8_map_map slots = {};
    bool have_slots = false;
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_component *c = &file->components.at[i];
        struct slice_set names = {};
        struct slice_syntax_span_bool_pair_map ids = {};
        EACH (d, c->derives) {
            if (d->expr.kind != EXPR_CALL || !slice_is(d->expr.call.name, "localId"))
                continue;
            struct syntax_span at = d->expr.call.span;
            struct expr_list args = d->expr.call.args;
            if (args.count != 1 || args.at[0].kind != EXPR_STR) {
                *error = local_ids_error(at, TEXT("Give localId one nonempty string literal, as in "
                                                  "`derive fieldID = localId(\"field\")`."));
                return false;
            }
            struct slice key = args.at[0].str.text;
            if (slice_trim(key).length == 0) {
                *error = local_ids_error(at, TEXT("Give localId a nonempty name for this target."));
                return false;
            }
            if (!slice_set_add(&names, key)) {
                *error = local_ids_error(at, format("Declare `localId({:?})` once in this component. "
                                                    "Use a different name for each target.",
                                                    key));
                return false;
            }
            slice_syntax_span_bool_pair_map_put(&ids, d->name, (struct syntax_span_bool_pair){at, false});
            d->expr = local_ids_path(i == 0, at, format(":f{}", names.count));
        }
        if (names.count == 0)
            continue;
        if (!have_slots) {
            slots = local_ids_slot_counts(file);
            have_slots = true;
        }
        struct syntax_scope_scope scope = syntax_scope_scope_default();
        struct rewriter check = rewriter_new(&scope, nullptr);
        check.targets = (struct local_ids_targets_option){true, {ids, slots, 1, own_lang_of}};
        // The loader has spliced these names into the declarations already.
        struct slice_bool_pair_list outer = TAKE(&c->members.outer);
        bool ok = rewriter_component(&check, c, true, nullptr, c->name, error);
        c->members.outer = outer;
        if (!ok)
            return false;
        EACH (e, check.targets.value.ids) {
            if (whole && !e->value.second) {
                *error = local_ids_error(e->value.first,
                                         format("Bind this localId to one element in this component "
                                                "with `id={}`.",
                                                e->key));
                return false;
            }
        }
        slice_set_add(out, c->name);
    }
    return true;
}

// local_ids.rs:233-288
// Give each instance of the `needed` components its path from the root.
static void local_ids_pass_paths(struct ast_file *file, struct slice_set needed) {
    if (needed.count == 0)
        return;
    // A route's implicit component call needs a site just like a written call.
    struct ast_node_list_option view = routes_expand_outlets(file, file->components.at[0].view);
    if (view.some)
        file->components.at[0].view = view.value;
    // Only calls on the way to a private target need a path. Shared bodies
    // receive it as an ordinary value prop. Inlining substitutes the same value.
    struct slice_slice_list_map callers = {};
    EACH (c, file->components) {
        struct ast_node_ref_list refs = ast_node_walk(c->view);
        EACH (node, refs) {
            if ((*node)->kind == AST_NODE_USE) {
                struct slice_list *callers_of =
                    slice_slice_list_map_entry(&callers, (*node)->use.name, nullptr);
                PUSH(callers_of, c->name);
            }
        }
    }
    struct slice_list pending = {};
    EACH (name, needed)
        PUSH(&pending, *name);
    while (pending.count) {
        struct slice name = *POP(&pending);
        struct slice_list *callers_of = slice_slice_list_map_get(callers, name);
        if (!callers_of)
            continue;
        EACH (caller, *callers_of) {
            if (slice_set_add(&needed, *caller))
                PUSH(&pending, *caller);
        }
    }
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_component *c = &file->components.at[i];
        if (!slice_set_has(needed, c->name))
            continue;
        if (i != 0) {
            struct syntax_ast_param param = {
                LOCAL_ID_PATH, {true, {TYPE_EXPR_NAMED, .named = {TEXT("string"), c->span}}}, c->span};
            PUSH(&c->props, param);
        }
        size_t site = 0;
        struct expr_list keys = {};
        local_ids_calls(&c->view, needed, i == 0, &site, &keys);
    }
    struct v_next_syntax *syntax = file->names.vnext;
    if (syntax) {
        slice_set_remove(&needed, file->components.at[0].name);
        EACH (preview, syntax->previews) {
            size_t site = 0;
            struct expr_list keys = {};
            local_ids_calls(&preview->body, needed, true, &site, &keys);
        }
        EACH (scenario, syntax->assert_scenarios) {
            if (slice_set_has(needed, scenario->component)) {
                struct ast_attr attr = {LOCAL_ID_PATH, local_ids_path(true, scenario->span, (struct slice){}),
                                        scenario->span, false};
                PUSH(&scenario->args, attr);
            }
        }
    }
}
