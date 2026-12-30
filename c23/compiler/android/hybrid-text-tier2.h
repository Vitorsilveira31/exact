#ifndef EXACT_ANDROID_HYBRID_TEXT_TIER2_H
#define EXACT_ANDROID_HYBRID_TEXT_TIER2_H
#include "hybrid.h"
#include "../core-layout/core-layout.h"

struct android_shaper_bridge {
    JavaVM *vm;
    jobject shaper;
    jmethodID shape, metrics, words;
    struct slice version;
};
struct android_host_glyph {
    struct glyph glyph;
    struct slice face;
    uint32_t unit;
};
LIST(android_host_glyphs, struct android_host_glyph);

bool android_bind_shaper(JNIEnv *env, JavaVM *vm, jobject measurer, struct android_shaper_bridge *bridge);
struct android_host_glyphs android_shape_run(struct android_shaper_bridge *bridge, struct slice context,
                                            uint32_t start, uint32_t length, struct slice face, float size,
                                            uint16_t weight, bool rtl, struct slice tag);
struct font_metrics android_font_metrics(struct android_shaper_bridge *bridge, struct slice face,
                                         float size, uint16_t weight);
struct segmentation_option android_word_boundaries(struct android_shaper_bridge *bridge, struct slice text,
                                                     struct slice tag);
void android_install_shaper(struct core_engine_core_engine *engine, struct android_shaper_bridge *bridge);
#endif
