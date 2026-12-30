// contract/cli/src/declaration.rs
#include "driver.h"

static bool declaration_keyed_fields(struct slice shape, const struct json *keys, struct syntax_span span,
                                     struct ast_field_list *out, struct slice *error);

// A refusal of the declaration at `path`: the message, prefixed with the path.
static bool declaration_refuse(struct slice path, struct slice message, struct declaration_refusal *error) {
    *error = (struct declaration_refusal){.kind = DECLARATION_REFUSAL_AT_USE,
                                          .at_use = format("{}: {}", path, message)};
    return false;
}

// The text of `x[key]`, or empty when it is absent or not text.
static struct slice declaration_text_member(const struct json *x, struct slice key) {
    struct json member = json_member(x, key);
    struct slice text = {};
    json_is_text(&member, &text);
    return text;
}

// Whether `x` is an object whose `type` is `path`, a path option (LLP 1133.009 D10 item 4).
static bool declaration_is_path(const struct json *x) {
    return x->kind == JSON_OBJECT && slice_is(declaration_text_member(x, TEXT("type")), "path");
}

// Whether `x[key]` is the boolean `true`.
static bool declaration_is_true(const struct json *x, struct slice key) {
    struct json member = json_member(x, key);
    bool flag = false;
    return json_is_bool(&member, &flag) && flag;
}

// The JSON that `text` reads as, or null where it does not read (`unwrap_or_default`).
static struct json declaration_json_or_null(struct slice text) {
    struct json value = {};
    struct slice ignored = {};
    if (!json_parse(text, &value, &ignored))
        return json_null();
    return value;
}

// Whether `answers` or an option carries bytes in every form (LLP 1133.006 D8 item 1).
static bool declaration_any_bytes(const struct json *answers, const struct json *options,
                                  const struct json *interface) {
    struct slice_list seen = {};
    if (declaration_carries_bytes(answers, interface, &seen))
        return true;
    EACH (option, *json_is_object(options)) {
        seen = (struct slice_list){};
        if (declaration_carries_bytes(&option->value, interface, &seen))
            return true;
    }
    return false;
}

// Whether `answers` or an option is a `json<T>` (LLP 1133.011 D10).
static bool declaration_any_json(const struct json *answers, const struct json *options) {
    if (json_is_json(answers))
        return true;
    EACH (option, *json_is_object(options))
        if (json_is_json(&option->value))
            return true;
    return false;
}

