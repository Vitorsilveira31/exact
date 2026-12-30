#ifndef EXACT_ANDROID_HYBRID_DELTA_WIRE_H
#define EXACT_ANDROID_HYBRID_DELTA_WIRE_H
#include "hybrid.h"

// Shared by the retained scene and the incremental encoder (android/hybrid/src/delta.rs).
enum hybrid_mask {
    GEOMETRY = 1, PAINT = 2, TEXT_STYLE = 4, CLIP = 8, SCROLL = 16,
    CHILDREN = 32, TEXT_STRING = 64, META_STRING = 128, ALL_FIELDS = 255
};
struct hybrid_patch {
    struct u32_list removed, renewed, nodes, gestures, removed_gestures;
    struct u32_u8_map masks;
    struct u32_set motion, gesture_updates;
#if EXACT_ANDROID_DRAG_TIMELINES && EXACT_ANDROID_KEYFRAMES
    struct u32_slice_map followers;
#endif
    bool whole;
};

struct hybrid_extras {
    struct u32_list values;
#if EXACT_MATERIAL_BACKDROP
    struct u32_list backdrops;
#endif
};

#if EXACT_LIST_REVEALS || EXACT_ANDROID_PLACEMENT
struct list_rows_option core_engine_core_engine_list_rows(struct core_engine_core_engine *self, uint32_t node);
#endif

void hybrid_mark(struct hybrid_patch *patch, const struct snapshot_snapshot *scene, uint32_t id,
                 uint8_t mask);
bool hybrid_effective_dark(const struct hybrid_session *s, uint32_t id);
uint32_t hybrid_fallback_fill(const struct scene_sides *sides, uint32_t id, bool dark,
                              const struct button_face *face);
void hybrid_encode(struct hybrid_session *s, const struct scene_revision *revision,
                   struct u32_list renamed, bool whole, struct u32_list moved);
void hybrid_encode_node(struct hybrid_session *s, const struct scene_item *item, uint8_t mask,
                        const struct hybrid_sent *sent, struct hybrid_extras *extras);
void hybrid_encode_gestures(struct hybrid_delta *delta, const struct scene_revision *rev,
                            struct hybrid_patch *patch);
#if EXACT_VIDEO || EXACT_AUDIO || EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
void hybrid_encode_media(struct hybrid_session *s, const struct scene_revision *rev,
                         const struct hybrid_patch *patch);
#endif
#if EXACT_EXIT_MOTION
void hybrid_leaving(struct hybrid_session *s, const struct scene_revision *rev);
void hybrid_encode_leaving(struct hybrid_session *s, bool whole);
#endif
#if EXACT_AUDIO_LEVEL
bool hybrid_sound_renamed(const struct hybrid_session *s);
#endif
#if EXACT_VECTORS || EXACT_TRANSFORMS || EXACT_GRADIENTS || EXACT_INLINE_ATOMS || EXACT_FIELD_DECORATIONS
void hybrid_encode_art(struct hybrid_session *s, const struct scene_revision *rev,
                       const struct hybrid_patch *patch);
#endif
struct slice hybrid_symbol_image(struct slice name);
bool hybrid_covered(const struct hybrid_session *s, uint32_t id);
#if EXACT_NATIVE_VIEWS
struct slice hybrid_native_payload(const struct snapshot_snapshot *scene, uint32_t id);
void hybrid_native_paths(struct hybrid_session *s, const struct scene_revision *rev, struct hybrid_patch *patch);
// The APK verifier identifies the EXNV encoder by its symbol in the unstripped ELF.
void hybrid_encode_native_views(struct hybrid_session *s, const struct scene_revision *rev,
                                const struct hybrid_patch *patch)
    __asm__("exact_android::native_views::encode_native_views_tail");
#endif
#if EXACT_ANDROID_FRAMES
void hybrid_encode_frames(struct hybrid_session *s, const struct hybrid_patch *patch);
#endif
#if EXACT_BACK_FENCE
void hybrid_snapshot_entries(struct hybrid_session *s);
void hybrid_encode_entries(struct hybrid_session *s);
#endif

// The Android wire format uses little-endian words, including the IEEE 754 payloads.
static inline uint32_t wire_argb(uint32_t rgba) {
    return (rgba >> 8) | (rgba << 24);
}
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && sizeof(float) == 4);
static inline void wire_bytes(struct u8_list *buf, const void *data, uint32_t count) {
    struct u8_list bytes = {(uint8_t *)data, count, count};
    EXTEND(buf, bytes);
}
static inline void wire_word(struct u8_list *buf, uint32_t value) {
    wire_bytes(buf, &value, sizeof value);
}
static inline void wire_float(struct u8_list *buf, float value) {
    wire_bytes(buf, &value, sizeof value);
}
static inline void wire_string(struct u8_list *buf, struct slice text) {
    wire_word(buf, text.length);
    wire_bytes(buf, text.at, text.length);
}
static inline void wire_ids(struct u8_list *buf, struct u32_list ids) {
    wire_word(buf, ids.count);
    wire_bytes(buf, ids.at, ids.count * sizeof *ids.at);
}
#endif
