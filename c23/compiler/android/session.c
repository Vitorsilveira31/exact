// android/session/src/session.rs and ranges.rs
#include "worker.h"
#include "../base/command.h"
#include "../base/host.h"
#include "../scene/side.h"

// The JNI shell enforces the creating thread and rejects closed or borrowed handles.
struct android_session {
    struct android_worker *worker;
    struct scene_revision *live;
    uint64_t key[2];
    bool awaiting_whole;
    struct snapshot_snapshot snapshot;
    struct u8_list control;
};

struct android_session *android_session_create(struct android_app *app, uint64_t id, float width,
                                               float height, float density, float font_scale,
                                               const uint32_t[24], struct android_wake wake,
                                               struct slice *error) {
    struct api_viewport viewport = {width / density, height / density, 17.f * font_scale};
    if (!isfinite(density) || density <= 0 || !isfinite(viewport.width) || viewport.width <= 0
        || !isfinite(viewport.height) || viewport.height <= 0 || !isfinite(viewport.font)
        || viewport.font <= 0) {
        *error = TEXT("supply positive finite viewport, density and font scale");
        wake.release(wake.context);
        return nullptr;
    }
    struct android_session *session = NEW(struct android_session);
    struct file_error failure = {};
    if (!random_fill(session->key, sizeof session->key, &failure)) {
        *error = format("create a revision ticket key: {}", failure.text);
        wake.release(wake.context);
        return nullptr;
    }
    session->worker = android_start(app, id, viewport, wake, error);
    if (!session->worker) {
        wake.release(wake.context);
        return nullptr;
    }
    return hold(session);
}

void android_session_destroy(struct android_session *session) {
    android_stop(session->worker);
    let_go(session);
    collect_soon();
}

static bool settle(struct android_session *session, struct scene_header header, bool ok, uint64_t *sequence,
                   struct slice *error) {
    struct acknowledgement ack = {header.session, header.revision, header.generation};
    TRY(android_settle(session->worker, ack, ok, sequence, error));
    if (!ok || header.whole)
        session->awaiting_whole = !ok;
    return true;
}

static bool present_revision(struct android_session *session, struct scene_revision *revision,
                             struct slice *error) {
    if (session->live) {
        *error = TEXT("acknowledge the live revision before taking another");
        return false;
    }
    if (!snapshot_snapshot_apply(&session->snapshot, revision, error)) {
        uint64_t sequence;
        struct slice why = {};
        if (!settle(session, revision->header, false, &sequence, &why))
            *error = format("{}; could not request a whole revision: {}", *error, why);
        return false;
    }
    session->live = revision;
    return true;
}

static void put_word(struct u8_list *bytes, uint64_t word) {
    for (unsigned i = 0; i < 8; i++)
        PUSH(bytes, (uint8_t)(word >> (8 * i)));
}

static uint64_t ticket_low(const struct android_session *session) {
    return session->key[0] ^ session->live->header.revision;
}

// Drain::control_record uses little-endian lengths and the verdict's ordinal. Only queued
// input and settlement can produce notifications on this worker.
bool android_session_drain(struct android_session *session, struct u8_list *bytes, struct slice *) {
    if (session->control.count) {
        *bytes = session->control;
        return true;
    }
    struct android_publication batch = android_receive(session->worker);
    bool loan = batch.revision && present_revision(session, batch.revision, &batch.diagnostic);
    struct u8_list control = {};
    PUSH(&control, loan);
    if (loan) {
        put_word(&control, ticket_low(session));
        put_word(&control, session->key[1]);
    }
    put_word(&control, batch.diagnostic.length);
    put_word(&control, batch.notifications.count);
    EXTEND(&control, bytes_of_text(batch.diagnostic));
    EACH (entry, batch.notifications) {
        PUSH(&control, 0);
        put_word(&control, entry->first);
        PUSH(&control, entry->second);
        struct slice repair = verdict_fix(entry->second);
        put_word(&control, repair.length);
        EXTEND(&control, bytes_of_text(repair));
    }
    *bytes = session->control = control;
    return true;
}

