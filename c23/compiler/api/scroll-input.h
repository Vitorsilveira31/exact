#ifndef EXACT_API_SCROLL_INPUT_H
#define EXACT_API_SCROLL_INPUT_H
#include "api.h"

struct scene_observation_u8_list_pair api_scroll_observation(uint64_t session, uint32_t generation,
                                                             struct scene_target target, double offset,
                                                             double maximum, bool completed);
#if EXACT_NATIVE
struct scene_observation_u8_list_pair api_placement_observation(uint64_t session, uint32_t generation,
                                                                struct scene_target target,
                                                                struct u32_x3 arg3, double applied,
                                                                double offset, bool cancelled);
#endif

#endif
