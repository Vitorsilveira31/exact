// web/src/app_data_esm.rs (LLP 1208 D1 and D5)
#include "app-esm.h"
#include "account.h"
#include "esm-package.h"
#include "modules.h"
#include "publish.h"
#include "ts-esm.h"

struct esm_file {
    struct slice path, name, code;
    struct slice_set needs, exports;
};
LIST(esm_files, struct esm_file);

struct esm_graph {
    struct web_projection *page;
    struct slice parent;
    struct esm_files files;
    struct slice_u32_map indices;
    struct slice_list packages;
    struct slice_set types, seen;
    struct web_ts_grants grants;
};

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool relative_module(struct slice root, struct slice parent, struct slice name,
                            struct slice *out, struct slice *error) {
    if (!slice_starts(name, TEXT("./")) && !slice_starts(name, TEXT("../")))
        return refuse(error, format("app.ts needs a relative named TypeScript import for {}", name));
    if (slice_contains(name, TEXT("\0")))
        return refuse(error, TEXT("Invalid TypeScript module path"));
    struct slice path = path_join(parent, name);
    struct slice_option extension = path_extension(path);
    bool ts = extension.some && slice_is(extension.value, "ts");
    struct slice_list candidates = ts ? TEXTS(path)
                                      : TEXTS(format("{}.ts", path), path_join(path, TEXT("index.ts")));
    bool invalid = false;
    EACH (candidate, candidates) {
        struct slice real;
        if (!path_canonical(*candidate, &real, nullptr))
            continue;
        if (path_starts_with(real, root) && path_is_file(real)) {
            *out = real;
            return true;
        }
        invalid = true;
    }
    if (invalid)
        return refuse(error, format("TypeScript module {} must be a file inside the app directory", name));
    if (extension.some && !ts)
        return refuse(error, format("Expected a .ts module for {}", name));
    return refuse(error, format("Missing TypeScript module {}", name));
}

// Allocate an identity before visiting the imports, so cycles and aliases share one module.
static uint32_t require(struct esm_graph *graph, struct slice path, struct slice_list names) {
    const uint32_t *prior = slice_u32_map_get(graph->indices, path);
    uint32_t id = prior ? *prior : graph->files.count;
    if (!prior) {
        PUSH(&graph->files, {.path = path});
        slice_u32_map_put(&graph->indices, path, id);
    }
    EACH (name, names)
        slice_set_add(&graph->files.at[id].needs, *name);
    return id;
}

static bool link_module(void *raw, struct web_ts_import item, struct slice *replacement,
                        struct slice *error) {
    struct esm_graph *graph = raw;
    struct slice spec = item.specifier;
    *replacement = spec;
    if (item.types_only && !slice_starts(spec, TEXT("./")) && !slice_starts(spec, TEXT("../")))
        return true;
    if (slice_starts(spec, TEXT("local/")) || slice_starts(spec, TEXT("@exact/"))) {
        const struct plan *plan = graph->page->plan;
        EACH (name, item.names) {
            bool found = false;
            EACH (row, plan->modules)
                found |= row->send && slice_equal(plan_str(plan, row->package), spec)
                         && slice_equal(plan_str(plan, row->declared), *name);
            if (!found)
                return refuse(error, format("{} has no selected operation {}", spec, *name));
        }
        uint32_t index = 0;
        while (index < graph->packages.count && !slice_equal(graph->packages.at[index], spec))
            index++;
        if (index == graph->packages.count)
            PUSH(&graph->packages, spec);
        *replacement = format("./p{}.mjs", index);
        return true;
    }
    struct slice path;
    TRY(relative_module(graph->page->directory, graph->parent, spec, &path, error));
    if (item.types_only) {
        if (!slice_set_has(graph->seen, path))
            slice_set_add(&graph->types, path);
    } else {
        uint32_t index = require(graph, path, item.names);
        *replacement = format("./m{}.mjs", index);
    }
    return true;
}

