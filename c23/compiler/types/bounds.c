// contract/types/src/bounds.rs
#include "types.h"

static struct types_ty types_shapes_as_named_at(const struct types_shapes *self, const struct types_ty *t,
                                                struct syntax_span at);
static bool types_shapes_bounded_slow(const struct types_shapes *self, const struct types_ty *t,
                                      struct syntax_span span, struct type_error *error);
static const struct types_ty *bounds_option_in_option(const struct types_ty *t);
static bool bounds_resolve_leaf(const struct types_shapes *self, const struct type_expr *t,
                                struct types_ty *out, struct type_error *error);
static bool bounds_leaf(const struct types_ty *t, uint32_t *wrappers, struct slice *held);
static struct types_ty_list bounds_field_types(const struct types_shapes *self, struct slice name);
static bool bounds_free_name_taken(void *context, struct slice name);

// bounds.rs:28-85
bool types_shapes_resolve_unbounded(const struct types_shapes *self, const struct type_expr *t,
                                    struct types_ty *out, struct type_error *error) {
    // The type is built from the outside in: `slot` is where the next, inner, type goes.
    struct types_ty ty = {};
    struct types_ty *slot = &ty;
    for (;;) {
        if (t->kind == TYPE_EXPR_OPTION) {
            struct types_ty *item = NEW(struct types_ty);
            *slot = (struct types_ty){.kind = TYPES_TY_OPTION, .option = item};
            slot = item;
            t = t->option.item;
        } else if (t->kind == TYPE_EXPR_LIST) {
            struct types_ty *item = NEW(struct types_ty);
            *slot = (struct types_ty){.kind = TYPES_TY_LIST, .list = item};
            slot = item;
            t = t->list.item;
        } else if (t->kind == TYPE_EXPR_BOUNDED_LIST) {
            struct types_ty *item = NEW(struct types_ty);
            *slot = (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST,
                                      .bounded_list = {item, t->bounded_list.maximum}};
            slot = item;
            t = t->bounded_list.item;
        } else {
            break;
        }
    }
    struct types_ty leaf = {};
    TRY(bounds_resolve_leaf(self, t, &leaf, error));
    *slot = leaf;
    *out = ty;
    return true;
}

// The type that a leaf of `resolve_unbounded` names: no option or list around it.
static bool bounds_resolve_leaf(const struct types_shapes *self, const struct type_expr *t,
                                struct types_ty *out, struct type_error *error) {
    switch (t->kind) {
    case TYPE_EXPR_ENUM:
        *out = (struct types_ty){.kind = TYPES_TY_ENUM, .enum_ = slice_list_clone(t->enum_.values)};
        return true;
    case TYPE_EXPR_ID:
        *out = (struct types_ty){.kind = TYPES_TY_ID, .id = {t->id.entity, t->id.carrier}};
        return true;
    case TYPE_EXPR_NAMED: {
        struct slice n = t->named.name;
        if (slice_is(n, "number"))
            *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
        else if (slice_is(n, "string"))
            *out = (struct types_ty){.kind = TYPES_TY_STRING};
        else if (slice_is(n, "bool"))
            *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        else if (slice_is(n, "unit"))
            *out = (struct types_ty){.kind = TYPES_TY_UNIT};
        else if (slice_slice_types_ty_pair_list_map_has(self->map, n))
            *out = (struct types_ty){.kind = TYPES_TY_RECORD, .record = n};
        else if (slice_slice_slice_types_ty_pair_list_pair_list_map_has(self->tagged_enums, n))
            *out = (struct types_ty){.kind = TYPES_TY_TAGGED_ENUM, .tagged_enum = n};
        // Bare `action` is an action prop of inferred arity (LLP 1006 §2). Near-prefix names are
        // ordinary unknown types, never action typos accepted silently.
        else if (slice_is(n, "action"))
            *out = (struct types_ty){.kind = TYPES_TY_ACTION};
        else {
            *error = types_shapes_unknown_type(self, n, t->named.span);
            return false;
        }
        return true;
    }
    case TYPE_EXPR_ACTION:
        if (t->action.params.some)
            return types_shapes_resolve_action_ty(self, t->action.params.value, out, error);
        if (slice_slice_types_ty_pair_list_map_has(self->map, TEXT("action")))
            *out = (struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("action")};
        else
            *out = (struct types_ty){.kind = TYPES_TY_ACTION};
        return true;
    case TYPE_EXPR_INFER:
        return sink_err(TEXT("type-inferred-shape"),
                        TEXT("cannot infer shape here: declare `source` shape or write `as shape T`"),
                        t->infer, error);
    default:
        UNREACHABLE("an option or list is peeled before the leaf");
    }
}

// bounds.rs:91-104
uint32_t types_shapes_depth(const struct types_shapes *self, const struct types_ty *t) {
    uint32_t wrappers = 0;
    struct slice held = {};
    if (!bounds_leaf(t, &wrappers, &held))
        return wrappers;
    uint32_t *depth = slice_u32_map_get(self->depths, held);
    return wrappers + (depth ? *depth : 1);
}

