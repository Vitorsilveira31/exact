// cli/src/ops/module.rs and modules/schema/src/local/install.rs
#include "cli-module-actions.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "apk-modules.h"
#include "apk-implementation.h"
#include "apk-resources.h"
#include "apk-surface.h"
#include "ios-modules-release.h"
#include "plist.h"
#include <string.h>
#if defined(_WIN32)
#include "../base/windows-text.h"
#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static bool module_rewind_file(int32_t file, struct file_error *error) {
#if defined(_WIN32)
    LARGE_INTEGER start = {};
    HANDLE handle = (HANDLE)_get_osfhandle(file);
    if (SetFilePointerEx(handle, start, nullptr, FILE_BEGIN))
        return true;
    return windows_fail(GetLastError(), error);
#else
    if (lseek(file, 0, SEEK_SET) < 0) {
        *error = file_error_last();
        return false;
    }
    return true;
#endif
}

static bool module_copy_permissions(int32_t output, uint32_t mode, struct file_error *error) {
#if defined(_WIN32)
    HANDLE handle = (HANDLE)_get_osfhandle(output);
    FILE_BASIC_INFO info;
    if (!GetFileInformationByHandleEx(handle, FileBasicInfo, &info, sizeof info))
        return windows_fail(GetLastError(), error);
    if (mode & FILE_ATTRIBUTE_READONLY)
        info.FileAttributes |= FILE_ATTRIBUTE_READONLY;
    else
        info.FileAttributes &= ~FILE_ATTRIBUTE_READONLY;
    return SetFileInformationByHandle(handle, FileBasicInfo, &info, sizeof info)
           || windows_fail(GetLastError(), error);
#else
    if (fchmod(output, mode & 07777) != 0) {
        *error = file_error_last();
        return false;
    }
    return true;
#endif
}

static struct slice module_arg(const struct cli_session_params *params, const char *key) {
    struct json value = json_member(&params->args, slice_of(key));
    return value.kind == JSON_STRING ? value.string : (struct slice){};
}

static struct cli_outcome module_refuse(struct slice message) {
    struct json diagnostic =
        cli_diagnostic_new(&CLI_ARGUMENT_MALFORMED, message);
    json_set(&diagnostic, TEXT("lost"),
             json_text(TEXT("No package was added to app.json.")));
    json_set(&diagnostic, TEXT("expected"),
             json_text(TEXT("an unused lowercase slug in an app directory")));
    struct json_list findings = {};
    PUSH(&findings, diagnostic);
    return cli_outcome_refused(findings);
}

static struct cli_outcome module_inspect_refuse(struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&CLI_ARGUMENT_MALFORMED, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("No module receipt was written.")));
    json_set(&diagnostic, TEXT("expected"),
             json_text(TEXT("a checked app and one of ios, macos, android or web")));
    struct slice_list argv = TEXTS(TEXT("exact"), TEXT("help"), TEXT("module"));
    cli_diagnostic_add_fix(
        &diagnostic, cli_fix_command(TEXT("Check module arguments"), APPLICABILITY_NONE, argv));
    struct json_list findings = {};
    PUSH(&findings, diagnostic);
    return cli_outcome_refused(findings);
}

static bool module_valid_slug(struct slice name) {
    struct slice slug, error;
    return local_slug(format("local/{}", name), &slug, &error);
}

static struct slice pascal_slug(struct slice name) {
    struct builder out = {};
    bool upper = true;
    for (uint32_t i = 0; i < name.length; i++) {
        char c = name.at[i];
        if (c == '-') {
            upper = true;
            continue;
        }
        put_byte(&out, upper && c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c);
        upper = false;
    }
    return built(&out);
}

static bool write_new_file(struct slice root, struct slice relative, struct slice content,
                           struct slice *error) {
    struct slice path = path_join(root, relative);
    struct slice_option parent = path_parent(path);
    struct file_error io = {};
    if (!parent.some || !directory_make_all(parent.value, &io)) {
        *error = format("{}: {}", relative, io.text);
        return false;
    }
    int32_t file = -1;
    if (!file_open(path, (struct file_options){.write = true, .create_new = true},
                   &file, &io)) {
        *error = format("{}: {}", relative, io.text);
        return false;
    }
    bool ok = file_write_to(file, content, &io);
    file_close(file);
    if (!ok) {
        *error = format("{}: {}", relative, io.text);
        return false;
    }
    return true;
}

