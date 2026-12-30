// contract/cli/src/agent_manifest.rs and web/src/agent_manifest.rs (LLP 1213.001)
#include "agent-manifest.h"
#include "../driver/driver.h"

static struct json route_entry(const struct plan *plan, const struct routes_row *route, struct slice query) {
    struct slice pattern = plan_str(plan, route->pattern);
    struct slice_list path = slice_split(pattern, TEXT("/"));
    struct slice_list params = {};
    EACH (part, path) {
        struct slice name;
        if (slice_strip_prefix(*part, TEXT(":"), &name)) {
            PUSH(&params, name);
            *part = format("{{{}}}", name);
        }
    }
    struct json parent = json_null();
    if (route->parent.some)
        parent = json_text(plan_str(plan, plan->routes.at[route->parent.value].name));
    return OBJECT({TEXT("name"), json_text(plan_str(plan, route->name))},
                  {TEXT("pattern"), json_text(pattern)},
                  {TEXT("url_template"), json_text(format("{}{}", slice_join(path, TEXT("/")), query))},
                  {TEXT("path_params"), json_texts(params)},
                  {TEXT("parent"), parent},
                  {TEXT("tab"), json_bool(route->tab)},
                  {TEXT("render"), json_text(render_policy_name(route->render))},
                  {TEXT("activate"), json_text(activate_policy_name(route->activate))});
}

static struct slice string_at(const struct json *value, struct slice key) {
    struct json x = json_member(value, key);
    return x.kind == JSON_STRING ? x.string : TEXT("");
}

static struct json typed(const char *name) {
    return OBJECT({TEXT("type"), json_text(slice_of(name))});
}

static void object_members(struct json *schema, struct json properties, struct slice_list required) {
    json_set(schema, TEXT("type"), json_text(TEXT("object")));
    json_set(schema, TEXT("properties"), properties);
    json_set(schema, TEXT("required"), json_texts(required));
    json_set(schema, TEXT("additionalProperties"), json_bool(false));
}

struct schemas {
    const struct plan *plan;
    struct slice_set seen;
    struct slice_list queue;
    bool untrusted;
};

static struct json type_schema(struct schemas *schemas, uint32_t ty, bool input, struct json face) {
    const struct plan *plan = schemas->plan;
    const struct types_row *row = &plan->types.at[ty];
    struct slice title = string_at(&face, TEXT("title"));
    struct slice description = string_at(&face, TEXT("description"));
    struct json schema = json_object();
    if (description.length)
        json_set(&schema, TEXT("description"), json_text(description));
    switch (row->kind) {
    case TYPE_KIND_NUMBER: {
        bool integer = slice_is(string_at(&face, TEXT("type")), "integer");
        json_set(&schema, TEXT("type"), json_text(integer ? TEXT("integer") : TEXT("number")));
        break;
    }
    case TYPE_KIND_BOOL:
        json_set(&schema, TEXT("type"), json_text(TEXT("boolean")));
        break;
    case TYPE_KIND_UNIT:
        json_set(&schema, TEXT("type"), json_text(TEXT("null")));
        break;
    case TYPE_KIND_STRING:
        json_set(&schema, TEXT("type"), json_text(TEXT("string")));
        if (row->fields.len) {
            struct slice_list values = {};
            for (uint32_t i = 0; i < row->fields.len; ++i)
                PUSH(&values, plan_str(plan, plan_field(plan, row->fields.start + i)->name));
            json_set(&schema, TEXT("enum"), json_texts(values));
        } else if (!input) {
            schemas->untrusted = true;
        }
        break;
    case TYPE_KIND_OPTION:
    case TYPE_KIND_LIST: {
        struct json elem = row->elem.some ? type_schema(schemas, row->elem.value, input, json_null())
                                          : typed("null");
        if (row->kind == TYPE_KIND_OPTION) {
            json_set(&schema, TEXT("anyOf"), JSON_LIST(elem, typed("null")));
        } else {
            json_set(&schema, TEXT("type"), json_text(TEXT("array")));
            json_set(&schema, TEXT("items"), elem);
            struct u32_option max = plan_list_maximum(plan, ty);
            if (max.some)
                json_set(&schema, TEXT("maxItems"), json_u64(max.value));
        }
        break;
    }
    case TYPE_KIND_RECORD: {
        if (!title.length)
            title = plan_str(plan, row->name);
        // Only object titles reachable from public schemas enter the shape list.
        if (title.length && slice_set_add(&schemas->seen, title))
            PUSH(&schemas->queue, title);
        struct json properties = json_object();
        struct slice_list required = {};
        for (uint32_t i = 0; i < row->fields.len; ++i) {
            uint32_t id = row->fields.start + i;
            const struct fields_row *field = plan_field(plan, id);
            struct slice name = plan_str(plan, field->name);
            json_set(&properties, name, type_schema(schemas, field->ty, input, json_null()));
            if (!input || !plan_default_for(plan, id))
                PUSH(&required, name);
        }
        object_members(&schema, properties, required);
        break;
    }
    }
    if (title.length)
        json_set(&schema, TEXT("title"), json_text(title));
    return schema;
}

