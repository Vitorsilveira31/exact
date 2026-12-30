#ifndef EXACT_ANDROID_HYBRID_WALL_CLOCK_H
#define EXACT_ANDROID_HYBRID_WALL_CLOCK_H

#include <jni.h>
#include "../core-engine/core-engine.h"

struct hybrid_session;

struct hybrid_wall_sample {
    double epoch_ms, utc_offset_minutes;
    struct slice time_zone, locale, format_locale;
    bool installed_version;
    struct slice version, build;
};

bool hybrid_wall_read(JNIEnv *env, struct hybrid_wall_sample *sample, jstring zone, jstring locale,
                      jstring format_locale);
void hybrid_wall_start(struct hybrid_session *s, const struct hybrid_wall_sample *sample);

#endif
