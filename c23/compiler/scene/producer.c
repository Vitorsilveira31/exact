// scene/src/producer.rs
#include "../core-engine/core-engine.h"
#include "compared.h"

#if EXACT_NATIVE
static bool producer_encode_delta(const struct producer *self, struct u32_list roots,
                                  struct scene_item_ref_list items, const struct scene_sides *rows,
                                  struct removal_list removals, struct scene_revision_option *out,
                                  struct slice *error);
static struct scene_revision_option producer_commit_delta(struct producer *self, struct scene_revision made,
                                                          struct scene_tables_option tables);
#endif
static bool producer_offer_from(struct producer *self, const struct scene_tables *projection,
                                struct scene_tables tables, struct slice *error);
static bool producer_make_if_changed(const struct producer *self,
                                     struct u64_scene_tables_ref_pair_option held,
                                     const struct scene_tables *tables, struct scene_revision_option *out,
                                     struct slice *error);
static bool scene_revision_encode_diff(struct scene_header header, const struct scene_tables *last,
                                       const struct scene_tables *tables,
                                       struct scene_item_ref_list_removal_list_pair_option tree_diff,
                                       struct scene_revision_option *out, struct slice *error);
static bool producer_diff_items_fast(const struct scene_tables *last, const struct scene_tables *tables,
                                     struct scene_item_ref_list_removal_list_pair_option *out,
                                     struct slice *error);
static struct scene_item_ref_list_removal_list_pair_option producer_same_order_field_edits(
    struct scene_item_list old, struct scene_item_list new, size_t prefix, size_t suffix);

// producer.rs:58-74
bool producer_new(uint64_t session, uint32_t generation, struct producer *out, struct slice *error) {
    if (session == 0 || generation == 0) {
        *error = TEXT("session or generation is zero; supply nonzero identities");
        return false;
    }
    *out = (struct producer){.session = session, .generation = generation};
#if EXACT_LATER_ROWS
    out->later = (struct later){};
#endif
    return true;
}

// producer.rs:82-84
const struct snapshot_snapshot *producer_snapshot(const struct producer *self) {
    return &self->walked;
}

// producer.rs:88-90
bool producer_walked(struct producer *self, struct scene_tables tables, struct scene_revision_option *out,
                     struct slice *error) {
    return producer_walked_from(self, nullptr, tables, out, error);
}

// producer.rs:93-99
bool producer_walked_from(struct producer *self, const struct scene_tables *projection,
                          struct scene_tables tables, struct scene_revision_option *out,
                          struct slice *error) {
    return producer_walk_projection(self, projection, tables, out, error);
}

// producer.rs:103-115
bool producer_walk_projection(struct producer *self, const struct scene_tables *projection,
                              struct scene_tables tables, struct scene_revision_option *out,
                              struct slice *error) {
    if (!producer_offer_from(self, projection, tables, error))
        return false;
#if EXACT_LATER_ROWS
    if (self->out.some && self->out.value.third.some)
        later_opens(&self->later, &self->walked, &self->out.value.third.value);
#endif
    if (self->out.some && self->out.value.third.some
        && !snapshot_snapshot_apply(&self->walked, &self->out.value.third.value, error))
        return false;
    *out = producer_take(self);
    return true;
}

// producer.rs:119-122
bool producer_next(struct producer *self, struct scene_tables tables, struct scene_revision_option *out,
                   struct slice *error) {
    if (!producer_offer(self, tables, error))
        return false;
    *out = producer_take(self);
    return true;
}

// producer.rs:125-127
struct scene_revision_option producer_take(struct producer *self) {
    if (!self->out.some || !self->out.value.third.some)
        return (struct scene_revision_option){};
    struct scene_revision_option taken = self->out.value.third;
    self->out.value.third = (struct scene_revision_option){};
    return taken;
}

// producer.rs:130-132
bool producer_based(const struct producer *self) {
    return self->acknowledged.some && !self->out.some;
}

