// engine/core-engine/src/drawing.rs
#ifndef EXACT_CORE_ENGINE_DRAWING_RUN_H
#define EXACT_CORE_ENGINE_DRAWING_RUN_H
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "drawing-publication.h"

struct api_work_drawing_capability {
    struct drawing_capability capability;
    struct slice target, method, url;
    struct slice_slice_pair_list headers;
    struct u8_list body;
    bool forced, cacheable;
};
LIST(api_work_drawing_capability_list, struct api_work_drawing_capability);

struct capability_info drawing_info(const struct drawing_capability *cap);
struct slice drawing_url(struct core_drawing *self);
struct api_turn_list drawing_turns(struct core_drawing *self, uint64_t from);
uint64_t drawing_next_turn_index(struct core_drawing *self);
void drawing_forget_turns(struct core_drawing *self, uint64_t before);
enum verdict drawing_post(struct core_drawing *self, struct api_event event);
// False leaves the event with the worker to retry once the queue has room.
bool drawing_post_worker(struct core_drawing *self, struct api_event event, struct arrival_option arrival,
                         enum verdict *out);
enum verdict drawing_run(struct core_drawing *self);
bool drawing_sync(struct core_drawing *self, struct api_question question, struct answered *out,
                  enum verdict *error);
enum verdict drawing_record_external_delivery(struct core_drawing *self, uint64_t ticket, enum verdict verdict);
enum verdict drawing_deliver(struct core_drawing *self, const struct drawing_capability *cap,
                             struct api_reply reply);
struct api_work_drawing_capability_list drawing_take_work(struct core_drawing *self);
struct api_call_drawing_capability_list drawing_take_calls(struct core_drawing *self);
struct u64_list drawing_take_cancelled(struct core_drawing *self);
enum verdict drawing_resize(struct core_drawing *self, struct api_viewport viewport);
#if EXACT_NATIVE
enum verdict drawing_resize_with_insets(struct core_drawing *self, struct api_viewport viewport,
                                        struct safe_area_insets insets);
enum verdict drawing_resize_with_window_insets(struct core_drawing *self, struct api_viewport viewport,
                                               struct safe_area_insets insets, struct window_insets window);
enum verdict drawing_resize_with_sample(struct core_drawing *self, struct viewport_sample sample);
#endif
enum verdict drawing_acknowledge(struct core_drawing *self, struct acknowledgement shown);
enum verdict drawing_refuse(struct core_drawing *self, struct acknowledgement shown);
bool drawing_take_revision(struct core_drawing *self, struct scene_revision_option *out, struct slice *error);
bool drawing_open(struct core_drawing *self, struct slice url, struct slice *out, struct model_refusal *error);

enum verdict drawing_live_clock(struct core_drawing *self, double (*clock)(void *), void *context);
enum verdict drawing_present_frames(struct core_drawing *self, double interval_ms);
struct deadline_option drawing_deadline(struct core_drawing *self);
struct armed_deadline_option drawing_armed_deadline(struct core_drawing *self);
enum verdict drawing_post_deadline(struct core_drawing *self, struct armed_deadline arm, double now_ms);
struct shown_identity drawing_shown_identity(struct core_drawing *self);
enum verdict drawing_post_shown(struct core_drawing *self, struct shown_identity identity, uint64_t revision,
                                uint32_t generation, struct shown_input input);

uint64_t drawing_lifecycle_session(struct core_drawing *self);
size_t drawing_lifecycle_posted_len(const struct core_drawing *self);
bool drawing_lifecycle_clock_selected(const struct core_drawing *self);
struct u64_option drawing_lifecycle_queued_wake_owner(const struct core_drawing *self);
struct api_turn_list drawing_lifecycle_turns_from_mut(struct core_drawing *self, uint64_t from);
enum verdict core_engine_core_engine_resize_viewport_posted(struct core_engine_core_engine *self,
                                                            struct api_viewport viewport);
enum verdict drawing_apply_posted_viewport(struct core_drawing *self, struct api_viewport viewport);

struct drawing_lifecycle {
    struct core_drawing *engine;
    bool suspended, presented;
};
bool drawing_lifecycle_take_draws(struct drawing_lifecycle *self, struct draw_request_list *out,
                                  struct slice *error);
struct u64_list drawing_lifecycle_take_draw_retirements(struct drawing_lifecycle *self);
const struct draw_failure *drawing_lifecycle_draw_failure(const struct drawing_lifecycle *self, uint32_t node);
bool drawing_lifecycle_take_canvas_revision(struct drawing_lifecycle *self,
                                            struct canvas_publication_option *out, struct slice *error);
enum verdict drawing_lifecycle_acknowledge_canvas(struct drawing_lifecycle *self,
                                                  const struct canvas_acknowledgement *shown);
enum verdict drawing_lifecycle_refuse_canvas(struct drawing_lifecycle *self,
                                             const struct canvas_acknowledgement *shown);
#if EXACT_NATIVE
bool drawing_lifecycle_acknowledge_canvas_dialogs(struct drawing_lifecycle *self,
                                                  const struct canvas_acknowledgement *shown,
                                                  struct dialog_command_list *out, enum verdict *error);
#endif
#endif
#endif
