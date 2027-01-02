#ifndef EXACT_C23_TESTS_VERIFY_SRC_SEED_H
#define EXACT_C23_TESTS_VERIFY_SRC_SEED_H

#include "../../compiler/core-engine/core-engine.h"

struct verify_seed_panics {
    struct core_engine_core_engine *engine;
};

void verify_seed_panics_init(struct verify_seed_panics *self,
                             struct core_engine_core_engine *engine);
void verify_seed_panics_check_refusal(const struct verify_seed_panics *self,
                                      enum verdict verdict);
enum verdict verify_seed_panics_post(struct verify_seed_panics *self, struct api_event event);
enum verdict verify_seed_panics_run(struct verify_seed_panics *self);
bool verify_seed_panics_sync(struct verify_seed_panics *self, struct api_question question,
                             struct answered *out, enum verdict *error);
enum verdict verify_seed_panics_deliver(struct verify_seed_panics *self,
                                        const struct data_capability *cap,
                                        struct api_reply reply);
struct api_work_data_capability_list verify_seed_panics_take_work(struct verify_seed_panics *self);
struct api_call_data_capability_list verify_seed_panics_take_calls(struct verify_seed_panics *self);
struct u64_list verify_seed_panics_take_cancelled(struct verify_seed_panics *self);
enum verdict verify_seed_panics_resize(struct verify_seed_panics *self, struct api_viewport viewport);
enum verdict verify_seed_panics_acknowledge(struct verify_seed_panics *self,
                                            struct acknowledgement shown);
enum verdict verify_seed_panics_refuse(struct verify_seed_panics *self,
                                       struct acknowledgement shown);
bool verify_seed_panics_take_revision(struct verify_seed_panics *self,
                                      struct scene_revision_option *out, struct slice *error);
bool verify_seed_panics_open(struct verify_seed_panics *self, struct slice url, struct slice *out,
                             struct model_refusal *error);
struct slice verify_seed_panics_url(const struct verify_seed_panics *self);
struct api_turn_list verify_seed_panics_turns(struct verify_seed_panics *self, uint64_t from);
enum verdict verify_seed_panics_replay_event(struct verify_seed_panics *self,
                                             struct api_event event);
bool verify_test_src_seed(void);

#endif
