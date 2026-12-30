// contract/cli/src/declaration/substitute.rs
#include "../driver.h"

static const struct slice INTERFACE_FIELDS[] = {TEXT("permission"), TEXT("grants"), TEXT("authenticator"),
                                                TEXT("agent"),      TEXT("images"), TEXT("tables"),
                                                TEXT("devices")};
static const struct slice ARRIVAL_FIELDS[] = {TEXT("field"),   TEXT("from"),        TEXT("status"),
                                              TEXT("scan"),    TEXT("write"),       TEXT("lock"),
                                              TEXT("reading"), TEXT("readingerror")};
static const struct slice BOUND_FIELDS[] = {TEXT("min"), TEXT("max"), TEXT("default")};
static const struct slice BATCH_FIELDS[] = {TEXT("bound"), TEXT("frequency")};

// The refusal of a check: a failed `ok` names `name` and what it checks.
static bool subst_check(bool ok, struct slice name, struct slice what, struct slice *error) {
    if (!ok)
        *error = format("`{}`'s {}", name, what);
    return ok;
}

static bool subst_is_null(const struct json *x) {
    return x->kind == JSON_NULL;
}

static bool subst_is_object(const struct json *x) {
    return json_is_object(x) != nullptr;
}

static bool subst_is_text(const struct json *x, struct slice want) {
    struct slice text;
    return json_is_text(x, &text) && slice_equal(text, want);
}

static bool subst_is_number(const struct json *x) {
    double number;
    return json_is_f64(x, &number);
}

// Whether a member is there and not null, as `!x[key].is_null()`.
static bool subst_member_present(const struct json *x, struct slice key) {
    struct json value = json_member(x, key);
    return !subst_is_null(&value);
}

static bool subst_member_string(const struct json *x, struct slice key) {
    struct json value = json_member(x, key);
    return value.kind == JSON_STRING;
}

static bool subst_member_text(const struct json *x, struct slice key, struct slice want) {
    struct json value = json_member(x, key);
    return subst_is_text(&value, want);
}

static bool subst_member_bool(const struct json *x, struct slice key, bool want) {
    struct json value = json_member(x, key);
    return value.kind == JSON_BOOL && value.boolean == want;
}

static struct slice_json_map subst_object(const struct json *value) {
    return *json_is_object(declaration_object(value));
}

static struct json subst_object_value(struct slice_json_map map) {
    return (struct json){.kind = JSON_OBJECT, .object = map};
}

// `map[key]`, which is null when the key is absent.
static struct json subst_map_value(struct slice_json_map map, struct slice key) {
    struct json *value = slice_json_map_get(map, key);
    return value ? *value : json_null();
}

static bool subst_has_option(struct slice_json_map options, struct slice name) {
    struct json option = subst_map_value(options, name);
    return !subst_is_null(&option);
}

// `options[name]` for a `name` that is text: an option the entry declares.
static bool subst_is_option(struct slice_json_map options, const struct json *name) {
    struct slice text;
    return json_is_text(name, &text) && subst_has_option(options, text);
}

static bool subst_all_options(struct slice_json_map options, struct json_list list) {
    EACH (x, list)
        if (!subst_is_option(options, x))
            return false;
    return true;
}

static bool subst_all_texts(struct json_list list) {
    EACH (x, list)
        if (x->kind != JSON_STRING)
            return false;
    return true;
}

static bool subst_all_values_text(struct slice_json_map map) {
    EACH (e, map)
        if (e->value.kind != JSON_STRING)
            return false;
    return true;
}

// The `choices` of a `choose`, none of which is `cancel`.
static bool subst_choices_ok(struct json_list list) {
    EACH (c, list) {
        struct slice text;
        if (!json_is_text(c, &text) || slice_is(text, "cancel"))
            return false;
    }
    return true;
}

// Whether the `choose` lists `tap` among its `choices`.
static bool subst_listed(const struct json *choose, struct slice tap) {
    struct json choices = json_member(choose, TEXT("choices"));
    struct json_list *list = json_is_array(&choices);
    if (!list)
        return false;
    EACH (x, *list) {
        struct slice text;
        if (json_is_text(x, &text) && slice_equal(text, tap))
            return true;
    }
    return false;
}

static bool subst_is_access(const struct json *x) {
    struct slice text;
    return json_is_text(x, &text) && (slice_is(text, "read") || slice_is(text, "write"));
}

static bool subst_is_admit(const struct json *x) {
    struct slice text;
    return json_is_text(x, &text) && slice_in(text, "net.fetch", "fs.read", "fs.write");
}

