// contract/cli/src/shape_schema.rs
#include "driver.h"

static void shape_schema_at_field(struct expr *e, struct slice_option field, struct slice declared,
                                  struct slice path, struct slice_ast_shape_decl_map shapes,
                                  struct slice_slice_pair_field_default_map field_defaults,
                                  struct compile_error_list *errors);

// The argument of a record literal that is named `name`, or null.
static const struct expr *shape_schema_named(struct expr_list args, struct slice name) {
    EACH (arg, args)
        if (arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, name))
            return arg->named_arg.value;
    return nullptr;
}

// An object of a JSON schema with only its `type`.
static struct json shape_schema_typed(struct slice type) {
    struct json value = json_object();
    json_set(&value, TEXT("type"), json_text(type));
    return value;
}

// Each literal tool of the `send`s of `module` in `body`, as a JSON object (`tool_inputs`).
static void shape_schema_walk(struct stmt_list body, struct slice module,
                              struct slice_ast_shape_decl_map shapes,
                              struct slice_slice_pair_field_default_map field_defaults,
                              struct json_list *out);

// shape_schema.rs:13-101
void shape_schema_tool_inputs(struct ast_file *file, struct slice_ast_shape_decl_map shapes,
                              struct slice_slice_pair_field_default_map field_defaults) {
    EACH (module, file->modules) {
        struct json sub = {};
        struct slice parse_error;
        if (!json_parse(module->substitute, &sub, &parse_error))
            sub = json_null();
        struct json handlers = json_member(&sub, TEXT("handlers"));
        struct slice handlers_text;
        if (!slice_is(module->package, "@exact/language-model") || !json_is_text(&handlers, &handlers_text)
            || !slice_is(handlers_text, "tools[].name"))
            continue;
        struct json_list inputs = {};
        EACH (component, file->components)
            EACH (action, component->actions)
                shape_schema_walk(action->body, module->name, shapes, field_defaults, &inputs);
        if (inputs.count) {
            json_set(&sub, TEXT("toolInputs"), json_array(inputs));
            module->substitute = json_print(sub);
        }
    }
}

static void shape_schema_walk(struct stmt_list body, struct slice module,
                              struct slice_ast_shape_decl_map shapes,
                              struct slice_slice_pair_field_default_map field_defaults,
                              struct json_list *out) {
    EACH (stmt, body) {
        struct expr_list args = {};
        switch (stmt->kind) {
        case STMT_SEND:
            if (!slice_equal(stmt->send.source, module))
                continue;
            args = stmt->send.args;
            break;
        case STMT_IF:
            shape_schema_walk(stmt->if_.then, module, shapes, field_defaults, out);
            shape_schema_walk(stmt->if_.otherwise, module, shapes, field_defaults, out);
            continue;
        case STMT_MATCH:
            shape_schema_walk(stmt->match.some.second, module, shapes, field_defaults, out);
            shape_schema_walk(stmt->match.none, module, shapes, field_defaults, out);
            continue;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                shape_schema_walk(arm->body, module, shapes, field_defaults, out);
            continue;
        case STMT_CALL:
            shape_schema_walk(stmt->call.body, module, shapes, field_defaults, out);
            continue;
        default:
            continue;
        }
        const struct expr *tools = shape_schema_named(args, TEXT("tools"));
        if (!tools || tools->kind != EXPR_LIST)
            continue;
        EACH (tool, tools->list.items) {
            if (tool->kind != EXPR_CALL)
                continue;
            const struct expr *tool_name = shape_schema_named(tool->call.args, TEXT("name"));
            if (!tool_name || tool_name->kind != EXPR_STR)
                continue;
            struct json input = json_null();
            const struct expr *input_name = shape_schema_named(tool->call.args, TEXT("inputSchema"));
            if (input_name && input_name->kind == EXPR_STR) {
                struct json schema_value = {};
                struct slice why;
                if (shape_schema_schema(input_name->str.text, shapes, field_defaults, &schema_value, &why))
                    input = schema_value;
            }
            struct json value = json_object();
            json_set(&value, TEXT("name"), json_text(tool_name->str.text));
            json_set(&value, TEXT("inputSchema"), input);
            bool seen = false;
            EACH (item, *out)
                if (json_equal(*item, value)) {
                    seen = true;
                    break;
                }
            if (!seen)
                PUSH(out, value);
        }
    }
}

