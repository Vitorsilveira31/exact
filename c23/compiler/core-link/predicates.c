// engine/core-link/src/predicates.rs
#include "core-link.h"

// The tab bar that a tab's bar is keyed by: the first tab seen and whether a second one or a tab
// outside a bar's arm shares it, and whether a remote icon is among its tabs.
struct predicates_bar {
    uint32_t first;
    bool many;
    bool photo;
};
MAP(predicates_bars, uint32_t, struct predicates_bar, u32_order);

static struct native_tabs predicates_select_tab_bars(const struct plan *p, bool photos,
                                                     bool (*include)(void *context, uint32_t), void *context);

// The row that encloses a node, with its id (`row` of predicates.rs).
static bool predicates_enclosing(const struct plan *p, const struct nodes_row *node, uint32_t *id,
                                 struct nodes_row *row) {
    struct u32_option parent = sites_enclosing_row(p, node);
    if (!parent.some)
        return false;
    *id = parent.value;
    *row = plan_node(p, parent.value);
    return true;
}

// Whether a node has the accessibility role `word`, where a binding of the role has no text of its own
// or has `word` as its text (`role` of predicates.rs).
static bool predicates_has_role(const struct plan *p, const struct nodes_row *node, struct slice word) {
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            continue;
        struct slice_option text = bindings_row_direct_text(*b, p);
        if (!text.some || slice_equal(text.value, word))
            return true;
    }
    return false;
}

// Whether a node is drawn by its own style or shows a vertical orientation (`drawn` of predicates.rs).
static bool predicates_drawn(const struct plan *p, const struct nodes_row *node) {
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        struct slice_option text = bindings_row_direct_text(*b, p);
        if (!text.some)
            continue;
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_APPEARANCE) && slice_is(text.value, "none"))
            return true;
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION)
            && slice_equal_ignore_case(text.value, TEXT("vertical")))
            return true;
    }
    return false;
}

static bool predicates_local_tab_icon(void *context, struct slice src) {
    (void)context;
    return slice_starts(src, TEXT("symbol:")) || native_tables_bundled_tab_icon(src);
}

static bool predicates_remote_tab_icon(void *context, struct slice src) {
    (void)context;
    return native_tables_remote_tab_icon(src);
}

// Collects whether a binding's words are all known, and whether one of them satisfies a predicate.
struct word_probe {
    bool (*pred)(void *context, struct slice);
    void *context;
    bool active;
};

static void predicates_probe_word(void *context, struct slice word) {
    struct word_probe *probe = context;
    probe->active |= probe->pred(probe->context, word);
}

// predicates.rs:51-53
bool predicates_any_native_tab_bar(const struct plan *p, bool (*include)(void *context, uint32_t),
                                   void *context) {
    return predicates_select_tab_bars(p, false, include, context).bar;
}

// predicates.rs:67-114
// Follows the engine's projection. A bound value counts for every word it can take.
static struct native_tabs predicates_select_tab_bars(const struct plan *p, bool photos,
                                                     bool (*include)(void *context, uint32_t),
                                                     void *context) {
    struct native_tabs found = {};
    uint32_t tabs = 0;
    EACH (r, p->routes)
        tabs += r->tab;
    if (tabs < 2)
        return found;
    struct predicates_bars bars = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *image = &p->nodes.at[i];
        if (image->node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        // A for inside an if has no direct node parent until the enclosing arm.
        uint32_t id;
        struct nodes_row tab;
        if (!predicates_enclosing(p, image, &id, &tab) || !predicates_has_role(p, &tab, TEXT("tab")))
            continue;
        uint32_t bar;
        struct nodes_row bar_row;
        if (!predicates_enclosing(p, &tab, &bar, &bar_row) || !include(context, bar)
            || !predicates_has_role(p, &bar_row, TEXT("tablist")) || predicates_drawn(p, &bar_row))
            continue;
        struct bindings_row_list bindings = sites_node_bindings(p, image);
        EACH (b, bindings) {
            if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_IMAGE_SOURCE))
                continue;
            bool local = predicates_any_word(p, *b, predicates_local_tab_icon, nullptr);
            bool remote = photos && predicates_any_word(p, *b, predicates_remote_tab_icon, nullptr);
            if (!local && !remote)
                continue;
            bool fresh;
            struct predicates_bar *state = predicates_bars_entry(&bars, bar, &fresh);
            if (fresh)
                *state = (struct predicates_bar){id, false, false};
            state->many |= id != state->first || (!tab.parent.some && tab.arm.some);
            state->photo |= remote;
            found.bar |= state->many;
            found.remote_icons |= state->many && state->photo;
        }
    }
    return found;
}

// predicates.rs:120-127
bool predicates_any_word(const struct plan *p, struct bindings_row b,
                         bool (*pred)(void *context, struct slice), void *context) {
    struct plan_value_option literal = computed_literal_value(p, b);
    if (literal.some) {
        struct slice_option text = plan_value_as_str(&literal.value);
        return text.some && pred(context, text.value);
    }
    struct word_probe probe = {pred, context, false};
    bool closed = code_closed_words(p, b, predicates_probe_word, &probe);
    return !closed || probe.active;
}
