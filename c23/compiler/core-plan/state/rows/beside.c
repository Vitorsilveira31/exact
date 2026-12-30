// engine/core-plan/src/state/rows/beside.rs
#include "../../core-plan.h"

static struct root *beside_root_mut(struct any kept);

// The trap of a missing site list or plan.
static struct trap beside_malformed(void) {
    return (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
}

// Ends a turn with a trap.
static bool beside_trap(struct rows_failure *error, struct trap trap) {
    *error = (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = trap};
    return false;
}

// Ends a turn with a fault.
static bool beside_fault(struct rows_failure *error, struct core_fault fault) {
    *error = (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = fault};
    return false;
}

// `sites(scope)?` in a turn: a trap ends the turn.
static bool turn_sites(struct core_eval_scope *scope, struct siblings_plan_value_mut_size_set_mut_pair *out,
                       struct rows_failure *error) {
    struct trap trap = {};
    if (beside_sites(scope, out, &trap))
        return true;
    return beside_trap(error, trap);
}

// The items of a set, in its order, in memory that the set shares.
static struct size_list beside_items(struct size_set set) {
    return (struct size_list){set.at, set.count, set.count};
}

// The root's kept lists are read through their rows: whether a list reaches a change or a write.
static bool beside_reached(const struct beside_list *list, struct size_set changed,
                           struct slice_u32_plan_value_map_map writes) {
    if (core_plan_rows_rows_reads_any(&list->at.rows, beside_items(changed)))
        return true;
    EACH (e, writes) {
        if (nested_owns(&list->at, e->key))
            return true;
    }
    return false;
}

// Whether any list of the root is reached by a change or a write.
static bool beside_any_reached(const struct root *self, struct size_set changed,
                               struct slice_u32_plan_value_map_map writes) {
    EACH (list, self->lists) {
        if (beside_reached(list, changed, writes))
            return true;
    }
    return false;
}

// The region that encloses this one, through its arm, when it has one.
static struct u32_option beside_around(const struct plan *p, uint32_t region) {
    struct u32_option arm = p->regions.at[region].arm;
    if (!arm.some)
        return (struct u32_option){};
    return (struct u32_option){true, plan_arm(p, arm.value)->region};
}

// beside.rs:51-132
static bool beside_whole(const struct rows_program *program, const struct plan *p, uint32_t region,
                         struct core_eval_scope *scope, const struct instances_instances_plan_value *previous,
                         struct slice_u32_plan_value_map_map writes,
                         struct instances_instances_plan_value *live,
                         struct core_tree_node_plan_value_list_any_pair *out, struct trap *error) {
    (void)region;
    struct siblings_plan_value_mut_size_set_mut_pair sites = {};
    if (!beside_sites(scope, &sites, error))
        return false;
    *sites.first = (struct siblings_plan_value){};
    struct root root = {};
    struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple rendered =
        {};
    if (!beside_render(program, p, scope, previous, writes, &root.split, &rendered, error))
        return false;
    *live = rendered.second;
    root.lists = rendered.third;
    if (!beside_sites(scope, &sites, error))
        return false;
    root.bytes = siblings_plan_value_bytes(sites.first);
    *out = (struct core_tree_node_plan_value_list_any_pair){rendered.first, {BOX(root), ANY_ROOT}};
    return true;
}

// beside.rs:51-132
static void beside_placed(struct any kept, const struct core_turn *turn, struct slot_id parent) {
    EACH (list, beside_root_mut(kept)->lists)
        nested_place(&list->at, turn, parent);
}

// The lists of a turn, and the rows of its content, with the sites of the root.
struct beside_rows_turn {
    const struct core_plan_rows_rows *rows;
    const struct rows_program *program;
    const struct plan *p;
    struct core_turn *turn;
    struct slot_id at;
    struct size_set changed;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map own;
};

// The rows of a list turn, inside the template of the list's frames.
static bool beside_rows_turn_within(void *context, struct core_eval_scope *scope,
                                    struct rows_patch_option *out, struct rows_failure *error) {
    const struct beside_rows_turn *t = context;
    return core_plan_rows_rows_turn(t->rows, t->program, t->p, t->turn, t->at, scope, t->changed, t->previous,
                                    t->own, out, error);
}

// The count of rendered rows, for the table work of a turn.
static void beside_count_rendered(void *context, struct table_counters *count) {
    const struct core_tree_node_plan_value_list *nodes = context;
    count->rows_rendered += nodes->count;
}

// A site's keys: a root list that owns a write keeps the write for itself.
static bool beside_writes_kept(void *context, struct slice at) {
    const struct root *root = context;
    EACH (list, root->lists) {
        if (nested_owns(&list->at, at))
            return false;
    }
    return true;
}

// beside.rs:51-132
static bool beside_turn(struct any kept, const struct rows_program *program, const struct plan *p,
                        struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope,
                        struct size_set changed, const struct instances_instances_plan_value *previous,
                        struct slice_u32_plan_value_map_map writes, struct any *out,
                        struct rows_failure *error) {
    struct root *root = kept.at;
    struct u32_set split = u32_set_clone(root->split);
    struct siblings_plan_value_mut_size_set_mut_pair sites = {};
    if (!turn_sites(scope, &sites, error))
        return false;
    siblings_plan_value_retain_writes(sites.first, beside_writes_kept, root);
    struct beside_change_option change = {};
    if (!root_turn(root, program, p, turn, parent, scope, changed, previous, writes, &split, &change, error))
        return false;
    if (!change.some) {
        // Every site renders again.
        if (!turn_sites(scope, &sites, error))
            return false;
        *sites.first = (struct siblings_plan_value){};
        *sites.second = (struct size_set){};
        if (!root_turn(root, program, p, turn, parent, scope, changed, previous, writes, &split, &change,
                       error))
            return false;
    }
    if (!change.some)
        return beside_fault(error, (struct core_fault){CORE_FAULT_INVALID_PLAN});
    *out = (struct any){BOX(change.value), ANY_BESIDE_CHANGE};
    return true;
}

// The order of the root's lists by their rows' region.
static int beside_by_region(const void *a, const void *b) {
    const struct beside_list *x = a, *y = b;
    return (x->at.rows.region > y->at.rows.region) - (x->at.rows.region < y->at.rows.region);
}

// beside.rs:51-132
static void beside_install(struct any kept, struct any boxed, struct instances_instances_plan_value *live,
                           struct siblings_subscriptions_plan_value *reads) {
    struct root *root = beside_root_mut(kept);
    struct beside_change change = *(struct beside_change *)boxed.at;
    bool *stands = allocate(root->lists.count * sizeof *stands);
    EACH (standing, change.lists) {
        stands[standing->list] = true;
        struct beside_list *list = &root->lists.at[standing->list];
        if (standing->patch.some)
            core_plan_rows_rows_install(&list->at.rows, standing->patch.value, live);
        list->at.rows.before = standing->before;
        list->counted = standing->counted;
    }
    if (change.around.some) {
        *reads = change.around.value.first;
        uint32_t keep = 0;
        for (uint32_t i = 0; i < root->lists.count; i++) {
            if (stands[i])
                root->lists.at[keep++] = root->lists.at[i];
        }
        root->lists.count = keep;
        EACH (list, change.around.value.second)
            PUSH(&root->lists, *list);
        SORT(&root->lists, beside_by_region);
    }
    if (change.live.some)
        *live = change.live.value;
    instances_instances_plan_value_install_refreshed(live, change.refreshed);
    root->bytes = change.bytes;
    root->split = change.split;
}

// beside.rs:51-132
static const struct instances_instances_plan_value *beside_staged(struct any boxed) {
    const struct beside_change *change = boxed.kind == ANY_BESIDE_CHANGE ? boxed.at : nullptr;
    return change && change->live.some ? &change->live.value : nullptr;
}

// beside.rs:51-132
static bool beside_reads_any(struct any kept, struct size_set changed) {
    const struct root *root = kept.at;
    EACH (list, root->lists) {
        if (core_plan_rows_rows_reads_any(&list->at.rows, beside_items(changed)))
            return true;
    }
    return false;
}

// beside.rs:51-132
const struct fns BESIDE_FNS = {
    .around = true,
    .whole = beside_whole,
    .placed = beside_placed,
    .turn = beside_turn,
    .install = beside_install,
    .staged = beside_staged,
    .reads_any = beside_reads_any,
};

// beside.rs:135-139
bool beside_in_row(const struct plan *p, uint32_t region) {
    for (struct u32_option r = beside_around(p, region); r.some; r = beside_around(p, r.value)) {
        if (p->regions.at[r.value].kind == REGION_KIND_EACH)
            return true;
    }
    return false;
}

// beside.rs:142-145
bool beside_has_lists(const struct plan *p) {
    for (uint32_t r = 0; r < p->regions.count; r++) {
        if (p->regions.at[r].kind == REGION_KIND_EACH && !beside_in_row(p, r))
            return true;
    }
    return false;
}

// beside.rs:153-155
static struct root *beside_root_mut(struct any kept) {
    return kept.at;
}

// beside.rs:158-160
bool beside_sites(struct core_eval_scope *scope, struct siblings_plan_value_mut_size_set_mut_pair *out,
                  struct trap *error) {
    struct siblings_plan_value_mut_size_set_mut_pair_option parts = scope->siblings(scope->self);
    if (!parts.some) {
        *error = beside_malformed();
        return false;
    }
    *out = parts.value;
    return true;
}

// beside.rs:166-188
bool beside_render(
    const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope,
    const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes,
    struct u32_set *split,
    struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *out,
    struct trap *error) {
    struct forest *forest = rows_program_forest(program);
    if (!forest) {
        *error = beside_malformed();
        return false;
    }
    struct rows_nest nest = {.program = program, .previous = previous, .writes = writes, .split = split};
    struct sole hook = rows_nest_as_sole(&nest);
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair rendered = {};
    if (!forest_render(forest, p, scope, previous, writes, &hook, &rendered, error))
        return false;
    struct beside_list_list lists = {};
    EACH (at, nest.found)
        PUSH(&lists, ((struct beside_list){*at, core_plan_rows_rows_size(&at->rows, nullptr)}));
    *out = (struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple){
        rendered.first, rendered.second, lists};
    return true;
}

// beside.rs:195-338
bool root_turn(const struct root *self, const struct rows_program *program, const struct plan *p,
               struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope,
               struct size_set changed, const struct instances_instances_plan_value *previous,
               struct slice_u32_plan_value_map_map writes, struct u32_set *split,
               struct beside_change_option *out, struct rows_failure *error) {
    struct siblings_plan_value_mut_size_set_mut_pair sites = {};
    if (!turn_sites(scope, &sites, error))
        return false;
    bool around = !siblings_plan_value_stand(sites.first);
    for (size_t i = 0; i < self->lists.count; i++) {
        const struct beside_list *list = &self->lists.at[i];
        beside_list_count(list, sites.first, list->counted,
                          core_plan_rows_rows_size(&list->at.rows, nullptr));
        // An empty list keeps no shape that its first rows could have.
        if (!list->at.rows.width.some && beside_reached(list, changed, writes)) {
            siblings_plan_value_renew(sites.first, list->at.rows.path);
            around = true;
        }
    }
    struct beside_change change = {.bytes = self->bytes};
    struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple rendered =
        {};
    struct size_set reads = {};
    bool has_content = false;
    if (around) {
        bool apart = !siblings_plan_value_is_empty(sites.first) && beside_any_reached(self, changed, writes);
        struct trap trap = {};
        if (!beside_render(program, p, scope, previous, writes, split, &rendered, &trap)) {
            // A list that stands before the refused site could be refused first.
            if (apart || state_restarts(scope)) {
                *out = (struct beside_change_option){};
                return true;
            }
            return beside_trap(error, trap);
        }
        if (!turn_sites(scope, &sites, error))
            return false;
        reads = TAKE(sites.second);
        has_content = true;
    }
    // From the last list to the first: a list edits its rows where they stand, before an
    // earlier one of the same node grows.
    for (size_t index = self->lists.count; index-- > 0;) {
        const struct beside_list *list = &self->lists.at[index];
        const struct core_plan_rows_rows *rows = &list->at.rows;
        struct offset_option moved = {true, 0};
        if (around) {
            if (!turn_sites(scope, &sites, error))
                return false;
            moved = siblings_plan_value_moved(sites.first, list->at.node, rows->path);
        }
        if (!moved.some)
            continue;
        struct rows_patch_option patch = {};
        if (beside_reached(list, changed, writes)) {
            if (!list->at.parent.some)
                return beside_fault(error, (struct core_fault){CORE_FAULT_INVALID_PLAN});
            struct beside_rows_turn turn_rows = {
                .rows = rows,
                .program = program,
                .p = p,
                .turn = turn,
                .at = list->at.parent.value,
                .changed = changed,
                .previous = previous,
            };
            EACH (e, writes) {
                if (nested_owns(&list->at, e->key))
                    slice_u32_plan_value_map_map_put(&turn_rows.own, e->key,
                                                     u32_plan_value_map_clone(e->value));
            }
            struct rows_patch_option turned = {};
            struct rows_failure failure = {};
            if (!template_within_rows_patch_option_rows_failure_result(
                    list->at.frames, scope, beside_rows_turn_within, &turn_rows, &turned, &failure)) {
                // The content before the rows can meet the string limit first.
                if (failure.kind == ROWS_FAILURE_TRAP) {
                    *out = (struct beside_change_option){};
                    return true;
                }
                *error = failure;
                return false;
            }
            if (!turned.some) {
                // Conditions around a list leave its rows no sites of their own.
                if (!list->at.frames.count)
                    u32_set_add(split, rows->region);
                *out = (struct beside_change_option){};
                return true;
            }
            const struct instances_instances_plan_value *live =
                change.live.some ? &change.live.value : previous;
            core_plan_rows_rows_prepare_install(rows, &turned.value, live, false);
            struct instances_instances_plan_value_option taken = rows_patch_take_instances(&turned.value);
            if (taken.some)
                change.live = taken;
            patch = turned;
        }
        struct size_size_pair old = core_plan_rows_rows_size(rows, nullptr);
        struct size_size_pair now = core_plan_rows_rows_size(rows, patch.some ? &patch.value : nullptr);
        change.bytes = change.bytes - old.second + now.second;
        if (around) {
            if (!turn_sites(scope, &sites, error))
                return false;
            beside_list_count(list, sites.first, old, now);
        }
        for (size_t later = 0; later < change.lists.count; later++) {
            struct beside_standing *standing = &change.lists.at[later];
            if (slice_equal(self->lists.at[standing->list].at.node, list->at.node))
                standing->before += (uint32_t)now.first - (uint32_t)old.first;
        }
        struct beside_standing standing = {
            .list = index,
            .before = rows->before + (uint32_t)moved.value,
            .counted = around ? now : list->counted,
            .patch = patch,
        };
        PUSH(&change.lists, standing);
    }
    if (has_content) {
        if (!turn_sites(scope, &sites, error))
            return false;
        struct siblings_plan_value *parts = sites.first;
        change.bytes = siblings_plan_value_bytes(parts);
        table_work_table_work_count(core_turn_table_work(turn), beside_count_rendered, &rendered.first);
        struct core_fault fault = {};
        const struct instances_instances_plan_value *before =
            change.live.some ? &change.live.value : previous;
        if (!tree_reconcile_siblings(parts, turn, parent, rendered.first, before, &rendered.second,
                                     plan_value_text, links_held, program->publish, program->publish_context,
                                     program->literals, &fault))
            return beside_fault(error, fault);
        EACH (list, rendered.third) {
            list->at.rows.before +=
                (uint32_t)siblings_plan_value_standing_before(parts, list->at.node, list->at.rows.path);
            nested_place(&list->at, turn, parent);
        }
        change.refreshed = state_refreshes(turn, parts);
        struct siblings_plan_value taken_parts = TAKE(parts);
        struct siblings_plan_value *boxed = BOX(taken_parts);
        change.around = (struct siblings_subscriptions_plan_value_beside_list_list_pair_option){
            true,
            {siblings_subscriptions_plan_value_new(reads, boxed), rendered.third},
        };
        change.live = (struct instances_instances_plan_value_option){true, rendered.second};
    }
    if (change.bytes > MAX_STRING) {
        *out = (struct beside_change_option){};
        return true;
    }
    change.split = u32_set_clone(*split);
    *out = (struct beside_change_option){true, change};
    return true;
}

// beside.rs:343-349
void beside_list_count(const struct beside_list *self, struct siblings_plan_value *parts,
                       struct size_size_pair old, struct size_size_pair new) {
    if (old.first != new.first || old.second != new.second) {
        siblings_plan_value_count(parts, self->at.node, self->at.rows.path,
                                  (ptrdiff_t)new.first - (ptrdiff_t)old.first,
                                  (ptrdiff_t)new.second - (ptrdiff_t)old.second);
    }
}

// beside.rs:354-358
bool nested_owns(const struct nested *self, struct slice address) {
    struct slice rest = {};
    return slice_strip_prefix(address, self->rows.path, &rest) && slice_starts(rest, TEXT(":"));
}

// beside.rs:361-372
void nested_place(struct nested *self, const struct core_turn *turn, struct slot_id root) {
    if (!self->node.length) {
        self->parent = (struct slot_id_option){true, root};
    } else {
        const struct keyed_collection *collection = core_turn_collection(turn, root);
        struct slot_id_list slots = collection ? keyed_collection_iter(collection) : (struct slot_id_list){};
        self->parent = rows_find(turn, root, slots, self->node);
    }
    if (self->parent.some)
        core_plan_rows_rows_placed(&self->rows, turn, self->parent.value);
}

// beside.rs:377-384
struct size_size_pair core_plan_rows_rows_size(const struct core_plan_rows_rows *self,
                                               const struct rows_patch *patch) {
    bool has_len = false;
    size_t len = 0;
    if (patch) {
        if (patch->runs.some) {
            has_len = true;
            len = patch->runs.value.len;
        } else if (patch->order.some) {
            has_len = true;
            len = patch->order.value.count;
        }
    }
    size_t rows = (self->width.some ? self->width.value : 0) * (has_len ? len : self->kept.count);
    return (struct size_size_pair){rows, patch ? patch->bytes : self->bytes};
}