#if EXACT_NATIVE
// producer.rs:134-172
static bool producer_encode_delta(const struct producer *self, struct u32_list roots,
                                  struct scene_item_ref_list items, const struct scene_sides *rows,
                                  struct removal_list removals, struct scene_revision_option *out,
                                  struct slice *error) {
    if (!producer_based(self)) {
        *error = TEXT("publish_delta needs an acknowledged base with nothing in flight");
        return false;
    }
    if (!items.count && !removals.count) {
        bool any = false;
        EACH_SIDE(side)
        if (side_of(side, rows)->count)
            any = true;
        if (!any) {
            *out = (struct scene_revision_option){};
            return true;
        }
    }
    uint64_t base = self->acknowledged.some ? self->acknowledged.value.first : 0;
    if (self->revision == UINT64_MAX) {
        *error = TEXT("revision sequence exhausted; restart the session");
        return false;
    }
    struct scene_header header = {
        .session = self->session,
        .revision = self->revision + 1,
        .base = base,
        .schema = SCENE_SCHEMA,
        .generation = self->generation,
    };
    struct scene_revision made;
    if (!scene_encode(header, roots, items, rows, removals, &made, error))
        return false;
    *out = (struct scene_revision_option){true, made};
    return true;
}

// producer.rs:174-178
static struct scene_revision_option producer_commit_delta(struct producer *self, struct scene_revision made,
                                                          struct scene_tables_option tables) {
    self->revision = made.header.revision;
    self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){
        true, {.first = self->revision, .second = tables}};
    return (struct scene_revision_option){true, made};
}

#if EXACT_NATIVE
// Encodes the staged delta against the projection and applies it to the walked snapshot. The host
// installs the rows afterwards.
static bool producer_encode_projected(struct producer *self, struct scene_tables *projection,
                                      struct scene_item_ref_list_scene_sides_removal_list_triple triple,
                                      void (*attach_replaces)(void *context, const struct scene_tables *,
                                                              struct scene_revision *),
                                      void *attach_replaces_context, struct scene_revision_option *made,
                                      struct slice *error) {
    if (!producer_encode_delta(self, projection->roots, triple.first, &triple.second, triple.third, made,
                               error))
        return false;
    if (!made->some)
        return true;
    attach_replaces(attach_replaces_context, projection, &made->value);
#if EXACT_LATER_ROWS
    later_opens(&self->later, &self->walked, &made->value);
#endif
    return snapshot_snapshot_apply(&self->walked, &made->value, error);
}

// producer.rs:184-203
bool producer_publish_projected_delta_helpers_staged(
    struct producer *self, struct scene_tables *projection, struct helpers_staged staged,
    struct scene_item_ref_list_scene_sides_removal_list_triple (*parts)(void *context,
                                                                        struct helpers_staged *),
    void *parts_context,
    void (*attach_replaces)(void *context, const struct scene_tables *, struct scene_revision *),
    void *attach_replaces_context,
    bool (*install)(void *context, struct scene_tables *, struct helpers_staged, struct scene_sides,
                    struct removal_list, struct slice *error),
    void *install_context, struct scene_revision_option *out, struct slice *error) {
    struct scene_item_ref_list_scene_sides_removal_list_triple triple = parts(parts_context, &staged);
    struct scene_revision_option made = {};
    if (!producer_encode_projected(self, projection, triple, attach_replaces, attach_replaces_context, &made,
                                   error))
        return false;
    if (!made.some) {
        *out = (struct scene_revision_option){};
        return true;
    }
    if (!install(install_context, projection, staged, triple.second, made.value.removals, error))
        return false;
    *out = producer_commit_delta(self, made.value, (struct scene_tables_option){});
    return true;
}

// producer.rs:184-203
bool producer_publish_projected_delta_structure_built(
    struct producer *self, struct scene_tables *projection, struct structure_built staged,
    struct scene_item_ref_list_scene_sides_removal_list_triple (*parts)(void *context,
                                                                        struct structure_built *),
    void *parts_context,
    void (*attach_replaces)(void *context, const struct scene_tables *, struct scene_revision *),
    void *attach_replaces_context,
    bool (*install)(void *context, struct scene_tables *, struct structure_built, struct scene_sides,
                    struct removal_list, struct slice *error),
    void *install_context, struct scene_revision_option *out, struct slice *error) {
    struct scene_item_ref_list_scene_sides_removal_list_triple triple = parts(parts_context, &staged);
    struct scene_revision_option made = {};
    if (!producer_encode_projected(self, projection, triple, attach_replaces, attach_replaces_context, &made,
                                   error))
        return false;
    if (!made.some) {
        *out = (struct scene_revision_option){};
        return true;
    }
    if (!install(install_context, projection, staged, triple.second, made.value.removals, error))
        return false;
    *out = producer_commit_delta(self, made.value, (struct scene_tables_option){});
    return true;
}
#endif

