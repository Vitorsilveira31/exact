// cli/src/ops/linux.rs and host/linux/api/src/format.rs: plain Linux app.exact preparation.
#include "dev-desktop-build-linux.h"
#include "dev-desktop-package.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../plan/plan.h"
#include "queries.h"

enum : uint64_t {
    DEV_LINUX_FORMAT_DIGEST = 22033026387234131ull,
    DEV_LINUX_SCHEMA_DIGEST = 4698320947659090349ull,
};

static bool linux_build_error(struct slice *error, struct slice message) {
    if (error)
        *error = message;
    return false;
}

#ifdef __linux__
static struct slice linux_runner_path(struct slice *error) {
    struct slice executable = {};
    struct file_error io = {};
    if (!program_path(&executable, &io)) {
        if (error)
            *error = format("cannot locate exact: {}", io.text);
        return (struct slice){};
    }
    struct slice_option parent = path_parent(executable);
    if (!parent.some) {
        if (error)
            *error = TEXT("cannot locate the directory beside exact");
        return (struct slice){};
    }
    return path_join(parent.value, TEXT("exact-linux-desktop"));
}

static bool linux_runner_protocol(struct slice runner, struct slice *error) {
    struct process command = {
        .words = {.at = (struct slice[]){runner, TEXT("--protocol")}, .count = 2, .room = 2},
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result = {};
    struct file_error io = {};
    if (!process_run(&command, &result, &io) || result.code != 0) {
        struct slice parent = path_parent(runner).value;
        if (error)
            *error = format("install the matching Linux toolchain and GTK 4 for {}",
                            path_join(parent, TEXT("exact-linux-desktop")));
        return false;
    }
    struct slice expected = format("linux-x86_64/gtk4-v18/0.1.0/{:016x}/{:016x}/plain-v2",
                                   DEV_LINUX_FORMAT_DIGEST, DEV_LINUX_SCHEMA_DIGEST);
    struct slice answer = slice_trim(result.output);
    if (!slice_equal(answer, expected)) {
        if (error)
            *error = format("install the matching Linux toolchain and GTK 4 for {}", runner);
        return false;
    }
    return true;
}

static bool simple_manifest(struct slice root, struct slice *id, struct slice *name,
                            struct slice *error) {
    struct slice path = path_join(root, TEXT("app.json"));
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(path, &text, &io)) {
        if (io.kind == FILE_NOT_FOUND) {
            *id = TEXT("local.exact.app");
            *name = TEXT("Exact");
            return true;
        }
        return linux_build_error(error, format("app.json: {}", io.text));
    }
    struct json manifest = {};
    struct slice parse_error = {};
    if (!json_parse(text, &manifest, &parse_error) || manifest.kind != JSON_OBJECT)
        return linux_build_error(error, format("app.json: {}", parse_error));
    const struct json *nested = json_get(&manifest, TEXT("app"));
    const struct json *app = nested ? nested : &manifest;
    if (app->kind != JSON_OBJECT)
        return linux_build_error(error, TEXT("the C23 Linux packager currently accepts only app.id and app.name in app.json"));
    if (nested) {
        if (manifest.object.count != 1 || !slice_equal(manifest.object.at[0].key, TEXT("app")))
            return linux_build_error(error, TEXT("the C23 Linux packager currently accepts only an `app` object in app.json"));
    }
    EACH (field, app->object)
        if (!slice_in(field->key, "id", "name"))
            return linux_build_error(error, TEXT("the C23 Linux packager currently accepts only app.id and app.name in app.json"));
    const struct json *id_value = json_get(app, TEXT("id"));
    const struct json *name_value = json_get(app, TEXT("name"));
    if (!id_value || id_value->kind != JSON_STRING)
        return linux_build_error(error, TEXT("set app.id to a unique dotted id"));
    if (name_value && name_value->kind != JSON_STRING)
        return linux_build_error(error, TEXT("app.name must be a string"));
    *id = id_value ? id_value->string : TEXT("local.exact.app");
    *name = name_value ? name_value->string : TEXT("Exact");
    return true;
}

static bool plain_plan(const struct plan *plan, struct slice *error) {
    if (plan->fetches.count || plan->modules.count || plan->router.some || plan->routes.count
        || plan->sources.count > 1 || plan->keyframes.count || plan->sequences.count
        || plan->profiles.count || plan->icons.count || plan->hatches.count
        || plan->tools.count || queries_has_app_sources(plan) || select_context_menus(plan)
        || select_frames(plan) || select_vectors(plan))
        return linux_build_error(error, TEXT("C23 Linux app.exact currently supports only self-contained plain-v2 apps without app.ts, fetches, modules, routes, motion, vectors or hatches"));
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        if (!slice_equal(name, TEXT("exactViewport")))
            return linux_build_error(error, format("C23 Linux app.exact cannot package source `{}` yet", name));
    }
    EACH (binding, plan->bindings) {
        if (binding->kind == BINDING_KIND_PROP && binding->id == GENERATED_PROP_ID_IMAGE_SOURCE)
            return linux_build_error(error, TEXT("C23 Linux app.exact does not yet embed app images"));
        if (binding->kind == BINDING_KIND_PROP
            && binding->id >= GENERATED_PROP_ID_TRANSFER_TEXT
            && binding->id <= GENERATED_PROP_ID_TRANSFER_NAMES)
            return linux_build_error(error, TEXT("C23 Linux app.exact does not yet package transfer capabilities"));
        if (binding->kind == BINDING_KIND_PROP && binding->id == GENERATED_PROP_ID_DATASET)
            return linux_build_error(error, TEXT("C23 Linux app.exact does not yet classify gesture providers"));
        if (binding->kind == BINDING_KIND_STYLE
            && (binding->id == GENERATED_STYLE_ID_SCALE
                || binding->id == GENERATED_STYLE_ID_TRANSLATE
                || binding->id == GENERATED_STYLE_ID_ROTATE
                || binding->id == GENERATED_STYLE_ID_TRANSITION
                || binding->id == GENERATED_STYLE_ID_ANIMATION
                || binding->id == GENERATED_STYLE_ID_EXIT_ANIMATION
                || binding->id == GENERATED_STYLE_ID_TRANSLATE_Z
                || binding->id == GENERATED_STYLE_ID_TRANSLATE_PERCENT
                || binding->id == GENERATED_STYLE_ID_ROTATE_AXIS))
            return linux_build_error(error, TEXT("C23 Linux app.exact currently admits no motion styles"));
    }
    return true;
}

