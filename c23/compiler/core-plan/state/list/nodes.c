// engine/core-plan/src/state/list/nodes.rs
#include "../../core-plan.h"

static struct properties_field_plan_value_option_pair_list nodes_spacer_fields(double height);

static struct plan_value nodes_number(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value nodes_bool(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

// nodes.rs:6-8
struct properties_field_plan_value_option_pair nodes_style(struct style_prop_id p, struct plan_value v) {
    return (struct properties_field_plan_value_option_pair){
        {.kind = PROPERTIES_FIELD_STYLE, .style = {p, true}}, {true, v}};
}

// nodes.rs:10-13
struct properties_field_plan_value_option_pair nodes_column(enum generated_prop_id id, struct plan_value v) {
    struct columns_kind_option kind = columns_carried_kind((uint16_t)id);
    if (!kind.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return (struct properties_field_plan_value_option_pair){
        {.kind = PROPERTIES_FIELD_COLUMN, .column = {(uint16_t)id, kind.value}},
        {true, v},
    };
}

// nodes.rs:15-22
static struct properties_field_plan_value_option_pair_list nodes_spacer_fields(double height) {
    return LIST_OF(struct properties_field_plan_value_option_pair_list,
                   nodes_style(STYLE_PROP_ID_WIDTH, plan_value_str(TEXT("100%"))),
                   nodes_style(STYLE_PROP_ID_SHRINK, nodes_number(0.)),
                   nodes_style(STYLE_PROP_ID_HEIGHT, nodes_number(height)),
                   nodes_column(GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN, nodes_bool(true)));
}

// nodes.rs:24-50
struct properties_field_plan_value_option_pair_list nodes_fields(struct list_list *list,
                                                                 struct core_plan_list_child child) {
    if (child.kind == CORE_PLAN_LIST_CHILD_SPACE)
        return nodes_spacer_fields(child.space.second);
    size_t i = child.row;
    struct properties_field_plan_value_option_pair fields[] = {
        nodes_style(STYLE_PROP_ID_WIDTH, plan_value_str(TEXT("100%"))),
        nodes_style(STYLE_PROP_ID_SHRINK, nodes_number(0.)),
        nodes_style(STYLE_PROP_ID_DISPLAY, plan_value_str(TEXT("flex"))),
        nodes_style(STYLE_PROP_ID_FLEX_DIRECTION, plan_value_str(TEXT("column"))),
        nodes_style(STYLE_PROP_ID_MIN_WIDTH, nodes_number(0.)),
        nodes_style(STYLE_PROP_ID_BOX_SIZING, plan_value_str(TEXT("border-box"))),
#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
        nodes_style(STYLE_PROP_ID_PAD_INLINE_START, nodes_number(list->editing ? 44. : 0.)),
#endif
        nodes_column(GENERATED_PROP_ID_LIST_ITEM_KEY, plan_value_str(list_list_row(list, i)->identity)),
        nodes_column(GENERATED_PROP_ID_ACCESSIBILITY_POS_IN_SET, nodes_number((double)(i + 1))),
        nodes_column(GENERATED_PROP_ID_ACCESSIBILITY_SET_SIZE, nodes_number((double)list_list_len(list))),
        {{.kind = PROPERTIES_FIELD_ROLE}, {true, plan_value_str(TEXT("listitem"))}},
    };
    uint32_t count = sizeof fields / sizeof *fields;
    return (struct properties_field_plan_value_option_pair_list){copied(fields, sizeof fields), count, count};
}

// nodes.rs:52-54
struct core_tree_node_plan_value nodes_view(struct list_list *list, struct core_plan_list_child child,
                                            struct core_tree_node_plan_value_list children) {
    return nodes_container(list_list_key(list, child), nodes_fields(list, child), children);
}

// The space of rows that are not in the scene.
// nodes.rs:57-59
struct core_tree_node_plan_value nodes_spacer(struct slice key, double height) {
    return nodes_container(key, nodes_spacer_fields(height), (struct core_tree_node_plan_value_list){});
}

// nodes.rs:61-77
struct core_tree_node_plan_value nodes_container(struct slice key,
                                                 struct properties_field_plan_value_option_pair_list fields,
                                                 struct core_tree_node_plan_value_list children) {
    return (struct core_tree_node_plan_value){
        .row = {.key = key},
        .declaration = VIEW,
        .kind = LAYOUT_KIND_CONTAINER,
        .fields = fields,
        .children = children,
    };
}
