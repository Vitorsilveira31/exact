#ifndef APPLE_WINDOW_ENTRIES_H
#define APPLE_WINDOW_ENTRIES_H
#include "apple.h"

uint32_t window_deliver_host_commands(struct core_engine_core_engine *engine,
                                      struct acknowledgement_option shown, void *context,
                                      void (*receive)(void *, uint32_t, uint32_t));
struct slice_option window_read_optional_utf8(const uint8_t *bytes, size_t len);
struct slice_option window_read_utf8_slice(const uint8_t *bytes, size_t len);
int32_t exact_session_update_controller_native(void *raw, struct content_owner_id owner,
                                               const struct owner_sample *sample,
                                               struct viewport_controller_margins margins,
                                               const float *keyboard, const struct layout_regions *regions,
                                               const struct native_band *chain, size_t count,
                                               const struct reserved_regions *reserved);
#if EXACT_APPLE_WORLD
const uint8_t *window_write_surface_args_out(struct session_state_core_engine_core_engine *s,
                                             struct u8_list_option_u32_option_pair shown, size_t *len,
                                             uint32_t *pans_out);
bool window_write_surface_message_out(struct session_state_core_engine_core_engine *s,
                                      struct slice_slice_pair_option message, const uint8_t **target_out,
                                      size_t *target_len_out, const uint8_t **text_out, size_t *text_len_out);
#endif

struct u8_list session_state_core_engine_core_engine_drive_json(
    struct session_state_core_engine_core_engine *self, const uint8_t *bytes, size_t len);
struct u8_list session_state_core_engine_core_engine_url_output(
    struct session_state_core_engine_core_engine *self);
bool session_state_core_engine_core_engine_install_fixtures(
    struct session_state_core_engine_core_engine *self, const uint8_t *bytes, size_t len);

#endif
