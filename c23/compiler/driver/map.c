// contract/cli/src/map.rs
#include "driver.h"

static void map_write_hex_bytes(struct builder *out, struct u8_list bytes);
static bool source_map_written_there(const struct source_map *self, struct u32_size_list_map *lines,
                                     const struct sites_written *w);

// map.rs:171-178
static void map_write_hex_bytes(struct builder *out, struct u8_list bytes) {
    static const char HEX[] = "0123456789abcdef";
    EACH (b, bytes) {
        put_byte(out, HEX[*b >> 4]);
        put_byte(out, HEX[*b & 0x0f]);
    }
}

// map.rs:181-186
struct slice map_plan_digest(struct u8_list bytes) {
    struct u8_x32 digest = core_sha256_sha256(bytes);
    struct builder out = {};
    map_write_hex_bytes(&out, (struct u8_list){digest.at, 32, 32});
    return built(&out);
}

// map.rs:210-212
struct sites_ref_sources_sources_ref_pair source_map_parts(const struct source_map *self) {
    return (struct sites_ref_sources_sources_ref_pair){self->sites, self->sources};
}

// map.rs:221-223
const struct plan_source_map_pair *source_map_unpruned(const struct source_map *self) {
    return self->unpruned;
}

// map.rs:232-298
struct source_map source_map_new(struct sites sites, struct sources_sources sources, struct slice root,
                                 struct ast_file file) {
    static const struct slice ENTRY_KEYS[] = {TEXT("widgets"), TEXT("live_activities"), TEXT("watch")};
    bool has_entries = false;
    for (size_t k = 0; sources.manifest.some && k < 3 && !has_entries; k++) {
        const struct json *rows = json_get(&sources.manifest.value.json, ENTRY_KEYS[k]);
        struct json_list *items = rows ? json_is_array(rows) : nullptr;
        has_entries = rows && (!items || items->count);
    }

    struct plan_sites_pair *unpruned = TAKE(&sites.unpruned);
    struct sites *tables[] = {&sites, unpruned ? &unpruned->second : nullptr};
    for (size_t t = 0; t < 2; t++) {
        struct sites *table = tables[t];
        if (!table || !table->commands.some)
            continue;
        EACH (call, table->commands.value) {
            struct syntax_span *source = syntax_span_syntax_span_map_get(file.names.sources, call->value);
            if (source)
                call->value = *source;
        }
    }

    struct graph_base graph_base = tail_graph_base_from_compiled(&sources, root, &file);

    struct collection_sites *collection = nullptr;
    struct collection_decl_list collections = ast_file_collections(&file);
    const struct collection_decl *declaration = FIRST(collections);
    if (declaration) {
        struct syntax_span_list calls = {};
        EACH (name, file.names.sources)
            PUSH(&calls, name->value);
        collection = BOX(((struct collection_sites){declaration->span, calls}));
    }

    struct slice_event_stream_pair_list_slice_result event_streams = {.ok = true};
    if (sources.manifest.some) {
        struct slice_event_stream_pair_list streams = {};
        struct slice error = {};
        if (manifest_event_streams(&sources.manifest.value, FIRST(file.components), &streams, &error))
            event_streams = (struct slice_event_stream_pair_list_slice_result){.ok = true, .value = streams};
        else
            event_streams = (struct slice_event_stream_pair_list_slice_result){.ok = false, .error = error};
    }

    struct slice_list declared_modals = {};
    if (file.routes.some)
        EACH (row, file.routes.value.rows) {
            if (row->presentation_written && row->presentation.some
                && slice_in(row->presentation.value, "modal", "inspector"))
                PUSH(&declared_modals, row->name);
        }

    struct source_map map = {
        .sites = BOX(sites),
        .event_streams = event_streams,
        .sources = BOX(sources),
        .wrote_notfound = notfound_implicit_notfound(&file),
        .declared_modals = declared_modals,
        .walks_visits = visits_walks_visits(&file),
        .graph_base = BOX(graph_base),
        .snapshot_input = has_entries ? BOX(((struct slice_ast_file_pair){root, file})) : nullptr,
        .collection = collection,
    };
    if (unpruned) {
        struct source_map full = source_map_clone(&map);
        full.sites = BOX(unpruned->second);
        map.unpruned = BOX(((struct plan_source_map_pair){unpruned->first, full}));
    }
    return map;
}

