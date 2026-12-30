// engine/core-plan/src/presentation/literals.rs and state/hooks.rs
#ifndef COMPILER_PRESENTATION_EDIT_H
#define COMPILER_PRESENTATION_EDIT_H
#include "core-plan.h"

#if EXACT_CANVAS_DRAW || EXACT_ENGINE_DEVELOPMENT
bool paint_rows_reads_body(struct paint_rows *paint, const struct plan *plan, uint32_t node);
#endif
#if EXACT_ENGINE_DEVELOPMENT
bool paint_rows_invalid_mounted_filter(struct paint_rows *paint, const struct plan *plan,
                                      uint32_t declaration, uint32_t index);
#endif
#if EXACT_CANVAS_DRAW
bool literals_interface(const struct plan *plan, struct plan *out, struct slice *error);
bool literals_text_interface(const struct plan *plan, struct plan *out, struct slice *error);
bool literals_edit_prepare(uint32_t select, struct plan *before, struct plan *after, struct core_plan_links links,
                           struct literals_edit *out, struct slice *error);
bool state_session_apply_presentation(bool data, uint32_t select, struct state_session *self,
                                      struct literals_edit edit, struct core_plan_links links,
                                      struct slot_id_list roots, struct slice *error);
#endif
#endif
