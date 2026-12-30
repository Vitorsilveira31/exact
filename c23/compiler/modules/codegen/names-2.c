// modules/schema/src/codegen/names.rs
#include "../modules.h"

MAP(names_overload_map, struct slice, struct modules_names_scope, slice_order);

// The Rust closures `|| format!("a.{}", x)` become a context of the two values and one of these.
static struct slice names_dotted_path(void *context) {
    const struct slice_slice_pair *p = context;
    return format("{}.{}", p->first, p->second);
}

static struct slice names_view_command_path(void *context) {
    const struct slice_slice_pair *p = context;
    return format("views.{}.commands.{}", p->first, p->second);
}

static struct slice names_view_event_path(void *context) {
    const struct slice_slice_pair *p = context;
    return format("views.{}.events.{}", p->first, p->second);
}

static struct slice names_enum_member_path(void *context) {
    const struct slice_slice_pair *p = context;
    return format("enums.{}.{}", p->first, p->second);
}

struct names_field_path {
    struct slice (*path)(void *context, struct slice name);
    void *context;
    struct slice name;
};

static struct slice names_field_path_text(void *context) {
    const struct names_field_path *p = context;
    return p->path(p->context, p->name);
}

static struct names_position names_at(enum names_position_kind kind) {
    return (struct names_position){.kind = kind};
}

static bool names_same_position(struct names_position a, struct names_position b) {
    return a.kind == b.kind && (a.kind != NAMES_POSITION_EFFECT || a.effect == b.effect);
}

static void names_include(struct names_position_list *scopes, struct names_position at) {
    EACH (scope, *scopes)
        if (names_same_position(*scope, at))
            return;
    PUSH(scopes, at);
}

static bool names_has_float(const struct type_ref *ty) {
    struct type_ref_ref_list types = codegen_nested(ty);
    EACH (t, types)
        if ((*t)->kind == TYPE_REF_FLOAT)
            return true;
    return false;
}

// A `_` followed by letters, digits and `_`, with at least one letter or digit.
static bool names_prefixed_ident(struct slice name) {
    if (!slice_starts(name, TEXT("_")))
        return false;
    bool alphanumeric = false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint32_t c = name.at[i];
        if (is_ascii_alphanumeric(c))
            alphanumeric = true;
        else if (c != '_')
            return false;
    }
    return alphanumeric;
}

static void names_include_nested(struct names_position_list *scopes, const struct type_ref *ty) {
    struct type_ref_ref_list types = codegen_nested(ty);
    EACH (t, types) {
        switch ((*t)->kind) {
        case TYPE_REF_OPTION:
            names_include(scopes, names_at(NAMES_POSITION_OPTIONAL_TYPE));
            break;
        case TYPE_REF_LIST:
            names_include(scopes, names_at(NAMES_POSITION_LIST_TYPE));
            break;
        case TYPE_REF_BYTES:
            names_include(scopes, names_at(NAMES_POSITION_BYTES_TYPE));
            break;
        case TYPE_REF_HANDLE:
            names_include(scopes, names_at(NAMES_POSITION_HANDLE_TYPE));
            break;
        case TYPE_REF_FLOAT:
            names_include(scopes, names_at(NAMES_POSITION_NUMBER_TYPE));
            break;
        default:
            break;
        }
    }
}

static struct type_ref_ref_list names_results_of(const struct module_schema *schema);

// names.rs:364-391
void modules_names_scope_add(struct modules_names_scope *self, const struct names_host *host,
                             struct slice name, struct slice ident, struct slice (*path)(void *context),
                             void *context, struct schema_error_list *errors) {
    struct slice_slice_pair key = {host->language, ident};
    bool fresh;
    struct slice *first = slice_slice_pair_slice_map_entry(&self->value, key, &fresh);
    if (fresh) {
        *first = name;
        return;
    }
    PUSH(errors, (struct schema_error){
                     TEXT("module.schema.collision"),
                     path(context),
                     format("`{}` and `{}` both generate the {} identifier `{}`", *first, name,
                            host->language, key.second),
                     format("rename `{}` to a distinct name such as `{}Value`", name, name),
                 });
}

