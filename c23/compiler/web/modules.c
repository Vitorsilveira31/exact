// web/src/modules.rs
#include "modules.h"
#include "account.h"
#include "module-events.h"
#include "module-packages.h"
#include "module-login.h"
#include "module-views.h"
#include "local-modules.h"
#include "resources.h"
#include "emit-expr.h"
#include "publish.h"
#include "../base/command.h"
#include "../modules/modules.h"

struct web_modules {
    struct slice host, grants, events, copy;
    struct slice_slice_map loaders;
    struct json views, configs, streams, split;
    bool local, answers, files, reads, keyed, app_sources, browser, login, callbacks;
};

static struct slice inline_json(struct json value) {
    struct slice text = slice_replace(json_print(value), TEXT("<"), TEXT("\\u003c"));
    text = slice_replace(text, TEXT("-->"), TEXT("--\\u003e"));
    text = slice_replace(text, TEXT("\u2028"), TEXT("\\u2028"));
    return slice_replace(text, TEXT("\u2029"), TEXT("\\u2029"));
}

static struct slice quote(struct slice text) {
    return inline_json(json_text(text));
}

static struct slice page_name(const struct plan *plan, struct str_id extension, struct str_id package) {
    struct slice ext = plan_str(plan, extension), pkg = plan_str(plan, package);
    return slice_starts(pkg, TEXT("local/")) && !slice_starts(ext, TEXT("local/")) ? pkg : ext;
}

bool web_modules_enabled(const struct web_projection *context) {
    return context->modules && (context->modules->loaders.count || context->modules->browser);
}

bool web_module_command_answers(const struct web_projection *context) {
    return context->modules && context->modules->answers;
}

bool web_app_sources(const struct web_projection *context) {
    return context->modules && context->modules->app_sources;
}

const struct json *web_module_view(const struct web_projection *context, struct slice tag) {
    return context->modules ? json_get(&context->modules->views, tag) : nullptr;
}

const struct modules_row *web_module_operation(const struct plan *plan, struct slice name) {
    EACH (row, plan->modules)
        if (slice_equal(plan_str(plan, plan->sources.at[row->source].name), name))
            return row;
    return nullptr;
}

static struct json metadata(const struct plan *plan, const struct modules_row *row) {
    struct json doc;
    struct slice problem;
    return json_parse(plan_str(plan, row->substitute), &doc, &problem) ? doc : json_null();
}

bool web_module_call(struct web_projection *context, const struct modules_row *row, struct slice arguments,
                     struct slice signal, struct slice sample, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct slice ext = page_name(plan, row->extension, row->package);
    if (plan->module_events.count && slice_is(plan_str(plan, row->request), "always"))
        put(out, TEXT("!$userTurn()?Promise.reject(Error('This operation needs user activation')):"));
    if (context->modules && context->modules->browser
        && slice_equal(plan_str(plan, row->package), BROWSER_PACKAGE_ID)) {
        put_format(out, "$browser[{}](({})[0],{})", quote(plan_str(plan, row->declared)),
                   arguments.length ? arguments : TEXT("[]"), signal.length ? signal : TEXT("undefined"));
        return true;
    }
    if (!web_modules_enabled(context) || !slice_slice_map_has(context->modules->loaders, ext)) {
        *error = format("Missing web implementation for {}", ext);
        return false;
    }
    struct json doc = metadata(plan, row);
    const struct json *command = json_get(&doc, TEXT("viewCommand"));
    put_format(
        out, "$modReady.then(h=>h.call({},{},{},{},{},{}))", quote(ext), quote(plan_str(plan, row->declared)),
        arguments.length ? arguments : TEXT("[]"), signal.length ? signal : TEXT("undefined"),
        command ? inline_json(*command) : TEXT("undefined"), sample.length ? sample : TEXT("undefined"));
    return true;
}

static bool standard(const struct web_modules *modules, struct slice extension) {
    const struct slice *file = slice_slice_map_get(modules->loaders, extension);
    return file && slice_starts(*file, format("exact-pkg/{}/", extension));
}

bool web_module_command(const struct plan *plan, uint32_t id) {
    struct slice name = plan_str(plan, (struct str_id){id});
    return slice_is(name, "copyText") || web_module_operation(plan, name);
}

