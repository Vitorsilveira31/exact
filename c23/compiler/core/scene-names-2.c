// engine/core/src/scene_names.rs
#include "core.h"

enum : size_t { PUBLISHED_PAGE = 64 };
enum : uint32_t { PUBLISHED_EMPTY = 4294967295u };

static void node_numbers_prune_unmounted(struct node_numbers *self, const struct reader_projection *reader);

// scene_names.rs:401-412
bool node_numbers_existing(const struct node_numbers *self, struct slot_id id, struct u32_option *out,
                           struct core_fault *error) {
    struct slot_id_u32_pair_option rebound = node_numbers_rebound(self, id.slot);
    if (!rebound.some) {
        *out = (struct u32_option){};
        return true;
    }
    if (slot_id_equal(rebound.value.first, id)) {
        *out = (struct u32_option){true, rebound.value.second};
        return true;
    }
    if (rebound.value.first.generation > id.generation) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    *out = (struct u32_option){};
    return true;
}

// scene_names.rs:413-430
bool node_numbers_record(struct node_numbers *self, struct slot_id id, uint32_t number, uint32_t *out,
                         struct core_fault *error) {
    if (id.generation == 0) {
        *out = id.slot + 1;
        return true;
    }
    struct u32_option existing;
    if (!node_numbers_existing(self, id, &existing, error))
        return false;
    if (existing.some) {
        *out = existing.value;
        return true;
    }
    if (!self->reused)
        self->reused = BOX(reused_numbers_default());
    OWN(&self->reused, reused_numbers_clone(self->reused));
    struct reused_numbers *reused = self->reused;
    struct slot_id_u32_pair_option replaced = number_index_slot_id_u32_pair_insert(
        &reused->rebound, id.slot, (struct slot_id_u32_pair){id, number});
    if (replaced.some)
        number_index_slot_id_remove(&reused->by_number, replaced.value.second);
    number_index_slot_id_insert(&reused->by_number, number, id);
    if (replaced.some)
        node_numbers_remember_offset(self, replaced.value.first, 0.);
    *out = number;
    return true;
}

