// apple/tool/src/build/native_views/{local,calls}.rs. Embedded iOS registration.
#include "ios-modules.h"
#include "ios-clipboard.h"
#include "ios-module-bindings.h"
#include "ios-modules-release.h"
#include "ios-sdk-host.h"
#include "../modules/modules.h"
#include "../core-plan/core-plan.h"
#include "../base/file.h"

struct ios_registry {
    struct builder imports, operations, commands, views, launch, start;
    struct slice_set hatches;
    struct slice_slice_map providers, files;
    bool legacy, uses;
};

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool swift_sources(struct slice base, struct slice directory, struct slice_set *seen, bool *found,
                          struct slice *error) {
    if (!slice_set_add(seen, directory))
        return refuse(error,
                      format("remove the cycle or duplicate directory in modules/apple at {}", directory));
    struct directory_entry_list entries;
    struct file_error io;
    if (!directory_entries(directory, &entries, &io))
        return refuse(error, format("cannot read {}: {}", directory, io.text));
    EACH (entry, entries) {
        if (slice_starts(entry->name, TEXT(".")))
            continue;
        struct slice path;
        if (!path_canonical(entry->path, &path, &io))
            return refuse(error, format("cannot resolve {}: {}", entry->path, io.text));
        if (!path_starts_with(path, base))
            return refuse(error, format("modules/apple file {} escapes modules/apple", entry->path));
        if (entry->kind == FILE_LINK) {
            if (slice_set_has(*seen, path))
                return refuse(error,
                              format("remove the directory cycle in modules/apple at {}", entry->path));
            return refuse(error, format("native Swift source {} may not be a symlink", entry->path));
        }
        if (path_starts_with(path, path_join(base, TEXT("apple/launch"))))
            continue;
        if (entry->kind == FILE_DIRECTORY) {
            if (slice_equal(directory, base) && slice_in(entry->name, "Frameworks", "SDK"))
                continue;
            TRY(swift_sources(base, path, seen, found, error));
        } else if (entry->kind == FILE_REGULAR && slice_is(path_extension(path).value, "swift"))
            *found = true;
    }
    return true;
}

static bool discover(struct slice app, bool *found, struct slice *error) {
    struct slice directory = path_join(app, TEXT("modules/apple"));
    if (!path_exists(directory))
        return true;
    struct slice base;
    struct file_error io;
    if (!path_canonical(directory, &base, &io))
        return refuse(error, format("cannot open modules/apple: {}", io.text));
    if (slice_equal(base, app) || !path_starts_with(base, app))
        return refuse(error, TEXT("modules/apple escapes the app directory"));
    if (!path_is_directory(base))
        return refuse(error, TEXT("modules/apple must be a directory"));
    struct slice_set seen = {};
    return swift_sources(base, base, &seen, found, error);
}

static bool local_view(const struct plan *plan, struct slice tag) {
    EACH (view, plan->views)
        if (slice_equal(plan_str(plan, view->tag), tag))
            return slice_starts(plan_str(plan, view->package), TEXT("local/"));
    return false;
}

static bool legacy_requests(const struct plan *plan, struct slice app, struct ios_registry *r,
                            struct slice *error) {
    struct slice_set declared = {};
    uint16_t ios = plan_hatch_platform_bit(TEXT("ios"));
    EACH (hatch, plan->hatches) {
        struct slice word = plan_str(plan, hatch->word);
        if ((hatch->platforms & ios) && word.length && !slice_is(word, "arranged-panes"))
            slice_set_add(&declared, word);
    }
    bool dynamic = false;
    struct slice_option first = {};
    EACH (node, plan->nodes) {
        EACH (b, sites_node_bindings(plan, node)) {
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME)) {
                struct slice_option tag = native_tables_literal_string(plan, b->expr);
                if (tag.some && local_view(plan, tag.value))
                    continue;
                if (!r->uses)
                    first = tag;
                r->uses = true;
            } else if (declared.count && bindings_row_is_prop(*b, GENERATED_PROP_ID_HATCH)) {
                struct slice_option word = native_tables_literal_string(plan, b->expr);
                if (!word.some)
                    dynamic = true;
                else if (slice_set_has(declared, word.value))
                    slice_set_add(&r->hatches, word.value);
            }
        }
    }
    if (dynamic)
        r->hatches = declared;
    if (!r->uses && !r->hatches.count)
        return true;
    TRY(discover(app, &r->legacy, error));
    if (r->legacy)
        return true;
    if (r->uses) {
        struct slice view = first.some ? format("Native view `{}`", first.value) : TEXT("A native view");
        return refuse(
            error, format("{} requires an implementation in `modules/apple/*.swift`. "
                          "Define an `ExactModule` subclass and `let exactModule: ExactModule.Type = ...`.",
                          view));
    }
    r->hatches = (struct slice_set){};
    return true;
}

