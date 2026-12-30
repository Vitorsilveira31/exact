// engine/core-engine/src/input/media.rs
#include "../core-engine.h"

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_VIDEO_PICTURE)
// media.rs:16-57
// `source` is what the player had loaded. An earlier event in the queue can replace it.
// A floating window outlives a change of the source, so its events carry an error's name.
// `seconds` holds the bits of a time or a length.
enum verdict core_engine_core_engine_dispatch_media(struct core_engine_core_engine *self,
                                                    struct scene_target target, enum event_kind event,
                                                    uint64_t seconds, struct slice source,
                                                    struct api_write_list *writes) {
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct state_session *session = &self->session.value;
    struct slot_id_option shown =
        state_session_shown_target(session, &self->view.numbers, target.node, target.generation);
    if (!shown.some || !state_session_handler(session, shown.value, event).some)
        return VERDICT_DROPPED;
    struct slot_id id = shown.value;
    bool picture = event == EVENT_KIND_ENTERPICTUREINPICTURE || event == EVENT_KIND_LEAVEPICTUREINPICTURE
                   || event == EVENT_KIND_PICTUREINPICTUREERROR;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some || site.value.first != SCENE_KIND_VIDEO)
        return VERDICT_DROPPED;
    if (!picture) {
        struct slice_option document = core_engine_core_engine_document_source(self, id);
        if (!document.some || !slice_equal(document.value, source))
            return VERDICT_DROPPED;
    }
    struct plan_value_option payload = {};
    switch (event) {
    case EVENT_KIND_ERROR:
        payload = (struct plan_value_option){true, plan_value_str(TEXT("error"))};
        break;
    case EVENT_KIND_PICTUREINPICTUREERROR:
        payload = (struct plan_value_option){true, plan_value_str(source)};
        break;
    case EVENT_KIND_TIMEUPDATE:
    case EVENT_KIND_DURATIONCHANGE: {
        double number = bits_double(seconds);
        if (!isfinite(number) || number < 0.)
            return VERDICT_APP_REFUSED;
        payload = (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = number}};
        break;
    }
    default:
        break;
    }
    return core_engine_core_engine_deliver_action(self, id, event, payload, writes);
}
#endif