// declaration.rs:39-168
bool declaration_read(struct slice path, struct slice text, uint32_t source_id,
                      const struct resolve_origin *origin, struct slice_list *consulted,
                      struct declaration_files *declarations, struct declaration_declaration *out,
                      struct declaration_refusal *error) {
    struct syntax_span span = syntax_span_at(1, 0, 0, source_id);
    struct slice message = {};
    struct json json = {};
    if (!json_parse(text, &json, &message))
        return declaration_refuse(path, format("not JSON: {}", message), error);
    struct slice kind = declaration_text_member(&json, TEXT("kind"));
    struct slice declared = declaration_text_member(&json, TEXT("name"));
    struct slice_option selected = {};
    if (origin->kind == RESOLVE_ORIGIN_PINNED)
        selected = (struct slice_option){true, origin->pinned};
    else if (origin->kind == RESOLVE_ORIGIN_PACKAGE)
        selected = (struct slice_option){true, origin->package.name};
    bool module_schema = slice_is(kind, "module-schema");
    bool first_party = slice_starts(declared, TEXT("@exact/"));
    bool local = slice_starts(declared, TEXT("local/"));
    bool app_schema = local && module_schema && origin->kind == RESOLVE_ORIGIN_PINNED;
    bool mismatch = !selected.some || !slice_equal(selected.value, declared);
    if ((module_schema || first_party || local) && (!(first_party || app_schema) || mismatch)) {
        struct slice shown = selected.some ? format("Some({:?})", selected.value) : TEXT("None");
        return declaration_refuse(
            path,
            format("declaration `{}` does not match the selected first-party package {}", declared, shown),
            error);
    }
    struct ast_shape_decl_list shape_list = {};
    struct slice shape_error = {};
    bool shapes_ok = declaration_shapes(&json, span, &shape_list, &shape_error);
    if (module_schema) {
        struct slice_option shape_refusal = {!shapes_ok, shape_error};
        struct preflight_diagnostic_list errors = preflight_declaration_issues(path, &json, shape_refusal);
        if (errors.count) {
            *error = (struct declaration_refusal){.kind = DECLARATION_REFUSAL_AT_DECLARATION,
                                                  .at_declaration = errors};
            return false;
        }
    }
    if (!shapes_ok)
        return declaration_refuse(path, shape_error, error);
    struct ast_file file = {};
    file.shapes = shape_list;
    struct package_requirements_option metadata = {};
    struct endorsed_list implementations = {};
    if (slice_is(kind, "interface")) {
        struct package_requirements requirements = {};
        if (!package_requirements_interface(&json, &requirements, &message))
            return declaration_refuse(path, message, error);
        metadata = (struct package_requirements_option){true, requirements};
        struct json name_value = json_member(&json, TEXT("name"));
        struct slice package = {};
        if (!json_is_text(&name_value, &package))
            return declaration_refuse(path, TEXT("an interface has a `name`"), error);
        struct slice_option parent = path_parent(path);
        struct slice dir = parent.some ? parent.value : TEXT(".");
        struct slice_option boundary = declarations->boundary;
        struct slice_option root_option = resolve_origin_root(origin, boundary.some ? boundary.value : dir);
        struct slice root = root_option.some ? root_option.value : dir;
        if (!implementation_endorsed(root, declarations, &implementations, &message))
            return declaration_refuse(path, message, error);
        EACH (item, implementations) {
            struct use_name_list names = {};
            struct json shapes_value = json_member(&item->json, TEXT("shapes"));
            EACH (shape, *json_is_object(declaration_object(&shapes_value)))
                PUSH(&names, {shape->key, (struct slice_option){}, span});
            if (names.count) {
                struct slice_option relative = module_targets_relative_source_root(dir, item->file);
                if (!relative.some)
                    return declaration_refuse(path, TEXT("implementation must be relative to its interface"),
                                              error);
                struct slice prefix = path_starts_with(relative.value, TEXT("..")) ? TEXT("") : TEXT("./");
                struct slice use_path = format("{}{}", prefix, module_targets_portable_path(relative.value));
                PUSH(&file.uses, {names, use_path, false, span});
            }
        }
        struct json names_value = json_member(&json, TEXT("names"));
        struct json_list *entries = json_is_array(&names_value);
        if (entries) {
            EACH (entry, *entries) {
                struct module_decl decl = {};
                if (!declaration_module(entry, package, &json, span, &decl, &message))
                    return declaration_refuse(path, message, error);
                EACH (item, implementations) {
                    struct json platform_value = json_member(&item->json, TEXT("platform"));
                    struct slice platform = item->subpath;
                    json_is_text(&platform_value, &platform);
                    struct json options_value = json_member(&item->json, TEXT("options"));
                    struct json words_value = json_member(declaration_object(&options_value), decl.declared);
                    struct ast_field_list words = {};
                    if (!declaration_fields(&words_value, span, &words, &message))
                        return declaration_refuse(path, message, error);
                    if (words.count)
                        PUSH(&decl.words, {platform, format("{}/{}", package, item->subpath), words});
                }
                PUSH(&file.modules, decl);
            }
        }
        struct json members_value = json_member(&json, TEXT("members"));
        EACH (owner, *json_is_object(declaration_object(&members_value))) {
            EACH (member, *json_is_object(declaration_object(&owner->value))) {
                struct module_decl decl = {};
                if (!declaration_member_decl(owner->key, member->key, &member->value, package, &json, span,
                                             &decl, &message))
                    return declaration_refuse(path, message, error);
                PUSH(&file.modules, decl);
            }
        }
        if (!implementation_groups(&json, &file, &message))
            return declaration_refuse(path, message, error);
        struct json permission_value = json_member(&json, TEXT("permission"));
        struct json_list *permissions = json_is_array(&permission_value);
        if (permissions && !permissions_acyclic(*permissions, &message))
            return declaration_refuse(path, message, error);
        // An implementation made when the module loads, after first
        // pixel, rather than at its first call (LLP 1133.015 D16 item 1);
        // the hosts' builds read it from the interface.
        struct json start_value = json_member(&json, TEXT("start"));
        struct slice start = {};
        bool load = json_is_text(&start_value, &start) && slice_is(start, "load");
        if (start_value.kind != JSON_NULL && !load)
            return declaration_refuse(path, TEXT("an interface's `start` is \"load\" or absent"), error);
    } else if (slice_is(kind, "implementation")) {
        struct package_requirements requirements = {};
        if (!package_requirements_interface(&json, &requirements, &message))
            return declaration_refuse(path, message, error);
        metadata = (struct package_requirements_option){true, requirements};
        if (!implementation_read(path, &json, origin, consulted, span, &file, declarations, &message))
            return declaration_refuse(path, message, error);
    } else if (module_schema) {
        if (!schema_read(&json, map_plan_digest(bytes_of_text(text)), span, &file, &message))
            return declaration_refuse(path, message, error);
        struct module_requirements module = {};
        if (!module_requirements_read(&json, &module, &message))
            return declaration_refuse(path, message, error);
        metadata = (struct package_requirements_option){
            true, {.kind = PACKAGE_REQUIREMENTS_MODULE, .module = module}};
    } else {
        return declaration_refuse(
            path,
            format("`kind` is `{}`; a declaration `use` reads is an `interface` or an `implementation`",
                   kind),
            error);
    }
    out->file = file;
    out->requirements = metadata;
    out->implementations = implementations;
    return true;
}

