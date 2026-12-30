// contract/cli/src/reach.rs
#include "driver.h"

static const struct slice DOORS_1[] = {TEXT("apple"), TEXT("android"), TEXT("web")};
static const struct slice_list DOORS = {(void *)DOORS_1, 3, 0};

// The text of a value, or empty when it is not text.
static struct slice_option reach_as_text(const struct json *x) {
    struct slice text = {};
    return json_is_text(x, &text) ? (struct slice_option){true, text} : (struct slice_option){};
}

static struct slice reach_text(const struct json *x) {
    return reach_as_text(x).value;
}

// `x["key"]` as text, when x is an object that has it as text.
static struct slice_option reach_text_member(const struct json *x, struct slice key) {
    if (!x)
        return (struct slice_option){};
    struct json member = json_member(x, key);
    return reach_as_text(&member);
}

// `x[index]`, or null.
static struct json reach_element(const struct json *x, size_t index) {
    const struct json *item = json_at(x, index);
    return item ? *item : (struct json){};
}

static struct compile_error_list reach_refused(struct slice path, struct slice id, struct slice message) {
    struct compile_error_list errors = {};
    PUSH(&errors, ((struct compile_error){TEXT("app"), id, message, {}, {true, path}, {}}));
    return errors;
}

static struct compile_error_list reach_actor_refused(struct slice path, struct slice app_root,
                                                     struct slice message) {
    struct compile_error_list errors =
        reach_refused(path, TEXT("app-manifest"), format("/dataActor: {}", message));
    errors.at[0].file = (struct slice_option){true, path_join(app_root, TEXT("app.json"))};
    return errors;
}

// Whether the manifest declares a background task of this name.
static bool reach_background_task(const struct json *manifest, struct slice name) {
    struct json tasks_value = json_member(manifest, TEXT("background_tasks"));
    const struct json_list *tasks = json_is_array(&tasks_value);
    if (!tasks)
        return false;
    EACH (task, *tasks) {
        struct json handler = json_member(task, TEXT("handler"));
        struct slice_option text = reach_as_text(&handler);
        if (text.some && slice_equal(text.value, name))
            return true;
    }
    return false;
}

static bool reach_uses(const struct plan *plan, struct slice extension) {
    EACH (m, plan->modules) {
        if (slice_equal(plan_str(plan, m->extension), extension))
            return true;
    }
    return false;
}

// A module's substitute as JSON; a substitute that does not parse is null.
static struct json reach_substitute(struct slice text) {
    struct json value = {};
    struct slice error = {};
    return json_parse(text, &value, &error) ? value : (struct json){};
}

// A parameter's name is the first element of its entry in the tool's signature.
static bool reach_names_param(struct json_list params, struct slice name) {
    EACH (p, params) {
        struct json first = reach_element(p, 0);
        struct slice_option text = reach_as_text(&first);
        if (text.some && slice_equal(text.value, name))
            return true;
    }
    return false;
}

