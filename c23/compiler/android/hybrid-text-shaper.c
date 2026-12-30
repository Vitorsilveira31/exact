// text/android/src/lib.rs and android/hybrid/src/tier2_text.rs
#include "../base/flags.h"
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
#include "hybrid-text-tier2.h"
#include "hybrid-delta-wire.h"
#include "../text-tables/text-tables.h"

struct android_face {
    struct slice key;
    uint16_t weight;
    // A chosen font file retains the family and weight that opened it.
    uint32_t requested;
};
LIST(android_faces, struct android_face);

struct shape_key {
    struct slice text;
    struct font_instance font;
    uint32_t language, features;
    uint8_t level;
};
struct cached_shape {
    struct shape_key key;
    struct shaped_run run;
};
LIST(cached_shapes, struct cached_shape);
struct run_cache {
    struct hash_index index;
    struct cached_shapes entries;
};
struct shaper_caches {
    struct run_cache characters, words;
    struct font_instance_font_metrics_map metrics;
    struct cached_shape windows[4];
    uint32_t count;
};
struct android_shaper {
    struct android_shaper_bridge *bridge;
    struct android_faces faces;
    struct slice_list languages;
    struct u32_slice_map stacks;
    struct shaper_caches cache;
    uint64_t revision;
    uint32_t sent_faces;
};

static struct slice font_name(enum stack_member_kind kind) {
    switch (kind) {
    case STACK_MEMBER_KIND_UI_SERIF:
    case STACK_MEMBER_KIND_SERIF:
        return TEXT("serif");
    case STACK_MEMBER_KIND_UI_MONOSPACE:
    case STACK_MEMBER_KIND_MONOSPACE:
        return TEXT("monospace");
    default:
        return TEXT("sans-serif");
    }
}

static void register_stacks(struct android_shaper *host, const struct plan *plan) {
    for (uint32_t i = 8; i < plan->stacks.count; i++) {
        struct stack_members_range members = plan->stacks.at[i].members;
        struct builder names = {};
        bool stack = false;
        for (uint32_t j = 0; j < members.len; j++) {
            const struct stack_members_row *m = plan_stack_member(plan, members.start + j);
            struct slice name;
            if (m->kind == STACK_MEMBER_KIND_FAMILY) {
                if (!m->family.some)
                    continue;
                name = plan_str(plan, plan_familie(plan, m->family.value)->name);
                if (!name.length)
                    continue;
                stack = true;
            } else {
                name = font_name(m->kind);
            }
            if (names.length) {
                put_byte(&names, '|');
                stack = true;
            }
            put(&names, name);
        }
        if (names.length)
            u32_slice_map_put(&host->stacks, i, stack ? format("stack:{}", built(&names)) : built(&names));
    }
}

static uint32_t intern(struct android_shaper *host, struct slice key, uint16_t weight, uint32_t requested) {
    for (uint32_t i = 0; i < host->faces.count; i++) {
        const struct android_face *face = &host->faces.at[i];
        if (face->requested == requested && face->weight == weight && slice_equal(face->key, key))
            return i;
    }
    uint32_t index = host->faces.count;
    PUSH(&host->faces, (struct android_face){slice_copy(key), weight, requested});
    return index;
}

static uint32_t requested_face(const struct android_shaper *host, struct font_instance font) {
    if (font.first >= host->faces.count)
        return 0;
    uint32_t requested = host->faces.at[font.first].requested;
    return requested == NONE ? font.first : requested;
}

static struct font_instance chosen(struct android_shaper *host, struct font_instance font, struct slice key) {
    if (!key.length)
        return font;
    uint32_t asked = requested_face(host, font);
    struct android_face face = host->faces.at[asked];
    uint32_t index = slice_equal(key, face.key) ? asked : intern(host, key, face.weight, asked);
    return (struct font_instance){index, font.second};
}