static bool view_command(const struct module_schema *schema, struct slice view, struct slice command) {
    EACH (decl, schema->views)
        if (slice_equal(decl->name, view))
            EACH (method, decl->commands)
                if (slice_equal(method->name, command))
                    return true;
    return false;
}

// A collection keeps the public package ID and has no standalone call provider.
static bool check_unbound_calls(const struct plan *plan, struct slice *error) {
    const struct slice_list standalone =
        TEXTS(BROWSER_PACKAGE_ID, CONTACTS_PACKAGE_ID, DEVICE_PACKAGE_ID, LOCAL_AUTH_PACKAGE_ID,
              LOCAL_NETWORK_PACKAGE_ID, LOCATION_PACKAGE_ID, DICTIONARY_PACKAGE_ID, PASSKEYS_PACKAGE_ID,
              SCANNER_PACKAGE_ID, TRANSLATION_PACKAGE_ID);
    EACH (call, plan->modules) {
        struct slice id = plan_str(plan, call->package), name = plan_str(plan, call->declared);
        bool media = slice_equal(id, MEDIA_PACKAGE_ID)
                     && slice_list_has(TEXTS(START_VIDEO, STOP_VIDEO, MUTE_VIDEO, PLAYBACK_LEVEL), name);
        bool clipboard = slice_equal(id, CLIPBOARD_PACKAGE_ID)
                         && (slice_equal(name, READ_TEXT) || slice_equal(name, HAS_WEB_URL));
        if (slice_list_has(standalone, id) || media || clipboard)
            return refuse(error, format("Use {} from {} in a standalone app without collections.", name, id));
    }
    return true;
}

static bool check_bindings(const struct plan *plan, struct slice id, const struct module_schema *schema,
                           struct slice *error) {
    EACH (view, plan->views) {
        if (!slice_equal(plan_str(plan, view->package), id))
            continue;
        struct slice tag = plan_str(plan, view->tag);
        bool known = false;
        EACH (decl, schema->views)
            known |= slice_equal(local_view_tag(id, decl->name), tag);
        if (!known)
            return refuse(error, format("{} has no view for {}", id, tag));
    }
    EACH (op, plan->modules) {
        if (!slice_equal(plan_str(plan, op->package), id))
            continue;
        struct slice name = plan_str(plan, op->declared);
        bool live = false;
        EACH (stream, schema->streams)
            live |= slice_equal(stream->name, name);
        if (live != op->live)
            return refuse(error, format("{}.{} has an incompatible subscription mode", id, name));
        if (live)
            continue;
        struct slice view, command;
        if (slice_split_once(name, TEXT("."), &view, &command)) {
            struct json metadata;
            if (!json_parse(plan_str(plan, op->substitute), &metadata, error))
                return refuse(error, format("{}.{}: {}", id, name, *error));
            struct json call = json_member(&metadata, TEXT("viewCommand"));
            if (!json_equal(json_member(&call, TEXT("tag")), json_text(local_view_tag(id, view)))
                || !json_equal(json_member(&call, TEXT("command")), json_text(command))
                || !view_command(schema, view, command))
                return refuse(error, format("{} does not declare view command {}", id, name));
            continue;
        }
        bool provided = false;
        EACH (operation, schema->operations)
            provided |= slice_equal(operation->name, name);
        EACH (value, schema->published_values)
            provided |= slice_equal(value->name, name);
        if (!provided)
            return refuse(error, format("{} does not provide {}", id, name));
    }
    return true;
}

static void operation(struct builder *out, struct slice id, struct slice module, struct slice name,
                      struct slice grants) {
    put_format(out,
               "  case {:?}:\n"
               "    if let provider = host.module({}Provider()) {{\n"
               "      (host.services as? ExactSDKHost)?.bind(provider.context, context, grants: [{}])\n"
               "      return try await {}Invoke(provider, {:?}, context, bytes, publish)\n"
               "    }}\n",
               format("{}.{}", id, name), module, grants, module, name);
}

static bool ios_sources(const struct module_schema *schema, bool *rust) {
    if (!schema->slices.count)
        return false;
    EACH (part, schema->slices.at[0].contributions) {
        if (part->kind != BUNDLE_CONTRIBUTION_ADAPTER_SOURCES
            || part->adapter_sources.target != MODULES_TARGET_IOS)
            continue;
        *rust = slice_list_has(part->adapter_sources.paths, RUST_ENTRY);
        return true;
    }
    return false;
}

