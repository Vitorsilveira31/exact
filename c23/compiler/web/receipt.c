// web/src/provenance.rs and web/src/known_values.rs
#include "publish.h"
#include "known-values.h"
#include "viewport-pointer.h"
#include "../base/file.h"
#include "../base/outside.h"

// cli/src/build_why.rs. A source build without an installed pin is identified by its executable.
static bool toolchain_revision(struct slice *revision, struct slice *error) {
    struct slice_option root = environment(TEXT("EXACT_TOOLCHAIN_ROOT"));
    if (root.some) {
        struct slice_option pin = path_file_name(root.value);
        if (!pin.some || !text_is_utf8(pin.value)) {
            *error = TEXT("Cannot identify the installed toolchain revision");
            return false;
        }
        *revision = pin.value;
        return true;
    }
#ifdef EXACT_SOURCE_REVISION
    *revision = TEXT(EXACT_SOURCE_REVISION);
    return true;
#else
    struct arena scratch = {};
    arena_open(&scratch);
    struct slice executable;
    struct file_error io = {};
    struct u8_list bytes;
    struct u8_x32 hash;
    bool ok = program_path(&executable, &io) && file_read(executable, &bytes, &io);
    if (ok)
        hash = sha256(text_of_bytes(bytes));
    arena_close(&scratch);
    if (ok)
        *revision = hex_text(hash.at, sizeof hash.at);
    else
        *error = format("Cannot identify the toolchain revision: {}", io.text);
    arena_free(&scratch);
    return ok;
#endif
}

struct compact_bodies {
    const struct plan *source;
    struct slice_u32_map offsets;
    struct u8_list bytes;
};

static void compact(void *raw, struct plan_code *code) {
    struct compact_bodies *bodies = raw;
    struct u8_list body = plan_code_at(bodies->source, *code);
    bool fresh;
    uint32_t *offset = slice_u32_map_entry(&bodies->offsets, text_of_bytes(body), &fresh);
    if (fresh) {
        *offset = bodies->bytes.count;
        EXTEND(&bodies->bytes, body);
    }
    code->offset = *offset;
}

// Release plans share one copy of each expression, in order of first use.
static bool release_plan(const struct web_projection *page, struct slice *bytes,
                         const struct plan **settled, struct slice *error) {
    struct plan neutral, copy;
    TRY(web_grouped_record(page->plan, &neutral, error));
    TRY(web_known_values(&neutral, page->sites, &copy, error));
    struct compact_bodies bodies = {.source = &copy};
    plan_each_code_mut(&copy, compact, &bodies);
    plan_replace_code(&copy, bodies.bytes);
    web_pointer_record(page, &copy);
    *bytes = text_of_bytes(plan_encode(&copy));
    if (settled)
        *settled = BOX(copy);
    return true;
}

bool web_release_plan(const struct web_projection *page, struct slice *bytes, struct slice *error) {
    return release_plan(page, bytes, nullptr, error);
}

static struct slice input_name(struct slice path) {
#ifdef _WIN32
    return slice_replace(path, TEXT("\\"), TEXT("/"));
#else
    return path;
#endif
}

// Files watched by another target have no effect on web publication.
static bool native_path(struct slice name, struct slice_set modules) {
    if (!modules.count || !slice_starts(name, TEXT("modules/")))
        return false;
    if (slice_is(name, "modules/Package.resolved"))
        return true;
    struct slice root, tail, target;
    if (!slice_split_once(slice_range(name, 8, name.length), TEXT("/"), &root, &tail)
        || !slice_set_has(modules, root))
        return false;
    if (!slice_split_once(tail, TEXT("/"), &target, nullptr))
        target = tail;
    return slice_in(target, "apple", "ios", "macos", "tvos", "android", "linux", "windows");
}

static bool read_input(struct web_recording *record, struct slice path, struct slice_set modules,
                       struct slice *error) {
    struct slice_option relative = path_strip_prefix(path, record->app);
    if (!relative.some)
        return true;
    struct slice name = input_name(relative.value);
    if (slice_slice_map_get(record->inputs, name) || native_path(name, modules) || !path_exists(path))
        return true;
    struct slice canonical;
    if (!path_canonical(path, &canonical, nullptr) || !path_starts_with(canonical, record->app)) {
        *error = format("Static input `{}` is outside the app directory", name);
        return false;
    }
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(canonical, &bytes, &io)) {
        *error = format("Cannot read input {}: {}", name, io.text);
        return false;
    }
    slice_slice_map_put(&record->inputs, name, text_of_bytes(bytes));
    return true;
}

bool web_record_inputs(const struct web_projection *page, const struct source_map *map, struct slice *error) {
    struct web_recording *record = page->recording;
    struct slice directory = page->directory;
    const struct sources_sources *sources = map->sources;
    record->app = directory;
    if (record->previous.some)
        record->plan = BOX(*page->plan);
    TRY(toolchain_revision(&record->toolchain, error));
    if (record->development) {
        struct plan neutral;
        TRY(web_grouped_record(page->plan, &neutral, error));
        record->encoded_plan = text_of_bytes(plan_encode(&neutral));
        record->witness_plan = BOX(neutral);
    } else
        TRY(release_plan(page, &record->encoded_plan, &record->witness_plan, error));
    slice_slice_map_put(&record->inputs, TEXT("app.json"), text_of_bytes(sources->manifest_bytes));
    for (uint32_t i = 0; i < sources->paths.count && i < sources->texts.count; i++) {
        if (i < sources->origins.count) {
            enum resolve_origin_kind kind = sources->origins.at[i].kind;
            if (kind == RESOLVE_ORIGIN_BUILTIN || kind == RESOLVE_ORIGIN_PINNED)
                continue;
        }
        struct slice_option path = path_strip_prefix(sources->paths.at[i], directory);
        struct slice canonical;
        if (!path.some && path_canonical(sources->paths.at[i], &canonical, nullptr))
            path = path_strip_prefix(canonical, directory);
        if (path.some)
            slice_slice_map_put(&record->inputs, input_name(path.value), sources->texts.at[i]);
    }
    struct slice_set modules = {};
    struct slice folder = path_join(directory, TEXT("modules"));
    EACH (path, sources->consulted) {
        struct slice_option relative = path_strip_prefix(*path, folder);
        struct slice root, leaf;
        if (relative.some && slice_split_once(input_name(relative.value), TEXT("/"), &root, &leaf)
            && slice_is(leaf, "module.contract"))
            slice_set_add(&modules, root);
    }
    EACH (path, sources->consulted)
        if (!slice_set_has(sources->absent_package_designs, *path))
            TRY(read_input(record, *path, modules, error));
    struct library_library library = library_read(sources, directory);
    EACH (path, library.read)
        TRY(read_input(record, *path, modules, error));
    if (map->graph_base)
        EACH (name, map->graph_base->images.paths)
            TRY(read_input(record, path_join(directory, *name), modules, error));
    struct directory_entry_list tables;
    if (directory_entries(path_join(directory, TEXT("strings")), &tables, nullptr)) {
        EACH (table, tables) {
            struct slice_option extension = path_extension(table->path);
            if (extension.some && slice_is(extension.value, "json"))
                TRY(read_input(record, table->path, modules, error));
        }
    }
    return true;
}
