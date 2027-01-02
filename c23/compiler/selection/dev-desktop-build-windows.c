// host/windows/api/src/{admit,package}.rs and cli/src/ops/windows.rs.
#include "dev-desktop-build-windows.h"
#include "dev-desktop-package.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../plan/plan.h"
#include "queries.h"
#include "assets.h"
#include "vector.h"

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

MAP(desktop_vector_record, uint32_t, struct u8_list, u32_order);

static bool windows_png_has_animation_chunks(struct slice bytes) {
    size_t at = 8;
    while (at <= bytes.length && bytes.length - at >= 12) {
        const uint8_t *chunk = (const uint8_t *)bytes.at + at;
        uint32_t length = (uint32_t)chunk[0] << 24 | (uint32_t)chunk[1] << 16
                          | (uint32_t)chunk[2] << 8 | chunk[3];
        if ((size_t)length > bytes.length - at - 12)
            return false;
        const uint8_t *type = chunk + 4;
        if (memcmp(type, "acTL", 4) == 0 || memcmp(type, "fcTL", 4) == 0
            || memcmp(type, "fdAT", 4) == 0)
            return true;
        at += (size_t)length + 12;
        if (memcmp(type, "IEND", 4) == 0)
            return false;
    }
    return false;
}

static bool windows_manifest(struct slice root, struct slice *id, struct slice *name,
                             struct slice *version, struct slice *start,
                             struct json *grants, struct json *window, struct slice *error) {
    struct slice path = path_join(root, TEXT("app.json"));
    struct slice text = {};
    struct file_error io = {};
    struct json manifest = {};
    bool missing = false;
    if (!file_read_text(path, &text, &io)) {
        if (io.kind != FILE_NOT_FOUND)
            return windows_build_error(error, format("app.json: {}", io.text));
        missing = true;
        manifest = json_object();
    } else {
        struct slice parse_error = {};
        if (!json_parse(text, &manifest, &parse_error) || manifest.kind != JSON_OBJECT)
            return windows_build_error(error, format("app.json: {}", parse_error));
    }
    const struct json *app = json_get(&manifest, TEXT("app"));
    if ((!app || app->kind != JSON_OBJECT) && !missing)
        return windows_build_error(error, TEXT("app.json must contain an `app` object"));
    const struct json *id_value = app ? json_get(app, TEXT("id")) : nullptr;
    const struct json *name_value = app ? json_get(app, TEXT("name")) : nullptr;
    const struct json *version_value = app ? json_get(app, TEXT("version")) : nullptr;
    const struct json *start_value = json_get(&manifest, TEXT("start_url"));
    if (id_value && id_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("set app.id in app.json to a unique dotted id"));
    if (!id_value && !missing)
        return windows_build_error(error, TEXT("set app.id in app.json to a unique dotted id"));
    if (name_value && name_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("app.name must be a string"));
    if (version_value && version_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("app.version must be a string"));
    if (start_value && start_value->kind != JSON_STRING)
        return windows_build_error(error, TEXT("start_url must be a string"));
    *id = id_value ? id_value->string : TEXT("local.exact.app");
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

    struct json_list allowed = {};
    const struct json *declared_grants = json_get(&manifest, TEXT("grants"));
    if (declared_grants && declared_grants->kind == JSON_ARRAY)
        EACH (grant, declared_grants->array)
            if (grant->kind == JSON_STRING) PUSH(&allowed, *grant);
    *grants = json_array(allowed);

    *window = OBJECT({TEXT("width"), json_f64(960)}, {TEXT("height"), json_f64(720)},
                     {TEXT("minWidth"), json_f64(320)}, {TEXT("minHeight"), json_f64(240)},
                     {TEXT("keepRunning"), json_bool(false)});
    const struct json *host = json_get(&manifest, TEXT("host"));
    const struct json *windows = host && host->kind == JSON_OBJECT
                                     ? json_get(host, TEXT("windows")) : nullptr;
    const struct json *declared_window = windows && windows->kind == JSON_OBJECT
                                             ? json_get(windows, TEXT("window")) : nullptr;
    if (declared_window) {
        if (declared_window->kind != JSON_OBJECT)
            return windows_build_error(error, TEXT("host.windows.window must be an object"));
        EACH (field, declared_window->object)
            if (!slice_in(field->key, "kind", "width", "height", "minWidth", "minHeight", "keepRunning"))
                return windows_build_error(error, format("unknown host.windows.window field `{}`", field->key));
        struct slice kind = TEXT("framed");
        const struct json *kind_value = json_get(declared_window, TEXT("kind"));
        if (kind_value && !json_is_text(kind_value, &kind))
            return windows_build_error(error, TEXT("host.windows.window.kind must be `framed` or `overlay`"));
        if (!slice_in(kind, "framed", "overlay"))
            return windows_build_error(error, TEXT("host.windows.window.kind must be `framed` or `overlay`"));
        if (slice_equal(kind, TEXT("overlay"))) {
            EACH (key, LIST_OF(struct slice_list, TEXT("width"), TEXT("height"), TEXT("minWidth"), TEXT("minHeight")))
                if (json_get(declared_window, *key))
                    return windows_build_error(error, format("Remove host.windows.window.{}. A window of kind `overlay` covers all displays.", *key));
            *window = OBJECT({TEXT("kind"), json_text(kind)},
                             {TEXT("keepRunning"), json_bool(false)});
        } else {
            struct slice_list names = LIST_OF(struct slice_list, TEXT("width"), TEXT("height"), TEXT("minWidth"), TEXT("minHeight"));
            EACH (key, names) {
                const struct json *value = json_get(declared_window, *key);
                if (!value) continue;
                double n = 0;
                if (!json_is_f64(value, &n) || n < 1 || n > 16384)
                    return windows_build_error(error, format("host.windows.window.{} is a number from 1 to 16384", *key));
                json_set(window, *key, json_f64(n));
            }
        }
        double width = 960, height = 720, min_width = 320, min_height = 240;
        const struct slice size_names[] = {TEXT("width"), TEXT("height"), TEXT("minWidth"), TEXT("minHeight")};
        double *sizes[] = {&width, &height, &min_width, &min_height};
        for (size_t i = 0; i < 4; i++) {
            const struct json *value = json_get(window, size_names[i]);
            if (value) json_is_f64(value, sizes[i]);
        }
        json_set(window, TEXT("width"), json_f64(width < min_width ? min_width : width));
        json_set(window, TEXT("height"), json_f64(height < min_height ? min_height : height));
        const struct json *keep = json_get(declared_window, TEXT("keepRunning"));
        bool keep_running = false;
        if (keep && !json_is_bool(keep, &keep_running))
            return windows_build_error(error, TEXT("host.windows.window.keepRunning must be a boolean"));
        json_set(window, TEXT("keepRunning"), json_bool(keep_running));
    }
    return true;
}