static bool copy_text(struct web_projection *context, uint32_t argc, struct slice *error) {
    struct json list = json_member(&context->manifest->json, TEXT("grants"));
    bool granted = false;
    if (list.kind == JSON_ARRAY) {
        EACH (grant, list.array) {
            if (grant->kind != JSON_STRING)
                continue;
            struct slice_list words = slice_split_whitespace(grant->string);
            granted |= words.count && slice_is(words.at[0], "clipboard.write");
        }
    }
    if (!granted || argc != 1) {
        *error = TEXT("`copyText(value)` needs the `clipboard.write` grant in app.json.");
        return false;
    }
    if (web_account_declared(context->plan)) {
        *error = TEXT("The package `@exact/clipboard` is not supported beside account operations");
        return false;
    }
    if (!context->modules)
        context->modules = NEW(struct web_modules);
    if (context->modules->copy.length)
        return true;
    static const char source[] = {
#embed "../../../web/src/copy-text.js"
    };
    bool events = false;
    EACH (handler, context->plan->handlers)
        events |= handler->event == EVENT_KIND_COPY;
    struct slice script = {source, sizeof source};
    TRY(web_alternative(&script, TEXT("event"), events, error));
    if (events)
        script = slice_replace(script, TEXT("r._copying"), TEXT("document.documentElement._copying"));
    context->modules->copy = script;
    return true;
}

bool web_emit_module_command(struct web_projection *context, struct plan_code code, uint32_t start,
                             uint32_t end, uint32_t locals, struct bytecode_instruction op,
                             struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct slice name = plan_str(plan, (struct str_id){(uint32_t)op.args.at[0]});
    const struct modules_row *row = web_module_operation(plan, name);
    uint32_t argc = (uint32_t)op.args.at[1];
    if (!row && slice_is(name, "copyText")) {
        TRY(copy_text(context, argc, error));
        put(out, TEXT("(w.copies?"
                      "?=[]).push("));
        TRY(web_emit_range_locals(context, code, start, end, locals, out, error));
        put(out, TEXT(");"));
        return true;
    }
    if (!row || row->live || plan->sources.at[row->source].params.len != argc) {
        *error = format("Unsupported module command {}", name);
        return false;
    }
    put(out, TEXT("(w.moduleCommands?"
                  "?=[]).push([("));
    TRY(web_module_request(context, row, out, error));
    put(out, TEXT(")("));
    TRY(web_emit_arguments(context, code, start, end, locals, argc, out, error));
    put_format(out, ").module,{}]);", quote(plan_str(plan, row->declared)));
    return true;
}

void web_module_commands_finish(const struct web_projection *context, struct builder *out) {
    if (context->modules && context->modules->copy.length) {
        if (context->plan->module_events.count)
            put(out, TEXT("if($userTurn())"));
        put(out, TEXT("if(w.copies)for(const text of w.copies)copyText(text);"));
    }
    if (context->plan->modules.count) {
        put(out, TEXT("if(w.moduleCommands)for(const [run,op] of w.moduleCommands)"));
        put(out, web_module_wakes(context->plan) ? TEXT("$wakeCommand(run)") : TEXT("run()"));
        put(out, TEXT(".catch(e=>console.error('exact: '+op+' did nothing.',e));"));
    }
}

static bool runtime(struct web_projection *context, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/modules.js"
    };
    struct web_modules *modules = context->modules;
    bool streams = modules->streams.object.count != 0;
    struct slice text = {source, sizeof source};
    TRY(web_alternative(&text, TEXT("streams"), streams, error));
    TRY(web_alternative(&text, TEXT("answers"), modules->answers, error));
    TRY(web_alternative(&text, TEXT("local"), modules->local, error));
    if (modules->local)
        text = slice_replace(text, TEXT("/*pinned*/\n"),
                             modules->split.object.count ? web_local_pinned_split() : web_local_pinned());
    TRY(web_alternative(&text, TEXT("keyed"), modules->keyed, error));
    TRY(web_alternative(&text, TEXT("typed"), modules->local || streams, error));
    if (streams)
        text = slice_replace(text, TEXT("const standardStreams = {};"),
                             format("const standardStreams = {};", json_print(modules->streams)));
    TRY(web_alternative(&text, TEXT("files"), modules->files, error));
    struct slice waits[] = {TEXT("auth-session"),  TEXT("contacts"), TEXT("location"), TEXT("media"),
                            TEXT("notifications"), TEXT("passkeys"), TEXT("photos"),   TEXT("sign-in")};
    struct slice_list choices = {};
    for (size_t i = 0; i < sizeof waits / sizeof waits[0]; ++i)
        if (standard(modules, waits[i]))
            PUSH(&choices, format("extension === {}", quote(waits[i])));
    TRY(web_alternative(&text, TEXT("waits"), choices.count != 0, error));
    text = slice_replace(text, TEXT("extension === \"location\""), slice_join(choices, TEXT(" || ")));
    TRY(web_alternative(&text, TEXT("reads"), modules->reads && standard(modules, TEXT("clipboard")), error));
    TRY(web_alternative(&text, TEXT("named"), false, error));
    TRY(web_alternative(&text, TEXT("login"), modules->login, error));
    if (modules->callbacks) {
        struct slice provider = TEXT("contextFor(extension, mod.__exact)");
        if (!slice_contains(text, provider)) {
            *error = TEXT("Missing provider context in web module runtime");
            return false;
        }
        text = slice_replace_first(
            text, provider,
            TEXT("Object.assign(contextFor(extension, mod.__exact),options.lifecycle(extension))"));
    }
    struct slice_slice_map files = {};
    slice_slice_map_put(&files, TEXT(""), text);
    modules->host = format("exact-modules.{}.mjs", web_modules_digest(files));
    slice_slice_map_put(&context->assets.files, modules->host, text);
    return true;
}