static bool subst_admits(struct slice_json_map fields) {
    EACH (f, fields)
        if (!subst_is_admit(&f->value))
            return false;
    return true;
}

static bool subst_is_handle(struct slice type) {
    return slice_starts(slice_trim(type), TEXT("handle<"));
}

// Whether `value` names an option whose type is a handle.
static bool subst_handle_option(struct slice_json_map options, const struct json *value) {
    struct slice name;
    if (!json_is_text(value, &name))
        return false;
    struct json type = subst_map_value(options, name);
    struct slice text;
    return json_is_text(&type, &text) && subst_is_handle(text);
}

// `{"arrival": {...}}` with every field a text.
static bool subst_arrival_ok(const struct json *forms) {
    struct slice_json_map *map = json_is_object(forms);
    if (!map || map->count != 1)
        return false;
    struct json arrival = json_member(forms, TEXT("arrival"));
    if (!subst_is_object(&arrival))
        return false;
    for (size_t i = 0; i < sizeof ARRIVAL_FIELDS / sizeof ARRIVAL_FIELDS[0]; i++)
        if (!subst_member_string(&arrival, ARRIVAL_FIELDS[i]))
            return false;
    return true;
}

static bool subst_device_word(const struct json *w) {
    return subst_is_text(w, TEXT("device")) || subst_is_text(w, TEXT("wake"))
           || subst_is_text(w, TEXT("tool"));
}

// `origin` is "app", "person", {"whenAny": [options], "is": "app"} or {"none": [device words]}.
static bool subst_origin_ok(struct slice_json_map options, const struct json *value) {
    if (subst_is_text(value, TEXT("app")) || subst_is_text(value, TEXT("person")))
        return true;
    struct json is = json_member(value, TEXT("is"));
    struct json when_any = json_member(value, TEXT("whenAny"));
    struct json_list *any = json_is_array(&when_any);
    if (subst_is_text(&is, TEXT("app")) && any && subst_all_options(options, *any))
        return true;
    struct json none_value = json_member(value, TEXT("none"));
    struct json_list *none = json_is_array(&none_value);
    struct slice_json_map *map = json_is_object(value);
    if (!map || map->count != 1 || !none || !none->count)
        return false;
    EACH (w, *none)
        if (!subst_device_word(w))
            return false;
    return true;
}

static bool subst_grants_ok(const struct json *value) {
    if (json_is_array(value))
        return true;
    struct slice_json_map *by = json_is_object(value);
    if (!by)
        return false;
    EACH (e, *by)
        if (!substitute_argument_grant(&e->value))
            return false;
    return true;
}

static bool subst_samples_ok(struct slice_json_map options, const struct json *entry,
                             const struct json *value) {
    if (!subst_is_object(value))
        return false;
    for (size_t i = 0; i < sizeof BATCH_FIELDS / sizeof BATCH_FIELDS[0]; i++) {
        struct json option = json_member(value, BATCH_FIELDS[i]);
        if (!subst_is_null(&option) && !subst_is_option(options, &option))
            return false;
    }
    return subst_member_present(entry, TEXT("poll"));
}

// A `derives` value: a permission text, or a record of them.
static bool subst_derived_value_ok(const struct json *v) {
    if (v->kind == JSON_STRING)
        return true;
    struct slice_json_map *map = json_is_object(v);
    return map && subst_all_values_text(*map);
}

static bool subst_derived_all_ok(struct slice_json_map map) {
    EACH (v, map)
        if (!subst_derived_value_ok(&v->value))
            return false;
    return true;
}

static bool subst_derives_ok(const struct json *value) {
    struct slice_json_map *by = json_is_object(value);
    if (!by)
        return false;
    EACH (target, *by) {
        if (!slice_in(target->key, "ios", "android"))
            return false;
        struct json_list *list = json_is_array(&target->value);
        struct slice_json_map *per = json_is_object(&target->value);
        bool ok = list ? subst_all_texts(*list) : (per && subst_derived_all_ok(*per));
        if (!ok)
            return false;
    }
    return true;
}

static bool subst_method_names_ok(const struct json *m, struct slice key) {
    struct json names = json_member(m, key);
    struct json_list *list = json_is_array(&names);
    return subst_is_null(&names) || (list && subst_all_texts(*list));
}

