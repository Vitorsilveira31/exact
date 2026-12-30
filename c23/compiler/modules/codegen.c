// modules/schema/src/codegen.rs
#include "modules.h"

static struct stream_decl_ref_slice_pair_list codegen_keyed_streams(const struct module_schema *schema);
static struct slice codegen_interface_name(struct slice type_prefix, struct slice slice);
static bool codegen_check_distinct(struct slice package, struct slice what,
                                   struct slice_decl_source_pair_list entries, struct slice *error);

// codegen.rs:45-52
struct type_ref_ref_list codegen_view_types(const struct view_decl *view) {
    struct type_ref_ref_list out = {};
    EACH (prop, view->props)
        PUSH(&out, &prop->ty);
    EACH (command, view->commands) {
        EACH (arg, command->args)
            PUSH(&out, &arg->ty);
    }
    EACH (command, view->commands)
        PUSH(&out, &command->result);
    EACH (event, view->events)
        PUSH(&out, &event->payload);
    return out;
}

// codegen.rs:54-59
struct type_ref_ref_list codegen_nested(const struct type_ref *ty) {
    struct type_ref_ref_list out = {};
    const struct type_ref *t = ty;
    while (t) {
        PUSH(&out, t);
        if (t->kind == TYPE_REF_OPTION)
            t = t->option.inner;
        else if (t->kind == TYPE_REF_LIST)
            t = t->list.item;
        else
            t = nullptr;
    }
    return out;
}

// The shape a name declares. When the name is declared twice, the last declaration counts.
static const struct modules_shape_decl *codegen_shape(const struct module_schema *schema, struct slice name) {
    const struct modules_shape_decl *found = nullptr;
    EACH (shape, schema->shapes)
        if (slice_equal(shape->name, name))
            found = shape;
    return found;
}

// codegen.rs:66-116
struct reachable_types codegen_reachable_types(const struct module_schema *schema, struct slice_list slices) {
    struct type_ref_ref_list pending = {};
    EACH (op, schema->operations) {
        if (!slice_list_has(slices, op->slice))
            continue;
        EACH (arg, op->args)
            PUSH(&pending, &arg->ty);
        PUSH(&pending, &op->result);
        EACH (cb, op->callbacks) {
            EACH (arg, cb->args)
                PUSH(&pending, &arg->ty);
            PUSH(&pending, &cb->result);
        }
    }
    EACH (pv, schema->published_values)
        if (slice_list_has(slices, pv->slice))
            PUSH(&pending, &pv->ty);
    EACH (st, schema->streams)
        if (slice_list_has(slices, st->slice)) {
            EACH (arg, st->args)
                PUSH(&pending, &arg->ty);
            PUSH(&pending, &st->item);
        }
    EACH (v, schema->views)
        if (slice_list_has(slices, v->slice)) {
            struct type_ref_ref_list types = codegen_view_types(v);
            EXTEND(&pending, types);
        }
    struct reachable_types out = {};
    struct slice_set reached = {};
    while (pending.count) {
        const struct type_ref *ty = *POP(&pending);
        struct type_ref_ref_list chain = codegen_nested(ty);
        const struct type_ref *inner = *LAST(chain);
        if (inner->kind == TYPE_REF_ID) {
            slice_set_add(&out.ids, inner->id.entity);
        } else if (inner->kind == TYPE_REF_NAMED && slice_set_add(&reached, inner->named.name)) {
            const struct modules_shape_decl *shape = codegen_shape(schema, inner->named.name);
            if (shape) {
                EACH (field, shape->fields)
                    PUSH(&pending, &field->ty);
            }
        }
    }
    EACH (e, schema->enums)
        if (slice_set_has(reached, e->name))
            PUSH(&out.enums, e);
    EACH (s, schema->shapes)
        if (slice_set_has(reached, s->name))
            PUSH(&out.shapes, s);
    return out;
}

// codegen.rs:132-134
struct slice codegen_id_type(struct slice entity) {
    return format("ExactId_{}", entity);
}

// codegen.rs:177-181
struct slice codegen_args_name(const struct module_schema *schema, const struct operation_decl *op) {
    struct slice prefix = names_pascal_slug(schema->package_id);
    struct slice name = names_pascal_ident(op->name);
    return format("{}_{}Args", prefix, name);
}

