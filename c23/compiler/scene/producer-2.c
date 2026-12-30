// scene/src/producer.rs
#include "compared.h"

static const uint32_t OLD_INDEX_MISSING = UINT32_MAX;
static const uint32_t CHILD_DIFF = 1u << 31;
static const uint32_t INDEX_MASK = 0x7FFFFFFFu;

static struct u32_list_u32_list_pair producer_stripped_diff_slices(struct u32_list old, struct u32_list new);

enum { LOCAL_EDIT_LIMIT = 16 };

// The node ids that an edit touches, with their range.
struct producer_edit_ids {
    uint32_t ids[LOCAL_EDIT_LIMIT];
    uint32_t count;
    uint32_t min_id, max_id;
};

static bool producer_edit_has(const struct producer_edit_ids *s, uint32_t id) {
    for (uint32_t i = 0; i < s->count; i++)
        if (s->ids[i] == id)
            return true;
    return false;
}

// Records an id of the edit. False when the edit is too large or repeats an id.
static bool producer_edit_record(struct producer_edit_ids *s, uint32_t id) {
    if (s->count == LOCAL_EDIT_LIMIT || producer_edit_has(s, id))
        return false;
    s->ids[s->count++] = id;
    if (id < s->min_id)
        s->min_id = id;
    if (id > s->max_id)
        s->max_id = id;
    return true;
}

// Whether a node id is outside the edit, that is, not among the items of `extra`.
static bool producer_edit_keeps(struct scene_item_list extra, uint32_t id) {
    for (uint32_t i = 0; i < extra.count; i++)
        if (extra.at[i].node.node == id)
            return false;
    return true;
}

static bool producer_edit_any_kept(struct scene_item_list extra, struct u32_list children) {
    for (uint32_t i = 0; i < children.count; i++)
        if (producer_edit_keeps(extra, children.at[i]))
            return true;
    return false;
}

// Avoid both indexes for field edits and a single insertion or deletion in preorder. A changed edge to a
// retained child can be a move. Let the indexed diff find its old and new parents, even if the child's own
// record is equal.
// producer.rs:562-631
struct scene_item_ref_list_removal_list_pair_option producer_local_edits(struct scene_item_list old,
                                                                         struct scene_item_list new,
                                                                         size_t prefix, size_t suffix) {
    size_t gap = old.count > new.count ? old.count - new.count : new.count - old.count;
    if (gap > LOCAL_EDIT_LIMIT)
        return (struct scene_item_ref_list_removal_list_pair_option){};
    struct scene_item_list a = SUBLIST(old, prefix, old.count);
    struct scene_item_list b = SUBLIST(new, prefix, new.count);
    size_t common = (a.count < b.count ? a.count : b.count) - suffix;
    struct scene_item_list removed = SUBLIST(a, common, a.count - suffix);
    struct scene_item_list inserted = SUBLIST(b, common, b.count - suffix);
    struct scene_item_list extra = removed.count ? removed : inserted;
    struct producer_edit_ids ids = {.min_id = UINT32_MAX};
    for (size_t i = 0; i < extra.count; i++) {
        if (!producer_edit_record(&ids, extra.at[i].node.node)
            || producer_edit_any_kept(extra, extra.at[i].children))
            return (struct scene_item_ref_list_removal_list_pair_option){};
    }
    struct scene_item_ref_list upserts = {};
    for (size_t i = 0; i < common; i++) {
        const struct scene_item *before = &a.at[i];
        const struct scene_item *after = &b.at[i];
        if (scene_item_equal(before, after))
            continue;
        if (scene_node_key(&before->node) != scene_node_key(&after->node))
            return (struct scene_item_ref_list_removal_list_pair_option){};
        if (!producer_edit_record(&ids, after->node.node))
            return (struct scene_item_ref_list_removal_list_pair_option){};
        if (!u32_list_equal(before->children, after->children)) {
            struct u32_list_u32_list_pair diff =
                producer_stripped_diff_slices(before->children, after->children);
            if (producer_edit_any_kept(extra, diff.first) || producer_edit_any_kept(extra, diff.second))
                return (struct scene_item_ref_list_removal_list_pair_option){};
        }
        PUSH(&upserts, after);
    }
    // The longer walk includes every touched id. An extra occurrence outside
    // the edit needs the same duplicate handling as a whole comparison.
    const struct scene_item_list longer = old.count > new.count ? old : new;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < longer.count; i++) {
        uint32_t id = longer.at[i].node.node;
        if (id >= ids.min_id && id <= ids.max_id && producer_edit_has(&ids, id))
            seen++;
    }
    if (seen != ids.count)
        return (struct scene_item_ref_list_removal_list_pair_option){};
    for (size_t i = 0; i < inserted.count; i++)
        PUSH(&upserts, &inserted.at[i]);
    struct removal_list removals = {};
    for (size_t i = 0; i < removed.count; i++)
        PUSH(&removals, removal_new(scene_node_key(&removed.at[i].node), SCENE_TABLE_NODE));
    return (struct scene_item_ref_list_removal_list_pair_option){true, {upserts, removals}};
}

