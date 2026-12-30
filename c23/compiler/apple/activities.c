// apple/src/activities.rs
#include "apple.h"
#include "../base/host.h"

static bool activities_store(void *context, struct host_facts *facts, struct slice *error);
static bool activities_update(struct session_state_core_engine_core_engine *session, struct slice json,
                              bool *changed, struct slice *error);

#if EXACT_ACTIVITIES
// activities.rs:11-32
int32_t exact_session_activities(void *raw, const uint8_t *json, size_t len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct slice text = {};
    struct slice error = {};
    bool updated = false;
    bool ok = apple_read(json, len, &text, &error) && activities_update(session, text, &updated, &error);
    bool changed = ok && updated;
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    if (!session_state_core_engine_core_engine_record(session, result))
        return -1;
    if (changed && !session_state_core_engine_core_engine_run(session))
        return -1;
    return changed ? 1 : 0;
}
#endif

// activities.rs:21 (the closure given to try_update_host_facts)
static bool activities_store(void *context, struct host_facts *facts, struct slice *error) {
    (void)error;
    facts->activities_json = (struct slice_option){true, slice_copy(*(struct slice *)context)};
    return true;
}

// activities.rs:17-25
static bool activities_update(struct session_state_core_engine_core_engine *session, struct slice json,
                              bool *changed, struct slice *error) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = NULL;
    if (!session_state_core_engine_core_engine_engine(session, &loaded, error))
        return false;
    struct core_engine_core_engine *engine = &loaded->engine;
    bool updated = false;
    struct slice refusal = {};
    if (!core_engine_core_engine_try_update_host_facts(engine, activities_store, &json, &updated, &refusal)) {
        *error = TEXT("the activity facts were refused");
        return false;
    }
    *changed = updated && core_engine_core_engine_is_open(engine);
    return true;
}
