// android/hybrid/src/measure.rs, jni_measure.rs and jni.rs
#include "hybrid.h"
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
#include "hybrid-text-tier2.h"
#endif

#if EXACT_MATERIAL_TYPE
static bool invalid_font(JNIEnv *env, struct slice message) {
    hybrid_refuse(env, message);
    return false;
}
#endif

bool hybrid_font_read(JNIEnv *env, hybrid_window_font value, struct hybrid_font_sample *sample) {
#if EXACT_MATERIAL_TYPE
    struct f32_x11 dp;
    jint bits[sizeof dp.at / sizeof dp.at[0]];
    const jsize count = sizeof bits / sizeof bits[0];
    if (!value)
        return invalid_font(env, format("material-sp.null: expected {} words", count));
    jsize length = (*env)->GetArrayLength(env, value);
    if ((*env)->ExceptionCheck(env))
        return false;
    if (length != count)
        return invalid_font(env, format("material-sp.length: expected {} words, got {}", count, length));
    (*env)->GetIntArrayRegion(env, value, 0, count, bits);
    if ((*env)->ExceptionCheck(env))
        return false;
    memcpy(dp.at, bits, sizeof bits);
    sample->material = body_font_material(dp);
    if (!sample->material.some)
        return invalid_font(env, TEXT("supply positive Material sizes in ascending order"));
    sample->points = body_font_points(sample->material.value);
#else
    (void)env;
    sample->points = value;
#endif
    return true;
}

void hybrid_font_stage(struct core_engine_core_engine *engine, const struct hybrid_font_sample *sample) {
#if EXACT_MATERIAL_TYPE
    if (!engine->session.some && sample)
        engine->window.body = sample->material.value;
    else
        engine->window.next_font = sample ? sample->material : (struct body_font_option){};
#else
    (void)engine;
    (void)sample;
#endif
}

enum { MEASURE_CACHE_CAP = 4096, RECENT = MEASURE_CACHE_CAP / 4 };

// Width needs its sign bit. The narrowest word and the narrowest letter have different offers.
struct measure_key {
    struct slice text;
#if ANDROID_INLINE_TEXT
    struct slice runs;
#endif
    uint32_t size, line, spacing, width, limit;
    uint16_t weight, family;
    bool italic, tabular;
};

struct measure_entry {
    struct measure_key key;
    struct scene_metrics metrics;
    uint64_t hash, used;
};

LIST(measure_entries, struct measure_entry);

struct hybrid_text {
    JavaVM *vm;
    jobject measurer;
    jmethodID method;
    jfloatArray output;
    struct hash_index index;
    struct measure_entries entries;
    uint64_t clock, last_hit;
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
    struct android_shaper_bridge bridge;
#endif
};

#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
bool hybrid_tier2_install(JNIEnv *env, struct core_engine_core_engine *engine,
                          struct styled_platform *platform) {
    struct hybrid_text *owner = platform->self;
    if (!android_bind_shaper(env, owner->vm, owner->measurer, &owner->bridge))
        return false;
    android_install_shaper(engine, &owner->bridge);
    return true;
}
#endif

struct measure_probe {
    struct hybrid_text *owner;
    const struct measure_key *key;
};

static uint64_t measure_hash(const struct measure_key *key) {
    uint64_t hash = slice_hash(key->text);
#if ANDROID_INLINE_TEXT
    hash = hash_add(hash, slice_hash(key->runs));
#endif
    hash = hash_add(hash, (uint64_t)key->size << 32 | key->width);
    hash = hash_add(hash, (uint64_t)key->line << 32 | key->spacing);
    hash = hash_add(hash, (uint64_t)key->family << 16 | key->weight);
    return hash_add(hash, (uint64_t)key->limit << 2 | key->italic << 1 | key->tabular);
}

static bool same_measure(void *context, uint32_t index) {
    const struct measure_probe *probe = context;
    const struct measure_key *a = probe->key;
    const struct measure_key *b = &probe->owner->entries.at[index].key;
    return a->size == b->size && a->line == b->line && a->spacing == b->spacing
           && a->width == b->width && a->limit == b->limit && a->weight == b->weight
           && a->family == b->family && a->italic == b->italic && a->tabular == b->tabular
#if ANDROID_INLINE_TEXT
           && slice_equal(a->runs, b->runs)
#endif
           && slice_equal(a->text, b->text);
}

static void keep_recent(struct hybrid_text *owner) {
    uint32_t old = owner->entries.count;
    if (owner->clock - owner->last_hit <= RECENT)
        RETAIN(entry, &owner->entries, owner->clock - entry->used <= RECENT);
    else
        owner->entries.count = 0;
    uint32_t kept = owner->entries.count;
    // The collector sees the spare capacity too.
    memset(owner->entries.at + kept, 0, (old - kept) * sizeof *owner->entries.at);
    memset(owner->index.at, 0, owner->index.room * sizeof *owner->index.at);
    owner->index.count = 0;
    for (uint32_t i = 0; i < kept; i++)
        hash_index_add(&owner->index, owner->entries.at[i].hash, i);
}

