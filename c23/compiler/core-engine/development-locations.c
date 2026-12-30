// engine/core-engine/src/development/mod.rs, contract/cli/src/{development_table,component_locations,style_sites}.rs
#include "development-design.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "../base/outside.h"

struct location_reader {
    const struct source_map *map;
    struct locations *out;
    struct u32_size_list_map starts;
    struct u32_u32_map files;
    struct slice *error;
};

static struct syntax_span end_span(const struct sites *sites, struct syntax_span span) {
    const struct syntax_span *end = syntax_span_syntax_span_map_get(sites->extents, span);
    return end ? *end : span;
}

static bool location(struct location_reader *r, struct syntax_span span, struct syntax_span end,
                     struct development_location *out) {
    const struct sources_sources *sources = r->map->sources;
    uint32_t id = span.source_id;
    if (id >= sources->texts.count || id >= sources->homes.count || !sources->homes.at[id].some
        || !map_public_path(sources->homes.at[id].value)) {
        *r->error = TEXT("development sites: source needs a public identity; name its package");
        return false;
    }
    struct slice text = sources->texts.at[id];
    bool fresh;
    struct size_list *starts = u32_size_list_map_entry(&r->starts, id, &fresh);
    if (fresh) {
        PUSH(starts, 0);
        for (uint32_t i = 0; i < text.length; i++)
            if (text.at[i] == '\n')
                PUSH(starts, i + 1);
    }
    if (!span.line || !end.line || span.line > starts->count || end.line > starts->count) {
        *r->error = TEXT("development sites: invalid line");
        return false;
    }
    if (!span.col || !end.end_col) {
        *r->error = TEXT("development sites: invalid column");
        return false;
    }
    size_t first = starts->at[span.line - 1] + span.col - 1;
    size_t past = starts->at[end.line - 1] + end.end_col - 1;
    if (first > past || past > text.length) {
        *r->error = TEXT("development sites: invalid offset");
        return false;
    }
    *out = (struct development_location){.path = sources->homes.at[id].value,
                                         .range = {{(uint32_t)first, (uint32_t)past}},
                                         .position = {{span.line, span.col, end.line, end.end_col}}};
    return true;
}

static bool add(struct location_reader *r, uint8_t kind, uint64_t key, struct syntax_span span,
                struct syntax_span end) {
    struct development_location at;
    TRY(location(r, span, end, &at));
    bool fresh;
    struct development_location *entry = u8_u64_pair_development_location_map_entry(
        &r->out->table.entries, (struct u8_u64_pair){kind, key}, &fresh);
    if (!fresh) {
        *r->error = TEXT("development sites: corrupt table; rebuild the development bundle");
        return false;
    }
    *entry = at;
    return true;
}

static struct slice revision(const struct sources_sources *sources) {
    struct slice_slice_map files = {};
    for (uint32_t id = 0; id < sources->paths.count; id++) {
        if (id >= sources->homes.count || !sources->homes.at[id].some
            || id >= sources->origins.count || id >= sources->texts.count)
            continue;
        enum resolve_origin_kind kind = sources->origins.at[id].kind;
        struct slice_option ext = path_extension(sources->paths.at[id]);
        if (ext.some && slice_is(ext.value, "contract") && kind != RESOLVE_ORIGIN_BUILTIN && kind != RESOLVE_ORIGIN_PINNED)
            slice_slice_map_put(&files, sources->homes.at[id].value, sources->texts.at[id]);
    }
    struct sha256 hash = sha256_start();
    EACH (file, files) {
        EACH (part, TEXTS(file->key, file->value)) {
            char length[8];
            for (uint32_t i = 0; i < 8; i++)
                length[i] = (char)((uint64_t)part->length >> (8 * i));
            sha256_add(&hash, (struct slice){length, 8});
            sha256_add(&hash, *part);
        }
    }
    struct u8_x32 digest = sha256_finish(&hash);
    return format("contract:{}", hex_text(digest.at, sizeof digest.at));
}

static bool caller(struct location_reader *r, struct syntax_span span, struct u32_u32_x2_pair *out) {
    struct development_location at;
    TRY(location(r, span, end_span(r->map->sites, span), &at));
    struct component_locations *table = &r->out->uses.value;
    bool fresh;
    uint32_t *id = u32_u32_map_entry(&r->files, span.source_id, &fresh);
    if (fresh) {
        *id = table->paths.count;
        PUSH(&table->paths, at.path);
    }
    *out = (struct u32_u32_x2_pair){*id, at.range};
    return true;
}

MAP(expansions, struct syntax_span, struct u32_option, syntax_span_order);

static bool component_calls(struct location_reader *r) {
    const struct sites *sites = r->map->sites;
    struct expansions parents = {};
    struct slice_u32_option_map users = {};
    for (uint32_t i = 0; i < sites->instances.count; i++) {
        const struct instance *instance = &sites->instances.at[i];
        bool fresh;
        if (instance->parent.some) {
            struct u32_option *user = slice_u32_option_map_entry(&users, instance->component, &fresh);
            *user = (struct u32_option){fresh, i};
        }
        if (instance->span.some) {
            struct u32_option *parent = expansions_entry(&parents, instance->span.value, &fresh);
            *parent = fresh ? instance->parent : (struct u32_option){};
        }
    }
    EACH (use, sites->component_uses) {
        struct use_location where = {};
        TRY(caller(r, use->first, &where.call));
        const struct u32_option *parent = expansions_get(parents, use->first);
        struct u32_u32_x2_pair_list enclosing = {};
        while (parent && parent->some && parent->value && parent->value < sites->instances.count
               && enclosing.count < sites->instances.count) {
            const struct instance *instance = &sites->instances.at[parent->value];
            if (!instance->parent.some) {
                const struct u32_option *user = slice_u32_option_map_get(users, instance->component);
                if (!user || !user->some)
                    break;
                instance = &sites->instances.at[user->value];
            }
            struct u32_u32_x2_pair from;
            if (!instance->span.some || !caller(r, instance->span.value, &from))
                break;
            PUSH(&enclosing, from);
            parent = &instance->parent;
        }
        if (parent && parent->some && parent->value == 0)
            where.enclosing = (struct u32_u32_x2_pair_list_option){true, enclosing};
        PUSH(&r->out->uses.value.ranges, where);
    }
    return true;
}