// producer.rs:634-640
static struct u32_list_u32_list_pair producer_stripped_diff_slices(struct u32_list old, struct u32_list new) {
    size_t prefix = 0;
    while (prefix < old.count && prefix < new.count && old.at[prefix] == new.at[prefix])
        prefix++;
    struct u32_list a = SUBLIST(old, prefix, old.count);
    struct u32_list b = SUBLIST(new, prefix, new.count);
    size_t suffix = 0;
    while (suffix < a.count && suffix < b.count && a.at[a.count - 1 - suffix] == b.at[b.count - 1 - suffix])
        suffix++;
    return (struct u32_list_u32_list_pair){SUBLIST(a, 0, a.count - suffix), SUBLIST(b, 0, b.count - suffix)};
}

// A list of `count` copies of `value`.
static struct u32_list producer_u32_filled(uint32_t value, size_t count) {
    struct u32_list list = {allocate(count * sizeof(uint32_t)), (uint32_t)count, (uint32_t)count};
    for (size_t i = 0; i < count; i++)
        list.at[i] = value;
    return list;
}

// producer.rs:651-682
struct old_index_u32_u32_triple_option old_index_build(struct scene_item_list items) {
    if (!items.count) {
        struct old_index empty = {.kind = OLD_INDEX_DENSE, .dense = {.base = 0}};
        return (struct old_index_u32_u32_triple_option){true, {empty, UINT32_MAX, 0}};
    }
    uint32_t min_id = UINT32_MAX, max_id = 0;
    for (uint32_t i = 0; i < items.count; i++) {
        uint32_t id = items.at[i].node.node;
        if (id < min_id)
            min_id = id;
        if (id > max_id)
            max_id = id;
    }
    size_t span = max_id - min_id;
    if (span <= (size_t)items.count * 4 + 64) {
        struct u32_list slots = producer_u32_filled(OLD_INDEX_MISSING, span + 1);
        for (uint32_t idx = 0; idx < items.count; idx++) {
            uint32_t *slot = &slots.at[items.at[idx].node.node - min_id];
            if (*slot != OLD_INDEX_MISSING)
                return (struct old_index_u32_u32_triple_option){};
            *slot = idx;
        }
        struct old_index index = {.kind = OLD_INDEX_DENSE, .dense = {.base = min_id, .slots = slots}};
        return (struct old_index_u32_u32_triple_option){true, {index, min_id, max_id}};
    }
    struct u32_u32_map map = {};
    for (uint32_t idx = 0; idx < items.count; idx++) {
        bool fresh;
        uint32_t *slot = u32_u32_map_entry(&map, items.at[idx].node.node, &fresh);
        if (!fresh)
            return (struct old_index_u32_u32_triple_option){};
        *slot = idx;
    }
    struct old_index index = {.kind = OLD_INDEX_SPARSE, .sparse = map};
    return (struct old_index_u32_u32_triple_option){true, {index, min_id, max_id}};
}

// producer.rs:685-694
struct u32_option old_index_get(const struct old_index *self, uint32_t id) {
    if (self->kind == OLD_INDEX_DENSE) {
        if (id < self->dense.base)
            return (struct u32_option){};
        size_t off = id - self->dense.base;
        if (off >= self->dense.slots.count)
            return (struct u32_option){};
        uint32_t idx = self->dense.slots.at[off];
        return idx != OLD_INDEX_MISSING ? (struct u32_option){true, idx} : (struct u32_option){};
    }
    const uint32_t *value = u32_u32_map_get(self->sparse, id);
    return value ? (struct u32_option){true, *value} : (struct u32_option){};
}

// The state of `producer_diff_items`: the old middle with its index, the new position of each
// old node, the new nodes that the old middle lacks, and the new and old parent of each child
// whose parent changed.
struct producer_diff {
    struct old_index index;
    uint32_t mid_min, mid_max;
    struct u32_list new_for_old;
    struct u32_set fresh;
    struct u32_u32_option_u32_option_pair_map parents;
};

