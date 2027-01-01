// cli/src/ops/linux.rs and host/linux/api/src/format.rs: plain Linux app.exact preparation.
#include "dev-desktop-build-linux.h"
#include "dev-desktop-package.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../plan/plan.h"
#include "queries.h"
#include "assets.h"
#include "vector.h"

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
        return linux_build_error(error, TEXT("app.json app must be an object"));
    const struct json *id_value = json_get(app, TEXT("id"));
    const struct json *name_value = json_get(app, TEXT("name"));
    if (!id_value || id_value->kind != JSON_STRING)
        return linux_build_error(error, TEXT("set app.id to a unique dotted id"));
    if (name_value && name_value->kind != JSON_STRING)
        return linux_build_error(error, TEXT("app.name must be a string"));
    *id = id_value->string;
    *name = name_value ? name_value->string : TEXT("Exact");
    return true;
}

static bool linux_symbol(struct slice source, struct u8_list *out, struct slice *error) {
    struct slice name = {};
    if (!slice_strip_prefix(source, TEXT("symbol:"), &name) || !name.length)
        return linux_build_error(error, format("unsupported app symbol `{}`", source));
    struct symbol_path_option found = symbols_symbol_path_in(name, SYMBOL_SET_FLUENT);
    if (!found.some)
        return linux_build_error(error, format("no portable drawing has symbol `{}`", name));
    struct record_record record = {};
    struct slice why = {};
    if (!vector_template(found.value.view_box, found.value.d, found.value.even_odd, &record, &why))
        return linux_build_error(error, format("symbol `{}`: {}", name, why));
    if (!found.value.filled) {
        EACH (node, record.nodes) if (node->shape) {
            node->shape->fill = (struct record_paint){.kind = RECORD_PAINT_NONE};
            node->shape->stroke = (struct record_paint){.kind = RECORD_PAINT_CURRENT};
            node->shape->width = 2.0f;
            node->shape->cap = RECORD_CAP_ROUND;
            node->shape->join = RECORD_JOIN_ROUND;
        }
    }
    if (!record_try_encode_into(&record, out, &why))
        return linux_build_error(error, format("symbol `{}`: {}", name, why));
    return true;
}

static bool linux_native_symbol(struct slice source) {
    struct slice name = {};
    return slice_strip_prefix(source, TEXT("symbol:"), &name)
           && slice_in(name, "star-fill", "alert", "add", "remove", "search", "close", "back",
                       "forward", "delete", "edit", "save", "settings", "refresh", "home",
                       "sf/arrowtriangle.forward.fill", "sf/arrowtriangle.down.fill");
}

static bool linux_assets(const struct plan *plan, struct slice root,
                         struct slice_slice_map *files, struct slice *error) {
    uint64_t total = 0;
    struct slice canonical_root = {};
    struct file_error io = {};
    if (!path_canonical(root, &canonical_root, &io))
        return linux_build_error(error, format("{}: {}", root, io.text));
    EACH (node, plan->nodes) {
        EACH (index, bindings_range_iter(node->bindings)) {
            struct bindings_row binding = plan_binding(plan, *index);
            if (binding.kind != BINDING_KIND_PROP || binding.id != GENERATED_PROP_ID_IMAGE_SOURCE)
                continue;
            struct lower_value source = lower_value(plan, binding.expr);
            if (source.kind != LOWER_VALUE_STR)
                return linux_build_error(error, TEXT("Linux app.exact requires image sources to be literal strings"));
            if (!source.str.length)
                continue;
            if (slice_starts(source.str, TEXT("symbol:"))) {
                if (linux_native_symbol(source.str))
                    continue;
                if (slice_slice_map_get(*files, source.str)) continue;
                struct u8_list glyph = {};
                if (!linux_symbol(source.str, &glyph, error)) return false;
                slice_slice_map_put(files, source.str, (struct slice){(const char *)glyph.at, glyph.count});
                continue;
            }
            if (slice_starts(source.str, TEXT("https://")) || slice_starts(source.str, TEXT("http://")))
                return linux_build_error(error, TEXT("C23 Linux dev does not yet package remote image origins"));
            if (!slice_starts(source.str, TEXT("assets/")) || slice_in(source.str, "\\", "?", "#"))
                return linux_build_error(error, format("Linux app.exact cannot package image source `{}`", source.str));
            EACH (part, path_components(source.str))
                if (part->kind == PATH_PARENT || part->kind == PATH_PREFIX || part->kind == PATH_ROOT)
                    return linux_build_error(error, format("image path `{}` must stay under assets/", source.str));
            if (!slice_ends(slice_ascii_lower(source.str), TEXT(".png")))
                return linux_build_error(
                    error, format("Linux app.exact currently packages PNG images only; convert `{}` to PNG",
                                  source.str));
            if (slice_slice_map_get(*files, source.str))
                continue;
            struct slice path = path_join(canonical_root, source.str), real = {};
            if (!path_canonical(path, &real, &io) || !path_same(real, path) || !path_is_file(real))
                return linux_build_error(error, format("cannot read app image `{}` below the project", source.str));
            struct u8_list bytes = {};
            if (!file_read(real, &bytes, &io))
                return linux_build_error(error, format("{}: {}", path, io.text));
            if (bytes.count > 8u * 1024u * 1024u || total > 16u * 1024u * 1024u - bytes.count)
                return linux_build_error(error, TEXT("app images exceed the 16 MiB desktop package limit"));
            total += bytes.count;
            slice_slice_map_put(files, source.str, (struct slice){(const char *)bytes.at, bytes.count});
        }
    }
    return true;
}

