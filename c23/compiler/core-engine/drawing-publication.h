// engine/core-engine/src/drawing.rs and engine/api/src/drawing.rs
#ifndef EXACT_CORE_ENGINE_DRAWING_PUBLICATION_H
#define EXACT_CORE_ENGINE_DRAWING_PUBLICATION_H
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "draw-records.h"

struct canvas_publication {
    struct scene_revision scene;
    struct canvas_drawing_list drawings;
    struct canvas_acknowledgement acknowledgement;
};
struct canvas_publication_option {
    bool some;
    struct canvas_publication value;
};

// Sparse terminal metadata belongs to the display host. Native hosts take the scene directly.
struct terminal_companion {
    uint64_t revision;
    void *context;
    bool (*take_revision_with_display)(struct core_engine_core_engine *core,
                                       struct terminal_companion *display, struct scene_revision_option *out,
                                       struct slice *error);
    void (*extract)(struct core_engine_core_engine *core, struct terminal_companion *display,
                    uint64_t revision);
};

enum verdict drawing_draw_reply(struct core_drawing *self, const struct draw_identity *identity,
                                struct api_reply reply);
enum verdict drawing_check_draw_reply(struct core_drawing *self, struct u32_u32_pair key, uint64_t version);
enum verdict drawing_drain_events(struct core_drawing *self);
enum verdict drawing_update_viewport(struct core_drawing *self,
                                     enum verdict (*update)(struct core_engine_core_engine *, void *),
                                     void *context);
enum verdict drawing_resize_placed(struct core_drawing *self, struct viewport_sample sample, float gap);
enum verdict drawing_resize_placed_chain(struct core_drawing *self, struct viewport_sample sample, float gap,
                                         struct native_band_list bands);
enum verdict drawing_resize_native(struct core_drawing *self, struct viewport_sample sample, float gap,
                                   struct native_report bands);
enum verdict drawing_keyboard_settled(struct core_drawing *self, float height);
bool drawing_take_canvas_with_display(struct core_drawing *self, struct terminal_companion *display,
                                      struct canvas_publication_option *out, struct slice *error);
bool drawing_take_canvas_with_bindings(struct core_drawing *self, struct terminal_companion *display,
                                       struct slice_set providers, struct canvas_binding_list *bindings,
                                       struct canvas_publication_option *out, struct slice *error);
bool drawing_take_canvas_revision(struct core_drawing *self, struct canvas_publication_option *out,
                                  struct slice *error);
bool drawing_take_draws(struct core_drawing *self, struct draw_request_list *out, struct slice *error);
struct u64_list drawing_take_draw_retirements(struct core_drawing *self);
const struct draw_failure *drawing_draw_failure(const struct core_drawing *self, uint32_t node);
enum verdict drawing_acknowledge_canvas(struct core_drawing *self,
                                        const struct canvas_acknowledgement *shown);
enum verdict drawing_refuse_canvas(struct core_drawing *self, const struct canvas_acknowledgement *shown);
#endif
#endif