static struct slice grants(const struct manifest *manifest, bool all, struct slice_set local) {
    struct json list = json_member(&manifest->json, TEXT("grants"));
    struct slice_list selected = {};
    if (list.kind == JSON_ARRAY) {
        EACH (grant, list.array) {
            if (grant->kind != JSON_STRING)
                continue;
            struct slice_list fields = slice_split_whitespace(grant->string);
            if (all || (fields.count && slice_set_has(local, fields.at[0])))
                PUSH(&selected, grant->string);
        }
    }
    return slice_join(selected, TEXT("\n"));
}

static bool stream_api(struct web_modules *modules, struct slice ext, struct slice operation,
                       struct json spec, struct slice *error) {
    struct json item = json_member(&spec, TEXT("streamItem"));
    struct json stream = json_member(&spec, TEXT("stream"));
    if (item.kind != JSON_OBJECT || stream.kind == JSON_NULL) {
        *error = format("Missing stream declaration for {}.{}", ext, operation);
        return false;
    }
    struct json api = json_member(&modules->streams, ext);
    struct json name = json_member(&item, TEXT("name"));
    if (modules->local && name.kind == JSON_STRING) {
        struct json shapes = json_member(&spec, TEXT("schemaShapes"));
        struct json record = json_member(&shapes, name.string);
        if (record.kind != JSON_OBJECT) {
            *error = format("Missing stream shape {}", name.string);
            return false;
        }
        EACH (field, record.object) {
            struct json type = json_member(&field->value, TEXT("type"));
            field->value = type.kind == JSON_STRING && slice_starts(type.string, TEXT("enum<"))
                               ? OBJECT({TEXT("kind"), json_text(TEXT("string"))})
                               : json_member(&field->value, TEXT("wire"));
        }
        struct json types = json_member(&api, TEXT("types"));
        json_set(&types, name.string, record);
        json_set(&api, TEXT("types"), types);
    }
    struct json streams = json_member(&api, TEXT("streams"));
    json_set(&streams, operation, JSON_LIST(item, stream));
    json_set(&api, TEXT("streams"), streams);
    json_set(&modules->streams, ext, api);
    modules->keyed |= slice_is(operation, "playbackLevel");
    return true;
}

static bool operations(const struct plan *plan, struct web_modules *modules, struct slice *error) {
    EACH (row, plan->modules) {
        struct slice pkg = plan_str(plan, row->package);
        struct slice ext = page_name(plan, row->extension, row->package);
        struct slice op = plan_str(plan, row->declared);
        struct json spec = metadata(plan, row);
        struct json command = json_member(&spec, TEXT("viewCommand"));
        struct json effect = json_member(&spec, TEXT("effect"));
        modules->answers |= command.kind == JSON_OBJECT && !(effect.kind == JSON_BOOL && effect.boolean);
        modules->reads |= slice_is(ext, "clipboard") && slice_is(op, "readText");
        if (row->live
            && (slice_is(pkg, "@exact/device") || slice_is(pkg, "@exact/media")
                || slice_is(pkg, "@exact/notifications")))
            TRY(stream_api(modules, ext, op, spec, error));
    }
    return true;
}

static bool app_sources(struct json listed) {
    if (listed.kind == JSON_ARRAY)
        EACH (entry, listed.array)
            if (entry->kind == JSON_STRING && slice_is(entry->string, "app-sources"))
                return true;
    return false;
}

