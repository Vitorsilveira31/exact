// web/src/world.rs and world_surface.rs (LLP 1009 D17).
#include "world.h"
#include "witness.h"
#include "drawing.h"
#include "world-module.h"
#include "resources.h"
#include "actions.h"
#include "emit-expr.h"
#include "publish.h"
#include "../core-plan/core-plan.h"
#include "../filesystem/directory.h"

struct web_worlds {
    struct slice_set names, single, outcomes;
    struct slice_json_map messages;
    struct slice_slice_map bundles;
    struct u32_slice_map options;
    struct u32_set scaled;
    bool cursor, values, metrics, late, sending;
};

static bool refuse(struct slice *error, struct slice why) {
    *error = why;
    return false;
}

static struct slice publish(struct web_projection *page, struct slice_slice_map files) {
    struct slice base = format("worlds/{}", web_artifact_digest(files));
    EACH (file, files)
        slice_slice_map_put(&page->assets.files, format("{}/{}", base, file->key), file->value);
    return format("/{}/embed.mjs", base);
}

static struct json fonts(struct web_projection *page) {
    struct json_list faces = {};
    EACH (family, page->plan->families) {
        for (uint32_t i = 0; i < family->faces.len; i++) {
            const struct faces_row *face = plan_face(page->plan, family->faces.start + i);
            struct slice source = plan_str(page->plan, face->source);
            struct slice url = web_asset_url_for(&page->assets.urls, source);
            struct json weights = JSON_LIST(json_u64(face->weight), json_u64(face->weight_max));
            struct json row = OBJECT({TEXT("family"), json_text(plan_str(page->plan, family->name))},
                                     {TEXT("url"), json_text(url)}, {TEXT("weight"), weights},
                                     {TEXT("italic"), json_bool(face->italic)});
            PUSH(&faces, row);
        }
    }
    return json_array(faces);
}

static bool surface_options(struct web_projection *page, uint32_t id, uint32_t row,
                            struct slice *error) {
    const struct surfaces_row *surface = plan_surface(page->plan, id);
    struct json_list args = {};
    for (uint32_t i = 0; i < surface->args.len; i++) {
        const struct surface_args_row *arg = plan_surface_arg(page->plan, surface->args.start + i);
        struct slice name = plan_str(page->plan, arg->name);
        struct slice type = web_surface_type(page->sites, id, i);
        if (!type.length)
            return refuse(error, format("Missing the checked type for surface argument {}", name));
        struct json pair = JSON_LIST(json_text(name), json_text(type));
        PUSH(&args, pair);
    }
    struct json options = OBJECT({TEXT("row"), json_u64(row)}, {TEXT("args"), json_array(args)},
                                 {TEXT("fonts"), fonts(page)});
    u32_slice_map_put(&page->worlds->options, id, json_print(options));
    return true;
}

static bool declarations(const struct json *manifest, struct slice_slice_map *drawers,
                         struct slice *error) {
    const struct json *worlds = json_get(manifest, TEXT("worlds"));
    if (worlds) {
        if (worlds->kind != JSON_OBJECT)
            return refuse(error, TEXT("worlds needs an object keyed by surface name"));
        EACH (row, worlds->object) {
            if (row->value.kind != JSON_STRING || !row->value.string.length)
                return refuse(error, format("World {}: declare a non-empty crate name", row->key));
            if (slice_contains(row->value.string, TEXT("::")))
                return refuse(error, format("worlds.{} names a Rust type. Move it to surfaces.", row->key));
        }
    }
    const struct json *rows = json_get(manifest, TEXT("surfaces"));
    if (!rows)
        return true;
    if (rows->kind != JSON_OBJECT)
        return refuse(error, TEXT("surfaces must be an object mapping canvas surface names to Rust types"));
    EACH (row, rows->object) {
        if (row->value.kind != JSON_STRING || !slice_contains(row->value.string, TEXT("::")))
            return refuse(error, format("surfaces.{} must name a crate and its type", row->key));
        if (!slice_trim(row->key).length)
            return refuse(error, format("surfaces needs a canvas surface name for {}", row->value.string));
        if (worlds && json_get(worlds, row->key))
            return refuse(error, format("{:?} is in \"surfaces\" and in \"worlds\". Keep one.", row->key));
        slice_slice_map_put(drawers, row->key, row->value.string);
    }
    return true;
}

