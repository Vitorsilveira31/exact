// host/windows/api/src/{admit,package}.rs and cli/src/ops/windows.rs.
#include "dev-desktop-build-windows.h"
#include "dev-desktop-package.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../plan/plan.h"
#include "queries.h"

#ifdef _WIN32
static const struct slice windows_runners[] = {
    TEXT("exact-windows-plain.exe"),
    TEXT("exact-windows-standard.exe"),
    TEXT("exact-windows-script.exe"),
    TEXT("exact-windows-web.exe"),
    TEXT("exact-windows-streams.exe"),
};
#endif

static bool windows_build_error(struct slice *error, struct slice message) {
    if (error)
        *error = message;
    return false;
}

#ifdef _WIN32
static struct slice windows_runner_protocol(struct slice executable, struct slice *error) {
    struct process command = {
        .words = {.at = (struct slice[]){executable, TEXT("--protocol")}, .count = 2, .room = 2},
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result = {};
    struct file_error io = {};
    if (!process_run(&command, &result, &io) || result.code != 0) {
        if (error)
            *error = format("{}: installed Windows runner could not report its protocol",
                            executable);
        return (struct slice){};
    }
    struct slice answer = slice_trim(result.output);
    struct slice protocol = {};
    if (slice_strip_suffix(answer, TEXT(" debug"), &protocol))
        answer = protocol;
    if (!answer.length || slice_in(answer, "\n", "\r")) {
        if (error)
            *error = format("{}: invalid Windows runner protocol", executable);
        return (struct slice){};
    }
    return answer;
}

static bool windows_device_id(struct slice first) {
    struct slice lower = slice_ascii_lower(first);
    if (slice_in(lower, "con", "prn", "aux", "nul"))
        return true;
    struct slice digits = {};
    if (!slice_strip_prefix(lower, TEXT("com"), &digits)
        && !slice_strip_prefix(lower, TEXT("lpt"), &digits))
        return false;
    return digits.length == 1 && digits.at[0] >= '0' && digits.at[0] <= '9';
}

static bool windows_valid_id(struct slice id) {
    if (id.length > 128)
        return false;
    struct slice_list parts = slice_split(id, TEXT("."));
    if (parts.count < 2 || windows_device_id(parts.at[0]))
        return false;
    EACH (part, parts) {
        if (!part->length)
            return false;
        for (uint32_t i = 0; i < part->length; i++) {
            char c = part->at[i];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                  || (c >= '0' && c <= '9') || c == '-' || c == '_'))
                return false;
        }
    }
    return true;
}

static bool windows_manifest(struct slice root, struct slice *id, struct slice *name,
                             struct slice *version, struct slice *start, struct slice *error) {
    struct slice path = path_join(root, TEXT("app.json"));
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(path, &text, &io)) {
        if (io.kind == FILE_NOT_FOUND) {
            *id = TEXT("local.exact.app");
            *name = TEXT("Exact");
            *version = TEXT("0.0.0");
            *start = TEXT("/");
            return true;
        }
        return windows_build_error(error, format("app.json: {}", io.text));
    }
    struct json manifest = {};
    struct slice parse_error = {};
    if (!json_parse(text, &manifest, &parse_error) || manifest.kind != JSON_OBJECT)
        return windows_build_error(error, format("app.json: {}", parse_error));
    EACH (field, manifest.object)
        if (!slice_equal(field->key, TEXT("app")) && !slice_equal(field->key, TEXT("start_url")))
            return windows_build_error(error, TEXT("C23 Windows dev currently supports app.id, app.name, app.version and start_url in app.json"));
    const struct json *app = json_get(&manifest, TEXT("app"));
    if (!app || app->kind != JSON_OBJECT)
        return windows_build_error(error, TEXT("app.json must contain an `app` object"));
    EACH (field, app->object)
        if (!slice_in(field->key, "id", "name", "version"))
            return windows_build_error(error, TEXT("C23 Windows dev currently supports app.id, app.name and app.version in app.json"));
    const struct json *id_value = json_get(app, TEXT("id"));
    const struct json *name_value = json_get(app, TEXT("name"));
    const struct json *version_value = json_get(app, TEXT("version"));
    const struct json *start_value = json_get(&manifest, TEXT("start_url"));
    if (!id_value || id_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("set app.id in app.json to a unique dotted id"));
    if (name_value && name_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("app.name must be a string"));
    if (version_value && version_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("app.version must be a string"));
    if (start_value && start_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("start_url must be a string"));
    *id = id_value->string;
    *name = name_value ? slice_trim(name_value->string) : TEXT("Exact");
    *version = version_value ? version_value->string : TEXT("0.0.0");
    *start = start_value ? start_value->string : TEXT("/");
    if (!windows_valid_id(*id))
        return windows_build_error(error, TEXT("app.id needs letters, digits, dots, hyphens or underscores"));
    if (!name->length || name->length > 100)
        return windows_build_error(error, TEXT("app.name needs 1 to 100 printable characters"));
    for (uint32_t i = 0; i < name->length; i++)
        if ((uint8_t)name->at[i] < 0x20 || (uint8_t)name->at[i] == 0x7f)
            return windows_build_error(error, TEXT("app.name needs 1 to 100 printable characters"));
    return true;
}

static struct json windows_app(struct slice id, struct slice name, struct slice version,
                               struct slice start) {
    struct json window = OBJECT({TEXT("width"), json_f64(960)},
                                {TEXT("height"), json_f64(720)},
                                {TEXT("minWidth"), json_f64(320)},
                                {TEXT("minHeight"), json_f64(240)},
                                {TEXT("keepRunning"), json_bool(false)});
    return OBJECT({TEXT("id"), json_text(id)}, {TEXT("name"), json_text(name)},
                  {TEXT("version"), json_text(version)}, {TEXT("start"), json_text(start)},
                  {TEXT("window"), window}, {TEXT("dev"), json_bool(true)},
                  {TEXT("grants"), JSON_LIST()}, {TEXT("script"), json_bool(false)});
}