// reach.rs:16-156
bool reach_from_manifest(struct slice path, struct slice app_root, const struct ast_file *file,
                         struct plan *plan, const struct manifest *manifest,
                         const struct sources_sources *sources, struct compile_error_list *error) {
    TRY(auth_check_build(path, app_root, file, plan, manifest->declared ? manifest : nullptr, sources,
                         error));
    if (!manifest->declared)
        return true;
    if (sources->watch_entry && path_is_file(path_join(app_root, TEXT("app.ts"))))
        TRY(watch_check_app_sources(file, plan, sources, error));
    struct slice_list actor = manifest_data_actor(manifest);
    if (actor.count && !sources->watch_entry) {
        struct slice message = {};
        if (!manifest_admit_data_actor(manifest, !ast_file_collections(file).count, true, &message)) {
            *error = reach_actor_refused(path, app_root, message);
            return false;
        }
        EACH (route, plan->routes) {
            if (route->render == RENDER_POLICY_BUILD) {
                *error =
                    reach_actor_refused(path, app_root,
                                        TEXT("Remove dataActor or use runtime rendering. A session actor "
                                             "cannot run during render=build."));
                return false;
            }
        }
        EACH (name, actor) {
            if (reach_background_task(&manifest->json, *name)) {
                *error = reach_actor_refused(
                    path, app_root,
                    format("`{}` needs a foreground session. Use a separate background handler.", *name));
                return false;
            }
            if (!slice_list_has(queries_app_source_names(plan), *name)
                || !path_is_file(path_join(app_root, TEXT("app.ts")))) {
                *error = reach_actor_refused(
                    path, app_root,
                    format("Declare `{}` as an app source in Contract and export it from app.ts.", *name));
                return false;
            }
        }
    }
    if (plan->app_id.length && !slice_equal(plan->app_id, manifest->id)) {
        *error =
            reach_refused(path, TEXT("app-identity"),
                          format("the plan names app {}, but app.json names {}", plan->app_id, manifest->id));
        return false;
    }
    // LLP 1075.003.000.001 section 4.3: each hatch word with the platforms that handle it, under the
    // plan's signature. A host calls a word only where the plan says its platform handles it.
    struct slice_u16_pair_list rows = {};
    struct slice message = {};
    if (!native_hatch_rows(manifest, &rows, &message)) {
        *error = reach_refused(path, TEXT("app-manifest"), message);
        return false;
    }
    EACH (row, rows)
        plan_add_hatch(plan, row->first, row->second);
    // Manifest launch URLs and tool faces describe the main app. A separate entry still owns its own
    // modules and shares the app's identity.
    bool main_entry = !sources->watch_entry && !slice_is(plan->surface, "terminal");
    const struct json *shortcut_value = json_get(&manifest->json, TEXT("shortcuts"));
    const struct json_list *shortcut_array = shortcut_value ? json_is_array(shortcut_value) : nullptr;
    bool has_shortcuts = main_entry && shortcut_array && shortcut_array->count;
    struct json_list shortcuts = {};
    if (has_shortcuts)
        shortcuts = json_list_clone(*shortcut_array);
    bool root = reach_navigation_root(file);
    if (!root && (has_shortcuts || reach_uses(plan, TEXT("quick-actions")))) {
        *error = reach_refused(
            path, TEXT("quick-actions-root"),
            TEXT("a quick action opens its url at the navigation root, and the root component's "
                 "outermost node has no `navigate=` (docs/recipes/navigation-stack.md)"));
        return false;
    }
    if (!root && reach_uses(plan, TEXT("search-index"))) {
        *error =
            reach_refused(path, TEXT("search-index-root"),
                          TEXT("a search result opens its entry's url at the navigation root, and the root "
                               "component's outermost node has no `navigate=` "
                               "(docs/recipes/navigation-stack.md)"));
        return false;
    }
    // The agent's substitute shows the manifest's items before the app's (LLP 1133.023 section 10), as the
    // platform does.
    if (has_shortcuts) {
        for (size_t i = 0; i < plan->modules.count; i++) {
            const struct modules_row *row = &plan->modules.at[i];
            if (!slice_is(plan_str(plan, row->extension), "quick-actions"))
                continue;
            struct json sub = reach_substitute(plan_str(plan, row->substitute));
            if (json_member(&sub, TEXT("shortcuts")).kind == JSON_NULL)
                continue;
            json_set(&sub, TEXT("manifest"), json_array(json_list_clone(shortcuts)));
            plan_set_module_substitute(plan, i, json_print(sub));
        }
    }
    // The synthetic store's catalogue (LLP 1133.015 section 9): the products the agent's purchases sell,
    // which each name's substitute carries and the runner hands the implementation bound under the agent.
    const struct json *purchases = json_get(&manifest->json, TEXT("purchases"));
    const struct json *catalog_at = purchases ? json_get(purchases, TEXT("catalog")) : nullptr;
    if (catalog_at) {
        struct json catalog = {};
        struct slice catalog_error = {};
        if (!reach_catalog(app_root, catalog_at, &catalog, &catalog_error)) {
            *error = reach_refused(path, TEXT("purchases-catalog"), catalog_error);
            return false;
        }
        for (size_t i = 0; i < plan->modules.count; i++) {
            const struct modules_row *row = &plan->modules.at[i];
            if (!slice_is(plan_str(plan, row->extension), "purchases"))
                continue;
            struct json sub = reach_substitute(plan_str(plan, row->substitute));
            json_set(&sub, TEXT("catalog"), json_clone(catalog));
            plan_set_module_substitute(plan, i, json_print(sub));
        }
    }
    const struct json *intents = main_entry ? json_get(&manifest->json, TEXT("intents")) : nullptr;
    if (intents) {
        struct slice_slice_pair fault = {};
        if (!reach_faces(intents, plan, &fault)) {
            *error = reach_refused(path, fault.first, fault.second);
            return false;
        }
    }
    plan->app_id = manifest->id;
    return true;
}

