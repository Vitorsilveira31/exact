// engine/core-plan/src/tabs.rs
#include "core-plan.h"

enum : size_t { ROLE = 0 };
enum : size_t { KEY = 2 };

// A frame of the walk over the nodes: a node, its nearest kept ancestor and whether that is its parent.
struct tabs_facts_frame {
    const struct core_tree_node_plan_value *node;
    struct u32_option up;
    bool direct;
};
LIST(tabs_facts_frame_list, struct tabs_facts_frame);

// A panel of the tree in the order its tablist names it: its tree index and its site.
struct tabs_panel {
    size_t first;
    struct slice_option second;
};
LIST(tabs_panel_list, struct tabs_panel);

// The reads of the selection's tree, as `tabbed_tree_body` receives them.
struct tabbed_tree_context {
    struct tabbed *self;
    const struct plan *p;
    struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple reads;
};

static bool tabbed_add_mounted(struct tabbed *self, const struct plan *p, struct size_size_option_pair arg2,
                               struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple reads,
                               struct core_eval_scope *scope, struct tabs_tree *tree, struct trap *error);
static void tabs_tree_add_block(struct tabs_tree *self, const struct tabs_facts *block, size_t parent,
                                struct slice_set_slice_set_pair arg3, struct size_slice_pair_list *holes,
                                struct window_facts_option windows);
static struct size_option tabs_tree_root_of(const struct tabs_tree *self, size_t panel);

// Whether two options hold the same text, or are both absent.
static bool tabs_same_key(struct slice_option a, struct slice_option b) {
    return a.some == b.some && (!a.some || slice_equal(a.value, b.value));
}

// Whether the node's `role` is the literal.
static bool tabs_role_is(const struct tabs_entry *n, struct slice role) {
    struct slice_option value = tabs_entry_str(n, ROLE);
    return value.some && slice_equal(value.value, role);
}

static bool tabs_size_in(struct size_list list, size_t item) {
    for (uint32_t i = 0; i < list.count; i++)
        if (list.at[i] == item)
            return true;
    return false;
}

// The index of the entry a property field is read into, when the selection reads it.
static struct size_option tabs_field_read(struct properties_field field) {
    switch (field.kind) {
    case PROPERTIES_FIELD_ROLE:
        return (struct size_option){true, ROLE};
    case PROPERTIES_FIELD_STRING:
        if (field.string == STRING_PROPERTY_ID)
            return (struct size_option){true, ID};
        if (field.string == STRING_PROPERTY_NAVIGATION_KEY)
            return (struct size_option){true, KEY};
        if (field.string == STRING_PROPERTY_NAVIGATION_BACK)
            return (struct size_option){true, TABS_BACK};
        return (struct size_option){};
    case PROPERTIES_FIELD_COLUMN:
        for (uint32_t r = 0; r < TABS_READ.count; r++)
            if ((uint16_t)TABS_READ.at[r] == field.column.first)
                return (struct size_option){true, r};
        return (struct size_option){};
    default:
        return (struct size_option){};
    }
}

