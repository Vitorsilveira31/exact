// engine/core-engine/src/input_scroll.rs
#include "scroll-input.h"

// input_scroll.rs:58-64
// Whether a list holds only the rows near its port.
bool core_engine_core_engine_holds_window(struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    return mounted.some && state_session_window_position(mounted.value.first, mounted.value.second).some;
}

// input_scroll.rs:68-82
// Safe scroll-offset interval over which active drag/deceleration frames need not wake the
// engine.
struct f64_f64_pair_option core_engine_core_engine_scroll_quiet_interval(
    struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return (struct f64_f64_pair_option){};
    struct state_session *session = mounted.value.first;
    struct slot_id id = mounted.value.second;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some)
        return (struct f64_f64_pair_option){};
    if (site.value.first != SCENE_KIND_SCROLL || state_session_handler(session, id, EVENT_KIND_SCROLL).some)
        return (struct f64_f64_pair_option){};
    // An action can ask for the position in the middle of a gesture.
    if (core_engine_core_engine_reads_scroll_metrics(self) || state_session_moves_visible_rows(session, id))
        return (struct f64_f64_pair_option){};
    if (state_session_window_position(session, id).some)
        return state_session_window_quiet_interval(session, id);
    return (struct f64_f64_pair_option){true, {-INFINITY, INFINITY}};
}

#if EXACT_NATIVE
// input_scroll.rs:85-88
struct f64_f64_pair_option core_engine_core_engine_scroll_coast_interval(
    struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return (struct f64_f64_pair_option){};
    return state_session_window_coast_interval(mounted.value.first, mounted.value.second);
}
#endif

// input_scroll.rs:138-157
// Settle an initial or resized virtualized viewport on its engine owner, before freezing the
// revision. No additional host input or action fires.
bool core_engine_core_engine_prepare_list_viewports(struct core_engine_core_engine *self,
                                                    enum verdict *error) {
    // A linked AppKit worker prepares the target window once in place_lists.
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (self->view.places_lists.some)
        return true;
#endif
    if (!self->session.some)
        return true;
    struct state_session *session = &self->session.value;
    if (!host_publication_has_scene(&self->view.status, state_session_core(session)))
        return true;
    struct slot_id_list lists = state_session_virtualized_list_slots(session);
    EACH (id, lists) {
        if (!core_engine_core_engine_prepare_list_viewport(self, *id, false, error))
            return false;
    }
    return true;
}

// input_scroll.rs:233-239
// A list's logical row count and end tolerance, for a host's native inset rules. Its placement
// reaches the host as scene requests (LLP 1172.002.001).
struct list_rows_option core_engine_core_engine_list_rows(struct core_engine_core_engine *self,
                                                          uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return (struct list_rows_option){};
    return state_session_list_rows(mounted.value.first, mounted.value.second);
}

// input_scroll.rs:242-247
// Mark whether subsequent scroll reports come from active user interaction.
void core_engine_core_engine_set_scroll_interactive(struct core_engine_core_engine *self,
                                                    bool _active) {
#if EXACT_NATIVE
    self->view.scroll_live = _active;
#else
    (void)self;
    (void)_active;
#endif
}

#if EXACT_NATIVE
// input_scroll.rs:280-287
// Apply placement requests to the session's windowed lists: the host consumes them (LLP
// 1172.002.001), and `pixel` is its points per physical pixel, or zero when unknown. A host that
// does not leaves every list as it reports.
void core_engine_core_engine_set_list_placement(struct core_engine_core_engine *self, bool on,
                                                double pixel) {
    double points = isfinite(pixel) && pixel > 0. ? pixel : PIXEL;
    self->view.places_lists = on ? (struct f64_option){true, points} : (struct f64_option){};
}
#endif

// input_scroll.rs:342-364
// The axis of a scalar host observation (LLP 1172.002 E7). A measured list reports its vertical
// window even when a row overflows sideways.
bool core_engine_core_engine_reports_scroll_x(struct core_engine_core_engine *self, uint32_t node) {
    // The scroll listener of the list, when it has one and does not hold a window.
    const struct computed_style *listener = nullptr;
    // A list inside a shelf shows other rows as the shelf moves.
    const struct computed_style *moves = nullptr;
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (mounted.some) {
        struct state_session *session = mounted.value.first;
        struct slot_id id = mounted.value.second;
        bool listened = state_session_handler(session, id, EVENT_KIND_SCROLL).some
                        || state_session_handler(session, id, EVENT_KIND_SCROLLEND).some
                        || state_session_handler(session, id, EVENT_KIND_SCROLLSNAPCHANGE).some
                        || core_engine_core_engine_swipe_toggle(session, id).some;
        if (listened && !state_session_window_position(session, id).some)
            listener = core_session_computed_style(state_session_core(session), id);
        if (state_session_moves_visible_rows(session, id)
            && !core_engine_core_engine_holds_window(self, node))
            moves = core_session_computed_style(state_session_core(session), id);
    }
    return (listener && computed_style_horizontal_scroll(listener))
           || (moves && computed_style_horizontal_scroll(moves));
}