// reach.rs:160-181
bool reach_catalog(struct slice app_root, const struct json *at, struct json *out, struct slice *error) {
    struct slice file = {};
    if (!json_is_text(at, &file)) {
        *error = TEXT("`purchases.catalog` names a JSON file beside app.json");
        return false;
    }
    struct slice text = {};
    struct file_error read_error = {};
    if (!file_read_text(path_join(app_root, file), &text, &read_error)) {
        *error = format("`purchases.catalog`: {}: {}", file, read_error.text);
        return false;
    }
    struct json items = {};
    struct slice parse_error = {};
    if (!json_parse(text, &items, &parse_error)) {
        *error = format("`purchases.catalog`: {}: {}", file, parse_error);
        return false;
    }
    const struct json_list *list = json_is_array(&items);
    if (!list) {
        *error = format("`purchases.catalog`: {} is a list of ItemDetails", file);
        return false;
    }
    struct slice_set ids = {};
    EACH (item, *list) {
        struct json id_value = json_member(item, TEXT("itemId"));
        struct slice id = reach_text(&id_value);
        struct json type_value = json_member(item, TEXT("type"));
        bool typed = slice_in(reach_text(&type_value), "product", "subscription");
        struct json price = json_member(item, TEXT("price"));
        struct json currency = json_member(&price, TEXT("currency"));
        struct json price_value = json_member(&price, TEXT("value"));
        bool priced = reach_as_text(&currency).some && reach_as_text(&price_value).some;
        struct json title = json_member(item, TEXT("title"));
        if (id.length == 0 || !reach_as_text(&title).some || !typed || !priced || !slice_set_add(&ids, id)) {
            *error = format("`purchases.catalog`: {}: each item has a unique `itemId`, a `title`, a `type` "
                            "(product or subscription) and a `price` {{currency, value}}; `{}` does not",
                            file, json_print(*item));
            return false;
        }
    }
    *out = items;
    return true;
}

