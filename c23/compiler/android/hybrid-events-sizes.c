// android/hybrid/src/lib.rs and jni.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "../core-engine/controls.h"

#if EXACT_GEOMETRY_OBSERVERS
// android/hybrid/src/sizes.rs. Notify listeners only after the host shows the layout.
void hybrid_report_sizes(struct hybrid_session *s) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    struct hybrid_size_map next = {};
    bool due = false;
    EACH (entry, scene->sides.sites) {
        const struct scene_site *site = &entry->value.first;
        if (!site->resize)
            continue;
        const struct scene_item *item = snapshot_snapshot_item(scene, site->node);
        if (!item)
            continue;
        struct hybrid_size size = {item->node.generation, site->content_width, site->content_height};
        const struct hybrid_size *last = hybrid_size_map_get(s->sizes.heard, site->node);
        if (last && last->generation != size.generation)
            last = nullptr;
        if (!last || last->width != size.width || last->height != size.height) {
            due = true;
            struct scene_target target = scene_target_new(scene->header.revision, site->node, size.generation);
            struct api_event event = {
                .kind = API_EVENT_NATIVE,
                .native = {.target = target, .kind = NATIVE_EVENT_RESIZE},
            };
            struct shown_input input = shown_input_from_api_event(event);
            enum verdict posted = core_engine_core_engine_post_shown(
                s->engine, s->shown_identity, target.revision, target.generation, input);
            if (posted == VERDICT_QUEUED)
                hybrid_drain_engine(s);
            else {
                // Retain the last delivered size so the next acknowledgement retries.
                if (last)
                    hybrid_size_map_put(&next, site->node, *last);
                continue;
            }
        }
        hybrid_size_map_put(&next, site->node, size);
    }
    s->sizes.heard = next;
    if (due)
        hybrid_pump_loader(s, s->sizes.now_ms);
}
#endif

#if EXACT_CANVAS_IMAGES && EXACT_ANDROID_IMAGE_SIZES
static uint32_t image_word(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

JNIEXPORT jboolean JNICALL Java_exact_android_images_ImageNative_report(JNIEnv *env, jclass, jlong handle,
                                                                        jlong revision, jbyteArray batch) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct u8_list bytes = {};
    if (!s || !batch || !hybrid_read_bytes(env, batch, &bytes))
        return false;
    const struct snapshot_snapshot *snapshot = &s->delta.snapshot;
    struct natural_image_size_list sizes = {};
    // Each Kotlin header is followed by the exact source bytes of the mounted image.
    // Decode the entire batch before allowing the first layout change.
    for (uint32_t offset = 0; offset < bytes.count;) {
        if (bytes.count - offset < 20)
            return false;
        const uint8_t *row = bytes.at + offset;
        uint32_t count = image_word(row + 16);
        offset += 20;
        if (count > bytes.count - offset)
            return false;
        struct natural_image_size sample = {
            .session = snapshot->header.session,
            .revision = (uint64_t)revision,
            .node = image_word(row),
            .generation = image_word(row + 4),
            .width = (float)image_word(row + 8),
            .height = (float)image_word(row + 12),
            .source_offset = offset,
            .source_count = count,
        };
        PUSH(&sizes, sample);
        offset += count;
    }
    enum verdict result = core_engine_core_engine_image_sizes_raw(s->engine, snapshot, sizes, bytes);
    return result == VERDICT_ACCEPTED || result == VERDICT_IDLE || result == VERDICT_DROPPED;
}
#endif

#if EXACT_NATIVE && EXACT_NATIVE_VIEWS
JNIEXPORT jboolean JNICALL Java_exact_android_NativeMeasurement_report(
    JNIEnv *, jclass, jlong handle, jlong revision, jint node, jint generation, jfloat width,
    jfloat height, jfloat baseline) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    struct scene_target target = scene_target_new(revision, node, generation);
    struct f32_f32_pair size = {width, height};
    struct f32_option first = isnan(baseline) ? (struct f32_option){} : (struct f32_option){true, baseline};
    return core_engine_core_engine_set_native_intrinsic(s->engine, target, size, first) == VERDICT_ACCEPTED;
}
#endif
#endif
