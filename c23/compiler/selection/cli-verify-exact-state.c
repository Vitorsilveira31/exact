// session/verify/src/canonical.rs and walk.rs (LLP 1196 D1a); bytes use the session arena.
#include "cli-verify-exact-state.h"
#include "../base/outside.h"

static void verify_exact_put_u64(struct builder *out, uint64_t value) {
    uint8_t bytes[8];
    for (uint32_t i = 0; i < sizeof bytes; i++)
        bytes[i] = (uint8_t)(value >> (i * 8));
    put(out, (struct slice){(const char *)bytes, sizeof bytes});
}

struct verify_exact_state verify_exact_state_make(struct slice_list components) {
    struct builder tagged = {};
    put(&tagged, TEXT("exact-state-v1"));
    verify_exact_put_u64(&tagged, components.count);
    EACH (component, components) {
        verify_exact_put_u64(&tagged, component->length);
        put(&tagged, *component);
    }
    struct slice bytes = built(&tagged);
    return (struct verify_exact_state){.bytes = bytes, .digest = sha256(bytes)};
}

bool verify_exact_index_visit(struct verify_exact_index *self,
                              struct verify_exact_state state, uint32_t index,
                              uint32_t *existing) {
    EACH (entry, self->entries) {
        if (!u8_x32_equal(&entry->state.digest, &state.digest))
            continue;
        if (slice_equal(entry->state.bytes, state.bytes)) {
            *existing = entry->index;
            return true;
        }
    }
    PUSH(&self->entries, ((struct verify_exact_entry){state, index}));
    return false;
}

bool verify_exact_replay_equal(struct slice left_observation, struct slice left_state,
                               struct slice right_observation, struct slice right_state) {
    return slice_equal(left_observation, right_observation)
           && slice_equal(left_state, right_state);
}
