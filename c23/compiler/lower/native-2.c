// contract/lower/src/native.rs
#include "lower.h"

MAP(native_attr_map, struct slice, const struct ast_attr *, slice_order);

// A view command's walk: nodes still to look at, and whether they sit in a repeated region.
struct command_walk {
    struct ast_node_list nodes;
    bool repeated;
};
LIST(command_walks, struct command_walk);

// Whether a module prop of this type is a scalar; a local view also takes a string id.
static bool bindings_scalar(const struct types_ty *t, bool local) {
    return t->kind == TYPES_TY_STRING || t->kind == TYPES_TY_ENUM || t->kind == TYPES_TY_NUMBER
           || t->kind == TYPES_TY_BOOL || t->kind == TYPES_TY_UNKNOWN
           || (local && t->kind == TYPES_TY_ID && t->id.carrier == ID_CARRIER_STRING);
}

// serde_json's `as_f64` for any number.
static double bindings_number(const struct json *v) {
    switch (v->kind) {
    case JSON_UNSIGNED:
        return (double)v->whole;
    case JSON_SIGNED:
        return (double)v->negative;
    default:
        return v->number;
    }
}

// Whether an attribute of `attrs` has the name `name`.
static bool command_has_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// Whether `attrs` gives the literal id `id`.
static bool command_names_id(struct ast_attr_list attrs, struct slice id) {
    EACH (a, attrs)
        if (slice_is(a->name, "id") && a->value.kind == EXPR_STR && slice_equal(a->value.str.text, id))
            return true;
    return false;
}

// native.rs:296-449
bool lower_lowerer_native_bindings(struct lower_lowerer *self, struct slice tag,
                                   struct ast_attr_ref_list leftovers, const struct types_scope *scope,
                                   uint16_t locals, struct bindings_row_list *bindings,
                                   struct event_kind_u32_plan_code_list_triple_list *handlers,
                                   struct lower_error *error) {
    struct plan_value tag_value = plan_value_str(tag);
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME,
                                  plan_builder_constant(&self->b, &tag_value), IMPLIED));
    struct declared_view_option declared = native_typed_declared(&self->cx, tag);
    bool is_package_view = declared.some;
    struct declared_view view = declared.some ? declared.value : (struct declared_view){};
    bool local = slice_starts(view.extension, TEXT("local/"));
    struct native_attr_map keyed = {};
    EACH (ap, leftovers) {
        const struct ast_attr *a = *ap;
        struct slice_list *args = view.events ? slice_slice_list_map_get(*view.events, a->name) : nullptr;
        if (args) {
            struct event_kind_u32_plan_code_list_triple handler;
            if (!lower_lowerer_view_event(self, tag, *args, local, a, scope, locals, &handler, error))
                return false;
            PUSH(handlers, handler);
        } else if (is_package_view && !slice_equal(a->name, VIEW_ADDRESS)
                   && !slice_slice_map_has(view.props, a->name)) {
            return error_err(
                TEXT("lower-native-attr"),
                format("`{}` on `{}` is not declared by its package as a prop or event", a->name, tag),
                a->span, error);
        } else {
            native_attr_map_put(&keyed, a->name, a);
        }
    }
    struct syntax_span at = leftovers.count ? leftovers.at[0]->span : (struct syntax_span){};
    EACH (name, view.required) {
        if (!native_attr_map_has(keyed, *name))
            return error_err(TEXT("contract-view-prop"), format("`{}` requires the prop `{}`", tag, *name),
                             at, error);
    }
    struct ast_attr_list defaults = {};
    struct slice_json_map *members = json_is_object(&view.defaults);
    if (members)
        EACH (member, *members) {
            struct slice name = member->key;
            const struct slice *decl = slice_slice_map_get(view.props, name);
            struct slice_option id = decl ? native_view_id_entity(*decl) : (struct slice_option){};
            struct expr value;
            if (member->value.kind == JSON_STRING) {
                struct slice text = member->value.string;
                if (id.some)
                    value = (struct expr){EXPR_PARSE_ID,
                                          .parse_id = {id.value, ID_CARRIER_STRING,
                                                       BOX((struct expr){EXPR_STR, .str = {text, at}}), at}};
                else
                    value = (struct expr){EXPR_STR, .str = {text, at}};
            } else if (!id.some && member->value.kind == JSON_BOOL) {
                value = (struct expr){EXPR_BOOL, .bool_ = {member->value.boolean, at}};
            } else if (!id.some
                       && (member->value.kind == JSON_UNSIGNED || member->value.kind == JSON_SIGNED
                           || member->value.kind == JSON_DOUBLE)) {
                value = (struct expr){EXPR_NUMBER, .number = {bindings_number(&member->value), at}};
            } else if (!id.some && member->value.kind == JSON_NULL) {
                continue;
            } else {
                return error_err(TEXT("contract-view-prop"),
                                 format("Invalid default for `{}` prop `{}`", tag, name), at, error);
            }
            struct ast_attr attr = {.name = name, .value = value, .written = false, .span = at};
            PUSH(&defaults, attr);
        }
    EACH (a, defaults) {
        bool fresh;
        const struct ast_attr **slot = native_attr_map_entry(&keyed, a->name, &fresh);
        if (fresh)
            *slot = a;
    }
    struct asm_ body = asm__new();
    uint16_t depth = locals;
    EACH (e, keyed) {
        const struct ast_attr *a = e->value;
        struct types_ty ty;
        struct slice_syntax_span_pair probe_error;
        if (!types_scope_probe(scope, &a->value, &self->types->shapes, &ty, &probe_error))
            ty = (struct types_ty){TYPES_TY_UNKNOWN};
        const struct slice *decl = slice_slice_map_get(view.props, e->key);
        if (decl && !native_typed_accepts_prop(*decl, &a->value, &ty, scope, &self->types->shapes))
            return error_err(TEXT("contract-view-prop"),
                             format("`{}` on `{}` is `{}`, as its package declares it, not `{}`", e->key, tag,
                                    *decl, types_ty_text(&ty)),
                             a->span, error);
        const struct types_ty *inner = ty.kind == TYPES_TY_OPTION ? ty.option : &ty;
        // A record or list prop a package declares travels as its JSON.
        struct json_option schema = {};
        if (!bindings_scalar(inner, local) && slice_slice_map_has(view.props, e->key))
            schema = lower_lowerer_prop_schema(self, inner, 0);
        asm__str(&body, plan_builder_str(&self->b, e->key));
        if (schema.some) {
            asm__str(&body, plan_builder_str(&self->b, json_print(schema.value)));
            asm__list(&body, 2);
        }
        struct types_ty compiled;
        if (!expr_compile(self, &body, &a->value, scope, &depth, &compiled, error))
            return false;
        bool admitted = schema.some
                        || (compiled.kind == TYPES_TY_OPTION ? bindings_scalar(compiled.option, local)
                                                             : bindings_scalar(&compiled, local));
        if (!admitted)
            return error_err(
                TEXT("lower-native-prop"),
                format("`{}` on `{}` is a module prop: a string, number or bool, or an option of one, or a "
                       "record or list its package declares",
                       e->key, tag),
                a->span, error);
    }
    at = keyed.count ? keyed.at[keyed.count - 1].value->span : (struct syntax_span){};
    uint32_t members_count;
    if (!expr_members(keyed.count, at, &members_count, error))
        return false;
    asm__native_props(&body, members_count);
    bool written = false;
    EACH (ap, leftovers)
        if ((*ap)->written)
            written = true;
    PUSH(bindings,
         lower_prop_row(GENERATED_PROP_ID_NATIVE_VIEW_PROPS, plan_builder_code(&self->b, body), written));
    return true;
}

