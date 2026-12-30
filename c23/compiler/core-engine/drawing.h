// engine/core-engine/src/drawing.rs
#ifndef EXACT_CORE_ENGINE_DRAWING_H
#define EXACT_CORE_ENGINE_DRAWING_H
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "draw-records.h"

struct drawing_presentation {
    uint64_t session;
    struct literals_edit edit;
    struct boot_admitted admitted;
    struct publication_sites sites;
};

bool drawing_requires_draws(const struct plan *plan, struct slice_list drawers);
struct draw_incarnation drawing_incarnation(uint64_t session);
// On success the engine moves into out.
bool drawing_new(struct core_engine_core_engine *engine, struct draw_incarnation incarnation,
                 struct slice_list drawers, double scale, struct core_drawing *out, struct slice *error);
bool drawing_prepare_presentation(const struct core_drawing *self, struct plan *plan,
                                  struct drawing_presentation *out, struct slice *error);
bool drawing_apply_presentation(struct core_drawing *self, struct drawing_presentation *prepared,
                                struct slice *error);
bool drawing_set_backing_scale(struct core_drawing *self, double scale, struct slice *error);
const struct core_engine_core_engine *drawing_calling(const struct core_drawing *self);
bool drawing_set_platform_dark(struct core_drawing *self, bool dark);
bool drawing_set_platform_appearance(struct core_drawing *self, bool dark, struct u32_option accent);
struct slice_option drawing_draw_surface(const struct core_drawing *self, uint32_t node);
void drawing_draw_queue_room(struct core_drawing *self, size_t room);
#if EXACT_CANVAS_IMAGES
bool drawing_waiting_on_canvas_mount(const struct core_drawing *self);
enum verdict drawing_image_sizes(struct core_drawing *self, const struct snapshot_snapshot *snapshot,
                                 struct natural_image_size_list sizes, struct u8_list arena);
#endif
bool drawing_only(const struct core_drawing *self);
enum verdict drawing_after_verdict(struct core_drawing *self, enum verdict verdict);
enum verdict drawing_terminal_image_sizes(struct core_drawing *self, struct image_size_list sizes);
#if EXACT_NATIVE
bool drawing_acknowledge_canvas_dialogs(struct core_drawing *self, const struct canvas_acknowledgement *shown,
                                        struct dialog_command_list *out, enum verdict *error);
bool drawing_finish_journal_replay(struct core_drawing *self);
#endif
uint32_t drawing_scene_generation(const struct core_drawing *self);
bool drawing_for_incarnation(const struct canvas_acknowledgement *shown,
                             const struct draw_incarnation *incarnation, struct acknowledgement *out,
                             enum verdict *error);
bool drawing_check_ack(const struct core_drawing *self, struct acknowledgement shown, struct flight *out,
                       enum verdict *error);
bool drawing_settle_canvas(struct core_drawing *self, const struct canvas_acknowledgement *shown,
                           struct dialog_command_list *dialogs, enum verdict *error);
struct core_stamp_option drawing_current_stamp(const struct core_drawing *self);
bool drawing_stamp_equal(const struct core_stamp_option *a, const struct core_stamp_option *b);
struct canvas_binding_list drawing_evaluate_bindings(const struct core_drawing *self, struct slice_set names,
                                                     struct slot_id_u32_u32_triple_list *tracked,
                                                     bool *unnumbered);
void drawing_wake_ready(struct core_drawing *self);
struct drawing_capability drawing_wrap_ordinary(struct core_drawing *self, struct data_capability cap,
                                                struct slice target);
bool drawing_accepts_reply(const struct core_drawing *self, const struct drawing_capability *capability);
void drawing_committed_inputs(struct core_drawing *self);
bool drawing_try_skip_observe_after_run(const struct core_drawing *self);
bool drawing_inputs_for(const struct core_engine_core_engine *engine, struct u32_u32_pair key,
                        struct u32_option system_accent, struct draw_layout *out);
void drawing_refresh(struct core_drawing *self);
#endif
#endif