// A game's relative imports must share one address. Read the manifest's files through the
// opened directory so a symlink cannot redirect one of the reads outside the bundle.
static bool safe_path(struct slice path) {
    if (!path.length || slice_contains(path, TEXT("\\")) || slice_contains(path, TEXT("\0")) ||
        slice_contains(path, TEXT(":")))
        return false;
    EACH (part, slice_split(path, TEXT("/")))
        if (!part->length || slice_in(*part, ".", ".."))
            return false;
    return true;
}

static bool bundle_directory(const struct directory *root, struct slice_list parts, struct directory *out,
                             struct file_error *error) {
    struct directory dir = *root;
    EACH (part, parts) {
        struct directory next;
        bool ok = directory_child(&dir, *part, false, &next, error);
        if (dir.value != root->value)
            file_close(dir.value);
        if (!ok)
            return false;
        dir = next;
    }
    *out = dir;
    return true;
}

static bool bundle_read(const struct directory *root, struct slice path, struct slice *out,
                        struct file_error *error) {
    struct slice_list parts = slice_split(path, TEXT("/"));
    struct slice name = *LAST(parts);
    parts.count--;
    struct directory dir;
    TRY(bundle_directory(root, parts, &dir, error));
    struct u8_list bytes = {};
    bool ok = directory_read(&dir, name, &bytes, error);
    if (dir.value != root->value)
        file_close(dir.value);
    if (ok)
        *out = text_of_bytes(bytes);
    return ok;
}

static bool read_delivery(struct web_projection *page, const struct directory *root, struct slice dir,
                          struct slice world, bool late, struct slice *url, struct slice *error) {
    struct slice source = format("{}/bridge.json", dir), manifest;
    struct file_error failure;
    if (!bundle_read(root, TEXT("bridge.json"), &manifest, &failure))
        return refuse(error, format("{}: {}", source, failure.text));
    struct json bridge;
    if (!text_is_utf8(manifest) || !json_parse(manifest, &bridge, error))
        return refuse(error, format("{} needs a JSON object", source));
    struct json listed = json_member(&bridge, TEXT("files"));
    if (listed.kind != JSON_ARRAY)
        return refuse(error, TEXT("bridge.json must list the game's files"));
    const struct json *messages = json_get(&bridge, TEXT("messagesIn"));
    if (messages) {
        if (messages->kind != JSON_OBJECT)
            return refuse(error, TEXT("bridge.json needs an object for messagesIn"));
        slice_json_map_put(&page->worlds->messages, world, *messages);
    }
    bool pending = false;
    struct slice_set names = {};
    struct slice_slice_map files = {};
    EACH (entry, listed.array) {
        if (entry->kind != JSON_STRING || !safe_path(entry->string))
            return refuse(error, TEXT("Use a file path inside the bundle in bridge.json"));
        struct slice name = entry->string;
        if (!slice_set_add(&names, name))
            return refuse(error, format("bridge.json lists {} twice", name));
        struct slice path = format("{}/{}", dir, name);
        struct slice data = manifest;
        if (!slice_is(name, "bridge.json") && !bundle_read(root, name, &data, &failure)) {
            if (late && failure.kind == FILE_NOT_FOUND) {
                pending = true;
                continue;
            }
            return refuse(error, format("{}: {}", path, failure.text));
        }
        if (page->recording)
            slice_slice_map_put(&page->recording->inputs, path, data);
        slice_slice_map_put(&files, name, data);
    }
    if (!slice_set_has(names, TEXT("embed.mjs")))
        return refuse(error, TEXT("bridge.json must list embed.mjs"));
    if (page->recording)
        slice_slice_map_put(&page->recording->inputs, source, manifest);
    if (late) {
        struct slice_slice_map declaration = {};
        slice_slice_map_put(&declaration, dir, manifest);
        struct slice marker = format("worlds/ready/{}.json", web_artifact_digest(declaration));
        struct slice address = pending ? TEXT("null") : json_print(json_text(web_artifact_digest(files)));
        slice_slice_map_put(&page->assets.files, marker, address);
        *url = format("/{}", marker);
        page->worlds->late |= pending;
    }
    if (!pending)
        *url = publish(page, files);
    return true;
}

