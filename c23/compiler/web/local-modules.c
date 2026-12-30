// web/src/modules/local.rs
#include "local-modules.h"
#include "resources.h"
#include "publish.h"
#include "module-packages.h"
#include "../modules/schema-wire.h"
#include "../base/command.h"
#include "../driver/sources/ts-source.h"

static struct slice pinned(bool split) {
    static const char source[] = {
#embed "../../../web/src/modules/pinned.js"
    };
    struct slice text = {source, sizeof source}, error;
    if (!web_alternative(&text, TEXT("split"), split, &error))
        panic(error);
    return text;
}

struct slice web_local_pinned(void) {
    return pinned(false);
}

struct slice web_local_pinned_split(void) {
    return pinned(true);
}

static bool load_provider(const struct plan *plan, struct slice app, struct slice package,
                          struct module_schema *schema, struct slice *entry, struct slice *error) {
    struct local_interface_slice_list_pair unit;
    struct modules_target_list targets = LIST_OF(struct modules_target_list, MODULES_TARGET_WEB);
    TRY(workspace_read_inputs(app, package, targets, &unit, error));
    *schema = unit.first.schema;
    const struct target_support *target = nullptr;
    if (schema->providers.count)
        EACH (support, schema->providers.at[0].targets)
            if (support->target == MODULES_TARGET_WEB) {
                target = support;
                break;
            }
    if (!target || !schema->slices.count) {
        *error = TEXT("missing web provider");
        return false;
    }
    struct slice_option refusal = target_support_refusal_for_slice(target, TEXT("core"));
    if (refusal.some || !target->binding.some) {
        *error = refusal.some ? refusal.value : TEXT("missing web provider");
        return false;
    }
    *entry = target->binding.value;
    return local_check_operation_modes(plan, schema, error);
}

static bool wire_type(const struct module_schema *schema, const struct type_ref *type, bool optional,
                      struct json *out, struct slice *error) {
    struct type_ref wire = type_ref_clone(type);
    struct type_ref *leaf = &wire;
    while (leaf->kind == TYPE_REF_OPTION || leaf->kind == TYPE_REF_LIST)
        leaf = leaf->kind == TYPE_REF_OPTION ? leaf->option.inner : leaf->list.item;
    bool string = leaf->kind == TYPE_REF_ID;
    if (leaf->kind == TYPE_REF_NAMED)
        EACH (decl, schema->enums)
            string |= slice_equal(decl->name, leaf->named.name);
    if (string)
        *leaf = (struct type_ref){.kind = TYPE_REF_STRING};
    if (optional && wire.kind != TYPE_REF_OPTION)
        wire = (struct type_ref){.kind = TYPE_REF_OPTION, .option.inner = BOX(wire)};
    return serde_value(&module_wire_type, &wire, out, error);
}

static bool fields(const struct module_schema *schema, struct field_decl_list declarations,
                   struct json *out, struct slice *error) {
    *out = json_object();
    EACH (field, declarations) {
        struct json wire;
        TRY(wire_type(schema, &field->ty, field->optional, &wire, error));
        json_set(out, field->name, wire);
    }
    return true;
}

static bool provider_api(const struct module_schema *schema, struct json *out, struct slice *error) {
    struct json ops = json_object(), events = json_object(), commands = json_object();
    struct json streams = json_object(), props = json_object(), values = json_object(), types = json_object();
    struct json grants, args, wire;
    TRY(serde_value(&module_wire_grants, &schema->slices.at[0].grants, &grants, error));
    EACH (op, schema->operations) {
        TRY(fields(schema, op->args, &args, error));
        TRY(wire_type(schema, &op->result, false, &wire, error));
        json_set(&ops, op->name, JSON_LIST(args, wire, json_bool(op->requires_user_activation)));
    }
    EACH (shape, schema->shapes) {
        TRY(fields(schema, shape->fields, &wire, error));
        json_set(&types, shape->name, wire);
    }
    EACH (stream, schema->streams) {
        struct json declaration;
        TRY(serde_value(&module_wire_stream, stream, &declaration, error));
        TRY(wire_type(schema, &stream->item, false, &wire, error));
        struct json row = JSON_LIST(wire, json_member(&declaration, TEXT("contract")));
        if (stream->args.count) {
            TRY(fields(schema, stream->args, &args, error));
            PUSH(&row.array, args);
        }
        json_set(&streams, stream->name, row);
    }
    EACH (value, schema->published_values) {
        TRY(wire_type(schema, &value->ty, false, &wire, error));
        json_set(&values, value->name, wire);
    }
    EACH (view, schema->views) {
        TRY(fields(schema, view->props, &wire, error));
        json_set(&props, view->name, wire);
        struct json view_events = json_object(), view_commands = json_object();
        EACH (event, view->events) {
            TRY(wire_type(schema, &event->payload, false, &wire, error));
            json_set(&view_events, event->name, wire);
        }
        if (view->events.count)
            json_set(&events, view->name, view_events);
        EACH (command, view->commands) {
            TRY(fields(schema, command->args, &args, error));
            if (view_command_decl_answers(command)) {
                TRY(wire_type(schema, &command->result, false, &wire, error));
                args = JSON_LIST(args, wire);
            }
            json_set(&view_commands, command->name, args);
        }
        if (view->commands.count)
            json_set(&commands, view->name, view_commands);
    }
    *out = OBJECT({TEXT("ops"), ops}, {TEXT("events"), events}, {TEXT("commands"), commands},
                  {TEXT("streams"), streams}, {TEXT("props"), props}, {TEXT("values"), values},
                  {TEXT("types"), types}, {TEXT("grants"), grants});
    return true;
}

