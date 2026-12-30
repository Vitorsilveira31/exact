// engine/core/src/layout_seam/session.rs
#include "../core.h"

// session.rs:617-634
// Encoded Tier-2 glyph lines from the installed layout driver, when present.
struct slice_option core_session_glyph_lines(const struct core_session *self, struct slot_id id) {
    struct layout_driver *driver = self->layout_links.driver;
    if (!driver)
        return (struct slice_option){};
    const struct computed_style *style = layout_seam_style(&self->layout, id);
    uint8_t deco = 0;
    if (style) {
#if EXACT_TYPOGRAPHY
        deco = computed_style_effective_decoration(style);
#else
        deco = computed_style_text_decoration_line(style);
#endif
    }
    return driver->glyph_lines_styled(driver->self, id, deco);
}

struct set_env_revision_call {
    uint64_t rev;
};

static bool set_env_revision_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    const struct set_env_revision_call *call = context;
    (void)error;
    struct core_session *session = turn->session;
    struct layout_driver *driver = session->layout_links.driver;
    if (driver)
        driver->set_env_revision(driver->self, call->rev);
    session->layout.needs_flush = true;
    return true;
}

// session.rs:639-650
// Advance the layout driver's host environment revision and immediately re-shape and flush settled
// layout, so subsequent scene publication sees the updated glyph lines (`LLP 1236.000` D4).
void core_session_set_layout_env_revision(struct core_session *self, uint64_t rev) {
    if (!self->layout_links.driver)
        return;
    struct set_env_revision_call call = {rev};
    struct core_verdict verdict = {};
    (void)core_session_turn_unit(self, set_env_revision_turn, &call, &verdict);
}