static bool game_options(struct web_projection *page, uint32_t id, struct slice *error) {
    const struct plan *plan = page->plan;
    const struct surfaces_row *surface = plan_surface(plan, id);
    if (!surface->args.len)
        return true;
    if (surface->mode != SURFACE_ARGS_MODE_NAMED)
        return refuse(error, TEXT("A bundled world takes named literal options"));
    struct json options = json_object();
    for (uint32_t i = 0; i < surface->args.len; i++) {
        const struct surface_args_row *arg = plan_surface_arg(plan, surface->args.start + i);
        struct slice key = plan_str(plan, arg->name);
        struct slice why = format("World option {} needs a literal number, boolean or string", key);
        if (!unsettled_is_literal(plan, plan_code(plan, arg->expr))) {
            if (!slice_is(key, "renderScale"))
                return refuse(error, why);
            u32_set_add(&page->worlds->scaled, id);
            continue;
        }
        struct plan_value value;
        TRY(web_evaluate(page, arg->expr, &value, error));
        struct json item;
        if (value.kind == PLAN_VALUE_NUMBER && isfinite(value.number))
            item = json_f64(value.number);
        else if (value.kind == PLAN_VALUE_BOOL)
            item = json_bool(value.bool_);
        else if (plan_value_is_str(&value))
            item = json_text(plan_value_text(&value));
        else
            return refuse(error, why);
        json_set(&options, key, item);
    }
    u32_slice_map_put(&page->worlds->options, id, json_print(options));
    return true;
}

static bool game_bundle(struct web_projection *page, uint32_t id, struct slice name,
                        const struct json *row, struct slice *error) {
    struct json dir = json_member(row, TEXT("dir"));
    if (dir.kind != JSON_STRING || !safe_path(dir.string))
        return refuse(error, TEXT("Declare an app-local bundle directory"));
    struct json late = json_member(row, TEXT("wait_for_bundle"));
    struct json prefix = json_member(row, TEXT("url_prefix"));
    struct slice base = {};
    if (prefix.kind == JSON_STRING && !slice_is(prefix.string, "/")) {
        base = prefix.string;
        if (slice_ends(base, TEXT("/")))
            base.length--;
        if (!slice_starts(base, TEXT("/")) || !safe_path(slice_from(base, 1)))
            return refuse(error, TEXT("Invalid url_prefix"));
        for (uint32_t i = 1; i < base.length; i++) {
            char c = base.at[i];
            if (!is_ascii_alphanumeric(c) && c != '/' && c != '-' && c != '_' && c != '.' && c != '~')
                return refuse(error, TEXT("Invalid url_prefix"));
        }
    }
    TRY(game_options(page, id, error));
    struct directory root;
    struct file_error failure;
    if (!directory_root(page->directory, false, &root, &failure))
        return refuse(error, failure.text);
    struct directory bundle;
    bool ok = bundle_directory(&root, slice_split(dir.string, TEXT("/")), &bundle, &failure);
    file_close(root.value);
    if (!ok)
        return refuse(error, format("{}: {}", dir.string, failure.text));
    struct slice url;
    ok = read_delivery(page, &bundle, dir.string, name, late.kind == JSON_BOOL && late.boolean, &url, error);
    file_close(bundle.value);
    if (!ok)
        return false;
    struct json outcomes = json_member(row, TEXT("input_outcomes"));
    if (outcomes.kind == JSON_BOOL && outcomes.boolean)
        slice_set_add(&page->worlds->outcomes, name);
    slice_slice_map_put(&page->worlds->bundles, name, format("{}{}", base, url));
    return true;
}