// map.rs:506-527
// Whether the source as compiled says `w` where it says it was written: its name at its place,
// then `=`. A row the compiler composed or renamed (an animation's longhands, a symbol's tint, a
// grouped field's `flex` made `flex-grow`) keeps another attribute's span and says nowhere (LLP
// 1122 D6, fail closed). `lines` keeps each source's line starts.
static bool source_map_written_there(const struct source_map *self, struct u32_size_list_map *lines,
                                     const struct sites_written *w) {
    uint32_t id = w->span.source_id;
    if (id >= self->sources->texts.count)
        return false;
    struct slice text = self->sources->texts.at[id];
    bool fresh = false;
    struct size_list *starts = u32_size_list_map_entry(lines, id, &fresh);
    if (fresh) {
        PUSH(starts, 0);
        for (uint32_t i = 0; i < text.length; i++)
            if (text.at[i] == '\n')
                PUSH(starts, i + 1);
    }
    if (w->span.line == 0 || w->span.line > starts->count)
        return false;
    uint32_t start = (uint32_t)starts->at[w->span.line - 1];
    uint32_t end = start;
    while (end < text.length && text.at[end] != '\n')
        end++;
    struct slice line = {text.at + start, end - start};

    if (w->span.col == 0 || w->span.col - 1 > line.length)
        return false;
    uint32_t at = w->span.col - 1;
    if (at < line.length && (line.at[at] & 0xc0) == 0x80)
        return false; // not a character boundary: `str::get` gives None
    struct slice rest = {line.at + at, line.length - at}, after;
    if (!slice_strip_prefix(rest, w->name, &after))
        return false;
    uint32_t i = 0;
    while (i < after.length && after.at[i] == ' ')
        i++;
    return i < after.length && after.at[i] == '=';
}

// map.rs:654-661
struct slice_syntax_span_pair_option source_map_command(const struct source_map *self, uint32_t action,
                                                        size_t pc) {
    if (!self->sites->commands.some)
        return (struct slice_syntax_span_pair_option){};
    struct syntax_span *span =
        u32_size_pair_syntax_span_map_get(self->sites->commands.value, (struct u32_size_pair){action, pc});
    if (!span)
        return (struct slice_syntax_span_pair_option){};
    return (struct slice_syntax_span_pair_option){true, {sources_sources_path(self->sources, *span), *span}};
}

// map.rs:694-697
struct slice_syntax_span_syntax_span_pair_pair_option source_map_node(const struct source_map *self,
                                                                      size_t node) {
    if (node >= self->sites->nodes.count)
        return (struct slice_syntax_span_syntax_span_pair_pair_option){};
    const struct node_site *site = &self->sites->nodes.at[node];
    return (struct slice_syntax_span_syntax_span_pair_pair_option){
        true, {sources_sources_path(self->sources, site->span), {site->span, site->end}}};
}

// map.rs:700-721
struct slice_syntax_span_pair_option source_map_binding_source(const struct source_map *self, size_t node,
                                                               enum binding_kind kind, uint16_t id) {
    struct syntax_span span;
    if (kind == BINDING_KIND_PROP) {
        if (!self->sites->binding_spans.some)
            return (struct slice_syntax_span_pair_option){};
        struct syntax_span *prop = u32_u16_pair_syntax_span_map_get(self->sites->binding_spans.value.props,
                                                                    (struct u32_u16_pair){node, id});
        if (!prop)
            return (struct slice_syntax_span_pair_option){};
        span = *prop;
    } else {
        struct generated_style_id_option style = generated_style_id_from_bit(id);
        if (!style.some)
            return (struct slice_syntax_span_pair_option){};
        const struct sites_origin *origin = source_map_style_origin(self, node, style.value);
        if (!origin)
            return (struct slice_syntax_span_pair_option){};
        if (origin->kind == SITES_ORIGIN_STATE) {
            span = origin->state.span;
        } else {
            const struct sites_written *authored = source_map_authored_style(self, origin);
            if (!authored)
                return (struct slice_syntax_span_pair_option){};
            span = authored->span;
        }
    }
    return (struct slice_syntax_span_pair_option){true, {sources_sources_path(self->sources, span), span}};
}