static struct json windows_app(struct slice id, struct slice name, struct slice version,
                               struct slice start, struct json grants, struct json window) {
    return OBJECT({TEXT("id"), json_text(id)}, {TEXT("name"), json_text(name)},
                  {TEXT("version"), json_text(version)}, {TEXT("start"), json_text(start)},
                  {TEXT("window"), window}, {TEXT("dev"), json_bool(true)},
                  {TEXT("grants"), grants}, {TEXT("script"), json_bool(false)});
}

static bool windows_symbol(struct slice source, struct u8_list *out, struct slice *error) {
    struct slice name = {};
    if (!slice_strip_prefix(source, TEXT("symbol:"), &name) || !name.length)
        return windows_build_error(error, format("unsupported app symbol `{}`", source));
    struct symbol_path_option found = symbols_symbol_path_in(name, SYMBOL_SET_FLUENT);
    if (!found.some)
        return windows_build_error(error, format("no portable drawing has symbol `{}`", name));
    struct record_record record = {};
    struct slice why = {};
    if (!vector_template(found.value.view_box, found.value.d, found.value.even_odd, &record, &why))
        return windows_build_error(error, format("symbol `{}`: {}", name, why));
    if (!found.value.filled) {
        EACH (node, record.nodes) {
            if (!node->shape) continue;
            node->shape->fill = (struct record_paint){.kind = RECORD_PAINT_NONE};
            node->shape->stroke = (struct record_paint){.kind = RECORD_PAINT_CURRENT};
            node->shape->width = 2.0f;
            node->shape->cap = RECORD_CAP_ROUND;
            node->shape->join = RECORD_JOIN_ROUND;
        }
    }
    if (!record_try_encode_into(&record, out, &why))
        return windows_build_error(error, format("symbol `{}`: {}", name, why));
    return true;
}