bool web_module_event_shape(const struct plan *plan, uint32_t id, uint32_t depth, struct json *out,
                        struct slice *error) {
    if (depth > 64) {
        *error = TEXT("view event type nests deeper than 64");
        return false;
    }
    const struct types_row *ty = plan_type(plan, id);
    switch (ty->kind) {
    case TYPE_KIND_UNIT:
        *out = json_null();
        break;
    case TYPE_KIND_NUMBER:
        *out = json_text(TEXT("number"));
        break;
    case TYPE_KIND_BOOL:
        *out = json_text(TEXT("boolean"));
        break;
    case TYPE_KIND_STRING:
    case TYPE_KIND_RECORD: {
        if (ty->kind == TYPE_KIND_STRING && !ty->fields.len) {
            *out = json_text(TEXT("string"));
            break;
        }
        struct json_list members = {};
        for (uint32_t i = 0; i < ty->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, ty->fields.start + i);
            struct json name = json_text(plan_str(plan, field->name));
            if (ty->kind == TYPE_KIND_STRING)
                PUSH(&members, name);
            else {
                struct json inner;
                TRY(web_module_event_shape(plan, field->ty, depth + 1, &inner, error));
                PUSH(&members, JSON_LIST(name, inner));
            }
        }
        struct slice kind = ty->kind == TYPE_KIND_STRING ? TEXT("enum") : TEXT("record");
        *out = JSON_LIST(json_text(kind), json_array(members));
        break;
    }
    case TYPE_KIND_OPTION:
    case TYPE_KIND_LIST: {
        if (!ty->elem.some) {
            *error = TEXT("missing element type");
            return false;
        }
        struct json inner;
        TRY(web_module_event_shape(plan, ty->elem.value, depth + 1, &inner, error));
        if (ty->kind == TYPE_KIND_LIST) {
            struct u32_option maximum = plan_list_maximum(plan, id);
            *out = JSON_LIST(json_text(TEXT("list")), inner, maximum.some ? json_u64(maximum.value) : json_null());
        } else
            *out = JSON_LIST(json_text(TEXT("option")), inner);
        break;
    }
    }
    return true;
}

static struct slice inline_json(struct json value) {
    struct slice text = json_print(value);
    text = slice_replace(text, TEXT("<"), TEXT("\\u003c"));
    text = slice_replace(text, TEXT("-->"), TEXT("--\\u003e"));
    text = slice_replace(text, TEXT("\u2028"), TEXT("\\u2028"));
    return slice_replace(text, TEXT("\u2029"), TEXT("\\u2029"));
}

bool web_local_handler(const struct plan *plan, const struct handlers_row *row, struct slice press,
                       struct slice *out, struct slice *error) {
    struct slice_args_range_pair_option event = plan_view_event(plan, row);
    if (!event.some) {
        *out = press;
        return true;
    }
    struct params_range params = plan_action(plan, row->action)->params;
    struct json_list args = {};
    for (uint32_t i = event.value.second.len; i < params.len; ++i) {
        struct json shape;
        TRY(web_module_event_shape(plan, plan_param(plan, params.start + i)->ty, 0, &shape, error));
        PUSH(&args, shape);
    }
    *out = format("Object.assign({},{{moduleEvent:{},moduleArgs:{}}})", press,
                  inline_json(json_text(event.value.first)), inline_json(json_array(args)));
    return true;
}

#define TOOL_VERSION TEXT("esbuild-0.28.2-tsc-7.0.2")

static struct slice variable(const char *name) {
    struct slice_option value = environment(slice_of(name));
    return value.some ? value.value : TEXT("");
}

bool web_bundler_path(struct slice *out, struct slice *error) {
    struct slice directory = variable("EXACT_TS_TOOLS_DIR");
    struct slice home = variable("HOME");
    if (!home.length)
        home = variable("USERPROFILE");
    if (!directory.length) {
        struct slice cache = variable("XDG_CACHE_HOME");
        struct slice rel = path_join(TEXT("exact/ts-tools"), TOOL_VERSION);
        directory = path_join(cache, rel);
        if (!cache.length || !path_is_directory(directory))
            directory = path_join(path_join(home, TEXT(".cache")), rel);
    }
    struct slice versioned = path_join(directory, TOOL_VERSION);
    if (path_is_directory(versioned))
        directory = versioned;
    struct slice name = EXACT_WINDOWS ? TEXT("bin/esbuild.exe") : TEXT("bin/esbuild");
    struct slice executable = path_join(directory, name);
#if defined(__APPLE__) && defined(__arm64__)
    if (!path_is_file(executable) && !variable("EXACT_TS_TOOLS_DIR").length && home.length)
        executable = path_join(home, TEXT(".bun/install/cache/@esbuild/darwin-arm64@0.28.2@@@1/bin/esbuild"));
#endif
    if (!path_is_file(executable) || !path_canonical(executable, out, nullptr)) {
        *error = format("Cannot find {} under {}. Set EXACT_TS_TOOLS_DIR to the installed tools", name, directory);
        return false;
    }
    return true;
}

