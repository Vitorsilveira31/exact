// engine/core-plan/src/native_tables/workspace.rs
#include "../core-plan.h"

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
static bool workspace_may_hide(const struct plan *p, uint32_t id);

static bool workspace_is_button(const struct workspace_table *self, uint32_t id) {
    return self->button.some && self->button.value == id;
}

static bool workspace_node_has_prop(const struct plan *p, const struct nodes_row *node,
                                    enum generated_prop_id prop) {
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (binding, bindings) {
        if (bindings_row_is_prop(*binding, prop))
            return true;
    }
    return false;
}

static bool workspace_has_press(const struct plan *p, uint32_t id) {
    struct nodes_row node = plan_node(p, id);
    return code_has_press_action(p, &node);
}

static struct slice_option workspace_tag(const struct plan *p, uint32_t id) {
    struct nodes_row node = plan_node(p, id);
    return sites_literal_text(p, &node, GENERATED_PROP_ID_SEMANTIC_TAG);
}

static bool workspace_tag_is(const struct plan *p, uint32_t id, struct slice tag) {
    struct slice_option text = workspace_tag(p, id);
    return text.some && slice_equal(text.value, tag);
}

static bool workspace_refuse(struct u32_slice_pair *error, uint32_t id, struct slice message) {
    *error = (struct u32_slice_pair){id, message};
    return false;
}

static bool workspace_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        if (is_control(next_code_point(text, &i)))
            return true;
    }
    return false;
}

// Whether the body of the row's region is the table's tbody, keyed.
static bool workspace_row_region(const struct plan *p, uint32_t row, uint32_t body) {
    struct u32_option arm = plan_node(p, row).arm;
    if (!arm.some)
        return false;
    const struct regions_row *region = plan_region(p, plan_arm(p, arm.value)->region);
    return region->kind == REGION_KIND_EACH
           && u32_option_equal(region->parent, (struct u32_option){true, body}) && region->key.len != 0;
}

static int workspace_by_order(void *context, const void *a, const void *b) {
    const struct plan *p = context;
    uint32_t x = plan_node(p, *(const uint32_t *)a).order;
    uint32_t y = plan_node(p, *(const uint32_t *)b).order;
    return (x > y) - (x < y);
}

