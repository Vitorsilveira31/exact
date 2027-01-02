// session/verify/src/seed.rs: the restored panic used to falsify no-runtime-error.
#include "src_seed.h"

#include <stdio.h>
#include <stdlib.h>

void verify_seed_panics_init(struct verify_seed_panics *self,
                             struct core_engine_core_engine *engine) {
    self->engine = engine;
}

void verify_seed_panics_check_refusal(const struct verify_seed_panics *self,
                                      enum verdict verdict) {
    (void)verdict;
    struct api_turn_list turns = core_engine_core_engine_turns(self->engine, 0);
    if (!turns.count)
        return;

#if EXACT_ENGINE_DEVELOPMENT
    struct dev_state *dev = self->engine->inspect.dev;
    if (!dev)
        return;
    const struct development_detail *detail = nullptr;
    for (uint32_t i = 0; i < dev->details.count; i++) {
        if (dev->details.at[i].key == turns.at[turns.count - 1].index) {
            detail = &dev->details.at[i].value;
            break;
        }
    }
    if (detail && detail->refusal.some
        && slice_contains(detail->refusal.value, TEXT("the location table refuses"))) {
        fprintf(stderr, "router URL is refused: %.*s\n",
                (int)detail->refusal.value.length, detail->refusal.value.at);
        abort();
    }
#endif
}

enum verdict verify_seed_panics_post(struct verify_seed_panics *self, struct api_event event) {
    return core_engine_core_engine_post(self->engine, event);
}

enum verdict verify_seed_panics_run(struct verify_seed_panics *self) {
    enum verdict verdict = core_engine_core_engine_run(self->engine);
    verify_seed_panics_check_refusal(self, verdict);
    return verdict;
}

bool verify_seed_panics_sync(struct verify_seed_panics *self, struct api_question question,
                             struct answered *out, enum verdict *error) {
    return core_engine_core_engine_sync(self->engine, question, out, error);
}

enum verdict verify_seed_panics_deliver(struct verify_seed_panics *self,
                                        const struct data_capability *cap,
                                        struct api_reply reply) {
    return core_engine_core_engine_deliver_reply(self->engine, cap, reply);
}

struct api_work_data_capability_list verify_seed_panics_take_work(struct verify_seed_panics *self) {
    return core_engine_core_engine_released_http(self->engine);
}

struct api_call_data_capability_list verify_seed_panics_take_calls(struct verify_seed_panics *self) {
    return core_engine_core_engine_take_calls(self->engine);
}

struct u64_list verify_seed_panics_take_cancelled(struct verify_seed_panics *self) {
    return core_engine_core_engine_cancelled_work(self->engine);
}

enum verdict verify_seed_panics_resize(struct verify_seed_panics *self, struct api_viewport viewport) {
    return core_engine_core_engine_resize(self->engine, viewport);
}

enum verdict verify_seed_panics_acknowledge(struct verify_seed_panics *self,
                                            struct acknowledgement shown) {
    return core_engine_core_engine_acknowledge(self->engine, shown);
}

enum verdict verify_seed_panics_refuse(struct verify_seed_panics *self,
                                       struct acknowledgement shown) {
    return core_engine_core_engine_refuse(self->engine, shown);
}

bool verify_seed_panics_take_revision(struct verify_seed_panics *self,
                                      struct scene_revision_option *out, struct slice *error) {
    return core_engine_core_engine_take_revision(self->engine, out, error);
}

bool verify_seed_panics_open(struct verify_seed_panics *self, struct slice url, struct slice *out,
                             struct model_refusal *error) {
    return core_engine_core_engine_open(self->engine, url, out, error);
}

struct slice verify_seed_panics_url(const struct verify_seed_panics *self) {
    return core_engine_core_engine_url(self->engine);
}

struct api_turn_list verify_seed_panics_turns(struct verify_seed_panics *self, uint64_t from) {
    return core_engine_core_engine_turns(self->engine, from);
}

enum verdict verify_seed_panics_replay_event(struct verify_seed_panics *self,
                                             struct api_event event) {
    enum verdict verdict = core_engine_core_engine_post(self->engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(self->engine);
    verify_seed_panics_check_refusal(self, verdict);
    return verdict;
}
