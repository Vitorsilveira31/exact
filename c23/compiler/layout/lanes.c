// layout/api/src/lanes.rs
#include "layout.h"

static struct lanes_table *lanes_table_new(void);
static struct lanes_record *lanes_table_adapter_get(void *self, struct node_key node);
static void lanes_table_adapter_put(void *self, struct node_key node, struct lanes_record *record);
static struct node_key_list lanes_table_adapter_containers(void *self);
static bool lanes_table_adapter_pop_one(void *self);

// lanes.rs:41-44
struct lane_item_list lane_item_list_with_capacity(size_t cap) {
    // The chunk directory grows on demand; the capacity only saves allocations.
    (void)cap;
    return (struct lane_item_list){};
}

// lanes.rs:47-49
size_t lane_item_list_len(const struct lane_item_list *self) {
    return self->len;
}

// lanes.rs:57-60
struct lane_item_record_option lane_item_list_get(const struct lane_item_list *self, size_t index) {
    size_t chunk_index = index / LANE_CHUNK_SIZE;
    if (chunk_index >= self->chunks.count)
        return (struct lane_item_record_option){};
    const struct lane_item_record_list *chunk = self->chunks.at[chunk_index];
    size_t at = index % LANE_CHUNK_SIZE;
    if (at >= chunk->count)
        return (struct lane_item_record_option){};
    return (struct lane_item_record_option){true, chunk->at[at]};
}

// lanes.rs:63-77
void lane_item_list_push(struct lane_item_list *self, struct lane_item_record item) {
    struct lane_item_record_list **last = LAST(self->chunks);
    if (!last || (*last)->count >= LANE_CHUNK_SIZE) {
        struct lane_item_record_list *chunk = BOX((struct lane_item_record_list){});
        PUSH(chunk, item);
        PUSH(&self->chunks, chunk);
    } else {
        OWN(last, lane_item_record_list_clone(**last));
        PUSH(*last, item);
    }
    self->len++;
}

// lanes.rs:80-88
void lane_item_list_set(struct lane_item_list *self, size_t index, struct lane_item_record item) {
    size_t chunk_index = index / LANE_CHUNK_SIZE;
    size_t at = index % LANE_CHUNK_SIZE;
    if (chunk_index >= self->chunks.count)
        return;
    struct lane_item_record_list **chunk = &self->chunks.at[chunk_index];
    if (at < (*chunk)->count && lane_item_record_equal((*chunk)->at[at], item))
        return;
    if (at >= (*chunk)->count)
        UNREACHABLE("index out of bounds");
    OWN(chunk, lane_item_record_list_clone(**chunk));
    (*chunk)->at[at] = item;
}

// lanes.rs:145-147
struct lanes_record *node_key_lanes_record_shared_map_lanes_table_get(
    struct node_key_lanes_record_shared_map self, struct node_key node) {
    struct lanes_record **found = node_key_lanes_record_shared_map_get(self, node);
    return found ? SHARE(*found) : nullptr;
}

// lanes.rs:148-157
void node_key_lanes_record_shared_map_lanes_table_put(struct node_key_lanes_record_shared_map *self,
                                                      struct node_key node, struct lanes_record *record) {
    if (record)
        node_key_lanes_record_shared_map_put(self, node, record);
    else
        node_key_lanes_record_shared_map_remove(self, node, nullptr);
}

// lanes.rs:158-160
struct node_key_list node_key_lanes_record_shared_map_containers(
    struct node_key_lanes_record_shared_map self) {
    struct node_key_list keys = {};
    EACH (entry, self)
        PUSH(&keys, entry->key);
    return keys;
}

// lanes.rs:161-167
bool node_key_lanes_record_shared_map_pop_one(struct node_key_lanes_record_shared_map *self) {
    if (!self->count)
        return false;
    node_key_lanes_record_shared_map_remove(self, self->at[0].key, nullptr);
    return true;
}

// lanes.rs:172-174
struct lanes_record *fragment_arena_lanes_record(const struct fragment_arena *self, struct node_key node) {
    struct lanes_table *lanes = self->store->lanes;
    return lanes ? lanes->get(lanes->self, node) : nullptr;
}

// lanes.rs:177-190
void fragment_arena_set_lanes_record(const struct fragment_arena *self, struct node_key node,
                                     struct lanes_record *record) {
    struct fragment_storage *store = self->store;
    if (record) {
        if (!store->lanes)
            store->lanes = lanes_table_new();
        store->lanes->put(store->lanes->self, node, record);
    } else if (store->lanes) {
        store->lanes->put(store->lanes->self, node, nullptr);
    }
}

// The table of a Grid Lanes map behind the `LanesTable` trait object of an arena.
static struct lanes_table *lanes_table_new(void) {
    return BOX(((struct lanes_table){
        .self = BOX((struct node_key_lanes_record_shared_map){}),
        .get = lanes_table_adapter_get,
        .put = lanes_table_adapter_put,
        .containers = lanes_table_adapter_containers,
        .pop_one = lanes_table_adapter_pop_one,
    }));
}

static struct lanes_record *lanes_table_adapter_get(void *self, struct node_key node) {
    return node_key_lanes_record_shared_map_lanes_table_get(*(struct node_key_lanes_record_shared_map *)self,
                                                            node);
}

static void lanes_table_adapter_put(void *self, struct node_key node, struct lanes_record *record) {
    node_key_lanes_record_shared_map_lanes_table_put(self, node, record);
}

static struct node_key_list lanes_table_adapter_containers(void *self) {
    return node_key_lanes_record_shared_map_containers(*(struct node_key_lanes_record_shared_map *)self);
}

static bool lanes_table_adapter_pop_one(void *self) {
    return node_key_lanes_record_shared_map_pop_one(self);
}
