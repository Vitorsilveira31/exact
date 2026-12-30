// android/hybrid/src/jni.rs and measure.rs
#ifndef EXACT_ANDROID_HYBRID_TEXT_H
#define EXACT_ANDROID_HYBRID_TEXT_H
#include <jni.h>
#include "../core-engine/core-engine.h"

#if EXACT_MATERIAL_TYPE
typedef jintArray hybrid_window_font;
#else
typedef jfloat hybrid_window_font;
#endif

struct hybrid_font_sample {
    float points;
#if EXACT_MATERIAL_TYPE
    struct body_font_option material;
#endif
};

bool hybrid_font_read(JNIEnv *env, hybrid_window_font value, struct hybrid_font_sample *sample);
void hybrid_font_stage(struct core_engine_core_engine *engine, const struct hybrid_font_sample *sample);

struct styled_platform *hybrid_text_create(JNIEnv *env, jobject measurer);
void hybrid_text_destroy(JNIEnv *env, struct styled_platform *platform);
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
struct hybrid_session;
struct hybrid_patch;
bool hybrid_tier2_install(JNIEnv *env, struct core_engine_core_engine *engine,
                          struct styled_platform *platform);
void hybrid_encode_glyphs(struct hybrid_session *session, const struct scene_revision *revision,
                          const struct hybrid_patch *patch);
#endif
#endif
