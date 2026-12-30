// engine/core-engine/src/later.rs
#include "core-engine.h"

#if EXACT_LATER_ROWS
// later.rs:14-21
// A revision without the rows that can wait. A command of the same turn can name any row, so then
// none waits.
struct scene_revision core_engine_core_engine_without_later_rows(struct core_engine_core_engine *self,
                                                                 struct scene_revision revision) {
    bool opens = producer_opens_page(&self->view.scene);
    opens = opens && !core_engine_core_engine_has_in_flight_commands(self);
    float window = (float)self->window.viewport.height / 64.f;
    producer_hold(&self->view.scene, &revision, window, opens);
    return revision;
}
#endif

#if EXACT_LATER_ROWS
// later.rs:23-29
bool core_engine_core_engine_later_rows(struct core_engine_core_engine *self,
                                        struct scene_revision_option *out, struct slice *error) {
    struct scene_revision_option rows = {};
    if (!producer_later(&self->view.scene, &rows, error))
        return false;
    if (rows.some && !core_engine_core_engine_freeze_revision(self, &rows.value, error))
        return false;
    *out = rows;
    return true;
}
#endif