static bool visit(struct esm_graph *graph, struct slice path, uint32_t index, struct slice *error) {
    if (!slice_set_add(&graph->seen, path))
        return true;
    struct slice_option name = path_strip_prefix(path, graph->page->directory);
    struct slice_option parent = path_parent(path);
    if (!name.some || !parent.some)
        return refuse(error, TEXT("TypeScript module is outside the app"));
    graph->parent = parent.value;
    struct file_information status;
    if (!file_status(path, &status, nullptr) || status.kind != FILE_REGULAR)
        return refuse(error, format("Cannot read {}", name.value));
    struct slice source;
    if (status.size > 256 * 1024 || !file_read_text(path, &source, nullptr) || source.length > 256 * 1024)
        return refuse(error, format("Use a UTF-8 TypeScript file of at most 256 KiB for {}", name.value));
    struct slice code = {};
    struct slice_set exports = {};
    if (!web_ts_transpile(source, index == 0, index == NONE, &graph->grants, link_module, graph,
                          &code, &exports, error)) {
        *error = format("{}: {}", name.value, *error);
        return false;
    }
    if (index != NONE) {
        struct esm_file *file = graph->files.at + index;
        file->name = name.value;
        file->code = code;
        file->exports = exports;
    }
    if (graph->page->recording)
        slice_slice_map_put(&graph->page->recording->inputs, name.value, source);
    return true;
}

static bool publish(struct esm_graph *graph, struct web_esm *esm, struct slice *error) {
    EACH (file, graph->files) {
        EACH (name, file->needs)
            if (!slice_set_has(file->exports, *name))
                return refuse(error, format("{} does not export `{}`", file->name, *name));
    }
    if (graph->packages.count || web_account_declared(graph->page->plan)) {
        struct slice_list code = {};
        EACH (file, graph->files)
            PUSH(&code, file->code);
        TRY(web_esm_bundle(graph->page, code, graph->packages, &graph->files.at[0].code, error));
        graph->files.count = 1;
        esm->local = graph->packages.count != 0;
    }
    bool grouped = graph->files.count > 1;
    struct sha256 hash = sha256_start();
    EACH (file, graph->files) {
        if (grouped) {
            uint8_t size[8];
            uint64_t length = file->code.length;
            for (unsigned i = 0; i < 8; i++)
                size[7 - i] = (uint8_t)(length >> (8 * i));
            sha256_add(&hash, (struct slice){(const char *)size, sizeof size});
        }
        sha256_add(&hash, file->code);
    }
    struct u8_x32 digest = sha256_finish(&hash);
    struct slice base = format("assets/app.{}", hex_text(digest.at, 6));
    for (uint32_t i = 0; i < graph->files.count; i++) {
        struct slice path = grouped ? format("{}/m{}.mjs", base, i) : format("{}.mjs", base);
        if (!i)
            esm->entry = path;
        slice_slice_map_put(&graph->page->assets.files, path, graph->files.at[i].code);
    }
    graph->page->esm = esm;
    return true;
}

bool web_esm_prepare(struct web_projection *page, struct slice *error) {
    const struct plan *plan = page->plan;
    if (web_app_sources(page) || (!plan->resources.count && !plan->mutations.count))
        return true;
    struct json rust = json_member(&page->manifest->json, TEXT("rust"));
    struct json module = json_member(&rust, TEXT("module"));
    if (json_member(&module, TEXT("package")).kind == JSON_STRING)
        return true;
    struct slice_list names = {};
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        if (!sources_host_owned_source(name) && !plan_fetch_named(plan, name) && !plan_module_named(plan, name))
            PUSH(&names, name);
    }
    if (!names.count)
        return true;
    struct slice entry;
    if (!page->directory.length || !path_canonical(path_join(page->directory, TEXT("app.ts")), &entry, nullptr)) {
        *error = format("App source {} needs a carrier: no specialisable app.ts for this resource", names.at[0]);
        if (page->recording && page->recording->findings)
            web_refusal(page->recording->findings, TEXT("web.static-required"), TEXT("finding"), *error,
                        TEXT("Give this source fixed publication arguments without refresh or use a declared source"),
                        json_null(), false);
        return false;
    }
    if (!path_starts_with(entry, page->directory) || !path_is_file(entry))
        return refuse(error, TEXT("app.ts must be a file inside the app directory"));
    struct web_esm *esm = NEW(struct web_esm);
    EACH (name, names)
        slice_set_add(&esm->sources, *name);
    struct esm_graph graph = {.page = page};
    require(&graph, entry, names);
    for (uint32_t i = 0; i < graph.files.count; i++)
        TRY(visit(&graph, graph.files.at[i].path, i, error));
    while (graph.types.count) {
        struct slice type = graph.types.at[0];
        slice_set_remove(&graph.types, type);
        TRY(visit(&graph, type, NONE, error));
    }
    return publish(&graph, esm, error);
}