static struct cli_outcome module_new(const struct cli_session_params *params,
                                     struct slice name) {
    if (!module_valid_slug(name))
        return module_refuse(format("invalid local module `local/{}`, expected local/<lowercase-slug>",
                                    name));
    struct json receipt = json_member(&params->args, TEXT("receipt"));
    if (receipt.kind != JSON_NULL)
        return module_refuse(TEXT("Use module new <slug>, module install <provider> or module inspect <host>."));

    struct slice app_arg = module_arg(params, "app");
    struct slice app = path_join(params->cwd, app_arg.length ? app_arg : TEXT("."));
    struct slice manifest_path = path_join(app, TEXT("app.json"));
    struct file_information manifest_info = {};
    struct file_error io = {};
    if (!file_link_status(manifest_path, &manifest_info, &io))
        return module_refuse(format("app.json: {}", io.text));
    if (manifest_info.kind != FILE_REGULAR)
        return module_refuse(TEXT("Expected a regular app.json file."));

    int32_t manifest_file = -1;
    if (!file_open(manifest_path,
                   (struct file_options){.read = true, .write = true, .no_follow = true},
                   &manifest_file, &io))
        return module_refuse(io.text);
    if (!file_try_lock(manifest_file, &io)) {
        file_close(manifest_file);
        return module_refuse(io.text);
    }
    struct u8_list bytes = {};
    struct slice parse_error = {};
    struct json manifest = {};
    bool parsed = file_read_from(manifest_file, &bytes, &io)
                  && json_parse(text_of_bytes(bytes), &manifest, &parse_error);
    if (!parsed || manifest.kind != JSON_OBJECT) {
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(parsed ? TEXT("Expected an object in app.json.")
                                    : format("app.json: {}", parse_error.length
                                                                 ? parse_error
                                                                 : io.text));
    }

    struct slice package = format("local/{}", name);
    struct slice original = text_of_bytes(bytes);
    struct json *packages = json_get(&manifest, TEXT("packages"));
    bool add = true;
    if (!packages || packages->kind == JSON_NULL) {
        json_set(&manifest, TEXT("packages"), JSON_LIST(json_text(package)));
    } else if (packages->kind == JSON_ARRAY) {
        for (uint32_t i = 0; i < packages->array.count; i++)
            if (json_equal(packages->array.at[i], json_text(package)))
                add = false;
        if (add)
            PUSH(&packages->array, json_text(package));
    } else if (packages->kind == JSON_OBJECT) {
        if (json_get(packages, package))
            add = false;
        else
            json_set(packages, package, json_object());
    } else {
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(TEXT("app.json packages must be an array or object"));
    }
    if (!add) {
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(format("app.json already declares {}", package));
    }

    struct slice modules = path_join(app, TEXT("modules"));
    struct file_information modules_info = {};
    if (!file_link_status(modules, &modules_info, &io)) {
        if (io.kind != FILE_NOT_FOUND || !directory_make(modules, &io)
            || !file_link_status(modules, &modules_info, &io)) {
            file_unlock(manifest_file);
            file_close(manifest_file);
            return module_refuse(format("modules: {}", io.text));
        }
    }
    if (modules_info.kind != FILE_DIRECTORY) {
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(TEXT("Expected a regular modules directory inside the app."));
    }
    struct slice dir = path_join(modules, name);
    if (path_exists(dir)) {
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(format("{}: file exists", dir));
    }
    if (!directory_make(dir, &io)) {
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(format("modules/{}: {}", name, io.text));
    }

    struct slice class = pascal_slug(name);
    struct slice swift = format(
        "import ExactAppModules\nimport struct ExactModules.CallContext\n\n"
        "final class {}Module: ExactModule {{\n"
        "    func read(context: CallContext, args: Local{}_ReadArgs) async throws -> String {{\n"
        "        \"ready\"\n    }}\n}}\n", class, class);
    struct builder package_builder = {};
    for (uint32_t i = 0; i < name.length; i++)
        put_byte(&package_builder, name.at[i] == '-' ? '_' : name.at[i]);
    struct slice kotlin_ident = built(&package_builder);
    if (slice_in(kotlin_ident, "as", "break", "class", "continue", "do", "else", "false",
                 "for", "fun", "if", "in", "interface", "is", "null", "object", "package",
                 "return", "super", "this", "throw", "true", "try", "typealias", "typeof",
                 "val", "var", "when", "while"))
        kotlin_ident = format("`{}`", kotlin_ident);
    struct slice kotlin_package = format("exact.local.{}", kotlin_ident);
    struct slice kotlin = format(
        "package {}\n\nimport exact.android.ExactModule\n"
        "import exact.android.ExactModuleContext\n\n"
        "fun exactModule(context: ExactModuleContext): ExactModule = "
        "object : ExactModule(context) {{}}\n\n"
        "suspend fun read(context: ExactModuleContext): String = \"ready\"\n", kotlin_package);
    struct slice files[] = {
        TEXT("module.contract"), TEXT("web/index.mjs"),
        format("ios/{}.swift", class), format("macos/{}.swift", class),
        format("android/{}.kt", class),
    };
    struct slice contents[] = {
        TEXT("module:\n  async read() -> string\n"),
        TEXT("export async function read() { return \"ready\" }\n"),
        swift, swift, kotlin,
    };
    struct slice error = {};
    for (uint32_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        if (!write_new_file(dir, files[i], contents[i], &error)) {
            directory_remove_all(dir, nullptr);
            file_unlock(manifest_file);
            file_close(manifest_file);
            return module_refuse(error);
        }
    }

    struct slice updated = format("{}\n", json_print_pretty(manifest));
    struct slice temp = path_join(app, format(".app.json.module-new-{}.tmp", name));
    int32_t output = -1;
    bool opened = file_open(temp, (struct file_options){.write = true, .create_new = true},
                            &output, &io);
    bool created = opened;
    if (created)
        created = module_copy_permissions(output, manifest_info.mode, &io);
    bool wrote = created && file_write_to(output, updated, &io);
    if (output >= 0)
        file_close(output);
    struct file_information held_info = {}, current_info = {};
    struct u8_list current_bytes = {};
    if (wrote
        && (!file_status_of(manifest_file, &held_info, &io)
            || !file_link_status(manifest_path, &current_info, &io)
            || held_info.device != current_info.device || held_info.node != current_info.node
            || !module_rewind_file(manifest_file, &io)
            || !file_read_from(manifest_file, &current_bytes, &io)
            || !slice_equal(text_of_bytes(current_bytes), original))) {
        wrote = false;
        if (!io.text.length)
            io = file_error_other(TEXT("app.json changed during module creation"));
    }
    if (!wrote || !file_rename(temp, manifest_path, &io)) {
        if (opened)
            file_remove(temp, nullptr);
        directory_remove_all(dir, nullptr);
        file_unlock(manifest_file);
        file_close(manifest_file);
        return module_refuse(format("app.json: {}", io.text));
    }
    file_unlock(manifest_file);
    file_close(manifest_file);

    struct slice_list paths = {};
    for (uint32_t i = 0; i < sizeof files / sizeof files[0]; i++)
        PUSH(&paths, format("modules/{}/{}", name, files[i]));
    struct json result = OBJECT({TEXT("package"), json_text(package)},
                                {TEXT("files"), json_texts(paths)});
    struct builder text = {};
    put_format(&text, "Created {} in modules/{}/.\n", package, name);
    struct slice_option root = environment(TEXT("EXACT_TOOLCHAIN_ROOT"));
    if (root.some) {
        struct slice guide = path_join(root.value, TEXT("examples/modules/AUTHORING.md"));
        if (path_is_file(guide))
            put_format(&text, "Guide and examples: {}\n", guide);
    }
    return cli_outcome_new(result, built(&text));
}