// scene_names.rs:431-434
bool node_numbers_number(struct node_numbers *self, const struct reader_projection *reader, struct slot_id id,
                         uint32_t *out, struct core_fault *error) {
    struct u32_option number = reader_projection_number(reader, id);
    if (!number.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    return node_numbers_record(self, id, number.value, out, error);
}

// scene_names.rs:436-442
struct u32_option node_numbers_held(const struct node_numbers *self, struct slot_id id) {
    if (id.generation == 0)
        return (struct u32_option){true, id.slot + 1};
    struct slot_id_u32_pair_option rebound = node_numbers_rebound(self, id.slot);
    if (!rebound.some || !slot_id_equal(rebound.value.first, id))
        return (struct u32_option){};
    return (struct u32_option){true, rebound.value.second};
}

// scene_names.rs:444-449
struct slot_id_option node_numbers_id(const struct node_numbers *self, uint32_t number) {
    if (number <= SLOT_LIMIT) {
        if (number == 0)
            return (struct slot_id_option){};
        return (struct slot_id_option){true, slot_id_initial(number - 1)};
    }
    if (!self->reused)
        return (struct slot_id_option){};
    return number_index_slot_id_get(&self->reused->by_number, number);
}

// scene_names.rs:453-472
bool node_numbers_stage(const struct node_numbers *self, const struct reader_projection *reader,
                        struct staged_numbers *staged, struct slot_id id, uint32_t *out,
                        struct core_fault *error) {
    if (id.generation == 0) {
        *out = id.slot + 1;
        return true;
    }
    uint32_t *staged_number = slot_id_u32_map_get(staged->by_id, id);
    if (staged_number) {
        *out = *staged_number;
        return true;
    }
    struct u32_option existing;
    if (!node_numbers_existing(self, id, &existing, error))
        return false;
    if (existing.some) {
        *out = existing.value;
        return true;
    }
    struct u32_option number = reader_projection_number(reader, id);
    if (!number.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    slot_id_u32_map_put(&staged->by_id, id, number.value);
    struct slot_id_u32_pair pair = {id, number.value};
    PUSH(&staged->order, pair);
    *out = number.value;
    return true;
}

// scene_names.rs:474-480
bool node_numbers_install(struct node_numbers *self, struct staged_numbers staged, struct core_fault *error) {
    EACH (entry, staged.order) {
        uint32_t recorded;
        if (!node_numbers_record(self, entry->first, entry->second, &recorded, error))
            return false;
    }
    return true;
}

// scene_names.rs:482-494
bool node_numbers_retire(struct node_numbers *self, uint32_t number, struct slot_id *out,
                         struct core_fault *error) {
    struct slot_id_option found = node_numbers_id(self, number);
    if (!found.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct slot_id id = found.value;
    node_numbers_remember_offset(self, id, 0.);
    if (id.generation != 0) {
        OWN(&self->reused, reused_numbers_clone(self->reused));
        struct reused_numbers *reused = self->reused;
        number_index_slot_id_u32_pair_remove(&reused->rebound, id.slot);
        number_index_slot_id_remove(&reused->by_number, number);
        if (!reused->rebound.value.count)
            self->reused = nullptr;
    }
    *out = id;
    return true;
}

// scene_names.rs:495-497
struct slot_id_option node_numbers_resolve(const struct node_numbers *self,
                                           const struct reader_projection *reader, uint32_t number) {
    (void)self;
    return reader_projection_resolve(reader, number);
}

// scene_names.rs:530-539
bool host_row_update(uint32_t node, struct text_node row, struct u32_list children, struct host_row *out,
                     struct core_fault *error) {
    (void)error;
    *out = (struct host_row){
        .node = node,
        .generation = row.mount_generation,
        .children = children,
        .row = row,
    };
    return true;
}

// scene_names.rs:543-549
struct target_context {
    uint32_t generation;
};

static struct slot_id_option target_read(void *context, const struct text_node *row) {
    const struct target_context *target = context;
    if (row->mount_generation == target->generation)
        return (struct slot_id_option){true, row->id};
    return (struct slot_id_option){};
}

struct slot_id_option node_numbers_target(const struct node_numbers *self,
                                          const struct reader_projection *reader, uint32_t node,
                                          uint32_t generation) {
    (void)self;
    struct target_context target = {generation};
    struct slot_id_option_option read =
        reader_projection_with_resolved_slot_id_option(reader, node, target_read, &target);
    if (!read.some)
        return (struct slot_id_option){};
    return read.value;
}

// scene_names.rs:550-561
bool node_numbers_numbers(struct node_numbers *self, const struct reader_projection *reader,
                          struct slot_id_list ids, struct u32_list *out, struct core_fault *error) {
    struct u32_list numbers = {};
    EACH (id, ids) {
        uint32_t number;
        if (!node_numbers_number(self, reader, *id, &number, error))
            return false;
        PUSH(&numbers, number);
    }
    *out = numbers;
    return true;
}

// A slot's row is live when the reader still mounts that exact incarnation.
static bool slot_is_live(const struct reader_projection *reader, struct slot_id id) {
    struct slot_id_option current = reader_projection_current(reader, id.slot);
    return current.some && slot_id_equal(current.value, id);
}

static int by_entry_number(const void *a, const void *b) {
    const struct u32_slot_id_pair *x = a, *y = b;
    return (x->first > y->first) - (x->first < y->first);
}

// scene_names.rs:562-592
static void node_numbers_prune_unmounted(struct node_numbers *self, const struct reader_projection *reader) {
    if (self->reused) {
        bool dead = false;
        EACH (page, self->reused->rebound.value)
            EACH (entry, **page)
                if (!slot_is_live(reader, entry->second.first))
                    dead = true;
        if (dead) {
            struct u32_slot_id_u32_pair_pair_list rebound = {};
            struct u32_slot_id_pair_list by_number = {};
            EACH (page, self->reused->rebound.value)
                EACH (entry, **page) {
                    if (!slot_is_live(reader, entry->second.first))
                        continue;
                    PUSH(&rebound, *entry);
                    struct u32_slot_id_pair pair = {entry->second.second, entry->second.first};
                    PUSH(&by_number, pair);
                }
            if (rebound.count) {
                SORT(&by_number, by_entry_number);
                struct reused_numbers pruned = {
                    .rebound = number_index_slot_id_u32_pair_from_sorted(rebound),
                    .by_number = number_index_slot_id_from_sorted(by_number),
                };
                self->reused = BOX(pruned);
            } else {
                self->reused = nullptr;
            }
        }
    }
    if (self->scroll_offsets) {
        bool dead = false;
        EACH (entry, *self->scroll_offsets)
            if (!slot_is_live(reader, entry->key))
                dead = true;
        if (dead) {
            OWN(&self->scroll_offsets, slot_id_f64_f64_pair_map_clone(*self->scroll_offsets));
            RETAIN(entry, self->scroll_offsets, slot_is_live(reader, entry->key));
            if (!self->scroll_offsets->count)
                self->scroll_offsets = nullptr;
        }
    }
}

// Walk state of node_numbers_walk: the outlets seen so far and the last parent with its outlet.
struct node_walk {
    struct node_numbers *numbers;
    const struct reader_projection *reader;
    bool navigation;
    struct slot_id_u32_map outlets;
    struct slot_id_u32_pair_option last_parent;
};

static struct u64_option navigation_key_read(void *context, struct slice text) {
    (void)context;
    uint64_t number;
    if (slice_u64(text, &number))
        return (struct u64_option){true, number};
    return (struct u64_option){};
}

static bool node_walk_visit(void *context, struct text_node row, struct slot_id_list *child_ids,
                            struct host_row *out, struct core_fault *error) {
    struct node_walk *walk = context;
    uint32_t node;
    if (!node_numbers_record(walk->numbers, row.id, row.number, &node, error))
        return false;
    struct u32_option outlet = {};
    struct u64_option key = {};
    if (walk->navigation) {
        if (row.layout.some && row.layout.value.parent.some) {
            struct slot_id parent = row.layout.value.parent.value;
            uint32_t parent_outlet = 0;
            bool found = false;
            if (walk->last_parent.some && slot_id_equal(walk->last_parent.value.first, parent)) {
                parent_outlet = walk->last_parent.value.second;
                found = true;
            } else {
                uint32_t *known = slot_id_u32_map_get(walk->outlets, parent);
                if (known) {
                    parent_outlet = *known;
                    found = true;
                }
            }
            if (found) {
                struct slot_id_u32_pair pair = {parent, parent_outlet};
                walk->last_parent = (struct slot_id_u32_pair_option){true, pair};
                outlet = (struct u32_option){true, parent_outlet};
            }
        }
        struct u64_option_option key_read = properties_properties_with_string_u64_option(
            &row.properties, STRING_PROPERTY_NAVIGATION_KEY, navigation_key_read, nullptr);
        if (key_read.some)
            key = key_read.value;
        if (child_ids->count) {
            struct u32_option below = outlet;
            if (properties_properties_string(&row.properties, STRING_PROPERTY_NAVIGATION_BACK).some)
                below = (struct u32_option){true, node};
            if (below.some) {
                struct slot_id_u32_pair pair = {row.id, below.value};
                walk->last_parent = (struct slot_id_u32_pair_option){true, pair};
                slot_id_u32_map_put(&walk->outlets, row.id, below.value);
            }
        }
    }
    struct u32_list children;
    if (!node_numbers_numbers(walk->numbers, walk->reader, *child_ids, &children, error))
        return false;
    *out = (struct host_row){
        .node = node,
        .generation = row.mount_generation,
        .children = children,
        .row = row,
        .outlet = outlet,
        .key = key,
    };
    return true;
}

// scene_names.rs:593-639
struct host_row_core_fault_result_list node_numbers_walk(struct node_numbers *self,
                                                         const struct reader_projection *reader,
                                                         struct slot_id_list roots, bool navigation) {
    node_numbers_prune_unmounted(self, reader);
    struct node_walk walk = {.numbers = self, .reader = reader, .navigation = navigation};
    return reader_projection_map_preorder_host_row(reader, roots, node_walk_visit, &walk);
}

// scene_names.rs:657-662
struct size_size_pair published_rows_address(uint32_t slot) {
    return (struct size_size_pair){slot / PUBLISHED_PAGE, slot % PUBLISHED_PAGE};
}

// scene_names.rs:663-677
void published_rows_insert(struct published_rows *self, struct slot_id id, size_t index) {
    uint32_t value = (uint32_t)index;
    if (id.generation == 0) {
        struct size_size_pair address = published_rows_address(id.slot);
        while (self->initial.count <= address.first) {
            struct u32_x64 *none = nullptr;
            PUSH(&self->initial, none);
        }
        struct u32_x64 **page = &self->initial.at[address.first];
        if (!*page) {
            struct u32_x64 fresh;
            for (size_t i = 0; i < PUBLISHED_PAGE; i++)
                fresh.at[i] = PUBLISHED_EMPTY;
            *page = BOX(fresh);
        }
        OWN(page, u32_x64_clone(*page));
        (*page)->at[address.second] = value;
    } else {
        directory_directory_u32_put(&self->reused, slot_id_bits(id), value);
    }
}

// scene_names.rs:680-688
struct size_option published_rows_index(const struct published_rows *self, struct slot_id id) {
    if (id.generation == 0) {
        struct size_size_pair address = published_rows_address(id.slot);
        if (address.first >= self->initial.count || !self->initial.at[address.first])
            return (struct size_option){};
        uint32_t value = self->initial.at[address.first]->at[address.second];
        if (value == PUBLISHED_EMPTY)
            return (struct size_option){};
        return (struct size_option){true, value};
    }
    struct u32_option at = directory_directory_u32_get(&self->reused, slot_id_bits(id));
    if (!at.some)
        return (struct size_option){};
    return (struct size_option){true, at.value};
}

// scene_names.rs:691-710
bool published_rows_place(struct published_rows *self, struct slot_id id, size_t index) {
    uint32_t value = (uint32_t)index;
    if (id.generation == 0) {
        struct size_size_pair address = published_rows_address(id.slot);
        if (address.first >= self->initial.count || !self->initial.at[address.first])
            return false;
        struct u32_x64 **slot_page = &self->initial.at[address.first];
        uint32_t current = (*slot_page)->at[address.second];
        if (current == PUBLISHED_EMPTY || current == value)
            return false;
        OWN(slot_page, u32_x64_clone(*slot_page));
        (*slot_page)->at[address.second] = value;
        return true;
    }
    uint32_t *at = directory_directory_u32_get_mut(&self->reused, slot_id_bits(id));
    if (!at)
        return false;
    uint32_t previous = *at;
    *at = value;
    return previous != value;
}

// scene_names.rs:731-752
void published_rows_remove(struct published_rows *self, struct slot_id id) {
    if (id.generation == 0) {
        struct size_size_pair address = published_rows_address(id.slot);
        if (address.first >= self->initial.count || !self->initial.at[address.first])
            return;
        struct u32_x64 **slot_page = &self->initial.at[address.first];
        if ((*slot_page)->at[address.second] == PUBLISHED_EMPTY)
            return;
        OWN(slot_page, u32_x64_clone(*slot_page));
        struct u32_x64 *page = *slot_page;
        page->at[address.second] = PUBLISHED_EMPTY;
        bool all_empty = true;
        for (size_t i = 0; i < PUBLISHED_PAGE; i++)
            all_empty = all_empty && page->at[i] == PUBLISHED_EMPTY;
        if (all_empty) {
            self->initial.at[address.first] = nullptr;
            while (self->initial.count && !self->initial.at[self->initial.count - 1])
                (void)POP(&self->initial);
        }
    } else {
        directory_directory_u32_remove(&self->reused, slot_id_bits(id));
    }
}

// scene_names.rs:754-758
bool published_rows_changes(const struct published_rows *self, struct text_node_list updates,
                            struct size_text_node_pair_list *out, struct core_fault *error) {
    struct size_text_node_pair_list changes = {};
    EACH (row, updates) {
        struct size_option at = published_rows_index(self, row->id);
        if (!at.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        struct size_text_node_pair change = {at.value, *row};
        PUSH(&changes, change);
    }
    *out = changes;
    return true;
}
