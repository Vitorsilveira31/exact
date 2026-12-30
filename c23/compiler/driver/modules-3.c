// contract/cli/src/modules.rs
#include "driver.h"

static const struct slice RESERVED_STATES_1[] = {
    TEXT("slots"),
    TEXT("derives"),
    TEXT("resources"),
    TEXT("mutationFailures"),
    TEXT("mutationRequests"),
    TEXT("device"),
    TEXT("writes"),
    TEXT("failed"),
    TEXT("pending"),
    TEXT("streams"),
    TEXT("watches"),
    TEXT("faults"),
    TEXT("background"),
    TEXT("tasks"),
    TEXT("queued"),
    TEXT("sounds"),
    TEXT("transport"),
    TEXT("midi"),
    TEXT("extensions"),
    TEXT("wakelock"),
    TEXT("orientationlock"),
    TEXT("head"),
    TEXT("focus"),
    TEXT("language"),
    TEXT("storage"),
    TEXT("keyboard"),
    TEXT("navigation"),
    TEXT("media"),
    TEXT("mediaSession"),
    TEXT("window"),
    TEXT("canvas"),
    TEXT("surfaceRefusals"),
    TEXT("reorder"),
    TEXT("scrollIntoView"),
    TEXT("presence"),
    TEXT("hatches"),
    TEXT("store"),
    TEXT("delivery"),
    TEXT("logic"),
    TEXT("collections"),
    TEXT("clock"),
    TEXT("wake"),
    TEXT("epoch"),
    TEXT("incarnation"),
    TEXT("error"),
};
static const struct slice_list RESERVED_STATES = {(void *)RESERVED_STATES_1, 45, 0};

static struct type_expr_option modules_typed_answer(const struct module_decl *m, struct expr_list args);
struct compile_error modules_error(struct slice id, struct slice message, struct syntax_span span);
struct slice modules_list(struct slice_list names);
bool modules_same(const struct type_expr *a, const struct type_expr *b);
struct slice modules_written(const struct type_expr *t);

// Collections of this file: the values `declare` collects per module name, and the
// options it has seen for one module.
struct modules_found {
    struct slice option;
    struct json value;
    struct syntax_span at;
};
LIST(modules_found_list, struct modules_found);
MAP(modules_found_map, struct slice, struct modules_found_list, slice_order);

struct modules_defined {
    struct slice option, id;
    struct json record;
};
LIST(modules_defined_list, struct modules_defined);

MAP(modules_owner_map, struct slice, struct slice, slice_order);

struct modules_declare_calls {
    struct slice_module_decl_map modules;
    struct modules_found_map *found;
};

// serde_json::from_str(text).unwrap_or_default()
static struct json modules_substitute(struct slice text) {
    struct json value = {};
    struct slice error = {};
    return json_parse(text, &value, &error) ? value : (struct json){};
}

static struct json_option modules_some(struct json value) {
    return (struct json_option){true, value};
}

// The elements of a JSON array, or none for another kind.
static struct json_list modules_array(const struct json *x) {
    struct json_list *items = json_is_array(x);
    return items ? *items : (struct json_list){};
}

static bool modules_list_has(struct json_list list, struct json value) {
    EACH (x, list)
        if (json_equal(*x, value))
            return true;
    return false;
}

// Rust's `{:?}` of a string.
static struct slice modules_debug(struct slice text) {
    struct builder b = {};
    put_text_debug(&b, text);
    return built(&b);
}