// producer.rs:291-295
#endif

void producer_restore_acknowledged_tables(struct producer *self, struct scene_tables tables) {
    if (self->acknowledged.some)
        self->acknowledged.value.second = (struct scene_tables_option){true, tables};
}

// producer.rs:299-301
bool producer_offer(struct producer *self, struct scene_tables tables, struct slice *error) {
    return producer_offer_from(self, nullptr, tables, error);
}

// producer.rs:303-349
static bool producer_offer_from(struct producer *self, const struct scene_tables *projection,
                                struct scene_tables tables, struct slice *error) {
    if (self->out.some && !self->out.value.third.some) {
        // The queued walk can outlive the caller's projection. Keep its base once, when the first walk
        // arrives behind a projected change.
        struct scene_tables_option *held = &self->out.value.second;
        if (!held->some)
            *held = (struct scene_tables_option){true, snapshot_snapshot_tables(&self->walked)};
        self->pending = (struct scene_tables_option){true, tables};
        return true;
    }
    if (self->out.some && self->out.value.second.some
        && scene_tables_equal(&self->out.value.second.value, &tables))
        return true;

    struct u64_scene_tables_ref_pair_option held = {};
    if (self->acknowledged.some) {
        const struct scene_tables *base =
            self->acknowledged.value.second.some ? &self->acknowledged.value.second.value : projection;
        if (!base) {
            *error = TEXT("supply the last projection for this walk");
            return false;
        }
        held = (struct u64_scene_tables_ref_pair_option){true, {self->acknowledged.value.first, base}};
    }
    struct scene_revision_option made = {};
    if (!producer_make_if_changed(self, held, &tables, &made, error))
        return false;
    if (!made.some) {
        // Composition can hide an edit. Even without a revision the caller replaces its projection, so
        // keep any displayed overlay.
        self->acknowledged =
            (struct u64_scene_tables_option_pair_option){true, {held.value.first, {true, tables}}};
        self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){};
        return true;
    }
    if (self->revision == UINT64_MAX) {
        *error = TEXT("revision sequence exhausted; restart the session");
        return false;
    }
    self->revision++;
    made.value.header.revision = self->revision;
    self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){
        true, {.first = self->revision, .second = {true, tables}, .third = made}};
    return true;
}

// producer.rs:353-368
bool producer_acknowledge(struct producer *self, struct acknowledgement ack, struct slice *error) {
    if (ack.session != self->session || ack.generation != self->generation) {
        *error = TEXT("an acknowledgement from another session; restart that consumer");
        return false;
    }
    uint64_t n = ack.revision;
    uint64_t at = self->acknowledged.some ? self->acknowledged.value.first : 0;
    if (n == at && at != 0)
        return true;
    if (self->out.some && self->out.value.first == n) {
        if (self->out.value.third.some) {
            *error = format("revision {} was published but not taken; acknowledge the revision presented", n);
            return false;
        }
    } else if (n > at && n <= self->revision) {
        *error =
            format("revision {} was replaced before it was taken; acknowledge the revision presented", n);
        return false;
    } else {
        *error = format(
            "revision {} was not published since the acknowledged one; acknowledge the revision presented",
            n);
        return false;
    }
    self->acknowledged =
        (struct u64_scene_tables_option_pair_option){true, {self->out.value.first, self->out.value.second}};
    self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){};
    if (self->pending.some) {
        struct scene_tables tables = self->pending.value;
        self->pending = (struct scene_tables_option){};
        return producer_offer(self, tables, error);
    }
    return true;
}

