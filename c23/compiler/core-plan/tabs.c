// engine/core-plan/src/tabs.rs
#include "shared.h"

enum : size_t { ROLE = 0 };
static const enum generated_prop_id TABS_READ_1[] = {
    GENERATED_PROP_ID_ACCESSIBILITY_ROLE,     GENERATED_PROP_ID_ID,
    GENERATED_PROP_ID_NAVIGATION_KEY,         GENERATED_PROP_ID_NAVIGATION_BACK,
    GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS, GENERATED_PROP_ID_ACCESSIBILITY_SELECTED,
};
const struct generated_prop_id_list TABS_READ = {(void *)TABS_READ_1, 6, 0};

static bool tabs_informs_tabs(const struct plan *p, uint32_t id);

// The place of `id` among the properties the selection reads; the count of them when absent.
static size_t tabs_read_index(uint16_t id) {
    for (size_t k = 0; k < TABS_READ.count; k++)
        if ((uint16_t)TABS_READ.at[k] == id)
            return k;
    return TABS_READ.count;
}

// Whether the sorted list holds `id`.
static bool tabs_sorted_has(struct u32_list list, uint32_t id) {
    size_t low = 0, high = list.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (list.at[mid] == id)
            return true;
        if (list.at[mid] < id)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

// The place of the node `node` among `mounted`, which lists the nodes in order; the count when absent.
static size_t tabs_mounted_index(const struct tabs_mounted_list *mounted, uint32_t node) {
    size_t low = 0, high = mounted->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (mounted->at[mid].node == node)
            return mid;
        if (mounted->at[mid].node < node)
            low = mid + 1;
        else
            high = mid;
    }
    return mounted->count;
}

// The orders of the children a mounted node holds, as they stand.
static int tabs_kid_order(void *context, const void *a, const void *b) {
    const struct tabs_mounted_list *mounted = context;
    uint32_t x = mounted->at[*(const size_t *)a].order, y = mounted->at[*(const size_t *)b].order;
    return (x > y) - (x < y);
}

// The literal text of a role binding: its own literal, or the literal body of the derive it loads.
static struct u32_option tabs_role_literal(const struct plan *p, struct bindings_row b) {
    struct u8_list code = plan_code_at(p, b.expr);
    struct u32_option literal = bytecode_direct(code, OPCODE_STR);
    if (literal.some)
        return literal;
    struct u32_option derive = bytecode_direct(code, OPCODE_LOAD_DERIVE);
    if (!derive.some || derive.value >= p->derives.count)
        return (struct u32_option){};
    return bytecode_direct(plan_code_at(p, p->derives.at[derive.value].body), OPCODE_STR);
}

// The role of node `n` as its last role binding gives it.
static struct u32_option tabs_role_of(const struct plan *p, uint32_t n) {
    struct nodes_row node = plan_node(p, n);
    struct u32_option role = {};
    EACH (b, sites_node_bindings(p, &node))
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            role = tabs_role_literal(p, *b);
    return role;
}

// Whether node `n` binds the property `prop`.
static bool tabs_binds_prop(const struct plan *p, uint32_t n, enum generated_prop_id prop) {
    struct nodes_row node = plan_node(p, n);
    EACH (b, sites_node_bindings(p, &node))
        if (bindings_row_is_prop(*b, prop))
            return true;
    return false;
}

// A panel: its role is the literal `tabpanel`, and its nearest ancestor with a navigation key is a
// navigation root, which binds the back action too.
static bool tabs_is_panel(const struct plan *p, uint32_t n) {
    struct u32_option role = tabs_role_of(p, n);
    if (!role.some || !slice_is(plan_str(p, (struct str_id){role.value}), "tabpanel"))
        return false;
    struct u32_option at = sites_enclosing(p, n);
    while (at.some) {
        if (tabs_binds_prop(p, at.value, GENERATED_PROP_ID_NAVIGATION_KEY))
            return tabs_binds_prop(p, at.value, GENERATED_PROP_ID_NAVIGATION_BACK);
        at = sites_enclosing(p, at.value);
    }
    return false;
}

