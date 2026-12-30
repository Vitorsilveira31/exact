// engine/core-plan/src/icons.rs
#include "icons.h"

// icons.rs:7-9
struct slice icons_text(const struct plan *plan, struct str_id id) {
    if (id.value < plan->strings.count)
        return plan->strings.at[id.value];
    return TEXT("");
}

// icons.rs:13-21
// @ref LLP 1121 stage 14 C2 — the one path reader. Every caller gets the fill rule with the path,
// or None for a rule the SDK can't draw.
struct symbols_icon_option icons_icon_of(const struct plan *plan, const struct icons_row *row) {
    return symbols_icon_of_row(icons_text(plan, row->sf), icons_text(plan, row->view_box),
                               icons_text(plan, icon_path_id_raw_for_icon(row->path)),
                               icons_text(plan, row->svg));
}

// icons.rs:23-32
struct slice_option icons_resolve_source(const struct plan *plan, struct slice source) {
    struct slice name;
    if (!slice_strip_prefix(source, TEXT("symbol:"), &name))
        return (struct slice_option){};
    const struct icons_row *row = nullptr;
    struct slice sf;
    if (slice_strip_prefix(name, TEXT("sf/"), &sf)) {
        if (!sf.length)
            return (struct slice_option){};
        EACH (i, plan->icons) {
            if (slice_equal(icons_text(plan, i->sf), sf)) {
                row = i;
                break;
            }
        }
    } else {
        EACH (i, plan->icons) {
            if (slice_equal(icons_text(plan, i->name), name)) {
                row = i;
                break;
            }
        }
    }
    if (!row)
        return (struct slice_option){};
    struct symbols_icon_option icon = icons_icon_of(plan, row);
    if (!icon.some)
        return (struct slice_option){};
    return (struct slice_option){true, format("symbol:{}", symbols_icon_form(&icon.value))};
}