static struct json module_manifest(struct slice app, struct slice *error) {
    struct manifest manifest = {};
    if (!manifest_read(app, &manifest, error))
        return json_null();
    return manifest.json;
}

// modules/schema/src/local/release.rs: inspect_selected. Local providers are
// inspected for the requested target; Android and iOS use their native recorders.
static bool module_local_release_record(struct slice app, const struct plan *plan,
                                        enum modules_target target, const struct json *manifest,
                                        struct json *release, struct slice *error) {
    struct slice_slice_map packages = apk_package_extensions(plan);
    struct slice_set locals = apk_app_modules(plan);
    struct module_schema_list schemas = {};
    struct slice_slice_map digests = {};
    struct file_error io = {};
    struct slice root;
    if (!path_canonical(app, &root, &io)) {
        *error = io.text;
        return false;
    }
    if (target == MODULES_TARGET_MACOS) {
        struct json host = json_member(manifest, TEXT("host"));
        struct json macos = json_member(&host, TEXT("macos"));
        struct json info = json_member(&macos, TEXT("infoPlist"));
        struct json entitlements = json_member(&macos, TEXT("entitlements"));
        if ((info.kind == JSON_OBJECT && info.object.count) || entitlements.kind != JSON_NULL) {
            *error = TEXT("macOS Info.plist and entitlement resolution requires the Apple inspector");
            return false;
        }
    }
    EACH (package, packages) {
        if (!slice_starts(local_provider_interface(package->value), TEXT("local/"))) {
            *error = format("{} uses a non-local provider not resolved by the C23 {} inspector",
                            package->value, modules_target_as_str(target));
            return false;
        }
    }
    EACH (package, locals) {
        struct local_interface unit;
        struct slice digest;
        bool uses_swift_sdk = false;
        if (!mobile_implementation(root, *package, plan, target, &unit, &digest,
                                   &uses_swift_sdk, error))
            return false;
        if (uses_swift_sdk) {
            *error = format("{} uses a Swift SDK not resolved by the C23 {} inspector", *package,
                            modules_target_as_str(target));
            return false;
        }
        // Apple grant approval and web publication binding have host-specific
        // resolvers. Do not manufacture a release record without those checks.
        EACH (part, unit.schema.slices)
            if (part->grants.count) {
                *error = format("{} requires host-specific grant resolution", *package);
                return false;
            }
        digest = mobile_projection(digest, &unit);
        slice_slice_map_put(&digests, *package, digest);
        PUSH(&schemas, unit.schema);
    }
    struct json identity = json_member(manifest, TEXT("app"));
    struct json id = json_member(&identity, TEXT("id"));
    if (id.kind != JSON_STRING)
        id = json_member(manifest, TEXT("id"));
    if (id.kind != JSON_STRING) {
        *error = TEXT("set app.id in app.json; a release record needs it");
        return false;
    }
    struct slice_slice_map routes = {};
    TRY(apk_protocol_routes(manifest, &routes, error));
    return mobile_record(target, id.string, manifest, schemas, locals, digests,
                         (struct slice_slice_map){}, routes, release, error);
}