bool web_worlds_prepare(struct web_projection *page, struct slice *error) {
    const struct plan *plan = page->plan;
    TRY(web_drawings_prepare(page, error));
    if (!plan->surfaces.count)
        return true;
    const struct json *manifest = &page->manifest->json;
    struct slice_slice_map drawers = {};
    TRY(declarations(manifest, &drawers, error));
    struct json games = json_member(manifest, TEXT("worlds"));
    struct json bundles = json_member(manifest, TEXT("web_worlds"));
    struct web_worlds *worlds = page->worlds = NEW(struct web_worlds);
    EACH (resource, plan->resources) {
        if (!slice_is(plan_str(plan, resource->source), "exactSurface") || resource->args.len != 1)
            continue;
        struct slice_option name =
            native_tables_literal_string(plan, plan_arg(plan, resource->args.start)->expr);
        if (name.some)
            slice_set_add(&worlds->single, name.value);
    }
    struct slice_set mounted = {};
    EACH (node, plan->nodes) {
        if (!node->surface.some)
            continue;
        uint32_t id = node->surface.value;
        const struct surfaces_row *surface = plan_surface(plan, id);
        struct slice name = plan_str(plan, surface->name);
        if (node->node_type != GENERATED_NODE_TYPE_CANVAS)
            return refuse(error, format("Surface {} needs a canvas", name));
        if (web_drawing_surface(page, id))
            continue;
        uint32_t row = sorted_find(drawers.at, drawers.count, sizeof *drawers.at, &name, slice_order);
        const struct json *bundle = json_get(&bundles, name);
        if ((row != NONE || bundle) && !page->directory.length)
            return refuse(error, TEXT("A bundled surface needs a live standalone document"));
        if (bundle)
            slice_set_add(&worlds->single, name);
        if (!slice_set_add(&worlds->names, name) && slice_set_has(worlds->single, name))
            return refuse(error, format("Mount one canvas of surface {}", name));
        if (row != NONE && bundle)
            return refuse(error, format("Declare a single bundle for surface {}", name));
        if (row != NONE) {
            TRY(surface_options(page, id, row, error));
            slice_set_add(&mounted, name);
            worlds->values |= surface->args.len != 0;
        } else if (bundle) {
            TRY(game_bundle(page, id, name, bundle, error));
        } else if (!json_get(&games, name) || surface->args.len) {
            return refuse(error, format("Use the full web publisher for surface {}", name));
        }
    }
    if (!worlds->names.count)
        page->worlds = nullptr;
    if (mounted.count) {
        struct slice_slice_map files = {};
        struct slice_slice_map *inputs = page->recording ? &page->recording->inputs : nullptr;
        TRY(web_world_module(page->directory, page->manifest->id, plan, page->sites, drawers, &files, inputs, error));
        if (!slice_slice_map_has(files, TEXT("surface.wasm")) || !slice_slice_map_has(files, TEXT("embed.mjs")))
            return refuse(error, TEXT("The compiled surface needs surface.wasm and embed.mjs"));
        struct slice url = publish(page, files);
        EACH (name, mounted)
            slice_slice_map_put(&worlds->bundles, *name, url);
    }
    return true;
}

bool web_world_canvas(struct web_projection *page, uint32_t site, bool touch, bool cursor,
                      struct slice *error) {
    uint32_t id = plan_node(page->plan, site).surface.value;
    struct slice name = plan_str(page->plan, plan_surface(page->plan, id)->name);
    if (slice_set_has(page->worlds->single, name)) {
        for (const struct web_scope *scope = page->scope; scope; scope = scope->caller)
            if (scope->region.some && plan_region(page->plan, scope->region.value)->kind == REGION_KIND_EACH)
                return refuse(error, format("Mount one canvas of surface {} outside a repeated region", name));
    }
    struct builder *out = &page->page.markup;
    put_format(out, "<canvas data-k=\"w{}\"", site);
    if (slice_slice_map_has(page->worlds->bundles, name)) {
        put(out, TEXT(" tabindex=\"0\""));
        struct slice *options = u32_slice_map_get(page->worlds->options, id);
        if (options)
            web_attribute(out, TEXT("data-world-options"), *options);
    }
    if (cursor) {
        page->worlds->cursor = true;
        put(out, TEXT(" data-world-cursor"));
    }
    web_attribute(out, TEXT("data-exact-world"), name);
    put(out, TEXT(" style=\"position:absolute;inset:0;width:100%;height:100%;display:block;touch-action:"));
    put(out, touch ? TEXT("inherit") : TEXT("none"));
    put(out, TEXT(";z-index:-1;\"></canvas>"));
    return true;
}