// Whether the contents of panel `n` are not given an arm of their own by the expansion.
static bool tabs_unwrapped(const struct plan *p, uint32_t n) {
    struct nodes_row node = plan_node(p, n);
    bool listed = false;
    EACH (b, sites_node_bindings(p, &node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_VIRTUALIZED))
            continue;
        struct plan_value_option value = computed_literal_value(p, *b);
        if (!(value.some && value.value.kind == PLAN_VALUE_BOOL && !value.value.bool_)) {
            listed = true;
            break;
        }
    }
    uint32_t nodes = 0;
    for (uint32_t i = 0; i < p->nodes.count; i++)
        if (p->nodes.at[i].parent.some && p->nodes.at[i].parent.value == n)
            nodes++;
    const struct regions_row *first = nullptr, *second = nullptr;
    for (uint32_t i = 0; i < p->regions.count && !second; i++) {
        const struct regions_row *r = &p->regions.at[i];
        if (!(r->parent.some && r->parent.value == n))
            continue;
        if (first)
            second = r;
        else
            first = r;
    }
    bool arm = false;
    if (!nodes && !first) {
        arm = true;
    } else if (!nodes && !second) {
        struct code_scan scan = {};
        struct code_value subject = {};
        struct expression_error refusal = {};
        arm = first->kind == REGION_KIND_WHEN
              && code_scan_literal(&scan, plan_code_at(p, first->subject), &subject, &refusal)
              && subject.kind == CODE_VALUE_BOOL && subject.bool_;
    }
    return !listed && !arm;
}

// The plan's tab panels, by declaration, in order: each node whose role is the literal `tabpanel`
// and whose nearest ancestor with a navigation key is a navigation root, which binds the back action too.
// tabs.rs:135-164
struct u32_list tabs_panel_sites(const struct plan *p) {
    struct u32_list out = {};
    for (uint32_t n = 0; n < p->nodes.count; n++)
        if (tabs_is_panel(p, n))
            PUSH(&out, n);
    return out;
}

// tabs.rs:181-203
size_t tabs_unwrapped_panels(const struct plan *p) {
    size_t count = 0;
    struct u32_list panels = tabs_panel_sites(p);
    EACH (n, panels)
        if (tabs_unwrapped(p, *n))
            count++;
    return count;
}

// tabs.rs:278-280
struct slice_option tabs_fact_keyed(const struct tabs_fact *self) {
    return self->window ? (struct slice_option){} : self->contents;
}

// tabs.rs:296-299
struct slice_list tabs_blocks_waiting(const struct tabs_blocks *self) {
    struct slice_list out = {};
    EACH (f, self->top)
        EACH (w, (*f)->waiting)
            PUSH(&out, *w);
    EACH (e, self->below)
        EACH (f, e->value)
            EACH (w, (*f)->waiting)
                PUSH(&out, *w);
    return out;
}

// tabs.rs:41-57
static struct u32_option tabs_rows(struct any program) {
    struct forest *forest = nullptr;
    struct trap trap = {};
    if (program.kind == ANY_TABBED && ((const struct tabbed *)program.at)->root)
        return (struct u32_option){};
    if (!tabs_forest(program, &forest, &trap))
        return (struct u32_option){};
    return forest_rows_region(forest);
}

static bool tabs_occurrences(struct any program, const struct plan *p, uint32_t region,
                             struct core_eval_scope *scope, struct template_kept *kept,
                             struct occurrences *out, struct trap *error) {
    struct forest *forest = nullptr;
    TRY(tabs_forest(program, &forest, error));
    return forest_occurrences(forest, region, p, scope, kept, out, error);
}

const struct region_links TAB_REGIONS = {
    .shape = links_shape,
    .interval = template_interval,
    .lower = tabs_lower,
    .tree = &REGION_TREE,
    .render = tabs_render,
    .kept = {true,
             {.fns = &TABS_FNS,
              .rows = tabs_rows,
              .occurrences = tabs_occurrences,
              .occurrence = tabs_occurrence}},
    .beside = {true, {&BESIDE_FNS}},
};

// tabs.rs:60-65
struct region_links tabs_tab_regions_with(uint32_t rows) {
    struct region_links links = region_links_with_rows(rows, TAB_REGIONS);
    links.lower = tabs_lower;
    return links;
}

