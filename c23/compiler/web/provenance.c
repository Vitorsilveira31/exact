// web/src/provenance.rs, projection/emit.rs and route_documents.rs
#include "provenance.h"
#include "development.h"
#include "../base/file.h"

struct source_lines {
    struct slice file, text;
    struct u32_list starts;
};

struct web_provenance {
    const struct source_map *map;
    struct source_lines *files;
    struct slice *ranges;
    struct slice sites;
    struct slice_slice_pair_list elements;
    struct slice prefixes[MAX_SITE_DEPTH + 2];
    uint32_t next[MAX_SITE_DEPTH + 2];
};

bool web_provenance_page(struct web_projection *page, const struct source_map *map, struct slice url,
                         struct slice *error) {
    if (!web_development(page))
        return true;
    if (!map || !map->sources || !map->sites) {
        *error = TEXT("Development needs source ranges");
        return false;
    }
    struct web_provenance *table = page->provenance;
    if (!table) {
        table = allocate(sizeof *table);
        table->map = map;
        table->files = allocate(map->sources->texts.count * sizeof *table->files);
        table->ranges = allocate(map->sites->nodes.count * sizeof *table->ranges);
        page->provenance = table;
    }
    table->prefixes[0] = format("{}#", url);
    table->next[0] = 0;
    return true;
}

static bool index_file(const struct sources_sources *sources, uint32_t id, struct slice app,
                       struct source_lines *file, struct slice *error) {
    if (id >= sources->texts.count || id >= sources->paths.count) {
        *error = TEXT("The source range is outside the compiled source set; recompile the current inputs");
        return false;
    }
    struct slice path = sources->paths.at[id];
    if (!slice_starts(path, TEXT("exact:"))) {
        struct slice_option parent = path_parent(app);
        struct slice base = parent.some ? parent.value : app;
        struct slice_option name = path_strip_prefix(path, base);
        struct slice canonical;
        if (!name.some && path_canonical(path, &canonical, nullptr))
            name = path_strip_prefix(canonical, base);
        if (!name.some) {
            *error = format("Source {} lies outside the app tree", path);
            return false;
        }
        path = name.value;
#ifdef _WIN32
        path = slice_replace(path, TEXT("\\"), TEXT("/"));
#endif
    }
    file->file = path;
    file->text = sources->texts.at[id];
    PUSH(&file->starts, 0);
    for (uint32_t i = 0; i < file->text.length; ++i)
        if (file->text.at[i] == '\n')
            PUSH(&file->starts, i + 1);
    return true;
}

static uint32_t offset(const struct source_lines *file, uint32_t line, uint32_t column) {
    uint32_t index = line ? line - 1 : 0;
    uint32_t at = index < file->starts.count ? file->starts.at[index] : file->text.length;
    uint32_t add = column ? column - 1 : 0;
    at = add < file->text.length - at ? at + add : file->text.length;
    while (at && !slice_is_boundary(file->text, at))
        --at;
    return at;
}

static bool declaration(const struct web_projection *page, uint32_t site, struct slice *error) {
    struct web_provenance *table = page->provenance;
    const struct source_map *map = table->map;
    if (site >= map->sites->nodes.count) {
        *error = format("Node {} has no compiler source range", site);
        return false;
    }
    if (table->ranges[site].length)
        return true;
    const struct node_site *node = &map->sites->nodes.at[site];
    uint32_t id = node->span.source_id;
    if (id >= map->sources->texts.count) {
        *error = format("Node {} has no compiler source file", site);
        return false;
    }
    struct source_lines *file = &table->files[id];
    if (!file->starts.count)
        TRY(index_file(map->sources, id, page->directory, file, error));
    uint32_t start = offset(file, node->span.line, node->span.col);
    uint32_t end = offset(file, node->end.line, node->end.end_col);
    uint32_t line = node->span.line ? node->span.line : 1;
    if (line > file->starts.count)
        line = file->starts.count;
    uint32_t column = 1;
    for (uint32_t i = file->starts.at[line - 1]; i < start; ++i)
        column += slice_is_boundary(file->text, i);
    struct builder out = {};
    put(&out, TEXT("{\"file\":"));
    json_put(&out, json_text(file->file));
    put_format(&out, ",\"start\":{},\"end\":{},\"line\":{},\"column\":{}", start, end < start ? start : end,
               line, column);
    put_byte(&out, '}');
    table->ranges[site] = built(&out);
    return true;
}

bool web_provenance_node(const struct web_projection *page, uint32_t site, bool emitted,
                         struct slice *error) {
    struct web_provenance *table = page->provenance;
    uint32_t depth = page->depth;
    // Components and slots share their parent's counter. A head occupies a
    // position in the snapshot even though it contributes no body element.
    uint32_t index = table->next[depth]++;
    if (!emitted || page->plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_HEAD)
        return true;
    TRY(declaration(page, site, error));
    struct slice path = format("{}{}", table->prefixes[depth], index);
    PUSH(&table->elements, ((struct slice_slice_pair){path, table->ranges[site]}));
    table->prefixes[depth + 1] = format("{}/", path);
    table->next[depth + 1] = 0;
    return true;
}

static int by_path(const void *left, const void *right) {
    const struct slice_slice_pair *a = left, *b = right;
    return slice_order(&a->first, &b->first);
}

// Inspector paths are relative to the app. The publication's element index
// includes the app directory so it can be read from outside the session.
static struct slice inspector_path(struct slice path) {
    struct slice rest;
    if (!slice_starts(path, TEXT("exact:")) && slice_split_once(path, TEXT("/"), nullptr, &rest))
        return rest;
    return path;
}

