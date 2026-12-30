// apple/inputs/captured.rs. The captured and ordinary constructors share a CoreEngine.
#include "session-product.h"
#include "window-entries.h"
#include "../base/host.h"

#if EXACT_IOS && !EXACT_APPLE_CANVAS
// The Swift host selects a symbol family when it builds the app. Only the calls
// that carry a shown identity or an asynchronous reply need distinct handling.
#define SHOWN(result, name, params, args)                                                         \
    extern result exact_session_##name params;                                                   \
    result exact_clock_shown_##name params {                                                     \
        return exact_session_##name args;                                                        \
    }

typedef void (*styled_measure)(const struct measure_run *, size_t, const struct measure_paragraph *,
                               const uint8_t *, size_t, float, struct scene_metrics *);
typedef void (*shown_plain_measure)(const uint8_t *, size_t, float, float, struct scene_metrics *);
typedef void (*identifier_receive)(void *, uint32_t, uint32_t, const uint8_t *, size_t);

#define CONSTRUCTOR(suffix, callback, factory, selection)                                          \
    void *exact_clock_shown_create##suffix(const uint8_t *bytes, size_t len, uint64_t id,            \
                                            float width, float height, float font, callback measure, \
                                            void *links) {                                         \
        return factory((struct u8_ref_size_pair){bytes, len}, id, width, height, font, measure,     \
                       links, selection);                                                          \
    }
