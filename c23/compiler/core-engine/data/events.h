#ifndef EXACT_CORE_ENGINE_EVENTS_H
#define EXACT_CORE_ENGINE_EVENTS_H
#include "../core-engine.h"

struct api_call_data_capability_list core_engine_core_engine_released_calls(
    struct core_engine_core_engine *self);

#if EXACT_LIVE_STREAMS
struct stream_input stream_input_from_host(uint32_t kind, uint16_t status, struct u8_list bytes);
enum verdict core_engine_core_engine_stream_turn(struct core_engine_core_engine *self,
                                                 const struct data_capability *cap,
                                                 const struct stream_turn *event);
#if !EXACT_EVENT_STREAMS
void core_engine_core_engine_declare_event_streams(struct core_engine_core_engine *self, struct slice rows);
#endif
#if EXACT_ENGINE_DEVELOPMENT
struct api_call_data_capability_list core_engine_core_engine_take_test_calls(struct core_engine_core_engine *self);
struct slice_list core_engine_core_engine_stream_readers(struct core_engine_core_engine *self, uint64_t ticket);
struct u64_option core_engine_core_engine_joined_stream(struct core_engine_core_engine *self);
#endif
#endif
#endif