static bool account_app_needed(const struct plan *plan) {
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        if (!sources_host_owned_source(name) && !plan_fetch_named(plan, name)
            && !plan_module_named(plan, name))
            return true;
    }
    EACH (node, plan->nodes)
        if (sites_file_input(plan, node))
            return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_DROP || handler->event == EVENT_KIND_PASTE)
            return true;
    EACH (action, plan->actions) {
        EACH (step, bytecode_instructions(plan_code(plan, action->body))) {
            if (!step->ok)
                continue;
            struct bytecode_instruction op = step->value;
            if (op.op == OPCODE_COMMAND && op.args.at[1] >= 4
                && slice_is(plan_str(plan, (struct str_id){(uint32_t)op.args.at[0]}), "share"))
                return true;
            if (op.op == OPCODE_SEND && op.args.at[2] >= 4
                && slice_equal(plan_str(plan, (struct str_id){(uint32_t)op.args.at[1]}), SHARE_SEND))
                return true;
        }
    }
    return false;
}

static bool app_provider(struct web_projection *context, struct slice_set tags, struct slice *error) {
    struct web_modules *modules = context->modules;
    struct json listed = json_member(&context->manifest->json, TEXT("modules"));
    if (!context->directory.length || (!tags.count && listed.kind == JSON_NULL))
        return true;
    bool trusted = app_sources(listed);
    bool account = web_account_declared(context->plan);
    if (account && (!trusted || !account_app_needed(context->plan)))
        return true;
    struct slice root = path_join(context->directory, TEXT("modules/web"));
    struct slice entry = TEXT("index.mjs");
    if (!path_is_file(path_join(root, entry))) {
        entry = TEXT("index.js");
        if (!path_is_file(path_join(root, entry)))
            return true;
    }
    struct slice_slice_map published = {}, files = {};
    TRY(web_bundle_app_web_dir(context->directory, &published, error));
    EACH (file, published) {
        struct slice name;
        if (slice_strip_prefix(file->key, TEXT("exact-app-modules/"), &name))
            slice_slice_map_put(&files, name, file->value);
    }
    if (!slice_slice_map_has(files, entry)) {
        *error = format("Missing modules/web/{}", entry);
        return false;
    }
    if (account) {
        struct slice factory;
        TRY(web_module_login(files, entry, &factory, error));
        slice_slice_map_put(&files, entry, factory);
        modules->login = true;
    }
    struct slice directory = format("exact-app-modules/{}/", web_modules_digest(files));
    EACH (file, files) {
        slice_slice_map_put(&context->assets.files, format("{}{}", directory, file->key), file->value);
        struct slice_option ext = path_extension(file->key);
        if (ext.some
            && slice_in(slice_ascii_lower(ext.value), "avif", "gif", "ico", "jpeg", "jpg", "png", "svg",
                        "webp"))
            slice_slice_map_put(&context->assets.files, format("exact-app-modules/{}", file->key),
                                file->value);
        if (context->recording)
            slice_slice_map_put(&context->recording->inputs, format("modules/web/{}", file->key),
                                *slice_slice_map_get(published, format("exact-app-modules/{}", file->key)));
    }
    slice_slice_map_put(&modules->loaders, TEXT("app"), format("{}{}", directory, entry));
    EACH (tag, tags)
        json_set(&modules->views, *tag, JSON_LIST(json_text(TEXT("app")), json_text(*tag)));
    modules->app_sources = trusted;
    return true;
}

// A mounted provider can outlive the login whose sources created it.
static bool account_providers(const struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    EACH (node, plan->nodes) {
        struct slice_option tag = web_native_view_tag(plan, node);
        if (!tag.some && node->surface.some)
            tag = (struct slice_option){true, plan_str(plan, plan_surface(plan, node->surface.value)->name)};
        if (tag.some) {
            *error = format("The view `{}` is not supported beside account operations", tag.value);
            return false;
        }
    }
    struct slice package = {};
    if (plan->modules.count)
        package = plan_str(plan, plan->modules.at[0].package);
    else if (plan->views.count)
        package = plan_str(plan, plan->views.at[0].package);
    else if (plan->module_events.count)
        package = plan_str(plan, plan->module_events.at[0].package);
    if (package.length) {
        *error = format("The package `{}` is not supported beside account operations", package);
        return false;
    }
    struct json listed = json_member(&context->manifest->json, TEXT("modules"));
    if (!app_sources(listed))
        return true;
    struct slice dir = path_join(context->directory, TEXT("modules/web"));
    bool explicit =
        path_is_file(path_join(dir, TEXT("index.mjs"))) || path_is_file(path_join(dir, TEXT("index.js")));
    EACH (row, plan->sources) {
        struct slice name = plan_str(plan, row->name);
        if (sources_host_owned_source(name) || plan_fetch_named(plan, name))
            continue;
        if (slice_is(name, "then") || (explicit && slice_in(name, "destroy", "dispose"))) {
            *error = format("The trusted source `{}` is not supported beside account operations", name);
            return false;
        }
    }
    return true;
}

