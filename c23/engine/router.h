// The routes that an app declares, and the operations on its router value.
#ifndef ENGINE_ROUTER_H
#define ENGINE_ROUTER_H
#include "calls.h"

struct routes;
// The routes of a plan that has a router, checked once. Null when they are not
// valid, with the reason.
struct routes *routes_open(struct plan *p, struct builder *reason);
void routes_close(struct routes *r);

// The router value that a location starts the app with. A rooted one has only
// that entry, without the ones above it or the other tabs. A refusal gives its
// message, from the open arena.
bool routes_launch(struct routes *r, struct slice location, bool rooted, struct value *out,
                   struct slice *reason);

// What the running app gives the router calls. A refused operation leaves the
// router as it was and is noted with the name of the operation.
struct routes *session_routes(struct session *s);
void session_refuse(struct session *s, struct slice intent, struct slice message);
void session_note_reset(struct session *s);
#endif