static void module_capability(struct slice_set *out, struct slice target,
                              const struct json *surface, struct slice kind,
                              struct json value) {
    struct json identity = JSON_LIST(
        json_text(target), json_member(surface, TEXT("artifact_kind")),
        json_member(surface, TEXT("artifact_id")), json_text(kind), value);
    struct u8_x32 digest = sha256(json_print(identity));
    slice_set_add(out, format("exact.module.v1.{}", hex_text(digest.at, sizeof digest.at)));
}

static struct json module_capabilities(const struct json *release) {
    struct json surface = json_member(release, TEXT("surface"));
    struct slice target = json_member(release, TEXT("target")).string;
    struct slice_set capabilities = {};
    struct json entries = json_member(&surface, TEXT("entries"));
    if (entries.kind == JSON_ARRAY)
        EACH (entry, entries.array)
            module_capability(&capabilities, target, &surface, TEXT("entry"), *entry);
    const struct slice maps[] = {
        TEXT("implementations"), TEXT("protocol_routes"), TEXT("swift_pins"), TEXT("info_keys")
    };
    const struct slice kinds[] = {
        TEXT("provider"), TEXT("route"), TEXT("pin"), TEXT("Info.plist")
    };
    for (uint32_t i = 0; i < sizeof maps / sizeof maps[0]; i++) {
        struct json map = json_member(release, maps[i]);
        if (map.kind != JSON_OBJECT)
            continue;
        EACH (item, map.object)
            module_capability(&capabilities, target, &surface, kinds[i],
                              JSON_LIST(json_text(item->key), item->value));
    }
    struct json grants = json_member(release, TEXT("grants"));
    if (grants.kind == JSON_ARRAY)
        EACH (grant, grants.array)
            module_capability(&capabilities, target, &surface, TEXT("grant"), *grant);
    struct json programs = json_member(release, TEXT("programs"));
    if (programs.kind == JSON_ARRAY)
        EACH (program, programs.array)
            module_capability(&capabilities, target, &surface, TEXT("process.run"), *program);
    struct json audio = json_member(release, TEXT("background_audio"));
    if (audio.kind == JSON_BOOL && audio.boolean)
        module_capability(&capabilities, target, &surface, TEXT("UIBackgroundModes"),
                          json_text(TEXT("audio")));
    struct slice_list values = {
        .at = capabilities.at, .count = capabilities.count, .room = capabilities.room
    };
    return json_texts(values);
}