// A held child outside the middle survives in one of the equal runs.
static bool producer_diff_survives(const struct producer_diff *d, uint32_t id) {
    struct u32_option old_pos = old_index_get(&d->index, id);
    return !old_pos.some || d->new_for_old.at[old_pos.value] != OLD_INDEX_MISSING;
}

static bool producer_diff_retained(const struct producer_diff *d, uint32_t id) {
    return !u32_set_has(d->fresh, id);
}

static void producer_diff_old_parent(struct producer_diff *d, uint32_t child, uint32_t parent) {
    u32_u32_option_u32_option_pair_map_entry(&d->parents, child, nullptr)->first =
        (struct u32_option){true, parent};
}

static void producer_diff_new_parent(struct producer_diff *d, uint32_t child, uint32_t parent) {
    u32_u32_option_u32_option_pair_map_entry(&d->parents, child, nullptr)->second =
        (struct u32_option){true, parent};
}

static bool producer_diff_moved(const struct producer_diff *d, uint32_t id) {
    if (!d->parents.count)
        return false;
    struct u32_option_u32_option_pair *parent = u32_u32_option_u32_option_pair_map_get(d->parents, id);
    return parent && !u32_option_equal(parent->first, parent->second);
}

// Checks the ids of a part outside the middle and adds the items that moved to `upserts`.
static bool producer_diff_outer(const struct producer_diff *d, struct scene_item_list items,
                                struct scene_item_ref_list *upserts, struct slice *error) {
    for (uint32_t i = 0; i < items.count; i++) {
        const struct scene_item *item = &items.at[i];
        uint32_t id = item->node.node;
        bool in_middle = id >= d->mid_min && id <= d->mid_max;
        if (in_middle && (old_index_get(&d->index, id).some || !producer_diff_retained(d, id))) {
            *error = format("node {} has two records in one revision", id);
            return false;
        }
        if (producer_diff_moved(d, id))
            PUSH(upserts, item);
    }
    return true;
}

