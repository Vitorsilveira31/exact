// engine/core/src/keyed/siblings.rs
#include "../core.h"

static bool siblings_part_plan_value_is_loop(const struct siblings_part_plan_value *self);

static bool siblings_fault(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

// Whether two sets share an item: `!a.is_disjoint(b)`.
static bool siblings_overlap(struct size_set a, struct size_set b) {
    EACH (item, a)
        if (size_set_has(b, *item))
            return true;
    return false;
}

// siblings.rs:389-395
void siblings_plan_value_enter_arm(struct siblings_plan_value *self, struct slice prefix) {
    struct slice suffix = {};
    bool has_suffix = self->parts.count && slice_strip_prefix(self->parts.at[0].path, prefix, &suffix);
    bool written = slice_list_has(self->writes, prefix);
    if (written || !(has_suffix && slice_starts(suffix, TEXT("/"))))
        self->parts.count = 0;
}

// siblings.rs:397-401
struct size_set *siblings_plan_value_guard_reads(const struct siblings_plan_value *self, size_t index) {
    if (index >= self->parts.count)
        return nullptr;
    const struct siblings_part_plan_value *row = &self->parts.at[index];
    if (!row->reads)
        return nullptr;
    if (row->first_else && !row->volatile_ && siblings_overlap(self->changed, *row->reads))
        return SHARE(row->reads);
    return nullptr;
}

// siblings.rs:403-448
struct size_option siblings_plan_value_begin(struct siblings_plan_value *self, size_t index,
                                             struct slice path, struct size_set *reads,
                                             struct size_size_size_triple start, size_t remaining,
                                             bool guard_unchanged, bool (*retain)(void *context, size_t),
                                             void *context) {
    if (self->disabled)
        return (struct size_option){};
    bool fresh = index == self->parts.count;
    if (fresh)
        PUSH(&self->parts, siblings_plan_value_part(path));
    struct siblings_part_plan_value *part = &self->parts.at[index];
    part->old_rows = part->rows;
    // A keyed prefix includes the full length-delimited identity.
    // Replay on overflow so the binding that exceeds the limit reports it.
    part->reuse = !fresh && !part->volatile_ && part->bytes <= remaining
                  && (guard_unchanged || !part->reads || !siblings_overlap(self->changed, *part->reads))
                  && !siblings_has_write_under(self->writes, path) && retain(context, part->outer);
    if (part->reuse) {
        self->reused += 1;
        siblings_part_plan_value_merge_reads(part, reads);
        return (struct size_option){true, part->bytes};
    }
    struct siblings_part_plan_value_list children =
        siblings_part_plan_value_list_clone(siblings_part_plan_value_child_slice(part));
    struct siblings_frame_plan_value frame = {};
    frame.parents = REPLACE(&self->parts, children);
    frame.earlier = TAKE(reads);
    frame.prior_reuse = self->reused;
    frame.start = start;
    PUSH(&self->stack, frame);
    return (struct size_option){};
}

// siblings.rs:450-492
void siblings_plan_value_finish(struct siblings_plan_value *self, size_t index, struct size_set *reads,
                                struct size_size_size_triple end, bool first_else) {
    struct siblings_frame_plan_value *top = POP(&self->stack);
    if (!top)
        return;
    struct siblings_frame_plan_value frame = *top;
    struct siblings_part_plan_value_list children = REPLACE(&self->parts, frame.parents);
    struct size_set own_reads = REPLACE(reads, frame.earlier);
    struct size_set *shared = nullptr;
    if (own_reads.count) {
        struct size_set *prior = self->parts.at[index].reads;
        struct size_set *prev = index ? self->parts.at[index - 1].reads : nullptr;
        if (prior && size_set_equal(*prior, own_reads))
            shared = SHARE(prior);
        else if (prev && size_set_equal(*prev, own_reads))
            shared = SHARE(prev);
        else
            shared = BOX(own_reads);
    }
    struct siblings_part_plan_value *part = &self->parts.at[index];
    part->first_else = first_else;
    part->partial = self->reused > frame.prior_reuse;
    part->children = (struct siblings_part_plan_value_list_option){children.count > 0, children};
    part->leaves = nullptr;
    part->reads = shared;
    siblings_part_plan_value_merge_reads(part, reads);
    if (siblings_part_plan_value_is_loop(part)) {
        struct siblings_part_plan_value_list rows = siblings_part_plan_value_child_slice(part);
        part->rows = 0;
        EACH (row, rows)
            part->rows += row->rows;
    } else {
        part->rows = end.first - frame.start.first;
    }
    part->bytes = end.second - frame.start.second;
    part->outer = end.third - frame.start.third;
    part->volatile_ = frame.volatile_;
    if (frame.volatile_)
        siblings_plan_value_invalidate(self);
}

// siblings.rs:497-500
struct siblings_leaves_plan_value *siblings_plan_value_leaves(const struct siblings_plan_value *self,
                                                              size_t index) {
    if (self->disabled || !self->stack.count)
        return nullptr;
    const struct siblings_frame_plan_value *frame = LAST(self->stack);
    if (index >= frame->parents.count)
        return nullptr;
    return SHARE(frame->parents.at[index].leaves);
}

// siblings.rs:504-516
void siblings_plan_value_hold(struct siblings_plan_value *self, size_t index,
                              struct siblings_leaves_plan_value leaves,
                              struct refreshed_plan_value_option refreshed) {
    if (self->disabled || index >= self->parts.count)
        return;
    struct siblings_part_plan_value *part = &self->parts.at[index];
    part->leaves = BOX(leaves);
    if (!refreshed.some)
        return;
    part->children = (struct siblings_part_plan_value_list_option){};
    part->rows = part->old_rows;
    part->reuse = true;
    self->reused += 1;
    PUSH(&self->refreshed, {part->path, refreshed.value});
}

// siblings.rs:518-520
struct slice_refreshed_plan_value_pair_list siblings_plan_value_refreshed(
    const struct siblings_plan_value *self) {
    return self->refreshed;
}

// siblings.rs:522-530
struct refreshed_plan_value_list siblings_plan_value_take_refreshed(struct siblings_plan_value *self) {
    struct refreshed_plan_value_list out = {};
    struct slice_refreshed_plan_value_pair_list taken = TAKE(&self->refreshed);
    EACH (pair, taken)
        PUSH(&out, pair->second);
    return out;
}

// siblings.rs:532-538
struct siblings_part_plan_value_list siblings_plan_value_retained(const struct siblings_plan_value *self) {
    if (self->reused)
        return self->parts;
    return (struct siblings_part_plan_value_list){};
}

// siblings.rs:542-546
static bool siblings_part_plan_value_is_loop(const struct siblings_part_plan_value *self) {
    struct siblings_part_plan_value_list children = siblings_part_plan_value_child_slice(self);
    return children.count > 0 && children.at[0].item.some;
}

// siblings.rs:548-555
struct siblings_part_plan_value_list siblings_part_plan_value_below(
    const struct siblings_part_plan_value *self) {
    // A complete replacement must also retire the old arm's bindings.
    if (siblings_part_plan_value_is_loop(self) || !self->partial)
        return (struct siblings_part_plan_value_list){};
    return siblings_part_plan_value_child_slice(self);
}

// siblings.rs:560-569
struct siblings_part_plan_value_ref_list siblings_spans(struct siblings_part_plan_value_list parts) {
    struct siblings_part_plan_value_ref_list out = {};
    EACH (part, parts) {
        struct siblings_part_plan_value_list children = siblings_part_plan_value_child_slice(part);
        if (!part->reuse && siblings_part_plan_value_is_loop(part) && part->partial) {
            EACH (child, children)
                PUSH(&out, child);
        } else {
            PUSH(&out, part);
        }
    }
    return out;
}

// siblings.rs:579-585
void siblings_replaced_record(struct siblings_replaced *self, struct siblings_part_plan_value_list parts) {
    struct siblings_part_plan_value_ref_list spans = siblings_spans(parts);
    EACH (part, spans) {
        const struct siblings_part_plan_value *p = *part;
        if (!p->reuse && siblings_part_plan_value_below(p).count == 0)
            PUSH(&self->paths, p->path);
    }
}

// siblings.rs:589-647
bool siblings_replaced_place(struct siblings_replaced *self, struct siblings_part_plan_value_list parts,
                             struct core_turn *turn, struct slot_id parent,
                             struct core_tree_node_plan_value_list *nodes,
                             struct slice_refreshed_plan_value_pair_list refreshed,
                             const struct instances_instances_plan_value *previous,
                             struct slice (*text)(const struct plan_value *), struct slot_id_list *out,
                             struct core_fault *error) {
    const struct keyed_collection *current = core_turn_collection(turn, parent);
    if (!current)
        return siblings_fault(error, CORE_FAULT_INVALID_PLAN);
    const struct counted_order_tree *order = keyed_collection_order(current);
    // The ids of the collection in order; the refreshed lists take their slots from them.
    struct slot_id_list current_ids = keyed_collection_iter(current);
    bool standing = refreshed.count > 0;
    size_t standing_at = 0, standing_pos = 0;
    size_t before = 0, after = 0;
    struct slot_id_list dropped = {};
    struct u32_list positions = {};
    size_t at = self->fields.count;
    struct siblings_part_plan_value_ref_list spans = siblings_spans(parts);
    EACH (part_ref, spans) {
        const struct siblings_part_plan_value *part = *part_ref;
        if (!part->reuse) {
            uint32_t first = dropped.count;
            for (size_t k = before; k < before + part->old_rows; k++) {
                struct slot_id id;
                if (!counted_order_tree_select_logical(order, (uint32_t)k, &id, error))
                    return false;
                PUSH(&dropped, id);
            }
            if (siblings_part_plan_value_below(part).count == 0
                && instances_instances_plan_value_has_fields(previous))
                EXTEND(&self->fields, SUBLIST(dropped, first, dropped.count));
            for (size_t k = after; k < after + part->rows; k++) {
                if (k > UINT32_MAX)
                    return siblings_fault(error, CORE_FAULT_INTEGER_OVERFLOW);
                PUSH(&positions, (uint32_t)k);
            }
        } else if (standing) {
            EACH (entry, refreshed) {
                if (entry->first.at != part->path.at || entry->first.length != part->path.length)
                    continue;
                size_t passed = before - standing_at;
                standing_at = before + part->rows;
                struct slot_id_list slots = {};
                // A part without rows takes nothing, so the walk does not move past the gap either.
                if (part->rows) {
                    size_t left = current_ids.count - standing_pos;
                    standing_pos += passed < left ? passed : left;
                    size_t taken = part->rows < current_ids.count - standing_pos
                                       ? part->rows
                                       : current_ids.count - standing_pos;
                    for (size_t k = standing_pos; k < standing_pos + taken; k++)
                        PUSH(&slots, current_ids.at[k]);
                    standing_pos += taken;
                }
                if (!entry->second.slots.some)
                    entry->second.slots = (struct slot_id_list_option){true, slots};
                break;
            }
        }
        before += part->old_rows;
        after += part->rows;
    }
    if (before != counted_order_tree_len(order) || positions.count != nodes->count)
        return siblings_fault(error, CORE_FAULT_INVALID_PLAN);
    while (at < self->fields.count) {
        const struct keyed_collection *children = core_turn_collection(turn, self->fields.at[at]);
        if (children)
            EXTEND(&self->fields, keyed_collection_iter(children));
        at++;
    }
    struct keyed_scalar_list_list rows = {};
    for (uint32_t i = 0; i < nodes->count; i++)
        PUSH(&rows, tree_take_fields(&nodes->at[i], text));
    struct slot_id_list_u32_list_pair_option selected = {true, {dropped, positions}};
    if (!core_turn_replace_sites(turn, parent, rows, selected, error))
        return false;
    const struct keyed_collection *placed = core_turn_collection(turn, parent);
    if (!placed)
        return siblings_fault(error, CORE_FAULT_INVALID_PLAN);
    const struct counted_order_tree *placed_order = keyed_collection_order(placed);
    struct slot_id_list placed_ids = {};
    EACH (position, positions) {
        struct slot_id id;
        if (!counted_order_tree_select_logical(placed_order, *position, &id, error))
            return false;
        PUSH(&placed_ids, id);
    }
    *out = placed_ids;
    return true;
}
