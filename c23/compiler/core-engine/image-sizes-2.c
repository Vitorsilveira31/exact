// engine/core-engine/src/image_sizes.rs
#include "core-engine.h"
#include "publisher.h"

// The session of the scene that the view shows (`Producer::session` or `Publisher::session`).
static uint64_t view_scene_session(struct core_engine_core_engine *self) {
#if EXACT_NATIVE
    return producer_session(&self->view.scene);
#else
    return self->view.scene.session;
#endif
}

static bool webview_accepts([[maybe_unused]] void *context, const struct snapshot_snapshot *scene,
                            struct scene_target t) {
    const struct scene_item *item = snapshot_snapshot_item(scene, t.node);
    return t.revision > 0 && t.revision <= scene->header.revision && item
           && item->node.generation == t.generation;
}

// image_sizes.rs:69-86
struct slot_id_u32_pair_option core_engine_core_engine_webview_target(struct core_engine_core_engine *self,
                                                                      uint64_t session,
                                                                      struct scene_target target) {
    if (view_scene_session(self) != session)
        return (struct slot_id_u32_pair_option){};
    struct slot_id_option slot = core_engine_core_engine_displayed(self, target, webview_accepts, nullptr);
    if (!slot.some || !self->session.some)
        return (struct slot_id_u32_pair_option){};
    const struct core_session *core = state_session_core(&self->session.value);
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, core, slot.value);
    if (!site.some || site.value.second.node_type != GENERATED_NODE_TYPE_WEB_VIEW)
        return (struct slot_id_u32_pair_option){};
    return (struct slot_id_u32_pair_option){true, {slot.value, site.value.second.declaration + 1}};
}

// Only the initial local load can request a document. Zero denotes cancellation on the wire.
// image_sizes.rs:89-92
struct u32_option core_engine_core_engine_webview_policy(struct core_engine_core_engine *self,
                                                         uint64_t session, struct scene_target target) {
    struct slot_id_u32_pair_option found = core_engine_core_engine_webview_target(self, session, target);
    if (!found.some)
        return (struct u32_option){};
    return (struct u32_option){true, found.value.second};
}

#if EXACT_NATIVE || CORE_ENGINE_DOCUMENT_READER
// image_sizes.rs:232-237
bool core_engine_core_engine_webview_source_matches(struct core_engine_core_engine *self, uint64_t session,
                                                    struct scene_target target, struct slice source) {
    struct slot_id_u32_pair_option found = core_engine_core_engine_webview_target(self, session, target);
    if (!found.some)
        return false;
    struct slice_option shown = core_engine_core_engine_document_source(self, found.value.first);
    return shown.some && slice_equal(shown.value, source);
}
#endif

#if EXACT_ANDROID_FRAMES
// image_sizes.rs:241-249
bool core_engine_core_engine_stale_document(struct core_engine_core_engine *self, enum native_event kind,
                                            struct scene_target target, struct slice source) {
    return kind == NATIVE_EVENT_LOAD
           && !core_engine_core_engine_webview_source_matches(self, view_scene_session(self), target, source);
}
#endif

// image_sizes.rs:253-289
bool core_engine_core_engine_webview_size(struct core_engine_core_engine *self, uint64_t session,
                                          struct scene_target target, uint32_t resource, float width,
                                          float height) {
    struct slot_id_u32_pair_option found = core_engine_core_engine_webview_target(self, session, target);
    if (!found.some)
        return false;
    struct slot_id slot = found.value.first;
    uint32_t current = found.value.second;
    if (current != resource || !isfinite(width) || !isfinite(height) || width <= 0.f || height <= 0.f)
        return false;
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    const struct scene_item *item = snapshot_snapshot_item(snapshot, target.node);
    if (!item || item->node.width != width)
        return false;
    if (!self->session.some)
        return false;
    struct core_verdict error = {};
    if (!state_session_set_intrinsic_size(&self->session.value, slot,
                                          (struct f32_f32_pair_option){true, {300.f, height}}, &error))
        return false;
    host_publication_changed(&self->view.status, false);
    return true;
}

#if EXACT_CANVAS_IMAGES
static const struct side *image_source_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_IMAGE_SOURCE)
            return side;
    }
    UNREACHABLE("ImageSource side");
}

// image_sizes.rs:561-620
enum verdict core_engine_core_engine_image_sizes_raw(struct core_engine_core_engine *self,
                                                     const struct snapshot_snapshot *snapshot,
                                                     struct natural_image_size_list sizes,
                                                     struct u8_list arena) {
    struct scene_header header = snapshot->header;
    if (header.session != view_scene_session(self))
        return VERDICT_WRONG_SESSION;
    struct image_size_list decoded = {};
    bool any_stale = false;
    struct slice text = text_of_bytes(arena);
    EACH (size, sizes) {
        if (size->session != header.session)
            return VERDICT_WRONG_SESSION;
        uint64_t end = (uint64_t)size->source_offset + size->source_count;
        if (end > text.length)
            return VERDICT_APP_REFUSED;
        struct slice source = {text.at + size->source_offset, size->source_count};
        if (!text_is_utf8(source))
            return VERDICT_APP_REFUSED;
        if (size->revision != header.revision) {
            any_stale = true;
            continue;
        }
        const struct image_source_slice_pair *row =
            snapshot_snapshot_row(image_source_side(), snapshot, size->node);
        struct slice shown = row ? row->second : (struct slice){};
        const struct scene_item *item = snapshot_snapshot_item(snapshot, size->node);
        if (!item || item->node.generation != size->generation || !slice_equal(shown, source)) {
            any_stale = true;
            continue;
        }
        struct image_size image = {size->session,      size->revision, size->node,  size->generation,
                                   slice_copy(source), size->width,    size->height};
        PUSH(&decoded, image);
    }
    if (!decoded.count && any_stale)
        return VERDICT_DROPPED;
    return core_engine_core_engine_apply_image_sizes(self, header.session, header.revision, header.generation,
                                                     decoded, false);
}
#endif