// native.rs:459-467
bool native_names_tokens_outside_views(const struct ast_file *file, const struct component_types *root) {
    if (file->design.some && file->design.value.bindable)
        return true;
    EACH (d, file->package_designs)
        if (d->bindable)
            return true;
    EACH (s, root->sources)
        if (!sources_host_owned_source(s->key))
            return true;
    return native_module_tags(file).count != 0;
}

// native.rs:470-475
bool native_is_command(const struct plan *plan, struct slice name) {
    if (!slice_starts(name, TEXT("@local/")))
        return false;
    const struct modules_row *module = plan_module_named(plan, name);
    return module && slice_contains(plan_str(plan, module->declared), TEXT("."));
}

// native.rs:480-561
bool native_check_command(const struct plan *plan, struct ast_node_list view, struct slice name,
                          struct expr_list args, struct syntax_span span, struct lower_error *error) {
    const struct modules_row *module = plan_module_named(plan, name);
    if (!module)
        return error_err(TEXT("contract-view-command"), TEXT("Missing view command declaration"), span,
                         error);
    struct json sub = {};
    struct slice parse_error;
    if (!json_parse(plan_str(plan, module->substitute), &sub, &parse_error))
        sub = (struct json){};
    struct json command = json_member(&sub, TEXT("viewCommand"));
    struct json tag_value = json_member(&command, TEXT("tag"));
    struct slice tag;
    if (!json_is_text(&tag_value, &tag))
        return error_err(TEXT("contract-view-command"), TEXT("Missing view command target"), span, error);
    const struct expr *target = nullptr;
    if (args.count == 1 && args.at[0].kind == EXPR_CALL) {
        EACH (arg, args.at[0].call.args) {
            if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "target")) {
                target = arg->named_arg.value;
                break;
            }
        }
    }
    if (target && view_targets_is_view_address(target))
        return true;
    if (!target || target->kind != EXPR_STR || !target->str.text.length)
        return error_err(TEXT("contract-view-command"), TEXT("Give the view command a literal target id"),
                         span, error);
    struct slice id = target->str.text;
    struct command_walks stack = {};
    PUSH(&stack, ((struct command_walk){view, false}));
    bool found = false;
    while (stack.count) {
        struct command_walk walk = *POP(&stack);
        EACH (node, walk.nodes) {
            if (node->kind == AST_NODE_ELEMENT && command_names_id(node->element.attrs, id)
                && !command_has_attr(node->element.attrs, VIEW_ADDRESS)) {
                if (found || !slice_equal(node->element.tag, tag) || walk.repeated)
                    return error_err(
                        TEXT("contract-view-command"),
                        format("`{}` must identify exactly one `{}`. Declare the action in the component "
                               "that has the view, and place the view there once, outside any `for`",
                               id, tag),
                        span, error);
                found = true;
            }
            bool repeated = walk.repeated || (node->kind == AST_NODE_EACH && !ast_node_is_keyed_use(node));
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                PUSH(&stack, ((struct command_walk){*list, repeated}));
        }
    }
    if (!found)
        return error_err(TEXT("contract-view-command"), format("No `{}` has id `{}`", tag, id), span, error);
    return true;
}