// tabs.rs:123-129
bool tabs_forest(struct any program, struct forest **out, struct trap *error) {
    struct any plain = program;
    if (program.kind == ANY_TABBED)
        plain = ((struct tabbed *)program.at)->forest;
    if (plain.kind != ANY_FOREST) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    *out = plain.at;
    return true;
}

// The kept rows' entries: those of `rows::FNS` for a program with no panel.
// tabs.rs:76-116
static void tabs_placed(struct any kept, const struct core_turn *turn, struct slot_id parent) {
    if (kept.kind != ANY_TAB_ROWS) {
        ROWS_FNS.placed(kept, turn, parent);
        return;
    }
    ROWS_FNS.placed(((struct tab_rows *)kept.at)->rows, turn, parent);
}

static void tabs_install(struct any kept, struct any patch, struct instances_instances_plan_value *live,
                         struct siblings_subscriptions_plan_value *reads) {
    if (kept.kind != ANY_TAB_ROWS) {
        ROWS_FNS.install(kept, patch, live, reads);
        return;
    }
    tab_rows_install(kept.at, patch, live, reads);
}

static const struct instances_instances_plan_value *tabs_staged(struct any patch) {
    if (patch.kind != ANY_TAB_PATCH)
        return ROWS_FNS.staged(patch);
    return ROWS_FNS.staged(((struct tab_patch *)patch.at)->rows);
}

static bool tabs_reads_any(struct any kept, struct size_set changed) {
    if (kept.kind != ANY_TAB_ROWS)
        return ROWS_FNS.reads_any(kept, changed);
    struct tab_rows *t = kept.at;
    if (ROWS_FNS.reads_any(t->rows, changed))
        return true;
    if (!tab_rows_waits(t))
        return false;
    EACH (c, changed)
        if (size_set_has(t->cells, *c))
            return true;
    return false;
}

// tabs.rs:76-116
const struct fns TABS_FNS = {
    .around = false,
    .whole = tabs_whole,
    .placed = tabs_placed,
    .turn = tabs_turn,
    .install = tabs_install,
    .staged = tabs_staged,
    .reads_any = tabs_reads_any,
};

// The windows' test of a bindings id: whether it informs the selection.
static bool tabs_informs_test(void *context, uint32_t id) {
    return tabs_informs_tabs(context, id);
}

// tabs.rs:303-379
// The lowered program is a forest that the regions made, so it is read as one; the rows are the
// constant REGIONS_ROWS of `regions_lower`.
bool tabs_lower(const struct plan *p,
                bool (*body)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
                struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
                const struct column_link *columns,
                bool (*template)(const struct plan *,
                                 struct style_unit_ref_style_value_reader_metrics_column_option_triple_option,
                                 const struct column_link *, struct template_template *out,
                                 struct slice *error),
                struct any *out, struct slice *error) {
    struct any program = {};
    TRY(regions_lower(p, body, styles, columns, template, &program, error));
    struct u32_list panels = tabs_panel_sites(p);
    struct schedule_interval_u32_option span = template_interval(p);
    if (!span.some) {
        *out = program;
        return true;
    }
    bool root = tabs_sorted_has(panels, span.value.parent);
    bool inside = false;
    if (!root)
        EACH (n, panels) {
            if (regions_in_forest(p, span, plan_node(p, *n))) {
                inside = true;
                break;
            }
        }
    if (!root && !inside) {
        *out = program;
        return true;
    }
    struct tabs_mounted_list mounted = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *node = &p->nodes.at[i];
        if (node->arm.some)
            continue;
        struct size_core_eval_step_list_pair_list reads = {};
        EACH (b, sites_node_bindings(p, node)) {
            size_t read = tabs_read_index(b->id);
            if (b->kind == BINDING_KIND_PROP && read < TABS_READ.count) {
                struct core_eval_step_list steps = {};
                TRY(body(plan_code_at(p, b->expr), &steps, error));
                PUSH(&reads, {read, steps});
            }
        }
        PUSH(&mounted, {i, node->parent, node->order, reads, {}});
    }
    for (uint32_t c = 0; c < mounted.count; c++) {
        if (!mounted.at[c].parent.some)
            continue;
        size_t parent = tabs_mounted_index(&mounted, mounted.at[c].parent.value);
        if (parent < mounted.count)
            PUSH(&mounted.at[parent].kids, (size_t)c);
    }
    for (uint32_t i = 0; i < mounted.count; i++)
        SORT_WITH(&mounted.at[i].kids, tabs_kid_order, &mounted);
    struct u32_list windows = {};
    for (uint32_t n = 0; n < p->nodes.count; n++)
        if (lists_enabled(p, n))
            PUSH(&windows, n);
    struct window_link_option window_link = {};
    if (windows.count
        && (root || tabs_sorted_has(windows, span.value.parent)
            || forest_any_binding_under((struct forest *)program.at, p, windows, tabs_informs_test,
                                        (void *)p)))
        window_link = (struct window_link_option){true, {windows_window_selection}};
    struct tabbed tabbed = {
        .forest = program,
        .panels = panels,
        .windows = windows,
        .window_link = window_link,
        .mounted = mounted,
        .parent = span.value.parent,
        .first = span.value.first,
        .root = root,
    };
    *out = (struct any){BOX(tabbed), ANY_TABBED};
    return true;
}