static struct json output_schema(struct schemas *schemas, struct u32_option returns) {
    struct json value = typed("null");
    if (returns.some) {
        uint32_t ty = schemas->plan->derives.at[returns.value].ty;
        struct json result = type_schema(schemas, ty, false, json_null());
        value = OBJECT({TEXT("anyOf"), JSON_LIST(result, typed("null"))},
                       {TEXT("description"), json_text(TEXT("What the tool returns; null when refused."))});
    }
    struct json outcome = typed("string"), certainty = typed("string"), skipped = typed("array");
    json_set(&outcome, TEXT("enum"), json_texts(TEXTS(TEXT("ok"), TEXT("failed"), TEXT("superseded"),
                                                     TEXT("timeout"), TEXT("interrupted"), TEXT("refused"))));
    json_set(&certainty, TEXT("enum"), json_texts(TEXTS(TEXT("none"), TEXT("applied"), TEXT("uncertain"))));
    json_set(&skipped, TEXT("items"), typed("string"));
    struct json properties = OBJECT({TEXT("outcome"), outcome}, {TEXT("certainty"), certainty},
                                    {TEXT("reason"), typed("string")}, {TEXT("stale"), typed("boolean")},
                                    {TEXT("skipped"), skipped}, {TEXT("value"), value},
                                    {TEXT("message"), typed("string")});
    struct json schema = json_object();
    object_members(&schema, properties, TEXTS(TEXT("outcome"), TEXT("certainty"), TEXT("reason"), TEXT("stale"),
                                             TEXT("skipped"), TEXT("value"), TEXT("message")));
    return schema;
}

static bool sends(const struct plan *plan, const struct actions_row *action) {
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, action->body)))
        if (step->ok && step->value.op == OPCODE_SEND)
            return true;
    return false;
}

static bool tool_entry(struct schemas *schemas, uint32_t i, struct web_tool_list *tools, struct slice *error) {
    const struct plan *plan = schemas->plan;
    const struct tools_row *row = &plan->tools.at[i];
    struct slice raw = plan_str(plan, row->face);
    if (!raw.length)
        return true;
    struct slice name = plan_str(plan, row->name), why;
    struct json face;
    if (!json_parse(raw, &face, &why)) {
        *error = format("tool `{}` has malformed face JSON: {}", name, why);
        return false;
    }
    if (face.kind != JSON_OBJECT) {
        *error = format("tool `{}` face must be a JSON object", name);
        return false;
    }
    // Check stamped faces even when their doors will exclude them from publication.
    struct slice digest = faces_face_digest(plan, i, &face);
    const struct json *stamp = json_get(&face, TEXT("digest"));
    if (stamp && stamp->kind != JSON_STRING) {
        *error = format("tool `{}` face `digest` must be a string", name);
        return false;
    }
    if (stamp && !slice_equal(stamp->string, digest)) {
        *error = format("tool `{}` face digest mismatch: stamped `{}`, expected `{}`", name, stamp->string, digest);
        return false;
    }
    struct slice consequence = plan_str(plan, row->consequence);
    struct slice description = plan_str(plan, row->description);
    if (slice_is(consequence, "destroys") || slice_characters(name) > 128 || !slice_trim(description).length)
        return true;
    struct json declared = json_member(&face, TEXT("doors"));
    struct slice_list doors = {};
    if (declared.kind == JSON_ARRAY) {
        EACH (door, declared.array)
            if (door->kind == JSON_STRING)
                PUSH(&doors, door->string);
    } else {
        doors = TEXTS(TEXT("apple"), TEXT("android"), TEXT("web"));
    }
    if (!slice_list_has(doors, TEXT("web")))
        return true;
    struct slice title = string_at(&face, TEXT("title"));
    struct json parameters = json_member(&face, TEXT("parameters"));
    const struct actions_row *action = plan_action(plan, row->action);
    struct json properties = json_object(), entities = json_object();
    struct slice_list required = {};
    for (uint32_t k = 0; k < action->params.len; ++k) {
        const struct params_row *param = plan_param(plan, action->params.start + k);
        struct slice key = plan_str(plan, param->name);
        struct json info = json_member(&parameters, key);
        struct json entity = json_member(&info, TEXT("entity"));
        if (entity.kind == JSON_STRING)
            json_set(&entities, key, entity);
        json_set(&properties, key, type_schema(schemas, param->ty, true, info));
        PUSH(&required, key);
    }
    struct json input = json_object();
    object_members(&input, properties, required);
    schemas->untrusted = false;
    struct json output = output_schema(schemas, row->returns);
    bool readonly = slice_is(consequence, "reads") && !sends(plan, action);
    bool consequential = slice_is(consequence, "writes") && !(row->additive && row->closed);
    struct json hints = OBJECT({TEXT("read_only_hint"), json_bool(readonly)},
                               {TEXT("consequential_hint"), json_bool(consequential)},
                               {TEXT("untrusted_content_hint"), json_bool(schemas->untrusted)});
    struct json entry = OBJECT({TEXT("name"), json_text(name)}, {TEXT("title"), json_text(title.length ? title : name)},
                       {TEXT("description"), json_text(description)}, {TEXT("consequence"), json_text(consequence)},
                       {TEXT("additive"), json_bool(row->additive)}, {TEXT("idempotent"), json_bool(row->idempotent)},
                       {TEXT("closed"), json_bool(row->closed)}, {TEXT("has_available_guard"), json_bool(row->available.some)},
                       {TEXT("has_fails_guard"), json_bool(row->fails.some)}, {TEXT("input_schema"), input},
                       {TEXT("parameter_entities"), entities}, {TEXT("output_schema"), output},
                       {TEXT("annotations"), hints}, {TEXT("doors"), json_texts(doors)},
                       {TEXT("face_digest"), json_text(digest)});
    PUSH(tools, {i, entry});
    return true;
}