// A value written out as JSON: a literal, `some` of one or `none`, a record of them, or a list of these.
// modules.rs:830-851
struct json_option modules_written_out(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        return modules_some(json_text(value->str.text));
    case EXPR_NUMBER:
        return modules_some(json_f64(value->number.value));
    case EXPR_BOOL:
        return modules_some(json_bool(value->bool_.value));
    case EXPR_NONE:
        return modules_some(json_null());
    case EXPR_SOME:
        return modules_written_out(value->some.value);
    case EXPR_LIST: {
        struct json_list items = {};
        EACH (item, value->list.items) {
            struct json_option written = modules_written_out(item);
            if (!written.some)
                return (struct json_option){};
            PUSH(&items, written.value);
        }
        return modules_some(json_array(items));
    }
    case EXPR_CALL: {
        if (!value->call.args.count)
            return (struct json_option){};
        struct json object = json_object();
        EACH (arg, value->call.args) {
            if (arg->kind != EXPR_NAMED_ARG)
                return (struct json_option){};
            struct json_option written = modules_written_out(arg->named_arg.value);
            if (!written.some)
                return (struct json_option){};
            json_set(&object, arg->named_arg.name, written.value);
        }
        return modules_some(object);
    }
    default:
        return (struct json_option){};
    }
}

static void modules_walk_calls(struct stmt_list body,
                               void (*visit)(void *context, struct slice, struct expr_list), void *context) {
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_COMMAND:
            visit(context, stmt->command.name, stmt->command.args);
            break;
        case STMT_SEND:
            visit(context, stmt->send.source, stmt->send.args);
            break;
        case STMT_IF:
            modules_walk_calls(stmt->if_.then, visit, context);
            modules_walk_calls(stmt->if_.otherwise, visit, context);
            break;
        case STMT_MATCH:
            modules_walk_calls(stmt->match.some.second, visit, context);
            modules_walk_calls(stmt->match.none, visit, context);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                modules_walk_calls(arm->body, visit, context);
            break;
        case STMT_CALL:
            modules_walk_calls(stmt->call.body, visit, context);
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// Visit the name and the arguments of each call in the actions of `file`.
// modules.rs:854-887
void modules_calls(const struct ast_file *file, void (*visit)(void *context, struct slice, struct expr_list),
                   void *context) {
    EACH (c, file->components)
        EACH (action, c->actions)
            modules_walk_calls(action->body, visit, context);
}

static void modules_declare_visit(void *context, struct slice name, struct expr_list args) {
    struct modules_declare_calls *c = context;
    const struct module_decl *m = slice_module_decl_map_get(c->modules, name);
    if (!m)
        return;
    struct json sub = modules_substitute(m->substitute);
    struct json declares = json_member(&sub, TEXT("declares"));
    struct slice_json_map *declared = json_is_object(&declares);
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        struct slice option = arg->named_arg.name;
        if (local_records_presence(m->package, option)) {
            struct modules_found found = {option, json_bool(true), arg->named_arg.span};
            PUSH(modules_found_map_entry(c->found, m->name, nullptr), found);
        } else if (declared && slice_json_map_has(*declared, option)) {
            struct json_option written = modules_written_out(arg->named_arg.value);
            if (written.some) {
                struct modules_found found = {option, written.value, arg->named_arg.span};
                PUSH(modules_found_map_entry(c->found, m->name, nullptr), found);
            }
        }
    }
}

static struct modules_defined *modules_defined_find(struct modules_defined_list defined, struct slice option,
                                                    struct slice id) {
    EACH (d, defined)
        if (slice_equal(d->option, option) && slice_equal(d->id, id))
            return d;
    return nullptr;
}

// Whether a notification action name is empty or holds `,` or `=`.
static bool modules_action_name_bad(struct slice name) {
    if (!name.length)
        return true;
    for (uint32_t i = 0; i < name.length; i++)
        if (name.at[i] == ',' || name.at[i] == '=')
            return true;
    return false;
}