// declaration.rs:172-195
bool declaration_shapes(const struct json *json, struct syntax_span span, struct ast_shape_decl_list *out,
                        struct slice *error) {
    struct json *present = json_get(json, TEXT("shapes"));
    if (present && !json_is_object(present)) {
        *error = TEXT("Set shapes to an object of shape definitions.");
        return false;
    }
    struct json shapes = json_member(json, TEXT("shapes"));
    struct ast_shape_decl_list list = {};
    EACH (shape, *json_is_object(declaration_object(&shapes))) {
        const struct json *keys = declaration_keyed(&shape->value);
        struct ast_field_list fields = {};
        if (keys) {
            if (!declaration_keyed_fields(shape->key, keys, span, &fields, error))
                return false;
        } else {
            if (!json_is_object(&shape->value)) {
                *error = format("Set shape `{}` to an object of fields.", shape->key);
                return false;
            }
            if (!declaration_fields(&shape->value, span, &fields, error))
                return false;
        }
        PUSH(&list, {shape->key, fields, span});
    }
    *out = list;
    return true;
}

// declaration.rs:201-207
const struct json *declaration_keyed(const struct json *shape) {
    struct slice_json_map *map = json_is_object(shape);
    if (!map || map->count != 1)
        return nullptr;
    const struct json *record = json_get(shape, TEXT("record"));
    return record && json_is_object(record) ? record : nullptr;
}

// declaration.rs:214-236
// A keyed shape's keys as Contract's optional fields: an item gives any of them. A key that takes
// an `app:/` path or bytes (`{"type": "path", "or": "bytes"}`) is a string to Contract, which
// never calls a name that takes one (`"contract": false`); so is a string held to its UTF-8 bytes
// (`{"type": "string", "maxBytes": n}`).
static bool declaration_keyed_fields(struct slice shape, const struct json *keys, struct syntax_span span,
                                     struct ast_field_list *out, struct slice *error) {
    struct ast_field_list list = {};
    EACH (entry, *json_is_object(keys)) {
        const struct json *value = &entry->value;
        struct slice ty = {};
        if (declaration_is_path(value)) {
            struct json or_value = json_member(value, TEXT("or"));
            struct slice or_text = {};
            if (json_is_text(&or_value, &or_text) && !slice_is(or_text, "bytes")) {
                *error = format("`{}`'s key `{}` is a path `or` bytes", shape, entry->key);
                return false;
            }
            ty = TEXT("string");
        } else if (value->kind == JSON_OBJECT
                   && slice_is(declaration_text_member(value, TEXT("type")), "string")) {
            ty = TEXT("string");
        } else if (!json_is_text(value, &ty)) {
            *error = format("`{}`'s key `{}` has a type, or is a path's object", shape, entry->key);
            return false;
        }
        struct type_expr inner = {};
        if (!declaration_type_expr(ty, span, &inner, error))
            return false;
        struct type_expr wrapped = {.kind = TYPE_EXPR_OPTION, .option = {BOX(inner), span}};
        PUSH(&list, {entry->key, wrapped, span});
    }
    *out = list;
    return true;
}