bool web_world_values(struct web_projection *page, uint32_t site, uint32_t node, struct slice guard,
                      struct builder *values, struct builder *updates,
                      bool (*depends)(struct web_projection *, struct plan_code, bool), struct slice *error) {
    const struct plan *plan = page->plan;
    uint32_t id = plan_node(plan, site).surface.value;
    if (web_drawing_surface(page, id))
        return web_drawing_values(page, id, node, guard, values, updates, depends, error);
    const struct surfaces_row *surface = plan_surface(plan, id);
    struct slice name = plan_str(plan, surface->name);
    struct json bundles = json_member(&page->manifest->json, TEXT("web_worlds"));
    bool scale = u32_set_has(page->worlds->scaled, id);
    if (guard.length)
        put_format(updates, "if({})", guard);
    put_format(updates, "{{const canvas=n{}.firstElementChild;", node);
    if (scale || (surface->args.len && !json_get(&bundles, name))) {
        put_format(values, "const wv{}=", node);
        if (guard.length)
            put_format(values, "{}?", guard);
        if (!scale)
            put(values, TEXT("JSON.stringify(["));
        for (uint32_t i = 0; i < surface->args.len; i++) {
            const struct surface_args_row *arg = plan_surface_arg(plan, surface->args.start + i);
            if (scale && !slice_is(plan_str(plan, arg->name), "renderScale"))
                continue;
            if (!scale && i)
                put_byte(values, ',');
            depends(page, arg->expr, true);
            TRY(web_emit_expr(page, arg->expr, values, error));
        }
        if (!scale)
            put(values, TEXT("])"));
        put(values, guard.length ? TEXT(":null;") : TEXT(";"));
        put_format(updates, "$world.{}(canvas,wv{});", scale ? TEXT("scale") : TEXT("values"), node);
    }
    put(updates, TEXT("$world.mount(canvas,canvas.dataset.exactWorld);}"));
    return true;
}

bool web_world_runtime(struct web_projection *page, struct builder *script, struct slice *error) {
    static const char bridge[] = {
#embed "../../../web/src/world.js"
    };
    static const char mount[] = {
#embed "../../../web/src/world-mount.js"
    };
    static const char send[] = {
#embed "../../../web/src/world-send.js"
    };
    struct web_worlds *worlds = page->worlds;
    // A game turn can update a resource without changing a slot.
    put(script, TEXT("const $world=(()=>{let hidden=false;"
                     "const turn=apply=>{try{apply();paint(state);return 'Accepted'}"
                     "catch{return 'CommitRefused'}};"));
    if (!page->plan->resources.count)
        put(script, TEXT("const resources=[];"));
    if (worlds->bundles.count) {
        put(script, TEXT("const gameBundles=new Map(["));
        EACH (bundle, worlds->bundles) {
            put_byte(script, '[');
            TRY(web_emit_value(plan_value_str(bundle->key), script, error));
            put_byte(script, ',');
            TRY(web_emit_value(plan_value_str(bundle->value), script, error));
            put(script, TEXT("],"));
        }
        put(script, TEXT("]);"));
        struct slice text = {mount, sizeof mount};
        TRY(web_alternative(&text, TEXT("metrics"), worlds->metrics, error));
        TRY(web_alternative(&text, TEXT("values"), worlds->values, error));
        TRY(web_alternative(&text, TEXT("scale"), worlds->scaled.count != 0, error));
        TRY(web_alternative(&text, TEXT("late"), worlds->late, error));
        EACH (choice, TEXTS(TEXT("shader"), TEXT("shortcuts"), TEXT("frames")))
            TRY(web_alternative(&text, *choice, false, error));
        TRY(web_alternative(&text, TEXT("send"), worlds->sending, error));
        put(script, text);
        if (worlds->sending)
            put(script, (struct slice){send, sizeof send});
    }
    struct slice text = {bridge, sizeof bridge};
    TRY(web_alternative(&text, TEXT("bundle"), worlds->bundles.count != 0, error));
    TRY(web_alternative(&text, TEXT("cursor"), worlds->cursor, error));
    put(script, text);
    put(script, TEXT("addEventListener('pagehide',e=>{if(!e.persisted){hidden=true;worldDestroyAll()}});"
                     "return {post:worldPost,"));
    if (worlds->scaled.count)
        put(script, TEXT("scale:gameScale,"));
    if (worlds->values)
        put(script, TEXT("values:gameValues,"));
    if (worlds->sending)
        put(script, TEXT("send:gameSend,"));
    put(script, TEXT("mount:worldMount,start:worldStart,"
                     "sweep(){for(const node of worldMounted.values())if(!node.isConnected)worldUnmount(node)}}})();"));
    return true;
}

