// engine/core/src/layout_seam/inheritance.rs
#include "../core.h"

// The first entry whose key is not below `mask`, and whether its key is `mask`.
static uint32_t subscribers_search(struct u16_slot_id_pair_list entries, uint16_t mask, bool *found) {
    uint32_t lo = 0, hi = entries.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (entries.at[mid].first < mask)
            lo = mid + 1;
        else
            hi = mid;
    }
    *found = lo < entries.count && entries.at[lo].first == mask;
    return lo;
}

// inheritance.rs:17-28
bool subscribers_try_copy(const struct subscribers *self, struct subscribers *out, struct core_fault *error) {
    switch (self->kind) {
    case SUBSCRIBERS_EMPTY:
        *out = (struct subscribers){};
        return true;
    case SUBSCRIBERS_ONE:
        *out = (struct subscribers){SUBSCRIBERS_ONE, .one = self->one};
        return true;
    case SUBSCRIBERS_MANY: {
        struct u16_slot_id_pair_list heads = {};
        EXTEND(&heads, self->many->at[0]);
        struct u16_slot_id_pair_list_x1 *boxed;
        TRY(slot_try_box_u16_slot_id_pair_list(heads, &boxed, error));
        *out = (struct subscribers){SUBSCRIBERS_MANY, .many = boxed};
        return true;
    }
    }
    UNREACHABLE("subscribers kind is not one of its variants");
}

// inheritance.rs:29-35
struct u16_slot_id_pair_list subscribers_entries(const struct subscribers *self) {
    switch (self->kind) {
    case SUBSCRIBERS_EMPTY:
        return (struct u16_slot_id_pair_list){};
    case SUBSCRIBERS_ONE:
        return (struct u16_slot_id_pair_list){(struct u16_slot_id_pair *)&self->one, 1, 0};
    case SUBSCRIBERS_MANY:
        return self->many->at[0];
    }
    UNREACHABLE("subscribers kind is not one of its variants");
}

// inheritance.rs:36-42
struct slot_id_option subscribers_head(const struct subscribers *self, uint16_t mask) {
    struct u16_slot_id_pair_list entries = subscribers_entries(self);
    bool found;
    uint32_t i = subscribers_search(entries, mask, &found);
    if (!found)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, entries.at[i].second};
}

// inheritance.rs:43-78
bool subscribers_set(struct subscribers *self, uint16_t mask, struct slot_id_option head,
                     struct core_fault *error) {
    struct u16_slot_id_pair_list entries = subscribers_entries(self);
    bool found;
    uint32_t i = subscribers_search(entries, mask, &found);
    if (found && head.some) {
        switch (self->kind) {
        case SUBSCRIBERS_EMPTY:
            UNREACHABLE("internal error: entered unreachable code");
        case SUBSCRIBERS_ONE:
            self->one.second = head.value;
            break;
        case SUBSCRIBERS_MANY:
            self->many->at[0].at[i].second = head.value;
            break;
        }
    } else if (found) {
        switch (self->kind) {
        case SUBSCRIBERS_EMPTY:
            UNREACHABLE("internal error: entered unreachable code");
        case SUBSCRIBERS_ONE:
            *self = (struct subscribers){};
            break;
        case SUBSCRIBERS_MANY:
            REMOVE(&self->many->at[0], i, 1);
            if (self->many->at[0].count == 1) {
                struct u16_slot_id_pair pair = self->many->at[0].at[0];
                *self = (struct subscribers){SUBSCRIBERS_ONE, .one = pair};
            }
            break;
        }
    } else if (head.some) {
        struct u16_slot_id_pair entry = {mask, head.value};
        switch (self->kind) {
        case SUBSCRIBERS_EMPTY:
            *self = (struct subscribers){SUBSCRIBERS_ONE, .one = entry};
            break;
        case SUBSCRIBERS_ONE: {
            struct u16_slot_id_pair_list heads = {};
            PUSH(&heads, self->one);
            INSERT(&heads, i, entry);
            struct u16_slot_id_pair_list_x1 *boxed;
            TRY(slot_try_box_u16_slot_id_pair_list(heads, &boxed, error));
            *self = (struct subscribers){SUBSCRIBERS_MANY, .many = boxed};
            break;
        }
        case SUBSCRIBERS_MANY:
            INSERT(&self->many->at[0], i, entry);
            break;
        }
    }
    return true;
}

// inheritance.rs:81-120
bool layout_seam_subscribe(struct layout_seam *self, struct slot_id id, uint16_t old, uint16_t new,
                           struct txn_journal *j, struct core_fault *error) {
    if (old == new)
        return true;
    const struct layout_row *row;
    TRY(layout_seam_row(self, id, &row, error));
    if (!row->parent.some)
        return true;
    struct slot_id parent = row->parent.value;
    if (old != 0) {
        TRY(layout_seam_row(self, id, &row, error));
        struct slot_id_option prev = compact_slot_get(row->inherit_prev);
        struct slot_id_option next = compact_slot_get(row->inherit_next);
        if (prev.some) {
            struct layout_row *prev_row;
            TRY(layout_seam_edit(self, prev.value, j, &prev_row, error));
            prev_row->inherit_next = compact_slot_from_option(next);
        } else {
            struct layout_row *parent_row;
            TRY(layout_seam_edit(self, parent, j, &parent_row, error));
            TRY(subscribers_set(&parent_row->subscribers, old, next, error));
        }
        if (next.some) {
            struct layout_row *next_row;
            TRY(layout_seam_edit(self, next.value, j, &next_row, error));
            next_row->inherit_prev = compact_slot_from_option(prev);
        }
    }
    struct slot_id_option head = {};
    if (new != 0) {
        TRY(layout_seam_row(self, parent, &row, error));
        head = subscribers_head(&row->subscribers, new);
        if (head.some) {
            struct layout_row *head_row;
            TRY(layout_seam_edit(self, head.value, j, &head_row, error));
            head_row->inherit_prev = compact_slot_some(id);
        }
        struct layout_row *parent_row;
        TRY(layout_seam_edit(self, parent, j, &parent_row, error));
        TRY(subscribers_set(&parent_row->subscribers, new, (struct slot_id_option){true, id}, error));
    }
    struct layout_row *own;
    TRY(layout_seam_edit(self, id, j, &own, error));
    own->inherit_prev = COMPACT_SLOT_NONE;
    own->inherit_next = compact_slot_from_option(head);
    return true;
}

// inheritance.rs:122-143
bool layout_seam_enqueue_readers(const struct layout_seam *self, const struct subscribers *heads, uint16_t changes, struct slot_id_list *todo, struct core_fault *error) {
    if (changes == 0)
        return true;
    struct u16_slot_id_pair_list entries = subscribers_entries(heads);
    EACH (entry, entries) {
        if ((entry->first & changes) == 0)
            continue;
        struct slot_id_option child = {true, entry->second};
        while (child.some) {
            PUSH(todo, child.value);
            const struct layout_row *row;
            TRY(layout_seam_row(self, child.value, &row, error));
            child = compact_slot_get(row->inherit_next);
        }
    }
    return true;
}