static struct json module_linked(const struct json *manifest) {
    struct json link = json_member(manifest, TEXT("link"));
    struct json_list out = {};
    if (link.kind == JSON_ARRAY)
        EACH (item, link.array)
            if (item->kind == JSON_STRING && slice_starts(item->string, TEXT("local/")))
                PUSH(&out, *item);
    return json_array(out);
}

static struct json module_entries_text(struct builder *text, const struct json *surface) {
    struct json entries = json_member(surface, TEXT("entries"));
    if (entries.kind != JSON_ARRAY || !entries.array.count) {
        put(text, TEXT("  No local packages selected.\n"));
        return entries;
    }
    EACH (entry, entries.array) {
        struct slice package = json_member(entry, TEXT("package_id")).string;
        struct slice symbol_kind = json_member(entry, TEXT("symbol_kind")).string;
        struct slice symbol_name = json_member(entry, TEXT("symbol_name")).string;
        put_format(text, "  {}  {} {}\n", package, symbol_kind, symbol_name);
        struct json commands = json_member(entry, TEXT("view_commands"));
        if (commands.kind == JSON_ARRAY)
            EACH (command, commands.array)
                if (command->kind == JSON_STRING)
                    put_format(text, "    command {}\n", command->string);
    }
    return entries;
}

static bool module_write_receipt(const struct cli_session_params *params, struct slice output,
                                 const struct json *release, struct slice *error) {
    struct slice destination = path_join(params->cwd, output);
    struct slice_option parent = path_parent(destination);
    if (!parent.some) {
        *error = TEXT("Missing receipt directory");
        return false;
    }
    struct slice temporary = path_join(
        parent.value, format(".module-receipt-{}-{}.tmp", process_id(), params->target));
    struct file_error io = {};
    int32_t file = -1;
    if (!file_open(temporary, (struct file_options){.write = true, .create_new = true},
                   &file, &io)) {
        *error = format("{}: {}", output, io.text);
        return false;
    }
    struct slice bytes = format("{}\n", json_print_pretty(*release));
    bool wrote = file_write_to(file, bytes, &io);
    file_close(file);
    if (!wrote || !file_hard_link(temporary, destination, &io)) {
        file_remove(temporary, nullptr);
        *error = format("{}: {}", output, io.text);
        return false;
    }
    file_remove(temporary, nullptr);
    return true;
}