// names.rs:394-461
struct names_position_list names_type_scopes(const struct module_schema *schema) {
    struct names_position_list scopes = {};
    if (!schema->shapes.count && !schema->enums.count)
        return scopes;
    PUSH(&scopes, names_at(NAMES_POSITION_TYPE));
    if (schema->enums.count)
        names_include(&scopes, names_at(NAMES_POSITION_ENUM_PROTOCOL));
    if (schema->views.count)
        names_include(&scopes, names_at(NAMES_POSITION_VIEW_BASE));
    EACH (stream, schema->streams) {
        names_include(&scopes, names_at(NAMES_POSITION_STREAM_LOOP));
        if (stream->contract.kind != STREAM_CONTRACT_LATEST_VALUE)
            names_include(&scopes, names_at(NAMES_POSITION_STREAM_SOURCE));
    }
    bool main = false;
    EACH (op, schema->operations)
        if (op->affinity == EXECUTION_AFFINITY_MAIN)
            main = true;
    if (main) {
        enum linux_access access;
        struct slice error;
        if (linux_access(schema, &access, &error)) {
            names_include(&scopes, names_at(NAMES_POSITION_PRESENTATION));
            names_include(&scopes, (struct names_position){.kind = NAMES_POSITION_EFFECT, .effect = access});
        }
    }
    bool number = false;
    EACH (value, schema->published_values)
        if (names_has_float(&value->ty))
            number = true;
    EACH (stream, schema->streams)
        if (names_has_float(&stream->item))
            number = true;
    EACH (view, schema->views) {
        struct type_ref_ref_list types = codegen_view_types(view);
        EACH (ty, types)
            if (names_has_float(*ty))
                number = true;
    }
    if (number)
        names_include(&scopes, names_at(NAMES_POSITION_NUMBER_TYPE));
    bool optional = false;
    EACH (shape, schema->shapes)
        EACH (f, shape->fields)
            if (f->optional)
                optional = true;
    EACH (op, schema->operations)
        EACH (f, op->args)
            if (f->optional)
                optional = true;
    EACH (stream, schema->streams)
        EACH (f, stream->args)
            if (f->optional)
                optional = true;
    if (optional)
        names_include(&scopes, names_at(NAMES_POSITION_OPTIONAL_TYPE));
    EACH (shape, schema->shapes)
        EACH (f, shape->fields)
            names_include_nested(&scopes, &f->ty);
    EACH (op, schema->operations)
        EACH (f, op->args)
            names_include_nested(&scopes, &f->ty);
    EACH (stream, schema->streams)
        EACH (f, stream->args)
            names_include_nested(&scopes, &f->ty);
    struct type_ref_ref_list results = names_results_of(schema);
    EACH (result, results)
        names_include_nested(&scopes, *result);
    return scopes;
}

// names.rs:464-468
static struct type_ref_ref_list names_results_of(const struct module_schema *schema) {
    struct type_ref_ref_list out = {};
    EACH (op, schema->operations)
        PUSH(&out, &op->result);
    EACH (view, schema->views)
        EACH (command, view->commands)
            PUSH(&out, &command->result);
    return out;
}

struct type_ref_ref_list names_results(const struct module_schema *schema) {
    return names_results_of(schema);
}

static const char *names_language_debug(enum codegen_language language) {
    switch (language) {
    case CODEGEN_LANGUAGE_SWIFT:
        return "Swift";
    case CODEGEN_LANGUAGE_KOTLIN:
        return "Kotlin";
    case CODEGEN_LANGUAGE_RUST:
        return "Rust";
    }
    UNREACHABLE("codegen language");
}

static void names_declarations(const struct module_schema *schema, enum codegen_language language,
                               struct slice_list slices, struct schema_error_list *errors) {
    struct reachable_types types = codegen_reachable_types(schema, slices);
    struct slice message;
    if (!codegen_check_declarations(schema, slices, &types, language, &message))
        PUSH(errors, (struct schema_error){
                         TEXT("module.schema.collision"),
                         schema->package_id,
                         format("{} {}", names_language_debug(language), message),
                         TEXT("rename one declaration in each pair"),
                     });
}

