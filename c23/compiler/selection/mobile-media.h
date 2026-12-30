// Shared schemas for mobile recording, playback, reminders and push.
#pragma once
#include "../modules/modules.h"

struct slice mobile_media_declaration(void);
void mobile_media_schema(struct module_schema *schema, struct provider_decl provider,
                         bool audio, bool meter, bool playback, bool video);
struct slice mobile_notifications_declaration(void);
void mobile_notifications_schema(struct module_schema *schema, struct provider_decl provider,
                                 bool local, bool cancel);
void mobile_notifications_push(struct module_schema *schema);
