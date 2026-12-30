// apple/canvas/session.rs
#ifndef COMPILER_APPLE_CANVAS_SESSION_H
#define COMPILER_APPLE_CANVAS_SESSION_H
#include "apple.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "../core-engine/drawing-run.h"
typedef typeof(((struct platform_styled_measure *)0)->value) apple_canvas_measure;
void *apple_canvas_create(const uint8_t *bytes, size_t len, uint64_t id, struct api_viewport viewport,
                          apple_canvas_measure measure, void *links, double scale, uintptr_t wake,
                          void (*signal)(uintptr_t), void (*release)(uintptr_t), bool has_undrawn);

typedef struct session_state_core_engine_core_engine apple_canvas_base;
void apple_canvas_drop(apple_canvas_base *session);
struct core_drawing *apple_canvas_enter(apple_canvas_base *session);
void apple_canvas_leave(apple_canvas_base *session);
void apple_canvas_bind_http(apple_canvas_base *session, struct draw_stamp stamp);
void apple_canvas_kept_opened(apple_canvas_base *session);
bool apple_canvas_run(apple_canvas_base *session, bool *ran);
bool apple_canvas_open(apple_canvas_base *session, const uint8_t *bytes, size_t len);
enum verdict apple_canvas_viewport(apple_canvas_base *session,
                                   enum verdict (*report)(void *, struct core_engine_core_engine *),
                                   void *context);
#endif
#endif