static bool windows_assets(const struct plan *plan, struct slice root,
                           struct slice_slice_map *pictures, struct slice *error) {
    uint64_t total = 0;
    struct slice canonical_root = {};
    struct file_error io = {};
    if (!path_canonical(root, &canonical_root, &io))
        return windows_build_error(error, format("{}: {}", root, io.text));
    EACH (node, plan->nodes) EACH (index, bindings_range_iter(node->bindings)) {
        struct bindings_row binding = plan_binding(plan, *index);
        if (binding.kind != BINDING_KIND_PROP || binding.id != GENERATED_PROP_ID_IMAGE_SOURCE)
            continue;
        struct lower_value source = lower_value(plan, binding.expr);
        if (source.kind != LOWER_VALUE_STR)
            return windows_build_error(error, TEXT("Windows app.exact requires image sources to be literal strings"));
        if (!source.str.length || slice_starts(source.str, TEXT("https://"))
            || slice_starts(source.str, TEXT("http://")))
            continue;
        if (slice_starts(source.str, TEXT("symbol:"))) {
            if (slice_slice_map_get(*pictures, source.str)) continue;
            struct u8_list glyph = {};
            if (!windows_symbol(source.str, &glyph, error)) return false;
            slice_slice_map_put(pictures, source.str, (struct slice){(const char *)glyph.at, glyph.count});
            continue;
        }
        if (!slice_starts(source.str, TEXT("assets/")) || slice_in(source.str, "\\", "?", "#"))
            return windows_build_error(error, format("Windows app.exact cannot package image source `{}`", source.str));
        EACH (part, path_components(source.str))
            if (part->kind == PATH_PARENT || part->kind == PATH_PREFIX || part->kind == PATH_ROOT)
                return windows_build_error(error, format("image path `{}` must stay under assets/", source.str));
        if (slice_slice_map_get(*pictures, source.str)) continue;
        struct slice path = path_join(canonical_root, source.str), real = {};
        if (!path_canonical(path, &real, &io) || !path_same(real, path) || !path_is_file(real))
            return windows_build_error(error, format("cannot read app image `{}` below the project", source.str));
        struct u8_list bytes = {};
        if (!file_read(real, &bytes, &io))
            return windows_build_error(error, format("{}: {}", path, io.text));
        if (bytes.count > 8u * 1024u * 1024u || total > 16u * 1024u * 1024u - bytes.count)
            return windows_build_error(error, TEXT("app images exceed the 16 MiB desktop package limit"));
        if (!slice_ends(slice_ascii_lower(source.str), TEXT(".png")))
            return windows_build_error(
                error, format("Windows app.exact currently packages PNG images only; convert `{}` to PNG",
                              source.str));
        struct png_picture decoded = {};
        struct slice decode_error = {};
        if (!png_read((struct slice){(const char *)bytes.at, bytes.count}, PNG_TO_COLOR8,
                      32u * 1024u * 1024u, &decoded, &decode_error))
            return windows_build_error(error, format("cannot decode app image `{}`: {}",
                                                     source.str, decode_error));
        if (windows_png_has_animation_chunks((struct slice){(const char *)bytes.at, bytes.count}))
            return windows_build_error(
                error, format("Windows app.exact requires a static PNG; convert `{}` to a static PNG",
                              source.str));
        uint64_t pixels = (uint64_t)decoded.width * decoded.height;
        if (!decoded.width || decoded.width > 8192 || !decoded.height || decoded.height > 8192
            || pixels > 4u * 1024u * 1024u)
            return windows_build_error(
                error, format("app image `{}` must be within 8192 pixels per side and 4 megapixels",
                              source.str));
        total += bytes.count;
        slice_slice_map_put(pictures, source.str, (struct slice){(const char *)bytes.at, bytes.count});
    }
    return true;
}