// shape_schema.rs:104-111
bool shape_schema_schema(struct slice name, struct slice_ast_shape_decl_map shapes,
                         struct slice_slice_pair_field_default_map field_defaults, struct json *out,
                         struct slice *error) {
    struct slice_list path = {};
    return shape_schema_record(name, shapes, field_defaults, &path, out, error);
}

// shape_schema.rs:113-150
bool shape_schema_record(struct slice name, struct slice_ast_shape_decl_map shapes,
                         struct slice_slice_pair_field_default_map field_defaults, struct slice_list *path,
                         struct json *out, struct slice *error) {
    const struct ast_shape_decl *shape = slice_ast_shape_decl_map_get(shapes, name);
    if (!shape) {
        *error = format("`{}` is not one of this app's shapes", name);
        return false;
    }
    EACH (p, *path)
        if (slice_equal(*p, name)) {
            *error = format("`{}` names itself, which no schema here can hold", name);
            return false;
        }
    PUSH(path, name);
    struct json properties = json_object();
    struct json_list required = {};
    EACH (f, shape->fields) {
        const struct type_expr *ty = &f->ty;
        bool optional = f->ty.kind == TYPE_EXPR_OPTION;
        if (optional)
            ty = f->ty.option.item;
        bool has_default =
            slice_slice_pair_field_default_map_has(field_defaults, (struct slice_slice_pair){name, f->name});
        struct json schema = {};
        if (!shape_schema_of(ty, shapes, field_defaults, path, &schema, error))
            return false;
        if (optional && has_default) {
            struct json type = json_member(&schema, TEXT("type"));
            struct json pair[] = {type, json_text(TEXT("null"))};
            json_set(&schema, TEXT("type"), json_array_of(pair, 2));
            struct json *members = json_get(&schema, TEXT("enum"));
            if (members && members->kind == JSON_ARRAY)
                PUSH(&members->array, json_null());
        }
        json_set(&properties, f->name, schema);
        if (!optional && !has_default)
            PUSH(&required, json_text(f->name));
    }
    POP(path);
    struct json value = json_object();
    json_set(&value, TEXT("type"), json_text(TEXT("object")));
    json_set(&value, TEXT("properties"), properties);
    json_set(&value, TEXT("required"), json_array(required));
    *out = value;
    return true;
}

// shape_schema.rs:152-178
bool shape_schema_of(const struct type_expr *ty, struct slice_ast_shape_decl_map shapes,
                     struct slice_slice_pair_field_default_map field_defaults, struct slice_list *path,
                     struct json *out, struct slice *error) {
    switch (ty->kind) {
    case TYPE_EXPR_ENUM: {
        struct json value = shape_schema_typed(TEXT("string"));
        json_set(&value, TEXT("enum"), json_texts(ty->enum_.values));
        *out = value;
        return true;
    }
    case TYPE_EXPR_ID:
        *out = shape_schema_typed(ty->id.carrier == ID_CARRIER_STRING ? TEXT("string") : TEXT("number"));
        return true;
    case TYPE_EXPR_LIST: {
        struct json items = {};
        if (!shape_schema_of(ty->list.item, shapes, field_defaults, path, &items, error))
            return false;
        struct json value = shape_schema_typed(TEXT("array"));
        json_set(&value, TEXT("items"), items);
        *out = value;
        return true;
    }
    case TYPE_EXPR_BOUNDED_LIST: {
        struct json items = {};
        if (!shape_schema_of(ty->bounded_list.item, shapes, field_defaults, path, &items, error))
            return false;
        struct json value = shape_schema_typed(TEXT("array"));
        json_set(&value, TEXT("items"), items);
        json_set(&value, TEXT("maxItems"), json_u64(ty->bounded_list.maximum));
        *out = value;
        return true;
    }
    case TYPE_EXPR_OPTION:
        return shape_schema_of(ty->option.item, shapes, field_defaults, path, out, error);
    case TYPE_EXPR_ACTION:
        *error = TEXT("actions cannot appear in a JSON schema");
        return false;
    case TYPE_EXPR_INFER:
        *error = TEXT("inferred types cannot appear in a JSON schema");
        return false;
    case TYPE_EXPR_NAMED: {
        struct slice n = ty->named.name;
        if (slice_is(n, "string"))
            *out = shape_schema_typed(TEXT("string"));
        else if (slice_is(n, "number"))
            *out = shape_schema_typed(TEXT("number"));
        else if (slice_is(n, "bool"))
            *out = shape_schema_typed(TEXT("boolean"));
        else
            return shape_schema_record(n, shapes, field_defaults, path, out, error);
        return true;
    }
    }
    UNREACHABLE("unknown type expression in a JSON schema");
}

