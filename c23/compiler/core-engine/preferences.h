#ifndef CORE_ENGINE_PREFERENCES_H
#define CORE_ENGINE_PREFERENCES_H
#include "core-engine.h"

enum verdict core_engine_core_engine_resize_preferences(struct core_engine_core_engine *self,
                                                        uint32_t preferences);
#if EXACT_NATIVE
struct bool_option core_engine_core_engine_tab_bar_slot(struct core_engine_core_engine *self, struct tab_bar bar);
#endif
#endif