static bool windows_vectors(const struct plan *plan, struct json_list *index,
                            struct slice_list *parts, struct slice *error) {
    struct u8_list encoded = {};
    if (!selected_vectors(plan, false, &encoded, error)) return false;
    struct bytes_reader reader = bytes_reader_new(encoded);
    struct plan_error decode = {};
    uint32_t count = 0;
    if (!bytes_reader_u32(&reader, &count, &decode))
        return windows_build_error(error, TEXT("invalid selected vector records"));
    struct desktop_vector_record records = {};
    for (uint32_t i = 0; i < count; i++) {
        uint32_t site = 0, length = 0, reference = 0;
        if (!bytes_reader_u32(&reader, &site, &decode) || !bytes_reader_u32(&reader, &length, &decode))
            return windows_build_error(error, TEXT("truncated selected vector records"));
        struct u8_list bytes = {};
        if (!length) {
            if (!bytes_reader_u32(&reader, &reference, &decode)
                || !desktop_vector_record_get(records, reference))
                return windows_build_error(error, TEXT("invalid shared vector record"));
            bytes = *desktop_vector_record_get(records, reference);
        } else if (!bytes_reader_bytes(&reader, length, &bytes, &decode)) {
            return windows_build_error(error, TEXT("truncated selected vector body"));
        }
        PUSH(index, JSON_LIST(json_u64(site), json_u64(bytes.count)));
        PUSH(parts, ((struct slice){(const char *)bytes.at, bytes.count}));
        desktop_vector_record_put(&records, site, bytes);
    }
    if (!bytes_reader_is_empty(&reader))
        return windows_build_error(error, TEXT("trailing selected vector bytes"));
    return true;
}

static struct slice windows_header(struct slice protocol, struct json app, uint32_t plan_length,
                                   struct slice_slice_map pictures, struct json_list vectors) {
    struct json_list picture_index = {}, symbol_index = {};
    EACH (picture, pictures) {
        if (slice_starts(picture->key, TEXT("symbol:")))
            PUSH(&symbol_index, JSON_LIST(json_text(slice_range(picture->key, 7, picture->key.length)),
                                          json_u64(picture->value.length)));
        else
            PUSH(&picture_index, JSON_LIST(json_text(picture->key), json_u64(picture->value.length)));
    }
    struct json art = OBJECT({TEXT("pictures"), json_array(picture_index)},
                             {TEXT("symbols"), json_array(symbol_index)}, {TEXT("vectors"), json_array(vectors)});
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
    struct json grants = {}, window = {};
    if (!windows_manifest(params->cwd, &id, &name, &version, &start, &grants, &window, error))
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
    struct slice_slice_map pictures = {};
    if (!windows_assets(plan, params->cwd, &pictures, error))
        return false;
    struct json_list vector_index = {};
    struct slice_list vector_parts = {};
    if (!windows_vectors(plan, &vector_index, &vector_parts, error))
        return false;

    struct slice run_id = format("run-{}-{}", (uint64_t)process_id(), (uint64_t)clock_now());
    struct slice directory = path_join(path_join(params->cwd, TEXT("target/exact-windows/dev")),
                                       run_id);
    struct file_error io = {};
    if (!directory_make_all(directory, &io))
        return windows_build_error(error, format("{}: {}", directory, io.text));
    struct slice package = path_join(directory, TEXT("app.exact"));
    struct u8_list encoded = plan_encode(plan);
    struct slice chunk = {(const char *)encoded.at, encoded.count};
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
        struct slice_list payloads = {};
        PUSH(&payloads, chunk);
        EACH (picture, pictures)
            if (!slice_starts(picture->key, TEXT("symbol:"))) PUSH(&payloads, picture->value);
        EACH (picture, pictures)
            if (slice_starts(picture->key, TEXT("symbol:"))) PUSH(&payloads, picture->value);
        EXTEND(&payloads, vector_parts);
        struct slice header = windows_header(protocol, windows_app(id, name, version, start, grants, window),
                                             encoded.count, pictures, vector_index);
        struct u8_list bytes = {};
        struct slice frame_error = {};
        if (!dev_desktop_package_encode(header, payloads, &bytes, &frame_error))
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
