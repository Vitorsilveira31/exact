// engine/core-engine/src/input/media.rs
#include "../media.h"

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_VIDEO_PICTURE)
// media.rs:8-11
// Whether the app takes `event` from this mounted player.
bool core_engine_core_engine_hears_player(struct core_engine_core_engine *self, uint32_t node,
                                         uint32_t generation, enum event_kind event) {
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, node, generation);
    return shown.some && state_session_handler(shown.value.first, shown.value.second, event).some;
}
#endif
