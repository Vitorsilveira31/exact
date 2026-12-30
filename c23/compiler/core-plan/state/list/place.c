// engine/core-plan/src/state/list/place.rs
#include "../../core-plan.h"

// A row of the scene that a placement moves or updates, with the range of its subtree in the nodes.
struct place_update {
    struct slot_id id;
    struct size_range range;
};
LIST(place_update_list, struct place_update);

static bool place_failed_fault(struct rows_failure *error, struct core_fault fault) {
    *error = (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = fault};
    return false;
}

static void place_add_rows_rendered(void *context, struct table_counters *counts) {
    counts->rows_rendered += *(const uint64_t *)context;
}

static bool place_slot_ids_has(struct slot_id_list list, struct slot_id id) {
    EACH (x, list)
        if (slot_id_equal(*x, id))
            return true;
    return false;
}

// place.rs:5-194
bool list_list_place(struct list_list self, struct list_list *old, const struct rows_program *program,
                     struct core_turn *turn, struct slot_id parent,
                     const struct instances_instances_plan_value *previous, struct realized realized,
                     struct list_patch *out, struct rows_failure *error) {
    struct instances_instances_plan_value live = realized.live;
    self.bytes = realized.bytes;
    if (self.items != old->items)
        list_list_drop_sections(&self);
    struct core_plan_list_child_size_option_rendered_child_option_triple_list children = realized.children;
    bool in_order = true;
    struct size_option last_prior = {};
    struct size_list kept = {};
    EACH (c, children) {
        if (!c->second.some)
            continue;
        in_order = in_order && (!last_prior.some || last_prior.value < c->second.value);
        last_prior = (struct size_option){true, c->second.value};
        PUSH(&kept, c->second.value);
    }
    struct bool_list retained = {};
    if (!in_order) {
        for (size_t at = 0; at < old->mounted->count; at++)
            PUSH(&retained, false);
        EACH (at, kept)
            retained.at[*at] = true;
    }
    bool track_removed = instances_instances_plan_value_len(previous) > 0;
    struct slice_list removed = {};
    struct slot_id_list dropped = {};
    struct slot_id_list order = {};
    struct tree_placed_plan_value_list edits = {};
    struct generations_walk walk = {};
    struct place_update_list updated = {};
    struct slot_id_list updated_nodes = {};
    size_t kept_at = 0;
    for (size_t at = 0; at < old->mounted->count; at++) {
        const struct list_mounted *m = &old->mounted->at[at];
        if (!m->slot.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        struct slot_id id = m->slot.value;
        if (in_order && kept_at < kept.count && kept.at[kept_at] == at) {
            kept_at++;
            continue;
        }
        if (!in_order && retained.at[at]) {
            PUSH(&order, id);
            continue;
        }
        PUSH(&edits, ((struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_DELETE, .delete = id}));
        EXTEND(&dropped, generations_walk_subtree(&walk, turn, id));
        if (track_removed && m->child.kind == CORE_PLAN_LIST_CHILD_ROW)
            PUSH(&removed, template_address(self.site->path, list_list_row(old, m->child.row)->identity));
    }
    struct list_mounted_list mounted = {};
    bool saw_same_as_old = false;
    struct size_set_option next_reads = {};
    uint32_t rank = 0;
    for (uint32_t i = 0; i < children.count; i++) {
        const struct core_plan_list_child_size_option_rendered_child_option_triple *c = &children.at[i];
        struct core_plan_list_child child = c->first;
        const struct list_mounted *held = c->second.some ? &old->mounted->at[c->second.value] : nullptr;
        struct slot_id_option slot = held ? held->slot : (struct slot_id_option){};
        if (slot.some && !in_order) {
            struct slot_id id = slot.value;
            if (!slot_id_equal(order.at[rank], id)) {
                uint32_t offset = 0;
                while (rank + offset < order.count && !slot_id_equal(order.at[rank + offset], id))
                    offset++;
                if (rank + offset == order.count)
                    UNREACHABLE("called `Option::unwrap()` on a `None` value");
                struct slot_id moved = order.at[rank + offset];
                for (uint32_t k = rank + offset; k > rank; k--)
                    order.at[k] = order.at[k - 1];
                order.at[rank] = moved;
                PUSH(&edits,
                     ((struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_MOVE, .move = {id, i}}));
            }
            rank++;
        }
        struct row_facts *facts = nullptr;
        if (c->third.some) {
            struct rendered_child rendered = c->third.value;
            if (child.kind == CORE_PLAN_LIST_CHILD_ROW)
                list_list_place_section(&self, child.row, rendered.section, old);
            if (slot.some && child.kind == CORE_PLAN_LIST_CHILD_ROW) {
                if (track_removed)
                    PUSH(&removed,
                         template_address(self.site->path, list_list_row(&self, child.row)->identity));
                size_t start = updated_nodes.count;
                EXTEND(&updated_nodes, generations_walk_subtree(&walk, turn, slot.value));
                PUSH(&updated, ((struct place_update){slot.value, {start, updated_nodes.count}}));
                self.remeasure = true;
            }
            struct tree_placed_plan_value edit = {};
            if (slot.some)
                edit = (struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_UPDATE,
                                                       .update = {slot.value, rendered.node}};
            else
                edit = (struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_INSERT,
                                                       .insert = {i, rendered.node}};
            PUSH(&edits, edit);
            uint64_t rows = child.kind == CORE_PLAN_LIST_CHILD_ROW;
            table_work_table_work_count(core_turn_table_work(turn), place_add_rows_rendered, &rows);
            facts = BOX(rendered.facts);
        } else {
            if (held && held->child.kind == CORE_PLAN_LIST_CHILD_ROW && child.kind == CORE_PLAN_LIST_CHILD_ROW
                && (held->child.row != child.row || list_list_len(&self) != list_list_len(old))) {
                if (!slot.some)
                    UNREACHABLE("called `Option::unwrap()` on a `None` value");
                struct core_fault fault = {};
                if (!tree_publish_fields(turn, slot.value, nodes_fields(&self, child), previous, &live,
                                         links_held, program->publish, program->publish_context, &fault))
                    return place_failed_fault(error, fault);
            }
            if (!held)
                UNREACHABLE("called `Option::unwrap()` on a `None` value");
            facts = SHARE(held->facts);
        }
        struct size_set reads = row_facts_reads(facts);
        if (reads.count) {
            if (!next_reads.some && size_set_equal(reads, *self.body_reads)) {
                saw_same_as_old = true;
            } else {
                if (!next_reads.some)
                    next_reads = (struct size_set_option){
                        true, saw_same_as_old ? size_set_clone(*self.body_reads) : (struct size_set){}};
                EACH (r, reads)
                    size_set_add(&next_reads.value, *r);
            }
        }
        PUSH(&mounted, ((struct list_mounted){child, slot, facts}));
    }
    if (!next_reads.some) {
        if (!saw_same_as_old && self.body_reads->count)
            self.body_reads = BOX((struct size_set){});
    } else if (!size_set_equal(next_reads.value, *self.body_reads)) {
        self.body_reads = BOX(next_reads.value);
    }
    struct slot_id_list inserted = {};
    struct core_fault fault = {};
    if (!tree_place_prepared(turn, parent, edits, previous, &live, plan_value_text, links_held,
                             program->publish, program->publish_context, nullptr, nullptr, program->literals,
                             &inserted, &fault))
        return place_failed_fault(error, fault);
    if (inserted.count || dropped.count || updated.count) {
        OWN(&self.mounts, generations_mounts_clone(self.mounts));
        struct generations_mounts *mounts = self.mounts;
        struct slot_id_list after = {};
        for (uint32_t u = 0; u < updated.count; u++) {
            const struct place_update *update = &updated.at[u];
            after.count = 0;
            struct slot_id_list subtree = generations_walk_subtree(&walk, turn, update->id);
            EACH (x, subtree) {
                PUSH(&after, *x);
                generations_mounts_keep_or_take(mounts, *x);
            }
            struct slot_id_list before = SUBLIST(updated_nodes, update->range.start, update->range.end);
            if (!slot_id_list_equal(before, after)) {
                EACH (x, before)
                    if (!place_slot_ids_has(after, *x))
                        PUSH(&dropped, *x);
            }
        }
        generations_mounts_exchange(mounts, &mounted, inserted, dropped, &walk, turn);
    }
    self.mounted = BOX(mounted);
    out->index_turn = (struct index_turn_option){};
    out->list = self;
    out->live = instances_instances_plan_value_staged(previous, removed, dropped, live);
    return true;
}