// producer.rs:371-373
void producer_refused(struct producer *self) {
    self->acknowledged = (struct u64_scene_tables_option_pair_option){};
    self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){};
    self->pending = (struct scene_tables_option){};
}

// producer.rs:379-402
// A revision of `tables`: whole until one is acknowledged, else a change against the acknowledged
// revision, or `None` when nothing changed. Either carries each node and row created or changed
// against what the consumer holds (nothing, for a whole snapshot), each node whose parent
// changed, each key removed, and the roots.
static bool producer_make_if_changed(const struct producer *self,
                                     struct u64_scene_tables_ref_pair_option held,
                                     const struct scene_tables *tables, struct scene_revision_option *out,
                                     struct slice *error) {
    struct scene_header header = {
        .session = self->session,
        .base = held.some ? held.value.first : 0,
        .schema = SCENE_SCHEMA,
        .generation = self->generation,
        .whole = held.some ? 0 : 1,
    };
    if (!held.some) {
        struct scene_item_ref_list refs = {};
        EACH (item, tables->items)
            PUSH(&refs, item);
        struct scene_revision made;
        if (!scene_encode_iter(header, tables->roots, refs, &tables->sides, (struct removal_list){}, &made,
                               error))
            return false;
        *out = (struct scene_revision_option){true, made};
        return true;
    }
    const struct scene_tables *last = held.value.second;
    struct scene_item_ref_list_removal_list_pair_option tree_diff = {};
    if (!producer_diff_items_fast(last, tables, &tree_diff, error))
        return false;
    return scene_revision_encode_diff(header, last, tables, tree_diff, out, error);
}

#if !EXACT_NATIVE
// producer.rs:409-439. A root reordering changes the tree even if every node row stays in place.
bool scene_revision_compared(struct scene_header header, const struct scene_tables *last,
                             const struct scene_tables *tables, struct scene_revision_option *out,
                             struct slice *error) {
    *out = (struct scene_revision_option){};
#if EXACT_TEXT_ROOT
    bool font = EXACT_ANDROID_CANVAS && !u64_scene_font_slice_pair_map_equal(last->sides.fonts, tables->sides.fonts);
    bool moved = !scene_item_list_equal(last->items, tables->items);
    if (!font && !moved)
        return true;
    struct scene_item_ref_list changed = {};
    if (moved)
        EACH (item, tables->items)
            PUSH(&changed, item);
    TRY(scene_encode_nodes_only(header, tables->roots, changed, (struct removal_list){}, &out->value, error));
    if (font) {
        struct sides_feed feed = {&out->value, &tables->sides, {.ok = true}};
        EACH_SIDE(side)
            if (side->table == SCENE_TABLE_FONT)
                sides_feed_side(side, &feed);
        if (!feed.third.ok) {
            *error = feed.third.error;
            return false;
        }
    }
    out->some = true;
    return true;
#else
    if (scene_tables_equal(last, tables))
        return true;
    struct scene_item_ref_list_removal_list_pair_option tree = {true, producer_diff_items_placed(last, tables)};
    return scene_revision_encode_diff(header, last, tables, tree, out, error);
#endif
}
#endif

// producer.rs:441-473
static bool scene_revision_encode_diff(struct scene_header header, const struct scene_tables *last,
                                       const struct scene_tables *tables,
                                       struct scene_item_ref_list_removal_list_pair_option tree_diff,
                                       struct scene_revision_option *out, struct slice *error) {
    bool same_tree = !tree_diff.some;
    struct scene_revision rev = {};
    if (same_tree)
        rev.header = header;
    else if (!scene_encode_nodes_only(header, tables->roots, tree_diff.value.first, tree_diff.value.second,
                                      &rev, error))
        return false;
    // Preserve removal order on the wire. Only the membership index needs sorting.
    struct sides_runs wiped_runs = sides_runs_from_removals(rev.removals);
    struct diff_encode diff = {
        .old = &last->sides,
        .new = &tables->sides,
        .wiped_runs = sides_runs_as_slice(&wiped_runs),
        .revision = &rev,
        .result = {.ok = true},
    };
    EACH_SIDE(side)
    diff_encode_side(side, &diff);
    if (!diff.result.ok) {
        *error = diff.result.error;
        return false;
    }
    if (same_tree) {
        if (rev.header.tables == 0) {
            *out = (struct scene_revision_option){};
            return true;
        }
        if (!scene_len32(tables->roots.count, &rev.header.roots, error))
            return false;
        EXTEND(&rev.children, tables->roots);
    }
    *out = (struct scene_revision_option){true, rev};
    return true;
}