// The app's declarations (LLP 1133.004 stage 2): every value written for an option that `declares`,
// kept on the name's row as `"declared": {option: [value, …]}`.
// modules.rs:895-984
void modules_declare(struct ast_file *file, struct slice_module_decl_map modules,
                     struct compile_error_list *errors) {
    struct modules_found_map found = {};
    struct modules_declare_calls calls_context = {modules, &found};
    modules_calls(file, modules_declare_visit, &calls_context);
    EACH (entry, found) {
        const struct module_decl *m = slice_module_decl_map_get(modules, entry->key);
        struct json sub = modules_substitute(m->substitute);
        struct json declares = json_member(&sub, TEXT("declares"));
        struct json declared = json_object();
        struct modules_defined_list defined = {};
        EACH (found_value, entry->value) {
            struct slice option = found_value->option;
            struct json option_key = json_member(&declares, option);
            struct slice key = {};
            json_is_text(&option_key, &key);
            if (slice_is(m->package, "@exact/notifications") && slice_is(option, "actions")) {
                struct json_list actions = modules_array(&found_value->value);
                // UNNotificationCategory supports four actions; banners show the first two.
                // https://developer.apple.com/documentation/usernotifications/unnotificationcategory/actions
                if (actions.count > 4)
                    PUSH(errors, modules_error(TEXT("contract-module-declared"),
                                               TEXT("a notification declares at most four actions"),
                                               found_value->at));
                struct slice_set names = {};
                EACH (action, actions) {
                    struct json action_name = json_member(action, TEXT("action"));
                    struct slice name = {};
                    if (json_is_text(&action_name, &name)
                        && (modules_action_name_bad(name) || !slice_set_add(&names, name)))
                        PUSH(errors,
                             modules_error(TEXT("contract-module-declared"),
                                           TEXT("notification action names must be nonempty, contain "
                                                "neither `,` nor `=`, and be unique within their list"),
                                           found_value->at));
                }
            }
            EACH (record, modules_array(&found_value->value)) {
                struct json record_id = json_member(record, key);
                struct slice id = {};
                if (!json_is_text(&record_id, &id))
                    continue;
                struct modules_defined *before = modules_defined_find(defined, option, id);
                if (!before) {
                    struct modules_defined added = {option, id, json_clone(*record)};
                    PUSH(&defined, added);
                } else if (!json_equal(before->record, *record)) {
                    PUSH(errors,
                         modules_error(TEXT("contract-module-declared"),
                                       format("`{}`'s `{}` declares `{}` twice, differently: an {} means "
                                              "one thing in the app, so write it the same way each time: "
                                              "first {}, here {}",
                                              m->declared, option, id, key, json_print(before->record),
                                              json_print(*record)),
                                       found_value->at));
                }
            }
            if (!json_get(&declared, option))
                json_set(&declared, option, json_array((struct json_list){}));
            struct json_list *list = json_is_array(json_get(&declared, option));
            if (found_value->value.kind != JSON_NULL && !modules_list_has(*list, found_value->value))
                PUSH(list, found_value->value);
        }
        EACH (decl, file->modules) {
            if (!slice_equal(decl->name, entry->key))
                continue;
            struct json decl_sub = modules_substitute(decl->substitute);
            json_set(&decl_sub, TEXT("declared"), json_clone(declared));
            decl->substitute = json_print(decl_sub);
        }
    }
}

// A handler named by anything but a string literal (LLP 1133.034 D5): the runner admits the module's
// call back by the name the call wrote.
// modules.rs:988-1001
struct compile_error_option modules_handler(const struct module_decl *m, struct slice option,
                                            const struct expr *value) {
    struct json sub = modules_substitute(m->substitute);
    struct json handler_options = json_member(&sub, TEXT("handlerOptions"));
    bool named = false;
    EACH (o, modules_array(&handler_options)) {
        struct slice text = {};
        if (json_is_text(o, &text) && slice_equal(text, option)) {
            named = true;
            break;
        }
    }
    if (!named || value->kind == EXPR_STR)
        return (struct compile_error_option){};
    return (struct compile_error_option){
        true,
        modules_error(TEXT("contract-module-literal"),
                      format("`{}`'s `{}` names a function of the data module's `tools` by a string literal, "
                             "`{}=\"placeOrder\"`",
                             m->declared, option, option),
                      expr_span(value)),
    };
}