// tabs.rs:907-961
struct tabs_facts tabs_facts_of(struct core_tree_node_plan_value_list nodes, struct tabbed *tabbed,
                                struct slice_list waiting, struct slice_list holes) {
    struct tabs_fact_list out = {};
    struct tabs_facts_frame_list stack = {};
    for (uint32_t i = nodes.count; i-- > 0;)
        PUSH(&stack, ((struct tabs_facts_frame){&nodes.at[i], {}, true}));
    struct tabs_facts_frame *top;
    while ((top = POP(&stack))) {
        struct tabs_facts_frame frame = *top;
        const struct core_tree_node_plan_value *n = frame.node;
        struct tabs_entry entry = {};
        EACH (field, n->fields) {
            struct size_option read = tabs_field_read(field->first);
            if (read.some)
                tabs_entry_read(&entry, read.value, field->second.some ? &field->second.value : nullptr);
        }
        bool panel = sorted_find(tabbed->panels.at, tabbed->panels.count, sizeof *tabbed->panels.at,
                                 &n->declaration, u32_order)
                     != NONE;
        struct slice_option hole = {};
        for (uint32_t h = 0; h < holes.count && !hole.some; h++) {
            struct slice rest;
            if (slice_strip_suffix(holes.at[h], TEXT("/0"), &rest) && slice_equal(rest, n->row.key))
                hole = (struct slice_option){true, holes.at[h]};
        }
        bool any_string = false;
        for (uint32_t i = 0; i < 5; i++)
            any_string |= entry.strings.at[i].some;
        bool reads_any = panel || entry.selected || any_string;
        bool kept = hole.some;
        // A contextual host can keep a declared virtual list as eager keyed rows.
        bool window = !kept
                      && sorted_find(tabbed->windows.at, tabbed->windows.count, sizeof *tabbed->windows.at,
                                     &n->declaration, u32_order)
                             != NONE;
        struct u32_option below_up = frame.up;
        bool below_direct = false;
        if (reads_any || kept || window) {
            PUSH(&out, ((struct tabs_fact){
                           .up = frame.up,
                           .direct = frame.direct,
                           .strings = entry.strings,
                           .selected = entry.selected,
                           .site = panel ? (struct slice_option){true, n->row.key} : (struct slice_option){},
                           .contents = window ? (struct slice_option){true, n->row.key} : hole,
                           .window = window,
                       }));
            below_up = (struct u32_option){true, out.count - 1};
            below_direct = true;
        }
        if (!kept)
            for (uint32_t c = n->children.count; c-- > 0;)
                PUSH(&stack, ((struct tabs_facts_frame){&n->children.at[c], below_up, below_direct}));
    }
    struct u32_list tops = {};
    for (uint32_t i = 0; i < nodes.count; i++)
        PUSH(&tops, nodes.at[i].declaration);
    return (struct tabs_facts){out, tops, waiting};
}

// tabs.rs:981-983
struct slice_option tabs_entry_str(const struct tabs_entry *self, size_t i) {
    return self->strings.at[i];
}

// tabs.rs:985-991
void tabs_entry_read(struct tabs_entry *self, size_t i, const struct plan_value *value) {
    if (i == TABS_READ.count - 1)
        self->selected = value && value->kind == PLAN_VALUE_BOOL && value->bool_;
    else
        self->strings.at[i] = value ? plan_value_as_str(value) : (struct slice_option){};
}

// tabs.rs:1003-1023
static bool tabbed_tree_body(void *context, struct core_eval_scope *scope, struct tabs_tree *out,
                             struct trap *error) {
    struct tabbed_tree_context *c = context;
    *out = (struct tabs_tree){};
    for (uint32_t m = 0; m < c->self->mounted.count; m++)
        if (!c->self->mounted.at[m].parent.some)
            TRY(tabbed_add_mounted(c->self, c->p, (struct size_size_option_pair){m, {}}, c->reads, scope, out,
                                   error));
    return true;
}

// tabs.rs:1003-1023
bool tabbed_tree(struct tabbed *self, const struct plan *p, struct core_eval_scope *scope,
                 const struct tabs_blocks *blocks, struct slice_set reset,
                 struct tabs_tree_size_set_pair *out, struct trap *error) {
    struct u32_set rendered = {};
    EACH (b, blocks->top) {
        EACH (t, (*b)->tops)
            u32_set_add(&rendered, *t);
    }
    struct slice_set waiting = {};
    struct slice_list blocks_waiting = tabs_blocks_waiting(blocks);
    EACH (site, blocks_waiting)
        slice_set_add(&waiting, *site);
    EACH (site, reset)
        slice_set_add(&waiting, *site);
    struct tabbed_tree_context context = {self, p, {blocks, rendered, waiting, reset}};
    return rows_reading_tabs_tree(scope, tabbed_tree_body, &context, out, error);
}

// tabs.rs:1027-1069
static bool tabbed_add_mounted(struct tabbed *self, const struct plan *p, struct size_size_option_pair arg2,
                               struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple reads,
                               struct core_eval_scope *scope, struct tabs_tree *tree, struct trap *error) {
    const struct tabs_mounted *node = &self->mounted.at[arg2.first];
    size_t at = tree->value.count;
    PUSH(&tree->value, ((struct tabs_entry){.parent = arg2.second, .direct = true}));
    if (arg2.second.some)
        PUSH(&tree->value.at[arg2.second.value].kids, at);
    for (uint32_t r = 0; r < node->reads.count; r++) {
        struct plan_value value = {};
        TRY(core_eval_run(node->reads.at[r].second, p, scope, &value, error));
        tabs_entry_read(&tree->value.at[at], node->reads.at[r].first, &value);
    }
    bool here = node->node == self->parent;
    if (here && self->root && slice_set_has(reads.third, TABS_ROOT))
        tree->value.at[at].waiting = (struct slice_option){true, TABS_ROOT};
    bool placed = !here;
    for (uint32_t k = 0; k < node->kids.count; k++) {
        size_t c = node->kids.at[k];
        if (u32_set_has(reads.second, self->mounted.at[c].node))
            continue;
        if (!placed && self->mounted.at[c].order > self->first) {
            placed = true;
            tabs_tree_add_rows(tree, reads.first, at, reads.third, reads.fourth);
        }
        TRY(tabbed_add_mounted(self, p, (struct size_size_option_pair){c, {true, at}}, reads, scope, tree,
                               error));
    }
    if (!placed)
        tabs_tree_add_rows(tree, reads.first, at, reads.third, reads.fourth);
    return true;
}