extern bool select_focus_pairs(const struct plan *plan);

static struct slice linux_app_header(const struct plan *plan, struct slice id, struct slice name) {
    struct builder protocol = {};
    put(&protocol,
        format("linux-x86_64/gtk4-v18/0.1.0/{:016x}/{:016x}/plain-v2",
               DEV_LINUX_FORMAT_DIGEST, DEV_LINUX_SCHEMA_DIGEST));
    struct json app = OBJECT({TEXT("id"), json_text(id)}, {TEXT("name"), json_text(name)},
                             {TEXT("dev"), json_bool(true)}, {TEXT("binding"), json_null()});
    struct json header = OBJECT({TEXT("schema"), json_null()},
                                {TEXT("protocol"), json_text(built(&protocol))},
                                {TEXT("app"), app});
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_FOCUSIN || handler->event == EVENT_KIND_FOCUSOUT) {
            json_set(&header, TEXT("field_groups"), json_bool(true));
            break;
        }
    if (select_focus_pairs(plan))
        json_set(&header, TEXT("focus_pairs"), json_bool(true));
    if (plan_root_settings_required(plan))
        json_set(&header, TEXT("settings"), json_bool(true));
    return json_print(header);
}

#endif

bool dev_desktop_linux_build(const struct cli_session_params *params,
                             struct dev_desktop_linux_product *out, struct slice *error) {
    if (out)
        *out = (struct dev_desktop_linux_product){};
    if (!params || !out)
        return linux_build_error(error, TEXT("invalid Linux desktop build request"));
    if (error)
        *error = (struct slice){};
#ifndef __linux__
    return linux_build_error(error, TEXT("Linux dev requires a Linux host"));
#elif !defined(__x86_64__)
    return linux_build_error(error, TEXT("Linux dev currently requires an x86-64 host"));
#else
    struct slice id = {}, name = {};
    if (!simple_manifest(params->cwd, &id, &name, error))
        return false;
    struct compile_session session = compile_session_for_target((struct slice_option){true, TEXT("linux")});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    struct slice entry = path_join(params->cwd, TEXT("app.contract"));
    if (!compile_session_compile_path_ported_for_target(&session, entry, TEXT("linux"), &compiled,
                                                        &errors)) {
        struct builder diagnostic = {};
        EACH (item, errors)
            put(&diagnostic, format("{}{}\n", item->id.length ? format("{}: ", item->id) : (struct slice){},
                                    item->message));
        return linux_build_error(error, built(&diagnostic));
    }
    if (compiled.kind != PORT_COMPILED_ORDINARY)
        return linux_build_error(error, TEXT("Linux cannot open an app with a data collection yet."));
    struct plan *plan = &compiled.ordinary.first;
    if (!plain_plan(plan, error))
        return false;
    struct slice runner = linux_runner_path(error);
    if (!runner.length || !linux_runner_protocol(runner, error))
        return false;

    struct slice run_id = format("run-{}-{}", (uint64_t)process_id(), (uint64_t)clock_now());
    struct slice directory = path_join(path_join(params->cwd, TEXT("target/exact-linux/dev")), run_id);
    struct file_error io = {};
    if (!directory_make_all(directory, &io))
        return linux_build_error(error, format("{}: {}", directory, io.text));
    struct slice executable = path_join(directory, TEXT("exact-linux-desktop"));
    if (!file_copy(runner, executable, &io))
        return linux_build_error(error, format("{}: {}", executable, io.text));
    struct slice package = path_join(directory, TEXT("app.exact"));
    struct slice header = linux_app_header(plan, id, name);
    struct u8_list encoded = plan_encode(plan);
    struct slice_list chunks = {.at = (struct slice[]){{(const char *)encoded.at, encoded.count}},
                                .count = 1,
                                .room = 1};
    struct u8_list bytes = {};
    struct slice package_error = {};
    if (!dev_desktop_package_encode(header, chunks, &bytes, &package_error))
        return linux_build_error(error, package_error);
    if (!file_write(package, bytes, &io))
        return linux_build_error(error, format("{}: {}", package, io.text));

    struct process verify = {
        .words = {.at = (struct slice[]){executable, TEXT("--verify")}, .count = 2, .room = 2},
        .directory = directory,
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result checked = {};
    if (!process_run(&verify, &checked, &io) || checked.code != 0)
        return linux_build_error(
            error, format("the program refused this app. {}",
                          slice_trim(checked.errors.length ? checked.errors : checked.output)));
    *out = (struct dev_desktop_linux_product){
        .directory = directory,
        .executable = executable,
        .package = package,
    };
    return true;
#endif
}