// reach.rs:188-283
bool reach_faces(const struct json *intents, struct plan *plan, struct slice_slice_pair *error) {
    const struct json *entities = json_get(intents, TEXT("entities"));
    const struct slice_json_map *kinds = entities ? json_is_object(entities) : nullptr;
    const struct json *tools_value = json_get(intents, TEXT("tools"));
    const struct slice_json_map *tools = tools_value ? json_is_object(tools_value) : nullptr;
    if (!tools)
        return true;
    EACH (tool, *tools) {
        struct slice name = tool->key;
        const struct json *face = &tool->value;
        size_t i = 0;
        while (i < plan->tools.count && !slice_equal(plan_str(plan, plan->tools.at[i].name), name))
            i++;
        if (i == plan->tools.count) {
            *error = (struct slice_slice_pair){
                TEXT("intents-tool"),
                format("intents.tools names `{}`, and the app has no `tool {}` line", name, name)};
            return false;
        }
        struct json signature = faces_tool_signature(plan, i);
        struct json consequence = json_member(&signature, TEXT("consequence"));
        bool destroys = slice_is(reach_text(&consequence), "destroys");
        struct slice_list doors = {};
        const struct json *doors_value = json_get(face, TEXT("doors"));
        const struct json_list *door_array = doors_value ? json_is_array(doors_value) : nullptr;
        if (door_array) {
            EACH (door, *door_array) {
                struct slice text = {};
                if (json_is_text(door, &text))
                    PUSH(&doors, text);
            }
        } else if (destroys) {
            PUSH(&doors, TEXT("apple"));
        } else {
            EXTEND(&doors, DOORS);
        }
        EACH (door, doors) {
            if (!slice_list_has(DOORS, *door)) {
                *error = (struct slice_slice_pair){
                    TEXT("intents-door"),
                    format("tool `{}`'s face names door `{}`; the doors are apple, android and web", name,
                           *door)};
                return false;
            }
        }
        EACH (door, doors) {
            if (destroys && !slice_is(*door, "apple")) {
                *error = (struct slice_slice_pair){
                    TEXT("intents-destroys-door"),
                    format(
                        "tool `{}` destroys, and the {} door has no confirmation the person answers, so its "
                        "face may not name it",
                        name, *door)};
                return false;
            }
        }
        // WebMCP's limits (https://webmachinelearning.github.io/webmcp/); App Intents takes an empty
        // `IntentDescription` and any name. A `tool` line's name is already within WebMCP's characters.
        if (slice_list_has(doors, TEXT("web"))) {
            struct json description_value = json_member(&signature, TEXT("description"));
            struct slice description = reach_text(&description_value);
            if (slice_trim(description).length == 0) {
                *error = (struct slice_slice_pair){
                    TEXT("intents-web-description"),
                    format(
                        "tool `{}`'s face reaches the web door, and its description is blank: write what the "
                        "tool does between its `tool` line's quotes, which an agent reads to choose it "
                        "(WebMCP "
                        "§4.2 requires a description), or leave web out of the face's `doors`",
                        name)};
                return false;
            }
            uint32_t length = slice_characters(name);
            if (length > 128) {
                *error = (struct slice_slice_pair){
                    TEXT("intents-web-name"),
                    format(
                        "tool `{}`'s face reaches the web door, and its name is {} characters: a WebMCP tool "
                        "name is at most 128 (WebMCP §3, tool definition), so shorten the `tool` "
                        "line's "
                        "name, or leave web out of the face's `doors`",
                        name, length)};
                return false;
            }
        }
        const struct json *declared_value = json_get(face, TEXT("parameters"));
        const struct slice_json_map *declared = declared_value ? json_is_object(declared_value) : nullptr;
        struct json params_value = json_member(&signature, TEXT("parameters"));
        const struct json_list *params_array = json_is_array(&params_value);
        struct json_list params = params_array ? *params_array : (struct json_list){};
        EACH (p, params) {
            struct json first = reach_element(p, 0);
            struct json second = reach_element(p, 1);
            struct slice pname = reach_text(&first);
            struct slice ty = reach_text(&second);
            const struct json *said = declared ? slice_json_map_get(*declared, pname) : nullptr;
            struct slice_option entity = reach_text_member(said, TEXT("entity"));
            struct slice_option integer = reach_text_member(said, TEXT("type"));
            struct slice why = {};
            bool wrong = true;
            if (integer.some && (!slice_is(integer.value, "integer") || !slice_is(ty, "number")))
                why = TEXT("`type` may only be `integer`, on a number");
            else if (slice_is(ty, "string") && entity.some
                     && !(kinds && slice_json_map_has(*kinds, entity.value)))
                why = TEXT("its entity kind is not in intents.entities");
            else if (entity.some && !slice_is(ty, "string"))
                why = TEXT("only a string may name an entity");
            else if (slice_in(ty, "string", "number", "bool"))
                wrong = false;
            else
                why = TEXT("a face's parameter is a string, number or bool");
            if (wrong) {
                *error = (struct slice_slice_pair){
                    TEXT("intents-face-type"),
                    format("tool `{}`'s parameter `{}` ({}): {}", name, pname, ty, why)};
                return false;
            }
        }
        if (declared) {
            EACH (entry, *declared) {
                if (!reach_names_param(params, entry->key)) {
                    *error = (struct slice_slice_pair){
                        TEXT("intents-face-type"),
                        format("tool `{}`'s face names parameter `{}`, which its action does not take", name,
                               entry->key)};
                    return false;
                }
            }
        }
        struct json returns_value = json_member(&signature, TEXT("returns"));
        struct slice_option returns = reach_as_text(&returns_value);
        if (returns.some && !slice_in(returns.value, "string", "number", "bool")) {
            *error = (struct slice_slice_pair){
                TEXT("intents-face-type"),
                format("tool `{}` returns {}; a face's tool returns a string, number or bool", name,
                       returns.value)};
            return false;
        }
        struct json updated = json_clone(*face);
        json_set(&updated, TEXT("doors"), json_texts(doors));
        json_set(&updated, TEXT("digest"), json_text(faces_face_digest(plan, i, &updated)));
        plan_set_tool_face(plan, i, json_print(updated));
    }
    return true;
}

// reach.rs:286-294
bool reach_navigation_root(const struct ast_file *file) {
    if (!file->components.count)
        return false;
    const struct ast_component *root = &file->components.at[0];
    EACH (n, root->view) {
        if (n->kind != AST_NODE_ELEMENT)
            continue;
        EACH (a, n->element.attrs) {
            if (slice_is(a->name, "navigate"))
                return true;
        }
    }
    return false;
}