static bool subst_method_ok(const struct json *m) {
    struct json grant = json_member(m, TEXT("grant"));
    struct json refuse = json_member(m, TEXT("refuse"));
    return subst_method_names_ok(m, TEXT("data")) && subst_method_names_ok(m, TEXT("modifier"))
           && subst_method_names_ok(m, TEXT("targets")) && subst_method_names_ok(m, TEXT("exclusive"))
           && grant.kind == JSON_STRING && (subst_is_null(&refuse) || refuse.kind == JSON_OBJECT);
}

static bool subst_methods_ok(const struct json *value) {
    struct slice_json_map *by = json_is_object(value);
    if (!by)
        return false;
    EACH (e, *by)
        if (!subst_method_ok(&e->value))
            return false;
    return true;
}

// `callbacks`: each handler option, with `{}` or `{"final": bool}`.
static bool subst_callbacks_ok(struct slice_json_map options, const struct json *value) {
    struct slice_json_map *by = json_is_object(value);
    if (!by)
        return false;
    EACH (e, *by) {
        struct json type = subst_map_value(options, e->key);
        struct slice text;
        if (!json_is_text(&type, &text) || !slice_is(declaration_bare(text).first, "handler"))
            return false;
        if (!subst_is_object(&e->value))
            return false;
        struct json finished = json_member(&e->value, TEXT("final"));
        if (!subst_is_null(&finished) && finished.kind != JSON_BOOL)
            return false;
    }
    return true;
}

// `while`: an object of lists of texts, or null.
static bool subst_poll_while_ok(const struct json *during) {
    if (subst_is_null(during))
        return true;
    struct slice_json_map *by = json_is_object(during);
    if (!by)
        return false;
    EACH (e, *by) {
        struct json_list *list = json_is_array(&e->value);
        if (!list || !subst_all_texts(*list))
            return false;
    }
    return true;
}