void android_session_drained(struct android_session *session) {
    session->control = (struct u8_list){};
}

static bool live_ticket(const struct android_session *session, uint64_t low, uint64_t high,
                        struct slice *error) {
    if (session->live && ticket_low(session) == low && session->key[1] == high)
        return true;
    *error = TEXT("use the live revision handle returned by this session's drain");
    return false;
}

bool android_session_acknowledge(struct android_session *session, uint64_t low, uint64_t high,
                                 uint64_t revision, uint32_t generation, uint64_t, bool ok,
                                 uint64_t *sequence, struct slice *error) {
    TRY(live_ticket(session, low, high, error));
    struct scene_header header = session->live->header;
    if (header.revision != revision || header.generation != generation) {
        *error = TEXT("acknowledge the live revision and generation returned by drain");
        return false;
    }
    TRY(settle(session, header, ok, sequence, error));
    session->live = nullptr;
    return true;
}

static size_t row_size(const struct scene_revision *revision, enum array array, const uint8_t *address) {
    switch (array) {
    case ARRAY_NODES:
        return sizeof *revision->nodes.at;
    case ARRAY_CHILDREN:
        return sizeof *revision->children.at;
    case ARRAY_REMOVALS:
        return sizeof *revision->removals.at;
    case ARRAY_UTF8:
        return 1;
    case ARRAY_REPLACES:
        return sizeof *revision->replaces.at;
#if EXACT_NATIVE
    case ARRAY_POSITIONS:
        return sizeof *revision->positions.at;
#endif
    default:
        EACH_SIDE(side) {
            if (side_rows(side, revision)->at == address)
                return side->size;
        }
        UNREACHABLE("every scene array has a declared row type");
    }
}

bool android_session_range(struct android_session *session, uint64_t low, uint64_t high, int32_t array,
                           const uint8_t **address, size_t *length, struct slice *error) {
    TRY(live_ticket(session, low, high, error));
    const struct scene_revision *revision = session->live;
    if (array == -1) {
        *address = (const uint8_t *)&revision->header;
        *length = offsetof(struct scene_header, roots) + sizeof revision->header.roots;
        return true;
    }
    struct array_option selected = array_of((uint32_t)array);
    if (!selected.some) {
        *error = TEXT("use a scene array id");
        return false;
    }
    struct u8_ref_size_pair range = scene_revision_array(revision, selected.value);
    // JNI requires a non-null pointer even for an empty direct buffer.
    *address = range.second ? range.first : (const uint8_t *)revision;
    *length = range.second ? range.second * row_size(revision, selected.value, range.first) : 0;
    return true;
}

bool android_session_post_input(struct android_session *session, struct u8_list input, uint64_t *sequence,
                                struct slice *error) {
    if (!input.count || input.at[0] > 1) {
        *error = TEXT("send input kind 0 (Press) or 1 (Back)");
        return false;
    }
    if (input.at[0] == 1 && input.count == 1)
        return android_post(session->worker, (struct api_event){.kind = API_EVENT_BACK}, sequence, error);
    if (input.at[0] != 0 || input.count != 5) {
        *error = TEXT("send Press with four node bytes or Back without payload");
        return false;
    }
    if (session->awaiting_whole) {
        *error = TEXT("acknowledge the recovery whole before pressing a node");
        return false;
    }
    uint32_t node = 0;
    for (unsigned i = 0; i < 4; i++)
        node |= (uint32_t)input.at[i + 1] << (8 * i);
    const struct scene_item *shown = snapshot_snapshot_item(&session->snapshot, node);
    if (!shown) {
        *error = TEXT("press a node in the applied revision");
        return false;
    }
    struct api_event *press = BOX((struct api_event){.kind = API_EVENT_PRESS, .press = {node}});
    struct api_event event = {
        .kind = API_EVENT_SHOWN,
        .shown = {session->snapshot.header.revision, shown->node.generation, press},
    };
    return android_post(session->worker, event, sequence, error);
}
