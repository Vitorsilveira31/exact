// contract/cli/src/press_detail.rs
#include "driver.h"

struct press_word {
    struct slice word;
    bool found;
};

static void press_note_word(void *context, struct slice text) {
    struct press_word *w = context;
    w->found |= slice_equal(text, w->word);
}

// Whether a binding of the node for `prop` may be `word`: a binding whose text is not closed may be anything.
static bool press_can_be(const struct plan *plan, const struct nodes_row *node, enum generated_prop_id prop,
                         struct slice word) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*b, prop))
            continue;
        struct press_word w = {word, false};
        bool closed = code_closed_string_words(plan, *b, press_note_word, &w);
        if (!closed || w.found)
            return true;
    }
    return false;
}

static bool press_role(const struct plan *plan, const struct nodes_row *node, struct slice word) {
    return press_can_be(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE, word);
}

static bool press_has(const struct plan *plan, const struct nodes_row *node, enum generated_prop_id prop) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*b, prop))
            return true;
    }
    return false;
}

static bool press_custom(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_style(*b, GENERATED_STYLE_ID_APPEARANCE))
            continue;
        struct slice_option text = bindings_row_direct_text(*b, plan);
        if (text.some && slice_is(text.value, "none"))
            return true;
    }
    return false;
}

static bool press_vertical(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION))
            continue;
        struct slice_option text = bindings_row_direct_text(*b, plan);
        if (text.some && slice_is(text.value, "vertical"))
            return true;
    }
    return false;
}

static bool press_glass_interactive_off(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_GLASS_INTERACTIVE))
            continue;
        struct plan_value_option value = computed_literal_value(plan, *b);
        if (value.some && value.value.kind == PLAN_VALUE_BOOL && !value.value.bool_)
            return true;
    }
    return false;
}

// Whether the nearest route above the node that has a navigation key has no navigation bar, or one that is
// auto, transparent, clear or opaque.
static bool press_navigation_route(const struct plan *plan, const struct nodes_row *root) {
    EACH (id, mounts_ancestor_nodes(plan, root->parent, root->arm)) {
        struct nodes_row route = plan_node(plan, *id);
        if (!press_has(plan, &route, GENERATED_PROP_ID_NAVIGATION_KEY))
            continue;
        return !press_has(plan, &route, GENERATED_PROP_ID_NAVIGATION_BAR)
               || press_can_be(plan, &route, GENERATED_PROP_ID_NAVIGATION_BAR, TEXT("auto"))
               || press_can_be(plan, &route, GENERATED_PROP_ID_NAVIGATION_BAR, TEXT("transparent"))
               || press_can_be(plan, &route, GENERATED_PROP_ID_NAVIGATION_BAR, TEXT("clear"))
               || press_can_be(plan, &route, GENERATED_PROP_ID_NAVIGATION_BAR, TEXT("opaque"));
    }
    return false;
}

static bool press_reads(void *context, uint32_t id) {
    return u32_set_has(*(struct u32_set *)context, id);
}

static bool press_is_parent(void *context, uint32_t bar) {
    return bar == *(uint32_t *)context;
}

// press_detail.rs:7-99
struct size_slice_pair_option press_detail_unsupported(const struct plan *plan, struct u32_set readers,
                                                       struct slice target) {
    EACH (listener, native_tables_listeners(plan, EVENT_KIND_PRESS)) {
        const struct nodes_row *node = &listener->second;
        uint32_t id = listener->first;
        struct handlers_row_ref_list presses = {};
        EACH (handler_id, handlers_range_iter(node->handlers)) {
            const struct handlers_row *handler = plan_handler(plan, *handler_id);
            if (handler->event == EVENT_KIND_PRESS)
                PUSH(&presses, handler);
        }
        if (!plan_takes_record(plan, presses, 0, press_reads, &readers))
            continue;
        bool ios = slice_is(target, "ios");
        if (ios && node->node_type == GENERATED_NODE_TYPE_CONTROL
            && press_can_be(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("switch")))
            return (struct size_slice_pair_option){true, {(size_t)id, TEXT("switch")}};
        if (ios
            && (press_can_be(plan, node, GENERATED_PROP_ID_BACKGROUND_MATERIAL, TEXT("glass"))
                || press_can_be(plan, node, GENERATED_PROP_ID_BACKGROUND_MATERIAL, TEXT("glass-clear")))
            && !press_glass_interactive_off(plan, node))
            return (struct size_slice_pair_option){true, {(size_t)id, TEXT("interactive glass button")}};
        EACH (parent, mounts_ancestor_nodes(plan, node->parent, node->arm)) {
            struct nodes_row root = plan_node(plan, *parent);
            bool popover = press_has(plan, &root, GENERATED_PROP_ID_POPOVER);
            struct slice kind = {};
            if ((popover || press_can_be(plan, &root, GENERATED_PROP_ID_SEMANTIC_TAG, TEXT("dialog")))
                && press_role(plan, &root, TEXT("alertdialog"))) {
                kind = TEXT("alert action");
            } else if (!ios) {
                continue;
            } else if (press_role(plan, &root, TEXT("tablist"))
                       && press_can_be(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("tab"))
                       && !press_vertical(plan, &root)
                       && predicates_any_native_tab_bar(plan, press_is_parent, parent)) {
                kind = TEXT("tab bar item");
            } else if (press_role(plan, &root, TEXT("radiogroup"))
                       && press_can_be(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("radio"))
                       && !press_custom(plan, &root) && !press_custom(plan, node)) {
                kind = TEXT("segmented radio button");
            } else if (popover && press_role(plan, &root, TEXT("menu"))) {
                kind = TEXT("menu action");
            } else if (press_can_be(plan, &root, GENERATED_PROP_ID_TOOLBAR_PLACEMENT, TEXT("bottom"))
                       && press_role(plan, &root, TEXT("toolbar"))) {
                kind = TEXT("toolbar item");
            } else if (press_can_be(plan, &root, GENERATED_PROP_ID_SEMANTIC_TAG, TEXT("header"))
                       && press_navigation_route(plan, &root)) {
                kind = TEXT("navigation item");
            } else {
                continue;
            }
            return (struct size_slice_pair_option){true, {(size_t)id, kind}};
        }
    }
    return (struct size_slice_pair_option){};
}