static bool workspace_check_cell(const struct plan *p, uint32_t id, uint32_t parent, struct slice kind,
                                 struct u32_slice_pair *error) {
    struct nodes_row cell = plan_node(p, id);
    if (!(cell.parent.some && cell.parent.value == parent) || !workspace_tag_is(p, id, kind)
        || code_has_press_action(p, &cell) || workspace_node_has_prop(p, &cell, GENERATED_PROP_ID_COL_SPAN)
        || workspace_node_has_prop(p, &cell, GENERATED_PROP_ID_ROW_SPAN))
        return workspace_refuse(error, id, TEXT("use fixed th and td cells without spans"));
    return true;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
// workspace.rs:13-20
struct u32_option workspace_table_unsupported_type_select(const struct workspace_table *self,
                                                          const struct plan *p, bool enabled) {
    EACH (node, p->nodes) {
        uint32_t id = node - p->nodes.at;
        if ((!enabled || !workspace_is_button(self, id))
            && workspace_node_has_prop(p, node, GENERATED_PROP_ID_TYPE_SELECT))
            return (struct u32_option){true, id};
    }
    return (struct u32_option){};
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
// workspace.rs:22-26
struct u32_option workspace_table_unsupported_double_click(const struct workspace_table *self,
                                                           const struct plan *p, bool enabled) {
    struct u32_nodes_row_pair_list dblclicks = native_tables_listeners(p, EVENT_KIND_DBLCLICK);
    EACH (pair, dblclicks) {
        if (!enabled || !workspace_is_button(self, pair->first))
            return (struct u32_option){true, pair->first};
    }
    return (struct u32_option){};
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
static void workspace_hides_none(void *context, struct slice word) {
    if (slice_is(word, "none"))
        *(bool *)context = true;
}

// workspace.rs:29-35
static bool workspace_may_hide(const struct plan *p, uint32_t id) {
    struct nodes_row node = plan_node(p, id);
    struct bindings_row_list bindings = sites_node_bindings(p, &node);
    EACH (binding, bindings) {
        bool hides = false;
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_DISPLAY)
            && (!code_closed_words(p, *binding, workspace_hides_none, &hides) || hides))
            return true;
    }
    return false;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
// Counts the buttons under a cell. The body cell's button, the one that selects, is kept in `button`.
static bool workspace_count_buttons(const struct plan *p, const struct u32_list_list *children, uint32_t cell,
                                    bool body, struct u32_option *button, uint32_t *count,
                                    struct u32_slice_pair *error) {
    struct u32_list pending = COPY(children->at[cell]);
    uint32_t total = 0;
    uint32_t *top;
    while ((top = POP(&pending))) {
        uint32_t child = *top;
        struct nodes_row node = plan_node(p, child);
        if (code_has_press_action(p, &node)) {
            if (!(node.parent.some && node.parent.value == cell) || !sites_press_handler(p, &node))
                return workspace_refuse(error, child, TEXT("put each button directly inside its cell"));
            if (body
                && (sites_button(p, &node)
                    || (node.node_type == GENERATED_NODE_TYPE_PRESSABLE
                        && !workspace_node_has_prop(p, &node, GENERATED_PROP_ID_HREF))))
                *button = (struct u32_option){true, child};
            total++;
        }
        EXTEND(&pending, children->at[child]);
    }
    *count = total;
    return true;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
// workspace.rs:37-164
bool workspace_table(const struct plan *p, uint32_t table, struct workspace_table *out,
                     struct u32_slice_pair *error) {
    struct nodes_row root = plan_node(p, table);
    if (root.node_type == GENERATED_NODE_TYPE_SCROLL_VIEW) {
        *out = (struct workspace_table){};
        return true;
    }
    struct u32_list_list children = {};
    for (uint32_t i = 0; i < p->nodes.count; i++)
        PUSH(&children, (struct u32_list){});
    EACH (node, p->nodes) {
        struct u32_option parent = sites_enclosing_row(p, node);
        if (parent.some)
            PUSH(&children.at[parent.value], (uint32_t)(node - p->nodes.at));
    }
    for (uint32_t i = 0; i < children.count; i++)
        SORT_WITH(&children.at[i], workspace_by_order, (void *)p);

    if (!root.parent.some || plan_node(p, root.parent.value).node_type != GENERATED_NODE_TYPE_SCROLL_VIEW)
        return workspace_refuse(error, table, TEXT("name a scroll or a table directly inside a scroll"));
    uint32_t scroll = root.parent.value;
    struct u32_list scroll_children = children.at[scroll];
    if (!workspace_tag_is(p, table, TEXT("table"))
        || !(scroll_children.count == 1 && scroll_children.at[0] == table))
        return workspace_refuse(error, table, TEXT("give the workspace table its own scroll"));

    struct u32_list table_children = children.at[table];
    if (table_children.count != 2)
        return workspace_refuse(error, table, TEXT("supply one thead and one tbody"));
    uint32_t head = table_children.at[0];
    uint32_t body = table_children.at[1];
    struct u32_list head_children = children.at[head];
    if (head_children.count != 1)
        return workspace_refuse(error, head, TEXT("supply one header row in thead"));
    uint32_t header = head_children.at[0];
    struct u32_list body_children = children.at[body];
    if (body_children.count != 1)
        return workspace_refuse(error, body, TEXT("supply one keyed row template in tbody"));
    uint32_t row = body_children.at[0];
    if (!workspace_tag_is(p, head, TEXT("thead")) || !workspace_tag_is(p, body, TEXT("tbody"))
        || !workspace_tag_is(p, header, TEXT("tr")) || !workspace_tag_is(p, row, TEXT("tr"))
        || workspace_has_press(p, table) || workspace_has_press(p, head) || workspace_has_press(p, body)
        || workspace_has_press(p, header) || workspace_has_press(p, row)
        || !u32_option_equal(plan_node(p, head).arm, root.arm)
        || !u32_option_equal(plan_node(p, body).arm, root.arm)
        || !u32_option_equal(plan_node(p, header).arm, root.arm) || !workspace_row_region(p, row, body))
        return workspace_refuse(error, table,
                                TEXT("use a fixed thead and a keyed for directly inside tbody"));

    struct u32_list headers = children.at[header];
    struct u32_list cells = children.at[row];
    if (headers.count == 0 || cells.count != headers.count)
        return workspace_refuse(error, row, TEXT("give each header one matching body cell"));

    struct u32_option button = {};
    struct slice_list ids = {};
    uint32_t actions = 0;
    for (uint32_t i = 0; i < headers.count; i++) {
        uint32_t th = headers.at[i];
        uint32_t td = cells.at[i];
        if (!workspace_check_cell(p, th, header, TEXT("th"), error)
            || !workspace_check_cell(p, td, row, TEXT("td"), error))
            return false;
        struct nodes_row th_node = plan_node(p, th);
        struct slice_option name = sites_literal_text(p, &th_node, GENERATED_PROP_ID_ID);
        if (!name.some || slice_trim(name.value).length == 0 || workspace_has_control(name.value)
            || slice_list_has(ids, name.value))
            return workspace_refuse(error, th, TEXT("give each th a distinct, nonempty literal id"));
        PUSH(&ids, name.value);

        uint32_t heads = 0;
        if (!workspace_count_buttons(p, &children, th, false, &button, &heads, error))
            return false;
        if (heads > 1)
            return workspace_refuse(error, th, TEXT("give a sortable th a single button"));
        uint32_t selects = 0;
        if (!workspace_count_buttons(p, &children, td, true, &button, &selects, error))
            return false;
        if (workspace_may_hide(p, th) && !workspace_may_hide(p, td))
            return workspace_refuse(error, td, TEXT("give the td the `display` of its th"));
        // AppKit takes the rows of the page from the buttons that show.
        if (selects > 0 && workspace_may_hide(p, th))
            return workspace_refuse(error, th, TEXT("keep the column with the selection button displayed"));
        if (selects > 0 && workspace_may_hide(p, td))
            return workspace_refuse(error, td, TEXT("keep the column with the selection button displayed"));
        actions += selects;
    }
    if (actions != 1)
        return workspace_refuse(error, row, TEXT("put one selection button in a body cell"));
    out->columns = ids;
    out->button = button;
    return true;
}
#endif
