#ifndef EXACT_ANDROID_HYBRID_DIALOGS_ROUTES_H
#define EXACT_ANDROID_HYBRID_DIALOGS_ROUTES_H

#include "../core-engine/core-engine.h"

struct hybrid_session;
struct hybrid_patch;

struct hybrid_route_sheet {
    uint64_t visit;
    uint32_t group, root, page, generation;
    struct slice stops;
    uint8_t grabber;
    uint32_t asked[2];
};
LIST(hybrid_route_sheets, struct hybrid_route_sheet);

void hybrid_routes_follow(struct hybrid_session *s, struct hybrid_patch *patch);
void hybrid_routes_release(struct hybrid_session *s);
struct bool_option hybrid_routes_resize(struct hybrid_session *s, uint32_t page, uint32_t generation,
                                        float width, float height);
struct bool_option hybrid_routes_leave(struct hybrid_session *s, uint32_t page, uint32_t generation,
                                       bool whole, uint64_t now_ms);

#endif