static struct font_instance resolve(struct android_shaper *host, struct font_instance base,
                                     float size, uint16_t weight) {
    uint32_t generic = font_instance_generic(0, false).first;
    uint32_t custom = font_instance_custom_stack(0, false).first;
    bool italic = false;
    struct slice name = TEXT("sans-serif");
    weight = min_u32(900, max_u32(100, weight));
    if (base.first >= generic) {
        uint8_t family = (base.first - generic) & 7;
        italic = (base.first & 8) != 0;
        if (family == 1)
            name = TEXT("serif");
        else if (family == 2)
            name = TEXT("monospace");
    } else if (base.first >= custom && base.first <= font_instance_custom_stack(UINT16_MAX, true).first) {
        uint32_t stack = base.first - custom;
        italic = (stack & 0x10000) != 0;
        const struct slice *registered = u32_slice_map_get(host->stacks, stack & UINT16_MAX);
        if (registered)
            name = *registered;
    } else if (base.first || weight == 400) {
        return font_instance_at_size(base, size);
    }
    if (slice_starts(name, TEXT("stack:"))) {
        if (weight != 400)
            name = format("{}:w{}", name, weight);
    } else if (weight >= 600)
        name = format("{}:bold", name);
    if (italic)
        name = format("{}:italic", name);
    return (struct font_instance){intern(host, name, weight, NONE), float_bits(size)};
}

static struct lang language(void *context, struct slice tag) {
    struct android_shaper *host = context;
    if (!tag.length)
        return (struct lang){};
    for (uint32_t i = 0; i < host->languages.count; i++)
        if (slice_equal(host->languages.at[i], tag))
            return (struct lang){i + 1};
    PUSH(&host->languages, slice_copy(tag));
    return (struct lang){host->languages.count};
}

static struct slice language_tag(struct android_shaper *host, struct lang lang) {
    uint32_t index = lang.value - 1;
    return index < host->languages.count ? host->languages.at[index] : TEXT("");
}

static struct font_metrics metrics(void *context, struct font_instance font) {
    struct android_shaper *host = context;
    float size = font_instance_size(font);
    font = resolve(host, font, size, 400);
    struct font_metrics *cached = font_instance_font_metrics_map_get(host->cache.metrics, font);
    if (cached)
        return *cached;
    struct android_face face = host->faces.at[requested_face(host, font)];
    struct font_metrics value = android_font_metrics(host->bridge, face.key, size, face.weight);
    font_instance_font_metrics_map_put(&host->cache.metrics, font, value);
    return value;
}

static struct segmentation_option boundaries(void *context, struct slice text, struct lang lang) {
    struct android_shaper *host = context;
    return android_word_boundaries(host->bridge, text, language_tag(host, lang));
}

static struct android_host_glyphs shape_host(struct android_shaper *host, struct slice text,
                                             struct size_range target, struct font_instance font,
                                             struct lang lang, bool rtl) {
    struct android_face face = host->faces.at[requested_face(host, font)];
    // Both halves of a surrogate pair point at the scalar's first UTF-8 byte.
    struct u32_list offsets = {};
    uint32_t start = 0, end = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t byte = i;
        if (byte == target.start)
            start = offsets.count;
        uint32_t ch = next_code_point(text, &i);
        PUSH(&offsets, byte);
        if (ch > UINT16_MAX)
            PUSH(&offsets, byte);
        if (i == target.end)
            end = offsets.count;
    }
    struct android_host_glyphs glyphs = android_shape_run(host->bridge, text, start, end - start, face.key,
        font_instance_size(font), face.weight, rtl, language_tag(host, lang));
    EACH (g, glyphs)
        g->glyph.cluster = g->unit < offsets.count ? offsets.at[g->unit] : text.length;
    return glyphs;
}

static struct glyph_list positioned(struct android_host_glyphs host, uint32_t start, bool rtl) {
    struct glyph_list glyphs = {};
    EACH (g, host) {
        struct glyph glyph = g->glyph;
        glyph.cluster += start;
        PUSH(&glyphs, glyph);
    }
    // Reordered marks share the lowest cluster index of their logical span.
    for (uint32_t i = 1; i < glyphs.count; i++) {
        uint32_t current = rtl ? i : glyphs.count - 1 - i;
        uint32_t previous = rtl ? current - 1 : current + 1;
        glyphs.at[current].cluster = min_u32(glyphs.at[current].cluster, glyphs.at[previous].cluster);
    }
    return glyphs;
}

