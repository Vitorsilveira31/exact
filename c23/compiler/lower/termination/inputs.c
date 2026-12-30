// contract/lower/src/termination/inputs.rs
#include "../lower.h"

static bool inputs_has_navigation_root(const struct plan *plan, struct inputs_node_list nodes, uint32_t at,
                                       struct values_graph *graph);
static void inputs_count_child(const struct plan *plan, struct inputs_node_list nodes,
                               struct u32_option parent, struct u32_option arm, struct values_graph *graph);

// inputs.rs:14-80
struct bool_list inputs_carried_panels(const struct plan *plan, struct values_graph *graph) {
    struct inputs_node_list nodes = {};
    EACH (row, plan->nodes) {
        values_graph_count(graph, 1);
        bool panel = false, key = false, back = false, id = false;
        EACH (binding_id, bindings_range_iter(row->bindings)) {
            values_graph_count(graph, 1);
            struct bindings_row b = plan_binding(plan, *binding_id);
            if (b.kind != BINDING_KIND_PROP)
                continue;
            struct generated_prop_id_option prop = generated_prop_id_from_wire(b.id);
            if (!prop.some)
                continue;
            switch (prop.value) {
            case GENERATED_PROP_ID_ID:
                id = true;
                break;
            case GENERATED_PROP_ID_NAVIGATION_KEY:
                key = true;
                break;
            case GENERATED_PROP_ID_NAVIGATION_BACK:
                back = true;
                break;
            case GENERATED_PROP_ID_ACCESSIBILITY_ROLE: {
                // The runner follows at-read aliases for a literal role.
                // Each hop consumes one of read_code's 64 lookups.
                values_graph_count(graph, 64);
                struct u8_list code = plan_read_code(plan, plan_code(plan, b.expr)).first;
                if (code.count == 6)
                    panel |= code.at[0] == OPCODE_STR && code.at[5] == OPCODE_RETURN
                             && slice_is(plan_str(plan, (struct str_id){(uint32_t)code.at[1]
                                                                        | (uint32_t)code.at[2] << 8
                                                                        | (uint32_t)code.at[3] << 16
                                                                        | (uint32_t)code.at[4] << 24}),
                                         "tabpanel");
                break;
            }
            default:
                break;
            }
        }
        PUSH(&nodes, ((struct inputs_node){
                         .panel = panel && id,
                         .navigation = key ? (struct bool_option){true, back} : (struct bool_option){},
                     }));
    }
    EACH (row, plan->nodes)
        inputs_count_child(plan, nodes, row->parent, row->arm, graph);
    EACH (row, plan->regions)
        inputs_count_child(plan, nodes, row->parent, row->arm, graph);
    bool *flags = allocate(plan->arms.count * sizeof *flags);
    struct bool_list carried = {flags, plan->arms.count, plan->arms.count};
    EACH (row, plan->regions) {
        values_graph_count(graph, 1);
        if (!row->parent.some)
            continue;
        const struct inputs_node *node = &nodes.at[row->parent.value];
        if (row->kind == REGION_KIND_WHEN && node->panel && node->children == 1
            && u32_option_equal(row->arm, plan_node(plan, row->parent.value).arm)
            && inputs_has_navigation_root(plan, nodes, row->parent.value, graph)) {
            struct u32_list arms = arms_range_iter(row->arms);
            if (arms.count)
                carried.at[arms.at[0]] = true;
        }
    }
    return carried;
}

// The parent link of a node or a region, counted as the walk of the tree reads it.
static void inputs_count_child(const struct plan *plan, struct inputs_node_list nodes,
                               struct u32_option parent, struct u32_option arm, struct values_graph *graph) {
    values_graph_count(graph, 1);
    if (parent.some && u32_option_equal(plan_node(plan, parent.value).arm, arm))
        nodes.at[parent.value].children++;
}

// inputs.rs:82-100
static bool inputs_has_navigation_root(const struct plan *plan, struct inputs_node_list nodes, uint32_t at,
                                       struct values_graph *graph) {
    for (;;) {
        values_graph_count(graph, 1);
        struct nodes_row node = plan_node(plan, at);
        struct u32_option parent = node.parent;
        struct u32_option arm = node.arm;
        while (!parent.some) {
            values_graph_count(graph, 1);
            if (!arm.some)
                return false;
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            parent = region->parent;
            arm = region->arm;
        }
        at = parent.value;
        if (nodes.at[at].navigation.some)
            return nodes.at[at].navigation.value;
    }
}
