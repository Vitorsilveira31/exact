// contract/types/src/collections.rs
#include "types.h"

// A window of a collection's rows, placed at the `each` that reads them.
struct collections_placement {
    bool some;
    struct slice name;
    struct syntax_span read;
    uint32_t instance;
};
LIST(collections_placement_list, struct collections_placement);

enum collections_repeat_kind : uint8_t {
    COLLECTIONS_REPEAT_NONE,
    COLLECTIONS_REPEAT_ROUTE_STACK,
    COLLECTIONS_REPEAT_ROUTE_ARM,
    COLLECTIONS_REPEAT_OTHER,
};
struct collections_repeat {
    enum collections_repeat_kind kind;
    // The entry name of a route stack's `each`.
    struct slice entry;
};

static struct slice_option collections_filling_slot(const struct ast_file *file, struct syntax_span child);
static struct u32_u32_pair collections_distinct_placements(struct instance_list instances, uint32_t first,
                                                           uint32_t second);
static bool collections_check_set(const struct collection_decl *decl, struct expr_list args,
                                  const struct types_scope *scope, const struct types_shapes *shapes,
                                  struct syntax_span call, struct type_error *error);
static struct syntax_span collections_placement_span(struct collections_placement self, uint32_t id,
                                                     const struct expanded *expanded);
static bool collections_is_route_stack(const struct expr *list, const struct ast_file *file);
static bool collections_is_entry_member(const struct expr *e, struct slice entry, const char *member);
static bool collections_is_route_arm(const struct expr *cond, struct slice entry);
static bool collections_branch(struct ast_node_list nodes, struct collections_repeat repeat,
                               const struct collections *collections, const struct expanded *expanded,
                               const struct ast_file *file, struct collections_placement *out,
                               struct type_error *error);
static struct slice_option collections_find_slot(struct ast_node_list nodes, struct syntax_span child,
                                                 struct slice_option slot);
static struct u32_list collections_root_path(struct instance_list instances, uint32_t id);
static bool collections_set_key_error(struct slice form, struct syntax_span at, struct type_error *error);

// collections.rs:361-529
bool collections_check_placements(const struct collections *collections, const struct expanded *expanded,
                                  const struct ast_file *file, struct type_error *error) {
    if (!collections->reads.count)
        return true;
    struct collections_placement found = {};
    struct collections_repeat top = {COLLECTIONS_REPEAT_NONE};
    return collections_branch(expanded->root.view, top, collections, expanded, file, &found, error);
}

static struct syntax_span collections_placement_span(struct collections_placement self, uint32_t id,
                                                     const struct expanded *expanded) {
    if (id == 0)
        return self.read;
    struct syntax_span_option span = expanded->instances.at[id].span;
    return span.some ? span.value : self.read;
}

static bool collections_is_route_stack(const struct expr *list, const struct ast_file *file) {
    if (!file->routes.some)
        return false;
    EACH (f, file->fns)
        if (slice_is(f->name, "stack"))
            return false;
    return list->kind == EXPR_CALL && slice_is(list->call.name, "stack") && list->call.args.count == 1
           && list->call.args.at[0].kind == EXPR_IDENT
           && slice_equal(list->call.args.at[0].ident.name, file->routes.value.slot);
}

static bool collections_is_entry_member(const struct expr *e, struct slice entry, const char *member) {
    return e->kind == EXPR_MEMBER && slice_is(e->member.field, member) && e->member.base->kind == EXPR_IDENT
           && slice_equal(e->member.base->ident.name, entry);
}

static bool collections_is_route_arm(const struct expr *cond, struct slice entry) {
    if (cond->kind != EXPR_BINARY || cond->binary.op != BIN_OP_EQ)
        return false;
    const struct expr *left = cond->binary.left, *right = cond->binary.right;
    return (collections_is_entry_member(left, entry, "name") && right->kind == EXPR_STR)
           || (collections_is_entry_member(right, entry, "name") && left->kind == EXPR_STR);
}