// substitute.rs:19-546
bool declaration_substitute_substitute(const struct json *entry, const struct json *interface,
                                       struct slice *out, struct slice *error) {
    struct json source = json_member(entry, TEXT("source"));
    struct json send = json_member(entry, TEXT("send"));
    struct slice name = {}, text = {};
    if (json_is_text(&source, &text))
        name = text;
    else if (json_is_text(&send, &text))
        name = text;

    struct json substitute = json_member(entry, TEXT("substitute"));
    struct json result = json_object();
    if (substitute.kind == JSON_OBJECT) {
        result = json_clone(substitute);
    } else if (!subst_is_null(&substitute)) {
        *error = format("a `substitute` is an object, not `{}`", json_print(substitute));
        return false;
    }

    struct json options_value = json_member(entry, TEXT("options"));
    struct slice_json_map options = subst_object(&options_value);
    struct json agent = json_member(interface, TEXT("agent"));
    struct json shapes = json_member(interface, TEXT("shapes"));
    struct json views = json_member(interface, TEXT("views"));
    struct json permission_field = json_member(interface, TEXT("permission"));
    struct json_list *permissions = json_is_array(&permission_field);

    // An interface's `authenticator` is the entry a data capability calls in
    // process, with the store's operations' substitute (LLP 1133.010 D13, §7):
    // the runner reads it from any name of the interface. Its `agent` names
    // the words a drive may prefer for its implementation's agent path alone
    // (LLP 1133.012 §9: `speech-recognition.heard`), each with its type.
    // Its `images`, an `img` source scheme the package serves (LLP 1133.019
    // D11 item 1), is read by picture admission from any name too. Its
    // `tables` are what a `fill` reads by a field (`{"table", "by"}`: a
    // gamepad's labels by its family, LLP 1133.022 D2). Its `devices` says
    // how the substitute keeps a module of plugged-in devices (LLP 1133.037
    // §11: the agent word that lists them, the handle kind, whether an open
    // is exclusive, the record's fields and the targets with none).
    for (size_t i = 0; i < sizeof INTERFACE_FIELDS / sizeof INTERFACE_FIELDS[0]; i++) {
        struct json value = json_member(interface, INTERFACE_FIELDS[i]);
        if (!subst_is_null(&value))
            json_set(&result, INTERFACE_FIELDS[i], json_clone(value));
    }
    struct json images = json_member(interface, TEXT("images"));
    if (subst_is_object(&images)) {
        TRY(declaration_images_checked(&images, error));
    }
    struct slice words = {};
    TRY(declaration_agent_words(&agent, &words, error));

    // A send that shows the person a choice (`choose`, LLP 1133.019 §10;
    // a sheet, LLP 1133.018 D13 item 4): its ticket, the agent word its
    // typed answer sets if it names one, its taps besides `cancel`, whether
    // it takes a typed answer, and the option that lets it take several ids.
    struct json *choose = slice_json_map_get(result.object, TEXT("choose"));
    if (choose) {
        struct json word = json_member(choose, TEXT("word"));
        struct slice word_name = {};
        bool word_ok = subst_is_null(&word)
                       || (json_is_text(&word, &word_name) && subst_member_present(&agent, word_name));
        struct json choices = json_member(choose, TEXT("choices"));
        struct json_list *choice_list = json_is_array(&choices);
        bool choices_ok = subst_is_null(&choices) || (choice_list && subst_choices_ok(*choice_list));
        struct json many = json_member(choose, TEXT("many"));
        bool many_ok = subst_is_null(&many) || subst_is_option(options, &many);
        struct json typed = json_member(choose, TEXT("typed"));
        bool typed_ok = subst_is_null(&typed) || typed.kind == JSON_BOOL;
        // The targets whose platform shows the sheet (LLP 1133.015 D17:
        // restoring asks on Apple alone); elsewhere the call goes on with no ticket.
        struct json targets = json_member(choose, TEXT("targets"));
        struct json_list *target_list = json_is_array(&targets);
        bool targets_ok = subst_is_null(&targets) || (target_list && subst_all_texts(*target_list));
        // A tap its status rules out (LLP 1133.028 §7): one of its `choices`,
        // by a status source's field.
        struct json unless = json_member(choose, TEXT("unless"));
        bool unless_ok = subst_is_null(&unless);
        if (!unless_ok) {
            bool rules_ok = true;
            EACH (rule, subst_object(&unless))
                if (!subst_listed(choose, rule->key) || !subst_member_string(&rule->value, TEXT("status"))
                    || !subst_member_string(&rule->value, TEXT("field")))
                    rules_ok = false;
            unless_ok = rules_ok && subst_is_object(&unless);
        }
        struct json ticket = json_member(choose, TEXT("ticket"));
        struct slice ticket_name = {};
        bool ticket_ok = json_is_text(&ticket, &ticket_name);
        if (!ticket_ok || !word_ok || !choices_ok || !many_ok || !typed_ok || !unless_ok || !targets_ok) {
            *error =
                format("`{}`'s `choose` names its ticket, and may name one of the interface's `agent` words, "
                       "its `choices` besides cancel, whether it is `typed`, the option that allows `many`, "
                       "the choices its status rules out (`unless`), and the `targets` that show it",
                       name);
            return false;
        }
    }

    if (permissions) {
        struct json_option_json_json_list_triple chosen = {};
        TRY(substitute_permission_of(entry, name, *permissions, &chosen, error));
        if (chosen.first.some)
            json_set(&result, TEXT("permission"), chosen.first.value);
        else
            slice_json_map_remove(&result.object, TEXT("permission"), nullptr);
        struct slice_json_map *by = json_is_object(&chosen.second);
        if (by && by->count)
            json_set(&result, TEXT("permissionBy"), chosen.second);
        if (chosen.third.count)
            json_set(&result, TEXT("permissionAny"), json_array(chosen.third));
        // Every permission the interface declares, which a status source
        // shared by two answers both of (LLP 1133.019 D5: `state` and
        // `addState`), and a ticket or `prefer permission` finds by name.
        json_set(&result, TEXT("permissionList"), json_array(json_list_clone(*permissions)));
    }

    struct json interface_substitute = json_member(interface, TEXT("substitute"));
    if (subst_is_text(&interface_substitute, TEXT("implementation"))) {
        json_set(&result, TEXT("implementation"), json_bool(true));
    } else if (subst_is_text(&interface_substitute, TEXT("runner"))) {
        // The runner keeps the interface's declared lists where its
        // implementation is bound, and hands them over (LLP 1133.033 §13).
        json_set(&result, TEXT("runner"), json_bool(true));
    } else if (subst_arrival_ok(&interface_substitute)) {
        // An arrival the agent's words stand for (LLP 1133.035 D16 item 1):
        // the names a tag in the field settles, raises and ends, read by
        // the runner from any name of the interface.
        json_set(&result, TEXT("arrival"), json_clone(json_member(&interface_substitute, TEXT("arrival"))));
    } else if (!subst_is_null(&interface_substitute)) {
        *error = format(
            "an interface's `substitute` is \"implementation\", \"runner\" or {{\"arrival\": {{\"field\", "
            "\"from\", \"status\", \"scan\", \"write\", \"lock\", \"reading\", \"readingerror\"}}}}, not "
            "`{}`",
            json_print(interface_substitute));
        return false;
    }

    // Each path option, by name, with the access admission checks (LLP
    // 1133.009 D10 item 4).
    struct slice_json_map paths = {};
    EACH (e, options) {
        if (!subst_member_text(&e->value, TEXT("type"), TEXT("path")))
            continue;
        struct json access = json_member(&e->value, TEXT("access"));
        TRY(subst_check(subst_is_access(&access), name,
                        format("path option `{}` has an `access` of \"read\" or \"write\"", e->key), error));
        slice_json_map_put(&paths, e->key, json_clone(e->value));
    }
    // An option of a keyed shape (or a list of them) whose keys take a path:
    // each item's string at those keys is one (LLP 1133.006 D8 item 3).
    EACH (e, options) {
        struct slice type;
        if (!json_is_text(&e->value, &type))
            continue;
        struct json shape = json_member(&shapes, declaration_bare(type).first);
        const struct json *keyed_json = declaration_keyed(&shape);
        struct slice_json_map *keys = keyed_json ? json_is_object(keyed_json) : nullptr;
        if (!keys)
            continue;
        struct slice_json_map_entry *first = nullptr;
        EACH (k, *keys) {
            if (!first && subst_member_text(&k->value, TEXT("type"), TEXT("path")))
                first = k;
        }
        if (!first)
            continue;
        struct json first_access = json_member(&first->value, TEXT("access"));
        bool same = subst_is_access(&first_access);
        EACH (k, *keys) {
            struct json access = json_member(&k->value, TEXT("access"));
            if (subst_member_text(&k->value, TEXT("type"), TEXT("path")) && !json_equal(access, first_access))
                same = false;
        }
        TRY(subst_check(
            same, name,
            format("path key `{}` has an `access` of \"read\" or \"write\", one for every key", first->key),
            error));
        struct json_list key_names = {};
        EACH (k, *keys) {
            if (subst_member_text(&k->value, TEXT("type"), TEXT("path")))
                PUSH(&key_names, json_text(k->key));
        }
        slice_json_map_put(&paths, e->key,
                           OBJECT({TEXT("type"), json_text(TEXT("path"))}, {TEXT("access"), first_access},
                                  {TEXT("keys"), json_array(key_names)}));
    }
    if (paths.count)
        json_set(&result, TEXT("paths"), subst_object_value(paths));

    // The fields of an option's records that name a URL or an app file,
    // `{"type", "admit": {field: "net.fetch"|"fs.read"|"fs.write"}}`: each
    // record's are admitted as a fetch's URL and a path option are (LLP
    // 1133.017 D3, a transfer's requests).
    struct slice_json_map admits = {};
    EACH (e, options) {
        struct json *fields = json_get(&e->value, TEXT("admit"));
        if (!fields)
            continue;
        struct slice_json_map *admit_map = json_is_object(fields);
        TRY(subst_check(
            admit_map && subst_admits(*admit_map), name,
            format("option `{}`'s `admit` maps fields to \"net.fetch\", \"fs.read\" or \"fs.write\"", e->key),
            error));
        slice_json_map_put(&admits, e->key, json_clone(*fields));
    }
    if (admits.count)
        json_set(&result, TEXT("admits"), subst_object_value(admits));

    // The options that name a handle: a read whose every one is empty names
    // no object, and a poll does not ask it again (LLP 1133.009 D10 item 7).
    struct json_list handles = {};
    EACH (e, options) {
        struct slice type;
        if (json_is_text(&e->value, &type) && subst_is_handle(type))
            PUSH(&handles, json_text(e->key));
    }
    if (handles.count)
        json_set(&result, TEXT("handleOptions"), json_array(handles));

    // Each option's bounds and default (`{"type", "min", "max", "default"}`):
    // the bake refuses a literal outside them, admission clamps a computed
    // one, and an omitted one takes the default (LLP 1133.013 D12 item 2).
    struct slice_json_map bounds = {};
    EACH (e, options) {
        if (!subst_is_object(&e->value) || subst_member_text(&e->value, TEXT("type"), TEXT("path")))
            continue;
        struct slice_json_map b = {};
        for (size_t i = 0; i < sizeof BOUND_FIELDS / sizeof BOUND_FIELDS[0]; i++) {
            struct json *v = json_get(&e->value, BOUND_FIELDS[i]);
            if (!v)
                continue;
            TRY(subst_check(subst_is_number(v), name,
                            format("option `{}`'s `{}` is a number", e->key, BOUND_FIELDS[i]), error));
            slice_json_map_put(&b, BOUND_FIELDS[i], json_clone(*v));
        }
        struct json min_value = json_member(&e->value, TEXT("min"));
        struct json max_value = json_member(&e->value, TEXT("max"));
        double lo = 0, hi = 0;
        if (json_is_f64(&min_value, &lo) && json_is_f64(&max_value, &hi))
            TRY(subst_check(lo <= hi, name,
                            format("option `{}`'s `min` ({}) must not exceed its `max` ({})", e->key, lo, hi),
                            error));
        slice_json_map_put(&bounds, e->key, subst_object_value(b));
    }
    if (bounds.count)
        json_set(&result, TEXT("bounds"), subst_object_value(bounds));

    // The options that name a canvas's surface (LLP 1133.013 D12 item 3).
    struct json_list surfaces = {};
    EACH (e, options) {
        struct slice type;
        if (json_is_text(&e->value, &type) && slice_is(slice_trim(type), "surface"))
            PUSH(&surfaces, json_text(e->key));
    }
    if (surfaces.count)
        json_set(&result, TEXT("surfaceOptions"), json_array(surfaces));

    // The options that take a CSS colour (LLP 1133.022 D10 item 2).
    struct json_list colors = {};
    EACH (e, options) {
        struct slice type;
        if (json_is_text(&e->value, &type) && slice_is(declaration_bare(type).first, "color"))
            PUSH(&colors, json_text(e->key));
    }
    if (colors.count)
        json_set(&result, TEXT("colorOptions"), json_array(colors));

    // Where a call writes a shape's name (LLP 1133.016 D15 item 4), which
    // the bake writes as its JSON Schema: an option, or a field of the
    // records an option takes (`tools[].inputSchema`); and the option a
    // typed answer follows.
    struct json_list names = declaration_shape_names(entry, interface);
    if (names.count)
        json_set(&result, TEXT("shapeNames"), json_array(names));
    struct json answers = json_member(entry, TEXT("answers"));
    struct json answer_shape = json_member(&answers, TEXT("shape"));
    struct slice by = {};
    if (json_is_text(&answer_shape, &by)) {
        TRY(subst_check(subst_has_option(options, by) && declaration_names_option(entry, by), name,
                        format("typed answer follows `{}`, one of its shape-name options", by), error));
        json_set(&result, TEXT("answersBy"), json_text(by));
    }

    // The options, and whether the answer, that are WebAuthn's dictionaries
    // passed whole: the Rust binding takes `serde_json::Value` for them.
    struct json_list json_options = {};
    EACH (e, options) {
        if (json_is_json(&e->value))
            PUSH(&json_options, json_text(e->key));
    }
    bool answers_json = json_is_json(&answers);
    if (json_options.count || answers_json)
        json_set(
            &result, TEXT("json"),
            OBJECT({TEXT("options"), json_array(json_options)}, {TEXT("answers"), json_bool(answers_json)}));
    if (subst_member_bool(entry, TEXT("contract"), false))
        json_set(&result, TEXT("dataOnly"), json_bool(true));

    // The options the bake requires a literal for (LLP 1133.026 D19 item 4:
    // a `read` list the Android manifest derives each permission from).
    struct json_list literal = {};
    EACH (e, options) {
        if (subst_member_bool(&e->value, TEXT("literal"), true))
            PUSH(&literal, json_text(e->key));
    }
    if (literal.count)
        json_set(&result, TEXT("literal"), json_array(literal));

    // The options whose literals are the app's declarations, a list of
    // records each named by its `declares` field (LLP 1133.004 stage 2: the
    // actions a notification category shows, registered at launch).
    struct slice_json_map declares = {};
    EACH (e, options) {
        struct json declared = json_member(&e->value, TEXT("declares"));
        struct slice declared_text = {};
        if (subst_member_bool(&e->value, TEXT("literal"), true) && json_is_text(&declared, &declared_text))
            slice_json_map_put(&declares, e->key, json_text(declared_text));
    }
    if (declares.count)
        json_set(&result, TEXT("declares"), subst_object_value(declares));

    // The options that name a handler, each a string literal (LLP 1133.034 D5).
    struct json_list handlers = {};
    EACH (e, options) {
        struct slice type;
        if (json_is_text(&e->value, &type) && slice_is(declaration_bare(type).first, "handler"))
            PUSH(&handlers, json_text(e->key));
    }
    if (handlers.count)
        json_set(&result, TEXT("handlerOptions"), json_array(handlers));

    if (permissions)
        TRY(substitute_permission_templates(entry, name, *permissions, &result, error));

    EACH (e, subst_object(entry)) {
        struct slice field = e->key;
        const struct json *value = &e->value;
        bool keep = true;
        // `{"whenAny": [options], "is": "app"}` holds a call to `app`
        // only when it gives one of those options (LLP 1133.012 D12
        // item 5): a recognition of a track is a capture start, of a
        // file not. `{"none": ["tool", "wake"]}`: refused while any of
        // those is among the call's possible causes (LLP 1133.035 D16 item 6).
        if (slice_is(field, "origin")) {
            TRY(subst_check(
                subst_origin_ok(options, value), name,
                TEXT("`origin` is \"app\", \"person\", {\"whenAny\": [its options], \"is\": \"app\"}, "
                     "or {\"none\": [\"device\", \"wake\" or \"tool\"]}"),
                error));
        } else if (slice_in(field, "foreground", "inCall", "join", "person", "gesture", "writes")) {
            TRY(subst_check(value->kind == JSON_BOOL, name, format("`{}` is true or false", field), error));
        } else if (slice_is(field, "when")) {
            TRY(subst_check(subst_is_object(value), name, TEXT("`when` is an object of argument values"),
                            error));
        } else if (slice_is(field, "grants")) {
            TRY(subst_check(
                subst_grants_ok(value), name,
                TEXT("`grants` is a list of lines, or a line per argument: a line, a list of them, or "
                     "{\"line\", \"matches\": \"target\"} with the code it `refuse`s and what an `omitted` "
                     "argument stands for (\"page\")"),
                error));
        } else if (slice_is(field, "withhold")) {
            struct json_list *paths_list = json_is_array(value);
            TRY(subst_check(paths_list && subst_all_texts(*paths_list), name,
                            TEXT("`withhold` is a list of the answer's field paths"), error));
        } else if (slice_is(field, "handles")) {
            TRY(subst_check(subst_is_object(value), name, TEXT("`handles` names each id field's kind"),
                            error));
        } else if (slice_is(field, "samples")) {
            // A polled source's batch (LLP 1133.013 D12 item 1): the options
            // that bound it and set its rate, on a polled source.
            TRY(subst_check(subst_samples_ok(options, entry, value), name,
                            TEXT("`samples` is an object naming its own options, on a polled source"),
                            error));
        } else if (slice_is(field, "feeds")) {
            // A send that feeds a canvas's input (D12 item 3).
            struct json surface = json_member(value, TEXT("surface"));
            struct json sensor = json_member(value, TEXT("sensor"));
            TRY(subst_check(subst_is_object(value) && subst_is_option(options, &surface)
                                && subst_is_option(options, &sensor),
                            name, TEXT("`feeds` names its surface and sensor options"), error));
        } else if (slice_is(field, "asks")) {
            // The grant lines a request is satisfied by, narrowest first: a
            // permission decision grants the first the app declares (LLP
            // 1133.018 D13 item 3).
            struct json_list *asks = json_is_array(value);
            TRY(subst_check(asks && asks->count && subst_all_texts(*asks), name,
                            TEXT("`asks` lists the grant lines that satisfy it, narrowest first"), error));
        } else if (slice_is(field, "derives")) {
            // What an app that uses the name declares to its platform beside
            // its grant line's own (LLP 1133.026 D19 item 4), by target
            // (`ios`: a usage key, written with the line's purpose;
            // `android`: a permission): a list, derived by the name's use,
            // or per option, a permission for each literal value the app
            // writes, or one for a flag it sets.
            TRY(subst_check(
                subst_derives_ok(value), name,
                TEXT("`derives` names, for `ios` or `android`, a list of what the name's use declares, or "
                     "per option a permission for each value or the flag"),
                error));
        } else if (slice_is(field, "owned")) {
            // A read of the app's own item, let through under another grant
            // line on the targets named (LLP 1133.019 D11 item 4).
            struct slice_json_map *owned = json_is_object(value);
            TRY(subst_check(owned && subst_all_values_text(*owned), name,
                            TEXT("`owned` names a grant line for each target"), error));
        } else if (slice_is(field, "poll")) {
            // The option a polled source's period is: `poll` names it, or is
            // {"option", "default", "while"}; `while`: the answer's field and
            // the values for which the poll goes on (LLP 1133.016 D15 item 3).
            struct slice poll_option = {};
            struct json poll_name = json_member(value, TEXT("option"));
            bool named = json_is_text(value, &poll_option) || json_is_text(&poll_name, &poll_option);
            struct json default_value = json_member(value, TEXT("default"));
            struct json during = json_member(value, TEXT("while"));
            bool poll_ok = named && subst_has_option(options, poll_option)
                           && (subst_is_null(&default_value) || subst_is_number(&default_value))
                           && subst_poll_while_ok(&during);
            TRY(subst_check(
                poll_ok, name,
                TEXT("`poll` names one of its options, or is {\"option\", \"default\", \"while\"}: a default "
                     "period, and the answer's values it goes on for"),
                error));
        } else if (slice_is(field, "overlays")) {
            // The implementation lays the agent's preferred value over its
            // own answer, since what it does next depends on it (LLP
            // 1133.016 §9: a download started while `downloadable`).
            TRY(subst_check(subst_is_text(value, TEXT("implementation")), name,
                            TEXT("`overlays` is \"implementation\""), error));
        } else if (slice_is(field, "download")) {
            // A send that may start a download (LLP 1133.016 D5, D10): the
            // availability it starts one in, and what the call needs then.
            TRY(subst_check(subst_member_string(value, TEXT("when")), name,
                            TEXT("`download` names the availability `when` it starts one"), error));
        } else if (slice_is(field, "handlers")) {
            // The field path in a call's options that names data sources its
            // implementation may run (`invoke`, LLP 1133.016 D15 item 1); and
            // the handle option whose handlers a call's own handles take.
            struct slice handler_path;
            TRY(subst_check(json_is_text(value, &handler_path), name, TEXT("`handlers` is a field path"),
                            error));
        } else if (slice_is(field, "kept")) {
            // A live source whose last fresh answer seeds the next launch's
            // first frame (LLP 1133.015 D4, LLP 1027 D4).
            TRY(subst_check(value->kind == JSON_BOOL && subst_member_bool(entry, TEXT("live"), true)
                                && subst_member_present(entry, TEXT("source")),
                            name, TEXT("`kept` is true or false, on a live source"), error));
        } else if (slice_is(field, "callbacks")) {
            // The handler options a pending call may call back through
            // `invoke`, each marked `final` when, once called, it holds the
            // call against its cancel (LLP 1133.034 D16 item 1).
            TRY(subst_check(subst_callbacks_ok(options, value), name,
                            TEXT("`callbacks` names its handler options, each `{}` or `{\"final\": true}`"),
                            error));
        } else if (slice_is(field, "adopts")) {
            // The package view whose press the web's call adopts (D16 item 7).
            struct slice view_name = {};
            bool adopts_ok = json_is_text(value, &view_name) && subst_member_present(&views, view_name);
            TRY(subst_check(adopts_ok, name, TEXT("`adopts` names one of the interface's views"), error));
        } else if (slice_is(field, "methods")) {
            // The dictionaries of each payment method, by `supportedMethods`
            // (D16 item 4): the keys of its `data` and of a modifier's, the
            // grant line it needs, the targets that have it, the keys that
            // exclude one another, and the keys refused with a code.
            TRY(subst_check(
                subst_methods_ok(value), name,
                TEXT("`methods` gives each method's `grant`, and lists its `data`, `modifier`, `targets` "
                     "and `exclusive` keys"),
                error));
        } else if (slice_is(field, "params")) {
            // A send's positional parameters, each one of its options in
            // order, and the group of sends whose calls land in the order
            // they were made (LLP 1133.006 D8 item 1, D2): the binding's.
            struct json_list *params = json_is_array(value);
            TRY(subst_check(params && subst_all_options(options, *params) && options.count == params->count,
                            name, TEXT("`params` lists every one of its options, in order"), error));
            keep = false;
        } else if (slice_is(field, "sequence")) {
            struct slice group = {};
            TRY(subst_check(json_is_text(value, &group), name,
                            TEXT("`sequence` names the group its calls are ordered in"), error));
            keep = false;
        } else if (slice_is(field, "handlersFrom")) {
            TRY(subst_check(subst_handle_option(options, value), name,
                            TEXT("`handlersFrom` names one of its handle options"), error));
        } else {
            keep = false;
        }
        if (!keep)
            continue;
        struct slice key = slice_is(field, "grants") ? TEXT("nameGrants") : field;
        json_set(&result, key, json_clone(*value));
    }

    *out = json_print(result);
    return true;
}