// producer.rs:479-500
// Omit the tree only when both the roots and the walk are unchanged.
static bool producer_diff_items_fast(const struct scene_tables *last, const struct scene_tables *tables,
                                     struct scene_item_ref_list_removal_list_pair_option *out,
                                     struct slice *error) {
    struct scene_item_list old = last->items, new = tables->items;
    size_t prefix = 0, suffix = 0;
    *out = (struct scene_item_ref_list_removal_list_pair_option){};
    if (u32_list_equal(last->roots, tables->roots)) {
        while (prefix < old.count && prefix < new.count && scene_item_equal(&old.at[prefix], &new.at[prefix]))
            prefix++;
        if (prefix == old.count && prefix == new.count)
            return true;
        while (suffix < old.count - prefix && suffix < new.count - prefix
               && scene_item_equal(&old.at[old.count - 1 - suffix], &new.at[new.count - 1 - suffix]))
            suffix++;
        if (old.count == new.count) {
            *out = producer_same_order_field_edits(old, new, prefix, suffix);
            if (out->some)
                return true;
        }
        *out = producer_local_edits(old, new, prefix, suffix);
        if (out->some)
            return true;
    }
    struct scene_item_ref_list_removal_list_pair diff = {};
    if (!producer_diff_items(last, tables, prefix, suffix, &diff, error))
        return false;
    *out = (struct scene_item_ref_list_removal_list_pair_option){true, diff};
    return true;
}

// producer.rs:503-557
// Fast path for frame/flag updates in place without building full indexes.
static struct scene_item_ref_list_removal_list_pair_option producer_same_order_field_edits(
    struct scene_item_list old, struct scene_item_list new, size_t prefix, size_t suffix) {
    struct scene_item_ref_list_removal_list_pair_option none = {};
    size_t mid_end = old.count - suffix;
    struct scene_item_ref_list upserts = {};
    uint32_t min_id = UINT32_MAX, max_id = 0;
    for (size_t i = prefix; i < mid_end; i++) {
        const struct scene_item *before = &old.at[i], *after = &new.at[i];
        if (scene_item_equal(before, after))
            continue;
        if (scene_node_key(&before->node) != scene_node_key(&after->node)
            || !u32_list_equal(before->children, after->children))
            return none;
        uint32_t id = after->node.node;
        if (id < min_id)
            min_id = id;
        if (id > max_id)
            max_id = id;
        PUSH(&upserts, after);
    }
    // Check the edited ids against one another and against untouched siblings.
    // For sparse ids prefer the general diff over a bitmap of the whole span.
    size_t words = (size_t)(max_id - min_id) / 64 + 1;
    uint64_t stack[64] = {};
    uint64_t *bits;
    if (words <= 64)
        bits = stack;
    else if (words <= upserts.count)
        bits = allocate(words * sizeof *bits);
    else
        return none;
    for (uint32_t i = 0; i < upserts.count; i++) {
        size_t off = (size_t)(upserts.at[i]->node.node - min_id);
        uint64_t bit = 1ull << (off % 64);
        uint64_t *word = &bits[off / 64];
        if (*word & bit)
            return none;
        *word |= bit;
    }
    uint32_t seen = 0;
    for (uint32_t i = 0; i < new.count; i++) {
        uint32_t id = new.at[i].node.node;
        if (id >= min_id && id <= max_id) {
            size_t off = id - min_id;
            if (bits[off / 64] & (1ull << (off % 64)))
                seen++;
        }
    }
    if (seen != upserts.count)
        return none;
    return (struct scene_item_ref_list_removal_list_pair_option){true, {upserts, (struct removal_list){}}};
}