struct design_name {
    struct syntax_at_slice at;
    struct slice value;
};
MAP(design_names, struct slice, struct design_name, slice_order);

static void name_token(struct design_names *names, struct syntax_at_slice at, struct slice value) {
    if (!design_names_has(*names, at.value))
        design_names_put(names, at.value, (struct design_name){at, value});
}

// Resolve references in order, once per name, even when two paths reach the same token.
static bool token_sites(struct location_reader *r, const struct plan *plan, uint32_t id) {
    struct slice text = r->map->sources->texts.at[id];
    struct design design;
    struct forma_diagnostic_list errors = {};
    if (!syntax_parse(text, &design, &errors)) {
        *r->error = TEXT("development sites: invalid Forma source");
        return false;
    }
    struct design_names names = {};
    EACH (token, design.tokens)
        name_token(&names, token->name, token->value.value);
    EACH (token, design.params)
        name_token(&names, token->name, token->value.value);
    EACH (dial, design.dials)
        name_token(&names, dial->name, dial->value.value);
    struct slice_list lines = slice_lines(text);
    for (uint32_t i = 0; i < plan->theme.count; i++) {
        struct slice_set seen = {};
        struct slice_list pending = TEXTS(plan_str(plan, plan->theme.at[i].name));
        uint32_t link = 0;
        while (pending.count) {
            struct slice name = *POP(&pending);
            const struct design_name *found = design_names_get(names, name);
            if (!found || !slice_set_add(&seen, name))
                continue;
            uint32_t line = found->at.line;
            if (!line || line > lines.count) {
                *r->error = TEXT("a token's source line is absent");
                return false;
            }
            struct syntax_span span = {.source_id = id, .line = line, .col = found->at.col,
                                       .end_col = lines.at[line - 1].length + 1};
            TRY(add(r, 6, (uint64_t)i << 32 | link++, span, span));
            struct slice_list words = {};
            uint32_t start = 0;
            struct slice value = found->value;
            for (uint32_t at = 0; at < value.length;) {
                uint32_t before = at;
                uint32_t c = next_code_point(value, &at);
                if (is_alphanumeric(c) || c == '.' || c == '_' || c == '-')
                    continue;
                if (before != start)
                    PUSH(&words, slice_range(value, start, before));
                start = at;
            }
            if (start < value.length)
                PUSH(&words, slice_from(value, start));
            EACH_BACK (word, words)
                PUSH(&pending, *word);
        }
    }
    return true;
}

bool dev_locations_read(const struct source_map *map, struct u8_list bytes, struct locations *out,
                        struct slice *error) {
    if (!map || !map->sites || !map->sources) {
        *error = TEXT("development sites: missing source range; rebuild the mapped plan");
        return false;
    }
    struct plan plan;
    struct plan_error failure;
    if (!plan_decode(bytes, &plan, &failure)) {
        *error = plan_error_text(&failure);
        return false;
    }
    const struct sites *sites = map->sites;
    struct locations result = {.table.plan_digest = sha256(text_of_bytes(bytes))};
    struct location_reader r = {.map = map, .out = &result, .error = error};
    if (sites->capture_uses) {
        result.uses.some = result.presentations.some = true;
        result.table.contract_revision = (struct slice_option){true, revision(map->sources)};
        TRY(component_calls(&r));
    }
    for (uint32_t i = 0; i < sites->nodes.count; i++) {
        const struct node_site *node = &sites->nodes.at[i];
        TRY(add(&r, 0, i, node->span, node->end));
        if (result.presentations.some && node->presentation.some)
            u32_set_add(&result.presentations.value, i);
    }
    EACH (write, sites->writes)
        TRY(add(&r, 1, write->first, write->second, end_span(sites, write->second)));
    for (uint32_t i = 0; i < sites->region_spans.count; i++) {
        const struct syntax_span_syntax_span_pair *pair = &sites->region_spans.at[i];
        TRY(add(&r, 2, i, pair->first, pair->second));
    }
    for (uint32_t i = 0; i < sites->nodes.count; i++) {
        const struct node_site *node = &sites->nodes.at[i];
        EACH (style, node->rows) {
            const struct sites_origin *origin = &style->second;
            const struct sites_written *written = sites_origin_written(origin);
            struct syntax_span span = written ? written->span : node->span;
            uint8_t kind = origin->kind == SITES_ORIGIN_OWN && origin->own.some ? 3 :
                           origin->kind == SITES_ORIGIN_CLASS && origin->class.second.some ? 4 : 5;
            uint64_t key = (uint64_t)i << 32 | style->first;
            TRY(add(&r, kind, key, span, end_span(sites, span)));
            if (kind == 4)
                TRY(add(&r, 7, key, node->span, node->end));
        }
    }
    for (uint32_t i = 0; i < map->sources->texts.count && i < map->sources->homes.count; i++) {
        struct slice_option path = map->sources->homes.at[i];
        if (path.some && slice_ends(path.value, TEXT(".forma")))
            TRY(token_sites(&r, &plan, i));
    }
    *out = result;
    return true;
}
#endif