// bounds.rs:110-161
void types_shapes_measure_shapes(struct types_shapes *self) {
    // Every shape and payload enum, each measured from the ones it holds.
    struct slice_set names = {};
    EACH (e, self->map)
        slice_set_add(&names, e->key);
    EACH (e, self->tagged_enums)
        slice_set_add(&names, e->key);
    struct slice_u32_map depths = {};
    // A shape or enum is pushed unopened, then again opened above what it holds,
    // and measured when the opened entry comes back to the top.
    struct slice_set opened = {};
    struct slice_bool_pair_list stack = {};
    EACH_BACK (name, names)
        PUSH(&stack, {*name, false});
    while (stack.count) {
        struct slice_bool_pair top = *POP(&stack);
        if (slice_u32_map_has(depths, top.first))
            continue;
        if (!top.second) {
            // A shape already opened would be a cycle, refused before this.
            if (slice_set_add(&opened, top.first)) {
                PUSH(&stack, {top.first, true});
                struct types_ty_list fields = bounds_field_types(self, top.first);
                EACH (field, fields) {
                    uint32_t wrappers = 0;
                    struct slice held = {};
                    if (bounds_leaf(field, &wrappers, &held))
                        PUSH(&stack, {held, false});
                }
            }
            continue;
        }
        struct types_ty_list fields = bounds_field_types(self, top.first);
        uint32_t deepest = 0;
        EACH (field, fields) {
            uint32_t wrappers = 0;
            struct slice held = {};
            bool named = bounds_leaf(field, &wrappers, &held);
            uint32_t inner = wrappers;
            if (named) {
                uint32_t *depth = slice_u32_map_get(depths, held);
                inner += depth ? *depth : 1;
            }
            if (inner > deepest)
                deepest = inner;
        }
        slice_u32_map_put(&depths, top.first, 1 + deepest);
    }
    self->depths = depths;
}

// bounds.rs:165-173
bool types_shapes_bounded(const struct types_shapes *self, const struct types_ty *t, struct syntax_span span,
                          struct type_error *error) {
    switch (t->kind) {
    case TYPES_TY_OPTION:
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST:
    case TYPES_TY_RECORD:
    case TYPES_TY_TAGGED_ENUM:
        return types_shapes_bounded_slow(self, t, span, error);
    default:
        return true;
    }
}

// bounds.rs:176-181
bool types_shapes_is_free(const struct types_shapes *self, struct slice name) {
    return !slice_in(name, "string", "number", "bool", "unit", "action")
           && !slice_slice_types_ty_pair_list_map_has(self->map, name)
           && !slice_slice_slice_types_ty_pair_list_pair_list_map_has(self->tagged_enums, name)
           && !slice_set_has(self->taken, name);
}

// bounds.rs:184-188
struct slice types_shapes_free_name(const struct types_shapes *self, struct slice name) {
    return syntax_free_names(name, 0, bounds_free_name_taken, (void *)self);
}

// bounds.rs:191-196
struct slice types_shapes_local_name(const struct types_shapes *self, struct slice name,
                                     struct syntax_span at) {
    auto aliases = u32_slice_slice_pair_list_map_get(self->call_scopes, at.source_id);
    if (aliases) {
        EACH (alias, *aliases)
            if (slice_equal(alias->second, name))
                return alias->first;
    }
    return name;
}

// bounds.rs:199-213
// `t` with each type as the file at `at` calls it.
static struct types_ty types_shapes_as_named_at(const struct types_shapes *self, const struct types_ty *t,
                                                struct syntax_span at) {
    switch (t->kind) {
    case TYPES_TY_RECORD:
        return (struct types_ty){.kind = TYPES_TY_RECORD,
                                 .record = types_shapes_local_name(self, t->record, at)};
    case TYPES_TY_TAGGED_ENUM:
        return (struct types_ty){.kind = TYPES_TY_TAGGED_ENUM,
                                 .tagged_enum = types_shapes_local_name(self, t->tagged_enum, at)};
    case TYPES_TY_ID:
        return (struct types_ty){.kind = TYPES_TY_ID,
                                 .id = {types_shapes_local_name(self, t->id.entity, at), t->id.carrier}};
    case TYPES_TY_OPTION: {
        struct types_ty inner = types_shapes_as_named_at(self, t->option, at);
        return (struct types_ty){.kind = TYPES_TY_OPTION, .option = BOX(inner)};
    }
    case TYPES_TY_LIST: {
        struct types_ty inner = types_shapes_as_named_at(self, t->list, at);
        return (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(inner)};
    }
    case TYPES_TY_BOUNDED_LIST: {
        struct types_ty inner = types_shapes_as_named_at(self, t->bounded_list.item, at);
        return (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST,
                                 .bounded_list = {BOX(inner), t->bounded_list.maximum}};
    }
    case TYPES_TY_ACTION: {
        if (!t->action.some)
            return types_ty_clone(t);
        struct types_ty_list params = {};
        EACH (param, t->action.value)
            PUSH(&params, types_shapes_as_named_at(self, param, at));
        return (struct types_ty){.kind = TYPES_TY_ACTION, .action = {true, params}};
    }
    default:
        return types_ty_clone(t);
    }
}