bool web_modules_prepare(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    if (web_account_declared(plan))
        TRY(account_providers(context, error));
    struct slice_set tags = {};
    EACH (node, plan->nodes) {
        struct slice_option tag = web_native_view_tag(plan, node);
        if (tag.some)
            slice_set_add(&tags, tag.value);
    }
    if (!plan->modules.count && !plan->views.count && !plan->module_events.count && !tags.count
        && !json_get(&context->manifest->json, TEXT("modules")))
        return true;
    struct web_modules *modules = NEW(struct web_modules);
    context->modules = modules;
    modules->configs = json_object();
    modules->views = json_object();
    modules->streams = json_object();
    modules->split = json_object();
    struct slice_slice_map packages = {};
    EACH (row, plan->modules) {
        struct slice ext = page_name(plan, row->extension, row->package);
        slice_slice_map_put(&packages, ext, plan_str(plan, row->package));
    }
    EACH (view, plan->views) {
        struct slice ext = page_name(plan, view->extension, view->package);
        struct slice pkg = plan_str(plan, view->package), tag = plan_str(plan, view->tag);
        slice_slice_map_put(&packages, ext, pkg);
        struct slice name = slice_starts(pkg, TEXT("local/")) ? TEXT("") : tag;
        json_set(&modules->views, tag, JSON_LIST(json_text(ext), json_text(name)));
        slice_set_remove(&tags, tag);
    }
    EACH (event, plan->module_events) {
        struct slice raised = plan_str(plan, event->raised);
        if (!slice_in(raised, "emit", "activation", "wake") || !event->hold
            || (slice_is(raised, "wake") && !event->budget)) {
            *error = format("The web publisher cannot deliver a package event raised by {}", raised);
            return false;
        }
        struct slice ext = page_name(plan, event->extension, event->package);
        slice_slice_map_put(&packages, ext, plan_str(plan, event->package));
    }
    struct slice_set local_grants = {};
    struct slice_slice_map interfaces = {};
    TRY(app_provider(context, tags, error));
    bool app_grants = modules->loaders.count != 0;
    EACH (package, packages) {
        struct slice path, pkg = package->value, ext = package->key;
        if (slice_starts(pkg, TEXT("local/"))) {
            modules->local = true;
            struct json batches = json_array((struct json_list){});
            TRY(web_local_bundle_files(context, pkg, &modules->views, &local_grants, &batches, &path, error));
            if (batches.kind == JSON_ARRAY && batches.array.count)
                json_set(&modules->split, ext, batches);
            else if (!slice_slice_map_has(context->assets.files, path)) {
                *error = format("Missing bundled provider for {}", pkg);
                return false;
            }
        } else if (slice_equal(pkg, BROWSER_PACKAGE_ID)) {
            modules->browser = true;
            continue;
        } else {
            app_grants = true;
            TRY(web_standard_provider(context, pkg, ext, &interfaces, &path, error));
            TRY(web_module_config(context, pkg, ext, &modules->configs, error));
        }
        slice_slice_map_put(&modules->loaders, ext, path);
    }
    if (interfaces.count) {
        struct slice directory = format("exact-pkg/{}/", web_modules_digest(interfaces));
        EACH (file, interfaces)
            slice_slice_map_put(&context->assets.files, format("{}{}", directory, file->key), file->value);
        EACH (loader, modules->loaders)
            if (!loader->value.length)
                loader->value = format("{}{}.mjs", directory, loader->key);
    }
    if (!modules->loaders.count)
        return true;
    EACH (file, context->assets.files)
        if (slice_starts(file->key, TEXT("exact-pkg/media/")) && slice_ends(file->key, TEXT("/audio.mjs")))
            modules->files = true;
    modules->grants = grants(context->manifest, app_grants, local_grants);
    modules->callbacks = interfaces.count || plan->module_events.count;
    TRY(operations(plan, modules, error));
    return runtime(context, error);
}

