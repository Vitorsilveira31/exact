// engine/core-engine/src/native/details.rs
#include "../core-engine.h"

LIST(details_group_list, struct details_group);

#if EXACT_NATIVE && EXACT_INVOKERS
// Each term with its descriptions in a `dl`, as in `4,5:6 7:8`.
struct slice details_groups(const struct reader_projection *reader, struct slot_id list) {
    struct details_group_list groups = {};
    PUSH(&groups, (struct details_group){});
    struct slot_id_list pending = {};
    PUSH(&pending, list);
    for (struct slot_id *top; (top = POP(&pending));) {
        struct slot_id slot = *top;
        struct text_node_option row = reader_projection_get(reader, slot);
        if (!row.some)
            continue;
        const struct text_node *node = &row.value;
        bool dt =
            properties_properties_string_eq(&node->properties, STRING_PROPERTY_SEMANTIC_TAG, TEXT("dt"));
        bool dd =
            properties_properties_string_eq(&node->properties, STRING_PROPERTY_SEMANTIC_TAG, TEXT("dd"));
        uint32_t last = groups.count - 1;
        if (dt) {
            if (groups.at[last].descriptions.count == 0) {
                PUSH(&groups.at[last].terms, format("{}", node->number));
            } else {
                struct details_group group = {};
                PUSH(&group.terms, format("{}", node->number));
                PUSH(&groups, group);
            }
        } else if (dd) {
            PUSH(&groups.at[last].descriptions, format("{}", node->number));
        } else {
            struct child_order order = reader_projection_child_order(reader, slot);
            for (uint32_t i = child_order_len(&order); i-- > 0;) {
                struct slot_id_option child = child_order_get(&order, i);
                if (child.some)
                    PUSH(&pending, child.value);
            }
        }
    }
    struct slice_list parts = {};
    EACH (group, groups) {
        if (group->terms.count && group->descriptions.count)
            PUSH(&parts, format("{}:{}", slice_join(group->terms, TEXT(",")),
                                slice_join(group->descriptions, TEXT(","))));
    }
    return slice_join(parts, TEXT(" "));
}
#endif
