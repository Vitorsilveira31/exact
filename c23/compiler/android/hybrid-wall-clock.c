// android/hybrid/src/wall_clock.rs and jni/wall_clock.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_WALL_CLOCK
#include "hybrid.h"
#include "hybrid-wall-clock.h"
#include <stdlib.h>

bool hybrid_wall_read(JNIEnv *env, struct hybrid_wall_sample *sample, jstring zone, jstring locale,
                      jstring format_locale) {
    return hybrid_read_string(env, zone, &sample->time_zone)
           && hybrid_read_string(env, locale, &sample->locale)
           && hybrid_read_string(env, format_locale, &sample->format_locale);
}

static bool valid_zone(struct slice zone) {
    if (!zone.length || zone.length > 64)
        return false;
    for (uint32_t i = 0; i < zone.length; i++) {
        char c = zone.at[i];
        if (!is_ascii_alphanumeric(c) && c != '/' && c != '_' && c != '+' && c != '-')
            return false;
    }
    return true;
}

static struct slice normalize_locale(struct slice tag) {
    struct slice base, suffix;
    if (slice_split_once(tag, TEXT("@"), &base, &suffix))
        tag = base;
    if (tag.length < 2 || tag.length > 64 || slice_is_ignore_case(tag, "und")
        || slice_is_ignore_case(tag, "posix"))
        return TEXT("");
    bool language = true;
    uint32_t length = 0;
    for (uint32_t i = 0; i < tag.length; i++) {
        char c = tag.at[i];
        if (c == '-' || c == '_') {
            if (length < (language ? 2u : 1u))
                return TEXT("");
            language = false;
            length = 0;
        } else if (++length > 8 || !(language ? is_ascii_letter(c) : is_ascii_alphanumeric(c))) {
            return TEXT("");
        }
    }
    return length ? slice_replace(tag, TEXT("_"), TEXT("-")) : TEXT("");
}

static void apply_sample(const struct hybrid_wall_sample *sample, struct host_facts *facts,
                         double elapsed_ms) {
    if (sample->epoch_ms >= 0 && sample->epoch_ms <= 9007199254740991.) {
        double elapsed = isfinite(elapsed_ms) && elapsed_ms >= 0 ? elapsed_ms : 0;
        double epoch = fmax(0, sample->epoch_ms - elapsed);
        // Ignore sampling jitter across lifecycle transitions.
        if (fabs(epoch - facts->epoch_at_zero) >= 100 || (!facts->epoch_at_zero && epoch > 0))
            facts->epoch_at_zero = epoch;
    }
    if (fabs(sample->utc_offset_minutes) <= 18 * 60)
        facts->utc_offset = sample->utc_offset_minutes == 0 ? 0 : sample->utc_offset_minutes;
    if (valid_zone(sample->time_zone))
        facts->time_zone = sample->time_zone;
    struct slice display = sample->locale;
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    struct slice first, rest;
    struct slice_list languages = {};
    if (slice_split_once(display, TEXT(","), &first, &rest)) {
        EACH (part, slice_split(display, TEXT(","))) {
            struct slice tag = normalize_locale(*part);
            if (tag.length && (!languages.count || !slice_equal(languages.at[languages.count - 1], tag)))
                PUSH(&languages, tag);
        }
        display = first;
    }
    facts->preferred_languages = languages;
#endif
    struct slice locale = normalize_locale(display);
    if (locale.length) {
        facts->locale = locale;
        facts->resolved_locale = locale;
    }
    struct slice format = normalize_locale(sample->format_locale);
    if (format.length || locale.length)
        facts->format_locale = format.length ? format : locale;
}

static void copy_sample(struct host_facts *dst, const struct host_facts *src) {
    dst->epoch_at_zero = src->epoch_at_zero;
    dst->utc_offset = src->utc_offset;
    dst->time_zone = src->time_zone;
    dst->locale = src->locale;
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    dst->preferred_languages = src->preferred_languages;
#endif
    dst->format_locale = src->format_locale;
    dst->resolved_locale = src->resolved_locale;
}

static bool follows_clock(const struct plan *plan) {
    return time_reads_wall_clock(plan) || queries_shows_time(plan);
}

struct launch_sample {
    const struct hybrid_wall_sample *sample;
    struct host_facts *saved;
    bool clock, version;
};

static void launch(void *context, struct host_facts *facts) {
    const struct launch_sample *start = context;
    if (start->clock) {
        apply_sample(start->sample, facts, 0);
        copy_sample(start->saved, facts);
        facts->seed = arc4random();
    }
    if (start->version && start->sample->installed_version) {
        facts->delivery.version = start->sample->version;
        facts->delivery.build_number = start->sample->build;
    }
}

void hybrid_wall_start(struct hybrid_session *s, const struct hybrid_wall_sample *sample) {
    s->wall_clock = host_facts_default();
    if (!sample)
        return;
    const struct plan *plan = core_engine_core_engine_plan(s->engine);
    struct launch_sample start = {sample, &s->wall_clock, follows_clock(plan),
                                  host_facts_reads_bundle_version(plan)};
    if (start.clock || start.version)
        core_engine_core_engine_update_host_facts(s->engine, launch, &start);
}

static bool refresh(void *context, struct host_facts *facts, struct slice *) {
    copy_sample(facts, context);
    return true;
}

JNIEXPORT jboolean JNICALL Java_exact_android_WallClockNative_refresh(JNIEnv *env, jclass, jlong handle,
                                                                      jlong now_ms, jdouble epoch_ms,
                                                                      jdouble utc_offset, jstring zone,
                                                                      jstring locale, jstring format_locale) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || !follows_clock(core_engine_core_engine_plan(s->engine)))
        return false;
    struct hybrid_wall_sample sample = {.epoch_ms = epoch_ms, .utc_offset_minutes = utc_offset};
    if (!hybrid_wall_read(env, &sample, zone, locale, format_locale))
        return false;
    struct host_facts candidate = s->wall_clock;
    apply_sample(&sample, &candidate, hybrid_elapsed_ms(s));
    if (host_facts_equal(&candidate, &s->wall_clock))
        return false;
    bool changed = false;
    struct slice error = {};
    if (!core_engine_core_engine_try_update_host_facts(s->engine, refresh, &candidate, &changed, &error))
        return false;
    s->wall_clock = candidate;
    if (changed)
        hybrid_pump_loader(s, now_ms < 0 ? 0 : (uint64_t)now_ms);
    return changed;
}
#endif