// tabs.rs:382-393
static bool tabs_informs_tabs(const struct plan *p, uint32_t id) {
    struct bindings_row b = plan_binding(p, id);
    if (b.kind != BINDING_KIND_PROP)
        return false;
    size_t read = tabs_read_index(b.id);
    if (read == ROLE) {
        struct u32_option literal = bytecode_direct(plan_code_at(p, b.expr), OPCODE_STR);
        if (!literal.some)
            return true;
        return slice_in(plan_str(p, (struct str_id){literal.value}), "tab", "tablist", "tabpanel");
    }
    return read != TABS_READ.count && read != ID;
}

// tabs.rs:406-431
bool tabs_waiting_nested(struct tabs_waiting *self, struct sole *keep, struct sole_site site,
                         bool (*render)(void *context, struct sole *, struct sole_site,
                                        struct core_tree_node_plan_value_list_size_pair *out,
                                        struct trap *error),
                         void *context, struct core_tree_node_plan_value_list_size_pair *out,
                         struct trap *error) {
    if (!self->nested.some)
        return render(context, keep, site, out, error);
    struct slice_list *holes = self->nested.value.first;
    struct slice_list *waiting = self->nested.value.second;
    if (!keep->keeps_window(keep->self, site.region)) {
        PUSH(holes, site.path);
        return render(context, keep, site, out, error);
    }
    bool tracked = self->tabbed->seen.some;
    size_t start = tracked ? self->tabbed->seen.value.count : 0;
    if (!render(context, keep, site, out, error))
        return false;
    if (tracked) {
        if (!self->tabbed->seen.some)
            UNREACHABLE("the panel facts stop being kept during a render");
        struct slice_slice_tabs_facts_triple_list *seen = &self->tabbed->seen.value;
        for (uint32_t i = start; i < seen->count; i++)
            EACH (w, seen->at[i].third.waiting)
                PUSH(waiting, *w);
        seen->count = start;
    }
    return true;
}

// tabs.rs:434-451
enum stand tabs_waiting_holds(struct tabs_waiting *self, uint32_t id, struct slice path,
                              const struct instances_instances_plan_value *previous,
                              struct slice_u32_plan_value_map_map writes,
                              struct instances_instances_plan_value *live) {
    if (!tabs_sorted_has(self->tabbed->panels, id))
        return STAND_FREE;
    if (instances_instances_plan_value_made(previous, path)
        || slice_u32_plan_value_map_map_has(writes, path)) {
        instances_instances_plan_value_make(live, path);
        return STAND_OPEN;
    }
    PUSH(&self->sites, path);
    return STAND_HELD;
}

// tabs.rs:456-462
struct slice_u32_plan_value_map_map tabs_asking(struct slice_u32_plan_value_map_map writes,
                                                struct slice_set sites) {
    struct slice_u32_plan_value_map_map asked = slice_u32_plan_value_map_map_clone(writes);
    EACH (site, sites)
        slice_u32_plan_value_map_map_put(&asked, *site, (struct u32_plan_value_map){});
    return asked;
}