bool web_world_source(struct slice source) {
    return slice_in(source, "exactSurface", "exactCanvasPerformance");
}

// A missing field takes its typed zero. A present field of the wrong kind refuses the entire record.
static bool decoder(const struct plan *plan, uint32_t ty, unsigned depth, struct builder *zero,
                    struct builder *decode, struct slice *error) {
    if (depth > 32)
        return refuse(error, TEXT("exactSurface shape exceeds depth 32"));
    const struct types_row *type = plan_type(plan, ty);
    switch (type->kind) {
    case TYPE_KIND_NUMBER:
    case TYPE_KIND_STRING:
    case TYPE_KIND_BOOL: {
        struct slice kind = type->kind == TYPE_KIND_NUMBER ? TEXT("number")
                            : type->kind == TYPE_KIND_BOOL ? TEXT("boolean") : TEXT("string");
        if (type->kind == TYPE_KIND_STRING) {
            struct slice initial = type->fields.len ? plan_str(plan, plan_field(plan, type->fields.start)->name)
                                                    : TEXT("");
            TRY(web_emit_value(plan_value_str(initial), zero, error));
        } else {
            put(zero, type->kind == TYPE_KIND_NUMBER ? TEXT("0") : TEXT("false"));
        }
        put_format(decode, "(v===undefined?{}:typeof v==='{}'", built(zero), kind);
        if (type->kind == TYPE_KIND_NUMBER)
            put(decode, TEXT("&&Number.isFinite(v)"));
        put_format(decode, "?v:(()=>{{throw Error('expected {}')}})())",
                   type->kind == TYPE_KIND_BOOL ? TEXT("bool") : kind);
        break;
    }
    case TYPE_KIND_UNIT:
    case TYPE_KIND_OPTION: {
        put(zero, TEXT("null"));
        put(decode, TEXT("(v==null?null:"));
        if (type->kind == TYPE_KIND_UNIT) {
            put(decode, TEXT("(()=>{throw Error('expected unit')})()"));
        } else {
            struct builder ignored = {};
            TRY(decoder(plan, type->elem.value, depth + 1, &ignored, decode, error));
        }
        put_byte(decode, ')');
        break;
    }
    case TYPE_KIND_LIST: {
        put(zero, TEXT("[]"));
        put(decode, TEXT("(()=>{if(v===undefined)return [];if(!Array.isArray(v))throw Error('expected list');"));
        struct u32_option limit = plan_list_maximum(plan, ty);
        if (limit.some)
            put_format(decode, "if(v.length>{})throw Error('list exceeds its declared maximum');", limit.value);
        put(decode, TEXT("return v.map(v=>"));
        struct builder ignored = {};
        TRY(decoder(plan, type->elem.value, depth + 1, &ignored, decode, error));
        put(decode, TEXT(")})()"));
        break;
    }
    case TYPE_KIND_RECORD: {
        struct builder fields = {};
        put_byte(zero, '[');
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            struct builder key = {}, initial = {}, read = {};
            TRY(web_emit_value(plan_value_str(plan_str(plan, field->name)), &key, error));
            TRY(decoder(plan, field->ty, depth + 1, &initial, &read, error));
            if (i) {
                put_byte(zero, ',');
                put_byte(&fields, ',');
            }
            put(zero, built(&initial));
            put_format(&fields, "(v=>{})(Object.hasOwn(v,{})?v[{}]:undefined)",
                       built(&read), built(&key), built(&key));
        }
        put_byte(zero, ']');
        put_format(decode, "(()=>{{if(v===undefined)return {};if(!v||typeof v!=='object'||Array.isArray(v))"
                           "throw Error('expected object');return [{}]}})()", built(zero), built(&fields));
        break;
    }
    }
    return true;
}