// codegen.rs:185-192
// The streams that take arguments, each with the name of its Swift argument type. An operation
// can share the stream's name, and its type ends in `Args`.
static struct stream_decl_ref_slice_pair_list codegen_keyed_streams(const struct module_schema *schema) {
    struct stream_decl_ref_slice_pair_list out = {};
    struct slice prefix = names_pascal_slug(schema->package_id);
    EACH (st, schema->streams) {
        if (!st->args.count)
            continue;
        struct slice name = names_pascal_ident(st->name);
        PUSH(&out, {st, format("{}_{}StreamInput", prefix, name)});
    }
    return out;
}

// codegen.rs:194-200
struct slice codegen_callback_name(struct slice type_prefix, const struct operation_decl *op,
                                          struct slice callback) {
    return format("{}_{}_{}Callback", type_prefix, names_pascal_ident(op->name),
                  names_pascal_ident(callback));
}

// codegen.rs:202-204
static struct slice codegen_interface_name(struct slice type_prefix, struct slice slice) {
    return format("{}{}Slice", type_prefix, names_pascal_slug(slice));
}

// codegen.rs:223-240
void decl_source_put(struct builder *b, const struct decl_source *self) {
    switch (self->kind) {
    case DECL_SOURCE_ID:
        put_format(b, "Id<{}>", self->id);
        break;
    case DECL_SOURCE_ENUM:
        put_format(b, "enum `{}`", self->enum_);
        break;
    case DECL_SOURCE_SHAPE:
        put_format(b, "shape `{}`", self->shape);
        break;
    case DECL_SOURCE_OP_ARGS:
        put_format(b, "slice `{}` operation `{}` arguments", self->op_args.first, self->op_args.second);
        break;
    case DECL_SOURCE_OP_CALLBACK:
        put_format(b, "slice `{}` operation `{}` callback `{}`", self->op_callback.first,
                   self->op_callback.second, self->op_callback.third);
        break;
    case DECL_SOURCE_STREAM_ARGS:
        put_format(b, "slice `{}` stream `{}` arguments", self->stream_args.first, self->stream_args.second);
        break;
    case DECL_SOURCE_SLICE_INTERFACE:
        put_format(b, "slice `{}` interface", self->slice_interface);
        break;
    case DECL_SOURCE_SLICE_TRAIT:
        put_format(b, "slice `{}` trait", self->slice_trait);
        break;
    case DECL_SOURCE_PROVIDER:
        put_format(b, "provider of `{}`", self->provider);
        break;
    case DECL_SOURCE_VIEW:
        put_format(b, "view `{}`", self->view);
        break;
    case DECL_SOURCE_SHARED_TYPES_FILE:
        put(b, TEXT("the shared types file"));
        break;
    case DECL_SOURCE_SLICE_FILE:
        put_format(b, "slice `{}`", self->slice_file);
        break;
    }
}

// Adds a declaration with its name, as the Rust `record` closure does.
static void codegen_record(struct slice_decl_source_pair_list *entries, struct slice name,
                           struct decl_source source) {
    PUSH(entries, ((struct slice_decl_source_pair){name, source}));
}

// codegen.rs:243-266
static bool codegen_check_distinct(struct slice package, struct slice what,
                                   struct slice_decl_source_pair_list entries, struct slice *error) {
    struct slice_decl_source_pair_list first = {};
    struct slice_list clashes = {};
    EACH (entry, entries) {
        const struct decl_source *earlier = nullptr;
        EACH (seen, first)
            if (slice_equal(seen->first, entry->first)) {
                earlier = &seen->second;
                break;
            }
        if (!earlier) {
            PUSH(&first, *entry);
            continue;
        }
        struct builder clash = {};
        decl_source_put(&clash, earlier);
        put(&clash, TEXT(" and "));
        decl_source_put(&clash, &entry->second);
        put_format(&clash, " both generate {} `{}`", what, entry->first);
        PUSH(&clashes, built(&clash));
    }
    if (!clashes.count)
        return true;
    *error = format("{}: {}; rename one of each pair", package, slice_join(clashes, TEXT("; ")));
    return false;
}