#if ANDROID_INLINE_TEXT
// The engine may retain languages even when this host reads the shorter run record.
#ifndef ANDROID_TEXT_LANGUAGE
#define ANDROID_TEXT_LANGUAGE (EXACT_TEXT_LANGUAGE || !EXACT_NATIVE)
#endif
static void add_run(struct builder *runs, uint32_t end, const struct schema_text_text_style *style) {
    // The UTF-16 end offset and style fields are little-endian on Android.
    put(runs, (struct slice){(const char *)&end, sizeof end});
    put(runs, (struct slice){(const char *)&style->font_size, sizeof style->font_size});
    put(runs, (struct slice){(const char *)&style->font_weight, sizeof style->font_weight});
    put(runs, (struct slice){(const char *)&style->font_family, sizeof style->font_family});
    put_byte(runs, style->font_style);
    put_byte(runs, style->font_variant_numeric & 1);
    put(runs, (struct slice){(const char *)&style->letter_spacing, sizeof style->letter_spacing});
#if ANDROID_TEXT_LANGUAGE
    put(runs, (struct slice){(const char *)style->language.value.at, sizeof style->language.value.at});
#endif
}
#endif

static struct measure_key measure_key_for(const struct text_measure_request *request, float width,
                                          uint32_t limit) {
    const struct text_run *first = FIRST(request->runs);
    const struct schema_text_text_style *style = first ? &first->style : &request->paragraph.strut;
    struct slice text = first ? first->text : TEXT("");
#if ANDROID_INLINE_TEXT
    struct builder runs = {};
    if (request->runs.count > 1 || (EXACT_INLINE_ATOMS && slice_starts(text, TEXT("\xef\xbf\xbc")))) {
        struct builder combined = {};
        uint32_t end = 0;
        EACH (run, request->runs) {
            put(&combined, run->text);
            end += utf16_length(run->text);
            add_run(&runs, end, &run->style);
        }
        text = built(&combined);
        style = &request->paragraph.strut;
    }
#if ANDROID_TEXT_LANGUAGE
    if (!runs.length && style->language.value.at[0])
        put(&runs, (struct slice){(const char *)style->language.value.at, sizeof style->language.value.at});
#endif
#endif
    if (limit == 1 && (slice_contains(text, TEXT("\n")) || slice_contains(text, TEXT("\r")))) {
        char *flat = copied(text.at, text.length);
        for (uint32_t i = 0; i < text.length; i++)
            if (flat[i] == '\n' || flat[i] == '\r')
                flat[i] = ' ';
        text.at = flat;
    }
#if EXACT_TEXT_BOX || !EXACT_NATIVE
    if (text_box_trim_end(request->paragraph.text_box_trim)
        && text_box_edge_under(request->paragraph.text_box_edge) == UNDER_EDGE_ALPHABETIC)
        limit |= 1u << 31;
#endif
    return (struct measure_key){
        .text = text,
#if ANDROID_INLINE_TEXT
        .runs = built(&runs),
#endif
        .size = float_bits(style->font_size),
        .line = float_bits(style->line_height.some ? style->line_height.value : 0.f),
        .spacing = float_bits(style->letter_spacing),
        .width = float_bits(width),
        .limit = limit,
        .weight = style->font_weight,
        .family = style->font_family,
        .italic = style->font_style != 0,
        .tabular = (style->font_variant_numeric & 1) != 0,
    };
}

static struct scene_metrics jni_measure(struct hybrid_text *owner, const struct measure_key *key) {
    float size = bits_float(key->size);
    struct scene_metrics metrics = {0.f, size * 1.25f, size};
    JavaVM *vm = owner->vm;
    JNIEnv *env = nullptr;
    bool attach = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK;
    if (attach && (*vm)->AttachCurrentThread(vm, &env, nullptr) != JNI_OK)
        return metrics;
    jstring text = nullptr;
#if ANDROID_INLINE_TEXT
    jbyteArray runs = nullptr;
    if (key->runs.length) {
        runs = hybrid_bytes(env, (struct u8_list){(uint8_t *)key->runs.at, key->runs.length, 0});
        if (!runs || (*env)->ExceptionCheck(env))
            goto done;
    }
#endif
    text = hybrid_string(env, key->text);
    if (!text || (*env)->ExceptionCheck(env))
        goto done;
    jvalue args[] = {
        {.l = text}, {.f = size}, {.i = key->weight}, {.i = key->family}, {.z = key->italic},
        {.f = bits_float(key->line)}, {.f = bits_float(key->spacing)}, {.z = key->tabular},
        {.f = bits_float(key->width)}, {.i = (jint)key->limit}, {.l = owner->output},
#if ANDROID_INLINE_TEXT
        {.l = runs},
#endif
    };
    (*env)->CallVoidMethodA(env, owner->measurer, owner->method, args);
    // A throwing callback left no result to read (LLP 1247.000 D4).
    if (!(*env)->ExceptionCheck(env)) {
        jfloat out[3];
        (*env)->GetFloatArrayRegion(env, owner->output, 0, 3, out);
        if (!(*env)->ExceptionCheck(env))
            metrics = (struct scene_metrics){out[0], out[1], out[2]};
    }
done:
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    if (text)
        (*env)->DeleteLocalRef(env, text);
#if ANDROID_INLINE_TEXT
    if (runs)
        (*env)->DeleteLocalRef(env, runs);
#endif
    if (attach)
        (*vm)->DetachCurrentThread(vm);
    return metrics;
}