static bool provider(const struct plan *plan, const struct module_schema *schema, struct ios_registry *r,
                     struct slice *error) {
    bool owned = slice_starts(schema->package_id, TEXT("local/"));
    struct slice id = owned ? schema->package_id : format("local/{}", schema->package_id);
    bool rust = false;
    if (owned && !ios_sources(schema, &rust))
        return refuse(error, format("{} needs Swift sources for ios", id));
    TRY(check_bindings(plan, id, schema, error));
    struct slice module = names_pascal_slug(schema->package_id);
    const struct slice *first = slice_slice_map_get(r->providers, module);
    if (first)
        return refuse(error, format("Swift target {} belongs to both {} and {}", module, *first, id));
    slice_slice_map_put(&r->providers, module, id);
    struct grant_spec_list required = {};
    EACH (slice, schema->slices)
        EXTEND(&required, slice->grants);
    struct slice_list names = apple_capabilities(required);
    struct builder access = {};
    EACH (name, names) {
        if (access.length)
            put_text(&access, ", ");
        put_text_debug(&access, *name);
    }
    struct slice grants = built(&access);
    if (!r->imports.length)
        put_text(&r->imports, "@_exported import ExactAppModules\n");
    put_format(&r->imports, "import {}\n", module);
    if (slice_list_has(names, APPLE_LAUNCH)) {
        if (rust)
            return refuse(
                error, format("{} requires {}, which needs a provider written in Swift", id, APPLE_LAUNCH));
        put_format(&r->launch, "  if let module = host.module({}Provider()) {{ {}Launch(module) }}\n", module,
                   module);
    }
    if (rust)
        return refuse(error, format("{} needs the iOS Rust module library", id));
    struct slice bindings;
    TRY(ios_module_bindings(schema, module, &bindings, error));
    if (slice_equal(id, MAPS_PROVIDER) && level_of(plan) < LEVEL_LAYERS)
        bindings = format("typealias MapSurface = MapCamera\n{}", bindings);
    slice_slice_map_put(&r->files, format("{}Bindings.swift", module), bindings);
    // A later plan can call a sibling of the linked export.
    EACH (view, schema->views) {
        struct slice tag = local_view_tag(id, view->name);
        put_format(&r->views, "  case {:?}: return ({}Provider(), {:?})\n", tag, module, view->name);
        EACH (command, view->commands) {
            struct slice key = format("{}.{}.{}", id, view->name, command->name);
            put_format(&r->commands, "  case {:?}: return ({:?}, {:?})\n", key, tag, command->name);
        }
    }
    EACH (op, schema->operations) {
        if (slice_equal(schema->package_id, NOTIFICATIONS) && slice_equal(op->name, SCHEDULE))
            put_format(&r->start, "  start({}Provider())\n", module);
        operation(&r->operations, id, module, op->name, grants);
    }
    EACH (value, schema->published_values)
        operation(&r->operations, id, module, value->name, grants);
    EACH (stream, schema->streams)
        operation(&r->operations, id, module, stream->name, grants);
    return true;
}

static void calls(struct builder *out, const struct ios_registry *r) {
    put_text(out, "\nimport Foundation\n"
                  "import struct ExactModules.CallContext\n"
                  "import enum ExactModules.ModuleCallError\n"
                  "func appModuleCommand(_ target: String) -> (String, String)? {\n"
                  "  switch target {\n");
    put(out, built(&r->commands));
    put_text(out, "\n  default: return nil\n"
                  "  }\n"
                  "}\n\n"
                  "@MainActor func startAppModules(_ start: @MainActor (ExactModule.Type) -> Void) {\n");
    put(out, built(&r->start));
    put_text(
        out,
        "}\n\n"
        "@MainActor func invokeAppModule(_ host: AppModuleHost, _ target: String, _ context: CallContext, "
        "_ bytes: Data, _ publish: @MainActor (Data) -> Bool = { _ in false }) async throws -> Data {\n"
        "  switch target {\n");
    put(out, built(&r->operations));
    put_text(out, "\n  default: break\n"
                  "  }\n"
                  "  throw ModuleCallError.declaredRefusal(reason: target)\n"
                  "}\n");
}

static struct slice registration(const struct ios_registry *r) {
    struct builder out = {};
    put(&out, built(&r->imports));
    if (r->operations.length || r->commands.length)
        calls(&out, r);
    if (r->uses || r->views.length) {
        put_text(&out, "@MainActor func exactAppModule(_ tag: String) -> (ExactModule.Type, String)? {\n"
                       "  switch tag {\n");
        put(&out, built(&r->views));
        put_text(&out, r->legacy ? "  default: return (exactModule, tag)\n" : "  default: return nil\n");
        put_text(&out, "  }\n}\n");
    }
    if (r->launch.length) {
        put_text(&out, "@MainActor func launchAppModules(_ host: AppModuleHost) {\n");
        put(&out, built(&r->launch));
        put_text(&out, "}\n");
    }
    if (r->hatches.count) {
        put_text(&out, "@MainActor func exactAppHatch(_ name: String) -> ExactModule.Type? {\n"
                       "  switch name {\n");
        EACH (name, r->hatches)
            put_format(&out, "  case {:?}: return exactModule\n", *name);
        put_text(&out, "  default: return nil\n  }\n}\n");
    }
    return built(&out);
}