// codegen.rs:275-327
bool codegen_check_declarations(const struct module_schema *schema, struct slice_list slices,
                                const struct reachable_types *types, enum codegen_language language,
                                struct slice *error) {
    struct slice prefix = names_pascal_slug(schema->package_id);
    struct slice_decl_source_pair_list entries = {};
    EACH (e, types->enums)
        codegen_record(&entries, (*e)->name, (struct decl_source){DECL_SOURCE_ENUM, .enum_ = (*e)->name});
    EACH (s, types->shapes)
        codegen_record(&entries, (*s)->name, (struct decl_source){DECL_SOURCE_SHAPE, .shape = (*s)->name});
    EACH (entity, types->ids)
        codegen_record(&entries, codegen_id_type(*entity),
                       (struct decl_source){DECL_SOURCE_ID, .id = *entity});
    if (language == CODEGEN_LANGUAGE_SWIFT) {
        struct stream_decl_ref_slice_pair_list keyed = codegen_keyed_streams(schema);
        EACH (pair, keyed) {
            if (slice_list_has(slices, pair->first->slice))
                codegen_record(&entries, pair->second,
                               (struct decl_source){DECL_SOURCE_STREAM_ARGS,
                                                    .stream_args = {pair->first->slice, pair->first->name}});
        }
    }
    EACH (slice_name, slices) {
        EACH (op, schema->operations) {
            if (!slice_equal(op->slice, *slice_name))
                continue;
            struct decl_source source = {DECL_SOURCE_OP_ARGS, .op_args = {*slice_name, op->name}};
            if (language == CODEGEN_LANGUAGE_RUST) {
                codegen_record(&entries, names_rust_args(op->name), source);
                continue;
            }
            codegen_record(&entries, codegen_args_name(schema, op), source);
            EACH (cb, op->callbacks)
                codegen_record(&entries, codegen_callback_name(prefix, op, cb->name),
                               (struct decl_source){DECL_SOURCE_OP_CALLBACK,
                                                    .op_callback = {*slice_name, op->name, cb->name}});
        }
        if (language == CODEGEN_LANGUAGE_RUST)
            codegen_record(&entries, names_rust_shim(schema, *slice_name),
                           (struct decl_source){DECL_SOURCE_SLICE_TRAIT, .slice_trait = *slice_name});
        else
            codegen_record(&entries, codegen_interface_name(prefix, *slice_name),
                           (struct decl_source){DECL_SOURCE_SLICE_INTERFACE, .slice_interface = *slice_name});
    }
    if (language == CODEGEN_LANGUAGE_SWIFT && schema->kind == MODULES_MODULE_KIND_APP_LOCAL) {
        codegen_record(&entries, names_swift_provider(prefix),
                       (struct decl_source){DECL_SOURCE_PROVIDER, .provider = schema->package_id});
        EACH (v, schema->views)
            codegen_record(&entries, names_swift_view(prefix, v->name),
                           (struct decl_source){DECL_SOURCE_VIEW, .view = v->name});
    }
    return codegen_check_distinct(schema->package_id, TEXT("the declaration"), entries, error);
}

// codegen.rs:611-618
bool codegen_has_swift_validation(const struct type_ref *ty) {
    switch (ty->kind) {
    case TYPE_REF_INT:
        return ty->int_.min.some || ty->int_.max.some;
    case TYPE_REF_FLOAT:
        return true;
    case TYPE_REF_STRING:
        return ty->string.max_bytes.some;
    default:
        return false;
    }
}

// codegen.rs:668-693
void swift_type_put(struct builder *b, const struct swift_type *self) {
    const struct type_ref *ty = self->first;
    bool ends_opt = false;
    switch (ty->kind) {
    case TYPE_REF_UNIT:
        put(b, TEXT("Void"));
        break;
    case TYPE_REF_BOOL:
        put(b, TEXT("Bool"));
        break;
    case TYPE_REF_INT:
        put(b, TEXT("Int64"));
        break;
    case TYPE_REF_FLOAT:
        put(b, TEXT("Double"));
        break;
    case TYPE_REF_ID:
        put(b, codegen_id_type(ty->id.entity));
        break;
    case TYPE_REF_STRING:
        put(b, TEXT("String"));
        break;
    case TYPE_REF_BYTES:
        put(b, TEXT("[UInt8]"));
        break;
    case TYPE_REF_OPTION:
        swift_type_put(b, &(struct swift_type){ty->option.inner, false});
        put(b, TEXT("?"));
        ends_opt = true;
        break;
    case TYPE_REF_LIST:
        put(b, TEXT("["));
        swift_type_put(b, &(struct swift_type){ty->list.item, false});
        put(b, TEXT("]"));
        break;
    case TYPE_REF_HANDLE:
        put(b, TEXT("ModuleHandleRef"));
        break;
    case TYPE_REF_NAMED:
        put(b, names_swift_type_name(ty->named.name));
        ends_opt = slice_ends(ty->named.name, TEXT("?"));
        break;
    }
    if (self->second && !ends_opt)
        put(b, TEXT("?"));
}

// codegen.rs:696-698
struct slice codegen_swift_type(const struct type_ref *ty, bool optional) {
    struct builder b = {};
    swift_type_put(&b, &(struct swift_type){ty, optional});
    return built(&b);
}