static void modules_walk_surfaces(struct ast_node_list nodes, struct slice_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            EACH (a, node->element.attrs)
                if (slice_is(node->element.tag, "canvas") && slice_is(a->name, "surface")
                    && a->value.kind == EXPR_CALL)
                    PUSH(out, a->value.call.name);
            modules_walk_surfaces(node->element.children, out);
        } else {
            EACH (list, ast_node_child_lists(node))
                modules_walk_surfaces(*list, out);
        }
    }
}

// The surface names the canvases of `file` place, `canvas surface=world(…)`.
// modules.rs:1004-1038
struct slice_list modules_surfaces(const struct ast_file *file) {
    struct slice_list out = {};
    EACH (c, file->components)
        modules_walk_surfaces(c->view, &out);
    return out;
}

// A string literal outside its argument's vocabulary, refused by the name the call writes rather than
// the record it becomes.
// modules.rs:1042-1060
struct compile_error_option modules_member(struct slice name, const struct type_expr *ty,
                                           const struct expr *value) {
    const struct type_expr *t = ty->kind == TYPE_EXPR_OPTION ? ty->option.item : ty;
    if (t->kind != TYPE_EXPR_ENUM || value->kind != EXPR_STR)
        return (struct compile_error_option){};
    struct slice given = value->str.text;
    if (slice_list_has(t->enum_.values, given))
        return (struct compile_error_option){};
    return (struct compile_error_option){
        true,
        modules_error(TEXT("contract-module-argument"),
                      format("`{}` is one of {}, given `{}`", name, modules_list(t->enum_.values),
                             modules_debug(given)),
                      value->str.span),
    };
}

// A resource's or a mutation's `as shape` against what the module answers.
// modules.rs:1062-1086
void modules_check_answers(const struct module_decl *m, struct expr_list args, const struct type_expr *shape,
                           struct slice name, struct syntax_span span, struct compile_error_list *errors) {
    struct type_expr_option answers = modules_typed_answer(m, args);
    if (!answers.some)
        answers = m->answers;
    if (!answers.some)
        return;
    if (!(shape && modules_same(shape, &answers.value))) {
        struct slice written = modules_written(&answers.value);
        PUSH(errors, modules_error(TEXT("contract-module-answers"),
                                   format("`{}` reads `{}`, which answers `{}`: write `as shape {}`", name,
                                          m->declared, written, written),
                                   span));
    }
}

// What a call of `m` answers when its answer is typed by an argument (LLP 1133.016 D15 item 4): the
// shape its literal option names.
// modules.rs:1090-1100
static struct type_expr_option modules_typed_answer(const struct module_decl *m, struct expr_list args) {
    struct json sub = {};
    struct slice error = {};
    if (!json_parse(m->substitute, &sub, &error))
        return (struct type_expr_option){};
    struct json by_value = json_member(&sub, TEXT("answersBy"));
    struct slice by = {};
    if (!json_is_text(&by_value, &by))
        return (struct type_expr_option){};
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, by)
            && arg->named_arg.value->kind == EXPR_STR) {
            struct type_expr named = {
                .kind = TYPE_EXPR_NAMED,
                .named = {arg->named_arg.value->str.text, arg->named_arg.value->str.span}};
            return (struct type_expr_option){true, named};
        }
    }
    return (struct type_expr_option){};
}