static struct cli_outcome module_inspect(const struct cli_session_params *params,
                                         struct slice host) {
    enum modules_target target;
    if (slice_is(host, "ios"))
        target = MODULES_TARGET_IOS;
    else if (slice_is(host, "android"))
        target = MODULES_TARGET_ANDROID;
    else if (slice_is(host, "macos"))
        target = MODULES_TARGET_MACOS;
    else if (slice_is(host, "web"))
        target = MODULES_TARGET_WEB;
    else
        return module_inspect_refuse(format("No app-owned provider host for \"{}\"", host));

    struct slice app_arg = module_arg(params, "app");
    struct slice app = path_join(params->cwd, app_arg.length ? app_arg : TEXT("."));
    struct slice entry = path_join(app, TEXT("app.contract"));
    struct compile_session session = compile_session_for_target((struct slice_option){true, host});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_compile_path_ported_for_target(&session, entry, host, &compiled, &errors)) {
        struct compile_error first = errors.count ? errors.at[0] : (struct compile_error){};
        return module_inspect_refuse(first.message.length ? first.message : TEXT("the app did not compile"));
    }
    const struct plan *plan = compiled.kind == PORT_COMPILED_ORDINARY
                                  ? &compiled.ordinary.first : &compiled.collection.plan.plan;

    struct slice error = {};
    struct json manifest = module_manifest(app, &error);
    if (error.length)
        return module_inspect_refuse(error);
    struct slice_option encoded = {};
    if (target == MODULES_TARGET_IOS) {
        struct module_schema_list linked_schemas = {};
        struct builder sdk_files = {};
        if (!ios_release_record(app, plan, &encoded, &linked_schemas, &sdk_files, &error))
            return module_inspect_refuse(error);
    } else if (target == MODULES_TARGET_ANDROID) {
        if (!apk_release_record(app, plan, &encoded, &error))
            return module_inspect_refuse(error);
    } else if (target == MODULES_TARGET_MACOS || target == MODULES_TARGET_WEB) {
        struct json local_release = {};
        if (!module_local_release_record(app, plan, target, &manifest, &local_release, &error))
            return module_inspect_refuse(error);
        encoded = (struct slice_option){true, json_print_pretty(local_release)};
    } else {
        return module_inspect_refuse(error);
    }

    struct json release = {};
    if (encoded.some) {
        struct slice parse_error = {};
        if (!json_parse(encoded.value, &release, &parse_error))
            return module_inspect_refuse(format("module release record: {}", parse_error));
    } else {
        struct json identity = json_member(&manifest, TEXT("app"));
        struct json id = json_member(&identity, TEXT("id"));
        if (id.kind != JSON_STRING)
            id = json_member(&manifest, TEXT("id"));
        if (id.kind != JSON_STRING)
            return module_inspect_refuse(TEXT("set app.id in app.json; a release record needs it"));
        struct slice_slice_map routes = {};
        if (!apk_protocol_routes(&manifest, &routes, &error))
            return module_inspect_refuse(error);
        if (!mobile_record(target, id.string, &manifest, (struct module_schema_list){},
                           (struct slice_set){}, (struct slice_slice_map){},
                           (struct slice_slice_map){}, routes, &release, &error))
            return module_inspect_refuse(error);
        struct slice serialized = json_print(release);
        struct slice parse_error = {};
        if (!json_parse(serialized, &release, &parse_error))
            return module_inspect_refuse(format("module release record: {}", parse_error));
    }

    struct json linked = module_linked(&manifest);
    struct json surface = json_member(&release, TEXT("surface"));
    struct builder text = {};
    struct slice artifact_id = json_member(&surface, TEXT("artifact_id")).string;
    put_format(&text, "App modules for {} on {}\n", artifact_id, host);
    if (linked.kind == JSON_ARRAY)
        EACH (package, linked.array)
            put_format(&text, "  {} selected by app.json link\n", package->string);
    (void)module_entries_text(&text, &surface);
    struct json routes = json_member(&release, TEXT("protocol_routes"));
    if (routes.kind == JSON_OBJECT)
        EACH (route, routes.object)
            put_format(&text, "  {} opens {}\n", route->key, route->value.string);
    struct json audio = json_member(&release, TEXT("background_audio"));
    if (audio.kind == JSON_BOOL && audio.boolean)
        put(&text, TEXT("  UIBackgroundModes includes audio\n"));
    struct json info = json_member(&release, TEXT("info_keys"));
    if (info.kind == JSON_OBJECT)
        EACH (key, info.object)
            put_format(&text, "  Info.plist sets {} to {}\n", key->key,
                       json_print(key->value));
    struct json grants = json_member(&release, TEXT("grants"));
    if (grants.kind == JSON_ARRAY)
        EACH (grant, grants.array)
            put_format(&text, "  requires {}\n", json_print(*grant));

    struct slice_list files = {};
    struct slice receipt = module_arg(params, "receipt");
    if (receipt.length) {
        if (target == MODULES_TARGET_WEB)
            return module_inspect_refuse(TEXT("web providers are pinned in the publication"));
        if (!module_write_receipt(params, receipt, &release, &error))
            return module_inspect_refuse(error);
        PUSH(&files, receipt);
        put_format(&text, "Wrote {}\n", receipt);
    }
    struct json result = OBJECT(
        {TEXT("target"), json_text(host)},
        {TEXT("link"), linked},
        {TEXT("linked_capabilities"), module_capabilities(&release)},
        {TEXT("surface"), release},
        {TEXT("files"), json_texts(files)});
    return cli_outcome_new(result, built(&text));
}

struct cli_outcome cli_module_actions(const struct cli_session_params *params) {
    struct slice name = module_arg(params, "name");
    if (!params->has_target)
        return module_refuse(TEXT("Use module new <slug>, module install <provider> or module inspect <host>."));
    if (slice_is(params->target, "new"))
        return module_new(params, name);
    if (slice_is(params->target, "inspect"))
        return module_inspect(params, name);
    return module_refuse(TEXT("Use module new <slug>, module install <provider> or module inspect <host>."));
}