static bool offered(struct schemas *schemas, struct web_tool_list *tools, struct slice *error) {
    for (uint32_t i = 0; i < schemas->plan->tools.count; ++i)
        TRY(tool_entry(schemas, i, tools, error));
    return true;
}

bool web_agent_tools(const struct plan *plan, struct web_tool_list *tools, struct slice *error) {
    struct schemas schemas = {.plan = plan};
    return offered(&schemas, tools, error);
}

static struct json shapes(struct schemas *schemas) {
    const struct plan *plan = schemas->plan;
    struct slice_u32_map records = {};
    if (schemas->queue.count) {
        EACH (type, plan->types) {
            if (type->kind != TYPE_KIND_RECORD)
                continue;
            struct slice name = plan_str(plan, type->name);
            if (name.length && !slice_u32_map_has(records, name))
                slice_u32_map_put(&records, name, (uint32_t)(type - plan->types.at));
        }
    }
    struct slice_json_map entries = {};
    for (uint32_t i = 0; i < schemas->queue.count; ++i) {
        struct slice name = schemas->queue.at[i];
        const uint32_t *ty = slice_u32_map_get(records, name);
        if (ty) {
            struct json schema = type_schema(schemas, *ty, true, json_null());
            slice_json_map_put(&entries, name, OBJECT({TEXT("name"), json_text(name)}, {TEXT("schema"), schema}));
        }
    }
    struct json_list list = {};
    EACH (shape, entries)
        PUSH(&list, shape->value);
    return json_array(list);
}

static bool public_manifest(const struct plan *plan, struct slice *bytes, struct slice *error) {
    struct slice_set unique = {};
    EACH (param, plan->query_params)
        slice_set_add(&unique, plan_str(plan, param->name));
    struct slice_list params = {.at = unique.at, .count = unique.count};
    struct slice query = params.count ? format("{{?{}}}", slice_join(params, TEXT(","))) : TEXT("");
    struct json_list routes = {}, tools = {};
    EACH (route, plan->routes)
        if (!route->notfound)
            PUSH(&routes, route_entry(plan, route, query));
    struct schemas schemas = {.plan = plan};
    struct web_tool_list selected = {};
    TRY(offered(&schemas, &selected, error));
    EACH (tool, selected)
        PUSH(&tools, tool->entry);
    struct json body = OBJECT({TEXT("schema_version"), json_u64(1)}, {TEXT("app_id"), json_text(plan->app_id)},
                              {TEXT("routes"), json_array(routes)}, {TEXT("query_params"), json_texts(params)},
                              {TEXT("shapes"), shapes(&schemas)}, {TEXT("tools"), json_array(tools)});
    struct sha256 hash = sha256_start();
    sha256_add(&hash, TEXT("exact3.agent.manifest.v1\0"));
    sha256_add(&hash, faces_canonical(&body));
    struct u8_x32 digest = sha256_finish(&hash);
    json_set(&body, TEXT("manifest_digest"), json_text(hex_text(digest.at, sizeof digest.at)));
    *bytes = json_print(body);
    return true;
}

static bool overlap(struct slice name, struct slice *error) {
    *error = format("Agent manifest sidecar overlaps existing output `{}` (.well-known/exact-agent.json)", name);
    return false;
}

bool web_agent_manifest(const struct plan *plan, struct web_assets *assets, struct slice *error) {
    struct slice path = TEXT(".well-known/exact-agent.json"), bytes;
    if (!public_manifest(plan, &bytes, error)) {
        *error = format("Cannot build agent manifest: {}", *error);
        return false;
    }
    EACH (file, assets->files)
        if (slice_equal(route_pages_folded(file->key), path))
            return overlap(file->key, error);
    EACH (file, assets->fingerprints)
        if (slice_equal(route_pages_folded(file->key), path))
            return overlap(file->key, error);
    slice_slice_map_put(&assets->files, path, bytes);
    return true;
}
