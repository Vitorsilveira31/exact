// engine/core-plan/src/sites.rs
#include "core-plan.h"

// sites.rs:806-812
bool sites_needs_toggle(const struct plan *p) {
    EACH (n, p->nodes) {
        struct layout_kind_option kind = sites_form_control(p, n);
        if (kind.some && (kind.value == LAYOUT_KIND_CHECKBOX || kind.value == LAYOUT_KIND_SWITCH)) {
            struct slice_option type = sites_literal_text(p, n, GENERATED_PROP_ID_TYPE);
            if (!(type.some && slice_is(type.value, "radio")))
                return true;
        }
    }
    return false;
}

// sites.rs:892-894
bool sites_needs_slider(const struct plan *p) {
    return sites_range_inputs(p).count > 0;
}