static bool metrics_shape(const struct plan *plan, const struct types_row *record, struct slice *error) {
    for (uint32_t i = 0; i < record->fields.len; i++) {
        const struct fields_row *field = plan_field(plan, record->fields.start + i);
        struct slice name = plan_str(plan, field->name);
        enum type_kind kind;
        if (slice_is(name, "idle"))
            kind = TYPE_KIND_BOOL;
        else if (slice_in(name, "audioState", "thermalState", "quality"))
            kind = TYPE_KIND_STRING;
        else if (slice_in(name, "pixelWidth", "pixelHeight", "renderScale", "devicePixelRatio",
                          "effectivePixelRatio", "samples", "draws", "triangles", "instances", "frames",
                          "fps", "windowMs", "lateFrames", "missedFrames", "longestGapMs", "cpuTickMs",
                          "cpuFeedMs", "cpuEncodeMs", "cpuSubmitMs", "gpuMs", "cpuTickMaxMs", "cpuFeedMaxMs",
                          "cpuEncodeMaxMs", "cpuSubmitMaxMs", "gpuMaxMs", "processMemoryBytes",
                          "gameHeapBytes", "textureMemoryBytes", "geometryMemoryBytes", "maxFps"))
            kind = TYPE_KIND_NUMBER;
        else
            return refuse(error, format("exactCanvasPerformance has no field `{}`", name));
        const struct types_row *type = plan_type(plan, field->ty);
        if (type->kind != TYPE_KIND_OPTION || !type->elem.some || plan_type(plan, type->elem.value)->kind != kind)
            return refuse(error, format("exactCanvasPerformance.{} needs an optional metric", name));
    }
    return true;
}

bool web_world_row(struct web_projection *page, const struct resources_row *row, struct builder *out,
                   struct slice *error) {
    const struct plan *plan = page->plan;
    if (row->args.len != 1 || row->each.len)
        return refuse(error, TEXT("exactSurface takes one string-literal surface name"));
    struct slice_option name = native_tables_literal_string(plan, plan_arg(plan, row->args.start)->expr);
    if (!name.some)
        return refuse(error, TEXT("exactSurface takes one string-literal surface name"));
    if (!page->worlds || !slice_set_has(page->worlds->names, name.value))
        return refuse(error, format("No mounted surface named {}", name.value));
    const struct types_row *record = plan_type(plan, row->ty);
    if (record->kind != TYPE_KIND_RECORD)
        return refuse(error, TEXT("exactSurface expects a record shape"));
    bool metrics = slice_is(plan_str(plan, row->source), "exactCanvasPerformance");
    if (metrics) {
        if (!slice_slice_map_has(page->worlds->bundles, name.value))
            return refuse(error, TEXT("exactCanvasPerformance needs a bundled surface"));
        TRY(metrics_shape(plan, record, error));
        page->worlds->metrics = true;
    }
    struct builder zero = {}, read = {};
    TRY(decoder(plan, row->ty, 0, &zero, &read, error));
    put(out, metrics ? TEXT("{worldSize:") : TEXT("{world:"));
    TRY(web_emit_value(plan_value_str(name.value), out, error));
    put_format(out, ",value:{},zero:()=>{},decode:v=>{},", built(&zero), built(&zero), built(&read));
    put(out, TEXT("pending:false,failed:false,failure:null,active:null,gate:()=>false},"));
    return true;
}