// Compute node upserts and removals in walk order.
// producer.rs:698-820
bool producer_diff_items(const struct scene_tables *last, const struct scene_tables *tables, size_t prefix,
                         size_t suffix, struct scene_item_ref_list_removal_list_pair *out,
                         struct slice *error) {
    struct scene_item_list old_mid = SUBLIST(last->items, prefix, last->items.count - suffix);
    struct scene_item_list new_mid = SUBLIST(tables->items, prefix, tables->items.count - suffix);

    // The top bit marks a changed child list. Leave the all-ones value for missing nodes.
    if (old_mid.count > INDEX_MASK || new_mid.count > OLD_INDEX_MISSING) {
        *out = producer_diff_items_placed(last, tables);
        return true;
    }
    struct old_index_u32_u32_triple_option built = old_index_build(old_mid);
    if (!built.some) {
        *out = producer_diff_items_placed(last, tables);
        return true;
    }
    struct producer_diff d = {.index = built.value.first,
                              .mid_min = built.value.second,
                              .mid_max = built.value.third,
                              .new_for_old = producer_u32_filled(OLD_INDEX_MISSING, old_mid.count)};
    struct u32_list old_for_new = {};
    for (uint32_t idx = 0; idx < new_mid.count; idx++) {
        uint32_t id = new_mid.at[idx].node.node;
        struct u32_option old_pos = old_index_get(&d.index, id);
        if (old_pos.some) {
            uint32_t *slot = &d.new_for_old.at[old_pos.value];
            if (*slot != OLD_INDEX_MISSING) {
                *error = format("node {} has two records in one revision", id);
                return false;
            }
            *slot = idx;
            PUSH(&old_for_new, old_pos.value);
        } else {
            if (id < d.mid_min)
                d.mid_min = id;
            if (id > d.mid_max)
                d.mid_max = id;
            if (!u32_set_add(&d.fresh, id)) {
                *error = format("node {} has two records in one revision", id);
                return false;
            }
            PUSH(&old_for_new, OLD_INDEX_MISSING);
        }
    }
    struct removal_list removals = {};
    for (uint32_t oi = 0; oi < old_mid.count; oi++) {
        const struct scene_item *old_item = &old_mid.at[oi];
        uint32_t id = old_item->node.node;
        uint32_t ni = d.new_for_old.at[oi];
        if (ni != OLD_INDEX_MISSING && new_mid.at[ni].node.generation == old_item->node.generation) {
            const struct scene_item *new_item = &new_mid.at[ni];
            if (!u32_list_equal(old_item->children, new_item->children)) {
                old_for_new.at[ni] |= CHILD_DIFF;
                struct u32_list_u32_list_pair diff =
                    producer_stripped_diff_slices(old_item->children, new_item->children);
                for (uint32_t i = 0; i < diff.first.count; i++)
                    if (producer_diff_survives(&d, diff.first.at[i]))
                        producer_diff_old_parent(&d, diff.first.at[i], id);
                for (uint32_t i = 0; i < diff.second.count; i++)
                    if (producer_diff_retained(&d, diff.second.at[i]))
                        producer_diff_new_parent(&d, diff.second.at[i], id);
            }
        } else {
            PUSH(&removals, removal_new(scene_node_key(&old_item->node), SCENE_TABLE_NODE));
            for (uint32_t i = 0; i < old_item->children.count; i++)
                if (producer_diff_survives(&d, old_item->children.at[i]))
                    producer_diff_old_parent(&d, old_item->children.at[i], id);
        }
    }
    for (uint32_t ni = 0; ni < new_mid.count; ni++) {
        const struct scene_item *new_item = &new_mid.at[ni];
        uint32_t oi = old_for_new.at[ni];
        bool is_fresh = oi == OLD_INDEX_MISSING
                        || old_mid.at[oi & INDEX_MASK].node.generation != new_item->node.generation;
        if (is_fresh)
            for (uint32_t i = 0; i < new_item->children.count; i++)
                if (producer_diff_retained(&d, new_item->children.at[i]))
                    producer_diff_new_parent(&d, new_item->children.at[i], new_item->node.node);
    }
    // An equal record can still have a changed parent. Emit it in walk order
    // without rebuilding the index for the entire scene.
    struct scene_item_ref_list upserts = {};
    if (!producer_diff_outer(&d, SUBLIST(tables->items, 0, prefix), &upserts, error))
        return false;
    for (uint32_t ni = 0; ni < new_mid.count; ni++) {
        const struct scene_item *new_item = &new_mid.at[ni];
        uint32_t packed = old_for_new.at[ni];
        bool changed = packed == OLD_INDEX_MISSING || (packed & CHILD_DIFF) != 0
                       || !scene_node_equal(&old_mid.at[packed & INDEX_MASK].node, &new_item->node)
                       || producer_diff_moved(&d, new_item->node.node);
        if (changed)
            PUSH(&upserts, new_item);
    }
    if (!producer_diff_outer(&d, SUBLIST(tables->items, tables->items.count - suffix, tables->items.count),
                             &upserts, error))
        return false;
    *out = (struct scene_item_ref_list_removal_list_pair){upserts, removals};
    return true;
}

// producer.rs:822-833
struct scene_item_ref_list_removal_list_pair producer_diff_items_placed(
    const struct scene_tables *last, const struct scene_tables *tables) {
    struct producer_placed old_placed = producer_placed_of(last);
    struct producer_placed new_placed = producer_placed_of(tables);
    struct removal_list removals = {};
    for (uint32_t i = 0; i < last->items.count; i++) {
        const struct scene_item *item = &last->items.at[i];
        struct scene_item_ref_u32_option_pair_option now = producer_placed_get(&new_placed, item->node.node);
        if (!now.some || now.value.first->node.generation != item->node.generation)
            PUSH(&removals, removal_new(scene_node_key(&item->node), SCENE_TABLE_NODE));
    }
    struct scene_item_ref_list upserts = {};
    for (uint32_t i = 0; i < tables->items.count; i++) {
        const struct scene_item *item = &tables->items.at[i];
        struct scene_item_ref_u32_option_pair_option before =
            producer_placed_get(&old_placed, item->node.node);
        struct scene_item_ref_u32_option_pair_option after =
            producer_placed_get(&new_placed, item->node.node);
        bool same = !before.some ? !after.some
                                 : after.some && scene_item_equal(before.value.first, after.value.first)
                                       && u32_option_equal(before.value.second, after.value.second);
        if (!same)
            PUSH(&upserts, item);
    }
    return (struct scene_item_ref_list_removal_list_pair){upserts, removals};
}