struct shape_probe {
    struct run_cache *cache;
    const struct shape_key *key;
};

static bool matches(const struct shape_key *a, const struct shape_key *b) {
    return a->language == b->language && a->features == b->features && a->level == b->level
           && font_instance_equal(a->font, b->font) && slice_equal(a->text, b->text);
}

static bool matches_probe(void *context, uint32_t index) {
    struct shape_probe *probe = context;
    return matches(probe->key, &probe->cache->entries.at[index].key);
}

static uint64_t key_hash(const struct shape_key *key) {
    uint64_t h = hash_add(slice_hash(key->text), key->level);
    h = hash_add(h, (uint64_t)key->font.first << 32 | key->font.second);
    return hash_add(h, (uint64_t)key->language << 32 | key->features);
}

static struct shaped_run shape(void *context, const struct shape_request *request) {
    struct android_shaper *host = context;
    struct size_range target = request->target, around = request->context;
    struct shaped_run output = {.font = request->font};
    if (target.start >= target.end || !shape_request_is_valid(request))
        return output;
    bool isolated = size_range_equal(target, around);
    bool rtl = (request->level.value & 1) != 0;
    struct slice text = slice_range(request->paragraph, target.start, target.end);
    bool character = isolated && text.length <= 4 && slice_characters(text) == 1;
    bool word = isolated && !character && text.length <= 64 && !slice_contains(text, TEXT(" "));
    struct shape_key key = {text, request->font, request->lang.value, request->features.value,
                            request->level.value};
    struct run_cache *cache = character ? &host->cache.characters : &host->cache.words;
    uint64_t hash = character || word ? key_hash(&key) : 0;
    struct shape_probe probe = {cache, &key};
    uint32_t index = character || word ? hash_index_find(cache->index, hash, matches_probe, &probe) : NONE;
    if (character && index != NONE) {
        output = cache->entries.at[index].run;
        output.glyphs = COPY(output.glyphs);
        EACH (g, output.glyphs)
            g->cluster = target.start;
        return output;
    }
    if (isolated && !rtl && !slice_is(text, " ")) {
        struct shape_key lookup = key;
        lookup.level = 0;
        for (uint32_t i = host->cache.count; i > 0; i--) {
            struct cached_shape *window = &host->cache.windows[i - 1];
            if (window->run.glyphs.count && matches(&window->key, &lookup)) {
                output.glyphs = TAKE(&window->run.glyphs);
                EACH (g, output.glyphs)
                    g->cluster += target.start;
                return output;
            }
        }
    }
    if (word && index != NONE) {
        output = cache->entries.at[index].run;
        output.glyphs = COPY(output.glyphs);
        EACH (g, output.glyphs)
            g->cluster += target.start;
        return output;
    }

    struct slice paragraph = slice_range(request->paragraph, around.start, around.end);
    struct size_range local = {target.start - around.start, target.end - around.start};
    struct font_instance font = resolve(host, request->font, font_instance_size(request->font), 400);
    struct android_host_glyphs glyphs = shape_host(host, paragraph, local, font, request->lang, rtl);
    if (glyphs.count && glyphs.at[0].face.length)
        output.font = chosen(host, font, glyphs.at[0].face);
    output.glyphs = positioned(glyphs, around.start, rtl);
    if (character || (word && font_instance_equal(output.font, request->font))) {
        if (cache->entries.count >= (character ? 2048u : 4096u))
            *cache = (struct run_cache){};
        struct shaped_run template = output;
        template.glyphs = COPY(output.glyphs);
        EACH (g, template.glyphs)
            g->cluster = character || g->cluster < target.start ? 0u : g->cluster - target.start;
        key.text = slice_copy(text);
        hash_index_add(&cache->index, hash, cache->entries.count);
        PUSH(&cache->entries, (struct cached_shape){key, template});
    }
    return output;
}