static bool collections_branch(struct ast_node_list nodes, struct collections_repeat repeat,
                               const struct collections *collections, const struct expanded *expanded,
                               const struct ast_file *file, struct collections_placement *out,
                               struct type_error *error) {
    struct collections_placement seen = {};
    EACH (node, nodes) {
        struct collections_placement here = {};
        if (node->kind == AST_NODE_EACH && node->each.list.kind == EXPR_IDENT
            && syntax_span_set_has(collections->reads, node->each.list.ident.span))
            here =
                (struct collections_placement){true, node->each.list.ident.name, node->each.list.ident.span,
                                               *u32_u32_map_get(expanded->region_instances, node->each.tag)};
        if (here.some && repeat.kind != COLLECTIONS_REPEAT_NONE
            && repeat.kind != COLLECTIONS_REPEAT_ROUTE_ARM)
            return sink_err(
                TEXT("type-collection-window"),
                format("move the window for `{}` outside the enclosing repeat so it has one live instance",
                       here.name),
                collections_placement_span(here, here.instance, expanded), error);

        struct collections_repeat first_repeat = repeat, second_repeat = repeat;
        if (node->kind == AST_NODE_EACH) {
            first_repeat = (struct collections_repeat){COLLECTIONS_REPEAT_OTHER};
            if (repeat.kind == COLLECTIONS_REPEAT_NONE && collections_is_route_stack(&node->each.list, file)
                && collections_is_entry_member(&node->each.key, node->each.var, "id"))
                first_repeat = (struct collections_repeat){COLLECTIONS_REPEAT_ROUTE_STACK, node->each.var};
        } else if (node->kind == AST_NODE_WHEN) {
            if (repeat.kind == COLLECTIONS_REPEAT_ROUTE_STACK
                && collections_is_route_arm(&node->when.cond, repeat.entry))
                first_repeat = (struct collections_repeat){COLLECTIONS_REPEAT_ROUTE_ARM};
        } else if (node->kind == AST_NODE_MATCH) {
            if (repeat.kind == COLLECTIONS_REPEAT_ROUTE_STACK
                && slice_equal(node->match.some.first, repeat.entry))
                first_repeat = (struct collections_repeat){COLLECTIONS_REPEAT_OTHER};
        }

        struct collections_placement_list child_results = {};
        struct ast_node_list_list lists = ast_node_child_lists(node);
        for (uint32_t i = 0; i < lists.count; i++) {
            struct collections_placement child = {};
            if (!collections_branch(lists.at[i], i == 0 ? first_repeat : second_repeat, collections, expanded,
                                    file, &child, error))
                return false;
            if (child.some)
                PUSH(&child_results, child);
        }
        // Inside a repeat, different entries can reach multiple arms; outside a repeat,
        // mutually exclusive branches of `if`/`match` contribute at most one placement.
        bool exclusive =
            node->kind == AST_NODE_WHEN || node->kind == AST_NODE_MATCH || node->kind == AST_NODE_MATCH_ARMS;
        if (repeat.kind == COLLECTIONS_REPEAT_NONE && exclusive && child_results.count > 1)
            child_results.count = 1;

        struct collections_placement_list candidates = {};
        if (here.some)
            PUSH(&candidates, here);
        EXTEND(&candidates, child_results);
        EACH (candidate, candidates) {
            if (seen.some) {
                struct u32_u32_pair ids =
                    collections_distinct_placements(expanded->instances, seen.instance, candidate->instance);
                struct syntax_span first_at = collections_placement_span(seen, ids.first, expanded);
                struct syntax_span second_at = collections_placement_span(*candidate, ids.second, expanded);
                struct slice_option slot = {};
                if (syntax_span_equal(first_at, second_at))
                    slot = collections_filling_slot(file, second_at);
                struct slice message;
                if (slot.some)
                    message =
                        format("the `{}` slot renders this window for `{}` twice; render its children once",
                               slot.value, candidate->name);
                else
                    message = format("`{}` has its one window at {}; remove this second placement",
                                     candidate->name, syntax_span_text(first_at));
                return sink_err(TEXT("type-collection-window"), message, second_at, error);
            }
            seen = *candidate;
        }
    }
    *out = seen;
    return true;
}