struct local_provider {
    struct slice app, slug, entry, tool, scratch, alias, mark;
    struct module_schema schema;
    bool release;
};

static struct process scripts(const struct local_provider *provider, bool bundle) {
    struct process command = {.directory = bundle ? provider->app : provider->scratch,
                              .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
#if !defined(_WIN32)
    command.words = TEXTS(TEXT("/usr/bin/env"), TEXT("-u"), TEXT("NODE_PATH"));
#endif
    PUSH(&command.words, provider->tool);
    PUSH(&command.words, TEXT("--format=esm"));
    PUSH(&command.words, TEXT("--platform=browser"));
    PUSH(&command.words, TEXT("--target=es2020"));
    PUSH(&command.words, TEXT("--charset=utf8"));
    PUSH(&command.words, TEXT("--log-level=error"));
    PUSH(&command.words, TEXT("--tsconfig-raw={}"));
    if (bundle) {
        PUSH(&command.words, TEXT("--bundle"));
        if (provider->release) {
            PUSH(&command.words, TEXT("--minify-syntax"));
            PUSH(&command.words, TEXT("--define:process.env.NODE_ENV=\"production\""));
        }
    }
    return command;
}

static bool run_scripts(const struct local_provider *provider, const struct process *command,
                        struct slice *error) {
    struct process_result result;
    struct file_error io;
    if (!process_run(command, &result, &io)) {
        *error = format("Cannot start {}: {}", provider->tool, io.text);
        return false;
    }
    if (result.code == 0)
        return true;
    struct slice why = result.errors;
    if (slice_contains(why, provider->mark)) {
        struct slice_list parts = slice_split(why, TEXT("\""));
        EACH (part, parts) {
            struct slice tail;
            if (slice_split_once(*part, provider->mark, nullptr, &tail)
                && slice_split_once(tail, TEXT("modules.mjs"), nullptr, &tail))
                *part = format("exact:modules{}", tail);
        }
        why = format("{}\n\nexact:modules exports moduleURL.", slice_trim_end(slice_join(parts, TEXT("\""))));
    }
    *error = format("{}: {}", provider->entry, why);
    return false;
}

static bool read_text(struct slice path, struct slice *text, struct slice *error) {
    struct file_error io;
    if (file_read_text(path, text, &io))
        return true;
    *error = format("{}: {}", path, io.text);
    return false;
}

static bool write_text(struct slice path, struct slice text, struct slice *error) {
    struct file_error io;
    if (file_write_text(path, text, &io))
        return true;
    *error = format("{}: {}", path, io.text);
    return false;
}

static bool minify_files(const struct local_provider *provider, struct slice_slice_map files,
                         struct slice *error) {
    struct process command = scripts(provider, false);
    PUSH(&command.words, TEXT("--minify"));
    PUSH(&command.words, TEXT("--outdir=out"));
    PUSH(&command.words, TEXT("--out-extension:.js=.mjs"));
    EACH (file, files) {
        TRY(write_text(path_join(provider->scratch, file->key), file->value, error));
        PUSH(&command.words, format("./{}", file->key));
    }
    TRY(run_scripts(provider, &command, error));
    struct slice out = path_join(provider->scratch, TEXT("out"));
    EACH (file, files)
        TRY(read_text(path_join(out, file->key), &file->value, error));
    return true;
}

static bool minify_file(const struct local_provider *provider, struct slice name, struct slice *script,
                        struct slice *error) {
    struct slice_slice_map files = {};
    slice_slice_map_put(&files, name, *script);
    TRY(minify_files(provider, files, error));
    *script = *slice_slice_map_get(files, name);
    return true;
}

static bool check_exports(const struct local_provider *provider, struct json exports, struct slice *error) {
    if (exports.kind != JSON_ARRAY) {
        *error = TEXT("missing provider exports");
        return false;
    }
    struct slice_set names = {};
    EACH (name, exports.array)
        if (name->kind == JSON_STRING)
            slice_set_add(&names, name->string);
    if (slice_set_has(names, TEXT("__exact"))) {
        *error = format("{}: __exact is reserved for generated bindings", provider->entry);
        return false;
    }
    if (!slice_set_has(names, TEXT("implementation"))) {
        struct slice_list required = {};
        EACH (op, provider->schema.operations)
            PUSH(&required, op->name);
        EACH (stream, provider->schema.streams)
            PUSH(&required, stream->name);
        EACH (value, provider->schema.published_values)
            PUSH(&required, value->name);
        EACH (name, required) {
            if (!slice_set_has(names, *name)) {
                *error = format("{}: missing export {} or implementation(context)", provider->entry, *name);
                return false;
            }
        }
    }
    if (provider->schema.views.count && !slice_set_has(names, TEXT("roster"))) {
        *error = format("{}: export a roster for the declared views", provider->entry);
        return false;
    }
    return true;
}

static bool check_inputs(const struct local_provider *provider, struct json inputs,
                         struct slice *generated, struct slice *error) {
    if (inputs.kind != JSON_OBJECT) {
        *error = TEXT("missing provider inputs");
        return false;
    }
    struct slice module, alias;
    struct slice root = path_join(path_join(provider->app, TEXT("modules")), provider->slug);
    struct file_error io;
    if (!path_canonical(root, &module, &io) || !path_canonical(provider->alias, &alias, &io)) {
        *error = io.text;
        return false;
    }
    EACH (item, inputs.object) {
        struct slice path;
        if (!path_canonical(path_join(provider->app, item->key), &path, &io)) {
            *error = format("{}: {}", item->key, io.text);
            return false;
        }
        if (path_same(path, alias))
            *generated = item->key;
        else if (!path_starts_with(path, provider->app) && !path_starts_with(path, module)) {
            *error = format("{}: dependency {} is outside the app", provider->entry, item->key);
            return false;
        }
    }
    return true;
}

static bool bundle_scripts(struct local_provider *provider, struct json *graph, struct slice *error) {
    provider->alias = path_join(provider->scratch, TEXT("modules.mjs"));
    provider->mark = path_file_name(provider->scratch).value;
    struct slice helper = format(
        "const __exactModuleURL = name => {{\n"
        "  const directory = new URL(\"../../../{}/\", import.meta.url).href;\n"
        "  const url = new URL(name.replace(/[%?#]/g, encodeURIComponent), directory).href;\n"
        "  if (!url.startsWith(directory)) throw new Error(\"moduleURL(\" + JSON.stringify(name) "
        "+ \") is outside modules/web\");\n"
        "  return url;\n"
        "}};\nexport {{ __exactModuleURL as moduleURL }};\n", provider->mark);
    TRY(write_text(provider->alias, helper, error));
    struct slice meta = path_join(provider->scratch, TEXT("graph.json"));
    struct process command = scripts(provider, true);
    PUSH(&command.words, format("./{}", provider->entry));
    PUSH(&command.words, TEXT("--splitting"));
    PUSH(&command.words, format("--alias:exact:modules={}", provider->alias));
    PUSH(&command.words, format("--metafile={}", meta));
    PUSH(&command.words, TEXT("--entry-names=index"));
    PUSH(&command.words, TEXT("--out-extension:.js=.mjs"));
    PUSH(&command.words, format("--outdir={}", path_join(provider->scratch, TEXT("provider"))));
    TRY(run_scripts(provider, &command, error));
    struct slice text;
    TRY(read_text(meta, &text, error));
    return json_parse(text, graph, error);
}

struct module_addresses {
    struct slice_slice_map files;
    struct slice_set visited;
    struct slice directory;
};

static bool read_assets(struct module_addresses *assets, struct slice base, struct slice path, bool listed,
                        struct slice *error) {
    struct file_information info;
    struct file_error io;
    struct slice real;
    if (!file_link_status(path, &info, &io) || !path_canonical(path, &real, &io)) {
        *error = format("Cannot resolve {}: {}", path, io.text);
        return false;
    }
    if (listed && info.kind == FILE_LINK) {
        *error = format("app.json: asset {} is a link", path);
        return false;
    }
    struct slice_option relative = path_strip_prefix(real, base);
    if (!relative.some) {
        *error = listed ? format("app.json: asset {} escapes the app", path)
                        : format("modules/web asset {} escapes modules/web", path);
        return false;
    }
    if (!slice_set_add(&assets->visited, real))
        return true;
    if (path_is_directory(real)) {
        struct directory_entry_list entries;
        if (!directory_entries(real, &entries, &io)) {
            *error = format("Cannot read {}: {}", real, io.text);
            return false;
        }
        EACH (entry, entries)
            if (!slice_starts(entry->name, TEXT(".")))
                TRY(read_assets(assets, base, entry->path, listed, error));
        return true;
    }
    struct slice name = slice_replace(relative.value, TEXT("\\"), TEXT("/"));
    if (slice_slice_map_has(assets->files, name)) {
        *error = format("modules/web/{} has the address of {}. Rename it", name, name);
        return false;
    }
    struct u8_list bytes;
    if (!path_is_file(real)) {
        *error = format("Expected a file in modules/web at {}", name);
        return false;
    }
    if (!file_read(real, &bytes, &io)) {
        *error = format("Cannot read {}: {}", name, io.text);
        return false;
    }
    slice_slice_map_put(&assets->files, name, text_of_bytes(bytes));
    return true;
}

static bool app_files(struct slice app, struct module_addresses *assets, struct slice *error) {
    struct slice root = path_join(app, TEXT("modules/web"));
    if (!path_canonical(root, &root, nullptr) || !path_starts_with(root, app) || !path_is_directory(root)) {
        *error = TEXT("modules/web is missing or escapes the app directory");
        return false;
    }
    return read_assets(assets, root, root, false, error);
}

bool web_bundle_app_web_dir(struct slice directory, struct slice_slice_map *files, struct slice *error) {
    struct module_addresses assets = {};
    struct slice app;
    struct file_error io;
    if (!path_canonical(directory, &app, &io)) {
        *error = io.text;
        return false;
    }
    TRY(app_files(app, &assets, error));
    EACH (file, assets.files)
        slice_slice_map_put(files, format("exact-app-modules/{}", file->key), file->value);
    return true;
}

static bool module_addresses(const struct local_provider *provider, struct web_projection *context,
                             struct module_addresses *assets, struct slice *error) {
    if (path_is_directory(path_join(provider->app, TEXT("modules/web"))))
        TRY(app_files(provider->app, assets, error));
    struct json listed = context->manifest ? json_member(&context->manifest->json, TEXT("assets"))
                                           : (struct json){};
    if (listed.kind == JSON_ARRAY) {
        EACH (row, listed.array) {
            if (row->kind != JSON_STRING)
                continue;
            struct slice name = row->string;
            if (!slice_starts(name, TEXT("assets/")) || slice_contains(name, TEXT("\\"))) {
                *error = format("app.json: invalid asset path {}", name);
                return false;
            }
            struct path_component_list parts = path_components(name);
            EACH (part, parts) {
                if (part->kind != PATH_NORMAL) {
                    *error = format("app.json: invalid asset path {}", name);
                    return false;
                }
            }
            TRY(read_assets(assets, provider->app, path_join(provider->app, name), true, error));
        }
    }
    assets->directory = format("exact-app-modules/{}/", web_modules_digest(assets->files));
    return true;
}

static void publish_addresses(struct web_projection *context, const struct module_addresses *assets) {
    context->local_workers |= assets->files.count != 0;
    EACH (file, assets->files) {
        struct slice path = format("{}{}", assets->directory, file->key);
        slice_slice_map_put(&context->assets.files, path, file->value);
        struct slice_option ext = path_extension(file->key);
        if (ext.some && slice_in(slice_ascii_lower(ext.value), "avif", "gif", "ico", "jpeg", "jpg", "png", "svg", "webp"))
            slice_slice_map_put(&context->assets.files, format("exact-app-modules/{}", file->key), file->value);
        if (context->recording) {
            struct slice name = format("modules/web/{}", file->key);
            if (slice_starts(file->key, TEXT("assets/")) && !path_exists(path_join(context->directory, name)))
                name = file->key;
            slice_slice_map_put(&context->recording->inputs, name, file->value);
        }
    }
}

static bool literal_string(struct ts_token token) {
    return token.kind == TS_STRING || token.kind == TS_TEMPLATE;
}

// The bundler spells an authored const as var. Keep a literal binding only
// when no later assignment, redeclaration or update can change that value.
static struct slice_option spelled_name(struct ts_tokens tokens, uint32_t index) {
    if (index >= tokens.count)
        return (struct slice_option){};
    struct ts_token argument = tokens.at[index];
    if (literal_string(argument))
        return (struct slice_option){true, argument.text};
    struct slice_option bound = {};
    if (argument.kind != TS_WORD)
        return bound;
    for (uint32_t i = 0; i < tokens.count; ++i) {
        if (tokens.at[i].kind != TS_WORD || !slice_equal(tokens.at[i].text, argument.text))
            continue;
        if (i && ts_is(tokens, i - 1, "."))
            continue;
        if (i && (ts_is(tokens, i - 1, "var") || ts_is(tokens, i - 1, "const") || ts_is(tokens, i - 1, "let"))) {
            if (bound.some || !ts_is(tokens, i + 1, "=") || i + 2 >= tokens.count
                || !literal_string(tokens.at[i + 2]) || !(ts_is(tokens, i + 3, ";") || ts_is(tokens, i + 3, ",")))
                return (struct slice_option){};
            bound = (struct slice_option){true, tokens.at[i + 2].text};
        } else if ((i + 1 < tokens.count && slice_in(tokens.at[i + 1].text, "=", "+=", "-=", "||=", "&&=",
                                                    "?" "?=", "++", "--"))
                   || (i && (ts_is(tokens, i - 1, "++") || ts_is(tokens, i - 1, "--"))))
            return (struct slice_option){};
    }
    return bound;
}

static bool link_addresses(const struct local_provider *provider, const struct module_addresses *assets,
                           struct slice generated, struct ts_tokens tokens, bool lazy, struct slice *script,
                           struct slice *error) {
    for (uint32_t i = 0; i < tokens.count; ++i) {
        if (!ts_is(tokens, i, "__exactModuleURL") || !ts_is(tokens, i + 1, "(")
            || !(ts_is(tokens, i + 3, ")") || ts_is(tokens, i + 3, ",")))
            continue;
        struct slice_option name = spelled_name(tokens, i + 2);
        if (!name.some || slice_slice_map_has(assets->files, name.value))
            continue;
        struct slice_list names = {};
        EACH (file, assets->files)
            PUSH(&names, file->key);
        struct slice hint = slice_starts(name.value, TEXT("assets/"))
                                ? TEXT("List the file or its folder in 'assets' in app.json")
                                : names.count ? format("Use one of {}", slice_join(names, TEXT(", ")))
                                              : TEXT("That directory has no files");
        *error = format("{}: moduleURL({}) names no file in modules/web. {}", provider->entry,
                        json_print(json_text(name.value)), hint);
        return false;
    }
    struct builder kept = {};
    struct slice line, rest = *script;
    while (slice_split_once(rest, TEXT("\n"), &line, &rest)) {
        if (slice_starts(line, TEXT("//")) && slice_contains(line, provider->mark))
            continue;
        put(&kept, line);
        put_byte(&kept, '\n');
    }
    put(&kept, rest);
    struct slice text = slice_replace(built(&kept), generated, TEXT("exact:modules"));
    struct slice mark = format("\"../../../{}/\"", provider->mark);
    struct slice address = format("\"{}../../../{}\"", lazy ? TEXT("../") : TEXT(""), assets->directory);
    *script = slice_replace(text, mark, address);
    if (slice_contains(*script, provider->mark)) {
        *error = format("{}: the bundle names a temporary directory", provider->entry);
        return false;
    }
    return true;
}


// web/src/modules/split.rs. Resolve from the entry so a lazy branch eliminated
// by the bundler cannot publish files that the page will never load.
struct import_site {
    uint32_t from, to, child;
    bool lazy;
    struct slice source;
};
LIST(import_sites, struct import_site);

struct provider_chunk {
    struct slice original, name, text, integrity;
    struct import_sites imports;
    bool common, dynamic;
};
LIST(provider_chunks, struct provider_chunk);

static uint32_t chunk_index(struct provider_chunks chunks, struct slice name) {
    for (uint32_t i = 1; i < chunks.count; ++i)
        if (slice_equal(chunks.at[i].original, name))
            return i;
    return NONE;
}

static bool chunk_imports(struct provider_chunks chunks, uint32_t id, struct ts_tokens tokens) {
    struct provider_chunk *part = &chunks.at[id];
    for (uint32_t i = 0; i < tokens.count; ++i) {
        if (ts_is(tokens, i, "export") && ts_is(tokens, i + 1, "default") && i + 3 < tokens.count
            && slice_starts(tokens.at[i + 2].text, TEXT("require_")) && ts_is(tokens, i + 3, "("))
            part->common = true;
        bool import = ts_is(tokens, i, "import");
        if ((i && ts_is(tokens, i - 1, ".")) || (!import && !ts_is(tokens, i, "export")))
            continue;
        uint32_t at = i + 1;
        bool lazy = import && ts_is(tokens, at, "(");
        if (lazy) {
            if (!ts_is(tokens, at + 2, ")"))
                return false;
            ++at;
        } else if (at >= tokens.count || tokens.at[at].kind != TS_STRING) {
            if (ts_is(tokens, at, "."))
                continue;
            if (!import && !ts_is(tokens, at, "{") && !ts_is(tokens, at, "*"))
                continue;
            while (at < tokens.count && !ts_is(tokens, at, "from") && !ts_is(tokens, at, ";"))
                at = ts_next(tokens, at);
            if (!ts_is(tokens, at, "from"))
                continue;
            ++at;
        }
        struct slice target;
        if (at >= tokens.count || tokens.at[at].kind != TS_STRING
            || !slice_strip_prefix(tokens.at[at].text, TEXT("./"), &target))
            return false;
        uint32_t child = chunk_index(chunks, target);
        if (child == NONE)
            return false;
        uint32_t from = tokens.at[lazy ? i : at].start;
        uint32_t to = tokens.at[at + (uint32_t)lazy].end;
        PUSH(&part->imports, {.from = from, .to = to, .child = child, .lazy = lazy});
        part->dynamic |= lazy;
        i = at;
    }
    return true;
}

static bool collect_fixed(struct provider_chunks chunks, uint32_t id, struct u32_set *seen,
                          struct u32_set *active, struct u32_list *order, struct slice *error) {
    if (u32_set_has(*seen, id))
        return true;
    if (!u32_set_add(active, id)) {
        *error = TEXT("cyclic static imports in provider output");
        return false;
    }
    EACH (link, chunks.at[id].imports)
        if (!link->lazy)
            TRY(collect_fixed(chunks, link->child, seen, active, order, error));
    u32_set_add(seen, id);
    PUSH(order, id);
    return true;
}

static struct slice integrity(struct slice text) {
    struct u8_x32 digest = sha256(text);
    struct slice value = base64_text((struct slice){(const char *)digest.at, sizeof digest.at}, BASE64_STANDARD);
    return format("sha256-{}", value);
}

static struct json load_batches(struct provider_chunks chunks, struct u32_list order, struct slice prefix) {
    struct json_list batches = {}, batch = {};
    struct u32_set current = {};
    EACH (id, order) {
        const struct provider_chunk *part = &chunks.at[*id];
        bool waits = part->dynamic && u32_set_has(current, 0);
        EACH (link, part->imports)
            waits |= !link->lazy && u32_set_has(current, link->child);
        if (waits) {
            PUSH(&batches, json_array(batch));
            batch = (struct json_list){};
            current = (struct u32_set){};
        }
        u32_set_add(&current, *id);
        struct slice name = format("{}{}", prefix, part->name);
        PUSH(&batch, JSON_LIST(json_text(name), json_text(part->integrity)));
    }
    if (batch.count)
        PUSH(&batches, json_array(batch));
    return json_array(batches);
}

// The bundler puts a source path in a line comment. Only inspect gaps between tokens,
// since a template literal or a block comment may contain a line with the same spelling.
static void source_comments(struct slice gap, const struct json *inputs, struct slice *path) {
    while ((gap = slice_trim_start(gap)).length) {
        if (slice_strip_prefix(gap, TEXT("/*"), &gap)) {
            if (!slice_split_once(gap, TEXT("*/"), nullptr, &gap))
                return;
            continue;
        }
        uint32_t end = 0, next = 0;
        while (next < gap.length) {
            uint32_t c = next_code_point(gap, &next);
            if (c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029)
                break;
            end = next;
        }
        struct slice name;
        if (slice_strip_prefix(slice_to(gap, end), TEXT("// "), &name) && json_get(inputs, name))
            *path = name;
        gap = slice_from(gap, next);
    }
}

static void import_sources(struct provider_chunk *part, struct ts_tokens tokens, const struct json *inputs) {
    uint32_t cursor = 0, i = 0;
    struct slice path = {};
    EACH (link, part->imports) {
        if (!link->lazy)
            continue;
        while (i < tokens.count && tokens.at[i].start <= link->from) {
            const struct ts_token *token = &tokens.at[i++];
            if (cursor < token->start)
                source_comments(slice_range(part->text, cursor, token->start), inputs, &path);
            cursor = token->end;
        }
        link->source = path;
    }
}

static bool follows_node(struct slice app, struct slice path) {
    if (!path.length || slice_ends(path, TEXT(".cjs")) || slice_ends(path, TEXT(".cts")))
        return false;
    if (slice_ends(path, TEXT(".mjs")) || slice_ends(path, TEXT(".mts")))
        return true;
    struct slice_option dir = path_parent(path_join(app, path));
    while (dir.some) {
        struct slice text, ignored;
        struct json package;
        if (file_read_text(path_join(dir.value, TEXT("package.json")), &text, nullptr)
            && json_parse(text, &package, &ignored))
            return json_equal(json_member(&package, TEXT("type")), json_text(TEXT("module")));
        dir = path_parent(dir.value);
    }
    return false;
}

static struct slice rewrite_chunk(struct provider_chunks chunks, uint32_t id, struct slice app,
                                  struct slice helper) {
    const struct provider_chunk *part = &chunks.at[id];
    struct builder text = {};
    uint32_t start = 0;
    EACH (link, part->imports) {
        const struct provider_chunk *child = &chunks.at[link->child];
        put(&text, slice_range(part->text, start, link->from));
        if (link->lazy) {
            put_format(&text, "{}(\"{}\"", helper, child->name);
            if (child->common) {
                bool node = follows_node(app, link->source);
                put(&text, node ? TEXT(", true") : TEXT(", false"));
            }
            put_byte(&text, ')');
        } else
            put_format(&text, "\"./{}\"", child->name);
        start = link->to;
    }
    put(&text, slice_from(part->text, start));
    if (part->dynamic)
        put_format(&text, "\nimport {{ __exactImport as {} }} from \"./lazy.mjs\";\n", helper);
    return built(&text);
}

static bool publish_chunks(struct local_provider *provider, struct web_projection *context,
                           struct provider_chunks chunks, uint32_t entry,
                           struct json *batches, struct slice *path, struct slice *error) {
    struct u32_list order = {};
    struct u32_set seen = {}, active = {};
    TRY(collect_fixed(chunks, entry, &seen, &active, &order, error));
    uint32_t opening = order.count;
    for (uint32_t i = 0; i < order.count; ++i) {
        EACH (link, chunks.at[order.at[i]].imports)
            if (link->lazy)
                TRY(collect_fixed(chunks, link->child, &seen, &active, &order, error));
    }
    struct slice helper = TEXT("__exactImport");
    uint32_t number = 0;
    EACH (part, chunks) {
        while (slice_contains(part->text, helper))
            helper = format("{}_", helper);
    }
    EACH (id, order)
        chunks.at[*id].name = *id == entry ? TEXT("index.mjs") : format("chunk-{}.mjs", ++number);
    struct slice_slice_map published = {};
    EACH (id, order) {
        struct provider_chunk *part = &chunks.at[*id];
        part->text = rewrite_chunk(chunks, *id, provider->app, helper);
        slice_slice_map_put(&published, part->name, part->text);
    }
    if (provider->release)
        TRY(minify_files(provider, published, error));
    EACH (id, order) {
        struct provider_chunk *part = &chunks.at[*id];
        part->integrity = integrity(*slice_slice_map_get(published, part->name));
    }
    struct json needs = json_object();
    struct u32_list initial = LIST_OF(struct u32_list, 0u);
    struct u32_set loaded = {};
    for (uint32_t i = 0; i < opening; ++i) {
        PUSH(&initial, order.at[i]);
        u32_set_add(&loaded, order.at[i]);
    }
    bool common = false;
    EACH (id, order) {
        EACH (link, chunks.at[*id].imports) {
            if (!link->lazy)
                continue;
            const struct provider_chunk *child = &chunks.at[link->child];
            if (json_get(&needs, child->name))
                continue;
            common |= child->common;
            struct u32_list closure = {}, pending = {};
            struct u32_set visited = {}, checking = {};
            TRY(collect_fixed(chunks, link->child, &visited, &checking, &closure, error));
            EACH (dep, closure)
                if (*dep == link->child || !u32_set_has(loaded, *dep))
                    PUSH(&pending, *dep);
            json_set(&needs, child->name, load_batches(chunks, pending, TEXT("")));
        }
    }
    static const char source[] = {
#embed "../../../web/src/modules/lazy.js"
    };
    struct slice lazy = {source, sizeof source};
    TRY(web_alternative(&lazy, TEXT("common"), common, error));
    lazy = slice_replace(lazy, TEXT("/*files*/{}"), json_print(needs));
    struct slice loader = slice_replace(pinned(true), TEXT("export "), TEXT(""));
    lazy = format("{}{}", loader, lazy);
    if (provider->release)
        TRY(minify_file(provider, TEXT("lazy.mjs"), &lazy, error));
    slice_slice_map_put(&published, TEXT("lazy.mjs"), lazy);
    chunks.at[0].integrity = integrity(lazy);
    struct slice base = format("exact-pkg/local/{}/{}/", provider->slug, web_modules_digest(published));
    *batches = load_batches(chunks, initial, base);
    *path = format("{}index.mjs", base);
    EACH (file, published)
        slice_slice_map_put(&context->assets.files, format("{}{}", base, file->key), file->value);
    return true;
}

static bool publish_provider(struct local_provider *provider, struct web_projection *context,
                             struct json *batches, struct slice *path, struct slice *error) {
    *batches = json_array((struct json_list){});
    struct json graph;
    TRY(bundle_scripts(provider, &graph, error));
    struct slice generated = {};
    struct json inputs = json_member(&graph, TEXT("inputs"));
    TRY(check_inputs(provider, inputs, &generated, error));
    struct json outputs = json_member(&graph, TEXT("outputs"));
    if (outputs.kind != JSON_OBJECT) {
        *error = TEXT("missing provider output");
        return false;
    }
    struct provider_chunks chunks = {};
    PUSH(&chunks, {.name = TEXT("lazy.mjs")});
    struct slice root = path_join(provider->scratch, TEXT("provider"));
    EACH (file, outputs.object) {
        struct slice_option name = path_file_name(file->key);
        if (!name.some || !slice_ends(name.value, TEXT(".mjs"))) {
            *error = format("{}: package styles and assets separately", provider->entry);
            return false;
        }
        if (slice_is(name.value, "index.mjs"))
            TRY(check_exports(provider, json_member(&file->value, TEXT("exports")), error));
        struct provider_chunk part = {.original = name.value};
        TRY(read_text(path_join(root, name.value), &part.text, error));
        PUSH(&chunks, part);
    }
    uint32_t entry = chunk_index(chunks, TEXT("index.mjs"));
    if (entry == NONE) {
        *error = TEXT("missing provider entry");
        return false;
    }
    struct module_addresses addresses = {};
    if (generated.length)
        TRY(module_addresses(provider, context, &addresses, error));
    struct u32_list next = LIST_OF(struct u32_list, entry);
    struct u32_set reached = {};
    bool lazy = false;
    for (uint32_t i = 0; i < next.count; ++i) {
        uint32_t id = next.at[i];
        if (!u32_set_add(&reached, id))
            continue;
        struct provider_chunk *part = &chunks.at[id];
        struct ts_tokens tokens = {};
        if (!ts_lex(part->text, &tokens) || !chunk_imports(chunks, id, tokens)) {
            *error = format("{}: use static paths to bundle every imported dependency", provider->entry);
            return false;
        }
        if (entry == id)
            lazy = part->imports.count != 0;
        if (generated.length) {
            struct slice before = part->text;
            TRY(link_addresses(provider, &addresses, generated, tokens, lazy, &part->text, error));
            if (part->imports.count && !slice_equal(before, part->text)) {
                part->imports = (struct import_sites){};
                tokens = (struct ts_tokens){};
                if (!ts_lex(part->text, &tokens) || !chunk_imports(chunks, id, tokens)) {
                    *error = format("{}: cannot link moduleURL", provider->entry);
                    return false;
                }
            }
        }
        if (part->dynamic)
            import_sources(part, tokens, &inputs);
        EACH (site, part->imports)
            PUSH(&next, site->child);
    }
    struct json api;
    TRY(provider_api(&provider->schema, &api, error));
    struct slice *script = &chunks.at[entry].text;
    *script = format("{}\nexport const __exact = {};\n", *script, json_print(api));
    if (lazy) {
        TRY(publish_chunks(provider, context, chunks, entry, batches, path, error));
    } else {
        if (provider->release)
            TRY(minify_file(provider, TEXT("index.mjs"), script, error));
        struct u8_x32 digest = sha256(*script);
        *path = format("exact-pkg/local/{}/{}.mjs", provider->slug, hex_text(digest.at, sizeof digest.at));
        slice_slice_map_put(&context->assets.files, *path, *script);
    }
    publish_addresses(context, &addresses);
    return true;
}

bool web_local_bundle_files(struct web_projection *context, struct slice package, struct json *views,
                            struct slice_set *grants, struct json *batches, struct slice *path,
                            struct slice *error) {
    struct local_provider provider = {.release = !context->recording || !context->recording->development};
    TRY(local_slug(package, &provider.slug, error));
    struct file_error io;
    if (!path_canonical(context->directory, &provider.app, &io)) {
        *error = io.text;
        return false;
    }
    struct slice entry;
    TRY(load_provider(context->plan, provider.app, package, &provider.schema, &entry, error));
    provider.entry = format("modules/{}/{}", provider.slug, entry);
    if (!web_bundler_path(&provider.tool, error)) {
        *error = format("{}: {}", package, *error);
        return false;
    }
    if (!temporary_directory_new((struct temporary_options){}, &provider.scratch, &io)) {
        *error = io.text;
        return false;
    }
    bool ok = publish_provider(&provider, context, batches, path, error);
    directory_remove_all(provider.scratch, nullptr);
    if (!ok)
        return false;
    EACH (grant, provider.schema.slices.at[0].grants)
        if (grant->kind == GRANT_SPEC_CAPABILITY)
            slice_set_add(grants, grant->capability.name);
    EACH (view, provider.schema.views) {
        struct slice tag = local_view_tag(package, view->name);
        struct json *row = json_get(views, tag);
        if (row && row->kind == JSON_ARRAY && row->array.count == 2)
            row->array.at[1] = json_text(view->name);
    }
    return true;
}