// declaration.rs:238-268
bool declaration_fields(const struct json *map, struct syntax_span span, struct ast_field_list *out,
                        struct slice *error) {
    struct ast_field_list list = {};
    EACH (entry, *json_is_object(declaration_object(map))) {
        // A path option (LLP 1133.009 D10 item 4) is a string to Contract; a list of them
        // (`"list": true`, LLP 1133.024 D16: a mail's attachments) an optional list of strings.
        const struct json *value = &entry->value;
        struct slice ty = {};
        if (declaration_is_path(value) && declaration_is_true(value, TEXT("list")))
            ty = TEXT("option<string[]>");
        else if (declaration_is_path(value) && declaration_is_true(value, TEXT("optional")))
            ty = TEXT("option<string>");
        else if (declaration_is_path(value))
            ty = TEXT("string");
        else if (value->kind == JSON_OBJECT) {
            // An option with bounds or a default, `{"type", "min", "max", "default"}` (LLP 1133.013 D12
            // item 2): its type is `type`.
            struct json type_value = json_member(value, TEXT("type"));
            if (!json_is_text(&type_value, &ty)) {
                *error = format("`{}`'s object names its `type`, or is a path's", entry->key);
                return false;
            }
        } else if (!json_is_text(value, &ty)) {
            *error = format("`{}`'s type is a string, or a path's object", entry->key);
            return false;
        }
        struct type_expr field_type = {};
        if (!declaration_type_expr(ty, span, &field_type, error))
            return false;
        PUSH(&list, {entry->key, field_type, span});
    }
    *out = list;
    return true;
}

