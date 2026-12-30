// modules/door/src/handles.rs
#include "door.h"

// handles.rs:140-152
struct handle_id_list handle_table_destroy_session(struct handle_table *self, uint64_t session_id) {
    struct handle_id_list doomed = {};
    EACH (entry, self->handles) {
        if (entry->value.session_id == session_id)
            PUSH(&doomed, entry->value.id);
    }
    EACH (id, doomed) {
        handle_id_shared_handle_record_map_remove(&self->handles, *id, nullptr);
        PUSH(&self->released_order, *id);
    }
    return doomed;
}