// names.rs:470-536
void names_bindings(const struct module_schema *schema, struct schema_error_list *errors) {
    struct slice_list slices = {};
    EACH (slice, schema->slices)
        PUSH(&slices, slice->name);
    names_declarations(schema, CODEGEN_LANGUAGE_SWIFT, slices, errors);
    EACH (name, slices) {
        names_declarations(schema, CODEGEN_LANGUAGE_RUST, LIST_OF(struct slice_list, *name), errors);
        struct modules_names_scope methods = {};
        EACH (op, schema->operations) {
            if (!slice_equal(op->slice, *name))
                continue;
            struct slice_slice_pair path = {TEXT("operations"), op->name};
            names_check(op->name, names_at(NAMES_POSITION_OPERATION), names_dotted_path, &path, errors);
            names_check(op->name, names_at(NAMES_POSITION_METHOD), names_dotted_path, &path, errors);
            modules_names_scope_add(&methods, &RUST, op->name, names_snake_ident(op->name), names_dotted_path,
                                    &path, errors);
        }
    }
    struct type_ref_ref_list results = names_results_of(schema);
    EACH (result, results) {
        if ((*result)->kind != TYPE_REF_NAMED)
            continue;
        struct slice name = (*result)->named.name;
        bool shape = false;
        EACH (decl, schema->shapes)
            if (slice_equal(decl->name, name))
                shape = true;
        if (shape) {
            struct slice_slice_pair path = {TEXT("shapes"), name};
            names_check(name, names_at(NAMES_POSITION_RECORD_RESULT), names_dotted_path, &path, errors);
        }
    }
    EACH (view, schema->views) {
        struct modules_names_scope commands = {};
        struct modules_names_scope events = {};
        struct names_overload_map overloads = {};
        EACH (command, view->commands) {
            struct slice_slice_pair path = {view->name, command->name};
            modules_names_scope_add(&commands, &RUST, command->name, names_rust_command(command->name),
                                    names_view_command_path, &path, errors);
        }
        EACH (event, view->events) {
            struct slice_slice_pair path = {view->name, event->name};
            struct modules_names_scope *methods =
                names_overload_map_entry(&overloads, codegen_swift_type(&event->payload, false), nullptr);
            modules_names_scope_add(methods, &NAMES_SWIFT, event->name, names_swift_event(event->name),
                                    names_view_event_path, &path, errors);
            modules_names_scope_add(&events, &RUST, event->name, names_rust_event(event->name),
                                    names_view_event_path, &path, errors);
        }
        struct type_ref_ref_list types = codegen_view_types(view);
        EACH (ty, types) {
            struct type_ref_ref_list nested = codegen_nested(*ty);
            const struct type_ref **last = LAST(nested);
            if (!last || (*last)->kind != TYPE_REF_NAMED)
                continue;
            struct slice name = (*last)->named.name;
            bool is_enum = false;
            EACH (e, schema->enums)
                if (slice_equal(e->name, name))
                    is_enum = true;
            struct slice group = is_enum ? TEXT("enums") : TEXT("shapes");
            struct slice_slice_pair path = {group, name};
            names_check(name, names_at(NAMES_POSITION_VIEW_TYPE), names_dotted_path, &path, errors);
            if (view->commands.count)
                names_check(name, names_at(NAMES_POSITION_COMMAND_TYPE), names_dotted_path, &path, errors);
        }
    }
}

// names.rs:538-576
void names_fields(struct field_decl_list fields, struct names_position at, struct slice_set known,
                  struct slice (*path)(void *context, struct slice), void *context,
                  struct schema_error_list *errors) {
    struct modules_names_scope seen = {};
    bool validates = false;
    if (at.kind == NAMES_POSITION_ARGUMENT)
        EACH (field, fields)
            if (codegen_has_swift_validation(&field->ty))
                validates = true;
    EACH (field, fields) {
        struct slice name = field->name;
        struct names_field_path field_path = {path, context, name};
        bool prefixed = at.kind != NAMES_POSITION_FIELD && names_prefixed_ident(name);
        if (!modules_is_ident(name) && !prefixed)
            PUSH(errors, (struct schema_error){
                             TEXT("module.schema.field"),
                             names_field_path_text(&field_path),
                             format("`{}` must be a distinct field identifier on every host", name),
                             TEXT("use a distinct name starting with an ASCII letter, such as `itemValue`"),
                         });
        if (fields.count > 1)
            modules_names_scope_add(&seen, &RUST, name, names_snake_ident(name), names_field_path_text,
                                    &field_path, errors);
        // A stored property's type can be hidden by synthesized CodingKeys.
        struct type_ref_ref_list nested = codegen_nested(&field->ty);
        const struct type_ref **last = LAST(nested);
        if (last && (*last)->kind == TYPE_REF_NAMED)
            names_check((*last)->named.name, names_at(NAMES_POSITION_FIELD), names_field_path_text,
                        &field_path, errors);
        if (validates)
            names_check(name, names_at(NAMES_POSITION_VALIDATION), names_field_path_text, &field_path,
                        errors);
        names_check(name, at, names_field_path_text, &field_path, errors);
        modules_validate_type_ref(&field->ty, known, names_field_path_text, &field_path, errors);
    }
}

// names.rs:578-597
void names_variants(const struct modules_enum_decl *e, struct schema_error_list *errors) {
    struct modules_names_scope seen = {};
    EACH (name, e->members) {
        struct slice swift = names_swift_case(*name);
        struct slice kotlin = names_kotlin_case(*name);
        struct slice_slice_pair path = {e->name, *name};
        names_check(*name, names_at(NAMES_POSITION_CASE), names_enum_member_path, &path, errors);
        if (!modules_is_ident(swift) || !modules_is_ident(kotlin))
            PUSH(errors, (struct schema_error){
                             TEXT("module.schema.enum-member"),
                             names_enum_member_path(&path),
                             TEXT("enum members must generate distinct identifiers on every host"),
                             TEXT("use a distinct name such as `ready` or `in-progress`"),
                         });
        modules_names_scope_add(&seen, &NAMES_SWIFT, *name, swift, names_enum_member_path, &path, errors);
        modules_names_scope_add(&seen, &KOTLIN, *name, kotlin, names_enum_member_path, &path, errors);
        modules_names_scope_add(&seen, &RUST, *name, names_rust_case(*name), names_enum_member_path, &path,
                                errors);
    }
}