// declaration.rs:271-458
bool declaration_module(const struct json *entry, struct slice package, const struct json *interface,
                        struct syntax_span span, struct module_decl *out, struct slice *error) {
    // One entry of `names`: a source, a send, or an event (LLP 1133.004 D6).
    struct json source_value = json_member(entry, TEXT("source"));
    struct json send_value = json_member(entry, TEXT("send"));
    struct json event_value = json_member(entry, TEXT("event"));
    struct slice source = {}, send = {}, event = {};
    bool has_source = json_is_text(&source_value, &source);
    bool has_send = json_is_text(&send_value, &send);
    bool has_event = json_is_text(&event_value, &event);
    enum module_decl_module_kind kind = MODULE_DECL_MODULE_KIND_SOURCE;
    struct slice name = {};
    if (has_source && !has_send && !has_event) {
        kind = MODULE_DECL_MODULE_KIND_SOURCE;
        name = source;
    } else if (!has_source && has_send && !has_event) {
        kind = MODULE_DECL_MODULE_KIND_SEND;
        name = send;
    } else if (!has_source && !has_send && has_event) {
        kind = MODULE_DECL_MODULE_KIND_EVENT;
        name = event;
    } else {
        *error = TEXT("each of `names` is a `source`, a `send` or an `event`");
        return false;
    }
    // A send may answer nothing (`"answers": null`), and is then a statement
    // (LLP 1133.004 D5); a source always answers, and an event never does.
    // An answer typed by an argument (LLP 1133.016 D15 item 4), `{"shape":
    // "<option>", "else": "<Shape>"}`: a call whose literal option names a
    // shape answers that shape, any other `else`.
    struct json answers_value = json_member(entry, TEXT("answers"));
    bool answers_present = json_get(entry, TEXT("answers")) != nullptr;
    struct json written = answers_value;
    if (json_is_object(&answers_value)) {
        struct json shape_value = json_member(&answers_value, TEXT("shape"));
        struct slice shape = {};
        if (json_is_text(&shape_value, &shape))
            written = json_member(&answers_value, TEXT("else"));
    }
    struct slice written_text = {};
    bool written_is_text = json_is_text(&written, &written_text);
    bool written_null = written.kind == JSON_NULL;
    bool answers_nothing = (written_null && kind == MODULE_DECL_MODULE_KIND_SEND && answers_present)
                           || (written_null && kind == MODULE_DECL_MODULE_KIND_EVENT);
    struct type_expr_option answers = {};
    if (written_is_text && kind != MODULE_DECL_MODULE_KIND_EVENT) {
        answers.some = true;
        if (!declaration_type_expr(written_text, span, &answers.value, error))
            return false;
    } else if (!answers_nothing) {
        if (kind == MODULE_DECL_MODULE_KIND_EVENT)
            *error = format("the event `{}` answers nothing", name);
        else
            *error = format("`{}` names what it `answers`, or `null` for a send that answers nothing", name);
        return false;
    }
    // Per name, how the interface's permission admits it (LLP 1133.004 §7):
    // `asks` holds a request while `prompt` and refuses while `denied`;
    // `request` asks while `prompt` and answers the status in every state;
    // `none` is never held or refused. Without it, `request` says. Where
    // the interface declares several permissions, a name's `permission`
    // names the one it asks instead (`permission_of`).
    struct json permission_value = json_member(entry, TEXT("permission"));
    struct slice admission = {};
    bool has_admission =
        json_is_text(&permission_value, &admission) && slice_in(admission, "asks", "request", "none");
    struct json interface_permission = json_member(interface, TEXT("permission"));
    if (permission_value.kind != JSON_NULL && !has_admission && !json_is_array(&interface_permission)) {
        *error = format("`{}`'s `permission` is `asks`, `request` or `none`, not `{}`", name,
                        json_print(permission_value));
        return false;
    }
    struct json request_value = json_member(entry, TEXT("request"));
    bool request_flag = false;
    bool request_is_flag = json_is_bool(&request_value, &request_flag);
    struct slice request_text = {};
    struct slice request = {};
    if (has_admission)
        request = slice_in(admission, "asks", "request") ? TEXT("always") : TEXT("never");
    else if (request_is_flag && request_flag)
        request = TEXT("always");
    else if (json_is_text(&request_value, &request_text) && slice_is(request_text, "when-prompt"))
        request = TEXT("when-prompt");
    else if (request_value.kind == JSON_NULL || (request_is_flag && !request_flag))
        request = TEXT("never");
    else {
        *error = format("`{}`'s `request` is `{}`", name, json_print(request_value));
        return false;
    }
    // A WebAuthn dictionary passed whole (`json<T>`, LLP 1133.011 D10) is a
    // string to Contract, which may not call a name that takes or answers one.
    struct json contract_value = json_member(entry, TEXT("contract"));
    bool data_only = false;
    bool contract_flag = false;
    if (contract_value.kind == JSON_NULL)
        data_only = false;
    else if (json_is_bool(&contract_value, &contract_flag) && !contract_flag)
        data_only = true;
    else {
        *error = format("`{}`'s `contract` is false or absent, not `{}`", name, json_print(contract_value));
        return false;
    }
    // A name whose signature carries bytes in every form (LLP 1133.006 D8
    // item 1) is data code's alone too, refused in Contract by its own id
    // (`contract-module-bytes`, LLP 1133.022 D19 item 4). An option that may
    // be a string or bytes (`string|bytes`) keeps the name in Contract, with
    // the string alone (LLP 1133.035 D2).
    struct json options_value = json_member(entry, TEXT("options"));
    const struct json *options = declaration_object(&options_value);
    bool bytes = declaration_any_bytes(&answers_value, options, interface);
    bool takes_json = declaration_any_json(&answers_value, options);
    data_only = data_only || bytes;
    if (takes_json && !data_only) {
        *error = format("`{}` takes or answers a `json<…>`, which only a name for data code alone "
                        "(`\"contract\": false`) may",
                        name);
        return false;
    }
    struct slice raised = {};
    uint32_t hold = 0, budget = 0;
    if (kind == MODULE_DECL_MODULE_KIND_EVENT) {
        struct json raised_value = json_member(entry, TEXT("raised"));
        if (!json_is_text(&raised_value, &raised) || !slice_in(raised, "activation", "emit", "wake")) {
            *error = format("the event `{}` is `raised` by `activation`, `emit` or `wake`", name);
            return false;
        }
        // A wake's time is the platform's to give: at least a second, at
        // most WorkManager's ten minutes (LLP 1133.017 D6).
        struct json budget_value = json_member(entry, TEXT("budget"));
        uint64_t budget_ms = 0;
        bool has_budget = json_is_u64(&budget_value, &budget_ms);
        if (slice_is(raised, "wake")) {
            if (!has_budget || budget_ms < 1000 || budget_ms > 600000) {
                *error = format("the wake event `{}` declares its `budget`, from 1000 to 600000 ms", name);
                return false;
            }
            budget = (uint32_t)budget_ms;
        } else if (has_budget) {
            *error = format("only an event a wake raises has a `budget`, not `{}`", name);
            return false;
        }
        struct json on_value = json_member(entry, TEXT("on"));
        struct slice on = {};
        if (!(json_is_text(&on_value, &on) && slice_is(on, "root"))) {
            *error = format("the event `{}` is heard `on` `root`, the one place every app has", name);
            return false;
        }
        struct json hold_value = json_member(entry, TEXT("hold"));
        uint64_t hold_count = 0;
        if (!json_is_u64(&hold_value, &hold_count) || hold_count < 1 || hold_count > 256) {
            *error = format("the event `{}` `hold`s from 1 to 256 deliveries", name);
            return false;
        }
        hold = (uint32_t)hold_count;
    }
    struct type_expr_list args = {};
    struct json args_value = json_member(entry, TEXT("args"));
    struct json_list *arg_types = json_is_array(&args_value);
    if (arg_types) {
        EACH (arg, *arg_types) {
            struct slice arg_text = {};
            if (!json_is_text(arg, &arg_text)) {
                *error = format("`{}`'s `args` are types", name);
                return false;
            }
            struct type_expr arg_type = {};
            if (!declaration_type_expr(arg_text, span, &arg_type, error))
                return false;
            PUSH(&args, arg_type);
        }
    }
    struct slice substitute = {};
    if (!declaration_substitute_substitute(entry, interface, &substitute, error))
        return false;
    // A ceremony's own options, beside which a call may carry only a
    // platform's words and another package's members (LLP 1133.014 D10).
    struct json substitute_value = json_member(entry, TEXT("substitute"));
    struct json ceremony = json_member(&substitute_value, TEXT("ceremony"));
    if (json_is_object(&ceremony)) {
        struct json value = declaration_json_or_null(substitute);
        struct json_list takes = {};
        EACH (option, *json_is_object(options))
            PUSH(&takes, json_text(option->key));
        json_set(&value, TEXT("takes"), json_array(takes));
        substitute = json_print(value);
    }
    bool effect = kind == MODULE_DECL_MODULE_KIND_SEND && !answers.some;
    if (has_admission || effect || bytes) {
        struct json value = declaration_json_or_null(substitute);
        if (bytes)
            json_set(&value, TEXT("bytes"), json_bool(true));
        if (has_admission)
            json_set(&value, TEXT("admission"), json_text(admission));
        // A send that answers nothing (LLP 1133.004 D5), which the runner
        // runs once its commit stands; a send answering `unit` still answers.
        if (effect)
            json_set(&value, TEXT("effect"), json_bool(true));
        substitute = json_print(value);
    }
    struct ast_field_list options_fields = {};
    if (!declaration_fields(&options_value, span, &options_fields, error))
        return false;
    struct slice extension = package;
    slice_rsplit_once(package, TEXT("/"), nullptr, &extension);
    struct json sync_value = json_member(entry, TEXT("sync"));
    struct json sync_name = json_member(&sync_value, TEXT("name"));
    struct slice_option sync = {};
    sync.some = json_is_text(&sync_name, &sync.value);
    struct json live_value = json_member(entry, TEXT("live"));
    bool live_flag = false;
    bool live = json_is_bool(&live_value, &live_flag) && live_flag;
    *out = (struct module_decl){
        .name = name,
        .declared = name,
        .package = package,
        .extension = extension,
        .kind = kind,
        .options = options_fields,
        .answers = answers,
        .args = args,
        .raised = raised,
        .hold = hold,
        .budget = budget,
        .live = live,
        .request = request,
        .sync = sync,
        .data_only = data_only,
        .substitute = substitute,
        .span = span,
    };
    return true;
}
