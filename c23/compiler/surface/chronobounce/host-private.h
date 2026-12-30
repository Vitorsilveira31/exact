#ifndef CHRONO_HOST_PRIVATE_H
#define CHRONO_HOST_PRIVATE_H
#include "host.h"
#include "chronobounce.h"
#include "overlay.h"

#include "../hosted/frame.h"

struct chrono_host {
    struct chronobounce simulation;
    struct hosted_frame time;
    char record[512];
    struct chrono_visual *visual;
    struct chrono_overlay overlay;
#ifdef __ANDROID__
    const struct world_callbacks *callbacks;
#endif
};

const char *chrono_visual_draw(struct chrono_host *host, struct game_frame *frame, struct game_view view);
#endif