// collections.rs:531-554
static struct slice_option collections_filling_slot(const struct ast_file *file, struct syntax_span child) {
    EACH (component, file->components) {
        struct slice_option found = collections_find_slot(component->view, child, (struct slice_option){});
        if (found.some)
            return found;
    }
    return (struct slice_option){};
}

static struct slice_option collections_find_slot(struct ast_node_list nodes, struct syntax_span child,
                                                 struct slice_option slot) {
    EACH (node, nodes) {
        if (syntax_span_equal(ast_node_span(node), child)
            || (node->kind == AST_NODE_EACH && syntax_span_equal(expr_span(&node->each.list), child)))
            return slot;
        struct slice_option here =
            node->kind == AST_NODE_USE ? (struct slice_option){true, node->use.name} : slot;
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (children, lists) {
            struct slice_option found = collections_find_slot(*children, child, here);
            if (found.some)
                return found;
        }
    }
    return (struct slice_option){};
}

// collections.rs:557-572
// If a wrapper was placed twice, the inner use has the same authored range.
static struct u32_u32_pair collections_distinct_placements(struct instance_list instances, uint32_t first,
                                                           uint32_t second) {
    struct u32_list first_path = collections_root_path(instances, first);
    struct u32_list second_path = collections_root_path(instances, second);
    for (uint32_t i = 0; i < first_path.count && i < second_path.count; i++)
        if (first_path.at[i] != second_path.at[i])
            return (struct u32_u32_pair){first_path.at[i], second_path.at[i]};
    return (struct u32_u32_pair){first, second};
}

// The instance `id` and its ancestors, from the root down.
static struct u32_list collections_root_path(struct instance_list instances, uint32_t id) {
    struct u32_list path = {};
    PUSH(&path, id);
    for (struct u32_option parent = instances.at[id].parent; parent.some;
         parent = instances.at[parent.value].parent)
        PUSH(&path, parent.value);
    REVERSE(&path);
    return path;
}

// collections.rs:574-678
bool collections_check_write(const struct collection_write *write, struct expr_list args,
                             const struct types_scope *scope, const struct types_shapes *shapes,
                             struct syntax_span site,
                             struct slice_syntax_span_pair (*shadow)(void *context, struct ref),
                             void *context, struct type_error *error) {
    const struct collections *collections = shapes->collections;
    const struct collection_decl *decl =
        collections_collection(collections, write->target, write->target_span);
    if (!decl)
        return sink_err(
            TEXT("type-write-target"),
            format("`{}` is not a collection here; declare the collection in the file that uses it",
                   write->target),
            write->target_span, error);
    struct ref_types_ty_ref_pair_option binding = types_scope_lookup(scope, write->target);
    if (binding.some) {
        struct slice_syntax_span_pair shadowed = shadow(context, binding.value.first);
        return sink_err(TEXT("type-write-target"),
                        format("the {} `{}` at {} hides the collection `{}`; rename the {}", shadowed.first,
                               write->target, syntax_span_text(shadowed.second), write->target,
                               shadowed.first),
                        write->target_span, error);
    }
    if (decl->served.some)
        return sink_err(TEXT("lower-collection-served-write"),
                        format("the rows of `{}` come from `{}`; write to an origin collection", decl->name,
                               decl->served.value.source),
                        site, error);
    if (write->result.some) {
        struct slice name = write->result.value.first;
        struct syntax_span at = write->result.value.second;
        if (collections_collection(collections, name, at)
            || slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)
            || slice_slice_types_ty_pair_list_map_has(shapes->map, name)
            || slice_slice_slice_types_ty_pair_list_pair_list_map_has(shapes->tagged_enums, name)
            || slice_set_has(shapes->effects, name) || slice_list_has(HOST_COMMANDS, name)
            || slice_list_has(STATUS_CALLS, name) || shadows_stdlib_reserves_name(name))
            return collections_result_name_error(name, at, error);
    }
    if (write->op == COLLECTION_OP_SET)
        return collections_check_set(decl, args, scope, shapes, write->op_span, error);
    if (args.count != 1)
        return sink_err(TEXT("type-write-argument"), TEXT("give a collection write exactly one argument"),
                        site, error);
    const struct expr *arg = &args.at[0];
    if (write->op == COLLECTION_OP_REMOVE) {
        struct types_ty ty = {};
        if (!inference_infer(arg, scope, shapes, &ty, error))
            return false;
        if (types_ty_is_string(&ty))
            return true;
        return sink_err(TEXT("type-write-remove-key"), TEXT("give `remove` one string key"), expr_span(arg),
                        error);
    }
    const struct expr *constructor =
        arg->kind == EXPR_CALL && slice_equal(arg->call.name, decl->shape) ? arg : nullptr;
    const struct expr *base = constructor ? records_base(constructor->call.args) : nullptr;
    if (write->op == COLLECTION_OP_ADD
        && (base || !constructor || !records_is_record_call(decl->shape, shapes)))
        return sink_err(
            TEXT("type-write-add-key"),
            format("`add` generates `{}`; give it a `{}(…)` constructor without a key or base row, or use "
                   "`put` with an explicit key",
                   decl->key, decl->shape),
            expr_span(base ? base : arg), error);
    if (!constructor || base)
        return sink_err(TEXT("type-write-record"),
                        format("give the write a `{}(field=value, …)` constructor", decl->shape),
                        expr_span(arg), error);
    struct fields mode = write->op == COLLECTION_OP_ADD ? (struct fields){FIELDS_ADD, .add = decl->key}
                                                        : (struct fields){FIELDS_PUT};
    struct types_ty ignored = {};
    return records_infer_fields(constructor->call.name, constructor->call.args, constructor->call.span, scope,
                                shapes, mode, &ignored, error);
}