// tabs.rs:1086-1104
void tabs_tree_add_rows(struct tabs_tree *self, const struct tabs_blocks *blocks, size_t parent,
                        struct slice_set waiting, struct slice_set reset) {
    EACH (block, blocks->top) {
        struct size_slice_pair_list holes = {};
        tabs_tree_add_block(self, *block, parent, (struct slice_set_slice_set_pair){waiting, reset}, &holes,
                            blocks->windows);
        for (uint32_t cursor = 0; cursor < holes.count; cursor++) {
            size_t at = holes.at[cursor].first;
            struct tabs_facts_ref_list *inner_list =
                slice_tabs_facts_ref_list_map_get(blocks->below, holes.at[cursor].second);
            if (!inner_list)
                continue;
            EACH (inner, *inner_list)
                tabs_tree_add_block(self, *inner, at, (struct slice_set_slice_set_pair){waiting, reset},
                                    &holes, blocks->windows);
        }
    }
}

// tabs.rs:1109-1160
// One occurrence's facts under `parent`; each node a kept region fills is added to `holes` with
// its entry.
static void tabs_tree_add_block(struct tabs_tree *self, const struct tabs_facts *block, size_t parent,
                                struct slice_set_slice_set_pair arg3, struct size_slice_pair_list *holes,
                                struct window_facts_option windows) {
    struct slice_set waiting = arg3.first, reset = arg3.second;
    // Each fact's entry; none inside a panel set back to waiting.
    struct size_option_list entries = {};
    EACH (fact, block->nodes) {
        struct size_option up = {true, parent};
        if (fact->up.some) {
            up = entries.at[fact->up.value];
            if (up.some && self->value.at[up.value].reset)
                up = (struct size_option){};
        }
        if (!up.some) {
            PUSH(&entries, (struct size_option){});
            continue;
        }
        size_t at = self->value.count;
        PUSH(&entries, ((struct size_option){true, at}));
        struct slice_option wait = {};
        if (fact->site.some
            && (slice_set_has(waiting, fact->site.value) || slice_list_has(block->waiting, fact->site.value)))
            wait = fact->site;
        PUSH(&self->value, ((struct tabs_entry){
                               .reset = fact->site.some && slice_set_has(reset, fact->site.value),
                               .strings = fact->strings,
                               .selected = fact->selected,
                               .parent = up,
                               .direct = fact->direct,
                               .waiting = wait,
                           }));
        PUSH(&self->value.at[up.value].kids, at);
        struct slice_option key = tabs_fact_keyed(fact);
        if (key.some)
            PUSH(holes, ((struct size_slice_pair){at, key.value}));
        struct slice_option port = fact->window ? fact->contents : (struct slice_option){};
        struct tabs_facts_ref_list_option rows = {};
        if (windows.some && port.some)
            rows = window_facts_at(windows.value, port.value);
        if (rows.some) {
            entries.at[entries.count - 1] = (struct size_option){};
            EACH (row, rows.value) {
                // A row wrapper separates the port from its authored row.
                size_t wrapper = self->value.count;
                PUSH(&self->value, ((struct tabs_entry){.parent = {true, at}, .direct = true}));
                PUSH(&self->value.at[at].kids, wrapper);
                tabs_tree_add_block(self, *row, wrapper, arg3, holes, windows);
            }
        }
    }
}

