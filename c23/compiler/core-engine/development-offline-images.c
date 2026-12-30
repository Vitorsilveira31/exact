// engine/core-engine/src/development/offline_images.rs
#include "development-viewport.h"
#if EXACT_ENGINE_DEVELOPMENT
#include "development-menus.h"

struct pending_image {
    struct slot_id id;
    struct u32_scene_delta_text_pair expected;
};

LIST(pending_images, struct pending_image);

static bool source(const struct core_plan_paint_reader *style, const struct text_node *row,
                   struct u32_scene_delta_text_pair *out) {
    struct scene_delta_text_option url = properties_properties_string(&row->properties,
                                                                     STRING_PROPERTY_IMAGE_SOURCE);
    if (!url.some)
        return false;
    *out = (struct u32_scene_delta_text_pair){dev_mount(row, style).second, url.value};
    return true;
}

void dev_test_offline_images(struct core_engine_core_engine *self) {
    struct dev_state *dev = self->inspect.dev;
    if (!dev || !dev->authored || dev->offline_images)
        return;
    EACH (handler, self->plan->handlers) {
        if (handler->event == EVENT_KIND_ERROR) {
            dev->offline_images = BOX((struct offline_images_images){});
            return;
        }
    }
}

static struct slice identity(struct slice text) {
    return text;
}

static struct pending_images pending_images(struct core_engine_core_engine *self) {
    struct dev_state *dev = self->inspect.dev;
    struct pending_images pending = {};
    if (!dev || !dev->offline_images || !self->session.some)
        return pending;
    struct offline_images_images *images = dev->offline_images;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    uint64_t epoch = reader_projection_epoch(&reader);
    if (images->epoch.some && images->epoch.value == epoch)
        return pending;
    images->epoch = (struct u64_option){true, epoch};
    struct core_plan_paint_reader style = state_session_style_reader(session);
    struct slot_id_u32_scene_delta_text_pair_map mounted = {};
    struct text_node_slot_id_list_pair_core_fault_result_list rows =
        reader_projection_preorder(&reader, self->view.sites.roots);
    EACH (item, rows) {
        if (!item->ok)
            continue;
        const struct text_node *row = &item->value.first;
        struct u32_scene_delta_text_pair key;
        if (!source(&style, row, &key))
            continue;
        const struct u32_scene_delta_text_pair *old =
            slot_id_u32_scene_delta_text_pair_map_get(images->reported, row->id);
        if (!old || !u32_scene_delta_text_pair_equal(old, &key)) {
            struct image_fields_option image;
            struct core_fault fault;
            if (!state_session_handler(session, row->id, EVENT_KIND_ERROR).some
                || !text_node_image(row, identity, &image, &fault) || !image.some || image.value.kind != 0)
                continue;
            PUSH(&pending, ((struct pending_image){row->id, key}));
        }
        slot_id_u32_scene_delta_text_pair_map_put(&mounted, row->id, key);
    }
    images->reported = mounted;
    return pending;
}

enum verdict dev_settle_offline_images(struct core_engine_core_engine *self,
                                       struct api_write_list *writes, size_t *rounds) {
    // Resizing can mount more images. All fallback chains share the turn's budget.
    for (;;) {
        struct pending_images pending = pending_images(self);
        if (!pending.count)
            return VERDICT_ACCEPTED;
        if (*rounds == 64) {
            struct refusal_reason reason = {
                .kind = REFUSAL_REASON_MESSAGE,
                .message = TEXT("Image fallback did not settle. Break the chain of remote error handlers."),
            };
            PUSH(&self->log.refused,
                 ((struct u64_refusal_reason_pair){core_engine_core_engine_recorded(self), reason}));
            return VERDICT_COMMIT_REFUSED;
        }
        (*rounds)++;
        EACH (item, pending) {
            // An earlier handler can retire or replace a later image.
            struct state_session *session = &self->session.value;
            struct reader_projection reader = state_session_reader(session);
            struct text_node_option row = reader_projection_get(&reader, item->id);
            struct core_plan_paint_reader style = state_session_style_reader(session);
            struct u32_scene_delta_text_pair current;
            if (!row.some || !source(&style, &row.value, &current)
                || !u32_scene_delta_text_pair_equal(&current, &item->expected))
                continue;
            struct plan_value_option payload = {true, plan_value_str(TEXT("error"))};
            enum verdict result = core_engine_core_engine_deliver_action(self, item->id, EVENT_KIND_ERROR,
                                                                        payload, writes);
            if (result != VERDICT_ACCEPTED)
                return result;
        }
    }
}
#endif