// bounds.rs:215-245
static bool types_shapes_bounded_slow(const struct types_shapes *self, const struct types_ty *t,
                                      struct syntax_span span, struct type_error *error) {
    if (bounds_option_in_option(t)) {
        struct types_ty named = types_shapes_as_named_at(self, t, span);
        const struct types_ty *inner = bounds_option_in_option(&named);
        // `some(none)` alone leaves a `?`, which no declaration can write.
        struct slice remedy;
        if (inner->kind == TYPES_TY_ACTION) {
            remedy =
                format("write `option<{}>`: a record cannot hold an action, so its absence has one layer",
                       types_ty_text(inner));
        } else if (types_ty_is_complete(inner)) {
            struct slice name = types_shapes_free_name(self, TEXT("Maybe"));
            remedy = format("hold the inner option in a record field instead; declare `type {} = {{ value: "
                            "option<{}> }}` and write `{}` for the inner `option<{}>`",
                            name, types_ty_text(inner), name, types_ty_text(inner));
        } else {
            remedy = TEXT("hold the inner option in a record field instead");
        }
        return sink_err(TEXT("type-option-option"),
                        format("`{}` holds `option<{}>` directly inside an option, and `some(none)` would be "
                               "`none` on the web: {}",
                               types_ty_text(&named), types_ty_text(inner), remedy),
                        span, error);
    }
    uint32_t depth = types_shapes_depth(self, t);
    if (depth > MAX_TYPE_DEPTH)
        return sink_err(TEXT("type-too-deep"),
                        format("`{}` nests {} levels deep, and a value nests at most {}", types_ty_text(t),
                               depth, MAX_TYPE_DEPTH),
                        span, error);
    return true;
}

// bounds.rs:267-277
struct slice_set bounds_taken(const struct ast_file *file) {
    struct slice_set taken = {};
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    if (vnext) {
        EACH (vocab, vnext->enum_vocabs)
            slice_set_add(&taken, vocab->key);
    }
    struct data_decl_list decls = ast_file_data_decls(file);
    EACH (decl, decls)
        slice_set_add(&taken, decl->name);
    EACH (fn, file->fns)
        slice_set_add(&taken, fn->name);
    EACH (module, file->modules)
        slice_set_add(&taken, module->name);
    EACH (scope, file->call_scopes)
        EACH (alias, scope->value)
            slice_set_add(&taken, alias->first);
    return taken;
}

// bounds.rs:281-295
// What the innermost option directly inside an option in `t` holds, so that a record holding that
// option is itself allowed.
static const struct types_ty *bounds_option_in_option(const struct types_ty *t) {
    const struct types_ty *found = nullptr;
    for (;;) {
        if (t->kind == TYPES_TY_OPTION) {
            if (t->option->kind == TYPES_TY_OPTION)
                found = t->option->option;
            t = t->option;
        } else if (t->kind == TYPES_TY_LIST) {
            t = t->list;
        } else if (t->kind == TYPES_TY_BOUNDED_LIST) {
            t = t->bounded_list.item;
        } else {
            return found;
        }
    }
}

// The options and lists around `t`, counted, and the shape or payload enum that it holds, if any.
static bool bounds_leaf(const struct types_ty *t, uint32_t *wrappers, struct slice *held) {
    *wrappers = 0;
    for (;;) {
        if (t->kind == TYPES_TY_OPTION)
            t = t->option;
        else if (t->kind == TYPES_TY_LIST)
            t = t->list;
        else if (t->kind == TYPES_TY_BOUNDED_LIST)
            t = t->bounded_list.item;
        else
            break;
        (*wrappers)++;
    }
    if (t->kind == TYPES_TY_RECORD) {
        *held = t->record;
        return true;
    }
    if (t->kind == TYPES_TY_TAGGED_ENUM) {
        *held = t->tagged_enum;
        return true;
    }
    return false;
}

// The field types of a shape, or of every variant of a payload enum, in order. A payload enum
// shadows a shape of the same name, as the Rust map insertion does.
static struct types_ty_list bounds_field_types(const struct types_shapes *self, struct slice name) {
    struct types_ty_list fields = {};
    auto variants = slice_slice_slice_types_ty_pair_list_pair_list_map_get(self->tagged_enums, name);
    if (variants) {
        EACH (variant, *variants)
            EACH (field, variant->second)
                PUSH(&fields, field->second);
        return fields;
    }
    auto shape = slice_slice_types_ty_pair_list_map_get(self->map, name);
    if (shape) {
        EACH (field, *shape)
            PUSH(&fields, field->second);
    }
    return fields;
}

static bool bounds_free_name_taken(void *context, struct slice name) {
    return !types_shapes_is_free(context, name);
}