static struct slice windows_header(struct slice protocol, struct json app, uint32_t plan_length) {
    struct json art = OBJECT({TEXT("pictures"), JSON_LIST()}, {TEXT("symbols"), JSON_LIST()},
                             {TEXT("vectors"), JSON_LIST()});
    struct json header = OBJECT({TEXT("protocol"), json_text(protocol)}, {TEXT("app"), app},
                                {TEXT("plan"), json_u64(plan_length)},
                                {TEXT("module"), json_u64(0)}, {TEXT("art"), art});
    return json_print(header);
}

static bool windows_has_sources(const struct plan *plan) {
    return queries_has_app_sources(plan);
}

static bool windows_verify(struct slice executable, struct slice package, struct slice *detail) {
    struct process check = {
        .words = {.at = (struct slice[]){executable, TEXT("--verify"), package},
                  .count = 3,
                  .room = 3},
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result = {};
    struct file_error io = {};
    if (process_run(&check, &result, &io) && result.code == 0)
        return true;
    if (detail)
        *detail = slice_trim(result.errors.length ? result.errors : result.output);
    return false;
}
#endif

bool dev_desktop_windows_build(const struct cli_session_params *params,
                               struct dev_desktop_windows_product *out, struct slice *error) {
    if (out)
        *out = (struct dev_desktop_windows_product){};
    if (error)
        *error = (struct slice){};
    if (!params || !out)
        return windows_build_error(error, TEXT("invalid Windows desktop build request"));
#ifndef _WIN32
    return windows_build_error(error, TEXT("Windows dev requires a Windows host"));
#else
    struct slice id = {}, name = {}, version = {}, start = {};
    if (!windows_manifest(params->cwd, &id, &name, &version, &start, error))
        return false;
    struct slice entry = path_join(params->cwd, TEXT("app.contract"));
    struct compile_session session =
        compile_session_for_target((struct slice_option){true, TEXT("windows")});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_compile_path_ported_for_target(&session, entry, TEXT("windows"),
                                                        &compiled, &errors)) {
        struct builder diagnostic = {};
        EACH (item, errors)
            put(&diagnostic, format("{}{}\n", item->id.length ? format("{}: ", item->id)
                                                               : (struct slice){},
                                    item->message));
        return windows_build_error(error, built(&diagnostic));
    }
    if (compiled.kind != PORT_COMPILED_ORDINARY)
        return windows_build_error(error, TEXT("Windows cannot open an app with a data collection yet."));
    struct plan *plan = &compiled.ordinary.first;
    if (windows_has_sources(plan))
        return windows_build_error(error, TEXT("C23 Windows dev does not yet compile app.ts or package app files."));
    EACH (node, plan->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_SVG)
            return windows_build_error(error, TEXT("C23 Windows dev does not yet package vector art."));
        for (uint32_t i = 0; i < node->bindings.len; i++) {
            struct bindings_row binding = plan_binding(plan, node->bindings.start + i);
            if (binding.kind == BINDING_KIND_PROP
                && binding.id == GENERATED_PROP_ID_IMAGE_SOURCE)
                return windows_build_error(error, TEXT("C23 Windows dev does not yet package app images."));
        }
    }

    struct slice run_id = format("run-{}-{}", (uint64_t)process_id(), (uint64_t)clock_now());
    struct slice directory = path_join(path_join(params->cwd, TEXT("target/exact-windows/dev")),
                                       run_id);
    struct file_error io = {};
    if (!directory_make_all(directory, &io))
        return windows_build_error(error, format("{}: {}", directory, io.text));
    struct slice package = path_join(directory, TEXT("app.exact"));
    struct u8_list encoded = plan_encode(plan);
    struct slice chunk = {(const char *)encoded.at, encoded.count};
    struct slice_list chunks = {.at = &chunk, .count = 1, .room = 1};
    struct slice last_refusal = TEXT("no installed Windows runner accepted the package");
    struct slice selected = {};
    struct slice exact = {};
    if (!program_path(&exact, &io))
        return windows_build_error(error, format("cannot locate exact: {}", io.text));
    struct slice_option bin = path_parent(exact);
    if (!bin.some)
        return windows_build_error(error, TEXT("cannot locate the directory beside exact"));
    for (size_t i = 0; i < sizeof windows_runners / sizeof windows_runners[0]; i++) {
        struct slice executable = path_join(bin.value, windows_runners[i]);
        struct slice protocol_error = {};
        struct slice protocol = windows_runner_protocol(executable, &protocol_error);
        if (!protocol.length) {
            last_refusal = protocol_error;
            continue;
        }
        struct slice header = windows_header(protocol, windows_app(id, name, version, start),
                                             encoded.count);
        struct u8_list bytes = {};
        struct slice frame_error = {};
        if (!dev_desktop_package_encode(header, chunks, &bytes, &frame_error))
            return windows_build_error(error, frame_error);
        if (!file_write(package, bytes, &io))
            return windows_build_error(error, format("{}: {}", package, io.text));
        struct slice refused = {};
        if (windows_verify(executable, package, &refused)) {
            selected = executable;
            break;
        }
        if (refused.length)
            last_refusal = refused;
    }
    if (!selected.length)
        return windows_build_error(
            error, format("no installed Windows runner accepted this app: {}", last_refusal));
    *out = (struct dev_desktop_windows_product){
        .directory = directory,
        .executable = selected,
        .package = package,
    };
    return true;
#endif
}
