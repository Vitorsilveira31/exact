// Adapter for session/verify/src/key.rs::CoreEngine::image_nodes().
#include "verify-engine-image-nodes.h"

struct u32_list verify_engine_image_nodes(struct core_engine_core_engine *engine) {
    struct u32_list images = {};
    if (!engine || !engine->session.some)
        return images;

    struct state_session *session = &engine->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_list mounted = core_engine_core_engine_mounted_slots(engine, &reader);
    EACH (slot, mounted) {
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&engine->view.sites, state_session_core(session), *slot);
        if (!site.some || site.value.second.node_type != IDS_NODE_TYPE_IMAGE)
            continue;
        struct u32_option number = reader_projection_number(&reader, *slot);
        if (number.some)
            PUSH(&images, number.value);
    }
    return images;
}
