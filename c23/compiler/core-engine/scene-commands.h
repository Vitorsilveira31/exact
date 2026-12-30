#ifndef EXACT_CORE_ENGINE_SCENE_COMMANDS_H
#define EXACT_CORE_ENGINE_SCENE_COMMANDS_H
#include "core-engine.h"

#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS || EXACT_ANDROID_FRAMES || EXACT_MEDIA_SEEK                   \
    || EXACT_MOTION_TRANSACTION || EXACT_VIDEO_PICTURE
void core_engine_core_engine_take_scene_commands(struct core_engine_core_engine *self,
                                                 struct acknowledgement shown,
                                                 struct host_command_list *out);
#endif
#endif
