// engine/core-engine/src/anchors.rs
#include "core-engine.h"

static struct slice_option anchors_name_text(struct set *columns, enum generated_prop_id prop) {
    const struct columns_value *value = columns->get(columns->self, prop);
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return (struct slice_option){};
    struct slice text;
    struct core_fault error;
    if (!scene_delta_text_try_string(&value->str, &text, &error))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// anchors.rs:11-17
struct slice_option_x2_option anchors_names(struct set *columns) {
    struct slice_option_x2 names = {};
    names.at[0] = anchors_name_text(columns, GENERATED_PROP_ID_ANCHOR_NAME);
    names.at[1] = anchors_name_text(columns, GENERATED_PROP_ID_POSITION_ANCHOR);
    if (!names.at[0].some && !names.at[1].some)
        return (struct slice_option_x2_option){};
    return (struct slice_option_x2_option){true, names};
}

// The scope of one popover: the closest popover or dialog around a node is `above`.
struct anchors_scope {
    uint32_t popover;
    struct u32_option (*above)(void *context, uint32_t);
    void *context;
};

// A box in this popover, or in another that can be closed, is no place to stand.
static bool anchors_outside(const struct anchors_scope *scope, uint32_t node) {
    struct u32_option ancestor = scope->above(scope->context, scope->popover);
    if (node == scope->popover)
        return false;
    struct u32_option up = scope->above(scope->context, node);
    if (!up.some)
        return true;
    for (; ancestor.some; ancestor = scope->above(scope->context, ancestor.value))
        if (ancestor.value == up.value)
            return true;
    return false;
}

// The box of a name with these rows: as in CSS, the last one in tree order that is outside wins.
static bool anchors_box(struct u32_slice_option_x2_ref_slice_list_triple_list nodes, struct slice name,
                        struct slice_list rows, const struct anchors_scope *scope, uint32_t *box) {
    for (uint32_t i = nodes.count; i-- > 0;) {
        const struct u32_slice_option_x2_ref_slice_list_triple *node = &nodes.at[i];
        const struct slice_option *node_name = &node->second->at[0];
        if (!node_name->some || !slice_equal(node_name->value, name))
            continue;
        if (!slice_list_equal(node->third, rows) || !anchors_outside(scope, node->first))
            continue;
        *box = node->first;
        return true;
    }
    return false;
}

// anchors.rs:21-48
struct u32_u32_pair_list anchors_resolve(struct u32_slice_option_x2_ref_slice_list_triple_list nodes,
                                         struct u32_option (*above)(void *context, uint32_t), void *context) {
    struct u32_u32_pair_list out = {};
    EACH (popover, nodes) {
        if (!popover->second->at[1].some)
            continue;
        struct slice name = popover->second->at[1].value;
        struct anchors_scope scope = {popover->first, above, context};
        for (uint32_t n = popover->third.count + 1; n-- > 0;) {
            uint32_t box;
            if (anchors_box(nodes, name, SUBLIST(popover->third, 0, n), &scope, &box)) {
                PUSH(&out, {popover->first, box});
                break;
            }
        }
    }
    return out;
}
