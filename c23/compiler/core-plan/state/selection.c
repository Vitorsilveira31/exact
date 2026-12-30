// engine/core-plan/src/state/selection.rs
#include "../core-plan.h"

static bool selection_session_tables(const struct plan *p);

// selection.rs:6-30
struct plan_value_list selection_event_args(enum event_kind kind, struct plan_value_list args,
                                            size_t remaining) {
    // Component arguments are bound first. Reorder always supplies item and
    // neighbour, and a pan its velocity.
    size_t count = args.count;
    switch (kind) {
    case EVENT_KIND_POINTERDOWN:
    case EVENT_KIND_POINTERMOVE:
    case EVENT_KIND_POINTERUP:
    case EVENT_KIND_POINTERCANCEL:
    case EVENT_KIND_CONTEXTMENU:
    case EVENT_KIND_WHEEL:
    case EVENT_KIND_HISTORYSWIPE:
        if (remaining == 0)
            count = 0;
        break;
    case EVENT_KIND_INPUT:
    case EVENT_KIND_CHANGE:
    case EVENT_KIND_SELECTIONCHANGE:
    case EVENT_KIND_COMPOSITIONSTART:
    case EVENT_KIND_COMPOSITIONEND:
    case EVENT_KIND_DBLCLICK:
    case EVENT_KIND_HOVER:
        count = remaining;
        break;
#if EXACT_GEOMETRY_OBSERVERS
    case EVENT_KIND_RESIZE:
    case EVENT_KIND_INTERSECT:
        count = remaining;
        break;
#endif
    case EVENT_KIND_REORDERDROP:
    case EVENT_KIND_PANRELEASE:
        count = remaining > 2 ? remaining : 2;
        break;
    default:
        break;
    }
    return SUBLIST(args, 0, args.count < count ? args.count : count);
}

// selection.rs:32-41
static bool selection_session_tables(const struct plan *p) {
    return p->regions.count || p->component_defs.count || p->component_uses.count || p->slots.count
           || p->resources.count || p->actions.count || p->derives.count || p->timers.count;
}

// selection.rs:43-44
// Admission and the link generator use the same proof. The only box must be a text leaf with no authored
// style or changing content.
// selection.rs:45-60
bool selection_plain_text_root(const struct plan *p) {
    if (p->nodes.count != 1 || selection_session_tables(p) || p->router.some)
        return false;
    struct nodes_row root = plan_node(p, 0);
    if (root.node_type != GENERATED_NODE_TYPE_TEXT || root.handlers.len != 0 || root.bindings.len != 1)
        return false;
    for (uint32_t id = root.bindings.start; id < root.bindings.start + root.bindings.len; id++) {
        struct bindings_row b = plan_binding(p, id);
        if (b.kind != BINDING_KIND_PROP || b.id != GENERATED_PROP_ID_TEXT
            || !bytecode_direct(plan_code_at(p, b.expr), OPCODE_STR).some)
            return false;
    }
    return true;
}

// selection.rs:62
// Whether a plan needs a session; `opcodes` is the links' admitted opcode names.
// selection.rs:63-70
bool selection_needs_session(const struct plan *p, struct slice_size_map usage,
                             bool (*opcodes)(struct slice)) {
    if (selection_session_tables(p))
        return true;
    EACH (entry, usage) {
        struct slice kind = {}, name = {};
        if (!slice_split_once(entry->key, TEXT("."), &kind, &name))
            continue;
        if (slice_is(kind, "prop") && !slice_is(name, "text"))
            return true;
        if (slice_is(kind, "opcode") && !slice_in(name, "Str", "Number", "Return") && opcodes(name))
            return true;
    }
    return false;
}

#if !EXACT_TIER2_TEXT
// selection.rs:72-74
// Single-chain layout driver pipeline (`LLP 1236.000` D1): constructs or adopts the driver once, then runs
// `grid -> math -> typography` identically for generated Tier-1, generated Tier-2, dynamic Tier-1, dynamic Tier-2,
// and terminal.
// selection.rs:75-104
bool selection_build_layout_driver(const struct plan *p, struct core_plan_links links,
                                   struct layout_driver *override_driver, struct layout_driver **out,
                                   struct slice *error) {
    struct layout_driver *driver = nullptr;
    if (override_driver)
        driver = override_driver;
    else if (links.layout)
        driver = links.layout();
    else {
        *out = nullptr;
        return true;
    }
    const struct style_unit *styles = links.styles;
    if (styles && styles->grid.some) {
        struct layout_driver *next = nullptr;
        TRY(styles->grid.value.configure(p, driver, &next, error));
        driver = next;
    }
    if (styles && styles->math) {
        struct layout_driver *next = nullptr;
        TRY(styles->math(driver, &next, error));
        driver = next;
    }
    if (styles && styles->typography && (links.product.some || style_selection_measures_typography(p))) {
        struct layout_driver *next = nullptr;
        TRY(styles->typography(driver, &next, error));
        driver = next;
    }
    *out = driver;
    return true;
}
#else
// selection.rs:72-74
// Single-chain layout driver pipeline (`LLP 1236.000` D1): constructs or adopts the driver once, attaches
// an optional Tier-2 shaper hook, then runs `grid -> math -> typography` identically for generated Tier-1,
// generated Tier-2, dynamic Tier-1, dynamic Tier-2, and terminal.
// selection.rs:75-104
bool selection_build_layout_driver(const struct plan *p, struct core_plan_links links,
                                   struct layout_driver *override_driver,
                                   bool (*shaper_hook)(void *context, struct layout_driver *,
                                                       struct layout_driver **out, struct slice *error),
                                   void *context, struct layout_driver **out, struct slice *error) {
    struct layout_driver *driver = nullptr;
    if (override_driver)
        driver = override_driver;
    else if (links.layout)
        driver = links.layout();
    else {
        *out = nullptr;
        return true;
    }
    if (shaper_hook) {
        struct layout_driver *next = nullptr;
        TRY(shaper_hook(context, driver, &next, error));
        driver = next;
    }
    const struct style_unit *styles = links.styles;
    if (styles && styles->grid.some) {
        struct layout_driver *next = nullptr;
        TRY(styles->grid.value.configure(p, driver, &next, error));
        driver = next;
    }
    if (styles && styles->math) {
        struct layout_driver *next = nullptr;
        TRY(styles->math(driver, &next, error));
        driver = next;
    }
    if (styles && styles->typography && (links.product.some || style_selection_measures_typography(p))) {
        struct layout_driver *next = nullptr;
        TRY(styles->typography(driver, &next, error));
        driver = next;
    }
    *out = driver;
    return true;
}
#endif