// producer.rs:842-868
struct producer_placed producer_placed_of(const struct scene_tables *t) {
    uint32_t max_id = 0;
    for (uint32_t i = 0; i < t->items.count; i++)
        if (t->items.at[i].node.node > max_id)
            max_id = t->items.at[i].node.node;
    if (max_id <= (size_t)t->items.count * 4 + 64) {
        size_t len = (size_t)max_id + 1;
        struct scene_item_ref_u32_option_pair_option_list slots = {
            allocate(len * sizeof(struct scene_item_ref_u32_option_pair_option)), (uint32_t)len,
            (uint32_t)len};
        for (uint32_t i = 0; i < t->items.count; i++) {
            const struct scene_item *item = &t->items.at[i];
            slots.at[item->node.node] = (struct scene_item_ref_u32_option_pair_option){true, {item, {}}};
        }
        for (uint32_t i = 0; i < t->items.count; i++) {
            const struct scene_item *item = &t->items.at[i];
            for (uint32_t c = 0; c < item->children.count; c++) {
                uint32_t child = item->children.at[c];
                if (child < slots.count && slots.at[child].some)
                    slots.at[child].value.second = (struct u32_option){true, item->node.node};
            }
        }
        return (struct producer_placed){.kind = PRODUCER_PLACED_DENSE, .dense = slots};
    }
    struct u32_scene_item_ref_u32_option_pair_map placed = {};
    for (uint32_t i = 0; i < t->items.count; i++) {
        const struct scene_item *item = &t->items.at[i];
        u32_scene_item_ref_u32_option_pair_map_put(&placed, item->node.node,
                                                   (struct scene_item_ref_u32_option_pair){item, {}});
    }
    for (uint32_t i = 0; i < t->items.count; i++) {
        const struct scene_item *item = &t->items.at[i];
        for (uint32_t c = 0; c < item->children.count; c++) {
            struct scene_item_ref_u32_option_pair *entry =
                u32_scene_item_ref_u32_option_pair_map_get(placed, item->children.at[c]);
            if (entry)
                entry->second = (struct u32_option){true, item->node.node};
        }
    }
    return (struct producer_placed){.kind = PRODUCER_PLACED_SPARSE, .sparse = placed};
}

// producer.rs:871-876
struct scene_item_ref_u32_option_pair_option producer_placed_get(const struct producer_placed *self,
                                                                 uint32_t id) {
    if (self->kind == PRODUCER_PLACED_DENSE)
        return id < self->dense.count ? self->dense.at[id] : (struct scene_item_ref_u32_option_pair_option){};
    struct scene_item_ref_u32_option_pair *entry =
        u32_scene_item_ref_u32_option_pair_map_get(self->sparse, id);
    return entry ? (struct scene_item_ref_u32_option_pair_option){true, *entry}
                 : (struct scene_item_ref_u32_option_pair_option){};
}

// producer.rs:882-895
bool producer_own_effect_revision(struct producer *self, struct scene_revision *out, struct slice *error) {
    if (!self->acknowledged.some) {
        *error = TEXT("publish a whole scene before its effect");
        return false;
    }
    if (self->out.some) {
        *error = TEXT("acknowledge the revision in flight before publishing its successor");
        return false;
    }
    uint64_t base = self->acknowledged.value.first;
    struct scene_revision revision = {};
    if (!scene_producer_effect_revision(&self->walked, base, self->revision, &revision, error))
        return false;
    uint64_t number = revision.header.revision;
    self->walked.header = revision.header;
    self->revision = number;
    self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){
        true, {number, TAKE(&self->acknowledged.value.second), {}}};
    *out = revision;
    return true;
}

// producer.rs:898-902
bool scene_producer_effect_revision(const struct snapshot_snapshot *shown, uint64_t base, uint64_t last,
                                    struct scene_revision *out, struct slice *error) {
    if (last == UINT64_MAX) {
        *error = TEXT("revision sequence exhausted; restart the session");
        return false;
    }
    struct scene_header header = shown->header;
    header.revision = last + 1;
    header.base = base;
    header.whole = 0;
    header.tables = 0;
    const struct scene_sides sides = {};
    return scene_encode(header, shown->roots, (struct scene_item_ref_list){}, &sides, (struct removal_list){},
                        out, error);
}

#if EXACT_NATIVE
// producer.rs:916-918
uint64_t producer_acknowledged_revision(const struct producer *self) {
    return self->acknowledged.some ? self->acknowledged.value.first : 0;
}
#endif

// producer.rs:924-926
const struct scene_tables *producer_acknowledged_tables(const struct producer *self) {
    if (!self->acknowledged.some || !self->acknowledged.value.second.some)
        return nullptr;
    return &self->acknowledged.value.second.value;
}

// producer.rs:929-931
uint64_t producer_session(const struct producer *self) {
    return self->session;
}