bool web_module_events(struct web_projection *context,
                       bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *,
                                      struct slice *),
                       struct slice *error) {
    const struct plan *plan = context->plan;
    if (!plan->module_events.count)
        return true;
    struct builder events = {};
    EACH (event, plan->module_events) {
        struct slice ext = page_name(plan, event->extension, event->package);
        struct slice name = format("{}.{}", ext, plan_str(plan, event->declared));
        struct params_range params = plan_action(plan, event->action)->params;
        struct json_list shapes = {};
        for (uint32_t i = 0; i < params.len; ++i) {
            struct json shape;
            TRY(web_module_event_shape(plan, plan_param(plan, params.start + i)->ty, 0, &shape, error));
            PUSH(&shapes, shape);
        }
        struct slice run;
        TRY(action(context, event->action, 0, &run, error));
        if (events.length)
            put_byte(&events, ',');
        put_format(&events, "[{}]:$moduleEvent({},{},{},{},{},{})", quote(name), quote(name),
                   inline_json(json_array(shapes)), event->hold, run, quote(plan_str(plan, event->raised)),
                   event->budget);
    }
    context->modules->events = built(&events);
    return true;
}

void web_modules_runtime(const struct web_projection *context, struct builder *out) {
    if (context->modules && context->modules->copy.length) {
        put_byte(out, '\n');
        put(out, context->modules->copy);
        put_byte(out, '\n');
    }
    if (!web_modules_enabled(context))
        return;
    const struct web_modules *modules = context->modules;
    // A popup needs the original user gesture, even while the host downloads.
    if (modules->browser) {
        static const char browser[] = {
#embed "../../../modules/packages/in-app-browser/web/in-app-browser.mjs"
        };
        struct slice implementation;
        if (!slice_strip_prefix((struct slice){browser, sizeof browser}, TEXT("export "), &implementation))
            UNREACHABLE("browser adapter entry point");
        put(out, TEXT("const $browser=("));
        put(out, implementation);
        put(out, TEXT(")({root:document.body});addEventListener('pagehide',e=>{if(!e.persisted)$browser."
                      "destroy();});"));
        if (!modules->loaders.count)
            return;
    }
    struct slice base = context->plan->routes.count ? TEXT("/") : TEXT("./");
    struct slice url = quote(format("{}{}", base, modules->host));
    if (modules->callbacks)
        web_module_dispatch(context, modules->events, out);
    put(out, TEXT("let $modHidden=false,$modHost=null;const $modReady=(()=>import("));
    put(out, url);
    put(out, TEXT("))().then(m=>{const pinned=m.pinned;$modHost=m.modules({},{"));
    EACH (loader, modules->loaders) {
        if (loader != modules->loaders.at)
            put(out, TEXT(","));
        struct slice path = quote(format("{}{}", base, loader->value));
        put_format(out, "{}:()=>", quote(loader->key));
        const struct json *batches = json_get(&modules->split, loader->key);
        if (batches) {
            struct json imports = json_clone(*batches);
            EACH (batch, imports.array) {
                EACH (file, batch->array) {
                    struct json *name = &file->array.at[0];
                    name->string = format("{}{}", base, name->string);
                }
            }
            put_format(out, "m.pinnedAll({})", inline_json(imports));
        } else if (slice_starts(loader->value, TEXT("exact-pkg/local/"))) {
            const struct slice *file = slice_slice_map_get(context->assets.files, loader->value);
            struct u8_x32 digest = sha256(*file);
            struct slice sri =
                base64_text((struct slice){(const char *)digest.at, sizeof digest.at}, BASE64_STANDARD);
            put_format(out, "pinned({},'sha256-{}')", path, sri);
        } else {
            put_format(out, "import({})", path);
        }
    }
    put_format(out, "}}, {},{},{{configs:{},grants:{}{}{}}});", inline_json(modules->views),
               modules->callbacks ? TEXT("$moduleEvents") : TEXT("{}"), inline_json(modules->configs),
               quote(modules->grants), modules->callbacks ? TEXT(",lifecycle:$moduleContext") : TEXT(""),
               modules->login ? TEXT(",login:()=>$account.source()") : TEXT(""));
    put(out, TEXT("$modHost(document.body);if($modHidden)$modHost.destroy();return $modHost;});"
                  "addEventListener('pagehide',e=>{if(!e.persisted){$modHidden=true;"));
    if (modules->callbacks)
        put(out, TEXT("$moduleLife.abort();"));
    put(out, TEXT("$modHost?.destroy();}});"));
    if (modules->views.object.count)
        put(out, web_module_view_helpers());
}
