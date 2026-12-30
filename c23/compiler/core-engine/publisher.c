// engine/core-engine/src/publisher.rs
#include "publisher.h"
#if !EXACT_NATIVE
#include "../scene/compared.h"
#include "../scene/side.h"

enum { MAX_BEHIND = 64 };

struct held_node {
    const struct scene_node *node;
    struct u32_list children;
};
struct held_entry {
    const struct scene_entry *row;
    struct u8_list text;
};
MAP(fold_nodes, uint32_t, struct held_node, u32_order);
MAP(fold_entries, uint64_t, struct held_entry, u64_order);

struct folded {
    struct u32_list roots;
    struct fold_nodes nodes;
    struct fold_entries entries;
};

static bool fail(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

// Removals precede upserts within each revision, even when a node changes generation.
static bool fold(struct folded *result, const struct scene_revision *part, struct slice *error) {
    if (part->header.roots > part->children.count)
        goto malformed;
    result->roots = SUBLIST(part->children, 0, part->header.roots);
    EACH (removal, part->removals) {
        if (removal->table == SCENE_TABLE_NODE)
            fold_nodes_put(&result->nodes, (uint32_t)removal->key, (struct held_node){});
        else if (removal->table == SCENE_TABLE_ENTRY)
            fold_entries_put(&result->entries, removal->key, (struct held_entry){});
    }
    EACH (node, part->nodes) {
        uint32_t at = node->children_offset, count = node->children_count;
        if (at > part->children.count || count > part->children.count - at)
            goto malformed;
        struct u32_list children = SUBLIST(part->children, at, at + count);
        fold_nodes_put(&result->nodes, node->node, (struct held_node){node, children});
    }
    EACH (row, part->entries) {
        struct u32_u32_pair span = scene_entry_text(row);
        if (span.first > part->utf8.count || span.second > part->utf8.count - span.first)
            goto malformed;
        struct u8_list bytes = SUBLIST(part->utf8, span.first, span.first + span.second);
        if (!text_is_utf8(text_of_bytes(bytes)))
            goto malformed;
        fold_entries_put(&result->entries, scene_entry_key(row), (struct held_entry){row, bytes});
    }
    return true;
malformed:
    return fail(error, TEXT("a published revision names rows it does not hold"));
}

static bool behind_each(struct behind *behind, struct snapshot_snapshot *snapshot, struct slice *error) {
    struct scene_revision_list parts = TAKE(&behind->parts);
    EACH (part, parts)
        TRY(snapshot_snapshot_apply(snapshot, part, error));
    return true;
}

// Fold only against rows the snapshot holds. An insertion removed again leaves no removal.
static bool behind_folded(struct behind *behind, struct snapshot_snapshot *snapshot, struct slice *error) {
    struct scene_revision_list parts = TAKE(&behind->parts);
    if (!parts.count)
        return true;
    if (parts.count == 1)
        return snapshot_snapshot_apply(snapshot, &parts.at[0], error);
    struct folded final = {};
    EACH (part, parts)
        TRY(fold(&final, part, error));
    struct scene_revision revision = {.header = LAST(parts)->header};
    revision.header.base = snapshot->header.revision;
    revision.header.roots = final.roots.count;
    revision.header.tables = 0;
    EXTEND(&revision.children, final.roots);
    EACH (item, final.nodes) {
        const struct scene_item *held = snapshot_snapshot_item(snapshot, item->key);
        const struct scene_node *next = item->value.node;
        if (held && (!next || held->node.generation != next->generation)) {
            PUSH(&revision.removals, removal_new(scene_node_key(&held->node), SCENE_TABLE_NODE));
            revision.header.tables |= scene_header_table_bit(SCENE_TABLE_NODE);
        }
        if (next) {
            struct scene_node node = *next;
            struct u32_list children = item->value.children;
            if (children.count > UINT32_MAX - revision.children.count)
                return fail(error, TEXT("a revision table exceeds u32; split the screen"));
            node.children_offset = revision.children.count;
            node.children_count = children.count;
            EXTEND(&revision.children, children);
            PUSH(&revision.nodes, node);
            revision.header.tables |= scene_header_table_bit(SCENE_TABLE_NODE);
        }
    }
    EACH (item, final.entries) {
        if (item->value.row) {
            struct scene_entry row = *item->value.row;
            struct u8_list text = item->value.text;
            if (text.count > UINT32_MAX - revision.utf8.count)
                return fail(error, TEXT("a revision table exceeds u32; split the screen"));
            scene_entry_set_text(&row, (struct u32_u32_pair){revision.utf8.count, text.count});
            EXTEND(&revision.utf8, text);
            PUSH(&revision.entries, row);
        } else if (snapshot_snapshot_entry(snapshot, item->key)) {
            PUSH(&revision.removals, removal_new(item->key, SCENE_TABLE_ENTRY));
        } else {
            continue;
        }
        revision.header.tables |= scene_header_table_bit(SCENE_TABLE_ENTRY);
    }
    return snapshot_snapshot_apply(snapshot, &revision, error);
}

bool publisher_new(uint64_t session, uint32_t generation, struct publisher *out, struct slice *error) {
    if (!session || !generation)
        return fail(error, TEXT("session or generation is zero; supply nonzero identities"));
    *out = (struct publisher){.session = session, .generation = generation, .settle = behind_each};
    return true;
}

void publisher_fold_behind(struct publisher *self) {
    self->settle = behind_folded;
}

bool publisher_based(const struct publisher *self) {
    return self->acknowledged != 0 && !self->flight.some;
}

const struct snapshot_snapshot *publisher_snapshot(struct publisher *self) {
    struct slice error;
    if (!self->settle(&self->shown.second, &self->shown.first, &error))
        panic(error);
    return &self->shown.first;
}

static struct scene_header header(const struct publisher *self, bool whole) {
    return (struct scene_header){.session = self->session,
                                 .base = whole ? 0 : self->acknowledged,
                                 .schema = SCENE_SCHEMA,
                                 .generation = self->generation,
                                 .whole = whole};
}

// Input acceptance reads only the node tree and navigation entries. Keep their text contiguous.
static struct scene_revision shown_part(const struct scene_revision *revision) {
    struct scene_revision part = {.header = revision->header,
                                  .nodes = scene_node_list_clone(revision->nodes),
                                  .children = u32_list_clone(revision->children),
                                  .entries = scene_entry_list_clone(revision->entries)};
    part.header.tables &=
        scene_header_table_bit(SCENE_TABLE_NODE) | scene_header_table_bit(SCENE_TABLE_ENTRY);
    EACH (removal, revision->removals)
        if (removal->table == SCENE_TABLE_NODE || removal->table == SCENE_TABLE_ENTRY)
            PUSH(&part.removals, *removal);
    if (!part.entries.count)
        return part;
    uint32_t start = scene_entry_text(&part.entries.at[0]).first, end = start;
    EACH (row, part.entries) {
        struct u32_u32_pair span = scene_entry_text(row);
        if (span.first != end || span.second > UINT32_MAX - end)
            goto preserve;
        end += span.second;
    }
    if (end > revision->utf8.count)
        goto preserve;
    part.utf8 = u8_list_clone(SUBLIST(revision->utf8, start, end));
    EACH (row, part.entries) {
        struct u32_u32_pair span = scene_entry_text(row);
        span.first -= start;
        scene_entry_set_text(row, span);
    }
    return part;
preserve:
    // Keep invalid ranges intact so that applying the snapshot rejects them.
    part.utf8 = u8_list_clone(revision->utf8);
    return part;
}

static bool publish(struct publisher *self, struct scene_revision *revision, struct slice *error) {
    if (self->revision == UINT64_MAX)
        return fail(error, TEXT("revision sequence exhausted; restart the session"));
    revision->header.revision = self->revision + 1;
#if EXACT_ENGINE_DEVELOPMENT
    publisher_mark_input_stamp(self);
#endif
    struct snapshot_snapshot *snapshot = &self->shown.first;
    struct behind *behind = &self->shown.second;
    struct scene_revision part = shown_part(revision);
    if (revision->header.whole || behind->parts.count >= MAX_BEHIND) {
        TRY(self->settle(behind, snapshot, error));
        TRY(snapshot_snapshot_apply(snapshot, &part, error));
    } else {
        PUSH(&behind->parts, part);
        if (part.removals.count >= 64)
            TRY(self->settle(behind, snapshot, error));
    }
    self->revision = revision->header.revision;
    self->flight = (struct u64_option){true, self->revision};
    return true;
}

bool publisher_make(struct publisher *self, const struct scene_tables *held,
                    const struct scene_tables *tables, struct scene_revision_option *out,
                    struct slice *error) {
    if (held && publisher_based(self)) {
        TRY(scene_revision_compared(header(self, false), held, tables, out, error));
        if (!out->some)
            return true;
    } else {
        struct scene_item_ref_list items = {};
        EACH (item, tables->items)
            PUSH(&items, item);
        TRY(scene_encode_iter(header(self, true), tables->roots, items, &tables->sides,
                              (struct removal_list){}, &out->value, error));
        out->some = true;
    }
    return publish(self, &out->value, error);
}

static bool apply_change(struct publisher *self, struct u32_list roots, const struct publisher_change *change,
                         struct scene_revision *out, struct slice *error) {
    TRY(scene_encode_iter(header(self, false), roots, change->items, &change->rows, change->removals, out,
                          error));
    return publish(self, out, error);
}

bool publisher_change(struct publisher *self, struct u32_list roots, struct publisher_change change,
                      struct scene_revision_option *out, struct slice *error) {
    if (!publisher_based(self))
        return fail(error, TEXT("a change needs an acknowledged base; publish whole"));
    bool changed = change.items.count || change.removals.count;
    if (!changed) {
        EACH_SIDE(side) {
            if (side_of(side, &change.rows)->count) {
                changed = true;
                break;
            }
        }
    }
    *out = (struct scene_revision_option){.some = changed};
    return !changed || apply_change(self, roots, &change, &out->value, error);
}

bool publisher_empty_delta(struct publisher *self, struct u32_list roots, struct scene_revision *out,
                           struct slice *error) {
    if (!publisher_based(self))
        return fail(error, TEXT("a change needs an acknowledged base; publish whole"));
    return apply_change(self, roots, &(struct publisher_change){}, out, error);
}

bool publisher_acknowledge(struct publisher *self, struct acknowledgement ack, struct slice *error) {
    if (ack.session != self->session || ack.generation != self->generation)
        return fail(error, TEXT("an acknowledgement from another session; restart that consumer"));
    if (ack.revision == self->acknowledged && ack.revision)
        return true;
    if (!self->flight.some || self->flight.value != ack.revision)
        return fail(error, format("revision {} was not published since the acknowledged one; acknowledge the "
                                  "revision presented",
                                  ack.revision));
    self->acknowledged = ack.revision;
    self->flight = (struct u64_option){};
    return true;
}

void publisher_refused(struct publisher *self) {
    self->acknowledged = 0;
    self->flight = (struct u64_option){};
}
#endif
