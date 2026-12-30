#ifndef EXACT_CORE_ENGINE_DRAW_RECORDS_H
#define EXACT_CORE_ENGINE_DRAW_RECORDS_H
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "core-engine.h"

struct draw_request {
    struct drawing_capability capability;
    struct draw_identity identity;
    struct slice surface;
    struct u8_list args;
    struct slice_list names;
    struct draw_box content;
    struct draw_environment environment;
    double scale, time_ms, mounted_ms;
    enum draw_cause cause;
    uint64_t recorder;
};

struct canvas_drawing {
    struct draw_identity identity;
    struct draw_box content;
    double scale;
    uint64_t revision;
    bool reset;
    struct draw_list list;
};

LIST(canvas_binding_list, struct canvas_binding);
LIST(draw_request_list, struct draw_request);
LIST(canvas_drawing_list, struct canvas_drawing);

struct draw_layout {
    struct draw_box content;
    struct draw_environment environment;
};
typedef bool (*draw_layout_reader)(const struct core_engine_core_engine *, struct u32_u32_pair,
                                   struct u32_option, struct draw_layout *);

void draw_records_observe(struct draw_records *self, struct canvas_binding_list live, double now_ms);
void draw_records_laid_out(struct draw_records *self, const struct core_engine_core_engine *core,
                           struct u32_option accent, draw_layout_reader read);
enum verdict draw_records_check_layout(struct draw_records *self, struct u32_u32_pair key,
                                       const struct draw_layout *inputs);
#if EXACT_APP_CALLS
void draw_records_wake(struct draw_records *self, struct slice_set resources);
enum verdict draw_records_check_resources(struct draw_records *self, struct u32_u32_pair key,
                                          const struct draw_resources_resources *resources);
#endif
bool draw_records_take(struct draw_records *self, uint64_t session, const struct draw_stamp *incarnation,
                       double scale, double time_ms,
#if EXACT_APP_CALLS
                       const struct draw_resources_resources *resources,
#endif
                       struct draw_request_list *out, struct slice *error);
void draw_records_queue_room(struct draw_records *self, size_t room);
struct u64_list draw_records_retirements(struct draw_records *self);
struct slice_option draw_records_surface_by_node(const struct draw_records *self, uint32_t node);
const struct draw_failure *draw_records_failure_by_node(const struct draw_records *self, uint32_t node);
enum verdict draw_records_check(const struct draw_records *self, struct u32_u32_pair key, uint64_t version);
enum verdict draw_records_deliver_checked(struct draw_records *self, struct u32_u32_pair key, struct api_reply reply);
#if EXACT_CANVAS_IMAGES
bool draw_records_mounting(const struct draw_records *self);
#endif
bool draw_records_ready(const struct draw_records *self);
struct canvas_drawing_list draw_records_publish(struct draw_records *self, uint64_t session,
                                               const struct draw_stamp *incarnation, double scale, uint64_t revision);
void draw_records_rescale(struct draw_records *self);
bool draw_records_waiting_for_scale(const struct draw_records *self);
void draw_records_repaint(struct draw_records *self);
#endif
#endif