// web/src/world_message.rs. Contract records are positional. The game's wire schema
// names its fields and distinguishes 64-bit integers from JavaScript numbers.
static bool project_payload(const struct plan *plan, uint32_t ty, const struct json *wire, struct slice value,
                            unsigned depth, struct slice *out, struct slice *error) {
    if (depth > 64)
        return refuse(error, TEXT("Game payload nests deeper than 64"));
    const struct types_row *type = plan_type(plan, ty);
    struct slice word = wire->kind == JSON_STRING ? wire->string : (struct slice){};
    *out = value;
    switch (type->kind) {
    case TYPE_KIND_STRING: {
        const struct json *limit = json_get(wire, TEXT("str"));
        uint64_t size;
        if (slice_is(word, "Str") || (limit && json_is_u64(limit, &size)))
            return true;
        break;
    }
    case TYPE_KIND_BOOL:
        if (slice_is(word, "Bool"))
            return true;
        break;
    case TYPE_KIND_NUMBER:
        if (slice_in(word, "U8", "I8", "U16", "I16", "U32", "I32", "F32", "F64"))
            return true;
        if (slice_in(word, "U64", "I64")) {
            *out = format("(Number.isSafeInteger({})?BigInt({}):{})", value, value, value);
            return true;
        }
        break;
    case TYPE_KIND_OPTION: {
        const struct json *shape = json_get(wire, TEXT("option"));
        if (!shape || !type->elem.some)
            break;
        if (plan_type(plan, type->elem.value)->kind == TYPE_KIND_OPTION)
            return refuse(error, TEXT("Nested options need a tagged representation"));
        struct slice inner;
        TRY(project_payload(plan, type->elem.value, shape, TEXT("o"), depth + 1, &inner, error));
        *out = format("(o=>o==null?null:{})({})", inner, value);
        return true;
    }
    case TYPE_KIND_LIST: {
        const struct json *shape = json_get(wire, TEXT("seq"));
        const struct json *array = json_get(wire, TEXT("array"));
        if (!shape && array && array->kind == JSON_ARRAY && array->array.count > 1)
            shape = &array->array.at[1];
        if (!shape || !type->elem.some)
            break;
        struct slice inner;
        TRY(project_payload(plan, type->elem.value, shape, TEXT("item"), depth + 1, &inner, error));
        if (!slice_is(inner, "item"))
            *out = format("{}.map(item=>{})", value, inner);
        return true;
    }
    case TYPE_KIND_RECORD: {
        const struct json *fields = json_get(wire, TEXT("record"));
        if (!fields || fields->kind != JSON_ARRAY)
            break;
        if (fields->array.count != type->fields.len)
            return refuse(error, TEXT("The game and Contract payloads declare different fields"));
        struct builder entries = {};
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            struct slice name = plan_str(plan, field->name);
            const struct json *shape = nullptr;
            EACH (entry, fields->array) {
                if (entry->kind == JSON_ARRAY && entry->array.count > 1 &&
                    entry->array.at[0].kind == JSON_STRING && slice_equal(entry->array.at[0].string, name)) {
                    shape = &entry->array.at[1];
                    break;
                }
            }
            if (!shape)
                return refuse(error, format("Game payload has no field {}", name));
            struct slice inner;
            if (!project_payload(plan, field->ty, shape, format("r[{}]", i), depth + 1, &inner, error))
                return refuse(error, format("{}: {}", name, *error));
            if (i)
                put_byte(&entries, ',');
            put_byte(&entries, '[');
            TRY(web_emit_value(plan_value_str(name), &entries, error));
            put_format(&entries, "]:{}", inner);
        }
        *out = format("(r=>({{{}}}))({})", built(&entries), value);
        return true;
    }
    case TYPE_KIND_UNIT:
        break;
    }
    return refuse(error, format("Contract payload does not match game shape {}", json_print(*wire)));
}

bool web_world_send(struct web_projection *page, const struct slice args[5], struct slice *out,
                    struct slice *error) {
    struct json surface, topic, type;
    uint64_t ty;
    if (!json_parse(args[0], &surface, error) || surface.kind != JSON_STRING ||
        !json_parse(args[1], &topic, error) || topic.kind != JSON_STRING)
        return refuse(error, TEXT("sendGameMessage needs literal surface and topic names"));
    if (!json_parse(args[3], &type, error) || !json_is_u64(&type, &ty) || ty >= page->plan->types.count)
        return refuse(error, TEXT("Invalid game message type"));
    struct web_worlds *worlds = page->worlds;
    if (!worlds || !slice_slice_map_has(worlds->bundles, surface.string))
        return refuse(error, format("sendGameMessage needs an app-local game bundle for {}", surface.string));
    const struct json *messages = slice_json_map_get(worlds->messages, surface.string);
    const struct json *wire = messages ? json_get(messages, topic.string) : nullptr;
    if (!wire)
        return refuse(error, format("{} has no declared inbound topic {}", surface.string, topic.string));
    struct slice payload;
    if (!project_payload(page->plan, (uint32_t)ty, wire, TEXT("v"), 0, &payload, error))
        return refuse(error, format("Game message {}.{}: {}", surface.string, topic.string, *error));
    struct slice request = {};
    if (args[4].length)
        request = format(",{}{}", args[4], slice_set_has(worlds->outcomes, surface.string) ? TEXT(",true")
                                                                                        : TEXT(""));
    *out = format("[{},[{},(v=>{})({}){}]]", args[0], args[1], payload, args[2], request);
    worlds->sending = true;
    return true;
}
