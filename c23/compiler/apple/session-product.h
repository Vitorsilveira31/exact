#ifndef EXACT_APPLE_SESSION_PRODUCT_H
#define EXACT_APPLE_SESSION_PRODUCT_H
#include "apple.h"

#include "../model/verdict.h"
bool session_state_core_engine_core_engine_field_edit_queued(
    struct session_state_core_engine_core_engine *self, struct scene_target target);
void session_state_core_engine_core_engine_read_turns(struct session_state_core_engine_core_engine *self);
void session_state_core_engine_core_engine_finish_reading_turns(struct session_state_core_engine_core_engine *self);
bool session_state_core_engine_core_engine_record_acknowledgement(
    struct session_state_core_engine_core_engine *self, struct unit_slice_result result);
typedef bool (*apple_engine_selection)(struct core_engine_core_engine *, struct slice *);
void *apple_create_selected(struct u8_ref_size_pair bytes, uint64_t id, float width, float height,
                            float font, void (*measure)(const uint8_t *, size_t, float, float,
                                                        struct scene_metrics *),
                            void *links, apple_engine_selection select_engine);
void *apple_create_styled_selected(struct u8_ref_size_pair bytes, uint64_t id, float width, float height,
                                   float font, void (*measure)(const struct measure_run *, size_t,
                                                               const struct measure_paragraph *,
                                                               const uint8_t *, size_t, float,
                                                               struct scene_metrics *),
                                   void *links, apple_engine_selection select_engine);
uint32_t apple_request_limit(struct loaded_loaded_core_engine_core_engine_callback *loaded,
                             const struct exchange *x);
void *exact_session_take(void *raw);
bool apple_session_engine(struct u8_list bytes, uint64_t id, struct measurer *measure,
                          struct api_viewport viewport, bool check_seek,
                          struct core_engine_core_engine *out, struct slice *error);
#if EXACT_TEXT_ROOT
struct layout_driver *session_text_root(void);
#endif
struct core_plan_links session_product_links(void);
unsigned __int128 session_inspection_tables(void);
bool session_page_linked(void);
bool session_routes_linked(void);
struct measurer *session_plain_platform(struct api_platform *platform);
struct measurer *session_styled_platform(struct styled_platform *platform);

#if !EXACT_CORE_PRODUCT
#if APPLE_SESSION_TIER2_TEXT && EXACT_TIER2_TEXT
void tier2_text_install(struct core_engine_core_engine *engine, const struct plan *plan);
#endif
bool session_state_core_engine_core_engine_boot_selected(
    bool inputs, struct u8_list bytes, uint64_t id, struct api_viewport viewport,
    struct api_platform *measure, struct links_registry links,
    struct session_state_core_engine_core_engine *out, struct slice *error);
bool session_state_core_engine_core_engine_boot_styled_selected(
    bool inputs, struct u8_list bytes, uint64_t id, struct api_viewport viewport,
    struct styled_platform *measure, struct links_registry links,
    struct session_state_core_engine_core_engine *out, struct slice *error);
void links_registry_select_seek(struct links_registry *self);
#endif

bool session_state_core_engine_core_engine_open_bytes(
    struct session_state_core_engine_core_engine *self, const uint8_t *url, size_t len);
void session_state_core_engine_core_engine_keep_turns(struct session_state_core_engine_core_engine *self);
bool session_state_core_engine_core_engine_refuse_revision(
    struct session_state_core_engine_core_engine *self, struct acknowledgement ack);
bool session_state_core_engine_core_engine_dismiss_modal(
    struct session_state_core_engine_core_engine *self, uint64_t modal_root_visit, uint32_t count);
struct u8_list session_state_core_engine_core_engine_error_output(
    struct session_state_core_engine_core_engine *self);
void session_state_core_engine_core_engine_advance_live_clock(
    struct session_state_core_engine_core_engine *self);
#endif
