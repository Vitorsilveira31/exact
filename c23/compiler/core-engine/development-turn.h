// engine/core-engine/src/development/mod.rs
#pragma once
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
struct dev_turn {
    bool active;
    struct development_detail input;
    struct slice_slice_pair_list old;
};

struct dev_turn dev_snapshot_slots(struct core_engine_core_engine *self);
struct dev_turn dev_aim_input(struct core_engine_core_engine *self, const struct api_event *event);
void dev_record_detail(struct core_engine_core_engine *self);
void dev_describe_last_turn(struct core_engine_core_engine *self, struct dev_turn turn, bool secure);
void dev_locate_write(struct inspection_state *inspect, struct api_write *write, struct u64_option pc);
struct protocol_source dev_intern_location(struct dev_state *dev, struct slice path, struct u32_x2 range);
struct protocol_source_option dev_source(struct dev_state *dev, uint8_t kind, uint64_t key);
struct slice_list dev_sources(struct dev_state *dev);
void dev_hide_previous(struct passwords *passwords, struct api_write *write);
struct slice dev_hide_sampled(struct passwords *passwords, struct slice value);
enum event_kind dev_authored_kind(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind);
#endif
