#ifndef EXACT_APPLE_TIER2_TEXT_H
#define EXACT_APPLE_TIER2_TEXT_H
// MacTypes declares a legacy integer called wide, also the name of a style lookup.
#define wide AppleLegacyWide
#include <CoreText/CoreText.h>
#undef wide
#include "session-product.h"
#include "../base/host.h"
#include "../core-layout/core-layout.h"

struct ct_face {
    struct slice name;
    CTFontRef font;
    uint64_t *ascii;
};
LIST(ct_faces, struct ct_face);

struct ct_language {
    struct slice tag;
    CFStringRef value;
};
LIST(ct_languages, struct ct_language);
MAP(ct_sizes, struct font_instance, CTFontRef, font_instance_order);
MAP(ct_font_ids, uint64_t, struct font_instance, u64_order);

struct ct_instances {
    struct ct_sizes sized;
    struct ct_font_ids known;
    struct font_instance_font_metrics_map metrics;
    struct u64_u32_map resolved;
    struct ct_run_cache *runs;
};

struct ct_fonts {
    const struct plan *plan;
    struct ct_faces faces;
    struct ct_languages languages;
    struct u32_u32_map system;
    struct slice_u32_map files;
    struct u64_u32_map variations;
    struct ct_instances *instances;
};

struct ct_fonts *tier2_fonts_create(const struct plan *plan);
void tier2_fonts_reset(struct ct_fonts *fonts);
struct font_instance tier2_resolve(struct ct_fonts *fonts, struct font_instance base, float size, uint16_t weight);
struct font_instance tier2_intern(struct ct_fonts *fonts, CTFontRef font);
CTFontRef tier2_font(struct ct_fonts *fonts, struct font_instance id);
struct font_metrics tier2_metrics(void *context, struct font_instance font);
struct lang tier2_language(void *context, struct slice tag);
CFStringRef tier2_language_tag(struct ct_fonts *fonts, struct lang lang);
struct shaper *tier2_shaper_create(struct ct_fonts *fonts);
#endif