// tabs.rs:1165-1174
// The navigation root a panel may be the tab of: its nearest ancestor with a key, when that has a
// back action.
static struct size_option tabs_tree_root_of(const struct tabs_tree *self, size_t panel) {
    struct size_option at = self->value.at[panel].parent;
    while (at.some) {
        const struct tabs_entry *a = &self->value.at[at.value];
        if (tabs_entry_str(a, KEY).some)
            return tabs_entry_str(a, TABS_BACK).some ? at : (struct size_option){};
        at = a->parent;
    }
    return (struct size_option){};
}

// tabs.rs:1179-1206
struct size_list tabs_tree_tab_panels(const struct tabs_tree *self, size_t root) {
    struct tabs_panel_list panels = {};
    struct size_list lists = {};
    struct size_list stack = {};
    for (uint32_t i = self->value.at[root].kids.count; i-- > 0;)
        PUSH(&stack, self->value.at[root].kids.at[i]);
    size_t *popped;
    while ((popped = POP(&stack))) {
        size_t id = *popped;
        const struct tabs_entry *n = &self->value.at[id];
        struct slice_option role = tabs_entry_str(n, ROLE);
        if (role.some && slice_is(role.value, "tabpanel"))
            PUSH(&panels, ((struct tabs_panel){id, tabs_entry_str(n, ID)}));
        else if (role.some && slice_is(role.value, "tablist"))
            PUSH(&lists, id);
        if (!tabs_entry_str(n, KEY).some)
            for (uint32_t k = n->kids.count; k-- > 0;)
                PUSH(&stack, n->kids.at[k]);
    }
    EACH (list, lists) {
        struct size_list named = {};
        EACH (tab, self->value.at[*list].kids) {
            const struct tabs_entry *t = &self->value.at[*tab];
            if (!t->direct || !tabs_role_is(t, TEXT("tab")))
                continue;
            struct slice_option controls = tabs_entry_str(t, TABS_CONTROLS);
            if (!controls.some)
                continue;
            for (uint32_t p = 0; p < panels.count; p++)
                if (panels.at[p].second.some && slice_equal(panels.at[p].second.value, controls.value)) {
                    PUSH(&named, panels.at[p].first);
                    break;
                }
        }
        if (named.count)
            return named;
    }
    return (struct size_list){};
}

// tabs.rs:1213-1246
struct slice_list tabs_tree_to_open(const struct tabs_tree *self) {
    struct slice_list named = {};
    for (uint32_t i = 0; i < self->value.count; i++)
        if (self->value.at[i].selected) {
            struct slice_option controls = tabs_entry_str(&self->value.at[i], TABS_CONTROLS);
            if (controls.some)
                PUSH(&named, controls.value);
        }
    struct size_list open = {}, roots = {};
    for (size_t w = 0; w < self->value.count; w++) {
        if (!self->value.at[w].waiting.some)
            continue;
        struct size_option root = tabs_tree_root_of(self, w);
        struct size_list panels = {};
        if (root.some)
            panels = tabs_tree_tab_panels(self, root.value);
        if (!root.some || !tabs_size_in(panels, w)) {
            PUSH(&open, w);
            continue;
        }
        if (tabs_size_in(roots, root.value))
            continue;
        PUSH(&roots, root.value);
        struct slice_option key = tabs_entry_str(&self->value.at[root.value], KEY);
        bool held = false;
        for (uint32_t k = 0; k < panels.count && !held; k++) {
            const struct tabs_entry *panel = &self->value.at[panels.at[k]];
            for (uint32_t r = 0; r < panel->kids.count && !held; r++) {
                const struct tabs_entry *route = &self->value.at[panel->kids.at[r]];
                held = route->direct && tabs_same_key(tabs_entry_str(route, KEY), key);
            }
        }
        if (held)
            continue;
        size_t chosen = 0;
        bool found = false;
        for (uint32_t k = 0; k < panels.count && !found; k++) {
            size_t p = panels.at[k];
            struct slice_option id = tabs_entry_str(&self->value.at[p], ID);
            if (self->value.at[p].waiting.some && id.some && slice_list_has(named, id.value)) {
                chosen = p;
                found = true;
            }
        }
        for (uint32_t k = 0; k < panels.count && !found; k++)
            if (self->value.at[panels.at[k]].waiting.some) {
                chosen = panels.at[k];
                found = true;
            }
        if (found)
            PUSH(&open, chosen);
    }
    struct slice_list out = {};
    for (uint32_t k = 0; k < open.count; k++) {
        struct slice_option waiting = self->value.at[open.at[k]].waiting;
        if (waiting.some)
            PUSH(&out, waiting.value);
    }
    return out;
}