// The agent's own top-level state keys, which a module's declared list or value cannot take (LLP
// 1133.004 §7). Each declared list's and value's state name is one module's, and none of the agent's
// own keys: two modules' `count`s would read as one.
// modules.rs:1154-1182
void modules_agent_states(const struct ast_file *file, struct compile_error_list *errors) {
    struct modules_owner_map owner = {};
    EACH (m, file->modules) {
        struct json sub = modules_substitute(m->substitute);
        struct json list = json_member(&sub, TEXT("list"));
        struct json set = json_member(&sub, TEXT("set"));
        struct json states[2] = {json_member(&list, TEXT("state")), json_member(&set, TEXT("state"))};
        for (int i = 0; i < 2; i++) {
            struct slice state = {};
            if (!json_is_text(&states[i], &state))
                continue;
            if (slice_list_has(RESERVED_STATES, state)) {
                PUSH(errors,
                     modules_error(TEXT("contract-module-state"),
                                   format("`{}` declares the agent's state `{}`, which is the agent's own: "
                                          "name it another way",
                                          m->package, state),
                                   m->span));
                continue;
            }
            struct slice *other = modules_owner_map_get(owner, state);
            if (other && !slice_equal(*other, m->package)) {
                PUSH(errors, modules_error(TEXT("contract-module-state"),
                                           format("`{}` and `{}` both declare the agent's state `{}`",
                                                  m->package, *other, state),
                                           m->span));
            } else {
                modules_owner_map_put(&owner, state, m->package);
            }
        }
    }
}

// An event named where a call stands.
// modules.rs:1185-1202
struct compile_error modules_event_kind(const struct module_decl *m, struct syntax_span span) {
    if (m->kind == MODULE_DECL_MODULE_KIND_SURFACE)
        return modules_error(TEXT("contract-module-kind"),
                             format("`{}` is a surface of `{}`: a canvas draws it, `canvas surface={}(…)`",
                                    m->declared, m->package, m->declared),
                             span);
    return modules_error(
        TEXT("contract-module-kind"),
        format("`{}` is an event of `{}`: the root hears it, `{}=action` on the root component's "
               "outermost node",
               m->declared, m->package, m->name),
        span);
}

// Two written types alike, wherever each was written.
// modules.rs:1204-1214
bool modules_same(const struct type_expr *a, const struct type_expr *b) {
    if (a->kind != b->kind)
        return false;
    switch (a->kind) {
    case TYPE_EXPR_NAMED:
        return slice_equal(a->named.name, b->named.name);
    case TYPE_EXPR_ID:
        return slice_equal(a->id.entity, b->id.entity) && a->id.carrier == b->id.carrier;
    case TYPE_EXPR_ENUM:
        return slice_list_equal(a->enum_.values, b->enum_.values);
    case TYPE_EXPR_OPTION:
        return modules_same(a->option.item, b->option.item);
    case TYPE_EXPR_LIST:
        return modules_same(a->list.item, b->list.item);
    default:
        return false;
    }
}

// modules.rs:1216-1232
struct slice modules_written(const struct type_expr *t) {
    switch (t->kind) {
    case TYPE_EXPR_NAMED:
        return t->named.name;
    case TYPE_EXPR_ENUM: {
        struct slice_list quoted = {};
        EACH (member, t->enum_.values)
            PUSH(&quoted, modules_debug(*member));
        return format("enum<{}>", slice_join(quoted, TEXT(", ")));
    }
    case TYPE_EXPR_OPTION:
        return format("option<{}>", modules_written(t->option.item));
    case TYPE_EXPR_LIST:
        return format("{}[]", modules_written(t->list.item));
    default:
        return type_expr_text(t);
    }
}

// modules.rs:1234-1241
struct slice modules_list(struct slice_list names) {
    if (!names.count)
        return TEXT("none");
    struct slice_list quoted = {};
    EACH (name, names)
        PUSH(&quoted, format("`{}`", *name));
    return slice_join(quoted, TEXT(", "));
}

// modules.rs:1243-1249
struct compile_error modules_twice(struct slice name, struct syntax_span at) {
    return modules_error(TEXT("call-argument-twice"), format("`{}` is given twice", name), at);
}

// modules.rs:1251-1260
struct compile_error modules_error(struct slice id, struct slice message, struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("use"), .id = id, .message = message, .span = span};
}
