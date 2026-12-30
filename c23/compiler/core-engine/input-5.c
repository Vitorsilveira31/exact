// engine/core-engine/src/input.rs
#include "scroll-input.h"

#if EXACT_ANDROID_IMAGE_EVENTS
// input.rs:103-111
bool core_engine_core_engine_image_scene_pending(struct core_engine_core_engine *self) {
#if EXACT_DIALOGS
    if (core_engine_core_engine_has_pending_dialog_commands(self))
        return true;
#endif
    return self->session.some
           && host_publication_has_scene(&self->view.status, state_session_core(&self->session.value));
}
#endif