static bool collections_set_key_error(struct slice form, struct syntax_span at, struct type_error *error) {
    return sink_err(TEXT("type-write-set-key"), format("give `set` the row's string key first: {}", form), at,
                    error);
}

// `set(key, field=value, …)` changes the named fields of the row at `key`
// (LLP 1203.001 §3). A refusal of the call as a whole points at `set`.
// collections.rs:682-733
static bool collections_check_set(const struct collection_decl *decl, struct expr_list args,
                                  const struct types_scope *scope, const struct types_shapes *shapes,
                                  struct syntax_span call, struct type_error *error) {
    struct slice_types_ty_pair_list *named = slice_slice_types_ty_pair_list_map_get(shapes->map, decl->shape);
    const struct slice_types_ty_pair *field = nullptr;
    EACH (pair, *named)
        if (!slice_equal(pair->first, decl->key)) {
            field = pair;
            break;
        }
    if (!field)
        return sink_err(
            TEXT("type-write-set-field"),
            format("shape `{}` has no field but its key `{}` for `set` to change", decl->shape, decl->key),
            call, error);
    struct slice form = format("`{}.set(row.{}, {}=value)`", decl->name, decl->key, field->first);
    if (!args.count)
        return collections_set_key_error(form, call, error);
    const struct expr *key = &args.at[0];
    if (key->kind == EXPR_NAMED_ARG)
        return collections_set_key_error(form, key->named_arg.span, error);
    struct types_ty key_ty = {};
    if (!inference_infer(key, scope, shapes, &key_ty, error))
        return false;
    if (!types_ty_is_string(&key_ty))
        return collections_set_key_error(form, expr_span(key), error);
    struct expr_list fields = SUBLIST(args, 1, args.count);
    for (uint32_t i = 0; i < fields.count; i++)
        if (fields.at[i].kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-write-set-field"),
                            format("after the key, name each field `set` changes: {}", form),
                            expr_span(&fields.at[i]), error);
    if (!fields.count)
        return sink_err(TEXT("type-write-set-field"),
                        format("name at least one field for `set` to change: {}", form), call, error);
    struct fields mode = {FIELDS_SET, .set = decl->key};
    struct types_ty ignored = {};
    return records_infer_fields(decl->shape, fields, call, scope, shapes, mode, &ignored, error);
}