static struct scene_metrics cached(struct hybrid_text *owner, const struct text_measure_request *request,
                                   float width, uint32_t limit) {
    struct measure_key key = measure_key_for(request, width, limit);
    struct measure_probe probe = {owner, &key};
    uint64_t hash = measure_hash(&key);
    uint64_t now = ++owner->clock;
    uint32_t index = hash_index_find(owner->index, hash, same_measure, &probe);
    if (index != NONE) {
        owner->last_hit = now;
        owner->entries.at[index].used = now;
        return owner->entries.at[index].metrics;
    }
    struct scene_metrics metrics = jni_measure(owner, &key);
    if (owner->entries.count >= MEASURE_CACHE_CAP)
        keep_recent(owner);
    // A nested measurement during the callback may have populated this key.
    if (owner->clock != now) {
        index = hash_index_find(owner->index, hash, same_measure, &probe);
        if (index != NONE) {
            owner->entries.at[index].metrics = metrics;
            owner->entries.at[index].used = owner->clock;
            return metrics;
        }
    }
    key.text = slice_copy(key.text);
    hash_index_add(&owner->index, hash, owner->entries.count);
    PUSH(&owner->entries, (struct measure_entry){key, metrics, hash, owner->clock});
    return metrics;
}

static struct scene_metrics measure(void *context, const struct text_measure_request *request) {
    const struct paragraph *p = &request->paragraph;
    bool nowrap = p->white_space == WHITE_SPACE_NOWRAP;
    uint32_t limit = nowrap ? 1 : min_u32(p->line_clamp, INT32_MAX);
    if (request->width.kind == AXIS_OFFER_MIN_CONTENT && !nowrap && p->white_space != WHITE_SPACE_PRE)
        return cached(context, request, p->overflow_wrap == OVERFLOW_WRAP_ANYWHERE ? 0.f : -0.f, 0);
    if (request->width.kind != AXIS_OFFER_DEFINITE)
        return cached(context, request, INFINITY, limit);
    float width = request->width.definite;
    if (limit != 1)
        return cached(context, request, width, limit);
    struct scene_metrics line = cached(context, request, INFINITY, 1);
    line.width = fminf(line.width, fmaxf(width, 0.f));
    return line;
}

void hybrid_text_destroy(JNIEnv *env, struct styled_platform *platform) {
    if (!platform)
        return;
    struct hybrid_text *owner = platform->self;
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
    if (owner->bridge.shaper)
        (*env)->DeleteGlobalRef(env, owner->bridge.shaper);
#endif
    if (owner->measurer)
        (*env)->DeleteGlobalRef(env, owner->measurer);
    if (owner->output)
        (*env)->DeleteGlobalRef(env, owner->output);
}

struct styled_platform *hybrid_text_create(JNIEnv *env, jobject measurer) {
    struct hybrid_text *owner = NEW(struct hybrid_text);
    if (!measurer || (*env)->GetJavaVM(env, &owner->vm) != JNI_OK || !owner->vm)
        return nullptr;
    jclass cls = (*env)->GetObjectClass(env, measurer);
    if (!cls)
        return nullptr;
#if ANDROID_INLINE_TEXT
    owner->method = (*env)->GetMethodID(env, cls, "measureRuns", "(Ljava/lang/String;FIIZFFZFI[F[B)V");
#else
    owner->method = (*env)->GetMethodID(env, cls, "measure", "(Ljava/lang/String;FIIZFFZFI[F)V");
#endif
    (*env)->DeleteLocalRef(env, cls);
    if (!owner->method)
        return nullptr;
    jfloatArray output = (*env)->NewFloatArray(env, 3);
    if (!output)
        return nullptr;
    owner->measurer = (*env)->NewGlobalRef(env, measurer);
    if (owner->measurer)
        owner->output = (*env)->NewGlobalRef(env, output);
    (*env)->DeleteLocalRef(env, output);
    if (!owner->output) {
        if (owner->measurer)
            (*env)->DeleteGlobalRef(env, owner->measurer);
        return nullptr;
    }
    return BOX((struct styled_platform){owner, measure, measure, measure, measure});
}