static int compare_start(const void *left, const void *right) {
    const struct size_range_font_instance_pair *a = left, *b = right;
    return size_order(&a->first.start, &b->first.start);
}

static struct size_range_font_instance_pair_list fallback(void *context, struct slice text,
                                                           const struct style_font_style *style,
                                                           struct lang lang) {
    struct android_shaper *host = context;
    struct size_range_font_instance_pair_list result = {}, pairs = {};
    if (!text.length)
        return result;
    struct font_instance font = resolve(host, style->font, style->size, style->weight);
    struct size_range all = {0, text.length};
    struct android_host_glyphs glyphs = shape_host(host, text, all, font, lang, false);
    if (!glyphs.count) {
        PUSH(&result, (struct size_range_font_instance_pair){all, font});
        return result;
    }
    // A font change on a combining mark or a ZWJ must not split the cluster.
    struct grapheme_state state = {};
    uint32_t *starts = allocate((text.length + 1ull) * sizeof *starts);
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t byte = i;
        if (grapheme_state_advance(&state, next_code_point(text, &i)))
            start = byte;
        starts[byte] = start;
    }
    starts[text.length] = text.length;
    EACH (g, glyphs) {
        uint32_t byte = starts[g->glyph.cluster];
        PUSH(&pairs, (struct size_range_font_instance_pair){{byte, 0}, chosen(host, font, g->face)});
    }
    SORT(&pairs, compare_start);
    for (uint32_t i = 0; i < pairs.count; i++) {
        struct size_range_font_instance_pair pair = pairs.at[i];
        pair.first.start = i == 0 ? 0 : pair.first.start;
        pair.first.end = i + 1 < pairs.count ? pairs.at[i + 1].first.start : text.length;
        if (pair.first.start >= pair.first.end)
            continue;
        struct size_range_font_instance_pair *last = LAST(result);
        if (last && font_instance_equal(last->second, pair.second))
            last->first.end = pair.first.end;
        else
            PUSH(&result, pair);
    }
    if (!result.count)
        PUSH(&result, (struct size_range_font_instance_pair){all, font});
    result.at[0].first.start = 0;
    LAST(result)->first.end = text.length;
    if (result.count == 1 && text.length <= 4096) {
        struct shaper_caches *cache = &host->cache;
        if (cache->count == 4) {
            memmove(cache->windows, cache->windows + 1, 3 * sizeof *cache->windows);
            cache->count--;
        }
        struct font_instance single = result.at[0].second;
        cache->windows[cache->count++] = (struct cached_shape){
            .key = {slice_copy(text), single, lang.value, style->features.value, 0},
            .run = {.glyphs = positioned(glyphs, 0, false), .font = single},
        };
    }
    return result;
}

static struct size_range_font_instance_pair_list fallback_window(void *context, struct slice text,
                                                                  struct size_range target,
                                                                  const struct style_font_style *style,
                                                                  struct lang lang) {
    return fallback(context, slice_range(text, target.start, target.end), style, lang);
}

static struct collect_shapes *collector(void *) {
    return nullptr;
}

static struct shape_paragraph_option_option poll_text(void *, const struct shape_paragraph *) {
    return (struct shape_paragraph_option_option){.some = true};
}

static struct shaped_run_option poll_shape(void *context, const struct shape_request *request) {
    return (struct shaped_run_option){true, shape(context, request)};
}

static size_t window_limit(void *) {
    return SIZE_MAX;
}

static bool local_fallback(void *) {
    return false;
}

static struct shaper_capabilities capabilities(void *) {
    return (struct shaper_capabilities){.range_in_context = true};
}

#if EXACT_CORE_PRODUCT
static bool attach(void *context, struct layout_driver *driver, struct layout_driver **out, struct slice *error) {
    return inline_attach_shaper(driver, context, out, error);
}