MAP(desktop_vector_record, uint32_t, struct u8_list, u32_order);

static bool linux_vectors(const struct plan *plan, struct json *out, struct slice *error) {
    struct u8_list encoded = {};
    if (!selected_vectors(plan, false, &encoded, error))
        return false;
    struct bytes_reader reader = bytes_reader_new(encoded);
    struct plan_error decode = {};
    uint32_t count = 0;
    if (!bytes_reader_u32(&reader, &count, &decode))
        return linux_build_error(error, TEXT("invalid selected vector records"));
    struct slice_json_map map = {};
    struct desktop_vector_record records = {};
    for (uint32_t i = 0; i < count; i++) {
        uint32_t site = 0, length = 0, reference = 0;
        if (!bytes_reader_u32(&reader, &site, &decode)
            || !bytes_reader_u32(&reader, &length, &decode))
            return linux_build_error(error, TEXT("truncated selected vector records"));
        struct u8_list bytes = {};
        if (!length) {
            if (!bytes_reader_u32(&reader, &reference, &decode)
                || !desktop_vector_record_get(records, reference))
                return linux_build_error(error, TEXT("invalid shared vector record"));
            bytes = *desktop_vector_record_get(records, reference);
        } else if (!bytes_reader_bytes(&reader, length, &bytes, &decode)) {
            return linux_build_error(error, TEXT("truncated selected vector body"));
        }
        struct json_list values = {};
        EACH (byte, bytes) PUSH(&values, json_u64(*byte));
        PUSH(&map, ((struct slice_json_map_entry){format("{}", site), json_array(values)}));
        desktop_vector_record_put(&records, site, bytes);
    }
    if (!bytes_reader_is_empty(&reader))
        return linux_build_error(error, TEXT("trailing selected vector bytes"));
    *out = json_object_of(map.at, map.count);
    return true;
}

static bool plain_plan(const struct plan *plan, struct slice *error) {
    if (plan->fetches.count || plan->modules.count || plan->router.some || plan->routes.count
        || plan->sources.count > 1 || plan->keyframes.count || plan->sequences.count
        || plan->profiles.count || plan->icons.count || plan->hatches.count
        || plan->tools.count || queries_has_app_sources(plan) || select_context_menus(plan)
        || select_frames(plan))
        return linux_build_error(error, TEXT("C23 Linux app.exact currently supports only self-contained plain-v2 apps without app.ts, fetches, modules, routes, motion or hatches"));
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        if (!slice_equal(name, TEXT("exactViewport")))
            return linux_build_error(error, format("C23 Linux app.exact cannot package source `{}` yet", name));
    }
    EACH (binding, plan->bindings) {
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

static struct slice linux_app_header(const struct plan *plan, struct slice id, struct slice name,
                                     struct slice_slice_map files, struct json vectors) {
    struct builder protocol = {};
    put(&protocol, format("linux-x86_64/gtk4-v18/0.1.0/{:016x}/{:016x}/plain-v2",
                          DEV_LINUX_FORMAT_DIGEST, DEV_LINUX_SCHEMA_DIGEST));
    struct json app = OBJECT({TEXT("id"), json_text(id)}, {TEXT("name"), json_text(name)},
                             {TEXT("dev"), json_bool(true)}, {TEXT("binding"), json_null()});
    if (files.count)
        json_set(&app, TEXT("images"), OBJECT({TEXT("urls"), JSON_LIST()},
                                               {TEXT("origins"), JSON_LIST()}));
    if (vectors.object.count) json_set(&app, TEXT("vectors"), vectors);
    struct json_list index = {};
    EACH (file, files)
        PUSH(&index, JSON_LIST(json_text(file->key), json_u64(file->value.length)));
    struct json header = OBJECT({TEXT("schema"), json_null()},
                                {TEXT("protocol"), json_text(built(&protocol))},
                                {TEXT("app"), app});
    if (index.count) json_set(&header, TEXT("files"), json_array(index));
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
    return linux_build_error(
        error, TEXT("Linux build: Linux alpha builds require a Linux x86-64 machine with GTK 4"));
#elif !defined(__x86_64__)
    return linux_build_error(
        error, TEXT("Linux build: Linux alpha builds require a Linux x86-64 machine with GTK 4"));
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
    struct slice_slice_map files = {};
    if (!linux_assets(plan, params->cwd, &files, error))
        return false;
    struct json vectors = {};
    if (!linux_vectors(plan, &vectors, error))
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
    struct slice header = linux_app_header(plan, id, name, files, vectors);
    struct u8_list encoded = plan_encode(plan);
    struct slice_list chunks = {};
    EACH (file, files)
        PUSH(&chunks, file->value);
    PUSH(&chunks, ((struct slice){(const char *)encoded.at, encoded.count}));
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