static struct json inspector_range(const struct source_lines *file, struct syntax_span first,
                                   struct syntax_span last) {
    uint32_t start = offset(file, first.line, first.col);
    uint32_t end = offset(file, last.line, last.end_col);
    return OBJECT({TEXT("file"), json_text(inspector_path(file->file))},
                  {TEXT("line"), json_u64(first.line)}, {TEXT("col"), json_u64(first.col)},
                  {TEXT("end_line"), json_u64(last.line)}, {TEXT("end_col"), json_u64(last.end_col)},
                  {TEXT("start"), json_u64(start)}, {TEXT("end"), json_u64(end < start ? start : end)});
}

bool web_host_site_css(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_BOX_SHADOW || id == GENERATED_STYLE_ID_PRESS_HAPTIC
           || id == GENERATED_STYLE_ID_MASK_IMAGE || id == GENERATED_STYLE_ID_POSITION_AREA
           || id == GENERATED_STYLE_ID_POSITION_TRY_FALLBACKS;
}

bool web_host_sites(const struct web_projection *page, struct builder *script, struct slice *error) {
    struct web_provenance *table = page->provenance;
    if (!table) {
        put(script, TEXT("[]"));
        return true;
    }
    if (table->sites.length) {
        put(script, table->sites);
        return true;
    }
    const struct source_map *map = table->map;
    struct json_list entries = {};
    for (uint32_t site = 0; site < page->plan->nodes.count; ++site) {
        TRY(declaration(page, site, error));
        const struct node_site *node = &map->sites->nodes.at[site];
        const struct source_lines *file = &table->files[node->span.source_id];
        struct json base = inspector_range(file, node->span, node->end);
        struct json source = OBJECT({TEXT("file"), json_u64(0)}, {TEXT("start"), json_member(&base, TEXT("start"))},
                                    {TEXT("end"), json_member(&base, TEXT("end"))});
        struct json bindings = json_object();
        EACH (row, node->rows) {
            const struct sites_origin *origin = &row->second;
            const struct sites_written *written = sites_origin_written(origin);
            struct json binding;
            if (written && written->span.source_id < map->sources->texts.count) {
                uint32_t id = written->span.source_id;
                struct source_lines *at = &table->files[id];
                if (!at->starts.count)
                    TRY(index_file(map->sources, id, page->directory, at, error));
                const struct syntax_span *last = syntax_span_syntax_span_map_get(map->sites->extents, written->span);
                struct json range = inspector_range(at, written->span, last ? *last : written->span);
                if (origin->kind == SITES_ORIGIN_CLASS)
                    binding = OBJECT({TEXT("kind"), json_text(TEXT("shared"))},
                                     {TEXT("declaration"), range}, {TEXT("applying"), base});
                else
                    binding = OBJECT({TEXT("kind"), json_text(TEXT("authored"))}, {TEXT("range"), range});
            } else {
                binding = OBJECT({TEXT("kind"), json_text(TEXT("component_default"))}, {TEXT("range"), base});
            }
            json_set(&bindings, generated_style_id_name(row->first), binding);
        }
        struct json origins = OBJECT({TEXT("bindings"), bindings}, {TEXT("tokens"), json_object()});
        struct json detail = OBJECT({TEXT("source"), source}, {TEXT("tokens"), json_array((struct json_list){})});
        if (page->recording && page->recording->session_selection)
            json_set(&detail, TEXT("declaration"), json_u64(site));
        struct json position = JSON_LIST(json_u64(node->span.line), json_u64(node->span.col),
                                         json_u64(node->end.line), json_u64(node->end.end_col));
        struct json entry = OBJECT({TEXT("file"), json_member(&base, TEXT("file"))}, {TEXT("position"), position},
                                   {TEXT("origins"), origins}, {TEXT("site"), detail});
        struct json css = json_object();
        EACH (binding, sites_node_bindings(page->plan, &page->plan->nodes.at[site])) {
            if (binding->kind == BINDING_KIND_STYLE && web_host_site_css(binding->id))
                json_set(&css, generated_style_id_name(binding->id), json_text(page->css_names[binding->id]));
        }
        if (css.object.count)
            json_set(&entry, TEXT("style_css"), css);
        PUSH(&entries, entry);
    }
    table->sites = slice_replace(json_print(json_array(entries)), TEXT("<"), TEXT("\\u003c"));
    put(script, table->sites);
    return true;
}

bool web_provenance_publish(struct web_projection *page, struct slice *error) {
    if (!web_development(page))
        return true;
    if (slice_slice_map_has(page->assets.files, TEXT("provenance.json"))) {
        *error = TEXT("Move the route or asset that collides with provenance.json");
        return false;
    }
    struct slice_slice_pair_list rows =
        page->provenance ? page->provenance->elements : (struct slice_slice_pair_list){};
    SORT(&rows, by_path);
    struct builder out = {};
    put(&out, TEXT("{\"version\":1,\"inputs_sha256\":"));
    json_put(&out, json_text(web_publication_key(page->recording)));
    put(&out, TEXT(",\"elements\":{"));
    for (uint32_t i = 0; i < rows.count; ++i) {
        if (i)
            put_byte(&out, ',');
        json_put(&out, json_text(rows.at[i].first));
        put_byte(&out, ':');
        put(&out, rows.at[i].second);
    }
    put(&out, TEXT("}}"));
    slice_slice_map_put(&page->assets.files, TEXT("provenance.json"), built(&out));
    return true;
}