// map.rs:724-736
struct slice_syntax_span_pair_option source_map_handler_source(const struct source_map *self, size_t node,
                                                               enum event_kind event) {
    if (!self->sites->binding_spans.some)
        return (struct slice_syntax_span_pair_option){};
    struct syntax_span *span = u32_u32_pair_syntax_span_map_get(self->sites->binding_spans.value.events,
                                                                (struct u32_u32_pair){node, event});
    if (!span)
        return (struct slice_syntax_span_pair_option){};
    return (struct slice_syntax_span_pair_option){true, {sources_sources_path(self->sources, *span), *span}};
}

// map.rs:740-763
struct slice_syntax_span_pair_option source_map_admission_source(const struct source_map *self,
                                                                 const struct plan *plan,
                                                                 struct admission_site site) {
    uint32_t node = 0;
    struct slice_syntax_span_pair_option source = {};
    switch (site.kind) {
    case ADMISSION_SITE_NODE_BINDING: {
        struct bindings_row b = plan_binding(plan, site.node_binding.second);
        node = site.node_binding.first;
        source = source_map_binding_source(self, node, b.kind, b.id);
        break;
    }
    case ADMISSION_SITE_HANDLER:
        node = site.handler.first;
        source = source_map_handler_source(self, node, plan_handler(plan, site.handler.second)->event);
        break;
    case ADMISSION_SITE_NODE:
        node = site.node;
        break;
    case ADMISSION_SITE_RESOURCE:
        return source_map_resource_source(self, site.resource);
    case ADMISSION_SITE_BINDING:
    case ADMISSION_SITE_MODULE_SOURCE:
    case ADMISSION_SITE_SEND:
        return (struct slice_syntax_span_pair_option){};
    }
    if (source.some)
        return source;
    struct slice_syntax_span_syntax_span_pair_pair_option declaring = source_map_node(self, node);
    if (!declaring.some)
        return (struct slice_syntax_span_pair_option){};
    return (struct slice_syntax_span_pair_option){true,
                                                  {declaring.value.first, declaring.value.second.first}};
}

// map.rs:819-827
const struct sites_origin *source_map_style_origin(const struct source_map *self, size_t node,
                                                   enum generated_style_id row) {
    if (node >= self->sites->nodes.count)
        return nullptr;
    EACH (pair, self->sites->nodes.at[node].rows)
        if (pair->first == row)
            return &pair->second;
    return nullptr;
}

// map.rs:829-833
const struct sites_written *source_map_authored_style(const struct source_map *self,
                                                      const struct sites_origin *origin) {
    const struct sites_written *written = sites_origin_written(origin);
    struct u32_size_list_map lines = {};
    return written && source_map_written_there(self, &lines, written) ? written : nullptr;
}

// map.rs:872-875
struct slice_syntax_span_pair_option source_map_resource_source(const struct source_map *self, uint32_t id) {
    if (id >= self->sites->resources.count)
        return (struct slice_syntax_span_pair_option){};
    struct syntax_span span = self->sites->resources.at[id].span;
    return (struct slice_syntax_span_pair_option){true, {sources_sources_path(self->sources, span), span}};
}

// map.rs:1226-1233
bool map_public_path(struct slice path) {
    struct slice rest;
    if (!slice_strip_prefix(path, TEXT("exact:"), &rest))
        rest = path;
    if (!rest.length)
        return false;
    for (uint32_t i = 0; i < rest.length; i++)
        if (rest.at[i] == '\\' || rest.at[i] == ':' || rest.at[i] == '\0')
            return false;
    uint32_t start = 0;
    for (uint32_t i = 0; i <= rest.length; i++) {
        if (i < rest.length && rest.at[i] != '/')
            continue;
        struct slice segment = {rest.at + start, i - start};
        if (!segment.length || slice_is(segment, ".") || slice_is(segment, "..") || slice_is(segment, "~"))
            return false;
        start = i + 1;
    }
    return true;
}