static struct closure_8 attachment(void *context) {
    return (struct closure_8){attach, context};
}
#else
static struct layout_driver *factory(void *context) {
    return inline_driver_all_with_inline(context);
}
#endif

void android_install_shaper(struct core_engine_core_engine *engine, struct android_shaper_bridge *bridge) {
    struct android_shaper *host = NEW(struct android_shaper);
    host->bridge = bridge;
    intern(host, TEXT("sans-serif"), 400, NONE);
    register_stacks(host, core_engine_core_engine_plan(engine));
    struct shaper *shaper = BOX((struct shaper){
        .self = host,
        .collector = collector,
        .shape = shape,
        .poll_shape = poll_shape,
        .poll_text = poll_text,
        .metrics = metrics,
        .fallback = fallback,
        .fallback_window_limit = window_limit,
        .fallback_is_edit_local = local_fallback,
        .fallback_window = fallback_window,
        .word_boundaries = boundaries,
        .language = language,
        .capabilities = capabilities,
    });
    struct any handle = {.at = host};
#if EXACT_CORE_PRODUCT
    core_engine_core_engine_set_tier2_shaper_attach(engine, attachment, shaper, handle);
#else
    core_engine_core_engine_set_tier2_layout_factory(engine, factory, shaper, handle);
#endif
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_invalidateTier2Env(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *session = hybrid_get(handle);
    if (!session)
        return 0;
    struct android_shaper *host = core_engine_core_engine_tier2_host_handle(session->engine).at;
    if (!host)
        return 0;
    host->cache = (struct shaper_caches){};
    core_engine_core_engine_set_layout_env_revision(session->engine, ++host->revision);
    return (jlong)host->revision;
}

static bool add_glyphs(const struct snapshot_snapshot *scene, uint32_t id, struct u32_slice_pair_list *updates) {
    const struct glyph_lines_slice_pair *row = u64_glyph_lines_slice_pair_map_get(scene->sides.glyph_lines, id);
    if (!row || !row->second.length)
        return false;
    PUSH(updates, (struct u32_slice_pair){id, row->second});
    return true;
}

void hybrid_encode_glyphs(struct hybrid_session *session, const struct scene_revision *revision,
                          const struct hybrid_patch *patch) {
    struct android_shaper *host = core_engine_core_engine_tier2_host_handle(session->engine).at;
    const struct snapshot_snapshot *scene = &session->delta.snapshot;
    uint32_t first = host && !patch->whole ? host->sent_faces : 0;
    uint32_t total = host ? host->faces.count : 0;
    struct u32_slice_pair_list updates = {};
    struct u32_list removed = {};
    if (patch->whole || !revision) {
        EACH (id, patch->nodes)
            add_glyphs(scene, *id, &updates);
    } else {
        struct u32_set seen = {};
        EACH (row, revision->glyph_lines)
            if (u32_set_add(&seen, row->node) && !add_glyphs(scene, row->node, &updates))
                PUSH(&removed, row->node);
        EACH (id, patch->nodes) {
            const uint8_t *mask = u32_u8_map_get(patch->masks, *id);
            if (mask && *mask == ALL_FIELDS && u32_set_add(&seen, *id))
                add_glyphs(scene, *id, &updates);
        }
        EACH (row, revision->removals)
            if (row->table == SCENE_TABLE_GLYPH_LINES && !u32_set_has(seen, (uint32_t)row->key))
                PUSH(&removed, (uint32_t)row->key);
    }
    if (first == total && !updates.count && !removed.count)
        return;
    struct u8_list *buf = &session->delta.bytes;
    EXTEND(buf, EXGL_MAGIC);
    wire_word(buf, total - first);
    for (uint32_t i = first; i < total; i++) {
        wire_word(buf, i);
        wire_string(buf, host->faces.at[i].key);
    }
    if (host)
        host->sent_faces = total;
    wire_word(buf, updates.count);
    EACH (row, updates) {
        wire_word(buf, row->first);
        wire_string(buf, row->second);
    }
    wire_ids(buf, removed);
}
#endif
