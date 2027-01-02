// session/verify/src/world.rs
#ifndef EXACT_SELECTION_VERIFY_WORLD_H
#define EXACT_SELECTION_VERIFY_WORLD_H

#include "../core-engine/core-engine.h"

struct verify_world;
struct script_module;
struct verify_release;
struct verify_settle_opts;
struct verify_collection_engine;

enum verify_world_heard_kind : uint8_t {
    VERIFY_WORLD_ANSWERED,
    VERIFY_WORLD_ENDED,
    VERIFY_WORLD_WRITE_FAILED,
};

struct verify_world_heard {
    enum verify_world_heard_kind kind;
    uint64_t key;
    struct api_reply reply;
    struct slice error;
};

// Answers models session/verify/src/world.rs::Answers. `issued` returns false
// when the issued call must wait for HTTP; stateful answers bypass the call cache.
struct verify_world_carrier {
    void *context;
    struct api_reply (*answer)(void *context, struct slice source, struct u8_list args);
    bool (*issued)(void *context, const struct data_capability *capability,
                   struct slice target, struct slice source, struct u8_list args,
                   struct api_reply *out);
    bool (*reads_target)(void *context);
    bool (*stateful)(void *context, struct slice source);
    bool (*state_key)(void *context, struct u8_list *out);
    void (*reset)(void *context);
    void (*destroy)(void *context);
    bool (*ask)(void *context, uint64_t key, struct slice source, struct u8_list args,
                struct slice *error);
    bool (*receive)(void *context, uint64_t timeout_ms, struct verify_world_heard *out);
};

// Copies the descriptor. Ownership of its context transfers to the world; destroy is called
// exactly once by verify_world_drop when supplied.
struct verify_world *verify_world_new(const struct verify_world_carrier *carrier);
struct verify_world *verify_world_script(struct script_module *module);
void verify_world_drop(struct verify_world *world);
void verify_world_account_set(struct verify_world *world, struct slice source,
                              struct api_reply reply);
void verify_world_reset(struct verify_world *world);
bool verify_world_state_key(const struct verify_world *world, struct u8_list *out);
bool verify_world_settle(struct verify_world *world,
                         struct core_engine_core_engine *engine,
                         struct verify_collection_engine *collection,
                         struct verify_release *released,
                         const struct verify_settle_opts *opts, struct slice *error);
// Answers an arrival-order call. A missing/withheld answer becomes an unavailable reply,
// matching World::arrival; the call is not delivered to the engine here.
struct api_reply verify_world_arrival(
    struct verify_world *world, const struct api_call_data_capability *call);
void verify_world_merge_unanswered(const struct verify_world *world,
                                   struct slice_list *unanswered);
struct slice_list verify_world_fixed(const struct verify_world *world);

#endif