#define CONSTRUCTORS(suffix, selection)                                                           \
    CONSTRUCTOR(suffix, shown_plain_measure, apple_create_selected, selection)                      \
    CONSTRUCTOR(_inputs##suffix, shown_plain_measure, apple_create_selected, selection)             \
    CONSTRUCTOR(_styled##suffix, styled_measure, apple_create_styled_selected, selection)           \
    CONSTRUCTOR(_styled_inputs##suffix, styled_measure, apple_create_styled_selected, selection)

CONSTRUCTORS(, nullptr)
CONSTRUCTORS(_back_guards, core_engine_core_engine_select_back_guards)
#if EXACT_NATIVE
static bool select_dialogs(struct core_engine_core_engine *engine, struct slice *error) {
    bool required;
    return core_engine_core_engine_select_dialog_commands(engine, &required, error);
}
CONSTRUCTORS(_dialogs, select_dialogs)
#endif
#undef CONSTRUCTORS
#undef CONSTRUCTOR

#define APP_CONSTRUCTOR(name, callback)                                                           \
    SHOWN(void *, name,                                                                          \
          (void *app, uint64_t id, bool primary, bool rooted, float width, float height, float font, \
           callback measure, void *links, const uint8_t *url, size_t len,                        \
           void *context, void (*wake)(void *), void (*drop)(void *)),                            \
          (app, id, primary, rooted, width, height, font, measure, links, url, len, context, wake, drop))

APP_CONSTRUCTOR(create_in_app, shown_plain_measure)
APP_CONSTRUCTOR(create_styled_in_app, styled_measure)
#undef APP_CONSTRUCTOR

SHOWN(bool, open, (void *s, const uint8_t *url, size_t len), (s, url, len))
SHOWN(bool, back, (void *s), (s))
SHOWN(bool, traverse, (void *s, struct acknowledgement shown, uint32_t outlet, uint64_t source,
                       uint64_t destination), (s, shown, outlet, source, destination))
SHOWN(bool, dismiss_modal, (void *s, uint64_t visit, uint32_t count), (s, visit, count))
SHOWN(bool, run, (void *s), (s))
SHOWN(void *, take, (void *s), (s))
SHOWN(const uint8_t *, error, (void *s, size_t *len), (s, len))
SHOWN(const uint8_t *, url, (void *s, size_t *len), (s, len))
SHOWN(bool, acknowledge, (void *s, const struct acknowledgement *ack), (s, ack))
SHOWN(bool, refuse, (void *s, const struct acknowledgement *ack), (s, ack))
SHOWN(uint32_t, take_host_commands, (void *s, void *context, void (*emit)(void *, uint32_t, uint32_t)),
      (s, context, emit))
SHOWN(uint32_t, acknowledge_host_commands,
      (void *s, const struct acknowledgement *shown, void *context, void (*emit)(void *, uint32_t, uint32_t)),
      (s, shown, context, emit))
SHOWN(const uint8_t *, drive, (void *s, const uint8_t *bytes, size_t len, size_t *count),
      (s, bytes, len, count))
SHOWN(bool, fixtures, (void *s, const uint8_t *bytes, size_t len), (s, bytes, len))
SHOWN(bool, resize, (void *s, float w, float h, float font), (s, w, h, font))
SHOWN(struct identifiers_cursor *, identifiers,
      (void *s, struct identifiers_cursor *cursor, void *context, identifier_receive receive),
      (s, cursor, context, receive))

void exact_clock_shown_free(void *s) {
    exact_session_free(s);
}

void exact_clock_shown_keep_turns(void *s) {
    exact_session_keep_turns(s);
}

void exact_clock_shown_take_haptics(void *s, void *context, void (*emit)(void *, uint8_t)) {
    exact_session_take_haptics(s, context, emit);
}

#if APPLE_SESSION_CLIPBOARD_WRITER
void exact_clock_shown_take_clipboard(void *s, void *context, void (*emit)(void *, const uint8_t *, size_t)) {
    exact_session_take_clipboard(s, context, emit);
}
#endif

#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
void exact_clock_shown_read_ranges(void *s, void *context,
                                   bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *),
                                   void (*release)(void *)) {
    exact_session_read_ranges(s, context, read, release);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC
SHOWN(struct inset_readers, inset_readers, (void *s), (s))
#endif

void exact_clock_shown_route_stops(void *s, void *context,
                                   void (*emit)(void *, uint32_t, size_t, const char *, double)) {
    exact_session_route_stops(s, context, emit);
}

void exact_clock_shown_sheet_preferences(void *s, void *context, void (*size)(void *, uint32_t, bool, double),
                                         void (*options)(void *, uint32_t, bool, const bool *, const bool *,
                                                         size_t)) {
    exact_session_sheet_preferences(s, context, size, options);
}

void exact_clock_shown_set_webpage_origin(void *s, const uint8_t *bytes, size_t len) {
    exact_session_set_webpage_origin(s, bytes, len);
}

void exact_clock_shown_set_dual_screen(void *s, bool dual) {
    exact_session_set_dual_screen(s, dual);
}

void exact_clock_shown_set_fold_geometry(void *s, bool dual, uint32_t x, uint32_t width) {
    exact_session_set_fold_geometry(s, dual, x, width);
}

SHOWN(bool, sync_auth_fence, (void *s), (s))
SHOWN(const uint8_t *, export_nav, (void *s, size_t *len), (s, len))
SHOWN(bool, restore_nav, (void *s, const uint8_t *bytes, size_t len), (s, bytes, len))
SHOWN(const uint8_t *, target_id, (void *s, size_t *len), (s, len))
SHOWN(uint32_t, take_window_intent,
      (void *s, const uint8_t **url, size_t *url_len, const uint8_t **target, size_t *target_len,
       bool *flag, uint64_t *epoch),
      (s, url, url_len, target, target_len, flag, epoch))

#if EXACT_NATIVE
SHOWN(bool, native_decision, (void *s, struct native_decision *out), (s, out))
SHOWN(int32_t, set_search_selection,
      (void *s, uint64_t visit, struct content_owner_id field, bool active), (s, visit, field, active))
SHOWN(int32_t, attach_inspector,
      (void *s, uint64_t visit, struct content_owner_id owner, bool active), (s, visit, owner, active))
SHOWN(int32_t, set_sheet_interaction,
      (void *s, uint64_t visit, struct content_owner_id owner, bool active), (s, visit, owner, active))
SHOWN(int32_t, set_modal_bounds, (void *s, uint32_t group, float w, float h), (s, group, w, h))
SHOWN(int32_t, update_owner,
      (void *s, struct content_owner_id owner, const struct owner_sample *sample), (s, owner, sample))
SHOWN(int32_t, update_owner_with_keyboard,
      (void *s, struct content_owner_id owner, const struct owner_sample *sample, float keyboard),
      (s, owner, sample, keyboard))
SHOWN(int32_t, update_controller,
      (void *s, struct content_owner_id owner, const struct owner_sample *sample,
       struct viewport_controller_margins margins, const float *keyboard),
      (s, owner, sample, margins, keyboard))
SHOWN(int32_t, update_controller_regions,
      (void *s, struct content_owner_id owner, const struct owner_sample *sample,
       struct viewport_controller_margins margins, const float *keyboard, const struct layout_regions *regions),
      (s, owner, sample, margins, keyboard, regions))
SHOWN(int32_t, update_controller_chain,
      (void *s, struct content_owner_id owner, const struct owner_sample *sample,
       struct viewport_controller_margins margins, const float *keyboard, const struct layout_regions *regions,
       const struct native_band *chain, size_t count),
      (s, owner, sample, margins, keyboard, regions, chain, count))
SHOWN(int32_t, update_controller_native,
      (void *s, struct content_owner_id owner, const struct owner_sample *sample,
       struct viewport_controller_margins margins, const float *keyboard, const struct layout_regions *regions,
       const struct native_band *chain, size_t count, const struct reserved_regions *reserved),
      (s, owner, sample, margins, keyboard, regions, chain, count, reserved))

SHOWN(int32_t, keyboard_settled, (void *s, float height), (s, height))
SHOWN(int32_t, resize_with_insets,
      (void *s, float w, float h, float font, struct safe_area_insets insets), (s, w, h, font, insets))
SHOWN(int32_t, resize_with_sample, (void *s, const struct viewport_sample *sample), (s, sample))
SHOWN(int32_t, resize_placed, (void *s, const struct viewport_sample *sample, float gap), (s, sample, gap))
SHOWN(int32_t, resize_placed_chain,
      (void *s, const struct viewport_sample *sample, float gap, const struct native_band *chain, size_t count),
      (s, sample, gap, chain, count))
SHOWN(int32_t, resize_native,
      (void *s, const struct viewport_sample *sample, float gap, const struct native_band *chain, size_t count,
       const struct reserved_regions *reserved),
      (s, sample, gap, chain, count, reserved))
SHOWN(int32_t, update_view_geometry,
      (void *s, uint64_t revision, struct content_owner_id id, const struct layout_regions *regions,
       const struct safe_area_insets *guide),
      (s, revision, id, regions, guide))
SHOWN(int32_t, update_scroll_geometry,
      (void *s, uint64_t revision, struct content_owner_id id, const struct scroll_measurement *sample),
      (s, revision, id, sample))
SHOWN(uint8_t, next_view_geometry, (void *s, size_t *cursor, struct content_owner_id *out), (s, cursor, out))
SHOWN(int32_t, next_scroll_sample,
      (void *s, size_t *cursor, struct content_owner_id *out, uint8_t *fields, struct scroll_measurement *prior),
      (s, cursor, out, fields, prior))
SHOWN(size_t, column_rects, (void *s, struct column_rect_c *out, size_t cap), (s, out, cap))
SHOWN(bool, scroll_terms,
      (void *s, uint64_t revision, uint32_t node, struct scroll_terms *out), (s, revision, node, out))
SHOWN(bool, scroll_padding,
      (void *s, uint64_t revision, uint32_t node, struct safe_area_insets *out), (s, revision, node, out))
SHOWN(bool, scroll_clearance,
      (void *s, uint64_t revision, uint32_t node, struct scroll_clearance *out), (s, revision, node, out))
SHOWN(bool, navigation_clearance,
      (void *s, uint64_t revision, uint32_t node, struct navigation_clearance *out), (s, revision, node, out))
SHOWN(bool, reads_native_hierarchy, (void *s, bool routed), (s, routed))
SHOWN(bool, viewport_cover, (void *s), (s))
SHOWN(uint64_t, viewport_layout_pass, (void *s), (s))
#endif
#undef SHOWN
#endif
