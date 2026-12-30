#ifndef EXACT_CORE_ENGINE_MEDIA_H
#define EXACT_CORE_ENGINE_MEDIA_H
#include "core-engine.h"

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_VIDEO_PICTURE)
bool core_engine_core_engine_hears_player(struct core_engine_core_engine *self, uint32_t node,
                                         uint32_t generation, enum event_kind event);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_LEVEL
struct scene_delta_text_option core_engine_core_engine_element_id(struct core_engine_core_engine *self,
                                                                 uint32_t node, uint32_t generation);
#endif
#endif