static struct slice sdk_selection(const struct ios_registry *r, const struct module_schema_list schemas,
                                  struct slice sources, const struct plan *plan) {
    struct builder out = {};
    struct slice_list modules = {};
    bool capture = false, recording = false, picked = false, playback = false, auth = false, browser = false;
    put(&out, sources);
    EACH (schema, schemas) {
        struct slice id = schema->package_id;
        // App modules may select runtime services, but never supply text to make.
        if (!slice_starts(id, TEXT("local/")))
            PUSH(&modules, names_pascal_slug(id));
        if (slice_equal(id, MAPS_PACKAGE_ID)) {
            put_text(&out, "IOS_SDK_SOURCES_ExactMaps := maps/swift/MapProvider.swift");
            if (level_of(plan) >= LEVEL_LAYERS)
                put_text(&out, " maps/swift/MapLayers.swift");
            put_text(&out, "\n");
        }
        if (slice_equal(id, MEDIA_PACKAGE_ID)) {
            EACH (part, schema->slices)
                recording |= !slice_equal(part->name, PLAYBACK);
            EACH (stream, schema->streams)
                playback |= slice_equal(stream->name, PLAYBACK_LEVEL);
        }
        browser |= slice_equal(id, BROWSER_PACKAGE_ID);
        EACH (part, schema->slices) {
            EACH (grant, apple_capabilities(part->grants)) {
                picked |= slice_in(*grant, "fs.read", "fs.write");
                auth |= slice_is(*grant, "auth.redirect");
                const struct device_device *row = apple_row(*grant);
                if (row)
                    EACH (key, row->ios)
                        capture |= slice_in(*key, "NSCameraUsageDescription", "NSMicrophoneUsageDescription");
            }
        }
    }
    put_format(&out, "IOS_SDK_MODULES := {}\n", slice_join(modules, TEXT(" ")));
    put_text(&out, "IOS_SDK_RUNTIME :=");
    if (capture)
        put_text(&out, " ExactCapturePermission");
    if (recording || picked)
        put_text(&out, " ExactTemporaryFiles");
    if (picked)
        put_text(&out, " ExactPickedFiles");
    if (playback)
        put_text(&out, " ExactPlayback");
    if (auth)
        put_text(&out, " ExactAuthentication");
    put_text(&out, "\nIOS_SDK_FRAMEWORKS :=");
    if (browser)
        put_text(&out, " SafariServices");
    put_text(&out, "\nIOS_SDK_HOSTS :=");
    if (r->providers.count || r->legacy)
        put_text(&out, " NativeProviders");
    if (r->operations.length || r->commands.length)
        put_text(&out, " NativeCalls");
    if (r->launch.length)
        put_text(&out, " ModuleLaunch");
    if (r->uses || r->views.length)
        put_text(&out, " NativeMount");
    if (r->legacy)
        put_text(&out, " ExactHatchProvider");
    put_text(&out, "\n");
    return built(&out);
}

bool ios_modules(const struct plan *plan, struct slice app, struct slice dest, struct slice *error) {
    struct file_error io;
    struct slice root;
    if (!path_canonical(app, &root, &io))
        return refuse(error, format("cannot canonicalize app dir {}: {}", app, io.text));
    struct ios_registry registry = {};
    TRY(legacy_requests(plan, root, &registry, error));
    TRY(check_unbound_calls(plan, error));
    struct module_schema_list schemas;
    struct slice_option receipt = {};
    struct builder sdk_files = {};
    TRY(ios_release_record(root, plan, &receipt, &schemas, &sdk_files, error));
    EACH (schema, schemas) {
        if (slice_starts(schema->package_id, TEXT("@exact/"))) {
            TRY(ios_sdk_host(root, plan, &sdk_files, error));
            break;
        }
    }
    TRY(ios_clipboard(plan, root, &registry.files, error));
    EACH (schema, schemas)
        TRY(provider(plan, schema, &registry, error));
    if (receipt.some)
        slice_slice_map_put(&registry.files, TEXT("ExactModules.json"), receipt.value);
    if (registry.providers.count || registry.legacy)
        slice_slice_map_put(&registry.files, TEXT("AppModules.swift"), registration(&registry));
    slice_slice_map_put(&registry.files, TEXT("ExactSDK.mk"),
                        sdk_selection(&registry, schemas, built(&sdk_files), plan));
    if (!directory_make_all(dest, &io))
        return refuse(error, format("write iOS modules in {}: {}", dest, io.text));
    EACH (file, registry.files) {
        struct slice path = path_join(dest, file->key);
        if (!file_write_text(path, file->value, &io))
            return refuse(error, format("write {}: {}", path, io.text));
    }
    return true;
}
