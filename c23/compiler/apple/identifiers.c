// apple/src/identifiers.rs
#include "apple.h"
#include "../base/host.h"

static struct identifiers_cursor *identifiers_read_test_identifiers(
    struct u64_u64_pair_option (*query)(void *context, struct u64_u64_pair_option,
                                        void (*)(void *context, uint32_t, uint32_t, struct slice), void *),
    void *query_context, struct identifiers_cursor *cursor, void *context,
    void (*receive)(void *, uint32_t, uint32_t, const uint8_t *, size_t));

// The publish closure's state: the cursor, and the host's emit with its context.
struct identifiers_publish_context {
    struct identifiers_cursor *state;
    void (*emit)(void *context, uint32_t, uint32_t, struct slice_option);
    void *emit_context;
};

// identifiers.rs:53-68: the closure that the query calls for each identifier.
static void identifiers_name(void *context, uint32_t slot, uint32_t id, struct slice name) {
    struct identifiers_publish_context *c = context;
    struct identifiers_cursor *state = c->state;
    if (!name.length) {
        if (u32_u32_slice_bool_triple_map_remove(&state->names, slot, nullptr))
            c->emit(c->emit_context, slot, id, (struct slice_option){});
        return;
    }
    struct u32_slice_bool_triple *old = u32_u32_slice_bool_triple_map_get(state->names, slot);
    if (old && old->first == id && slice_equal(old->second, name)) {
        old->third = true;
        return;
    }
    u32_u32_slice_bool_triple_map_put(&state->names, slot, (struct u32_slice_bool_triple){id, name, true});
    c->emit(c->emit_context, slot, id, (struct slice_option){true, name});
}

// identifiers.rs:70-75: the retain closure. It reports each identifier that the epoch did not
// enumerate, then clears its mark for the next one and keeps it only when it was enumerated.
static bool identifiers_sweep(struct identifiers_publish_context *c,
                              struct u32_u32_slice_bool_triple_map_entry *e) {
    bool seen = e->value.third;
    if (!seen)
        c->emit(c->emit_context, e->key, 0, (struct slice_option){});
    e->value.third = false;
    return seen;
}

// The host's receiver takes the name as bytes: none is a null pointer of length 0.
struct identifiers_receive_context {
    void *context;
    void (*receive)(void *, uint32_t, uint32_t, const uint8_t *, size_t);
};

static void identifiers_receive(void *context, uint32_t slot, uint32_t id, struct slice_option value) {
    struct identifiers_receive_context *r = context;
    if (value.some)
        r->receive(r->context, slot, id, (const uint8_t *)value.value.at, value.value.length);
    else
        r->receive(r->context, slot, id, nullptr, 0);
}

// identifiers.rs:32-46
// # Safety
// The cursor is null or belongs to this exclusive UIKit session turn.
static struct identifiers_cursor *identifiers_read_test_identifiers(
    struct u64_u64_pair_option (*query)(void *context, struct u64_u64_pair_option,
                                        void (*)(void *context, uint32_t, uint32_t, struct slice), void *),
    void *query_context, struct identifiers_cursor *cursor, void *context,
    void (*receive)(void *, uint32_t, uint32_t, const uint8_t *, size_t)) {
    if (!cursor)
        cursor = hold(NEW(struct identifiers_cursor));
    struct identifiers_receive_context r = {context, receive};
    identifiers_publish(cursor, query, query_context, identifiers_receive, &r);
    return cursor;
}

// identifiers.rs:48-78
void identifiers_publish(
    struct identifiers_cursor *state,
    struct u64_u64_pair_option (*query)(void *context, struct u64_u64_pair_option,
                                        void (*)(void *context, uint32_t, uint32_t, struct slice), void *),
    void *query_context, void (*emit)(void *context, uint32_t, uint32_t, struct slice_option),
    void *emit_context) {
    struct identifiers_publish_context c = {state, emit, emit_context};
    struct u64_u64_pair_option result = query(query_context, state->since, identifiers_name, &c);
    if (!result.some)
        return;
    // A changed epoch enumerates every live identifier. Clear each mark for the next one.
    RETAIN(e, &state->names, identifiers_sweep(&c, e));
    state->since = result.value.first ? result : (struct u64_u64_pair_option){};
}

// identifiers.rs:88-91
static struct u64_u64_pair_option identifiers_engine_query(void *context, struct u64_u64_pair_option since,
                                                           void (*f)(void *context, uint32_t, uint32_t,
                                                                     struct slice),
                                                           void *f_context) {
    return core_engine_core_engine_test_identifiers(context, since, f, f_context);
}

// identifiers.rs:82-94
// # Safety
// The cursor is null or belongs to this exclusive UIKit session turn.
struct identifiers_cursor *identifiers_read(struct core_engine_core_engine *engine,
                                            struct identifiers_cursor *cursor, void *context,
                                            void (*receive)(void *, uint32_t, uint32_t, const uint8_t *,
                                                            size_t)) {
    return identifiers_read_test_identifiers(identifiers_engine_query, engine, cursor, context, receive);
}

// identifiers.rs:99-103
// # Safety
// The cursor is null or was returned by the identifier reader and has not been freed.
void exact_identifier_cursor_free(struct identifiers_cursor *cursor) {
    HOST_CALL;
    if (cursor)
        let_go(cursor);
}

// identifiers.rs:105-107
// # Safety
// All pointers belong to the current exclusive UIKit session turn.
struct identifiers_cursor *exact_session_identifiers(void *raw, struct identifiers_cursor *cursor,
                                                     void *context,
                                                     void (*receive)(void *, uint32_t, uint32_t,
                                                                     const uint8_t *, size_t)) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error;
    if (session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return identifiers_read(&loaded->engine, cursor, context, receive);
    return cursor;
}