// shape_schema.rs:183-217
void shape_schema_rewrite(struct slice declared, struct slice_list paths,
                          struct slice_expr_pair_list *options, struct slice_ast_shape_decl_map shapes,
                          struct slice_slice_pair_field_default_map field_defaults,
                          struct compile_error_list *errors) {
    EACH (path, paths) {
        struct slice option = *path;
        struct slice_option rest = {};
        struct slice head, rest_text;
        if (slice_split_once(*path, TEXT("."), &head, &rest_text)) {
            option = head;
            rest = (struct slice_option){true, rest_text};
        }
        bool each = false;
        struct slice stripped;
        if (slice_strip_suffix(option, TEXT("[]"), &stripped)) {
            option = stripped;
            each = true;
        }
        struct slice_expr_pair *found = nullptr;
        EACH (o, *options)
            if (slice_equal(o->first, option)) {
                found = o;
                break;
            }
        if (!found)
            continue;
        struct expr *value = &found->second;
        if (each && value->kind == EXPR_LIST) {
            EACH (item, value->list.items)
                shape_schema_at_field(item, rest, declared, *path, shapes, field_defaults, errors);
        } else if (each) {
            PUSH(errors,
                 shape_schema_refusal(format("`{}`'s `{}` is a literal list, so the bake can read each `{}`",
                                             declared, option, rest.some ? rest.value : TEXT("")),
                                      expr_span(value)));
        } else {
            shape_schema_at_field(value, rest, declared, *path, shapes, field_defaults, errors);
        }
    }
}

// The shape name at `field` of `record` (a record constructor), or `record` itself when there is
// no field.
static void shape_schema_at_field(struct expr *e, struct slice_option field, struct slice declared,
                                  struct slice path, struct slice_ast_shape_decl_map shapes,
                                  struct slice_slice_pair_field_default_map field_defaults,
                                  struct compile_error_list *errors) {
    struct expr *target = e;
    if (field.some) {
        target = nullptr;
        if (e->kind == EXPR_CALL) {
            EACH (arg, e->call.args)
                if (arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, field.value)) {
                    target = arg->named_arg.value;
                    break;
                }
        } else {
            PUSH(errors,
                 shape_schema_refusal(
                     format("`{}`'s `{}` is written in a record literal the bake can read", declared, path),
                     expr_span(e)));
        }
    }
    if (!target)
        return;
    switch (target->kind) {
    case EXPR_STR: {
        struct json schema = {};
        struct slice why;
        if (shape_schema_schema(target->str.text, shapes, field_defaults, &schema, &why))
            target->str.text = json_print(schema);
        else
            PUSH(errors,
                 shape_schema_refusal(format("`{}`'s `{}`: {}", declared, path, why), target->str.span));
        return;
    }
    case EXPR_NONE:
        return;
    default:
        PUSH(errors,
             shape_schema_refusal(
                 format(
                     "`{}`'s `{}` names a shape by a literal, `\"Title\"`, so the bake can write its schema",
                     declared, path),
                 expr_span(target)));
        return;
    }
}

// shape_schema.rs:263-272
struct compile_error shape_schema_refusal(struct slice message, struct syntax_span span) {
    return (struct compile_error){
        .pass = TEXT("use"), .id = TEXT("contract-module-shape-name"), .message = message, .span = span};
}
