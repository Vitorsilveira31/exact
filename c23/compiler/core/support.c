// Copies, equality and order of the types of core.h.
#include "core.h"

struct bindings_row_properties_field_option_slice_result_pair_option_list bindings_row_properties_field_option_slice_result_pair_option_list_clone(struct bindings_row_properties_field_option_slice_result_pair_option_list x) {
    struct bindings_row_properties_field_option_slice_result_pair_option_list copy = COPY(x);
    return copy;
}
bool bindings_row_properties_field_option_slice_result_pair_option_list_equal(struct bindings_row_properties_field_option_slice_result_pair_option_list a, struct bindings_row_properties_field_option_slice_result_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_row_properties_field_option_slice_result_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bindings_row_properties_field_option_slice_result_pair_option_list_compare(struct bindings_row_properties_field_option_slice_result_pair_option_list a, struct bindings_row_properties_field_option_slice_result_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_row_properties_field_option_slice_result_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct binding_cache_properties_field_option_slice_result binding_cache_properties_field_option_slice_result_clone(const struct binding_cache_properties_field_option_slice_result *x) {
    struct binding_cache_properties_field_option_slice_result copy = *x;
    copy.value = bindings_row_properties_field_option_slice_result_pair_option_list_clone(copy.value);
    return copy;
}
bool binding_cache_properties_field_option_slice_result_equal(const struct binding_cache_properties_field_option_slice_result *a, const struct binding_cache_properties_field_option_slice_result *b) {
    return bindings_row_properties_field_option_slice_result_pair_option_list_equal(a->value, b->value);
}
int binding_cache_properties_field_option_slice_result_compare(const struct binding_cache_properties_field_option_slice_result *a, const struct binding_cache_properties_field_option_slice_result *b) {
    return bindings_row_properties_field_option_slice_result_pair_option_list_compare(a->value, b->value);
}
struct key_bytes key_bytes_clone(const struct key_bytes *x) {
    struct key_bytes copy = *x;
    switch (copy.kind) {
    case KEY_BYTES_HEAP:
        copy.heap = u8_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool key_bytes_equal(const struct key_bytes *a, const struct key_bytes *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case KEY_BYTES_INLINE:
        return a->inline_.bytes == b->inline_.bytes && u8_x22_equal(&a->inline_.length, &b->inline_.length);
    case KEY_BYTES_HEAP:
        return u8_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int key_bytes_compare(const struct key_bytes *a, const struct key_bytes *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case KEY_BYTES_INLINE: {
        int order = (a->inline_.bytes > b->inline_.bytes) - (a->inline_.bytes < b->inline_.bytes);
        return order ? order : u8_x22_compare(&a->inline_.length, &b->inline_.length);
    }
    case KEY_BYTES_HEAP: {
        return u8_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct codec_entry codec_entry_clone(const struct codec_entry *x) {
    struct codec_entry copy = *x;
    copy.key = key_bytes_clone(&copy.key);
    return copy;
}
bool codec_entry_equal(const struct codec_entry *a, const struct codec_entry *b) {
    return key_bytes_equal(&a->key, &b->key) && a->value == b->value;
}
int codec_entry_compare(const struct codec_entry *a, const struct codec_entry *b) {
    int order = key_bytes_compare(&a->key, &b->key);
    return order ? order : (a->value > b->value) - (a->value < b->value);
}
struct codec_entry_list codec_entry_list_clone(struct codec_entry_list x) {
    struct codec_entry_list copy = COPY(x);
    EACH (item, copy) *item = codec_entry_clone(item);
    return copy;
}
bool codec_entry_list_equal(struct codec_entry_list a, struct codec_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(codec_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int codec_entry_list_compare(struct codec_entry_list a, struct codec_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = codec_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bucket bucket_clone(const struct bucket *x) {
    struct bucket copy = *x;
    switch (copy.kind) {
    case BUCKET_ONE:
        copy.one = codec_entry_clone(&copy.one);
        break;
    case BUCKET_MANY:
        copy.many = codec_entry_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool bucket_equal(const struct bucket *a, const struct bucket *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BUCKET_ONE:
        return codec_entry_equal(&a->one, &b->one);
    case BUCKET_MANY:
        return codec_entry_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int bucket_compare(const struct bucket *a, const struct bucket *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BUCKET_ONE: {
        return codec_entry_compare(&a->one, &b->one);
    }
    case BUCKET_MANY: {
        return codec_entry_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct codec_work codec_work_clone(const struct codec_work *x) {
    return *x;
}
bool codec_work_equal(const struct codec_work *a, const struct codec_work *b) {
    (void)a;
    (void)b;
    return true;
}
int codec_work_compare(const struct codec_work *a, const struct codec_work *b) {
    (void)a;
    (void)b;
    return 0;
}
bool directory_directory_bucket_equal(const struct directory_directory_bucket *a, const struct directory_directory_bucket *b) {
    return a->value == b->value;
}
int directory_directory_bucket_compare(const struct directory_directory_bucket *a, const struct directory_directory_bucket *b) {
    return 0;
}
struct keyed_index keyed_index_clone(const struct keyed_index *x) {
    struct keyed_index copy = *x;
    copy.buckets = directory_directory_bucket_clone(&copy.buckets);
    return copy;
}
bool keyed_index_equal(const struct keyed_index *a, const struct keyed_index *b) {
    return a->seed == b->seed && codec_work_equal(&a->work, &b->work) && directory_directory_bucket_equal(&a->buckets, &b->buckets);
}
int keyed_index_compare(const struct keyed_index *a, const struct keyed_index *b) {
    int order = (a->seed > b->seed) - (a->seed < b->seed);
    if (!order) order = codec_work_compare(&a->work, &b->work);
    return order ? order : directory_directory_bucket_compare(&a->buckets, &b->buckets);
}
struct field_desc field_desc_clone(struct field_desc x) {
    return x;
}
bool field_desc_equal(struct field_desc a, struct field_desc b) {
    return a.id == b.id && a.wire_kind == b.wire_kind && a.offset == b.offset && a.max_len == b.max_len;
}
int field_desc_compare(struct field_desc a, struct field_desc b) {
    int order = (a.id > b.id) - (a.id < b.id);
    if (!order) order = (a.wire_kind > b.wire_kind) - (a.wire_kind < b.wire_kind);
    if (!order) order = (a.offset > b.offset) - (a.offset < b.offset);
    return order ? order : (a.max_len > b.max_len) - (a.max_len < b.max_len);
}
struct field_desc_list field_desc_list_clone(struct field_desc_list x) {
    struct field_desc_list copy = COPY(x);
    return copy;
}
bool field_desc_list_equal(struct field_desc_list a, struct field_desc_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_desc_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int field_desc_list_compare(struct field_desc_list a, struct field_desc_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_desc_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct type_desc type_desc_clone(struct type_desc x) {
    struct type_desc copy = x;
    copy.fields = field_desc_list_clone(copy.fields);
    return copy;
}
bool type_desc_equal(struct type_desc a, struct type_desc b) {
    return a.tag == b.tag && a.version == b.version && field_desc_list_equal(a.fields, b.fields);
}
int type_desc_compare(struct type_desc a, struct type_desc b) {
    int order = (a.tag > b.tag) - (a.tag < b.tag);
    if (!order) order = (a.version > b.version) - (a.version < b.version);
    return order ? order : field_desc_list_compare(a.fields, b.fields);
}
struct demand_cell_id demand_cell_id_clone(struct demand_cell_id x) {
    return x;
}
bool demand_cell_id_equal(struct demand_cell_id a, struct demand_cell_id b) {
    return a.value == b.value;
}
int demand_cell_id_compare(struct demand_cell_id a, struct demand_cell_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct demand_value demand_value_clone(struct demand_value x) {
    return x;
}
bool demand_value_equal(struct demand_value a, struct demand_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DEMAND_VALUE_INT:
        return a.int_ == b.int_;
    case DEMAND_VALUE_BOOL:
        return a.bool_ == b.bool_;
    default:
        return true;
    }
}
int demand_value_compare(struct demand_value a, struct demand_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DEMAND_VALUE_INT: {
        return (a.int_ > b.int_) - (a.int_ < b.int_);
    }
    case DEMAND_VALUE_BOOL: {
        return (a.bool_ > b.bool_) - (a.bool_ < b.bool_);
    }
    default:
        return 0;
    }
}
struct demand_expr demand_expr_clone(struct demand_expr x) {
    return x;
}
bool demand_expr_equal(struct demand_expr a, struct demand_expr b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DEMAND_EXPR_READ:
        return demand_cell_id_equal(a.read, b.read);
    case DEMAND_EXPR_ADD:
        return demand_cell_id_equal(a.add.first, b.add.first) && demand_cell_id_equal(a.add.second, b.add.second);
    case DEMAND_EXPR_DIVIDE:
        return demand_cell_id_equal(a.divide.first, b.divide.first) && demand_cell_id_equal(a.divide.second, b.divide.second);
    case DEMAND_EXPR_EQUAL:
        return demand_cell_id_equal(a.equal.first, b.equal.first) && demand_cell_id_equal(a.equal.second, b.equal.second);
    case DEMAND_EXPR_IF:
        return demand_cell_id_equal(a.if_.guard, b.if_.guard) && demand_cell_id_equal(a.if_.yes, b.if_.yes) && demand_cell_id_equal(a.if_.no, b.if_.no);
    case DEMAND_EXPR_AND:
        return demand_cell_id_equal(a.and.first, b.and.first) && demand_cell_id_equal(a.and.second, b.and.second);
    case DEMAND_EXPR_OR:
        return demand_cell_id_equal(a.or.first, b.or.first) && demand_cell_id_equal(a.or.second, b.or.second);
    case DEMAND_EXPR_INDEX:
        return demand_cell_id_equal(a.index.index, b.index.index) && demand_cell_id_equal(a.index.first, b.index.first) && a.index.len == b.index.len;
    default:
        return true;
    }
}
int demand_expr_compare(struct demand_expr a, struct demand_expr b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DEMAND_EXPR_READ: {
        return demand_cell_id_compare(a.read, b.read);
    }
    case DEMAND_EXPR_ADD: {
        int order = demand_cell_id_compare(a.add.first, b.add.first);
        return order ? order : demand_cell_id_compare(a.add.second, b.add.second);
    }
    case DEMAND_EXPR_DIVIDE: {
        int order = demand_cell_id_compare(a.divide.first, b.divide.first);
        return order ? order : demand_cell_id_compare(a.divide.second, b.divide.second);
    }
    case DEMAND_EXPR_EQUAL: {
        int order = demand_cell_id_compare(a.equal.first, b.equal.first);
        return order ? order : demand_cell_id_compare(a.equal.second, b.equal.second);
    }
    case DEMAND_EXPR_IF: {
        int order = demand_cell_id_compare(a.if_.guard, b.if_.guard);
        if (!order) order = demand_cell_id_compare(a.if_.yes, b.if_.yes);
        return order ? order : demand_cell_id_compare(a.if_.no, b.if_.no);
    }
    case DEMAND_EXPR_AND: {
        int order = demand_cell_id_compare(a.and.first, b.and.first);
        return order ? order : demand_cell_id_compare(a.and.second, b.and.second);
    }
    case DEMAND_EXPR_OR: {
        int order = demand_cell_id_compare(a.or.first, b.or.first);
        return order ? order : demand_cell_id_compare(a.or.second, b.or.second);
    }
    case DEMAND_EXPR_INDEX: {
        int order = demand_cell_id_compare(a.index.index, b.index.index);
        if (!order) order = demand_cell_id_compare(a.index.first, b.index.first);
        return order ? order : (a.index.len > b.index.len) - (a.index.len < b.index.len);
    }
    default:
        return 0;
    }
}
struct journal_revision journal_revision_clone(struct journal_revision x) {
    return x;
}
bool journal_revision_equal(struct journal_revision a, struct journal_revision b) {
    return a.value == b.value;
}
int journal_revision_compare(struct journal_revision a, struct journal_revision b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct core_demand_sample core_demand_sample_clone(struct core_demand_sample x) {
    return x;
}
bool core_demand_sample_equal(struct core_demand_sample a, struct core_demand_sample b) {
    return demand_value_equal(a.value, b.value) && journal_revision_equal(a.changed_at, b.changed_at);
}
int core_demand_sample_compare(struct core_demand_sample a, struct core_demand_sample b) {
    int order = demand_value_compare(a.value, b.value);
    return order ? order : journal_revision_compare(a.changed_at, b.changed_at);
}
struct demand_read demand_read_clone(struct demand_read x) {
    return x;
}
bool demand_read_equal(struct demand_read a, struct demand_read b) {
    return demand_cell_id_equal(a.id, b.id) && core_demand_sample_equal(a.sample, b.sample);
}
int demand_read_compare(struct demand_read a, struct demand_read b) {
    int order = demand_cell_id_compare(a.id, b.id);
    return order ? order : core_demand_sample_compare(a.sample, b.sample);
}
struct demand_read_option demand_read_option_clone(struct demand_read_option x) {
    return x;
}
bool demand_read_option_equal(struct demand_read_option a, struct demand_read_option b) {
    return a.some == b.some && (!a.some || demand_read_equal(a.value, b.value));
}
int demand_read_option_compare(struct demand_read_option a, struct demand_read_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return demand_read_compare(a.value, b.value);
}
struct demand_read_option_x2 demand_read_option_x2_clone(const struct demand_read_option_x2 *x) {
    return *x;
}
bool demand_read_option_x2_equal(const struct demand_read_option_x2 *a, const struct demand_read_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(demand_read_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int demand_read_option_x2_compare(const struct demand_read_option_x2 *a, const struct demand_read_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = demand_read_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct memo memo_clone(const struct memo *x) {
    return *x;
}
bool memo_equal(const struct memo *a, const struct memo *b) {
    return core_demand_sample_equal(a->sample, b->sample) && demand_read_option_x2_equal(&a->reads, &b->reads);
}
int memo_compare(const struct memo *a, const struct memo *b) {
    int order = core_demand_sample_compare(a->sample, b->sample);
    return order ? order : demand_read_option_x2_compare(&a->reads, &b->reads);
}
struct demand_value_option demand_value_option_clone(struct demand_value_option x) {
    return x;
}
bool demand_value_option_equal(struct demand_value_option a, struct demand_value_option b) {
    return a.some == b.some && (!a.some || demand_value_equal(a.value, b.value));
}
int demand_value_option_compare(struct demand_value_option a, struct demand_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return demand_value_compare(a.value, b.value);
}
struct memo_option memo_option_clone(struct memo_option x) {
    return x;
}
bool memo_option_equal(struct memo_option a, struct memo_option b) {
    return a.some == b.some && (!a.some || memo_equal(&a.value, &b.value));
}
int memo_option_compare(struct memo_option a, struct memo_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return memo_compare(&a.value, &b.value);
}
struct port port_clone(struct port x) {
    return x;
}
bool port_equal(struct port a, struct port b) {
    return a.value == b.value;
}
int port_compare(struct port a, struct port b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct port_option port_option_clone(struct port_option x) {
    return x;
}
bool port_option_equal(struct port_option a, struct port_option b) {
    return a.some == b.some && (!a.some || port_equal(a.value, b.value));
}
int port_option_compare(struct port_option a, struct port_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return port_compare(a.value, b.value);
}
struct edges_edge edges_edge_clone(const struct edges_edge *x) {
    return *x;
}
bool edges_edge_equal(const struct edges_edge *a, const struct edges_edge *b) {
    return demand_cell_id_equal(a->input, b->input) && port_option_equal(a->prev, b->prev) && port_option_equal(a->next, b->next);
}
int edges_edge_compare(const struct edges_edge *a, const struct edges_edge *b) {
    int order = demand_cell_id_compare(a->input, b->input);
    if (!order) order = port_option_compare(a->prev, b->prev);
    return order ? order : port_option_compare(a->next, b->next);
}
struct edges_edge_option edges_edge_option_clone(struct edges_edge_option x) {
    return x;
}
bool edges_edge_option_equal(struct edges_edge_option a, struct edges_edge_option b) {
    return a.some == b.some && (!a.some || edges_edge_equal(&a.value, &b.value));
}
int edges_edge_option_compare(struct edges_edge_option a, struct edges_edge_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return edges_edge_compare(&a.value, &b.value);
}
struct edges_edge_option_x2 edges_edge_option_x2_clone(const struct edges_edge_option_x2 *x) {
    return *x;
}
bool edges_edge_option_x2_equal(const struct edges_edge_option_x2 *a, const struct edges_edge_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(edges_edge_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int edges_edge_option_x2_compare(const struct edges_edge_option_x2 *a, const struct edges_edge_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = edges_edge_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct edges_links edges_links_clone(const struct edges_links *x) {
    return *x;
}
bool edges_links_equal(const struct edges_links *a, const struct edges_links *b) {
    return port_option_equal(a->head, b->head) && edges_edge_option_x2_equal(&a->inputs, &b->inputs) && a->proven == b->proven;
}
int edges_links_compare(const struct edges_links *a, const struct edges_links *b) {
    int order = port_option_compare(a->head, b->head);
    if (!order) order = edges_edge_option_x2_compare(&a->inputs, &b->inputs);
    return order ? order : (a->proven > b->proven) - (a->proven < b->proven);
}
struct cell_state cell_state_clone(const struct cell_state *x) {
    return *x;
}
bool cell_state_equal(const struct cell_state *a, const struct cell_state *b) {
    return demand_value_option_equal(a->source, b->source) && memo_option_equal(a->committed, b->committed) && u32_x5_equal(&a->roots, &b->roots) && edges_links_equal(&a->links, &b->links);
}
int cell_state_compare(const struct cell_state *a, const struct cell_state *b) {
    int order = demand_value_option_compare(a->source, b->source);
    if (!order) order = memo_option_compare(a->committed, b->committed);
    if (!order) order = u32_x5_compare(&a->roots, &b->roots);
    return order ? order : edges_links_compare(&a->links, &b->links);
}
struct demand_change demand_change_clone(const struct demand_change *x) {
    return *x;
}
bool demand_change_equal(const struct demand_change *a, const struct demand_change *b) {
    return demand_cell_id_equal(a->cell, b->cell) && a->kind == b->kind && a->count == b->count && core_demand_sample_equal(a->sample, b->sample);
}
int demand_change_compare(const struct demand_change *a, const struct demand_change *b) {
    int order = demand_cell_id_compare(a->cell, b->cell);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    return order ? order : core_demand_sample_compare(a->sample, b->sample);
}
struct demand_expr_option demand_expr_option_clone(struct demand_expr_option x) {
    return x;
}
bool demand_expr_option_equal(struct demand_expr_option a, struct demand_expr_option b) {
    return a.some == b.some && (!a.some || demand_expr_equal(a.value, b.value));
}
int demand_expr_option_compare(struct demand_expr_option a, struct demand_expr_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return demand_expr_compare(a.value, b.value);
}
struct slot_id slot_id_clone(struct slot_id x) {
    return x;
}
bool slot_id_equal(struct slot_id a, struct slot_id b) {
    return a.slot == b.slot && a.generation == b.generation;
}
int slot_id_compare(struct slot_id a, struct slot_id b) {
    int order = (a.slot > b.slot) - (a.slot < b.slot);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct slot_id_option slot_id_option_clone(struct slot_id_option x) {
    return x;
}
bool slot_id_option_equal(struct slot_id_option a, struct slot_id_option b) {
    return a.some == b.some && (!a.some || slot_id_equal(a.value, b.value));
}
int slot_id_option_compare(struct slot_id_option a, struct slot_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_compare(a.value, b.value);
}
struct dedup_stamp dedup_stamp_clone(struct dedup_stamp x) {
    return x;
}
bool dedup_stamp_equal(struct dedup_stamp a, struct dedup_stamp b) {
    return a.value == b.value;
}
int dedup_stamp_compare(struct dedup_stamp a, struct dedup_stamp b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct dedup_stamp_u64_pair dedup_stamp_u64_pair_clone(struct dedup_stamp_u64_pair x) {
    return x;
}
bool dedup_stamp_u64_pair_equal(struct dedup_stamp_u64_pair a, struct dedup_stamp_u64_pair b) {
    return dedup_stamp_equal(a.first, b.first) && a.second == b.second;
}
int dedup_stamp_u64_pair_compare(struct dedup_stamp_u64_pair a, struct dedup_stamp_u64_pair b) {
    int order = dedup_stamp_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct touch_stamp touch_stamp_clone(struct touch_stamp x) {
    return x;
}
bool touch_stamp_equal(struct touch_stamp a, struct touch_stamp b) {
    return dedup_stamp_equal(a.turn, b.turn) && a.watermark == b.watermark;
}
int touch_stamp_compare(struct touch_stamp a, struct touch_stamp b) {
    int order = dedup_stamp_compare(a.turn, b.turn);
    return order ? order : (a.watermark > b.watermark) - (a.watermark < b.watermark);
}
struct dedup_stamp_size_pair dedup_stamp_size_pair_clone(struct dedup_stamp_size_pair x) {
    return x;
}
bool dedup_stamp_size_pair_equal(struct dedup_stamp_size_pair a, struct dedup_stamp_size_pair b) {
    return dedup_stamp_equal(a.first, b.first) && a.second == b.second;
}
int dedup_stamp_size_pair_compare(struct dedup_stamp_size_pair a, struct dedup_stamp_size_pair b) {
    int order = dedup_stamp_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct dedup_stamp_size_pair_option dedup_stamp_size_pair_option_clone(struct dedup_stamp_size_pair_option x) {
    return x;
}
bool dedup_stamp_size_pair_option_equal(struct dedup_stamp_size_pair_option a, struct dedup_stamp_size_pair_option b) {
    return a.some == b.some && (!a.some || dedup_stamp_size_pair_equal(a.value, b.value));
}
int dedup_stamp_size_pair_option_compare(struct dedup_stamp_size_pair_option a, struct dedup_stamp_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dedup_stamp_size_pair_compare(a.value, b.value);
}
struct journal_revision_bool_pair journal_revision_bool_pair_clone(struct journal_revision_bool_pair x) {
    return x;
}
bool journal_revision_bool_pair_equal(struct journal_revision_bool_pair a, struct journal_revision_bool_pair b) {
    return journal_revision_equal(a.first, b.first) && a.second == b.second;
}
int journal_revision_bool_pair_compare(struct journal_revision_bool_pair a, struct journal_revision_bool_pair b) {
    int order = journal_revision_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct journal_revision_bool_pair_option journal_revision_bool_pair_option_clone(struct journal_revision_bool_pair_option x) {
    return x;
}
bool journal_revision_bool_pair_option_equal(struct journal_revision_bool_pair_option a, struct journal_revision_bool_pair_option b) {
    return a.some == b.some && (!a.some || journal_revision_bool_pair_equal(a.value, b.value));
}
int journal_revision_bool_pair_option_compare(struct journal_revision_bool_pair_option a, struct journal_revision_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return journal_revision_bool_pair_compare(a.value, b.value);
}
struct demand_cell demand_cell_clone(const struct demand_cell *x) {
    return *x;
}
bool demand_cell_equal(const struct demand_cell *a, const struct demand_cell *b) {
    return demand_expr_option_equal(a->expr, b->expr) && slot_id_option_equal(a->output, b->output) && cell_state_equal(&a->state, &b->state) && dedup_stamp_u64_pair_equal(a->visiting, b->visiting) && touch_stamp_equal(a->journal_mark, b->journal_mark) && dedup_stamp_equal(a->source_mark, b->source_mark) && dedup_stamp_equal(a->mount_mark, b->mount_mark) && dedup_stamp_size_pair_option_equal(a->candidate, b->candidate) && journal_revision_equal(a->frontier, b->frontier) && journal_revision_bool_pair_option_equal(a->live, b->live);
}
int demand_cell_compare(const struct demand_cell *a, const struct demand_cell *b) {
    int order = demand_expr_option_compare(a->expr, b->expr);
    if (!order) order = slot_id_option_compare(a->output, b->output);
    if (!order) order = cell_state_compare(&a->state, &b->state);
    if (!order) order = dedup_stamp_u64_pair_compare(a->visiting, b->visiting);
    if (!order) order = touch_stamp_compare(a->journal_mark, b->journal_mark);
    if (!order) order = dedup_stamp_compare(a->source_mark, b->source_mark);
    if (!order) order = dedup_stamp_compare(a->mount_mark, b->mount_mark);
    if (!order) order = dedup_stamp_size_pair_option_compare(a->candidate, b->candidate);
    if (!order) order = journal_revision_compare(a->frontier, b->frontier);
    return order ? order : journal_revision_bool_pair_option_compare(a->live, b->live);
}
struct demand_cell_list demand_cell_list_clone(struct demand_cell_list x) {
    struct demand_cell_list copy = COPY(x);
    return copy;
}
bool demand_cell_list_equal(struct demand_cell_list a, struct demand_cell_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_cell_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int demand_cell_list_compare(struct demand_cell_list a, struct demand_cell_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_cell_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct demand_change_list demand_change_list_clone(struct demand_change_list x) {
    struct demand_change_list copy = COPY(x);
    return copy;
}
bool demand_change_list_equal(struct demand_change_list a, struct demand_change_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_change_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int demand_change_list_compare(struct demand_change_list a, struct demand_change_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_change_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct demand_graph demand_graph_clone(const struct demand_graph *x) {
    struct demand_graph copy = *x;
    copy.cells = demand_cell_list_clone(copy.cells);
    copy.changes = demand_change_list_clone(copy.changes);
    return copy;
}
bool demand_graph_equal(const struct demand_graph *a, const struct demand_graph *b) {
    return demand_cell_list_equal(a->cells, b->cells) && demand_change_list_equal(a->changes, b->changes);
}
int demand_graph_compare(const struct demand_graph *a, const struct demand_graph *b) {
    int order = demand_cell_list_compare(a->cells, b->cells);
    return order ? order : demand_change_list_compare(a->changes, b->changes);
}
struct demand_cell_id_option demand_cell_id_option_clone(struct demand_cell_id_option x) {
    return x;
}
bool demand_cell_id_option_equal(struct demand_cell_id_option a, struct demand_cell_id_option b) {
    return a.some == b.some && (!a.some || demand_cell_id_equal(a.value, b.value));
}
int demand_cell_id_option_compare(struct demand_cell_id_option a, struct demand_cell_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return demand_cell_id_compare(a.value, b.value);
}
struct demand_cell_id_option_x2 demand_cell_id_option_x2_clone(const struct demand_cell_id_option_x2 *x) {
    return *x;
}
bool demand_cell_id_option_x2_equal(const struct demand_cell_id_option_x2 *a, const struct demand_cell_id_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(demand_cell_id_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int demand_cell_id_option_x2_compare(const struct demand_cell_id_option_x2 *a, const struct demand_cell_id_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = demand_cell_id_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct demand_candidate demand_candidate_clone(const struct demand_candidate *x) {
    return *x;
}
bool demand_candidate_equal(const struct demand_candidate *a, const struct demand_candidate *b) {
    return demand_cell_id_equal(a->id, b->id) && journal_revision_equal(a->verified, b->verified) && memo_option_equal(a->memo, b->memo) && demand_cell_id_option_x2_equal(&a->trace, &b->trace) && a->active == b->active && u32_x2_equal(&a->scoped, &b->scoped);
}
int demand_candidate_compare(const struct demand_candidate *a, const struct demand_candidate *b) {
    int order = demand_cell_id_compare(a->id, b->id);
    if (!order) order = journal_revision_compare(a->verified, b->verified);
    if (!order) order = memo_option_compare(a->memo, b->memo);
    if (!order) order = demand_cell_id_option_x2_compare(&a->trace, &b->trace);
    if (!order) order = (a->active > b->active) - (a->active < b->active);
    return order ? order : u32_x2_compare(&a->scoped, &b->scoped);
}
struct demand_cell_id_demand_value_pair_list demand_cell_id_demand_value_pair_list_clone(struct demand_cell_id_demand_value_pair_list x) {
    struct demand_cell_id_demand_value_pair_list copy = COPY(x);
    return copy;
}
bool demand_cell_id_demand_value_pair_list_equal(struct demand_cell_id_demand_value_pair_list a, struct demand_cell_id_demand_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_cell_id_demand_value_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int demand_cell_id_demand_value_pair_list_compare(struct demand_cell_id_demand_value_pair_list a, struct demand_cell_id_demand_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_cell_id_demand_value_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct write_overlay write_overlay_clone(const struct write_overlay *x) {
    struct write_overlay copy = *x;
    copy.value = demand_cell_id_demand_value_pair_list_clone(copy.value);
    return copy;
}
bool write_overlay_equal(const struct write_overlay *a, const struct write_overlay *b) {
    return demand_cell_id_demand_value_pair_list_equal(a->value, b->value);
}
int write_overlay_compare(const struct write_overlay *a, const struct write_overlay *b) {
    return demand_cell_id_demand_value_pair_list_compare(a->value, b->value);
}
struct demand_candidate_list demand_candidate_list_clone(struct demand_candidate_list x) {
    struct demand_candidate_list copy = COPY(x);
    return copy;
}
bool demand_candidate_list_equal(struct demand_candidate_list a, struct demand_candidate_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_candidate_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int demand_candidate_list_compare(struct demand_candidate_list a, struct demand_candidate_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_candidate_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct demand_cell_id_root_kind_pair_list demand_cell_id_root_kind_pair_list_clone(struct demand_cell_id_root_kind_pair_list x) {
    struct demand_cell_id_root_kind_pair_list copy = COPY(x);
    return copy;
}
bool demand_cell_id_root_kind_pair_list_equal(struct demand_cell_id_root_kind_pair_list a, struct demand_cell_id_root_kind_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_cell_id_root_kind_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int demand_cell_id_root_kind_pair_list_compare(struct demand_cell_id_root_kind_pair_list a, struct demand_cell_id_root_kind_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_cell_id_root_kind_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct demand_cell_id_list demand_cell_id_list_clone(struct demand_cell_id_list x) {
    struct demand_cell_id_list copy = COPY(x);
    return copy;
}
bool demand_cell_id_list_equal(struct demand_cell_id_list a, struct demand_cell_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_cell_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int demand_cell_id_list_compare(struct demand_cell_id_list a, struct demand_cell_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_cell_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct demand_turn demand_turn_clone(const struct demand_turn *x) {
    struct demand_turn copy = *x;
    copy.overlay = write_overlay_clone(&copy.overlay);
    copy.candidates = demand_candidate_list_clone(copy.candidates);
    copy.scoped = demand_cell_id_root_kind_pair_list_clone(copy.scoped);
    copy.new_roots = demand_cell_id_list_clone(copy.new_roots);
    copy.released = demand_cell_id_list_clone(copy.released);
    copy.sources = demand_cell_id_list_clone(copy.sources);
    copy.frontier = demand_cell_id_list_clone(copy.frontier);
    copy.changes = demand_change_list_clone(copy.changes);
    return copy;
}
bool demand_turn_equal(const struct demand_turn *a, const struct demand_turn *b) {
    return a->phase == b->phase && journal_revision_equal(a->revision, b->revision) && a->traversal == b->traversal && dedup_stamp_equal(a->stamp, b->stamp) && write_overlay_equal(&a->overlay, &b->overlay) && demand_candidate_list_equal(a->candidates, b->candidates) && demand_cell_id_root_kind_pair_list_equal(a->scoped, b->scoped) && demand_cell_id_list_equal(a->new_roots, b->new_roots) && demand_cell_id_list_equal(a->released, b->released) && demand_cell_id_list_equal(a->sources, b->sources) && demand_cell_id_list_equal(a->frontier, b->frontier) && demand_change_list_equal(a->changes, b->changes);
}
int demand_turn_compare(const struct demand_turn *a, const struct demand_turn *b) {
    int order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = journal_revision_compare(a->revision, b->revision);
    if (!order) order = (a->traversal > b->traversal) - (a->traversal < b->traversal);
    if (!order) order = dedup_stamp_compare(a->stamp, b->stamp);
    if (!order) order = write_overlay_compare(&a->overlay, &b->overlay);
    if (!order) order = demand_candidate_list_compare(a->candidates, b->candidates);
    if (!order) order = demand_cell_id_root_kind_pair_list_compare(a->scoped, b->scoped);
    if (!order) order = demand_cell_id_list_compare(a->new_roots, b->new_roots);
    if (!order) order = demand_cell_id_list_compare(a->released, b->released);
    if (!order) order = demand_cell_id_list_compare(a->sources, b->sources);
    if (!order) order = demand_cell_id_list_compare(a->frontier, b->frontier);
    return order ? order : demand_change_list_compare(a->changes, b->changes);
}
struct bindings_source_plan_value bindings_source_plan_value_clone(const struct bindings_source_plan_value *x) {
    struct bindings_source_plan_value copy = *x;
    copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool bindings_source_plan_value_equal(const struct bindings_source_plan_value *a, const struct bindings_source_plan_value *b) {
    return demand_cell_id_option_equal(a->cell, b->cell) && plan_value_equal(&a->value, &b->value);
}
int bindings_source_plan_value_compare(const struct bindings_source_plan_value *a, const struct bindings_source_plan_value *b) {
    int order = demand_cell_id_option_compare(a->cell, b->cell);
    return order ? order : plan_value_compare(&a->value, &b->value);
}
bool directory_directory_unit_equal(const struct directory_directory_unit *a, const struct directory_directory_unit *b) {
    return a->value == b->value;
}
int directory_directory_unit_compare(const struct directory_directory_unit *a, const struct directory_directory_unit *b) {
    return 0;
}
struct bindings_readers bindings_readers_clone(const struct bindings_readers *x) {
    struct bindings_readers copy = *x;
    copy.value = directory_directory_unit_clone(&copy.value);
    return copy;
}
bool bindings_readers_equal(const struct bindings_readers *a, const struct bindings_readers *b) {
    return directory_directory_unit_equal(&a->value, &b->value);
}
int bindings_readers_compare(const struct bindings_readers *a, const struct bindings_readers *b) {
    return directory_directory_unit_compare(&a->value, &b->value);
}
struct bindings_readers bindings_readers_default(void) {
    return (struct bindings_readers){.value = directory_directory_unit_default()};
}
struct size_bindings_readers_map size_bindings_readers_map_clone(struct size_bindings_readers_map x) {
    struct size_bindings_readers_map copy = COPY(x);
    EACH (item, copy) {
        item->value = bindings_readers_clone(&item->value);
    }
    return copy;
}
bool size_bindings_readers_map_equal(struct size_bindings_readers_map a, struct size_bindings_readers_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && bindings_readers_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_bindings_readers_map_compare(struct size_bindings_readers_map a, struct size_bindings_readers_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = bindings_readers_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_candidate_plan_value bindings_candidate_plan_value_clone(const struct bindings_candidate_plan_value *x) {
    struct bindings_candidate_plan_value copy = *x;
    copy.changes = size_plan_value_map_clone(copy.changes);
    copy.dependencies = size_size_set_map_clone(copy.dependencies);
    copy.readers = size_bindings_readers_map_clone(copy.readers);
    return copy;
}
bool bindings_candidate_plan_value_equal(const struct bindings_candidate_plan_value *a, const struct bindings_candidate_plan_value *b) {
    return size_plan_value_map_equal(a->changes, b->changes) && size_size_set_map_equal(a->dependencies, b->dependencies) && size_bindings_readers_map_equal(a->readers, b->readers);
}
int bindings_candidate_plan_value_compare(const struct bindings_candidate_plan_value *a, const struct bindings_candidate_plan_value *b) {
    int order = size_plan_value_map_compare(a->changes, b->changes);
    if (!order) order = size_size_set_map_compare(a->dependencies, b->dependencies);
    return order ? order : size_bindings_readers_map_compare(a->readers, b->readers);
}
struct dependency_order dependency_order_clone(const struct dependency_order *x) {
    struct dependency_order copy = *x;
    copy.successors = size_list_list_clone(copy.successors);
    copy.needed = size_list_clone(copy.needed);
    return copy;
}
bool dependency_order_equal(const struct dependency_order *a, const struct dependency_order *b) {
    return size_list_list_equal(a->successors, b->successors) && size_list_equal(a->needed, b->needed);
}
int dependency_order_compare(const struct dependency_order *a, const struct dependency_order *b) {
    int order = size_list_list_compare(a->successors, b->successors);
    return order ? order : size_list_compare(a->needed, b->needed);
}
bool directory_directory_forest_window_shared_equal(const struct directory_directory_forest_window_shared *a, const struct directory_directory_forest_window_shared *b) {
    return a->value == b->value;
}
int directory_directory_forest_window_shared_compare(const struct directory_directory_forest_window_shared *a, const struct directory_directory_forest_window_shared *b) {
    return 0;
}
bool directory_directory_size_set_shared_equal(const struct directory_directory_size_set_shared *a, const struct directory_directory_size_set_shared *b) {
    return a->value == b->value;
}
int directory_directory_size_set_shared_compare(const struct directory_directory_size_set_shared *a, const struct directory_directory_size_set_shared *b) {
    return 0;
}
bool directory_directory_size_equal(const struct directory_directory_size *a, const struct directory_directory_size *b) {
    return a->value == b->value;
}
int directory_directory_size_compare(const struct directory_directory_size *a, const struct directory_directory_size *b) {
    return 0;
}
bool directory_directory_properties_field_plan_value_option_pair_list_equal(const struct directory_directory_properties_field_plan_value_option_pair_list *a, const struct directory_directory_properties_field_plan_value_option_pair_list *b) {
    return a->value == b->value;
}
int directory_directory_properties_field_plan_value_option_pair_list_compare(const struct directory_directory_properties_field_plan_value_option_pair_list *a, const struct directory_directory_properties_field_plan_value_option_pair_list *b) {
    return 0;
}
bool directory_directory_slot_id_equal(const struct directory_directory_slot_id *a, const struct directory_directory_slot_id *b) {
    return a->value == b->value;
}
int directory_directory_slot_id_compare(const struct directory_directory_slot_id *a, const struct directory_directory_slot_id *b) {
    return 0;
}
bool directory_directory_window_window_equal(const struct directory_directory_window_window *a, const struct directory_directory_window_window *b) {
    return a->value == b->value;
}
int directory_directory_window_window_compare(const struct directory_directory_window_window *a, const struct directory_directory_window_window *b) {
    return 0;
}
bool directory_directory_counted_order_tree_equal(const struct directory_directory_counted_order_tree *a, const struct directory_directory_counted_order_tree *b) {
    return a->value == b->value;
}
int directory_directory_counted_order_tree_compare(const struct directory_directory_counted_order_tree *a, const struct directory_directory_counted_order_tree *b) {
    return 0;
}
bool directory_directory_collection_group_equal(const struct directory_directory_collection_group *a, const struct directory_directory_collection_group *b) {
    return a->value == b->value;
}
int directory_directory_collection_group_compare(const struct directory_directory_collection_group *a, const struct directory_directory_collection_group *b) {
    return 0;
}
bool directory_directory_child_order_equal(const struct directory_directory_child_order *a, const struct directory_directory_child_order *b) {
    return a->value == b->value;
}
int directory_directory_child_order_compare(const struct directory_directory_child_order *a, const struct directory_directory_child_order *b) {
    return 0;
}
bool directory_directory_extended_equal(const struct directory_directory_extended *a, const struct directory_directory_extended *b) {
    return a->value == b->value;
}
int directory_directory_extended_compare(const struct directory_directory_extended *a, const struct directory_directory_extended *b) {
    return 0;
}
struct directory_directory_demand_cell_id_list directory_directory_demand_cell_id_list_clone(const struct directory_directory_demand_cell_id_list *x) {
    struct directory_directory_demand_cell_id_list copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool directory_directory_demand_cell_id_list_equal(const struct directory_directory_demand_cell_id_list *a, const struct directory_directory_demand_cell_id_list *b) {
    return a->value == b->value;
}
int directory_directory_demand_cell_id_list_compare(const struct directory_directory_demand_cell_id_list *a, const struct directory_directory_demand_cell_id_list *b) {
    return 0;
}
bool directory_directory_keyed_row_equal(const struct directory_directory_keyed_row *a, const struct directory_directory_keyed_row *b) {
    return a->value == b->value;
}
int directory_directory_keyed_row_compare(const struct directory_directory_keyed_row *a, const struct directory_directory_keyed_row *b) {
    return 0;
}
bool directory_directory_u32_equal(const struct directory_directory_u32 *a, const struct directory_directory_u32 *b) {
    return a->value == b->value;
}
int directory_directory_u32_compare(const struct directory_directory_u32 *a, const struct directory_directory_u32 *b) {
    return 0;
}
struct directory_directory_u64 directory_directory_u64_clone(const struct directory_directory_u64 *x) {
    struct directory_directory_u64 copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool directory_directory_u64_equal(const struct directory_directory_u64 *a, const struct directory_directory_u64 *b) {
    return a->value == b->value;
}
int directory_directory_u64_compare(const struct directory_directory_u64 *a, const struct directory_directory_u64 *b) {
    return 0;
}
bool directory_directory_name_bucket_equal(const struct directory_directory_name_bucket *a, const struct directory_directory_name_bucket *b) {
    return a->value == b->value;
}
int directory_directory_name_bucket_compare(const struct directory_directory_name_bucket *a, const struct directory_directory_name_bucket *b) {
    return 0;
}
bool directory_directory_slot_id_slice_option_bool_triple_equal(const struct directory_directory_slot_id_slice_option_bool_triple *a, const struct directory_directory_slot_id_slice_option_bool_triple *b) {
    return a->value == b->value;
}
int directory_directory_slot_id_slice_option_bool_triple_compare(const struct directory_directory_slot_id_slice_option_bool_triple *a, const struct directory_directory_slot_id_slice_option_bool_triple *b) {
    return 0;
}
bool directory_directory_u32_range_equal(const struct directory_directory_u32_range *a, const struct directory_directory_u32_range *b) {
    return a->value == b->value;
}
int directory_directory_u32_range_compare(const struct directory_directory_u32_range *a, const struct directory_directory_u32_range *b) {
    return 0;
}
struct scope_id scope_id_clone(struct scope_id x) {
    return x;
}
bool scope_id_equal(struct scope_id a, struct scope_id b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCOPE_ID_UI_GENERATION:
        return a.ui_generation == b.ui_generation;
    case SCOPE_ID_DURABLE:
        return a.durable.session_lineage == b.durable.session_lineage && a.durable.op_id == b.durable.op_id;
    default:
        return true;
    }
}
int scope_id_compare(struct scope_id a, struct scope_id b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCOPE_ID_UI_GENERATION: {
        return (a.ui_generation > b.ui_generation) - (a.ui_generation < b.ui_generation);
    }
    case SCOPE_ID_DURABLE: {
        int order = (a.durable.session_lineage > b.durable.session_lineage) - (a.durable.session_lineage < b.durable.session_lineage);
        return order ? order : (a.durable.op_id > b.durable.op_id) - (a.durable.op_id < b.durable.op_id);
    }
    default:
        return 0;
    }
}
struct capability_record capability_record_clone(const struct capability_record *x) {
    return *x;
}
bool capability_record_equal(const struct capability_record *a, const struct capability_record *b) {
    return a->session_id == b->session_id && a->ticket_slot == b->ticket_slot && a->ticket_gen == b->ticket_gen && a->owner_kind == b->owner_kind && scope_id_equal(a->scope_id, b->scope_id) && a->class == b->class && u64_option_equal(a->expected_seq, b->expected_seq);
}
int capability_record_compare(const struct capability_record *a, const struct capability_record *b) {
    int order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->ticket_slot > b->ticket_slot) - (a->ticket_slot < b->ticket_slot);
    if (!order) order = (a->ticket_gen > b->ticket_gen) - (a->ticket_gen < b->ticket_gen);
    if (!order) order = (a->owner_kind > b->owner_kind) - (a->owner_kind < b->owner_kind);
    if (!order) order = scope_id_compare(a->scope_id, b->scope_id);
    if (!order) order = (a->class > b->class) - (a->class < b->class);
    return order ? order : u64_option_compare(a->expected_seq, b->expected_seq);
}
struct door_completion door_completion_clone(struct door_completion x) {
    return x;
}
bool door_completion_equal(struct door_completion a, struct door_completion b) {
    return a.class == b.class && u64_option_equal(a.seq, b.seq);
}
int door_completion_compare(struct door_completion a, struct door_completion b) {
    int order = (a.class > b.class) - (a.class < b.class);
    return order ? order : u64_option_compare(a.seq, b.seq);
}
struct completion_status completion_status_clone(const struct completion_status *x) {
    struct completion_status copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool completion_status_equal(const struct completion_status *a, const struct completion_status *b) {
    return (a->value == b->value || (a->value && b->value && refusal_cause_option_equal((*a->value), (*b->value))));
}
int completion_status_compare(const struct completion_status *a, const struct completion_status *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : refusal_cause_option_compare((*a->value), (*b->value)));
}
struct capability_record_option capability_record_option_clone(struct capability_record_option x) {
    return x;
}
bool capability_record_option_equal(struct capability_record_option a, struct capability_record_option b) {
    return a.some == b.some && (!a.some || capability_record_equal(&a.value, &b.value));
}
int capability_record_option_compare(struct capability_record_option a, struct capability_record_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return capability_record_compare(&a.value, &b.value);
}
struct completion_status_option completion_status_option_clone(struct completion_status_option x) {
    struct completion_status_option copy = x;
    if (copy.some) copy.value = completion_status_clone(&copy.value);
    return copy;
}
bool completion_status_option_equal(struct completion_status_option a, struct completion_status_option b) {
    return a.some == b.some && (!a.some || completion_status_equal(&a.value, &b.value));
}
int completion_status_option_compare(struct completion_status_option a, struct completion_status_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return completion_status_compare(&a.value, &b.value);
}
struct door_ticket door_ticket_clone(const struct door_ticket *x) {
    struct door_ticket copy = *x;
    copy.status = completion_status_option_clone(copy.status);
    return copy;
}
bool door_ticket_equal(const struct door_ticket *a, const struct door_ticket *b) {
    return a->generation == b->generation && capability_record_option_equal(a->live, b->live) && u32_option_equal(a->free_next, b->free_next) && completion_status_option_equal(a->status, b->status);
}
int door_ticket_compare(const struct door_ticket *a, const struct door_ticket *b) {
    int order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = capability_record_option_compare(a->live, b->live);
    if (!order) order = u32_option_compare(a->free_next, b->free_next);
    return order ? order : completion_status_option_compare(a->status, b->status);
}
struct door_ticket_option door_ticket_option_clone(struct door_ticket_option x) {
    struct door_ticket_option copy = x;
    if (copy.some) copy.value = door_ticket_clone(&copy.value);
    return copy;
}
bool door_ticket_option_equal(struct door_ticket_option a, struct door_ticket_option b) {
    return a.some == b.some && (!a.some || door_ticket_equal(&a.value, &b.value));
}
int door_ticket_option_compare(struct door_ticket_option a, struct door_ticket_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return door_ticket_compare(&a.value, &b.value);
}
struct ticket_preimage ticket_preimage_clone(const struct ticket_preimage *x) {
    struct ticket_preimage copy = *x;
    copy.old = door_ticket_option_clone(copy.old);
    return copy;
}
bool ticket_preimage_equal(const struct ticket_preimage *a, const struct ticket_preimage *b) {
    return a->slot == b->slot && door_ticket_option_equal(a->old, b->old) && u32_option_equal(a->free, b->free) && a->next == b->next && a->timers == b->timers;
}
int ticket_preimage_compare(const struct ticket_preimage *a, const struct ticket_preimage *b) {
    int order = (a->slot > b->slot) - (a->slot < b->slot);
    if (!order) order = door_ticket_option_compare(a->old, b->old);
    if (!order) order = u32_option_compare(a->free, b->free);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    return order ? order : (a->timers > b->timers) - (a->timers < b->timers);
}
struct door_ticket_x64_box_list door_ticket_x64_box_list_clone(struct door_ticket_x64_box_list x) {
    struct door_ticket_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(door_ticket_x64_clone((*item))) : nullptr;
    return copy;
}
bool door_ticket_x64_box_list_equal(struct door_ticket_x64_box_list a, struct door_ticket_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && door_ticket_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int door_ticket_x64_box_list_compare(struct door_ticket_x64_box_list a, struct door_ticket_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : door_ticket_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_door_ticket core_slot_pages_door_ticket_clone(const struct core_slot_pages_door_ticket *x) {
    struct core_slot_pages_door_ticket copy = *x;
    copy.pages = door_ticket_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_door_ticket_equal(const struct core_slot_pages_door_ticket *a, const struct core_slot_pages_door_ticket *b) {
    return door_ticket_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_door_ticket_compare(const struct core_slot_pages_door_ticket *a, const struct core_slot_pages_door_ticket *b) {
    return door_ticket_x64_box_list_compare(a->pages, b->pages);
}
struct completion_door completion_door_clone(const struct completion_door *x) {
    struct completion_door copy = *x;
    copy.retired_ops = u64_list_clone(copy.retired_ops);
    copy.tickets = core_slot_pages_door_ticket_clone(&copy.tickets);
    return copy;
}
bool completion_door_equal(const struct completion_door *a, const struct completion_door *b) {
    return a->session_id == b->session_id && a->ui_generation == b->ui_generation && a->lifecycle == b->lifecycle && u64_list_equal(a->retired_ops, b->retired_ops) && core_slot_pages_door_ticket_equal(&a->tickets, &b->tickets) && a->next == b->next && u32_option_equal(a->free, b->free) && a->live_timers == b->live_timers && a->writer == b->writer;
}
int completion_door_compare(const struct completion_door *a, const struct completion_door *b) {
    int order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->ui_generation > b->ui_generation) - (a->ui_generation < b->ui_generation);
    if (!order) order = (a->lifecycle > b->lifecycle) - (a->lifecycle < b->lifecycle);
    if (!order) order = u64_list_compare(a->retired_ops, b->retired_ops);
    if (!order) order = core_slot_pages_door_ticket_compare(&a->tickets, &b->tickets);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = u32_option_compare(a->free, b->free);
    if (!order) order = (a->live_timers > b->live_timers) - (a->live_timers < b->live_timers);
    return order ? order : (a->writer > b->writer) - (a->writer < b->writer);
}
struct order_pool order_pool_clone(const struct order_pool *x) {
    return *x;
}
bool order_pool_equal(const struct order_pool *a, const struct order_pool *b) {
    (void)a;
    (void)b;
    return true;
}
int order_pool_compare(const struct order_pool *a, const struct order_pool *b) {
    (void)a;
    (void)b;
    return 0;
}
struct style_site style_site_clone(const struct style_site *x) {
    struct style_site copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool style_site_equal(const struct style_site *a, const struct style_site *b) {
    return (a->value == b->value || (a->value && b->value && style_ir_equal(a->value, b->value)));
}
int style_site_compare(const struct style_site *a, const struct style_site *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : style_ir_compare(a->value, b->value));
}
struct style_site_option style_site_option_clone(struct style_site_option x) {
    struct style_site_option copy = x;
    if (copy.some) copy.value = style_site_clone(&copy.value);
    return copy;
}
bool style_site_option_equal(struct style_site_option a, struct style_site_option b) {
    return a.some == b.some && (!a.some || style_site_equal(&a.value, &b.value));
}
int style_site_option_compare(struct style_site_option a, struct style_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_site_compare(&a.value, &b.value);
}
struct keyed_collections keyed_collections_clone(const struct keyed_collections *x) {
    struct keyed_collections copy = *x;
    copy.window_owners = directory_directory_slot_id_clone(&copy.window_owners);
    copy.windows = directory_directory_window_window_clone(&copy.windows);
    copy.parents = directory_directory_counted_order_tree_clone(&copy.parents);
    copy.items = directory_directory_collection_group_clone(&copy.items);
    copy.row_site = style_site_option_clone(copy.row_site);
    return copy;
}
bool keyed_collections_equal(const struct keyed_collections *a, const struct keyed_collections *b) {
    return a->session == b->session && directory_directory_slot_id_equal(&a->window_owners, &b->window_owners) && directory_directory_window_window_equal(&a->windows, &b->windows) && order_pool_equal(&a->orders, &b->orders) && directory_directory_counted_order_tree_equal(&a->parents, &b->parents) && directory_directory_collection_group_equal(&a->items, &b->items) && style_site_option_equal(a->row_site, b->row_site);
}
int keyed_collections_compare(const struct keyed_collections *a, const struct keyed_collections *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = directory_directory_slot_id_compare(&a->window_owners, &b->window_owners);
    if (!order) order = directory_directory_window_window_compare(&a->windows, &b->windows);
    if (!order) order = order_pool_compare(&a->orders, &b->orders);
    if (!order) order = directory_directory_counted_order_tree_compare(&a->parents, &b->parents);
    if (!order) order = directory_directory_collection_group_compare(&a->items, &b->items);
    return order ? order : style_site_option_compare(a->row_site, b->row_site);
}
struct keyed_collections keyed_collections_default(void) {
    return (struct keyed_collections){.window_owners = directory_directory_slot_id_default(), .windows = directory_directory_window_window_default(), .parents = directory_directory_counted_order_tree_default(), .items = directory_directory_collection_group_default()};
}
struct scene_delta_text scene_delta_text_clone(const struct scene_delta_text *x) {
    return *x;
}
int scene_delta_text_compare(const struct scene_delta_text *a, const struct scene_delta_text *b) {
    return slice_compare(a->value, b->value);
}
struct ranged ranged_clone(struct ranged x) {
    return x;
}
bool ranged_equal(struct ranged a, struct ranged b) {
    return a.units == b.units && a.precise == b.precise;
}
int ranged_compare(struct ranged a, struct ranged b) {
    int order = (a.units > b.units) - (a.units < b.units);
    return order ? order : (a.precise > b.precise) - (a.precise < b.precise);
}
struct body_font body_font_clone(struct body_font x) {
    return x;
}
bool body_font_equal(struct body_font a, struct body_font b) {
    return ranged_equal(a.size, b.size)
#if EXACT_MATERIAL_TYPE
        && u32_x11_option_equal(a.material, b.material)
#endif
        ;
}
int body_font_compare(struct body_font a, struct body_font b) {
    int order = 0;
    if (!order) order = ranged_compare(a.size, b.size);
#if EXACT_MATERIAL_TYPE
    if (!order) order = u32_x11_option_compare(a.material, b.material);
#endif
    return order;
}
struct layout_seam_shared layout_seam_shared_clone(const struct layout_seam_shared *x) {
    struct layout_seam_shared copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int layout_seam_shared_compare(const struct layout_seam_shared *a, const struct layout_seam_shared *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : stored_style_compare(a->value, b->value));
}
struct layout_seam_shared_option layout_seam_shared_option_clone(struct layout_seam_shared_option x) {
    struct layout_seam_shared_option copy = x;
    if (copy.some) copy.value = layout_seam_shared_clone(&copy.value);
    return copy;
}
bool layout_seam_shared_option_equal(struct layout_seam_shared_option a, struct layout_seam_shared_option b) {
    return a.some == b.some && (!a.some || layout_seam_shared_equal(&a.value, &b.value));
}
int layout_seam_shared_option_compare(struct layout_seam_shared_option a, struct layout_seam_shared_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_seam_shared_compare(&a.value, &b.value);
}
struct heads heads_clone(const struct heads *x) {
    return *x;
}
bool heads_equal(const struct heads *a, const struct heads *b) {
    return a->next == b->next && a->issued == b->issued && a->released_mounts == b->released_mounts && u32_option_equal(a->free, b->free) && u32_option_equal(a->ready, b->ready) && u64_option_equal(a->pending, b->pending);
}
int heads_compare(const struct heads *a, const struct heads *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->issued > b->issued) - (a->issued < b->issued);
    if (!order) order = (a->released_mounts > b->released_mounts) - (a->released_mounts < b->released_mounts);
    if (!order) order = u32_option_compare(a->free, b->free);
    if (!order) order = u32_option_compare(a->ready, b->ready);
    return order ? order : u64_option_compare(a->pending, b->pending);
}
struct meta meta_clone(struct meta x) {
    return x;
}
bool meta_equal(struct meta a, struct meta b) {
    return a.generation == b.generation && a.mount == b.mount && a.number == b.number && a.released_mount == b.released_mount && a.membership == b.membership;
}
int meta_compare(struct meta a, struct meta b) {
    int order = (a.generation > b.generation) - (a.generation < b.generation);
    if (!order) order = (a.mount > b.mount) - (a.mount < b.mount);
    if (!order) order = (a.number > b.number) - (a.number < b.number);
    if (!order) order = (a.released_mount > b.released_mount) - (a.released_mount < b.released_mount);
    return order ? order : (a.membership > b.membership) - (a.membership < b.membership);
}
struct properties_properties properties_properties_clone(const struct properties_properties *x) {
    struct properties_properties copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int properties_properties_compare(const struct properties_properties *a, const struct properties_properties *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : core_styles_retained_compare(a->value, b->value));
}
struct scene_delta_text_properties_properties_pair scene_delta_text_properties_properties_pair_clone(const struct scene_delta_text_properties_properties_pair *x) {
    struct scene_delta_text_properties_properties_pair copy = *x;
    copy.second = properties_properties_clone(&copy.second);
    return copy;
}
bool scene_delta_text_properties_properties_pair_equal(const struct scene_delta_text_properties_properties_pair *a, const struct scene_delta_text_properties_properties_pair *b) {
    return scene_delta_text_equal(&a->first, &b->first) && properties_properties_equal(&a->second, &b->second);
}
int scene_delta_text_properties_properties_pair_compare(const struct scene_delta_text_properties_properties_pair *a, const struct scene_delta_text_properties_properties_pair *b) {
    int order = scene_delta_text_compare(&a->first, &b->first);
    return order ? order : properties_properties_compare(&a->second, &b->second);
}
struct u32_scene_delta_text_properties_properties_pair_pair u32_scene_delta_text_properties_properties_pair_pair_clone(const struct u32_scene_delta_text_properties_properties_pair_pair *x) {
    struct u32_scene_delta_text_properties_properties_pair_pair copy = *x;
    copy.second = scene_delta_text_properties_properties_pair_clone(&copy.second);
    return copy;
}
bool u32_scene_delta_text_properties_properties_pair_pair_equal(const struct u32_scene_delta_text_properties_properties_pair_pair *a, const struct u32_scene_delta_text_properties_properties_pair_pair *b) {
    return a->first == b->first && scene_delta_text_properties_properties_pair_equal(&a->second, &b->second);
}
int u32_scene_delta_text_properties_properties_pair_pair_compare(const struct u32_scene_delta_text_properties_properties_pair_pair *a, const struct u32_scene_delta_text_properties_properties_pair_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : scene_delta_text_properties_properties_pair_compare(&a->second, &b->second);
}
struct u32_scene_delta_text_properties_properties_pair_pair_option u32_scene_delta_text_properties_properties_pair_pair_option_clone(struct u32_scene_delta_text_properties_properties_pair_pair_option x) {
    struct u32_scene_delta_text_properties_properties_pair_pair_option copy = x;
    if (copy.some) copy.value = u32_scene_delta_text_properties_properties_pair_pair_clone(&copy.value);
    return copy;
}
bool u32_scene_delta_text_properties_properties_pair_pair_option_equal(struct u32_scene_delta_text_properties_properties_pair_pair_option a, struct u32_scene_delta_text_properties_properties_pair_pair_option b) {
    return a.some == b.some && (!a.some || u32_scene_delta_text_properties_properties_pair_pair_equal(&a.value, &b.value));
}
int u32_scene_delta_text_properties_properties_pair_pair_option_compare(struct u32_scene_delta_text_properties_properties_pair_pair_option a, struct u32_scene_delta_text_properties_properties_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_scene_delta_text_properties_properties_pair_pair_compare(&a.value, &b.value);
}
struct journal_undo journal_undo_clone(const struct journal_undo *x) {
    struct journal_undo copy = *x;
    switch (copy.kind) {
    case JOURNAL_UNDO_TICKET:
        copy.ticket = ticket_preimage_clone(&copy.ticket);
        break;
    case JOURNAL_UNDO_KEYED:
        copy.keyed.first = keyed_collections_clone(&copy.keyed.first);
        break;
    case JOURNAL_UNDO_BINDING:
        copy.binding.second = demand_cell_id_list_clone(copy.binding.second);
        break;
    case JOURNAL_UNDO_LAYOUT_ENV:
        copy.layout_env = copy.layout_env ? BOX(*copy.layout_env) : nullptr;
        break;
    case JOURNAL_UNDO_MODES:
        copy.modes = copy.modes ? BOX(modes_clone(copy.modes)) : nullptr;
        break;
    case JOURNAL_UNDO_STYLE:
        copy.style.value = layout_seam_shared_option_clone(copy.style.value);
        break;
    case JOURNAL_UNDO_NODE:
        copy.node.second = u32_scene_delta_text_properties_properties_pair_pair_option_clone(copy.node.second);
        break;
    default:
        break;
    }
    return copy;
}
bool journal_undo_equal(const struct journal_undo *a, const struct journal_undo *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JOURNAL_UNDO_TICKET:
        return ticket_preimage_equal(&a->ticket, &b->ticket);
    case JOURNAL_UNDO_KEYED:
        return keyed_collections_equal(&a->keyed.first, &b->keyed.first) && touch_stamp_equal(a->keyed.second, b->keyed.second);
    case JOURNAL_UNDO_BINDING:
        return a->binding.first == b->binding.first && demand_cell_id_list_equal(a->binding.second, b->binding.second);
    case JOURNAL_UNDO_DEMAND:
        return demand_cell_id_equal(a->demand.first, b->demand.first) && touch_stamp_equal(a->demand.second, b->demand.second);
    case JOURNAL_UNDO_LAYOUT:
        return a->layout.first == b->layout.first && touch_stamp_equal(a->layout.second, b->layout.second);
    case JOURNAL_UNDO_LAYOUT_TEXT:
        return slot_id_equal(a->layout_text.first, b->layout_text.first) && touch_stamp_equal(a->layout_text.second, b->layout_text.second) && scene_delta_text_equal(&a->layout_text.third, &b->layout_text.third);
    case JOURNAL_UNDO_LAYOUT_PAGE:
        return a->layout_page == b->layout_page;
    case JOURNAL_UNDO_BODY:
        return body_font_equal(a->body, b->body);
    case JOURNAL_UNDO_NAMED:
        return a->named == b->named;
    case JOURNAL_UNDO_DIAL:
        return a->dial.first == b->dial.first && a->dial.second == b->dial.second && a->dial.third == b->dial.third;
    case JOURNAL_UNDO_INSETS:
        return i32_x4_equal(&a->insets, &b->insets);
    case JOURNAL_UNDO_LAYOUT_ENV:
        return (a->layout_env == b->layout_env || (a->layout_env && b->layout_env && env_layout_env_equal(a->layout_env, b->layout_env)));
    case JOURNAL_UNDO_FONT_VIEWPORT:
        return f32_x2_equal(&a->font_viewport, &b->font_viewport);
    case JOURNAL_UNDO_MODES:
        return (a->modes == b->modes || (a->modes && b->modes && modes_equal(a->modes, b->modes)));
    case JOURNAL_UNDO_INSET_READER:
        return slot_id_equal(a->inset_reader.first, b->inset_reader.first) && a->inset_reader.second == b->inset_reader.second && a->inset_reader.third == b->inset_reader.third;
    case JOURNAL_UNDO_STYLE:
        return a->style.id == b->style.id && layout_seam_shared_option_equal(a->style.value, b->style.value);
    case JOURNAL_UNDO_HEADS:
        return heads_equal(&a->heads.first, &b->heads.first) && touch_stamp_equal(a->heads.second, b->heads.second);
    case JOURNAL_UNDO_META_PAGE:
        return a->meta_page == b->meta_page;
    case JOURNAL_UNDO_META:
        return a->meta.first == b->meta.first && meta_equal(a->meta.second, b->meta.second) && touch_stamp_equal(a->meta.third, b->meta.third);
    case JOURNAL_UNDO_NODE_PAGE:
        return a->node_page == b->node_page;
    case JOURNAL_UNDO_NODE:
        return a->node.first == b->node.first && u32_scene_delta_text_properties_properties_pair_pair_option_equal(a->node.second, b->node.second) && touch_stamp_equal(a->node.third, b->node.third);
    default:
        return true;
    }
}
int journal_undo_compare(const struct journal_undo *a, const struct journal_undo *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JOURNAL_UNDO_TICKET: {
        return ticket_preimage_compare(&a->ticket, &b->ticket);
    }
    case JOURNAL_UNDO_KEYED: {
        int order = keyed_collections_compare(&a->keyed.first, &b->keyed.first);
        return order ? order : touch_stamp_compare(a->keyed.second, b->keyed.second);
    }
    case JOURNAL_UNDO_BINDING: {
        int order = (a->binding.first > b->binding.first) - (a->binding.first < b->binding.first);
        return order ? order : demand_cell_id_list_compare(a->binding.second, b->binding.second);
    }
    case JOURNAL_UNDO_DEMAND: {
        int order = demand_cell_id_compare(a->demand.first, b->demand.first);
        return order ? order : touch_stamp_compare(a->demand.second, b->demand.second);
    }
    case JOURNAL_UNDO_LAYOUT: {
        int order = (a->layout.first > b->layout.first) - (a->layout.first < b->layout.first);
        return order ? order : touch_stamp_compare(a->layout.second, b->layout.second);
    }
    case JOURNAL_UNDO_LAYOUT_TEXT: {
        int order = slot_id_compare(a->layout_text.first, b->layout_text.first);
        if (!order) order = touch_stamp_compare(a->layout_text.second, b->layout_text.second);
        return order ? order : scene_delta_text_compare(&a->layout_text.third, &b->layout_text.third);
    }
    case JOURNAL_UNDO_LAYOUT_PAGE: {
        return (a->layout_page > b->layout_page) - (a->layout_page < b->layout_page);
    }
    case JOURNAL_UNDO_BODY: {
        return body_font_compare(a->body, b->body);
    }
    case JOURNAL_UNDO_NAMED: {
        return (a->named > b->named) - (a->named < b->named);
    }
    case JOURNAL_UNDO_DIAL: {
        int order = (a->dial.first > b->dial.first) - (a->dial.first < b->dial.first);
        if (!order) order = (a->dial.second > b->dial.second) - (a->dial.second < b->dial.second);
        return order ? order : (a->dial.third > b->dial.third) - (a->dial.third < b->dial.third);
    }
    case JOURNAL_UNDO_INSETS: {
        return i32_x4_compare(&a->insets, &b->insets);
    }
    case JOURNAL_UNDO_LAYOUT_ENV: {
        return (!a->layout_env || !b->layout_env ? !!a->layout_env - !!b->layout_env : env_layout_env_compare(a->layout_env, b->layout_env));
    }
    case JOURNAL_UNDO_FONT_VIEWPORT: {
        return f32_x2_compare(&a->font_viewport, &b->font_viewport);
    }
    case JOURNAL_UNDO_MODES: {
        return (!a->modes || !b->modes ? !!a->modes - !!b->modes : modes_compare(a->modes, b->modes));
    }
    case JOURNAL_UNDO_INSET_READER: {
        int order = slot_id_compare(a->inset_reader.first, b->inset_reader.first);
        if (!order) order = (a->inset_reader.second > b->inset_reader.second) - (a->inset_reader.second < b->inset_reader.second);
        return order ? order : (a->inset_reader.third > b->inset_reader.third) - (a->inset_reader.third < b->inset_reader.third);
    }
    case JOURNAL_UNDO_STYLE: {
        int order = (a->style.id > b->style.id) - (a->style.id < b->style.id);
        return order ? order : layout_seam_shared_option_compare(a->style.value, b->style.value);
    }
    case JOURNAL_UNDO_HEADS: {
        int order = heads_compare(&a->heads.first, &b->heads.first);
        return order ? order : touch_stamp_compare(a->heads.second, b->heads.second);
    }
    case JOURNAL_UNDO_META_PAGE: {
        return (a->meta_page > b->meta_page) - (a->meta_page < b->meta_page);
    }
    case JOURNAL_UNDO_META: {
        int order = (a->meta.first > b->meta.first) - (a->meta.first < b->meta.first);
        if (!order) order = meta_compare(a->meta.second, b->meta.second);
        return order ? order : touch_stamp_compare(a->meta.third, b->meta.third);
    }
    case JOURNAL_UNDO_NODE_PAGE: {
        return (a->node_page > b->node_page) - (a->node_page < b->node_page);
    }
    case JOURNAL_UNDO_NODE: {
        int order = (a->node.first > b->node.first) - (a->node.first < b->node.first);
        if (!order) order = u32_scene_delta_text_properties_properties_pair_pair_option_compare(a->node.second, b->node.second);
        return order ? order : touch_stamp_compare(a->node.third, b->node.third);
    }
    default:
        return 0;
    }
}
struct journal_undo_list journal_undo_list_clone(struct journal_undo_list x) {
    struct journal_undo_list copy = COPY(x);
    EACH (item, copy) *item = journal_undo_clone(item);
    return copy;
}
bool journal_undo_list_equal(struct journal_undo_list a, struct journal_undo_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(journal_undo_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int journal_undo_list_compare(struct journal_undo_list a, struct journal_undo_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = journal_undo_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cell_state_list cell_state_list_clone(struct cell_state_list x) {
    struct cell_state_list copy = COPY(x);
    return copy;
}
bool cell_state_list_equal(struct cell_state_list a, struct cell_state_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(cell_state_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int cell_state_list_compare(struct cell_state_list a, struct cell_state_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = cell_state_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_bool_pair_list slot_id_bool_pair_list_clone(struct slot_id_bool_pair_list x) {
    struct slot_id_bool_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_bool_pair_list_equal(struct slot_id_bool_pair_list a, struct slot_id_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_bool_pair_list_compare(struct slot_id_bool_pair_list a, struct slot_id_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct journal_paged_u32_layout_row_pair journal_paged_u32_layout_row_pair_clone(const struct journal_paged_u32_layout_row_pair *x) {
    struct journal_paged_u32_layout_row_pair copy = *x;
    copy.pages = copy.pages ? BOX(u32_layout_row_pair_list_list_x1_clone(copy.pages)) : nullptr;
    return copy;
}
bool journal_paged_u32_layout_row_pair_equal(const struct journal_paged_u32_layout_row_pair *a, const struct journal_paged_u32_layout_row_pair *b) {
    return (a->pages == b->pages || (a->pages && b->pages && u32_layout_row_pair_list_list_x1_equal(a->pages, b->pages)));
}
int journal_paged_u32_layout_row_pair_compare(const struct journal_paged_u32_layout_row_pair *a, const struct journal_paged_u32_layout_row_pair *b) {
    return (!a->pages || !b->pages ? !!a->pages - !!b->pages : u32_layout_row_pair_list_list_x1_compare(a->pages, b->pages));
}
struct touch_stamp_x64_box_list touch_stamp_x64_box_list_clone(struct touch_stamp_x64_box_list x) {
    struct touch_stamp_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool touch_stamp_x64_box_list_equal(struct touch_stamp_x64_box_list a, struct touch_stamp_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && touch_stamp_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int touch_stamp_x64_box_list_compare(struct touch_stamp_x64_box_list a, struct touch_stamp_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : touch_stamp_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_touch_stamp core_slot_pages_touch_stamp_clone(const struct core_slot_pages_touch_stamp *x) {
    struct core_slot_pages_touch_stamp copy = *x;
    copy.pages = touch_stamp_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_touch_stamp_equal(const struct core_slot_pages_touch_stamp *a, const struct core_slot_pages_touch_stamp *b) {
    return touch_stamp_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_touch_stamp_compare(const struct core_slot_pages_touch_stamp *a, const struct core_slot_pages_touch_stamp *b) {
    return touch_stamp_x64_box_list_compare(a->pages, b->pages);
}
struct txn_journal txn_journal_clone(const struct txn_journal *x) {
    struct txn_journal copy = *x;
    copy.records = journal_undo_list_clone(copy.records);
    copy.cells = cell_state_list_clone(copy.cells);
    copy.layout_rows = slot_id_bool_pair_list_clone(copy.layout_rows);
    copy.layout_preimages = journal_paged_u32_layout_row_pair_clone(&copy.layout_preimages);
    copy.layout_marks = core_slot_pages_touch_stamp_clone(&copy.layout_marks);
    copy.meta_marks = core_slot_pages_touch_stamp_clone(&copy.meta_marks);
    copy.node_marks = core_slot_pages_touch_stamp_clone(&copy.node_marks);
    return copy;
}
bool txn_journal_equal(const struct txn_journal *a, const struct txn_journal *b) {
    return journal_undo_list_equal(a->records, b->records) && cell_state_list_equal(a->cells, b->cells) && slot_id_bool_pair_list_equal(a->layout_rows, b->layout_rows) && journal_paged_u32_layout_row_pair_equal(&a->layout_preimages, &b->layout_preimages) && core_slot_pages_touch_stamp_equal(&a->layout_marks, &b->layout_marks) && touch_stamp_equal(a->stamp, b->stamp) && touch_stamp_equal(a->head_mark, b->head_mark) && touch_stamp_equal(a->keyed_mark, b->keyed_mark) && core_slot_pages_touch_stamp_equal(&a->meta_marks, &b->meta_marks) && core_slot_pages_touch_stamp_equal(&a->node_marks, &b->node_marks);
}
int txn_journal_compare(const struct txn_journal *a, const struct txn_journal *b) {
    int order = journal_undo_list_compare(a->records, b->records);
    if (!order) order = cell_state_list_compare(a->cells, b->cells);
    if (!order) order = slot_id_bool_pair_list_compare(a->layout_rows, b->layout_rows);
    if (!order) order = journal_paged_u32_layout_row_pair_compare(&a->layout_preimages, &b->layout_preimages);
    if (!order) order = core_slot_pages_touch_stamp_compare(&a->layout_marks, &b->layout_marks);
    if (!order) order = touch_stamp_compare(a->stamp, b->stamp);
    if (!order) order = touch_stamp_compare(a->head_mark, b->head_mark);
    if (!order) order = touch_stamp_compare(a->keyed_mark, b->keyed_mark);
    if (!order) order = core_slot_pages_touch_stamp_compare(&a->meta_marks, &b->meta_marks);
    return order ? order : core_slot_pages_touch_stamp_compare(&a->node_marks, &b->node_marks);
}
struct txn_journal txn_journal_default(void) {
    return (struct txn_journal){.layout_preimages = journal_paged_u32_layout_row_pair_default(), .layout_marks = core_slot_pages_touch_stamp_default(), .meta_marks = core_slot_pages_touch_stamp_default(), .node_marks = core_slot_pages_touch_stamp_default()};
}
struct scene_delta_text_option scene_delta_text_option_clone(struct scene_delta_text_option x) {
    return x;
}
bool scene_delta_text_option_equal(struct scene_delta_text_option a, struct scene_delta_text_option b) {
    return a.some == b.some && (!a.some || scene_delta_text_equal(&a.value, &b.value));
}
int scene_delta_text_option_compare(struct scene_delta_text_option a, struct scene_delta_text_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_text_compare(&a.value, &b.value);
}
struct property_write property_write_clone(const struct property_write *x) {
    return *x;
}
bool property_write_equal(const struct property_write *a, const struct property_write *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROPERTY_WRITE_ROLE:
        return u32_option_equal(a->role, b->role);
    case PROPERTY_WRITE_HEADING:
        return u32_option_equal(a->heading, b->heading);
    case PROPERTY_WRITE_STRING:
        return a->string.first == b->string.first && scene_delta_text_option_equal(a->string.second, b->string.second);
    case PROPERTY_WRITE_CHOICE:
        return a->choice.first == b->choice.first && a->choice.second == b->choice.second;
    case PROPERTY_WRITE_CLEAR_CHOICE:
        return a->clear_choice == b->clear_choice;
    case PROPERTY_WRITE_CHOICE_PAIR:
        return a->choice_pair.first == b->choice_pair.first && u32_x2_equal(&a->choice_pair.second, &b->choice_pair.second);
    case PROPERTY_WRITE_CLEAR_CHOICE_PAIR:
        return a->clear_choice_pair == b->clear_choice_pair;
    case PROPERTY_WRITE_SECTION:
        return a->section == b->section;
    default:
        return true;
    }
}
int property_write_compare(const struct property_write *a, const struct property_write *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROPERTY_WRITE_ROLE: {
        return u32_option_compare(a->role, b->role);
    }
    case PROPERTY_WRITE_HEADING: {
        return u32_option_compare(a->heading, b->heading);
    }
    case PROPERTY_WRITE_STRING: {
        int order = (a->string.first > b->string.first) - (a->string.first < b->string.first);
        return order ? order : scene_delta_text_option_compare(a->string.second, b->string.second);
    }
    case PROPERTY_WRITE_CHOICE: {
        int order = (a->choice.first > b->choice.first) - (a->choice.first < b->choice.first);
        return order ? order : (a->choice.second > b->choice.second) - (a->choice.second < b->choice.second);
    }
    case PROPERTY_WRITE_CLEAR_CHOICE: {
        return (a->clear_choice > b->clear_choice) - (a->clear_choice < b->clear_choice);
    }
    case PROPERTY_WRITE_CHOICE_PAIR: {
        int order = (a->choice_pair.first > b->choice_pair.first) - (a->choice_pair.first < b->choice_pair.first);
        return order ? order : u32_x2_compare(&a->choice_pair.second, &b->choice_pair.second);
    }
    case PROPERTY_WRITE_CLEAR_CHOICE_PAIR: {
        return (a->clear_choice_pair > b->clear_choice_pair) - (a->clear_choice_pair < b->clear_choice_pair);
    }
    case PROPERTY_WRITE_SECTION: {
        return 0;
    }
    default:
        return 0;
    }
}
struct journal_write journal_write_clone(const struct journal_write *x) {
    return *x;
}
bool journal_write_equal(const struct journal_write *a, const struct journal_write *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JOURNAL_WRITE_CREATE:
        return slot_id_equal(a->create.first, b->create.first) && scene_delta_text_equal(&a->create.second, &b->create.second);
    case JOURNAL_WRITE_SET:
        return slot_id_equal(a->set.first, b->set.first) && scene_delta_text_equal(&a->set.second, &b->set.second);
    case JOURNAL_WRITE_PROPERTY:
        return slot_id_equal(a->property.first, b->property.first) && property_write_equal(&a->property.second, &b->property.second);
    case JOURNAL_WRITE_REMOVE:
        return slot_id_equal(a->remove, b->remove);
    default:
        return true;
    }
}
int journal_write_compare(const struct journal_write *a, const struct journal_write *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JOURNAL_WRITE_CREATE: {
        int order = slot_id_compare(a->create.first, b->create.first);
        return order ? order : scene_delta_text_compare(&a->create.second, &b->create.second);
    }
    case JOURNAL_WRITE_SET: {
        int order = slot_id_compare(a->set.first, b->set.first);
        return order ? order : scene_delta_text_compare(&a->set.second, &b->set.second);
    }
    case JOURNAL_WRITE_PROPERTY: {
        int order = slot_id_compare(a->property.first, b->property.first);
        return order ? order : property_write_compare(&a->property.second, &b->property.second);
    }
    case JOURNAL_WRITE_REMOVE: {
        return slot_id_compare(a->remove, b->remove);
    }
    default:
        return 0;
    }
}
struct positions positions_clone(const struct positions *x) {
    struct positions copy = *x;
    copy.values = SHARE(copy.values);
    return copy;
}
bool positions_equal(const struct positions *a, const struct positions *b) {
    return a->first == b->first && (a->values == b->values || (a->values && b->values && f32_x2_list_equal((*a->values), (*b->values))));
}
int positions_compare(const struct positions *a, const struct positions *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (!a->values || !b->values ? !!a->values - !!b->values : f32_x2_list_compare((*a->values), (*b->values)));
}
struct positions positions_default(void) {
    return (struct positions){.values = BOX((struct f32_x2_list){})};
}
struct positions_positions_pair positions_positions_pair_clone(const struct positions_positions_pair *x) {
    struct positions_positions_pair copy = *x;
    copy.first = positions_clone(&copy.first);
    copy.second = positions_clone(&copy.second);
    return copy;
}
bool positions_positions_pair_equal(const struct positions_positions_pair *a, const struct positions_positions_pair *b) {
    return positions_equal(&a->first, &b->first) && positions_equal(&a->second, &b->second);
}
int positions_positions_pair_compare(const struct positions_positions_pair *a, const struct positions_positions_pair *b) {
    int order = positions_compare(&a->first, &b->first);
    return order ? order : positions_compare(&a->second, &b->second);
}
struct positions_positions_pair_option positions_positions_pair_option_clone(struct positions_positions_pair_option x) {
    struct positions_positions_pair_option copy = x;
    if (copy.some) copy.value = positions_positions_pair_clone(&copy.value);
    return copy;
}
bool positions_positions_pair_option_equal(struct positions_positions_pair_option a, struct positions_positions_pair_option b) {
    return a.some == b.some && (!a.some || positions_positions_pair_equal(&a.value, &b.value));
}
int positions_positions_pair_option_compare(struct positions_positions_pair_option a, struct positions_positions_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return positions_positions_pair_compare(&a.value, &b.value);
}
struct capability_record_list capability_record_list_clone(struct capability_record_list x) {
    struct capability_record_list copy = COPY(x);
    return copy;
}
bool capability_record_list_equal(struct capability_record_list a, struct capability_record_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(capability_record_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int capability_record_list_compare(struct capability_record_list a, struct capability_record_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = capability_record_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct splice_batch_list splice_batch_list_clone(struct splice_batch_list x) {
    struct splice_batch_list copy = COPY(x);
    EACH (item, copy) *item = splice_batch_clone(item);
    return copy;
}
bool splice_batch_list_equal(struct splice_batch_list a, struct splice_batch_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(splice_batch_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int splice_batch_list_compare(struct splice_batch_list a, struct splice_batch_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = splice_batch_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct journal_write_list journal_write_list_clone(struct journal_write_list x) {
    struct journal_write_list copy = COPY(x);
    return copy;
}
bool journal_write_list_equal(struct journal_write_list a, struct journal_write_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(journal_write_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int journal_write_list_compare(struct journal_write_list a, struct journal_write_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = journal_write_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_list slot_id_list_clone(struct slot_id_list x) {
    struct slot_id_list copy = COPY(x);
    return copy;
}
bool slot_id_list_equal(struct slot_id_list a, struct slot_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_list_compare(struct slot_id_list a, struct slot_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct turn_scratch turn_scratch_clone(const struct turn_scratch *x) {
    struct turn_scratch copy = *x;
#if EXACT_POSITIONS
    copy.positions = positions_positions_pair_option_clone(copy.positions);
#endif
    copy.timers = capability_record_list_clone(copy.timers);
    copy.splices = splice_batch_list_clone(copy.splices);
    copy.writes = journal_write_list_clone(copy.writes);
    copy.text_memos = slice_list_clone(copy.text_memos);
    copy.effects = u64_list_clone(copy.effects);
    copy.touched = slot_id_list_clone(copy.touched);
    copy.journal = txn_journal_clone(&copy.journal);
    return copy;
}
bool turn_scratch_equal(const struct turn_scratch *a, const struct turn_scratch *b) {
    return true
#if EXACT_POSITIONS
        && positions_positions_pair_option_equal(a->positions, b->positions)
#endif
        && slot_id_option_equal(a->document, b->document)
        && capability_record_list_equal(a->timers, b->timers)
        && splice_batch_list_equal(a->splices, b->splices)
        && journal_write_list_equal(a->writes, b->writes)
        && slice_list_equal(a->text_memos, b->text_memos)
        && u64_list_equal(a->effects, b->effects)
        && slot_id_list_equal(a->touched, b->touched)
        && txn_journal_equal(&a->journal, &b->journal);
}
int turn_scratch_compare(const struct turn_scratch *a, const struct turn_scratch *b) {
    int order = 0;
#if EXACT_POSITIONS
    if (!order) order = positions_positions_pair_option_compare(a->positions, b->positions);
#endif
    if (!order) order = slot_id_option_compare(a->document, b->document);
    if (!order) order = capability_record_list_compare(a->timers, b->timers);
    if (!order) order = splice_batch_list_compare(a->splices, b->splices);
    if (!order) order = journal_write_list_compare(a->writes, b->writes);
    if (!order) order = slice_list_compare(a->text_memos, b->text_memos);
    if (!order) order = u64_list_compare(a->effects, b->effects);
    if (!order) order = slot_id_list_compare(a->touched, b->touched);
    if (!order) order = txn_journal_compare(&a->journal, &b->journal);
    return order;
}
struct turn_scratch turn_scratch_default(void) {
    return (struct turn_scratch){.journal = txn_journal_default()};
}
struct watermark watermark_clone(const struct watermark *x) {
    return *x;
}
bool watermark_equal(const struct watermark *a, const struct watermark *b) {
    return a->previous_scope == b->previous_scope && slot_id_option_equal(a->document, b->document) && a->timers == b->timers && a->splices == b->splices && a->splice_edits == b->splice_edits && a->writes == b->writes && a->text_memos == b->text_memos && a->effects == b->effects && a->touched == b->touched && a->records == b->records && a->cells == b->cells && a->layout_rows == b->layout_rows && a->layout_preimages == b->layout_preimages;
}
int watermark_compare(const struct watermark *a, const struct watermark *b) {
    int order = (a->previous_scope > b->previous_scope) - (a->previous_scope < b->previous_scope);
    if (!order) order = slot_id_option_compare(a->document, b->document);
    if (!order) order = (a->timers > b->timers) - (a->timers < b->timers);
    if (!order) order = (a->splices > b->splices) - (a->splices < b->splices);
    if (!order) order = (a->splice_edits > b->splice_edits) - (a->splice_edits < b->splice_edits);
    if (!order) order = (a->writes > b->writes) - (a->writes < b->writes);
    if (!order) order = (a->text_memos > b->text_memos) - (a->text_memos < b->text_memos);
    if (!order) order = (a->effects > b->effects) - (a->effects < b->effects);
    if (!order) order = (a->touched > b->touched) - (a->touched < b->touched);
    if (!order) order = (a->records > b->records) - (a->records < b->records);
    if (!order) order = (a->cells > b->cells) - (a->cells < b->cells);
    if (!order) order = (a->layout_rows > b->layout_rows) - (a->layout_rows < b->layout_rows);
    return order ? order : (a->layout_preimages > b->layout_preimages) - (a->layout_preimages < b->layout_preimages);
}
struct core_fault core_fault_clone(struct core_fault x) {
    return x;
}
bool core_fault_equal(struct core_fault a, struct core_fault b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORE_FAULT_LAYOUT_REFUSED:
        return a.layout_refused == b.layout_refused;
    default:
        return true;
    }
}
int core_fault_compare(struct core_fault a, struct core_fault b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORE_FAULT_LAYOUT_REFUSED: {
        return (a.layout_refused > b.layout_refused) - (a.layout_refused < b.layout_refused);
    }
    default:
        return 0;
    }
}
struct refusal_cause refusal_cause_clone(struct refusal_cause x) {
    return x;
}
bool refusal_cause_equal(struct refusal_cause a, struct refusal_cause b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case REFUSAL_CAUSE_FAULT:
        return core_fault_equal(a.fault, b.fault);
    default:
        return true;
    }
}
int refusal_cause_compare(struct refusal_cause a, struct refusal_cause b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case REFUSAL_CAUSE_FAULT: {
        return core_fault_compare(a.fault, b.fault);
    }
    default:
        return 0;
    }
}
struct refusal_cause_option refusal_cause_option_clone(struct refusal_cause_option x) {
    return x;
}
bool refusal_cause_option_equal(struct refusal_cause_option a, struct refusal_cause_option b) {
    return a.some == b.some && (!a.some || refusal_cause_equal(a.value, b.value));
}
int refusal_cause_option_compare(struct refusal_cause_option a, struct refusal_cause_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return refusal_cause_compare(a.value, b.value);
}
struct turn_record turn_record_clone(const struct turn_record *x) {
    return *x;
}
bool turn_record_equal(const struct turn_record *a, const struct turn_record *b) {
    return journal_revision_equal(a->revision, b->revision) && capability_record_option_equal(a->completion, b->completion) && refusal_cause_option_equal(a->refusal, b->refusal);
}
int turn_record_compare(const struct turn_record *a, const struct turn_record *b) {
    int order = journal_revision_compare(a->revision, b->revision);
    if (!order) order = capability_record_option_compare(a->completion, b->completion);
    return order ? order : refusal_cause_option_compare(a->refusal, b->refusal);
}
struct journal_limits journal_limits_clone(struct journal_limits x) {
    return x;
}
bool journal_limits_equal(struct journal_limits a, struct journal_limits b) {
    return a.clock_ceiling == b.clock_ceiling && a.query_writes == b.query_writes && a.outcome_records == b.outcome_records && a.committed_effects == b.committed_effects;
}
int journal_limits_compare(struct journal_limits a, struct journal_limits b) {
    int order = (a.clock_ceiling > b.clock_ceiling) - (a.clock_ceiling < b.clock_ceiling);
    if (!order) order = (a.query_writes > b.query_writes) - (a.query_writes < b.query_writes);
    if (!order) order = (a.outcome_records > b.outcome_records) - (a.outcome_records < b.outcome_records);
    return order ? order : (a.committed_effects > b.committed_effects) - (a.committed_effects < b.committed_effects);
}
struct turn_record_list turn_record_list_clone(struct turn_record_list x) {
    struct turn_record_list copy = COPY(x);
    return copy;
}
bool turn_record_list_equal(struct turn_record_list a, struct turn_record_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(turn_record_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int turn_record_list_compare(struct turn_record_list a, struct turn_record_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = turn_record_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pre_admission_reserve pre_admission_reserve_clone(const struct pre_admission_reserve *x) {
    struct pre_admission_reserve copy = *x;
    copy.records = turn_record_list_clone(copy.records);
    return copy;
}
bool pre_admission_reserve_equal(const struct pre_admission_reserve *a, const struct pre_admission_reserve *b) {
    return journal_revision_equal(a->reserved_end, b->reserved_end) && journal_revision_equal(a->revision, b->revision) && dedup_stamp_equal(a->stamp, b->stamp) && turn_record_list_equal(a->records, b->records) && a->completed == b->completed;
}
int pre_admission_reserve_compare(const struct pre_admission_reserve *a, const struct pre_admission_reserve *b) {
    int order = journal_revision_compare(a->reserved_end, b->reserved_end);
    if (!order) order = journal_revision_compare(a->revision, b->revision);
    if (!order) order = dedup_stamp_compare(a->stamp, b->stamp);
    if (!order) order = turn_record_list_compare(a->records, b->records);
    return order ? order : (a->completed > b->completed) - (a->completed < b->completed);
}
struct keyed_scalar keyed_scalar_clone(const struct keyed_scalar *x) {
    struct keyed_scalar copy = *x;
    switch (copy.kind) {
    case KEYED_SCALAR_BYTES:
        copy.bytes = u8_list_clone(copy.bytes);
        break;
    default:
        break;
    }
    return copy;
}
bool keyed_scalar_equal(const struct keyed_scalar *a, const struct keyed_scalar *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case KEYED_SCALAR_BOOL:
        return a->bool_ == b->bool_;
    case KEYED_SCALAR_U32:
        return a->u32 == b->u32;
    case KEYED_SCALAR_I64:
        return a->i64 == b->i64;
    case KEYED_SCALAR_BYTES:
        return u8_list_equal(a->bytes, b->bytes);
    case KEYED_SCALAR_UTF8:
        return slice_equal(a->utf8, b->utf8);
    default:
        return true;
    }
}
int keyed_scalar_compare(const struct keyed_scalar *a, const struct keyed_scalar *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case KEYED_SCALAR_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case KEYED_SCALAR_U32: {
        return (a->u32 > b->u32) - (a->u32 < b->u32);
    }
    case KEYED_SCALAR_I64: {
        return (a->i64 > b->i64) - (a->i64 < b->i64);
    }
    case KEYED_SCALAR_BYTES: {
        return u8_list_compare(a->bytes, b->bytes);
    }
    case KEYED_SCALAR_UTF8: {
        return slice_compare(a->utf8, b->utf8);
    }
    default:
        return 0;
    }
}
struct receipt_base receipt_base_clone(struct receipt_base x) {
    return x;
}
bool receipt_base_equal(struct receipt_base a, struct receipt_base b) {
    return a.session == b.session && slot_id_equal(a.parent, b.parent) && a.version == b.version && a.tag == b.tag && a.schema_version == b.schema_version;
}
int receipt_base_compare(struct receipt_base a, struct receipt_base b) {
    int order = (a.session > b.session) - (a.session < b.session);
    if (!order) order = slot_id_compare(a.parent, b.parent);
    if (!order) order = (a.version > b.version) - (a.version < b.version);
    if (!order) order = (a.tag > b.tag) - (a.tag < b.tag);
    return order ? order : (a.schema_version > b.schema_version) - (a.schema_version < b.schema_version);
}
struct keyed_scalar_list keyed_scalar_list_clone(struct keyed_scalar_list x) {
    struct keyed_scalar_list copy = COPY(x);
    EACH (item, copy) *item = keyed_scalar_clone(item);
    return copy;
}
bool keyed_scalar_list_equal(struct keyed_scalar_list a, struct keyed_scalar_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyed_scalar_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int keyed_scalar_list_compare(struct keyed_scalar_list a, struct keyed_scalar_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyed_scalar_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyed_edit keyed_edit_clone(const struct keyed_edit *x) {
    struct keyed_edit copy = *x;
    switch (copy.kind) {
    case KEYED_EDIT_INSERT:
        copy.insert.fields = keyed_scalar_list_clone(copy.insert.fields);
        break;
    case KEYED_EDIT_UPDATE:
        copy.update.fields = keyed_scalar_list_clone(copy.update.fields);
        break;
    default:
        break;
    }
    return copy;
}
bool keyed_edit_equal(const struct keyed_edit *a, const struct keyed_edit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case KEYED_EDIT_INSERT:
        return a->insert.at == b->insert.at && keyed_scalar_list_equal(a->insert.fields, b->insert.fields);
    case KEYED_EDIT_UPDATE:
        return slot_id_equal(a->update.id, b->update.id) && keyed_scalar_list_equal(a->update.fields, b->update.fields);
    case KEYED_EDIT_DELETE:
        return slot_id_equal(a->delete, b->delete);
    case KEYED_EDIT_MOVE:
        return slot_id_equal(a->move.id, b->move.id) && a->move.dest_after_removal == b->move.dest_after_removal;
    case KEYED_EDIT_MOVE_BEFORE:
        return slot_id_equal(a->move_before.id, b->move_before.id) && slot_id_option_equal(a->move_before.anchor, b->move_before.anchor);
    default:
        return true;
    }
}
int keyed_edit_compare(const struct keyed_edit *a, const struct keyed_edit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case KEYED_EDIT_INSERT: {
        int order = (a->insert.at > b->insert.at) - (a->insert.at < b->insert.at);
        return order ? order : keyed_scalar_list_compare(a->insert.fields, b->insert.fields);
    }
    case KEYED_EDIT_UPDATE: {
        int order = slot_id_compare(a->update.id, b->update.id);
        return order ? order : keyed_scalar_list_compare(a->update.fields, b->update.fields);
    }
    case KEYED_EDIT_DELETE: {
        return slot_id_compare(a->delete, b->delete);
    }
    case KEYED_EDIT_MOVE: {
        int order = slot_id_compare(a->move.id, b->move.id);
        return order ? order : (a->move.dest_after_removal > b->move.dest_after_removal) - (a->move.dest_after_removal < b->move.dest_after_removal);
    }
    case KEYED_EDIT_MOVE_BEFORE: {
        int order = slot_id_compare(a->move_before.id, b->move_before.id);
        return order ? order : slot_id_option_compare(a->move_before.anchor, b->move_before.anchor);
    }
    default:
        return 0;
    }
}
struct keyed_edit_list keyed_edit_list_clone(struct keyed_edit_list x) {
    struct keyed_edit_list copy = COPY(x);
    EACH (item, copy) *item = keyed_edit_clone(item);
    return copy;
}
bool keyed_edit_list_equal(struct keyed_edit_list a, struct keyed_edit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyed_edit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int keyed_edit_list_compare(struct keyed_edit_list a, struct keyed_edit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyed_edit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyed_receipt keyed_receipt_clone(const struct keyed_receipt *x) {
    struct keyed_receipt copy = *x;
    copy.edits = keyed_edit_list_clone(copy.edits);
    return copy;
}
bool keyed_receipt_equal(const struct keyed_receipt *a, const struct keyed_receipt *b) {
    return receipt_base_equal(a->base, b->base) && keyed_edit_list_equal(a->edits, b->edits);
}
int keyed_receipt_compare(const struct keyed_receipt *a, const struct keyed_receipt *b) {
    int order = receipt_base_compare(a->base, b->base);
    return order ? order : keyed_edit_list_compare(a->edits, b->edits);
}
struct row_schema row_schema_clone(struct row_schema x) {
    struct row_schema copy = x;
    copy.desc = type_desc_clone(copy.desc);
    return copy;
}
bool row_schema_equal(struct row_schema a, struct row_schema b) {
    return type_desc_equal(a.desc, b.desc) && a.key_field == b.key_field;
}
int row_schema_compare(struct row_schema a, struct row_schema b) {
    int order = type_desc_compare(a.desc, b.desc);
    return order ? order : (a.key_field > b.key_field) - (a.key_field < b.key_field);
}
struct row_binding row_binding_clone(struct row_binding x) {
    return x;
}
bool row_binding_equal(struct row_binding a, struct row_binding b) {
    return a.text_field == b.text_field && a.named_text == b.named_text && u8_option_equal(a.declared_kind, b.declared_kind) && a.render_with_position == b.render_with_position;
}
int row_binding_compare(struct row_binding a, struct row_binding b) {
    int order = (a.text_field > b.text_field) - (a.text_field < b.text_field);
    if (!order) order = (a.named_text > b.named_text) - (a.named_text < b.named_text);
    if (!order) order = u8_option_compare(a.declared_kind, b.declared_kind);
    return order ? order : 0;
}
struct keyed_scalar_x7_box_option keyed_scalar_x7_box_option_clone(struct keyed_scalar_x7_box_option x) {
    struct keyed_scalar_x7_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(keyed_scalar_x7_clone(copy.value)) : nullptr;
    return copy;
}
bool keyed_scalar_x7_box_option_equal(struct keyed_scalar_x7_box_option a, struct keyed_scalar_x7_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && keyed_scalar_x7_equal(a.value, b.value))));
}
int keyed_scalar_x7_box_option_compare(struct keyed_scalar_x7_box_option a, struct keyed_scalar_x7_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : keyed_scalar_x7_compare(a.value, b.value));
}
struct declared_row declared_row_clone(const struct declared_row *x) {
    struct declared_row copy = *x;
    copy.key = keyed_scalar_clone(&copy.key);
    copy.expanded = keyed_scalar_x7_box_option_clone(copy.expanded);
    return copy;
}
bool declared_row_equal(const struct declared_row *a, const struct declared_row *b) {
    return keyed_scalar_equal(&a->key, &b->key) && scene_delta_text_option_equal(a->text, b->text) && slice_option_equal(a->test_id, b->test_id) && a->declaration == b->declaration && a->kind == b->kind && a->flags == b->flags && keyed_scalar_x7_box_option_equal(a->expanded, b->expanded);
}
int declared_row_compare(const struct declared_row *a, const struct declared_row *b) {
    int order = keyed_scalar_compare(&a->key, &b->key);
    if (!order) order = scene_delta_text_option_compare(a->text, b->text);
    if (!order) order = slice_option_compare(a->test_id, b->test_id);
    if (!order) order = (a->declaration > b->declaration) - (a->declaration < b->declaration);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    return order ? order : keyed_scalar_x7_box_option_compare(a->expanded, b->expanded);
}
struct row_fields row_fields_clone(const struct row_fields *x) {
    struct row_fields copy = *x;
    switch (copy.kind) {
    case ROW_FIELDS_DECLARED:
        copy.declared = SHARE(copy.declared);
        break;
    case ROW_FIELDS_GENERIC:
        copy.generic = keyed_scalar_list_clone(copy.generic);
        break;
    default:
        break;
    }
    return copy;
}
bool row_fields_equal(const struct row_fields *a, const struct row_fields *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROW_FIELDS_DECLARED:
        return (a->declared == b->declared || (a->declared && b->declared && declared_row_equal(a->declared, b->declared)));
    case ROW_FIELDS_GENERIC:
        return keyed_scalar_list_equal(a->generic, b->generic);
    default:
        return true;
    }
}
int row_fields_compare(const struct row_fields *a, const struct row_fields *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROW_FIELDS_DECLARED: {
        return (!a->declared || !b->declared ? !!a->declared - !!b->declared : declared_row_compare(a->declared, b->declared));
    }
    case ROW_FIELDS_GENERIC: {
        return keyed_scalar_list_compare(a->generic, b->generic);
    }
    default:
        return 0;
    }
}
struct keyed_row keyed_row_clone(const struct keyed_row *x) {
    struct keyed_row copy = *x;
    copy.fields = row_fields_clone(&copy.fields);
    return copy;
}
bool keyed_row_equal(const struct keyed_row *a, const struct keyed_row *b) {
    return row_fields_equal(&a->fields, &b->fields) && a->local_count == b->local_count && a->position == b->position;
}
int keyed_row_compare(const struct keyed_row *a, const struct keyed_row *b) {
    int order = row_fields_compare(&a->fields, &b->fields);
    if (!order) order = (a->local_count > b->local_count) - (a->local_count < b->local_count);
    return order ? order : (a->position > b->position) - (a->position < b->position);
}
struct keyed_rows keyed_rows_clone(const struct keyed_rows *x) {
    struct keyed_rows copy = *x;
    switch (copy.kind) {
    case KEYED_ROWS_SMALL:
        copy.small = SHARE(copy.small);
        break;
    case KEYED_ROWS_LARGE:
        copy.large = directory_directory_keyed_row_clone(&copy.large);
        break;
    default:
        break;
    }
    return copy;
}
bool keyed_rows_equal(const struct keyed_rows *a, const struct keyed_rows *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case KEYED_ROWS_SMALL:
        return (a->small == b->small || (a->small && b->small && u64_keyed_row_pair_list_equal((*a->small), (*b->small))));
    case KEYED_ROWS_LARGE:
        return directory_directory_keyed_row_equal(&a->large, &b->large);
    default:
        return true;
    }
}
int keyed_rows_compare(const struct keyed_rows *a, const struct keyed_rows *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case KEYED_ROWS_SMALL: {
        return (!a->small || !b->small ? !!a->small - !!b->small : u64_keyed_row_pair_list_compare((*a->small), (*b->small)));
    }
    case KEYED_ROWS_LARGE: {
        return directory_directory_keyed_row_compare(&a->large, &b->large);
    }
    default:
        return 0;
    }
}
struct slot_id_u32_pair slot_id_u32_pair_clone(struct slot_id_u32_pair x) {
    return x;
}
bool slot_id_u32_pair_equal(struct slot_id_u32_pair a, struct slot_id_u32_pair b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second;
}
int slot_id_u32_pair_compare(struct slot_id_u32_pair a, struct slot_id_u32_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slot_id_u32_pair_list slot_id_u32_pair_list_clone(struct slot_id_u32_pair_list x) {
    struct slot_id_u32_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_u32_pair_list_equal(struct slot_id_u32_pair_list a, struct slot_id_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_u32_pair_list_compare(struct slot_id_u32_pair_list a, struct slot_id_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct small small_clone(const struct small *x) {
    struct small copy = *x;
    switch (copy.kind) {
    case SMALL_SLICE:
        copy.slice.first = slot_id_u32_pair_list_clone(copy.slice.first);
        break;
    default:
        break;
    }
    return copy;
}
bool small_equal(const struct small *a, const struct small *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SMALL_ONE:
        return slot_id_u32_pair_equal(a->one, b->one);
    case SMALL_SLICE:
        return slot_id_u32_pair_list_equal(a->slice.first, b->slice.first) && a->slice.second == b->slice.second;
    default:
        return true;
    }
}
int small_compare(const struct small *a, const struct small *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SMALL_ONE: {
        return slot_id_u32_pair_compare(a->one, b->one);
    }
    case SMALL_SLICE: {
        int order = slot_id_u32_pair_list_compare(a->slice.first, b->slice.first);
        return order ? order : (a->slice.second > b->slice.second) - (a->slice.second < b->slice.second);
    }
    default:
        return 0;
    }
}
struct order_tree_repr order_tree_repr_clone(const struct order_tree_repr *x) {
    struct order_tree_repr copy = *x;
    switch (copy.kind) {
    case ORDER_TREE_REPR_SMALL:
        copy.small.first = small_clone(&copy.small.first);
        break;
    case ORDER_TREE_REPR_TREE:
        copy.tree = copy.tree ? BOX(b_tree_x1_clone(copy.tree)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool order_tree_repr_equal(const struct order_tree_repr *a, const struct order_tree_repr *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ORDER_TREE_REPR_SMALL:
        return small_equal(&a->small.first, &b->small.first) && order_pool_equal(&a->small.second, &b->small.second);
    case ORDER_TREE_REPR_TREE:
        return (a->tree == b->tree || (a->tree && b->tree && b_tree_x1_equal(a->tree, b->tree)));
    default:
        return true;
    }
}
int order_tree_repr_compare(const struct order_tree_repr *a, const struct order_tree_repr *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ORDER_TREE_REPR_SMALL: {
        int order = small_compare(&a->small.first, &b->small.first);
        return order ? order : order_pool_compare(&a->small.second, &b->small.second);
    }
    case ORDER_TREE_REPR_TREE: {
        return (!a->tree || !b->tree ? !!a->tree - !!b->tree : b_tree_x1_compare(a->tree, b->tree));
    }
    default:
        return 0;
    }
}
struct counted_order_tree counted_order_tree_clone(const struct counted_order_tree *x) {
    struct counted_order_tree copy = *x;
    copy.repr = order_tree_repr_clone(&copy.repr);
    return copy;
}
bool counted_order_tree_equal(const struct counted_order_tree *a, const struct counted_order_tree *b) {
    return order_tree_repr_equal(&a->repr, &b->repr);
}
int counted_order_tree_compare(const struct counted_order_tree *a, const struct counted_order_tree *b) {
    return order_tree_repr_compare(&a->repr, &b->repr);
}
struct keyed_collection keyed_collection_clone(const struct keyed_collection *x) {
    struct keyed_collection copy = *x;
    copy.schema = row_schema_clone(copy.schema);
    copy.order = counted_order_tree_clone(&copy.order);
    copy.keys = copy.keys ? BOX(keyed_index_clone(copy.keys)) : nullptr;
    copy.rows = keyed_rows_clone(&copy.rows);
    return copy;
}
bool keyed_collection_equal(const struct keyed_collection *a, const struct keyed_collection *b) {
    return receipt_base_equal(a->base, b->base) && row_schema_equal(a->schema, b->schema) && row_binding_equal(a->binding, b->binding) && counted_order_tree_equal(&a->order, &b->order) && (a->keys == b->keys || (a->keys && b->keys && keyed_index_equal(a->keys, b->keys))) && keyed_rows_equal(&a->rows, &b->rows);
}
int keyed_collection_compare(const struct keyed_collection *a, const struct keyed_collection *b) {
    int order = receipt_base_compare(a->base, b->base);
    if (!order) order = row_schema_compare(a->schema, b->schema);
    if (!order) order = row_binding_compare(a->binding, b->binding);
    if (!order) order = counted_order_tree_compare(&a->order, &b->order);
    if (!order) order = (!a->keys || !b->keys ? !!a->keys - !!b->keys : keyed_index_compare(a->keys, b->keys));
    return order ? order : keyed_rows_compare(&a->rows, &b->rows);
}
struct insert_point insert_point_clone(const struct insert_point *x) {
    return *x;
}
bool insert_point_equal(const struct insert_point *a, const struct insert_point *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case INSERT_POINT_BEFORE:
        return slot_id_equal(a->before, b->before);
    case INSERT_POINT_NEXT:
        return a->next.at == b->next.at && slot_id_option_equal(a->next.following, b->next.following);
    default:
        return true;
    }
}
int insert_point_compare(const struct insert_point *a, const struct insert_point *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case INSERT_POINT_BEFORE: {
        return slot_id_compare(a->before, b->before);
    }
    case INSERT_POINT_NEXT: {
        int order = (a->next.at > b->next.at) - (a->next.at < b->next.at);
        return order ? order : slot_id_option_compare(a->next.following, b->next.following);
    }
    default:
        return 0;
    }
}
struct keyed_collection_shared_x16 keyed_collection_shared_x16_clone(const struct keyed_collection_shared_x16 *x) {
    struct keyed_collection_shared_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = SHARE(copy.at[i]);
    return copy;
}
bool keyed_collection_shared_x16_equal(const struct keyed_collection_shared_x16 *a, const struct keyed_collection_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && keyed_collection_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int keyed_collection_shared_x16_compare(const struct keyed_collection_shared_x16 *a, const struct keyed_collection_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : keyed_collection_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct collection_group collection_group_clone(const struct collection_group *x) {
    struct collection_group copy = *x;
    switch (copy.kind) {
    case COLLECTION_GROUP_ONE:
        copy.one = keyed_collection_clone(&copy.one);
        break;
    case COLLECTION_GROUP_MANY:
        copy.many = keyed_collection_shared_x16_clone(&copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool collection_group_equal(const struct collection_group *a, const struct collection_group *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COLLECTION_GROUP_ONE:
        return keyed_collection_equal(&a->one, &b->one);
    case COLLECTION_GROUP_MANY:
        return keyed_collection_shared_x16_equal(&a->many, &b->many);
    default:
        return true;
    }
}
int collection_group_compare(const struct collection_group *a, const struct collection_group *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COLLECTION_GROUP_ONE: {
        return keyed_collection_compare(&a->one, &b->one);
    }
    case COLLECTION_GROUP_MANY: {
        return keyed_collection_shared_x16_compare(&a->many, &b->many);
    }
    default:
        return 0;
    }
}
bool instances_context_plan_value_equal(const struct instances_context_plan_value *a, const struct instances_context_plan_value *b) {
    return (a->value == b->value || (a->value && b->value && instances_frame_plan_value_equal(a->value, b->value)));
}
int instances_context_plan_value_compare(const struct instances_context_plan_value *a, const struct instances_context_plan_value *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : instances_frame_plan_value_compare(a->value, b->value));
}
struct local_plan_value local_plan_value_clone(const struct local_plan_value *x) {
    struct local_plan_value copy = *x;
    copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool local_plan_value_equal(const struct local_plan_value *a, const struct local_plan_value *b) {
    return plan_value_equal(&a->value, &b->value) && a->rendered == b->rendered;
}
int local_plan_value_compare(const struct local_plan_value *a, const struct local_plan_value *b) {
    int order = plan_value_compare(&a->value, &b->value);
    return order ? order : (a->rendered > b->rendered) - (a->rendered < b->rendered);
}
struct u32_local_plan_value_shared_pair_list u32_local_plan_value_shared_pair_list_clone(struct u32_local_plan_value_shared_pair_list x) {
    struct u32_local_plan_value_shared_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_local_plan_value_shared_pair_clone((*item));
    return copy;
}
bool u32_local_plan_value_shared_pair_list_equal(struct u32_local_plan_value_shared_pair_list a, struct u32_local_plan_value_shared_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_local_plan_value_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_local_plan_value_shared_pair_list_compare(struct u32_local_plan_value_shared_pair_list a, struct u32_local_plan_value_shared_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_local_plan_value_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_local_plan_value_shared_pair_list_option u32_local_plan_value_shared_pair_list_option_clone(struct u32_local_plan_value_shared_pair_list_option x) {
    struct u32_local_plan_value_shared_pair_list_option copy = x;
    if (copy.some) copy.value = u32_local_plan_value_shared_pair_list_clone(copy.value);
    return copy;
}
bool u32_local_plan_value_shared_pair_list_option_equal(struct u32_local_plan_value_shared_pair_list_option a, struct u32_local_plan_value_shared_pair_list_option b) {
    return a.some == b.some && (!a.some || u32_local_plan_value_shared_pair_list_equal(a.value, b.value));
}
int u32_local_plan_value_shared_pair_list_option_compare(struct u32_local_plan_value_shared_pair_list_option a, struct u32_local_plan_value_shared_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_local_plan_value_shared_pair_list_compare(a.value, b.value);
}
struct instances_frame_plan_value instances_frame_plan_value_clone(const struct instances_frame_plan_value *x) {
    struct instances_frame_plan_value copy = *x;
    copy.outer = instances_context_plan_value_clone(&copy.outer);
    copy.value = plan_value_option_clone(copy.value);
    copy.locals = u32_local_plan_value_shared_pair_list_option_clone(copy.locals);
    copy.component_use = u32_u32_plan_value_list_triple_option_clone(copy.component_use);
    return copy;
}
bool instances_frame_plan_value_equal(const struct instances_frame_plan_value *a, const struct instances_frame_plan_value *b) {
    return u32_option_equal(a->region, b->region) && instances_context_plan_value_equal(&a->outer, &b->outer) && slice_option_equal(a->address, b->address) && plan_value_option_equal(a->value, b->value) && size_option_equal(a->index, b->index) && u32_local_plan_value_shared_pair_list_option_equal(a->locals, b->locals) && u32_u32_plan_value_list_triple_option_equal(a->component_use, b->component_use) && a->prop_end == b->prop_end;
}
int instances_frame_plan_value_compare(const struct instances_frame_plan_value *a, const struct instances_frame_plan_value *b) {
    int order = u32_option_compare(a->region, b->region);
    if (!order) order = instances_context_plan_value_compare(&a->outer, &b->outer);
    if (!order) order = slice_option_compare(a->address, b->address);
    if (!order) order = plan_value_option_compare(a->value, b->value);
    if (!order) order = size_option_compare(a->index, b->index);
    if (!order) order = u32_local_plan_value_shared_pair_list_option_compare(a->locals, b->locals);
    if (!order) order = u32_u32_plan_value_list_triple_option_compare(a->component_use, b->component_use);
    return order ? order : (a->prop_end > b->prop_end) - (a->prop_end < b->prop_end);
}
bool ordered_ordered_slice_instances_frame_plan_value_shared_equal(const struct ordered_ordered_slice_instances_frame_plan_value_shared *a, const struct ordered_ordered_slice_instances_frame_plan_value_shared *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_slice_instances_frame_plan_value_shared_compare(const struct ordered_ordered_slice_instances_frame_plan_value_shared *a, const struct ordered_ordered_slice_instances_frame_plan_value_shared *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
bool ordered_ordered_slice_u32_instances_context_plan_value_pair_equal(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *a, const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_slice_u32_instances_context_plan_value_pair_compare(const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *a, const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
bool instances_instances_plan_value_equal(const struct instances_instances_plan_value *a, const struct instances_instances_plan_value *b) {
    return directory_directory_properties_field_plan_value_option_pair_list_equal(&a->fields, &b->fields) && ordered_ordered_slice_instances_frame_plan_value_shared_equal(&a->frames, &b->frames) && ordered_ordered_slice_u32_instances_context_plan_value_pair_equal(&a->sites, &b->sites);
}
int instances_instances_plan_value_compare(const struct instances_instances_plan_value *a, const struct instances_instances_plan_value *b) {
    int order = directory_directory_properties_field_plan_value_option_pair_list_compare(&a->fields, &b->fields);
    if (!order) order = ordered_ordered_slice_instances_frame_plan_value_shared_compare(&a->frames, &b->frames);
    return order ? order : ordered_ordered_slice_u32_instances_context_plan_value_pair_compare(&a->sites, &b->sites);
}
struct old_entry old_entry_clone(const struct old_entry *x) {
    return *x;
}
bool old_entry_equal(const struct old_entry *a, const struct old_entry *b) {
    return slice_equal(a->key, b->key) && a->index == b->index && slot_id_equal(a->id, b->id) && (a->row == b->row || (a->row && b->row && keyed_row_equal(a->row, b->row))) && a->claimed == b->claimed;
}
int old_entry_compare(const struct old_entry *a, const struct old_entry *b) {
    int order = slice_compare(a->key, b->key);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = slot_id_compare(a->id, b->id);
    if (!order) order = (!a->row || !b->row ? !!a->row - !!b->row : keyed_row_compare(a->row, b->row));
    return order ? order : (a->claimed > b->claimed) - (a->claimed < b->claimed);
}
struct schedule_interval_u32 schedule_interval_u32_clone(struct schedule_interval_u32 x) {
    return x;
}
bool schedule_interval_u32_equal(struct schedule_interval_u32 a, struct schedule_interval_u32 b) {
    return a.parent == b.parent && a.first == b.first && a.last == b.last;
}
int schedule_interval_u32_compare(struct schedule_interval_u32 a, struct schedule_interval_u32 b) {
    int order = (a.parent > b.parent) - (a.parent < b.parent);
    if (!order) order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.last > b.last) - (a.last < b.last);
}
struct schedule_group schedule_group_clone(struct schedule_group x) {
    return x;
}
bool schedule_group_equal(struct schedule_group a, struct schedule_group b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCHEDULE_GROUP_NODE:
        return a.node == b.node;
    case SCHEDULE_GROUP_ARM:
        return a.arm == b.arm;
    default:
        return true;
    }
}
int schedule_group_compare(struct schedule_group a, struct schedule_group b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCHEDULE_GROUP_NODE: {
        return (a.node > b.node) - (a.node < b.node);
    }
    case SCHEDULE_GROUP_ARM: {
        return (a.arm > b.arm) - (a.arm < b.arm);
    }
    default:
        return 0;
    }
}
struct schedule_site schedule_site_clone(struct schedule_site x) {
    return x;
}
bool schedule_site_equal(struct schedule_site a, struct schedule_site b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCHEDULE_SITE_BRANCH:
        return a.branch == b.branch;
    case SCHEDULE_SITE_USE:
        return a.use == b.use;
    case SCHEDULE_SITE_SLOT:
        return a.slot == b.slot;
    case SCHEDULE_SITE_NODE:
        return a.node == b.node;
    default:
        return true;
    }
}
int schedule_site_compare(struct schedule_site a, struct schedule_site b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCHEDULE_SITE_BRANCH: {
        return (a.branch > b.branch) - (a.branch < b.branch);
    }
    case SCHEDULE_SITE_USE: {
        return (a.use > b.use) - (a.use < b.use);
    }
    case SCHEDULE_SITE_SLOT: {
        return (a.slot > b.slot) - (a.slot < b.slot);
    }
    case SCHEDULE_SITE_NODE: {
        return (a.node > b.node) - (a.node < b.node);
    }
    default:
        return 0;
    }
}
struct core_schedule_place core_schedule_place_clone(struct core_schedule_place x) {
    return x;
}
bool core_schedule_place_equal(struct core_schedule_place a, struct core_schedule_place b) {
    return u32_option_equal(a.arm, b.arm) && u32_option_equal(a.parent, b.parent) && a.order == b.order;
}
int core_schedule_place_compare(struct core_schedule_place a, struct core_schedule_place b) {
    int order = u32_option_compare(a.arm, b.arm);
    if (!order) order = u32_option_compare(a.parent, b.parent);
    return order ? order : (a.order > b.order) - (a.order < b.order);
}
struct packed_site packed_site_clone(struct packed_site x) {
    return x;
}
bool packed_site_equal(struct packed_site a, struct packed_site b) {
    return a.value == b.value;
}
int packed_site_compare(struct packed_site a, struct packed_site b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct packed_site_list packed_site_list_clone(struct packed_site_list x) {
    struct packed_site_list copy = COPY(x);
    return copy;
}
bool packed_site_list_equal(struct packed_site_list a, struct packed_site_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(packed_site_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int packed_site_list_compare(struct packed_site_list a, struct packed_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = packed_site_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct topology topology_clone(const struct topology *x) {
    struct topology copy = *x;
    copy.offsets = u32_list_clone(copy.offsets);
    copy.sites = packed_site_list_clone(copy.sites);
    return copy;
}
bool topology_equal(const struct topology *a, const struct topology *b) {
    return u32_list_equal(a->offsets, b->offsets) && a->node_count == b->node_count && packed_site_list_equal(a->sites, b->sites) && schedule_group_equal(a->root, b->root);
}
int topology_compare(const struct topology *a, const struct topology *b) {
    int order = u32_list_compare(a->offsets, b->offsets);
    if (!order) order = (a->node_count > b->node_count) - (a->node_count < b->node_count);
    if (!order) order = packed_site_list_compare(a->sites, b->sites);
    return order ? order : schedule_group_compare(a->root, b->root);
}
struct siblings_part_plan_value_list siblings_part_plan_value_list_clone(struct siblings_part_plan_value_list x) {
    struct siblings_part_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = siblings_part_plan_value_clone(item);
    return copy;
}
bool siblings_part_plan_value_list_equal(struct siblings_part_plan_value_list a, struct siblings_part_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(siblings_part_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int siblings_part_plan_value_list_compare(struct siblings_part_plan_value_list a, struct siblings_part_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = siblings_part_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct siblings_subscriptions_plan_value siblings_subscriptions_plan_value_clone(const struct siblings_subscriptions_plan_value *x) {
    struct siblings_subscriptions_plan_value copy = *x;
    copy.cells = copy.cells ? BOX(size_set_clone(*copy.cells)) : nullptr;
    copy.parts = siblings_part_plan_value_list_clone(copy.parts);
    return copy;
}
bool siblings_subscriptions_plan_value_equal(const struct siblings_subscriptions_plan_value *a, const struct siblings_subscriptions_plan_value *b) {
    return (a->cells == b->cells || (a->cells && b->cells && size_set_equal((*a->cells), (*b->cells)))) && siblings_part_plan_value_list_equal(a->parts, b->parts);
}
int siblings_subscriptions_plan_value_compare(const struct siblings_subscriptions_plan_value *a, const struct siblings_subscriptions_plan_value *b) {
    int order = (!a->cells || !b->cells ? !!a->cells - !!b->cells : size_set_compare((*a->cells), (*b->cells)));
    return order ? order : siblings_part_plan_value_list_compare(a->parts, b->parts);
}
struct siblings_leaves_plan_value siblings_leaves_plan_value_clone(const struct siblings_leaves_plan_value *x) {
    struct siblings_leaves_plan_value copy = *x;
    copy.items = plan_value_clone(&copy.items);
    return copy;
}
bool siblings_leaves_plan_value_equal(const struct siblings_leaves_plan_value *a, const struct siblings_leaves_plan_value *b) {
    return slice_equal(a->path, b->path) && plan_value_equal(&a->items, &b->items) && a->fixed == b->fixed;
}
int siblings_leaves_plan_value_compare(const struct siblings_leaves_plan_value *a, const struct siblings_leaves_plan_value *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = plan_value_compare(&a->items, &b->items);
    return order ? order : (a->fixed > b->fixed) - (a->fixed < b->fixed);
}
struct size_properties_field_pair_list size_properties_field_pair_list_clone(struct size_properties_field_pair_list x) {
    struct size_properties_field_pair_list copy = COPY(x);
    return copy;
}
bool size_properties_field_pair_list_equal(struct size_properties_field_pair_list a, struct size_properties_field_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_properties_field_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_properties_field_pair_list_compare(struct size_properties_field_pair_list a, struct size_properties_field_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_properties_field_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_list_option slot_id_list_option_clone(struct slot_id_list_option x) {
    struct slot_id_list_option copy = x;
    if (copy.some) copy.value = slot_id_list_clone(copy.value);
    return copy;
}
bool slot_id_list_option_equal(struct slot_id_list_option a, struct slot_id_list_option b) {
    return a.some == b.some && (!a.some || slot_id_list_equal(a.value, b.value));
}
int slot_id_list_option_compare(struct slot_id_list_option a, struct slot_id_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_list_compare(a.value, b.value);
}
struct refreshed_plan_value refreshed_plan_value_clone(const struct refreshed_plan_value *x) {
    struct refreshed_plan_value copy = *x;
    copy.fields = size_properties_field_pair_list_clone(copy.fields);
    copy.values = plan_value_list_clone(copy.values);
    copy.slots = slot_id_list_option_clone(copy.slots);
    return copy;
}
bool refreshed_plan_value_equal(const struct refreshed_plan_value *a, const struct refreshed_plan_value *b) {
    return size_properties_field_pair_list_equal(a->fields, b->fields) && plan_value_list_equal(a->values, b->values) && slot_id_list_option_equal(a->slots, b->slots);
}
int refreshed_plan_value_compare(const struct refreshed_plan_value *a, const struct refreshed_plan_value *b) {
    int order = size_properties_field_pair_list_compare(a->fields, b->fields);
    if (!order) order = plan_value_list_compare(a->values, b->values);
    return order ? order : slot_id_list_option_compare(a->slots, b->slots);
}
struct slice_refreshed_plan_value_pair_list slice_refreshed_plan_value_pair_list_clone(struct slice_refreshed_plan_value_pair_list x) {
    struct slice_refreshed_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_refreshed_plan_value_pair_clone(item);
    return copy;
}
bool slice_refreshed_plan_value_pair_list_equal(struct slice_refreshed_plan_value_pair_list a, struct slice_refreshed_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_refreshed_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_refreshed_plan_value_pair_list_compare(struct slice_refreshed_plan_value_pair_list a, struct slice_refreshed_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_refreshed_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct siblings_frame_plan_value_list siblings_frame_plan_value_list_clone(struct siblings_frame_plan_value_list x) {
    struct siblings_frame_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = siblings_frame_plan_value_clone(item);
    return copy;
}
bool siblings_frame_plan_value_list_equal(struct siblings_frame_plan_value_list a, struct siblings_frame_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(siblings_frame_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int siblings_frame_plan_value_list_compare(struct siblings_frame_plan_value_list a, struct siblings_frame_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = siblings_frame_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct siblings_plan_value siblings_plan_value_clone(const struct siblings_plan_value *x) {
    struct siblings_plan_value copy = *x;
    copy.parts = siblings_part_plan_value_list_clone(copy.parts);
    copy.refreshed = slice_refreshed_plan_value_pair_list_clone(copy.refreshed);
    copy.stack = siblings_frame_plan_value_list_clone(copy.stack);
    copy.changed = size_set_clone(copy.changed);
    copy.writes = slice_list_clone(copy.writes);
    return copy;
}
bool siblings_plan_value_equal(const struct siblings_plan_value *a, const struct siblings_plan_value *b) {
    return siblings_part_plan_value_list_equal(a->parts, b->parts) && slice_refreshed_plan_value_pair_list_equal(a->refreshed, b->refreshed) && siblings_frame_plan_value_list_equal(a->stack, b->stack) && size_set_equal(a->changed, b->changed) && slice_list_equal(a->writes, b->writes) && a->disabled == b->disabled && a->reused == b->reused;
}
int siblings_plan_value_compare(const struct siblings_plan_value *a, const struct siblings_plan_value *b) {
    int order = siblings_part_plan_value_list_compare(a->parts, b->parts);
    if (!order) order = slice_refreshed_plan_value_pair_list_compare(a->refreshed, b->refreshed);
    if (!order) order = siblings_frame_plan_value_list_compare(a->stack, b->stack);
    if (!order) order = size_set_compare(a->changed, b->changed);
    if (!order) order = slice_list_compare(a->writes, b->writes);
    if (!order) order = (a->disabled > b->disabled) - (a->disabled < b->disabled);
    return order ? order : (a->reused > b->reused) - (a->reused < b->reused);
}
struct siblings_frame_plan_value siblings_frame_plan_value_clone(const struct siblings_frame_plan_value *x) {
    struct siblings_frame_plan_value copy = *x;
    copy.parents = siblings_part_plan_value_list_clone(copy.parents);
    copy.earlier = size_set_clone(copy.earlier);
    return copy;
}
bool siblings_frame_plan_value_equal(const struct siblings_frame_plan_value *a, const struct siblings_frame_plan_value *b) {
    return siblings_part_plan_value_list_equal(a->parents, b->parents) && size_set_equal(a->earlier, b->earlier) && a->prior_reuse == b->prior_reuse && size_size_size_triple_equal(a->start, b->start) && a->volatile_ == b->volatile_;
}
int siblings_frame_plan_value_compare(const struct siblings_frame_plan_value *a, const struct siblings_frame_plan_value *b) {
    int order = siblings_part_plan_value_list_compare(a->parents, b->parents);
    if (!order) order = size_set_compare(a->earlier, b->earlier);
    if (!order) order = (a->prior_reuse > b->prior_reuse) - (a->prior_reuse < b->prior_reuse);
    if (!order) order = size_size_size_triple_compare(a->start, b->start);
    return order ? order : (a->volatile_ > b->volatile_) - (a->volatile_ < b->volatile_);
}
struct siblings_part_plan_value_list_option siblings_part_plan_value_list_option_clone(struct siblings_part_plan_value_list_option x) {
    struct siblings_part_plan_value_list_option copy = x;
    if (copy.some) copy.value = siblings_part_plan_value_list_clone(copy.value);
    return copy;
}
bool siblings_part_plan_value_list_option_equal(struct siblings_part_plan_value_list_option a, struct siblings_part_plan_value_list_option b) {
    return a.some == b.some && (!a.some || siblings_part_plan_value_list_equal(a.value, b.value));
}
int siblings_part_plan_value_list_option_compare(struct siblings_part_plan_value_list_option a, struct siblings_part_plan_value_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return siblings_part_plan_value_list_compare(a.value, b.value);
}
struct siblings_part_plan_value siblings_part_plan_value_clone(const struct siblings_part_plan_value *x) {
    struct siblings_part_plan_value copy = *x;
    copy.item = plan_value_option_clone(copy.item);
    copy.reads = SHARE(copy.reads);
    copy.children = siblings_part_plan_value_list_option_clone(copy.children);
    copy.leaves = SHARE(copy.leaves);
    return copy;
}
bool siblings_part_plan_value_equal(const struct siblings_part_plan_value *a, const struct siblings_part_plan_value *b) {
    return plan_value_option_equal(a->item, b->item) && a->first_else == b->first_else && slice_equal(a->path, b->path) && (a->reads == b->reads || (a->reads && b->reads && size_set_equal((*a->reads), (*b->reads)))) && siblings_part_plan_value_list_option_equal(a->children, b->children) && (a->leaves == b->leaves || (a->leaves && b->leaves && siblings_leaves_plan_value_equal(a->leaves, b->leaves))) && a->bytes == b->bytes && a->outer == b->outer && a->rows == b->rows && a->old_rows == b->old_rows && a->reuse == b->reuse && a->partial == b->partial && a->volatile_ == b->volatile_;
}
int siblings_part_plan_value_compare(const struct siblings_part_plan_value *a, const struct siblings_part_plan_value *b) {
    int order = plan_value_option_compare(a->item, b->item);
    if (!order) order = (a->first_else > b->first_else) - (a->first_else < b->first_else);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = (!a->reads || !b->reads ? !!a->reads - !!b->reads : size_set_compare((*a->reads), (*b->reads)));
    if (!order) order = siblings_part_plan_value_list_option_compare(a->children, b->children);
    if (!order) order = (!a->leaves || !b->leaves ? !!a->leaves - !!b->leaves : siblings_leaves_plan_value_compare(a->leaves, b->leaves));
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (a->outer > b->outer) - (a->outer < b->outer);
    if (!order) order = (a->rows > b->rows) - (a->rows < b->rows);
    if (!order) order = (a->old_rows > b->old_rows) - (a->old_rows < b->old_rows);
    if (!order) order = (a->reuse > b->reuse) - (a->reuse < b->reuse);
    if (!order) order = (a->partial > b->partial) - (a->partial < b->partial);
    return order ? order : (a->volatile_ > b->volatile_) - (a->volatile_ < b->volatile_);
}
struct siblings_replaced siblings_replaced_clone(const struct siblings_replaced *x) {
    struct siblings_replaced copy = *x;
    copy.paths = slice_list_clone(copy.paths);
    copy.fields = slot_id_list_clone(copy.fields);
    return copy;
}
bool siblings_replaced_equal(const struct siblings_replaced *a, const struct siblings_replaced *b) {
    return slice_list_equal(a->paths, b->paths) && slot_id_list_equal(a->fields, b->fields);
}
int siblings_replaced_compare(const struct siblings_replaced *a, const struct siblings_replaced *b) {
    int order = slice_list_compare(a->paths, b->paths);
    return order ? order : slot_id_list_compare(a->fields, b->fields);
}
struct text_row_plan_value text_row_plan_value_clone(const struct text_row_plan_value *x) {
    struct text_row_plan_value copy = *x;
    copy.text = plan_value_option_clone(copy.text);
    copy.test_id = plan_value_option_clone(copy.test_id);
    return copy;
}
bool text_row_plan_value_equal(const struct text_row_plan_value *a, const struct text_row_plan_value *b) {
    return slice_equal(a->key, b->key) && plan_value_option_equal(a->text, b->text) && plan_value_option_equal(a->test_id, b->test_id);
}
int text_row_plan_value_compare(const struct text_row_plan_value *a, const struct text_row_plan_value *b) {
    int order = slice_compare(a->key, b->key);
    if (!order) order = plan_value_option_compare(a->text, b->text);
    return order ? order : plan_value_option_compare(a->test_id, b->test_id);
}
struct text_row_slice text_row_slice_clone(const struct text_row_slice *x) {
    return *x;
}
bool text_row_slice_equal(const struct text_row_slice *a, const struct text_row_slice *b) {
    return slice_equal(a->key, b->key) && slice_option_equal(a->text, b->text) && slice_option_equal(a->test_id, b->test_id);
}
int text_row_slice_compare(const struct text_row_slice *a, const struct text_row_slice *b) {
    int order = slice_compare(a->key, b->key);
    if (!order) order = slice_option_compare(a->text, b->text);
    return order ? order : slice_option_compare(a->test_id, b->test_id);
}
struct tree_paged_u32 tree_paged_u32_clone(const struct tree_paged_u32 *x) {
    struct tree_paged_u32 copy = *x;
    copy.pages = u32_x256_box_list_clone(copy.pages);
    return copy;
}
bool tree_paged_u32_equal(const struct tree_paged_u32 *a, const struct tree_paged_u32 *b) {
    return u32_x256_box_list_equal(a->pages, b->pages) && a->empty == b->empty;
}
int tree_paged_u32_compare(const struct tree_paged_u32 *a, const struct tree_paged_u32 *b) {
    int order = u32_x256_box_list_compare(a->pages, b->pages);
    return order ? order : (a->empty > b->empty) - (a->empty < b->empty);
}
struct properties_field_option_option_x256_box_list properties_field_option_option_x256_box_list_clone(struct properties_field_option_option_x256_box_list x) {
    struct properties_field_option_option_x256_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool properties_field_option_option_x256_box_list_equal(struct properties_field_option_option_x256_box_list a, struct properties_field_option_option_x256_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && properties_field_option_option_x256_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int properties_field_option_option_x256_box_list_compare(struct properties_field_option_option_x256_box_list a, struct properties_field_option_option_x256_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : properties_field_option_option_x256_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_prop_id style_prop_id_clone(struct style_prop_id x) {
    return x;
}
bool style_prop_id_equal(struct style_prop_id a, struct style_prop_id b) {
    return a.value == b.value;
}
int style_prop_id_compare(struct style_prop_id a, struct style_prop_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct properties_field properties_field_clone(struct properties_field x) {
    return x;
}
bool properties_field_equal(struct properties_field a, struct properties_field b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PROPERTIES_FIELD_HOST_STYLE:
        return a.host_style == b.host_style;
    case PROPERTIES_FIELD_BORDER:
        return a.border.ordinal == b.border.ordinal && a.border.property == b.border.property;
    case PROPERTIES_FIELD_STYLE:
        return style_prop_id_equal(a.style.id, b.style.id) && a.style.value == b.style.value;
    case PROPERTIES_FIELD_STRING:
        return a.string == b.string;
    case PROPERTIES_FIELD_COLUMN:
        return a.column.first == b.column.first && a.column.second == b.column.second;
    default:
        return true;
    }
}
int properties_field_compare(struct properties_field a, struct properties_field b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PROPERTIES_FIELD_HOST_STYLE: {
        return (a.host_style > b.host_style) - (a.host_style < b.host_style);
    }
    case PROPERTIES_FIELD_BORDER: {
        int order = (a.border.ordinal > b.border.ordinal) - (a.border.ordinal < b.border.ordinal);
        return order ? order : (a.border.property > b.border.property) - (a.border.property < b.border.property);
    }
    case PROPERTIES_FIELD_STYLE: {
        int order = style_prop_id_compare(a.style.id, b.style.id);
        return order ? order : (a.style.value > b.style.value) - (a.style.value < b.style.value);
    }
    case PROPERTIES_FIELD_STRING: {
        return (a.string > b.string) - (a.string < b.string);
    }
    case PROPERTIES_FIELD_COLUMN: {
        int order = (a.column.first > b.column.first) - (a.column.first < b.column.first);
        return order ? order : (a.column.second > b.column.second) - (a.column.second < b.column.second);
    }
    default:
        return 0;
    }
}
struct properties_field_option properties_field_option_clone(struct properties_field_option x) {
    return x;
}
bool properties_field_option_equal(struct properties_field_option a, struct properties_field_option b) {
    return a.some == b.some && (!a.some || properties_field_equal(a.value, b.value));
}
int properties_field_option_compare(struct properties_field_option a, struct properties_field_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return properties_field_compare(a.value, b.value);
}
struct properties_field_option_option properties_field_option_option_clone(struct properties_field_option_option x) {
    return x;
}
bool properties_field_option_option_equal(struct properties_field_option_option a, struct properties_field_option_option b) {
    return a.some == b.some && (!a.some || properties_field_option_equal(a.value, b.value));
}
int properties_field_option_option_compare(struct properties_field_option_option a, struct properties_field_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return properties_field_option_compare(a.value, b.value);
}
struct tree_paged_properties_field_option_option tree_paged_properties_field_option_option_clone(const struct tree_paged_properties_field_option_option *x) {
    struct tree_paged_properties_field_option_option copy = *x;
    copy.pages = properties_field_option_option_x256_box_list_clone(copy.pages);
    return copy;
}
bool tree_paged_properties_field_option_option_equal(const struct tree_paged_properties_field_option_option *a, const struct tree_paged_properties_field_option_option *b) {
    return properties_field_option_option_x256_box_list_equal(a->pages, b->pages) && properties_field_option_option_equal(a->empty, b->empty);
}
int tree_paged_properties_field_option_option_compare(const struct tree_paged_properties_field_option_option *a, const struct tree_paged_properties_field_option_option *b) {
    int order = properties_field_option_option_x256_box_list_compare(a->pages, b->pages);
    return order ? order : properties_field_option_option_compare(a->empty, b->empty);
}
struct field_run_list field_run_list_clone(struct field_run_list x) {
    struct field_run_list copy = COPY(x);
    return copy;
}
bool field_run_list_equal(struct field_run_list a, struct field_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_run_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int field_run_list_compare(struct field_run_list a, struct field_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_run_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tree_sparse_field_run tree_sparse_field_run_clone(const struct tree_sparse_field_run *x) {
    struct tree_sparse_field_run copy = *x;
    copy.index = tree_paged_u32_clone(&copy.index);
    copy.entries = field_run_list_clone(copy.entries);
    return copy;
}
bool tree_sparse_field_run_equal(const struct tree_sparse_field_run *a, const struct tree_sparse_field_run *b) {
    return tree_paged_u32_equal(&a->index, &b->index) && field_run_list_equal(a->entries, b->entries);
}
int tree_sparse_field_run_compare(const struct tree_sparse_field_run *a, const struct tree_sparse_field_run *b) {
    int order = tree_paged_u32_compare(&a->index, &b->index);
    return order ? order : field_run_list_compare(a->entries, b->entries);
}
struct field_run field_run_clone(struct field_run x) {
    return x;
}
bool field_run_equal(struct field_run a, struct field_run b) {
    return a.chunk == b.chunk && a.start == b.start && a.len == b.len && a.stored == b.stored && a.kind == b.kind;
}
int field_run_compare(struct field_run a, struct field_run b) {
    int order = (a.chunk > b.chunk) - (a.chunk < b.chunk);
    if (!order) order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = (a.len > b.len) - (a.len < b.len);
    if (!order) order = (a.stored > b.stored) - (a.stored < b.stored);
    return order ? order : (a.kind > b.kind) - (a.kind < b.kind);
}
struct field_entry_u32 field_entry_u32_clone(struct field_entry_u32 x) {
    return x;
}
bool field_entry_u32_equal(struct field_entry_u32 a, struct field_entry_u32 b) {
    return properties_field_equal(a.field, b.field) && a.binding == b.binding && a.body == b.body;
}
int field_entry_u32_compare(struct field_entry_u32 a, struct field_entry_u32 b) {
    int order = properties_field_compare(a.field, b.field);
    if (!order) order = (a.binding > b.binding) - (a.binding < b.binding);
    return order ? order : (a.body > b.body) - (a.body < b.body);
}
struct field_entry_u32_list_list field_entry_u32_list_list_clone(struct field_entry_u32_list_list x) {
    struct field_entry_u32_list_list copy = COPY(x);
    EACH (item, copy) *item = field_entry_u32_list_clone((*item));
    return copy;
}
bool field_entry_u32_list_list_equal(struct field_entry_u32_list_list a, struct field_entry_u32_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_entry_u32_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int field_entry_u32_list_list_compare(struct field_entry_u32_list_list a, struct field_entry_u32_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_entry_u32_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct properties_field_u32_pair_list properties_field_u32_pair_list_clone(struct properties_field_u32_pair_list x) {
    struct properties_field_u32_pair_list copy = COPY(x);
    return copy;
}
bool properties_field_u32_pair_list_equal(struct properties_field_u32_pair_list a, struct properties_field_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(properties_field_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int properties_field_u32_pair_list_compare(struct properties_field_u32_pair_list a, struct properties_field_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = properties_field_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tree_declarations_u32 tree_declarations_u32_clone(const struct tree_declarations_u32 *x) {
    struct tree_declarations_u32 copy = *x;
    copy.entries = tree_sparse_field_run_clone(&copy.entries);
    copy.chunks = field_entry_u32_list_list_clone(copy.chunks);
    copy.scratch = properties_field_u32_pair_list_clone(copy.scratch);
    return copy;
}
bool tree_declarations_u32_equal(const struct tree_declarations_u32 *a, const struct tree_declarations_u32 *b) {
    return tree_sparse_field_run_equal(&a->entries, &b->entries) && field_entry_u32_list_list_equal(a->chunks, b->chunks) && properties_field_u32_pair_list_equal(a->scratch, b->scratch);
}
int tree_declarations_u32_compare(const struct tree_declarations_u32 *a, const struct tree_declarations_u32 *b) {
    int order = tree_sparse_field_run_compare(&a->entries, &b->entries);
    if (!order) order = field_entry_u32_list_list_compare(a->chunks, b->chunks);
    return order ? order : properties_field_u32_pair_list_compare(a->scratch, b->scratch);
}
struct properties_field_plan_value_option_pair_list properties_field_plan_value_option_pair_list_clone(struct properties_field_plan_value_option_pair_list x) {
    struct properties_field_plan_value_option_pair_list copy = COPY(x);
    EACH (item, copy) *item = properties_field_plan_value_option_pair_clone(item);
    return copy;
}
bool properties_field_plan_value_option_pair_list_equal(struct properties_field_plan_value_option_pair_list a, struct properties_field_plan_value_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(properties_field_plan_value_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int properties_field_plan_value_option_pair_list_compare(struct properties_field_plan_value_option_pair_list a, struct properties_field_plan_value_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = properties_field_plan_value_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_tree_node_plan_value_list core_tree_node_plan_value_list_clone(struct core_tree_node_plan_value_list x) {
    struct core_tree_node_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = core_tree_node_plan_value_clone(item);
    return copy;
}
bool core_tree_node_plan_value_list_equal(struct core_tree_node_plan_value_list a, struct core_tree_node_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_tree_node_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_tree_node_plan_value_list_compare(struct core_tree_node_plan_value_list a, struct core_tree_node_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_tree_node_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_tree_node_plan_value core_tree_node_plan_value_clone(const struct core_tree_node_plan_value *x) {
    struct core_tree_node_plan_value copy = *x;
    copy.row = text_row_plan_value_clone(&copy.row);
    copy.fields = properties_field_plan_value_option_pair_list_clone(copy.fields);
    copy.children = core_tree_node_plan_value_list_clone(copy.children);
    return copy;
}
bool core_tree_node_plan_value_equal(const struct core_tree_node_plan_value *a, const struct core_tree_node_plan_value *b) {
    return text_row_plan_value_equal(&a->row, &b->row) && a->declaration == b->declaration && a->kind == b->kind && properties_field_plan_value_option_pair_list_equal(a->fields, b->fields) && core_tree_node_plan_value_list_equal(a->children, b->children);
}
int core_tree_node_plan_value_compare(const struct core_tree_node_plan_value *a, const struct core_tree_node_plan_value *b) {
    int order = text_row_plan_value_compare(&a->row, &b->row);
    if (!order) order = (a->declaration > b->declaration) - (a->declaration < b->declaration);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = properties_field_plan_value_option_pair_list_compare(a->fields, b->fields);
    return order ? order : core_tree_node_plan_value_list_compare(a->children, b->children);
}
struct tree_placed_plan_value tree_placed_plan_value_clone(const struct tree_placed_plan_value *x) {
    struct tree_placed_plan_value copy = *x;
    switch (copy.kind) {
    case TREE_PLACED_PLAN_VALUE_INSERT:
        copy.insert.node = core_tree_node_plan_value_clone(&copy.insert.node);
        break;
    case TREE_PLACED_PLAN_VALUE_UPDATE:
        copy.update.node = core_tree_node_plan_value_clone(&copy.update.node);
        break;
    default:
        break;
    }
    return copy;
}
bool tree_placed_plan_value_equal(const struct tree_placed_plan_value *a, const struct tree_placed_plan_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TREE_PLACED_PLAN_VALUE_DELETE:
        return slot_id_equal(a->delete, b->delete);
    case TREE_PLACED_PLAN_VALUE_MOVE:
        return slot_id_equal(a->move.id, b->move.id) && a->move.to == b->move.to;
    case TREE_PLACED_PLAN_VALUE_INSERT:
        return a->insert.at == b->insert.at && core_tree_node_plan_value_equal(&a->insert.node, &b->insert.node);
    case TREE_PLACED_PLAN_VALUE_UPDATE:
        return slot_id_equal(a->update.id, b->update.id) && core_tree_node_plan_value_equal(&a->update.node, &b->update.node);
    default:
        return true;
    }
}
int tree_placed_plan_value_compare(const struct tree_placed_plan_value *a, const struct tree_placed_plan_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TREE_PLACED_PLAN_VALUE_DELETE: {
        return slot_id_compare(a->delete, b->delete);
    }
    case TREE_PLACED_PLAN_VALUE_MOVE: {
        int order = slot_id_compare(a->move.id, b->move.id);
        return order ? order : (a->move.to > b->move.to) - (a->move.to < b->move.to);
    }
    case TREE_PLACED_PLAN_VALUE_INSERT: {
        int order = (a->insert.at > b->insert.at) - (a->insert.at < b->insert.at);
        return order ? order : core_tree_node_plan_value_compare(&a->insert.node, &b->insert.node);
    }
    case TREE_PLACED_PLAN_VALUE_UPDATE: {
        int order = slot_id_compare(a->update.id, b->update.id);
        return order ? order : core_tree_node_plan_value_compare(&a->update.node, &b->update.node);
    }
    default:
        return 0;
    }
}
struct u16_style_operand_pair_list u16_style_operand_pair_list_clone(struct u16_style_operand_pair_list x) {
    struct u16_style_operand_pair_list copy = COPY(x);
    return copy;
}
bool u16_style_operand_pair_list_equal(struct u16_style_operand_pair_list a, struct u16_style_operand_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_style_operand_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u16_style_operand_pair_list_compare(struct u16_style_operand_pair_list a, struct u16_style_operand_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_style_operand_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inline_style inline_style_clone(const struct inline_style *x) {
    struct inline_style copy = *x;
    switch (copy.kind) {
    case INLINE_STYLE_OWNED:
        copy.owned = u16_style_operand_pair_list_clone(copy.owned);
        break;
    case INLINE_STYLE_SHARED:
        copy.shared = u16_style_operand_pair_list_clone(copy.shared);
        break;
    default:
        break;
    }
    return copy;
}
int inline_style_compare(const struct inline_style *a, const struct inline_style *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case INLINE_STYLE_OWNED: {
        return u16_style_operand_pair_list_compare(a->owned, b->owned);
    }
    case INLINE_STYLE_SHARED: {
        return u16_style_operand_pair_list_compare(a->shared, b->shared);
    }
    default:
        return 0;
    }
}
struct tree_prepared tree_prepared_clone(const struct tree_prepared *x) {
    struct tree_prepared copy = *x;
    copy.inline_ = inline_style_clone(&copy.inline_);
    return copy;
}
bool tree_prepared_equal(const struct tree_prepared *a, const struct tree_prepared *b) {
    return slot_id_equal(a->id, b->id) && a->count == b->count && inline_style_equal(&a->inline_, &b->inline_);
}
int tree_prepared_compare(const struct tree_prepared *a, const struct tree_prepared *b) {
    int order = slot_id_compare(a->id, b->id);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    return order ? order : inline_style_compare(&a->inline_, &b->inline_);
}
struct launch_box launch_box_clone(const struct launch_box *x) {
    struct launch_box copy = *x;
    copy.site = style_site_clone(&copy.site);
    return copy;
}
bool launch_box_equal(const struct launch_box *a, const struct launch_box *b) {
    return a->kind == b->kind && u32_option_equal(a->parent, b->parent) && slice_equal(a->text, b->text) && style_site_equal(&a->site, &b->site);
}
int launch_box_compare(const struct launch_box *a, const struct launch_box *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = slice_compare(a->text, b->text);
    return order ? order : style_site_compare(&a->site, &b->site);
}
struct constraints constraints_clone(struct constraints x) {
    return x;
}
bool constraints_equal(struct constraints a, struct constraints b) {
    return a.width == b.width && a.height == b.height;
}
int constraints_compare(struct constraints a, struct constraints b) {
    int order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct launch_box_list launch_box_list_clone(struct launch_box_list x) {
    struct launch_box_list copy = COPY(x);
    EACH (item, copy) *item = launch_box_clone(item);
    return copy;
}
bool launch_box_list_equal(struct launch_box_list a, struct launch_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(launch_box_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int launch_box_list_compare(struct launch_box_list a, struct launch_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = launch_box_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct launch_scene launch_scene_clone(const struct launch_scene *x) {
    struct launch_scene copy = *x;
    copy.boxes = launch_box_list_clone(copy.boxes);
    return copy;
}
bool launch_scene_equal(const struct launch_scene *a, const struct launch_scene *b) {
    return constraints_equal(a->space, b->space) && launch_box_list_equal(a->boxes, b->boxes);
}
int launch_scene_compare(const struct launch_scene *a, const struct launch_scene *b) {
    int order = constraints_compare(a->space, b->space);
    return order ? order : launch_box_list_compare(a->boxes, b->boxes);
}
struct atom_source atom_source_clone(const struct atom_source *x) {
    return *x;
}
bool atom_source_equal(const struct atom_source *a, const struct atom_source *b) {
    return slice_equal(a->kinds, b->kinds) && slice_equal(a->faces, b->faces);
}
int atom_source_compare(const struct atom_source *a, const struct atom_source *b) {
    int order = slice_compare(a->kinds, b->kinds);
    return order ? order : slice_compare(a->faces, b->faces);
}
struct layout_seam_rect layout_seam_rect_clone(struct layout_seam_rect x) {
    return x;
}
bool layout_seam_rect_equal(struct layout_seam_rect a, struct layout_seam_rect b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
int layout_seam_rect_compare(struct layout_seam_rect a, struct layout_seam_rect b) {
    int order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct measurement measurement_clone(struct measurement x) {
    return x;
}
bool measurement_equal(struct measurement a, struct measurement b) {
    return a.width == b.width && a.height == b.height && a.baseline == b.baseline;
}
int measurement_compare(struct measurement a, struct measurement b) {
    int order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    return order ? order : (a.baseline > b.baseline) - (a.baseline < b.baseline);
}
struct text_face text_face_clone(struct text_face x) {
    return x;
}
bool text_face_equal(struct text_face a, struct text_face b) {
    return a.family == b.family && a.slant == b.slant && a.numeric == b.numeric;
}
int text_face_compare(struct text_face a, struct text_face b) {
    int order = (a.family > b.family) - (a.family < b.family);
    if (!order) order = (a.slant > b.slant) - (a.slant < b.slant);
    return order ? order : (a.numeric > b.numeric) - (a.numeric < b.numeric);
}
struct font_size font_size_clone(struct font_size x) {
    return x;
}
bool font_size_equal(struct font_size a, struct font_size b) {
    return a.units == b.units && a.point_bits == b.point_bits && a.weight == b.weight && a.direction == b.direction && a.alignment == b.alignment && a.flags == b.flags && a.leading_bits == b.leading_bits && text_face_equal(a.face, b.face);
}
int font_size_compare(struct font_size a, struct font_size b) {
    int order = (a.units > b.units) - (a.units < b.units);
    if (!order) order = (a.point_bits > b.point_bits) - (a.point_bits < b.point_bits);
    if (!order) order = (a.weight > b.weight) - (a.weight < b.weight);
    if (!order) order = (a.direction > b.direction) - (a.direction < b.direction);
    if (!order) order = (a.alignment > b.alignment) - (a.alignment < b.alignment);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.leading_bits > b.leading_bits) - (a.leading_bits < b.leading_bits);
    return order ? order : text_face_compare(a.face, b.face);
}
struct language language_clone(struct language x) {
    return x;
}
bool language_equal(struct language a, struct language b) {
    (void)a;
    (void)b;
    return true
#if CORE_TEXT_LANGUAGE
        && u8_x11_equal(&a.value, &b.value)
#endif
        ;
}
int language_compare(struct language a, struct language b) {
    (void)a;
    (void)b;
    int order = 0;
#if CORE_TEXT_LANGUAGE
    if (!order) order = u8_x11_compare(&a.value, &b.value);
#endif
    return order;
}
struct typography_rows typography_rows_clone(struct typography_rows x) {
    return x;
}
bool typography_rows_equal(struct typography_rows a, struct typography_rows b) {
    return a.spacing == b.spacing && a.clamp == b.clamp && a.whitespace == b.whitespace && a.overflow == b.overflow && a.decoration == b.decoration && a.overflow_wrap == b.overflow_wrap && a.hyphens == b.hyphens && a.text_wrap_style == b.text_wrap_style && a.text_box == b.text_box && a.text_transform == b.text_transform && language_equal(a.language, b.language);
}
int typography_rows_compare(struct typography_rows a, struct typography_rows b) {
    int order = (a.spacing > b.spacing) - (a.spacing < b.spacing);
    if (!order) order = (a.clamp > b.clamp) - (a.clamp < b.clamp);
    if (!order) order = (a.whitespace > b.whitespace) - (a.whitespace < b.whitespace);
    if (!order) order = (a.overflow > b.overflow) - (a.overflow < b.overflow);
    if (!order) order = (a.decoration > b.decoration) - (a.decoration < b.decoration);
    if (!order) order = (a.overflow_wrap > b.overflow_wrap) - (a.overflow_wrap < b.overflow_wrap);
    if (!order) order = (a.hyphens > b.hyphens) - (a.hyphens < b.hyphens);
    if (!order) order = (a.text_wrap_style > b.text_wrap_style) - (a.text_wrap_style < b.text_wrap_style);
    if (!order) order = (a.text_box > b.text_box) - (a.text_box < b.text_box);
    if (!order) order = (a.text_transform > b.text_transform) - (a.text_transform < b.text_transform);
    return order ? order : language_compare(a.language, b.language);
}
struct typography_rows_option typography_rows_option_clone(struct typography_rows_option x) {
    return x;
}
bool typography_rows_option_equal(struct typography_rows_option a, struct typography_rows_option b) {
    return a.some == b.some && (!a.some || typography_rows_equal(a.value, b.value));
}
int typography_rows_option_compare(struct typography_rows_option a, struct typography_rows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return typography_rows_compare(a.value, b.value);
}
struct owned_text_run_list owned_text_run_list_clone(struct owned_text_run_list x) {
    struct owned_text_run_list copy = COPY(x);
    return copy;
}
bool owned_text_run_list_equal(struct owned_text_run_list a, struct owned_text_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(owned_text_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int owned_text_run_list_compare(struct owned_text_run_list a, struct owned_text_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = owned_text_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct owned_text_run_list_option owned_text_run_list_option_clone(struct owned_text_run_list_option x) {
    struct owned_text_run_list_option copy = x;
    if (copy.some) copy.value = owned_text_run_list_clone(copy.value);
    return copy;
}
bool owned_text_run_list_option_equal(struct owned_text_run_list_option a, struct owned_text_run_list_option b) {
    return a.some == b.some && (!a.some || owned_text_run_list_equal(a.value, b.value));
}
int owned_text_run_list_option_compare(struct owned_text_run_list_option a, struct owned_text_run_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owned_text_run_list_compare(a.value, b.value);
}
struct measure_font measure_font_clone(const struct measure_font *x) {
    struct measure_font copy = *x;
    copy.runs = owned_text_run_list_option_clone(copy.runs);
    return copy;
}
bool measure_font_equal(const struct measure_font *a, const struct measure_font *b) {
    return font_size_equal(a->size, b->size) && typography_rows_option_equal(a->typography, b->typography) && owned_text_run_list_option_equal(a->runs, b->runs);
}
int measure_font_compare(const struct measure_font *a, const struct measure_font *b) {
    int order = font_size_compare(a->size, b->size);
    if (!order) order = typography_rows_option_compare(a->typography, b->typography);
    return order ? order : owned_text_run_list_option_compare(a->runs, b->runs);
}
struct layout_seam_monospace layout_seam_monospace_clone(const struct layout_seam_monospace *x) {
    return *x;
}
bool layout_seam_monospace_equal(const struct layout_seam_monospace *a, const struct layout_seam_monospace *b) {
    (void)a;
    (void)b;
    return true;
}
int layout_seam_monospace_compare(const struct layout_seam_monospace *a, const struct layout_seam_monospace *b) {
    (void)a;
    (void)b;
    return 0;
}
struct grid_layout_seam_monospace grid_layout_seam_monospace_clone(const struct grid_layout_seam_monospace *x) {
    return *x;
}
bool grid_layout_seam_monospace_equal(const struct grid_layout_seam_monospace *a, const struct grid_layout_seam_monospace *b) {
    return layout_seam_monospace_equal(&a->value, &b->value);
}
int grid_layout_seam_monospace_compare(const struct grid_layout_seam_monospace *a, const struct grid_layout_seam_monospace *b) {
    return layout_seam_monospace_compare(&a->value, &b->value);
}
struct layout_counters layout_counters_clone(const struct layout_counters *x) {
    return *x;
}
bool layout_counters_equal(const struct layout_counters *a, const struct layout_counters *b) {
    return a->solver_work == b->solver_work && a->nodes_measured == b->nodes_measured && a->containers_laid_out == b->containers_laid_out && a->boundary_short_circuits == b->boundary_short_circuits && a->rollback_records_replayed == b->rollback_records_replayed && a->child_visits == b->child_visits && a->line_item_reads == b->line_item_reads && a->restyle_visits == b->restyle_visits && a->named_reads == b->named_reads && a->named_root_checks == b->named_root_checks && a->custom_property_steps == b->custom_property_steps && a->host_measurements == b->host_measurements && a->solver_questions == b->solver_questions;
}
int layout_counters_compare(const struct layout_counters *a, const struct layout_counters *b) {
    int order = (a->solver_work > b->solver_work) - (a->solver_work < b->solver_work);
    if (!order) order = (a->nodes_measured > b->nodes_measured) - (a->nodes_measured < b->nodes_measured);
    if (!order) order = (a->containers_laid_out > b->containers_laid_out) - (a->containers_laid_out < b->containers_laid_out);
    if (!order) order = (a->boundary_short_circuits > b->boundary_short_circuits) - (a->boundary_short_circuits < b->boundary_short_circuits);
    if (!order) order = (a->rollback_records_replayed > b->rollback_records_replayed) - (a->rollback_records_replayed < b->rollback_records_replayed);
    if (!order) order = (a->child_visits > b->child_visits) - (a->child_visits < b->child_visits);
    if (!order) order = (a->line_item_reads > b->line_item_reads) - (a->line_item_reads < b->line_item_reads);
    if (!order) order = (a->restyle_visits > b->restyle_visits) - (a->restyle_visits < b->restyle_visits);
    if (!order) order = (a->named_reads > b->named_reads) - (a->named_reads < b->named_reads);
    if (!order) order = (a->named_root_checks > b->named_root_checks) - (a->named_root_checks < b->named_root_checks);
    if (!order) order = (a->custom_property_steps > b->custom_property_steps) - (a->custom_property_steps < b->custom_property_steps);
    if (!order) order = (a->host_measurements > b->host_measurements) - (a->host_measurements < b->host_measurements);
    return order ? order : (a->solver_questions > b->solver_questions) - (a->solver_questions < b->solver_questions);
}
struct layout_seam_mount_key layout_seam_mount_key_clone(struct layout_seam_mount_key x) {
    return x;
}
bool layout_seam_mount_key_equal(struct layout_seam_mount_key a, struct layout_seam_mount_key b) {
    return a.site == b.site && a.parent_style == b.parent_style && a.kind == b.kind && a.is_last == b.is_last;
}
int layout_seam_mount_key_compare(struct layout_seam_mount_key a, struct layout_seam_mount_key b) {
    int order = (a.site > b.site) - (a.site < b.site);
    if (!order) order = (a.parent_style > b.parent_style) - (a.parent_style < b.parent_style);
    if (!order) order = (a.kind > b.kind) - (a.kind < b.kind);
    return order ? order : (a.is_last > b.is_last) - (a.is_last < b.is_last);
}
struct layout_seam_mount_key_option layout_seam_mount_key_option_clone(struct layout_seam_mount_key_option x) {
    return x;
}
bool layout_seam_mount_key_option_equal(struct layout_seam_mount_key_option a, struct layout_seam_mount_key_option b) {
    return a.some == b.some && (!a.some || layout_seam_mount_key_equal(a.value, b.value));
}
int layout_seam_mount_key_option_compare(struct layout_seam_mount_key_option a, struct layout_seam_mount_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_seam_mount_key_compare(a.value, b.value);
}
struct kept_style kept_style_clone(const struct kept_style *x) {
    struct kept_style copy = *x;
    copy.style = layout_seam_shared_clone(&copy.style);
    return copy;
}
bool kept_style_equal(const struct kept_style *a, const struct kept_style *b) {
    return layout_seam_shared_equal(&a->style, &b->style) && a->hash == b->hash && layout_seam_mount_key_option_equal(a->memo, b->memo);
}
int kept_style_compare(const struct kept_style *a, const struct kept_style *b) {
    int order = layout_seam_shared_compare(&a->style, &b->style);
    if (!order) order = (a->hash > b->hash) - (a->hash < b->hash);
    return order ? order : layout_seam_mount_key_option_compare(a->memo, b->memo);
}
struct selector_state selector_state_clone(const struct selector_state *x) {
    struct selector_state copy = *x;
    copy.attrs = copy.attrs ? BOX(u16_u16_pair_list_x1_clone(copy.attrs)) : nullptr;
    return copy;
}
bool selector_state_equal(const struct selector_state *a, const struct selector_state *b) {
    return a->flags == b->flags && (a->attrs == b->attrs || (a->attrs && b->attrs && u16_u16_pair_list_x1_equal(a->attrs, b->attrs)));
}
int selector_state_compare(const struct selector_state *a, const struct selector_state *b) {
    int order = (a->flags > b->flags) - (a->flags < b->flags);
    return order ? order : (!a->attrs || !b->attrs ? !!a->attrs - !!b->attrs : u16_u16_pair_list_x1_compare(a->attrs, b->attrs));
}
struct compact_slot compact_slot_clone(struct compact_slot x) {
    return x;
}
bool compact_slot_equal(struct compact_slot a, struct compact_slot b) {
    return a.slot == b.slot && a.generation == b.generation;
}
int compact_slot_compare(struct compact_slot a, struct compact_slot b) {
    int order = (a.slot > b.slot) - (a.slot < b.slot);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct u16_slot_id_pair u16_slot_id_pair_clone(struct u16_slot_id_pair x) {
    return x;
}
bool u16_slot_id_pair_equal(struct u16_slot_id_pair a, struct u16_slot_id_pair b) {
    return a.first == b.first && slot_id_equal(a.second, b.second);
}
int u16_slot_id_pair_compare(struct u16_slot_id_pair a, struct u16_slot_id_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slot_id_compare(a.second, b.second);
}
struct subscribers subscribers_clone(const struct subscribers *x) {
    struct subscribers copy = *x;
    switch (copy.kind) {
    case SUBSCRIBERS_MANY:
        copy.many = copy.many ? BOX(u16_slot_id_pair_list_x1_clone(copy.many)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool subscribers_equal(const struct subscribers *a, const struct subscribers *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SUBSCRIBERS_ONE:
        return u16_slot_id_pair_equal(a->one, b->one);
    case SUBSCRIBERS_MANY:
        return (a->many == b->many || (a->many && b->many && u16_slot_id_pair_list_x1_equal(a->many, b->many)));
    default:
        return true;
    }
}
int subscribers_compare(const struct subscribers *a, const struct subscribers *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SUBSCRIBERS_ONE: {
        return u16_slot_id_pair_compare(a->one, b->one);
    }
    case SUBSCRIBERS_MANY: {
        return (!a->many || !b->many ? !!a->many - !!b->many : u16_slot_id_pair_list_x1_compare(a->many, b->many));
    }
    default:
        return 0;
    }
}
struct layout_row layout_row_clone(const struct layout_row *x) {
    struct layout_row copy = *x;
#if EXACT_INLINE_ATOMS
    copy.atoms = SHARE(copy.atoms);
#endif
    copy.site = style_site_clone(&copy.site);
    copy.state = selector_state_clone(&copy.state);
    copy.style = layout_seam_shared_clone(&copy.style);
    copy.inline_ = inline_style_clone(&copy.inline_);
    copy.subscribers = subscribers_clone(&copy.subscribers);
    copy.interior = copy.interior ? BOX(*copy.interior) : nullptr;
    return copy;
}
bool layout_row_equal(const struct layout_row *a, const struct layout_row *b) {
    return true
#if EXACT_MARKDOWN_RUNS
        && a->markdown == b->markdown
#endif
#if EXACT_INLINE_ATOMS
        && (a->atoms == b->atoms || (a->atoms && b->atoms && atom_source_equal(a->atoms, b->atoms)))
#endif
        && a->formatted_time == b->formatted_time
        && a->reads_body == b->reads_body
        && a->dial == b->dial
        && a->kind == b->kind
        && scene_delta_text_equal(&a->text, &b->text)
        && style_site_equal(&a->site, &b->site)
        && selector_state_equal(&a->state, &b->state)
        && layout_seam_shared_equal(&a->style, &b->style)
        && inline_style_equal(&a->inline_, &b->inline_)
        && slot_id_option_equal(a->parent, b->parent)
        && compact_slot_equal(a->first, b->first)
        && compact_slot_equal(a->last, b->last)
        && slot_id_option_equal(a->prev, b->prev)
        && slot_id_option_equal(a->next, b->next)
        && subscribers_equal(&a->subscribers, &b->subscribers)
        && compact_slot_equal(a->inherit_prev, b->inherit_prev)
        && compact_slot_equal(a->inherit_next, b->inherit_next)
        && constraints_equal(a->space, b->space)
#if EXACT_TYPOGRAPHY
        && a->content_baseline == b->content_baseline
#endif
        && a->shrunk == b->shrunk
        && layout_seam_rect_equal(a->rect, b->rect)
        && a->baseline == b->baseline
        && (a->interior == b->interior || (a->interior && b->interior && layout_interior_x1_equal(a->interior, b->interior)))
        && i32_x2_equal(&a->room, &b->room)
        && a->participates == b->participates;
}
int layout_row_compare(const struct layout_row *a, const struct layout_row *b) {
    int order = 0;
#if EXACT_MARKDOWN_RUNS
    if (!order) order = (a->markdown > b->markdown) - (a->markdown < b->markdown);
#endif
#if EXACT_INLINE_ATOMS
    if (!order) order = (!a->atoms || !b->atoms ? !!a->atoms - !!b->atoms : atom_source_compare(a->atoms, b->atoms));
#endif
    if (!order) order = (a->formatted_time > b->formatted_time) - (a->formatted_time < b->formatted_time);
    if (!order) order = (a->reads_body > b->reads_body) - (a->reads_body < b->reads_body);
    if (!order) order = (a->dial > b->dial) - (a->dial < b->dial);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = scene_delta_text_compare(&a->text, &b->text);
    if (!order) order = style_site_compare(&a->site, &b->site);
    if (!order) order = selector_state_compare(&a->state, &b->state);
    if (!order) order = layout_seam_shared_compare(&a->style, &b->style);
    if (!order) order = inline_style_compare(&a->inline_, &b->inline_);
    if (!order) order = slot_id_option_compare(a->parent, b->parent);
    if (!order) order = compact_slot_compare(a->first, b->first);
    if (!order) order = compact_slot_compare(a->last, b->last);
    if (!order) order = slot_id_option_compare(a->prev, b->prev);
    if (!order) order = slot_id_option_compare(a->next, b->next);
    if (!order) order = subscribers_compare(&a->subscribers, &b->subscribers);
    if (!order) order = compact_slot_compare(a->inherit_prev, b->inherit_prev);
    if (!order) order = compact_slot_compare(a->inherit_next, b->inherit_next);
    if (!order) order = constraints_compare(a->space, b->space);
#if EXACT_TYPOGRAPHY
    if (!order) order = (a->content_baseline > b->content_baseline) - (a->content_baseline < b->content_baseline);
#endif
    if (!order) order = (a->shrunk > b->shrunk) - (a->shrunk < b->shrunk);
    if (!order) order = layout_seam_rect_compare(a->rect, b->rect);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (!a->interior || !b->interior ? !!a->interior - !!b->interior : layout_interior_x1_compare(a->interior, b->interior));
    if (!order) order = i32_x2_compare(&a->room, &b->room);
    if (!order) order = (a->participates > b->participates) - (a->participates < b->participates);
    return order;
}
struct unstyled unstyled_clone(const struct unstyled *x) {
    struct unstyled copy = *x;
    copy.site = style_site_clone(&copy.site);
    copy.inline_ = inline_style_clone(&copy.inline_);
    return copy;
}
bool unstyled_equal(const struct unstyled *a, const struct unstyled *b) {
    return a->kind == b->kind && scene_delta_text_equal(&a->text, &b->text) && style_site_equal(&a->site, &b->site) && inline_style_equal(&a->inline_, &b->inline_) && slot_id_option_equal(a->parent, b->parent) && constraints_equal(a->space, b->space);
}
int unstyled_compare(const struct unstyled *a, const struct unstyled *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = scene_delta_text_compare(&a->text, &b->text);
    if (!order) order = style_site_compare(&a->site, &b->site);
    if (!order) order = inline_style_compare(&a->inline_, &b->inline_);
    if (!order) order = slot_id_option_compare(a->parent, b->parent);
    return order ? order : constraints_compare(a->space, b->space);
}
struct value_style_value_list value_style_value_list_clone(struct value_style_value_list x) {
    struct value_style_value_list copy = COPY(x);
    return copy;
}
bool value_style_value_list_equal(struct value_style_value_list a, struct value_style_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(value_style_value_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int value_style_value_list_compare(struct value_style_value_list a, struct value_style_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = value_style_value_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct modes modes_clone(const struct modes *x) {
    struct modes copy = *x;
    copy.inks = value_style_value_list_clone(copy.inks);
    copy.dials = u64_list_clone(copy.dials);
    copy.dialled = u8_list_clone(copy.dialled);
    return copy;
}
bool modes_equal(const struct modes *a, const struct modes *b) {
    return a->window == b->window && a->bits == b->bits && value_style_value_list_equal(a->inks, b->inks) && u64_list_equal(a->dials, b->dials) && u8_list_equal(a->dialled, b->dialled);
}
int modes_compare(const struct modes *a, const struct modes *b) {
    int order = (a->window > b->window) - (a->window < b->window);
    if (!order) order = (a->bits > b->bits) - (a->bits < b->bits);
    if (!order) order = value_style_value_list_compare(a->inks, b->inks);
    if (!order) order = u64_list_compare(a->dials, b->dials);
    return order ? order : u8_list_compare(a->dialled, b->dialled);
}
struct dials_marks dials_marks_clone(const struct dials_marks *x) {
    struct dials_marks copy = *x;
    copy.value = u64_x8_list_clone(copy.value);
    return copy;
}
bool dials_marks_equal(const struct dials_marks *a, const struct dials_marks *b) {
    return u64_x8_list_equal(a->value, b->value);
}
int dials_marks_compare(const struct dials_marks *a, const struct dials_marks *b) {
    return u64_x8_list_compare(a->value, b->value);
}
struct dials_readers dials_readers_clone(const struct dials_readers *x) {
    struct dials_readers copy = *x;
    copy.paints = dials_marks_clone(&copy.paints);
    copy.inks = dials_marks_clone(&copy.inks);
    return copy;
}
bool dials_readers_equal(const struct dials_readers *a, const struct dials_readers *b) {
    return a->link == b->link && dials_marks_equal(&a->paints, &b->paints) && dials_marks_equal(&a->inks, &b->inks);
}
int dials_readers_compare(const struct dials_readers *a, const struct dials_readers *b) {
    int order = 0;
    if (!order) order = dials_marks_compare(&a->paints, &b->paints);
    return order ? order : dials_marks_compare(&a->inks, &b->inks);
}
struct shown_modes shown_modes_clone(const struct shown_modes *x) {
    struct shown_modes copy = *x;
    copy.modes = modes_clone(&copy.modes);
    copy.readers = dials_readers_clone(&copy.readers);
    return copy;
}
bool shown_modes_equal(const struct shown_modes *a, const struct shown_modes *b) {
    return modes_equal(&a->modes, &b->modes) && dials_readers_equal(&a->readers, &b->readers);
}
int shown_modes_compare(const struct shown_modes *a, const struct shown_modes *b) {
    int order = modes_compare(&a->modes, &b->modes);
    return order ? order : dials_readers_compare(&a->readers, &b->readers);
}
struct token_work token_work_clone(const struct token_work *x) {
    return *x;
}
bool token_work_equal(const struct token_work *a, const struct token_work *b) {
    (void)a;
    (void)b;
    return true;
}
int token_work_compare(const struct token_work *a, const struct token_work *b) {
    (void)a;
    (void)b;
    return 0;
}
struct border_grid border_grid_clone(struct border_grid x) {
    return x;
}
bool border_grid_equal(struct border_grid a, struct border_grid b) {
    return a.scale == b.scale && a.resolve == b.resolve;
}
int border_grid_compare(struct border_grid a, struct border_grid b) {
    int order = (a.scale > b.scale) - (a.scale < b.scale);
    return order ? order : 0;
}
struct border_grid_option border_grid_option_clone(struct border_grid_option x) {
    return x;
}
bool border_grid_option_equal(struct border_grid_option a, struct border_grid_option b) {
    return a.some == b.some && (!a.some || border_grid_equal(a.value, b.value));
}
int border_grid_option_compare(struct border_grid_option a, struct border_grid_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return border_grid_compare(a.value, b.value);
}
struct kept_style_list kept_style_list_clone(struct kept_style_list x) {
    struct kept_style_list copy = COPY(x);
    EACH (item, copy) *item = kept_style_clone(item);
    return copy;
}
bool kept_style_list_equal(struct kept_style_list a, struct kept_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(kept_style_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int kept_style_list_compare(struct kept_style_list a, struct kept_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = kept_style_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_layout_row_pair_option_x64_box_list u32_layout_row_pair_option_x64_box_list_clone(struct u32_layout_row_pair_option_x64_box_list x) {
    struct u32_layout_row_pair_option_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(u32_layout_row_pair_option_x64_clone((*item))) : nullptr;
    return copy;
}
bool u32_layout_row_pair_option_x64_box_list_equal(struct u32_layout_row_pair_option_x64_box_list a, struct u32_layout_row_pair_option_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_layout_row_pair_option_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u32_layout_row_pair_option_x64_box_list_compare(struct u32_layout_row_pair_option_x64_box_list a, struct u32_layout_row_pair_option_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_layout_row_pair_option_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_u32_layout_row_pair_option core_slot_pages_u32_layout_row_pair_option_clone(const struct core_slot_pages_u32_layout_row_pair_option *x) {
    struct core_slot_pages_u32_layout_row_pair_option copy = *x;
    copy.pages = u32_layout_row_pair_option_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_u32_layout_row_pair_option_equal(const struct core_slot_pages_u32_layout_row_pair_option *a, const struct core_slot_pages_u32_layout_row_pair_option *b) {
    return u32_layout_row_pair_option_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_u32_layout_row_pair_option_compare(const struct core_slot_pages_u32_layout_row_pair_option *a, const struct core_slot_pages_u32_layout_row_pair_option *b) {
    return u32_layout_row_pair_option_x64_box_list_compare(a->pages, b->pages);
}
struct paged_column_layout_row paged_column_layout_row_clone(const struct paged_column_layout_row *x) {
    struct paged_column_layout_row copy = *x;
    copy.rows = core_slot_pages_u32_layout_row_pair_option_clone(&copy.rows);
    return copy;
}
bool paged_column_layout_row_equal(const struct paged_column_layout_row *a, const struct paged_column_layout_row *b) {
    return core_slot_pages_u32_layout_row_pair_option_equal(&a->rows, &b->rows);
}
int paged_column_layout_row_compare(const struct paged_column_layout_row *a, const struct paged_column_layout_row *b) {
    return core_slot_pages_u32_layout_row_pair_option_compare(&a->rows, &b->rows);
}
struct layout_seam layout_seam_clone(const struct layout_seam *x) {
    struct layout_seam copy = *x;
    copy.named = copy.named ? BOX(named_held_clone(copy.named)) : nullptr;
    copy.insets = copy.insets ? BOX(*copy.insets) : nullptr;
    copy.modes = copy.modes ? BOX(shown_modes_clone(copy.modes)) : nullptr;
    copy.styles = kept_style_list_clone(copy.styles);
    copy.rows = paged_column_layout_row_clone(&copy.rows);
    return copy;
}
bool layout_seam_equal(const struct layout_seam *a, const struct layout_seam *b) {
    return true
#if EXACT_MARKDOWN_RUNS
        && a->markdown_runs == b->markdown_runs
#endif
        && token_work_equal(&a->token_work, &b->token_work)
        && a->column == b->column
        && body_font_equal(a->body, b->body)
        && border_grid_option_equal(a->border_grid, b->border_grid)
        && (a->named == b->named || (a->named && b->named && named_held_equal(a->named, b->named)))
        && (a->insets == b->insets || (a->insets && b->insets && insets_equal(a->insets, b->insets)))
        && (a->modes == b->modes || (a->modes && b->modes && shown_modes_equal(a->modes, b->modes)))
        && a->needs_flush == b->needs_flush
        && a->has_mount_memo == b->has_mount_memo
        && a->native_button_sizing == b->native_button_sizing
        && kept_style_list_equal(a->styles, b->styles)
        && a->oldest == b->oldest
        && a->last == b->last
        && paged_column_layout_row_equal(&a->rows, &b->rows);
}
int layout_seam_compare(const struct layout_seam *a, const struct layout_seam *b) {
    int order = 0;
#if EXACT_MARKDOWN_RUNS
    if (!order) order = 0;
#endif
    if (!order) order = token_work_compare(&a->token_work, &b->token_work);
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = body_font_compare(a->body, b->body);
    if (!order) order = border_grid_option_compare(a->border_grid, b->border_grid);
    if (!order) order = (!a->named || !b->named ? !!a->named - !!b->named : named_held_compare(a->named, b->named));
    if (!order) order = (!a->insets || !b->insets ? !!a->insets - !!b->insets : insets_compare(a->insets, b->insets));
    if (!order) order = (!a->modes || !b->modes ? !!a->modes - !!b->modes : shown_modes_compare(a->modes, b->modes));
    if (!order) order = (a->needs_flush > b->needs_flush) - (a->needs_flush < b->needs_flush);
    if (!order) order = (a->has_mount_memo > b->has_mount_memo) - (a->has_mount_memo < b->has_mount_memo);
    if (!order) order = (a->native_button_sizing > b->native_button_sizing) - (a->native_button_sizing < b->native_button_sizing);
    if (!order) order = kept_style_list_compare(a->styles, b->styles);
    if (!order) order = (a->oldest > b->oldest) - (a->oldest < b->oldest);
    if (!order) order = (a->last > b->last) - (a->last < b->last);
    if (!order) order = paged_column_layout_row_compare(&a->rows, &b->rows);
    return order;
}
struct layout_seam layout_seam_default(void) {
    return (struct layout_seam){.body = body_font_default(), .modes = BOX((struct shown_modes){}), .rows = paged_column_layout_row_default()};
}
struct button_request button_request_clone(const struct button_request *x) {
    return *x;
}
bool button_request_equal(const struct button_request *a, const struct button_request *b) {
    return u32_x2_equal(&a->configuration, &b->configuration) && slice_equal(a->title, b->title) && i32_x2_equal(&a->symbol, &b->symbol) && i32_option_equal(a->width, b->width);
}
int button_request_compare(const struct button_request *a, const struct button_request *b) {
    int order = u32_x2_compare(&a->configuration, &b->configuration);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = i32_x2_compare(&a->symbol, &b->symbol);
    return order ? order : i32_option_compare(a->width, b->width);
}
struct button_key button_key_clone(const struct button_key *x) {
    return *x;
}
bool button_key_equal(const struct button_key *a, const struct button_key *b) {
    return u32_x2_equal(&a->configuration, &b->configuration) && i32_x2_equal(&a->symbol, &b->symbol) && i32_option_equal(a->width, b->width) && slice_equal(a->title, b->title);
}
int button_key_compare(const struct button_key *a, const struct button_key *b) {
    int order = u32_x2_compare(&a->configuration, &b->configuration);
    if (!order) order = i32_x2_compare(&a->symbol, &b->symbol);
    if (!order) order = i32_option_compare(a->width, b->width);
    return order ? order : slice_compare(a->title, b->title);
}
struct button_key_measurement_map button_key_measurement_map_clone(struct button_key_measurement_map x) {
    struct button_key_measurement_map copy = COPY(x);
    return copy;
}
bool button_key_measurement_map_equal(struct button_key_measurement_map a, struct button_key_measurement_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(button_key_equal(&a.at[i].key, &b.at[i].key) && measurement_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int button_key_measurement_map_compare(struct button_key_measurement_map a, struct button_key_measurement_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = button_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = measurement_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct button_metrics button_metrics_clone(const struct button_metrics *x) {
    struct button_metrics copy = *x;
    copy.cache = button_key_measurement_map_clone(copy.cache);
    return copy;
}
bool button_metrics_equal(const struct button_metrics *a, const struct button_metrics *b) {
    return a->symbol == b->symbol && a->generation == b->generation && a->measure == b->measure && button_key_measurement_map_equal(a->cache, b->cache);
}
int button_metrics_compare(const struct button_metrics *a, const struct button_metrics *b) {
    int order = 0;
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = 0;
    return order ? order : button_key_measurement_map_compare(a->cache, b->cache);
}
struct view_regions view_regions_clone(const struct view_regions *x) {
    struct view_regions copy = *x;
    copy.measured = SHARE(copy.measured);
    return copy;
}
bool view_regions_equal(const struct view_regions *a, const struct view_regions *b) {
    return a->edges == b->edges && a->measured_edges == b->measured_edges && a->generation == b->generation && (a->measured == b->measured || (a->measured && b->measured && i32_x4_x4_equal(a->measured, b->measured))) && a->reads_guide == b->reads_guide && i32_x4_option_equal(a->guide, b->guide);
}
int view_regions_compare(const struct view_regions *a, const struct view_regions *b) {
    int order = (a->edges > b->edges) - (a->edges < b->edges);
    if (!order) order = (a->measured_edges > b->measured_edges) - (a->measured_edges < b->measured_edges);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (!a->measured || !b->measured ? !!a->measured - !!b->measured : i32_x4_x4_compare(a->measured, b->measured));
    if (!order) order = (a->reads_guide > b->reads_guide) - (a->reads_guide < b->reads_guide);
    return order ? order : i32_x4_option_compare(a->guide, b->guide);
}
struct view_report view_report_clone(const struct view_report *x) {
    return *x;
}
bool view_report_equal(const struct view_report *a, const struct view_report *b) {
    return a->generation == b->generation && a->edges == b->edges && i32_x4_x4_option_equal(a->bands, b->bands) && i32_x4_option_equal(a->guide, b->guide);
}
int view_report_compare(const struct view_report *a, const struct view_report *b) {
    int order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->edges > b->edges) - (a->edges < b->edges);
    if (!order) order = i32_x4_x4_option_compare(a->bands, b->bands);
    return order ? order : i32_x4_option_compare(a->guide, b->guide);
}
struct owner_block owner_block_clone(const struct owner_block *x) {
    return *x;
}
bool owner_block_equal(const struct owner_block *a, const struct owner_block *b) {
    return constraints_equal(a->size, b->size) && i32_x4_equal(&a->band, &b->band) && a->cover == b->cover && i32_option_equal(a->keyboard, b->keyboard) && i32_x2_equal(&a->bar, &b->bar) && a->reserved == b->reserved && i32_x2_option_equal(a->minimum_margins, b->minimum_margins) && a->first_section_top == b->first_section_top && slot_id_option_equal(a->title_scroll, b->title_scroll) && i32_option_equal(a->grouped_card_floor, b->grouped_card_floor) && i32_x4_x5_option_equal(a->regions, b->regions);
}
int owner_block_compare(const struct owner_block *a, const struct owner_block *b) {
    int order = constraints_compare(a->size, b->size);
    if (!order) order = i32_x4_compare(&a->band, &b->band);
    if (!order) order = (a->cover > b->cover) - (a->cover < b->cover);
    if (!order) order = i32_option_compare(a->keyboard, b->keyboard);
    if (!order) order = i32_x2_compare(&a->bar, &b->bar);
    if (!order) order = (a->reserved > b->reserved) - (a->reserved < b->reserved);
    if (!order) order = i32_x2_option_compare(a->minimum_margins, b->minimum_margins);
    if (!order) order = (a->first_section_top > b->first_section_top) - (a->first_section_top < b->first_section_top);
    if (!order) order = slot_id_option_compare(a->title_scroll, b->title_scroll);
    if (!order) order = i32_option_compare(a->grouped_card_floor, b->grouped_card_floor);
    return order ? order : i32_x4_x5_option_compare(a->regions, b->regions);
}
struct i64_x2_constraints_i32_x4_triple_list i64_x2_constraints_i32_x4_triple_list_clone(struct i64_x2_constraints_i32_x4_triple_list x) {
    struct i64_x2_constraints_i32_x4_triple_list copy = COPY(x);
    return copy;
}
bool i64_x2_constraints_i32_x4_triple_list_equal(struct i64_x2_constraints_i32_x4_triple_list a, struct i64_x2_constraints_i32_x4_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i64_x2_constraints_i32_x4_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int i64_x2_constraints_i32_x4_triple_list_compare(struct i64_x2_constraints_i32_x4_triple_list a, struct i64_x2_constraints_i32_x4_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i64_x2_constraints_i32_x4_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct padding_path padding_path_clone(const struct padding_path *x) {
    struct padding_path copy = *x;
    copy.value = i64_x2_constraints_i32_x4_triple_list_clone(copy.value);
    return copy;
}
bool padding_path_equal(const struct padding_path *a, const struct padding_path *b) {
    return i64_x2_constraints_i32_x4_triple_list_equal(a->value, b->value);
}
int padding_path_compare(const struct padding_path *a, const struct padding_path *b) {
    return i64_x2_constraints_i32_x4_triple_list_compare(a->value, b->value);
}
struct scroll_bounds scroll_bounds_clone(const struct scroll_bounds *x) {
    return *x;
}
bool scroll_bounds_equal(const struct scroll_bounds *a, const struct scroll_bounds *b) {
    return a->left == b->left && a->top == b->top && a->width == b->width && a->height == b->height && a->overflow_width == b->overflow_width && a->overflow_height == b->overflow_height && a->overflow_bottom == b->overflow_bottom && i32_x4_equal(&a->padding, &b->padding);
}
int scroll_bounds_compare(const struct scroll_bounds *a, const struct scroll_bounds *b) {
    int order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->top > b->top) - (a->top < b->top);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->overflow_width > b->overflow_width) - (a->overflow_width < b->overflow_width);
    if (!order) order = (a->overflow_height > b->overflow_height) - (a->overflow_height < b->overflow_height);
    if (!order) order = (a->overflow_bottom > b->overflow_bottom) - (a->overflow_bottom < b->overflow_bottom);
    return order ? order : i32_x4_compare(&a->padding, &b->padding);
}
struct layout_interior layout_interior_clone(const struct layout_interior *x) {
    return *x;
}
bool layout_interior_equal(const struct layout_interior *a, const struct layout_interior *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_INTERIOR_SCROLL:
        return scroll_bounds_equal(&a->scroll, &b->scroll);
    case LAYOUT_INTERIOR_FIELD_INSETS:
        return i32_x4_equal(&a->field_insets, &b->field_insets);
    default:
        return true;
    }
}
int layout_interior_compare(const struct layout_interior *a, const struct layout_interior *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_INTERIOR_SCROLL: {
        return scroll_bounds_compare(&a->scroll, &b->scroll);
    }
    case LAYOUT_INTERIOR_FIELD_INSETS: {
        return i32_x4_compare(&a->field_insets, &b->field_insets);
    }
    default:
        return 0;
    }
}
struct layout_interior_option layout_interior_option_clone(struct layout_interior_option x) {
    return x;
}
bool layout_interior_option_equal(struct layout_interior_option a, struct layout_interior_option b) {
    return a.some == b.some && (!a.some || layout_interior_equal(&a.value, &b.value));
}
int layout_interior_option_compare(struct layout_interior_option a, struct layout_interior_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_interior_compare(&a.value, &b.value);
}
struct layout_delta layout_delta_clone(const struct layout_delta *x) {
    return *x;
}
bool layout_delta_equal(const struct layout_delta *a, const struct layout_delta *b) {
    return slot_id_equal(a->id, b->id) && layout_seam_rect_equal(a->rect, b->rect) && a->baseline == b->baseline && a->first_line == b->first_line && a->shrunk == b->shrunk && a->participates == b->participates && layout_interior_option_equal(a->interior, b->interior);
}
int layout_delta_compare(const struct layout_delta *a, const struct layout_delta *b) {
    int order = slot_id_compare(a->id, b->id);
    if (!order) order = layout_seam_rect_compare(a->rect, b->rect);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (a->first_line > b->first_line) - (a->first_line < b->first_line);
    if (!order) order = (a->shrunk > b->shrunk) - (a->shrunk < b->shrunk);
    if (!order) order = (a->participates > b->participates) - (a->participates < b->participates);
    return order ? order : layout_interior_option_compare(a->interior, b->interior);
}
struct driver_stats driver_stats_clone(const struct driver_stats *x) {
    return *x;
}
bool driver_stats_equal(const struct driver_stats *a, const struct driver_stats *b) {
    return a->solver_work == b->solver_work && a->nodes_revalidated == b->nodes_revalidated && a->full_roots == b->full_roots && a->short_circuits == b->short_circuits && a->child_questions == b->child_questions && a->host_measurements == b->host_measurements;
}
int driver_stats_compare(const struct driver_stats *a, const struct driver_stats *b) {
    int order = (a->solver_work > b->solver_work) - (a->solver_work < b->solver_work);
    if (!order) order = (a->nodes_revalidated > b->nodes_revalidated) - (a->nodes_revalidated < b->nodes_revalidated);
    if (!order) order = (a->full_roots > b->full_roots) - (a->full_roots < b->full_roots);
    if (!order) order = (a->short_circuits > b->short_circuits) - (a->short_circuits < b->short_circuits);
    if (!order) order = (a->child_questions > b->child_questions) - (a->child_questions < b->child_questions);
    return order ? order : (a->host_measurements > b->host_measurements) - (a->host_measurements < b->host_measurements);
}
struct slot_id_size_i32_i32_tuple_list slot_id_size_i32_i32_tuple_list_clone(struct slot_id_size_i32_i32_tuple_list x) {
    struct slot_id_size_i32_i32_tuple_list copy = COPY(x);
    return copy;
}
bool slot_id_size_i32_i32_tuple_list_equal(struct slot_id_size_i32_i32_tuple_list a, struct slot_id_size_i32_i32_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_size_i32_i32_tuple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_size_i32_i32_tuple_list_compare(struct slot_id_size_i32_i32_tuple_list a, struct slot_id_size_i32_i32_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_size_i32_i32_tuple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inset_changes inset_changes_clone(const struct inset_changes *x) {
    struct inset_changes copy = *x;
    copy.changes = slot_id_size_i32_i32_tuple_list_clone(copy.changes);
    return copy;
}
bool inset_changes_equal(const struct inset_changes *a, const struct inset_changes *b) {
    return a->reads == b->reads && slot_id_size_i32_i32_tuple_list_equal(a->changes, b->changes);
}
int inset_changes_compare(const struct inset_changes *a, const struct inset_changes *b) {
    int order = (a->reads > b->reads) - (a->reads < b->reads);
    return order ? order : slot_id_size_i32_i32_tuple_list_compare(a->changes, b->changes);
}
struct font_start font_start_clone(struct font_start x) {
    return x;
}
bool font_start_equal(struct font_start a, struct font_start b) {
    return a.weight == b.weight && a.leading == b.leading && a.weight_said == b.weight_said && a.leading_kind == b.leading_kind;
}
int font_start_compare(struct font_start a, struct font_start b) {
    int order = (a.weight > b.weight) - (a.weight < b.weight);
    if (!order) order = (a.leading > b.leading) - (a.leading < b.leading);
    if (!order) order = (a.weight_said > b.weight_said) - (a.weight_said < b.weight_said);
    return order ? order : (a.leading_kind > b.leading_kind) - (a.leading_kind < b.leading_kind);
}
struct text_presentation text_presentation_clone(struct text_presentation x) {
    return x;
}
bool text_presentation_equal(struct text_presentation a, struct text_presentation b) {
    return text_face_equal(a.face, b.face) && a.presence == b.presence && font_start_equal(a.start, b.start) && a.precise_size == b.precise_size && a.alignment == b.alignment && a.weight == b.weight;
}
int text_presentation_compare(struct text_presentation a, struct text_presentation b) {
    int order = text_face_compare(a.face, b.face);
    if (!order) order = (a.presence > b.presence) - (a.presence < b.presence);
    if (!order) order = font_start_compare(a.start, b.start);
    if (!order) order = (a.precise_size > b.precise_size) - (a.precise_size < b.precise_size);
    if (!order) order = (a.alignment > b.alignment) - (a.alignment < b.alignment);
    return order ? order : (a.weight > b.weight) - (a.weight < b.weight);
}
struct calc_expr calc_expr_clone(struct calc_expr x) {
    return x;
}
bool calc_expr_equal(struct calc_expr a, struct calc_expr b) {
    return a.length == b.length && a.basis_points == b.basis_points;
}
int calc_expr_compare(struct calc_expr a, struct calc_expr b) {
    int order = (a.length > b.length) - (a.length < b.length);
    return order ? order : (a.basis_points > b.basis_points) - (a.basis_points < b.basis_points);
}
struct inset_length inset_length_clone(struct inset_length x) {
    return x;
}
bool inset_length_equal(struct inset_length a, struct inset_length b) {
    return a.adjustment == b.adjustment && a.edge == b.edge;
}
int inset_length_compare(struct inset_length a, struct inset_length b) {
    int order = (a.adjustment > b.adjustment) - (a.adjustment < b.adjustment);
    return order ? order : (a.edge > b.edge) - (a.edge < b.edge);
}
struct value_style_value value_style_value_clone(struct value_style_value x) {
    return x;
}
bool value_style_value_equal(struct value_style_value a, struct value_style_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        return a.length == b.length;
    case VALUE_STYLE_VALUE_CONTROLLER_MARGIN:
        return a.controller_margin == b.controller_margin;
    case VALUE_STYLE_VALUE_CONTROLLER_PADDING:
        return a.controller_padding.first == b.controller_padding.first && a.controller_padding.second == b.controller_padding.second;
    case VALUE_STYLE_VALUE_READABLE_INSET:
        return a.readable_inset == b.readable_inset;
    case VALUE_STYLE_VALUE_PERCENT:
        return a.percent == b.percent;
    case VALUE_STYLE_VALUE_COLOR:
        return a.color == b.color;
    case VALUE_STYLE_VALUE_COLOR_ROLE:
        return a.color_role == b.color_role;
    case VALUE_STYLE_VALUE_COLOR_PAIR:
        return u32_x2_equal(&a.color_pair, &b.color_pair);
    case VALUE_STYLE_VALUE_DISPLAY:
        return a.display == b.display;
    case VALUE_STYLE_VALUE_FLEX_DIRECTION:
        return a.flex_direction == b.flex_direction;
    case VALUE_STYLE_VALUE_ALIGN:
        return a.align == b.align;
    case VALUE_STYLE_VALUE_DIRECTION:
        return a.direction == b.direction;
    case VALUE_STYLE_VALUE_CALC:
        return calc_expr_equal(a.calc, b.calc);
    case VALUE_STYLE_VALUE_KEYWORD:
        return a.keyword == b.keyword;
    case VALUE_STYLE_VALUE_SAFE_PADDING:
        return u16_x4_equal(&a.safe_padding, &b.safe_padding);
    case VALUE_STYLE_VALUE_SAFE_ADJUSTMENT:
        return a.safe_adjustment.first == b.safe_adjustment.first && i16_x4_equal(&a.safe_adjustment.second, &b.safe_adjustment.second);
    case VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT:
        return a.controller_adjustment.first == b.controller_adjustment.first && i16_x4_equal(&a.controller_adjustment.second, &b.controller_adjustment.second);
    case VALUE_STYLE_VALUE_FACTOR:
        return a.factor == b.factor;
    case VALUE_STYLE_VALUE_NAMED_FONT:
        return a.named_font == b.named_font;
    case VALUE_STYLE_VALUE_CAPPED_FONT:
        return a.capped_font.first == b.capped_font.first && a.capped_font.second == b.capped_font.second;
    case VALUE_STYLE_VALUE_OVERLAY_WIDTH:
        return a.overlay_width == b.overlay_width;
    case VALUE_STYLE_VALUE_GRID_TRACKS:
        return a.grid_tracks == b.grid_tracks;
    case VALUE_STYLE_VALUE_INTEGER:
        return a.integer == b.integer;
    case VALUE_STYLE_VALUE_INSET:
        return inset_length_equal(a.inset, b.inset);
    case VALUE_STYLE_VALUE_EM:
        return a.em == b.em;
    case VALUE_STYLE_VALUE_POINTS:
        return a.points == b.points;
    case VALUE_STYLE_VALUE_RATIO:
        return u32_x2_equal(&a.ratio, &b.ratio);
    case VALUE_STYLE_VALUE_AUTO_RATIO:
        return u32_x2_equal(&a.auto_ratio, &b.auto_ratio);
    case VALUE_STYLE_VALUE_MATH:
        return a.math == b.math;
    case VALUE_STYLE_VALUE_MATH_PX:
        return a.math_px.first == b.math_px.first && u8_x8_equal(&a.math_px.second, &b.math_px.second);
    case VALUE_STYLE_VALUE_REM:
        return a.rem == b.rem;
    case VALUE_STYLE_VALUE_LENGTH_RAMP:
        return a.length_ramp == b.length_ramp;
    case VALUE_STYLE_VALUE_GRID_PLACEMENT:
        return u32_x2_equal(&a.grid_placement, &b.grid_placement);
    case VALUE_STYLE_VALUE_LANGUAGE:
        return language_equal(a.language, b.language);
    case VALUE_STYLE_VALUE_MODE_COLOR:
        return a.mode_color.first == b.mode_color.first && a.mode_color.second == b.mode_color.second;
    default:
        return true;
    }
}
int value_style_value_compare(struct value_style_value a, struct value_style_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case VALUE_STYLE_VALUE_LENGTH: {
        return (a.length > b.length) - (a.length < b.length);
    }
    case VALUE_STYLE_VALUE_CONTROLLER_MARGIN: {
        return (a.controller_margin > b.controller_margin) - (a.controller_margin < b.controller_margin);
    }
    case VALUE_STYLE_VALUE_CONTROLLER_PADDING: {
        int order = (a.controller_padding.first > b.controller_padding.first) - (a.controller_padding.first < b.controller_padding.first);
        return order ? order : (a.controller_padding.second > b.controller_padding.second) - (a.controller_padding.second < b.controller_padding.second);
    }
    case VALUE_STYLE_VALUE_READABLE_INSET: {
        return (a.readable_inset > b.readable_inset) - (a.readable_inset < b.readable_inset);
    }
    case VALUE_STYLE_VALUE_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    case VALUE_STYLE_VALUE_COLOR: {
        return (a.color > b.color) - (a.color < b.color);
    }
    case VALUE_STYLE_VALUE_COLOR_ROLE: {
        return (a.color_role > b.color_role) - (a.color_role < b.color_role);
    }
    case VALUE_STYLE_VALUE_COLOR_PAIR: {
        return u32_x2_compare(&a.color_pair, &b.color_pair);
    }
    case VALUE_STYLE_VALUE_DISPLAY: {
        return (a.display > b.display) - (a.display < b.display);
    }
    case VALUE_STYLE_VALUE_FLEX_DIRECTION: {
        return (a.flex_direction > b.flex_direction) - (a.flex_direction < b.flex_direction);
    }
    case VALUE_STYLE_VALUE_ALIGN: {
        return (a.align > b.align) - (a.align < b.align);
    }
    case VALUE_STYLE_VALUE_DIRECTION: {
        return (a.direction > b.direction) - (a.direction < b.direction);
    }
    case VALUE_STYLE_VALUE_CALC: {
        return calc_expr_compare(a.calc, b.calc);
    }
    case VALUE_STYLE_VALUE_KEYWORD: {
        return (a.keyword > b.keyword) - (a.keyword < b.keyword);
    }
    case VALUE_STYLE_VALUE_SAFE_PADDING: {
        return u16_x4_compare(&a.safe_padding, &b.safe_padding);
    }
    case VALUE_STYLE_VALUE_SAFE_ADJUSTMENT: {
        int order = (a.safe_adjustment.first > b.safe_adjustment.first) - (a.safe_adjustment.first < b.safe_adjustment.first);
        return order ? order : i16_x4_compare(&a.safe_adjustment.second, &b.safe_adjustment.second);
    }
    case VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT: {
        int order = (a.controller_adjustment.first > b.controller_adjustment.first) - (a.controller_adjustment.first < b.controller_adjustment.first);
        return order ? order : i16_x4_compare(&a.controller_adjustment.second, &b.controller_adjustment.second);
    }
    case VALUE_STYLE_VALUE_FACTOR: {
        return (a.factor > b.factor) - (a.factor < b.factor);
    }
    case VALUE_STYLE_VALUE_NAMED_FONT: {
        return (a.named_font > b.named_font) - (a.named_font < b.named_font);
    }
    case VALUE_STYLE_VALUE_CAPPED_FONT: {
        int order = (a.capped_font.first > b.capped_font.first) - (a.capped_font.first < b.capped_font.first);
        return order ? order : (a.capped_font.second > b.capped_font.second) - (a.capped_font.second < b.capped_font.second);
    }
    case VALUE_STYLE_VALUE_OVERLAY_WIDTH: {
        return (a.overlay_width > b.overlay_width) - (a.overlay_width < b.overlay_width);
    }
    case VALUE_STYLE_VALUE_GRID_TRACKS: {
        return (a.grid_tracks > b.grid_tracks) - (a.grid_tracks < b.grid_tracks);
    }
    case VALUE_STYLE_VALUE_INTEGER: {
        return (a.integer > b.integer) - (a.integer < b.integer);
    }
    case VALUE_STYLE_VALUE_INSET: {
        return inset_length_compare(a.inset, b.inset);
    }
    case VALUE_STYLE_VALUE_EM: {
        return (a.em > b.em) - (a.em < b.em);
    }
    case VALUE_STYLE_VALUE_POINTS: {
        return (a.points > b.points) - (a.points < b.points);
    }
    case VALUE_STYLE_VALUE_RATIO: {
        return u32_x2_compare(&a.ratio, &b.ratio);
    }
    case VALUE_STYLE_VALUE_AUTO_RATIO: {
        return u32_x2_compare(&a.auto_ratio, &b.auto_ratio);
    }
    case VALUE_STYLE_VALUE_MATH: {
        return (a.math > b.math) - (a.math < b.math);
    }
    case VALUE_STYLE_VALUE_MATH_PX: {
        int order = (a.math_px.first > b.math_px.first) - (a.math_px.first < b.math_px.first);
        return order ? order : u8_x8_compare(&a.math_px.second, &b.math_px.second);
    }
    case VALUE_STYLE_VALUE_REM: {
        return (a.rem > b.rem) - (a.rem < b.rem);
    }
    case VALUE_STYLE_VALUE_LENGTH_RAMP: {
        return (a.length_ramp > b.length_ramp) - (a.length_ramp < b.length_ramp);
    }
    case VALUE_STYLE_VALUE_GRID_PLACEMENT: {
        return u32_x2_compare(&a.grid_placement, &b.grid_placement);
    }
    case VALUE_STYLE_VALUE_LANGUAGE: {
        return language_compare(a.language, b.language);
    }
    case VALUE_STYLE_VALUE_MODE_COLOR: {
        int order = (a.mode_color.first > b.mode_color.first) - (a.mode_color.first < b.mode_color.first);
        return order ? order : (a.mode_color.second > b.mode_color.second) - (a.mode_color.second < b.mode_color.second);
    }
    default:
        return 0;
    }
}
struct value_style_value_x2 value_style_value_x2_clone(const struct value_style_value_x2 *x) {
    return *x;
}
bool value_style_value_x2_equal(const struct value_style_value_x2 *a, const struct value_style_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(value_style_value_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int value_style_value_x2_compare(const struct value_style_value_x2 *a, const struct value_style_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = value_style_value_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct value_style_value_x2_x2 value_style_value_x2_x2_clone(const struct value_style_value_x2_x2 *x) {
    return *x;
}
bool value_style_value_x2_x2_equal(const struct value_style_value_x2_x2 *a, const struct value_style_value_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(value_style_value_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int value_style_value_x2_x2_compare(const struct value_style_value_x2_x2 *a, const struct value_style_value_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = value_style_value_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct value_style_value_x4 value_style_value_x4_clone(const struct value_style_value_x4 *x) {
    return *x;
}
bool value_style_value_x4_equal(const struct value_style_value_x4 *a, const struct value_style_value_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(value_style_value_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int value_style_value_x4_compare(const struct value_style_value_x4 *a, const struct value_style_value_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = value_style_value_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct system_line system_line_clone(struct system_line x) {
    return x;
}
bool system_line_equal(struct system_line a, struct system_line b) {
    (void)a;
    (void)b;
    return true
#if EXACT_APPLE
        && a.value == b.value
#endif
        ;
}
int system_line_compare(struct system_line a, struct system_line b) {
    (void)a;
    (void)b;
    int order = 0;
#if EXACT_APPLE
    if (!order) order = (a.value > b.value) - (a.value < b.value);
#endif
    return order;
}
struct style_ir_tokens style_ir_tokens_clone(const struct style_ir_tokens *x) {
    struct style_ir_tokens copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool style_ir_tokens_equal(const struct style_ir_tokens *a, const struct style_ir_tokens *b) {
    return (a->value == b->value || (a->value && b->value && u16_value_style_value_option_pair_list_equal((*a->value), (*b->value))));
}
int style_ir_tokens_compare(const struct style_ir_tokens *a, const struct style_ir_tokens *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : u16_value_style_value_option_pair_list_compare((*a->value), (*b->value)));
}
struct computed_style computed_style_clone(const struct computed_style *x) {
    struct computed_style copy = *x;
    copy.tokens = style_ir_tokens_clone(&copy.tokens);
    return copy;
}
bool computed_style_equal(const struct computed_style *a, const struct computed_style *b) {
    return text_presentation_equal(a->text, b->text) && a->appearance == b->appearance && value_style_value_x2_x2_equal(&a->limits, &b->limits) && value_style_value_equal(a->width, b->width) && value_style_value_equal(a->height, b->height) && value_style_value_x4_equal(&a->padding, &b->padding) && value_style_value_x4_equal(&a->margin, &b->margin) && value_style_value_x2_equal(&a->gap, &b->gap) && a->justify == b->justify && a->align_content == b->align_content && a->align_self == b->align_self && u16_x2_equal(&a->overflow, &b->overflow) && value_style_value_equal(a->border, b->border) && u8_x4_equal(&a->border_style, &b->border_style) && a->overlay_edges == b->overlay_edges && u32_x4_equal(&a->border_width, &b->border_width) && a->color == b->color && a->dark == b->dark && a->mode == b->mode && a->ink == b->ink && a->font_size == b->font_size && a->direction == b->direction && a->display == b->display && a->flex_direction == b->flex_direction && a->align == b->align && a->wrap == b->wrap && a->border_box == b->border_box && a->relative == b->relative && a->position == b->position && a->opacity_u8 == b->opacity_u8 && value_style_value_x4_equal(&a->insets, &b->insets) && a->shrink_bits == b->shrink_bits && a->grow_bits == b->grow_bits && value_style_value_equal(a->flex_basis, b->flex_basis) && a->written == b->written && a->inherits == b->inherits && a->named == b->named && a->inset_hidden == b->inset_hidden && system_line_equal(a->system_line, b->system_line) && style_ir_tokens_equal(&a->tokens, &b->tokens);
}
int computed_style_compare(const struct computed_style *a, const struct computed_style *b) {
    int order = text_presentation_compare(a->text, b->text);
    if (!order) order = (a->appearance > b->appearance) - (a->appearance < b->appearance);
    if (!order) order = value_style_value_x2_x2_compare(&a->limits, &b->limits);
    if (!order) order = value_style_value_compare(a->width, b->width);
    if (!order) order = value_style_value_compare(a->height, b->height);
    if (!order) order = value_style_value_x4_compare(&a->padding, &b->padding);
    if (!order) order = value_style_value_x4_compare(&a->margin, &b->margin);
    if (!order) order = value_style_value_x2_compare(&a->gap, &b->gap);
    if (!order) order = (a->justify > b->justify) - (a->justify < b->justify);
    if (!order) order = (a->align_content > b->align_content) - (a->align_content < b->align_content);
    if (!order) order = (a->align_self > b->align_self) - (a->align_self < b->align_self);
    if (!order) order = u16_x2_compare(&a->overflow, &b->overflow);
    if (!order) order = value_style_value_compare(a->border, b->border);
    if (!order) order = u8_x4_compare(&a->border_style, &b->border_style);
    if (!order) order = (a->overlay_edges > b->overlay_edges) - (a->overlay_edges < b->overlay_edges);
    if (!order) order = u32_x4_compare(&a->border_width, &b->border_width);
    if (!order) order = (a->color > b->color) - (a->color < b->color);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->ink > b->ink) - (a->ink < b->ink);
    if (!order) order = (a->font_size > b->font_size) - (a->font_size < b->font_size);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->display > b->display) - (a->display < b->display);
    if (!order) order = (a->flex_direction > b->flex_direction) - (a->flex_direction < b->flex_direction);
    if (!order) order = (a->align > b->align) - (a->align < b->align);
    if (!order) order = (a->wrap > b->wrap) - (a->wrap < b->wrap);
    if (!order) order = (a->border_box > b->border_box) - (a->border_box < b->border_box);
    if (!order) order = (a->relative > b->relative) - (a->relative < b->relative);
    if (!order) order = (a->position > b->position) - (a->position < b->position);
    if (!order) order = (a->opacity_u8 > b->opacity_u8) - (a->opacity_u8 < b->opacity_u8);
    if (!order) order = value_style_value_x4_compare(&a->insets, &b->insets);
    if (!order) order = (a->shrink_bits > b->shrink_bits) - (a->shrink_bits < b->shrink_bits);
    if (!order) order = (a->grow_bits > b->grow_bits) - (a->grow_bits < b->grow_bits);
    if (!order) order = value_style_value_compare(a->flex_basis, b->flex_basis);
    if (!order) order = (a->written > b->written) - (a->written < b->written);
    if (!order) order = (a->inherits > b->inherits) - (a->inherits < b->inherits);
    if (!order) order = (a->named > b->named) - (a->named < b->named);
    if (!order) order = (a->inset_hidden > b->inset_hidden) - (a->inset_hidden < b->inset_hidden);
    if (!order) order = system_line_compare(a->system_line, b->system_line);
    return order ? order : style_ir_tokens_compare(&a->tokens, &b->tokens);
}
struct eligibility_box_style eligibility_box_style_clone(const struct eligibility_box_style *x) {
    struct eligibility_box_style copy = *x;
    copy.style = computed_style_clone(&copy.style);
    return copy;
}
bool eligibility_box_style_equal(const struct eligibility_box_style *a, const struct eligibility_box_style *b) {
    return computed_style_equal(&a->style, &b->style) && a->text == b->text && a->plain_text == b->plain_text && a->leaf == b->leaf && a->computed_block_offset == b->computed_block_offset && a->computed_limit == b->computed_limit && a->computed_root_edge == b->computed_root_edge;
}
int eligibility_box_style_compare(const struct eligibility_box_style *a, const struct eligibility_box_style *b) {
    int order = computed_style_compare(&a->style, &b->style);
    if (!order) order = (a->text > b->text) - (a->text < b->text);
    if (!order) order = (a->plain_text > b->plain_text) - (a->plain_text < b->plain_text);
    if (!order) order = (a->leaf > b->leaf) - (a->leaf < b->leaf);
    if (!order) order = (a->computed_block_offset > b->computed_block_offset) - (a->computed_block_offset < b->computed_block_offset);
    if (!order) order = (a->computed_limit > b->computed_limit) - (a->computed_limit < b->computed_limit);
    return order ? order : (a->computed_root_edge > b->computed_root_edge) - (a->computed_root_edge < b->computed_root_edge);
}
struct eligibility_box_style eligibility_box_style_default(void) {
    return (struct eligibility_box_style){.style = computed_style_default()};
}
struct value_style_value_option value_style_value_option_clone(struct value_style_value_option x) {
    return x;
}
bool value_style_value_option_equal(struct value_style_value_option a, struct value_style_value_option b) {
    return a.some == b.some && (!a.some || value_style_value_equal(a.value, b.value));
}
int value_style_value_option_compare(struct value_style_value_option a, struct value_style_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return value_style_value_compare(a.value, b.value);
}
struct style_prop_id_value_style_value_option_pair style_prop_id_value_style_value_option_pair_clone(struct style_prop_id_value_style_value_option_pair x) {
    return x;
}
bool style_prop_id_value_style_value_option_pair_equal(struct style_prop_id_value_style_value_option_pair a, struct style_prop_id_value_style_value_option_pair b) {
    return style_prop_id_equal(a.first, b.first) && value_style_value_option_equal(a.second, b.second);
}
int style_prop_id_value_style_value_option_pair_compare(struct style_prop_id_value_style_value_option_pair a, struct style_prop_id_value_style_value_option_pair b) {
    int order = style_prop_id_compare(a.first, b.first);
    return order ? order : value_style_value_option_compare(a.second, b.second);
}
struct style_prop_id_value_style_value_option_pair_option style_prop_id_value_style_value_option_pair_option_clone(struct style_prop_id_value_style_value_option_pair_option x) {
    return x;
}
bool style_prop_id_value_style_value_option_pair_option_equal(struct style_prop_id_value_style_value_option_pair_option a, struct style_prop_id_value_style_value_option_pair_option b) {
    return a.some == b.some && (!a.some || style_prop_id_value_style_value_option_pair_equal(a.value, b.value));
}
int style_prop_id_value_style_value_option_pair_option_compare(struct style_prop_id_value_style_value_option_pair_option a, struct style_prop_id_value_style_value_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_prop_id_value_style_value_option_pair_compare(a.value, b.value);
}
struct binding_use binding_use_clone(const struct binding_use *x) {
    return *x;
}
bool binding_use_equal(const struct binding_use *a, const struct binding_use *b) {
    return slice_equal(a->name, b->name) && style_prop_id_value_style_value_option_pair_option_equal(a->style, b->style) && bool_option_equal(a->computed, b->computed) && a->computed_block_offset == b->computed_block_offset && a->text == b->text;
}
int binding_use_compare(const struct binding_use *a, const struct binding_use *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = style_prop_id_value_style_value_option_pair_option_compare(a->style, b->style);
    if (!order) order = bool_option_compare(a->computed, b->computed);
    if (!order) order = (a->computed_block_offset > b->computed_block_offset) - (a->computed_block_offset < b->computed_block_offset);
    return order ? order : (a->text > b->text) - (a->text < b->text);
}
struct box_kind box_kind_clone(const struct box_kind *x) {
    return *x;
}
bool box_kind_equal(const struct box_kind *a, const struct box_kind *b) {
    return a->text == b->text && a->button == b->button && a->control == b->control && a->field == b->field && a->image == b->image && a->metadata == b->metadata;
}
int box_kind_compare(const struct box_kind *a, const struct box_kind *b) {
    int order = (a->text > b->text) - (a->text < b->text);
    if (!order) order = (a->button > b->button) - (a->button < b->button);
    if (!order) order = (a->control > b->control) - (a->control < b->control);
    if (!order) order = (a->field > b->field) - (a->field < b->field);
    if (!order) order = (a->image > b->image) - (a->image < b->image);
    return order ? order : (a->metadata > b->metadata) - (a->metadata < b->metadata);
}
struct box_summary box_summary_clone(struct box_summary x) {
    return x;
}
bool box_summary_equal(struct box_summary a, struct box_summary b) {
    return a.display == b.display && a.position == b.position && a.flags == b.flags;
}
int box_summary_compare(struct box_summary a, struct box_summary b) {
    int order = (a.display > b.display) - (a.display < b.display);
    if (!order) order = (a.position > b.position) - (a.position < b.position);
    return order ? order : (a.flags > b.flags) - (a.flags < b.flags);
}
struct positioned_gap positioned_gap_clone(const struct positioned_gap *x) {
    return *x;
}
bool positioned_gap_equal(const struct positioned_gap *a, const struct positioned_gap *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case POSITIONED_GAP_VIEWPORT_GEOMETRY:
        return a->viewport_geometry.constrained == b->viewport_geometry.constrained;
    default:
        return true;
    }
}
int positioned_gap_compare(const struct positioned_gap *a, const struct positioned_gap *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case POSITIONED_GAP_VIEWPORT_GEOMETRY: {
        return (a->viewport_geometry.constrained > b->viewport_geometry.constrained) - (a->viewport_geometry.constrained < b->viewport_geometry.constrained);
    }
    default:
        return 0;
    }
}
struct segment_rect segment_rect_clone(struct segment_rect x) {
    return x;
}
bool segment_rect_equal(struct segment_rect a, struct segment_rect b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
int segment_rect_compare(struct segment_rect a, struct segment_rect b) {
    int order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct segment_rect_x4 segment_rect_x4_clone(const struct segment_rect_x4 *x) {
    return *x;
}
bool segment_rect_x4_equal(const struct segment_rect_x4 *a, const struct segment_rect_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(segment_rect_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int segment_rect_x4_compare(const struct segment_rect_x4 *a, const struct segment_rect_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = segment_rect_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct env_viewport_fold env_viewport_fold_clone(const struct env_viewport_fold *x) {
    return *x;
}
bool env_viewport_fold_equal(const struct env_viewport_fold *a, const struct env_viewport_fold *b) {
    return a->posture == b->posture && a->cols == b->cols && a->rows == b->rows && a->separating == b->separating && a->hinge_x == b->hinge_x && a->hinge_w == b->hinge_w && a->hinge_y == b->hinge_y && a->hinge_h == b->hinge_h && a->segment_count == b->segment_count && segment_rect_x4_equal(&a->segments, &b->segments);
}
int env_viewport_fold_compare(const struct env_viewport_fold *a, const struct env_viewport_fold *b) {
    int order = (a->posture > b->posture) - (a->posture < b->posture);
    if (!order) order = (a->cols > b->cols) - (a->cols < b->cols);
    if (!order) order = (a->rows > b->rows) - (a->rows < b->rows);
    if (!order) order = (a->separating > b->separating) - (a->separating < b->separating);
    if (!order) order = (a->hinge_x > b->hinge_x) - (a->hinge_x < b->hinge_x);
    if (!order) order = (a->hinge_w > b->hinge_w) - (a->hinge_w < b->hinge_w);
    if (!order) order = (a->hinge_y > b->hinge_y) - (a->hinge_y < b->hinge_y);
    if (!order) order = (a->hinge_h > b->hinge_h) - (a->hinge_h < b->hinge_h);
    if (!order) order = (a->segment_count > b->segment_count) - (a->segment_count < b->segment_count);
    return order ? order : segment_rect_x4_compare(&a->segments, &b->segments);
}
struct layout_regions layout_regions_clone(const struct layout_regions *x) {
    return *x;
}
bool layout_regions_equal(const struct layout_regions *a, const struct layout_regions *b) {
    return a->present == b->present && f32_x4_x5_equal(&a->edges, &b->edges);
}
int layout_regions_compare(const struct layout_regions *a, const struct layout_regions *b) {
    int order = (a->present > b->present) - (a->present < b->present);
    return order ? order : f32_x4_x5_compare(&a->edges, &b->edges);
}
struct env_layout_env env_layout_env_clone(const struct env_layout_env *x) {
    return *x;
}
bool env_layout_env_equal(const struct env_layout_env *a, const struct env_layout_env *b) {
    return f32_x4_equal(&a->safe_area, &b->safe_area) && f32_x2_equal(&a->viewport, &b->viewport) && layout_regions_equal(&a->regions, &b->regions) && env_viewport_fold_equal(&a->fold, &b->fold) && a->keyboard_height == b->keyboard_height && a->keyboard_gap == b->keyboard_gap && f32_x4_option_equal(a->window_content, b->window_content) && f32_x4_option_equal(a->screen, b->screen) && f32_x4_option_equal(a->titlebar_area, b->titlebar_area);
}
int env_layout_env_compare(const struct env_layout_env *a, const struct env_layout_env *b) {
    int order = f32_x4_compare(&a->safe_area, &b->safe_area);
    if (!order) order = f32_x2_compare(&a->viewport, &b->viewport);
    if (!order) order = layout_regions_compare(&a->regions, &b->regions);
    if (!order) order = env_viewport_fold_compare(&a->fold, &b->fold);
    if (!order) order = (a->keyboard_height > b->keyboard_height) - (a->keyboard_height < b->keyboard_height);
    if (!order) order = (a->keyboard_gap > b->keyboard_gap) - (a->keyboard_gap < b->keyboard_gap);
    if (!order) order = f32_x4_option_compare(a->window_content, b->window_content);
    if (!order) order = f32_x4_option_compare(a->screen, b->screen);
    return order ? order : f32_x4_option_compare(a->titlebar_area, b->titlebar_area);
}
struct env_layout_env env_layout_env_default(void) {
    return (struct env_layout_env){.fold = env_viewport_fold_default()};
}
struct font_calculation font_calculation_clone(struct font_calculation x) {
    return x;
}
bool font_calculation_equal(struct font_calculation a, struct font_calculation b) {
    return a.points == b.points && a.reads_root == b.reads_root && a.reads_parent == b.reads_parent && a.reads_viewport == b.reads_viewport;
}
int font_calculation_compare(struct font_calculation a, struct font_calculation b) {
    int order = (a.points > b.points) - (a.points < b.points);
    if (!order) order = (a.reads_root > b.reads_root) - (a.reads_root < b.reads_root);
    if (!order) order = (a.reads_parent > b.reads_parent) - (a.reads_parent < b.reads_parent);
    return order ? order : (a.reads_viewport > b.reads_viewport) - (a.reads_viewport < b.reads_viewport);
}
struct font_calculator font_calculator_clone(struct font_calculator x) {
    return x;
}
bool font_calculator_equal(struct font_calculator a, struct font_calculator b) {
    return a.call == b.call;
}
int font_calculator_compare(struct font_calculator a, struct font_calculator b) {
    return 0;
}
struct font_calculator_f32_x2_pair font_calculator_f32_x2_pair_clone(const struct font_calculator_f32_x2_pair *x) {
    return *x;
}
bool font_calculator_f32_x2_pair_equal(const struct font_calculator_f32_x2_pair *a, const struct font_calculator_f32_x2_pair *b) {
    return font_calculator_equal(a->first, b->first) && f32_x2_equal(&a->second, &b->second);
}
int font_calculator_f32_x2_pair_compare(const struct font_calculator_f32_x2_pair *a, const struct font_calculator_f32_x2_pair *b) {
    int order = font_calculator_compare(a->first, b->first);
    return order ? order : f32_x2_compare(&a->second, &b->second);
}
struct font_calculator_f32_x2_pair_option font_calculator_f32_x2_pair_option_clone(struct font_calculator_f32_x2_pair_option x) {
    return x;
}
bool font_calculator_f32_x2_pair_option_equal(struct font_calculator_f32_x2_pair_option a, struct font_calculator_f32_x2_pair_option b) {
    return a.some == b.some && (!a.some || font_calculator_f32_x2_pair_equal(&a.value, &b.value));
}
int font_calculator_f32_x2_pair_option_compare(struct font_calculator_f32_x2_pair_option a, struct font_calculator_f32_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_calculator_f32_x2_pair_compare(&a.value, &b.value);
}
struct insets insets_clone(const struct insets *x) {
    return *x;
}
bool insets_equal(const struct insets *a, const struct insets *b) {
    return font_calculator_f32_x2_pair_option_equal(a->font, b->font) && i32_x4_equal(&a->values, &b->values) && env_layout_env_equal(&a->env, &b->env) && a->readers == b->readers;
}
int insets_compare(const struct insets *a, const struct insets *b) {
    int order = font_calculator_f32_x2_pair_option_compare(a->font, b->font);
    if (!order) order = i32_x4_compare(&a->values, &b->values);
    if (!order) order = env_layout_env_compare(&a->env, &b->env);
    return order ? order : 0;
}
struct slot_id_set slot_id_set_clone(struct slot_id_set x) {
    struct slot_id_set copy = COPY(x);
    return copy;
}
bool slot_id_set_equal(struct slot_id_set a, struct slot_id_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_set_compare(struct slot_id_set a, struct slot_id_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_set_x6 slot_id_set_x6_clone(const struct slot_id_set_x6 *x) {
    struct slot_id_set_x6 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slot_id_set_clone(copy.at[i]);
    return copy;
}
bool slot_id_set_x6_equal(const struct slot_id_set_x6 *a, const struct slot_id_set_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slot_id_set_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slot_id_set_x6_compare(const struct slot_id_set_x6 *a, const struct slot_id_set_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slot_id_set_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct subscribed subscribed_clone(const struct subscribed *x) {
    struct subscribed copy = *x;
    copy.value = slot_id_set_x6_clone(&copy.value);
    return copy;
}
bool subscribed_equal(const struct subscribed *a, const struct subscribed *b) {
    return slot_id_set_x6_equal(&a->value, &b->value);
}
int subscribed_compare(const struct subscribed *a, const struct subscribed *b) {
    return slot_id_set_x6_compare(&a->value, &b->value);
}
struct scroll_port scroll_port_clone(const struct scroll_port *x) {
    return *x;
}
bool scroll_port_equal(const struct scroll_port *a, const struct scroll_port *b) {
    return a->left == b->left && a->top == b->top && a->width == b->width && a->height == b->height && a->horizontal_maximum == b->horizontal_maximum && a->maximum == b->maximum && f32_x4_equal(&a->padding, &b->padding);
}
int scroll_port_compare(const struct scroll_port *a, const struct scroll_port *b) {
    int order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->top > b->top) - (a->top < b->top);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->horizontal_maximum > b->horizontal_maximum) - (a->horizontal_maximum < b->horizontal_maximum);
    if (!order) order = (a->maximum > b->maximum) - (a->maximum < b->maximum);
    return order ? order : f32_x4_compare(&a->padding, &b->padding);
}
struct point_frame point_frame_clone(struct point_frame x) {
    return x;
}
bool point_frame_equal(struct point_frame a, struct point_frame b) {
    return u32_x4_equal(&a.first, &b.first) && a.second == b.second;
}
int point_frame_compare(struct point_frame a, struct point_frame b) {
    int order = u32_x4_compare(&a.first, &b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct point_frame_option point_frame_option_clone(struct point_frame_option x) {
    return x;
}
bool point_frame_option_equal(struct point_frame_option a, struct point_frame_option b) {
    return a.some == b.some && (!a.some || point_frame_equal(a.value, b.value));
}
int point_frame_option_compare(struct point_frame_option a, struct point_frame_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return point_frame_compare(a.value, b.value);
}
struct layout_output layout_output_clone(const struct layout_output *x) {
    return *x;
}
bool layout_output_equal(const struct layout_output *a, const struct layout_output *b) {
    return point_frame_option_equal(a->precise, b->precise)
#if EXACT_TYPOGRAPHY
        && a->content_baseline == b->content_baseline
#endif
        && a->order == b->order
        && a->mode == b->mode
        && a->dial == b->dial
        && text_presentation_equal(a->text, b->text)
        && a->appearance == b->appearance
        && a->relative == b->relative
        && slot_id_option_equal(a->parent, b->parent)
        && layout_seam_rect_equal(a->rect, b->rect)
        && a->baseline == b->baseline
        && a->color == b->color
        && a->dark == b->dark
        && a->font_size == b->font_size
        && a->direction == b->direction
        && a->display == b->display;
}
int layout_output_compare(const struct layout_output *a, const struct layout_output *b) {
    int order = 0;
    if (!order) order = point_frame_option_compare(a->precise, b->precise);
#if EXACT_TYPOGRAPHY
    if (!order) order = (a->content_baseline > b->content_baseline) - (a->content_baseline < b->content_baseline);
#endif
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->dial > b->dial) - (a->dial < b->dial);
    if (!order) order = text_presentation_compare(a->text, b->text);
    if (!order) order = (a->appearance > b->appearance) - (a->appearance < b->appearance);
    if (!order) order = (a->relative > b->relative) - (a->relative < b->relative);
    if (!order) order = slot_id_option_compare(a->parent, b->parent);
    if (!order) order = layout_seam_rect_compare(a->rect, b->rect);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (a->color > b->color) - (a->color < b->color);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->font_size > b->font_size) - (a->font_size < b->font_size);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->display > b->display) - (a->display < b->display);
    return order;
}
struct border_paint border_paint_clone(const struct border_paint *x) {
    return *x;
}
bool border_paint_equal(const struct border_paint *a, const struct border_paint *b) {
    return u32_x4_equal(&a->widths, &b->widths) && u32_u32_pair_x4_equal(&a->colours, &b->colours) && a->roles == b->roles;
}
int border_paint_compare(const struct border_paint *a, const struct border_paint *b) {
    int order = u32_x4_compare(&a->widths, &b->widths);
    if (!order) order = u32_u32_pair_x4_compare(&a->colours, &b->colours);
    return order ? order : (a->roles > b->roles) - (a->roles < b->roles);
}
struct extended extended_clone(const struct extended *x) {
    return *x;
}
bool extended_equal(const struct extended *a, const struct extended *b) {
    return a->paint_body == b->paint_body
        && border_paint_equal(&a->border, &b->border)
        && scroll_bounds_equal(&a->bounds, &b->bounds)
        && typography_rows_equal(a->typography, b->typography)
        && bool_option_equal(a->interactive, b->interactive)
#if EXACT_TYPOGRAPHY
        && a->decoration == b->decoration
#endif
        && a->snap == b->snap
        && a->edge_flags == b->edge_flags;
}
int extended_compare(const struct extended *a, const struct extended *b) {
    int order = 0;
    if (!order) order = (a->paint_body > b->paint_body) - (a->paint_body < b->paint_body);
    if (!order) order = border_paint_compare(&a->border, &b->border);
    if (!order) order = scroll_bounds_compare(&a->bounds, &b->bounds);
    if (!order) order = typography_rows_compare(a->typography, b->typography);
    if (!order) order = bool_option_compare(a->interactive, b->interactive);
#if EXACT_TYPOGRAPHY
    if (!order) order = (a->decoration > b->decoration) - (a->decoration < b->decoration);
#endif
    if (!order) order = (a->snap > b->snap) - (a->snap < b->snap);
    if (!order) order = (a->edge_flags > b->edge_flags) - (a->edge_flags < b->edge_flags);
    return order;
}
struct text_run_span text_run_span_clone(const struct text_run_span *x) {
    return *x;
}
bool text_run_span_equal(const struct text_run_span *a, const struct text_run_span *b) {
    return slice_equal(a->text, b->text) && a->size == b->size && a->weight == b->weight && text_face_equal(a->face, b->face) && f32_option_equal(a->leading, b->leading) && a->letter_spacing == b->letter_spacing && a->color_rgba == b->color_rgba && a->decorations == b->decorations && language_equal(a->language, b->language);
}
int text_run_span_compare(const struct text_run_span *a, const struct text_run_span *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = text_face_compare(a->face, b->face);
    if (!order) order = f32_option_compare(a->leading, b->leading);
    if (!order) order = (a->letter_spacing > b->letter_spacing) - (a->letter_spacing < b->letter_spacing);
    if (!order) order = (a->color_rgba > b->color_rgba) - (a->color_rgba < b->color_rgba);
    if (!order) order = (a->decorations > b->decorations) - (a->decorations < b->decorations);
    return order ? order : language_compare(a->language, b->language);
}
struct i32_font_start_pair i32_font_start_pair_clone(struct i32_font_start_pair x) {
    return x;
}
bool i32_font_start_pair_equal(struct i32_font_start_pair a, struct i32_font_start_pair b) {
    return a.first == b.first && font_start_equal(a.second, b.second);
}
int i32_font_start_pair_compare(struct i32_font_start_pair a, struct i32_font_start_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : font_start_compare(a.second, b.second);
}
struct owned_text_run owned_text_run_clone(const struct owned_text_run *x) {
    return *x;
}
bool owned_text_run_equal(const struct owned_text_run *a, const struct owned_text_run *b) {
    return a->whitespace == b->whitespace && slice_equal(a->text, b->text) && a->size == b->size && a->weight == b->weight && text_face_equal(a->face, b->face) && f32_option_equal(a->leading, b->leading) && a->letter_spacing == b->letter_spacing && a->overflow_wrap == b->overflow_wrap && a->color_rgba == b->color_rgba && a->decorations == b->decorations && language_equal(a->language, b->language) && f32_x2_equal(&a->room, &b->room) && i32_font_start_pair_equal(a->own, b->own);
}
int owned_text_run_compare(const struct owned_text_run *a, const struct owned_text_run *b) {
    int order = (a->whitespace > b->whitespace) - (a->whitespace < b->whitespace);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = text_face_compare(a->face, b->face);
    if (!order) order = f32_option_compare(a->leading, b->leading);
    if (!order) order = (a->letter_spacing > b->letter_spacing) - (a->letter_spacing < b->letter_spacing);
    if (!order) order = (a->overflow_wrap > b->overflow_wrap) - (a->overflow_wrap < b->overflow_wrap);
    if (!order) order = (a->color_rgba > b->color_rgba) - (a->color_rgba < b->color_rgba);
    if (!order) order = (a->decorations > b->decorations) - (a->decorations < b->decorations);
    if (!order) order = language_compare(a->language, b->language);
    if (!order) order = f32_x2_compare(&a->room, &b->room);
    return order ? order : i32_font_start_pair_compare(a->own, b->own);
}
struct text_run_span_list text_run_span_list_clone(struct text_run_span_list x) {
    struct text_run_span_list copy = COPY(x);
    return copy;
}
bool text_run_span_list_equal(struct text_run_span_list a, struct text_run_span_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_run_span_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int text_run_span_list_compare(struct text_run_span_list a, struct text_run_span_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_run_span_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_request text_request_clone(const struct text_request *x) {
    struct text_request copy = *x;
    copy.runs = text_run_span_list_clone(copy.runs);
    return copy;
}
bool text_request_equal(const struct text_request *a, const struct text_request *b) {
    return slice_equal(a->text, b->text) && text_run_span_list_equal(a->runs, b->runs) && a->size == b->size && a->weight == b->weight && a->direction == b->direction && a->alignment == b->alignment && a->field == b->field && a->single_line_field == b->single_line_field && a->bare_field == b->bare_field && a->markdown == b->markdown && a->white_space == b->white_space && a->text_overflow == b->text_overflow && text_face_equal(a->face, b->face) && typography_rows_equal(a->typography, b->typography) && f32_option_equal(a->leading, b->leading) && a->width == b->width && a->min_content == b->min_content;
}
int text_request_compare(const struct text_request *a, const struct text_request *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = text_run_span_list_compare(a->runs, b->runs);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->alignment > b->alignment) - (a->alignment < b->alignment);
    if (!order) order = (a->field > b->field) - (a->field < b->field);
    if (!order) order = (a->single_line_field > b->single_line_field) - (a->single_line_field < b->single_line_field);
    if (!order) order = (a->bare_field > b->bare_field) - (a->bare_field < b->bare_field);
    if (!order) order = (a->markdown > b->markdown) - (a->markdown < b->markdown);
    if (!order) order = (a->white_space > b->white_space) - (a->white_space < b->white_space);
    if (!order) order = (a->text_overflow > b->text_overflow) - (a->text_overflow < b->text_overflow);
    if (!order) order = text_face_compare(a->face, b->face);
    if (!order) order = typography_rows_compare(a->typography, b->typography);
    if (!order) order = f32_option_compare(a->leading, b->leading);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    return order ? order : (a->min_content > b->min_content) - (a->min_content < b->min_content);
}
struct platform_text platform_text_clone(const struct platform_text *x) {
    return *x;
}
bool platform_text_equal(const struct platform_text *a, const struct platform_text *b) {
    return a->value == b->value;
}
int platform_text_compare(const struct platform_text *a, const struct platform_text *b) {
    return 0;
}
struct collapsed collapsed_clone(struct collapsed x) {
    return x;
}
bool collapsed_equal(struct collapsed a, struct collapsed b) {
    return a.chars == b.chars && a.words == b.words && a.in_word == b.in_word;
}
int collapsed_compare(struct collapsed a, struct collapsed b) {
    int order = (a.chars > b.chars) - (a.chars < b.chars);
    if (!order) order = (a.words > b.words) - (a.words < b.words);
    return order ? order : (a.in_word > b.in_word) - (a.in_word < b.in_word);
}
struct grid_lines grid_lines_clone(const struct grid_lines *x) {
    return *x;
}
bool grid_lines_equal(const struct grid_lines *a, const struct grid_lines *b) {
    return a->font_size == b->font_size && a->advance == b->advance && a->width == b->width && size_option_equal(a->wrap, b->wrap) && a->nowrap == b->nowrap && a->clamp == b->clamp && a->widest == b->widest && a->lines == b->lines;
}
int grid_lines_compare(const struct grid_lines *a, const struct grid_lines *b) {
    int order = (a->font_size > b->font_size) - (a->font_size < b->font_size);
    if (!order) order = (a->advance > b->advance) - (a->advance < b->advance);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = size_option_compare(a->wrap, b->wrap);
    if (!order) order = (a->nowrap > b->nowrap) - (a->nowrap < b->nowrap);
    if (!order) order = (a->clamp > b->clamp) - (a->clamp < b->clamp);
    if (!order) order = (a->widest > b->widest) - (a->widest < b->widest);
    return order ? order : (a->lines > b->lines) - (a->lines < b->lines);
}
struct slot_id_i32_x2_pair_list slot_id_i32_x2_pair_list_clone(struct slot_id_i32_x2_pair_list x) {
    struct slot_id_i32_x2_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_i32_x2_pair_list_equal(struct slot_id_i32_x2_pair_list a, struct slot_id_i32_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_i32_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_i32_x2_pair_list_compare(struct slot_id_i32_x2_pair_list a, struct slot_id_i32_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_i32_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct runs_runs runs_runs_clone(const struct runs_runs *x) {
    struct runs_runs copy = *x;
    copy.list = owned_text_run_list_clone(copy.list);
    copy.rooms = slot_id_i32_x2_pair_list_clone(copy.rooms);
    return copy;
}
bool runs_runs_equal(const struct runs_runs *a, const struct runs_runs *b) {
    return owned_text_run_list_equal(a->list, b->list) && slot_id_i32_x2_pair_list_equal(a->rooms, b->rooms);
}
int runs_runs_compare(const struct runs_runs *a, const struct runs_runs *b) {
    int order = owned_text_run_list_compare(a->list, b->list);
    return order ? order : slot_id_i32_x2_pair_list_compare(a->rooms, b->rooms);
}
struct computed_style_list computed_style_list_clone(struct computed_style_list x) {
    struct computed_style_list copy = COPY(x);
    EACH (item, copy) *item = computed_style_clone(item);
    return copy;
}
bool computed_style_list_equal(struct computed_style_list a, struct computed_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(computed_style_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int computed_style_list_compare(struct computed_style_list a, struct computed_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = computed_style_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stored_style stored_style_clone(const struct stored_style *x) {
    struct stored_style copy = *x;
    switch (copy.kind) {
    case STORED_STYLE_LOCAL:
        copy.local = computed_style_list_clone(copy.local);
        break;
    case STORED_STYLE_DRIVER:
        copy.driver = SHARE(copy.driver);
        break;
    default:
        break;
    }
    return copy;
}
bool stored_style_equal(const struct stored_style *a, const struct stored_style *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STORED_STYLE_LOCAL:
        return computed_style_list_equal(a->local, b->local);
    case STORED_STYLE_DRIVER:
        return (a->driver == b->driver || (a->driver && b->driver && computed_style_equal(a->driver, b->driver)));
    default:
        return true;
    }
}
int stored_style_compare(const struct stored_style *a, const struct stored_style *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STORED_STYLE_LOCAL: {
        return computed_style_list_compare(a->local, b->local);
    }
    case STORED_STYLE_DRIVER: {
        return (!a->driver || !b->driver ? !!a->driver - !!b->driver : computed_style_compare(a->driver, b->driver));
    }
    default:
        return 0;
    }
}
struct inline_changes inline_changes_clone(struct inline_changes x) {
    return x;
}
bool inline_changes_equal(struct inline_changes a, struct inline_changes b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case INLINE_CHANGES_OFFSETS:
        return a.offsets == b.offsets;
    default:
        return true;
    }
}
int inline_changes_compare(struct inline_changes a, struct inline_changes b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case INLINE_CHANGES_OFFSETS: {
        return (a.offsets > b.offsets) - (a.offsets < b.offsets);
    }
    default:
        return 0;
    }
}
struct host_text host_text_clone(const struct host_text *x) {
    struct host_text copy = *x;
    switch (copy.kind) {
    case HOST_TEXT_PLATFORM:
#if EXACT_APPLE
        copy.platform.values = SHARE(copy.platform.values);
#endif
        break;
    default:
        break;
    }
    return copy;
}
bool host_text_equal(const struct host_text *a, const struct host_text *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HOST_TEXT_PLATFORM:
        return platform_text_equal(&a->platform.name, &b->platform.name)
#if EXACT_APPLE
            && (a->platform.values == b->platform.values || (a->platform.values && b->platform.values && (*a->platform.values) == (*b->platform.values)))
#endif
            ;
    case HOST_TEXT_CUSTOM:
        return a->custom == b->custom;
    default:
        return true;
    }
}
int host_text_compare(const struct host_text *a, const struct host_text *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HOST_TEXT_PLATFORM: {
        int order = 0;
        if (!order) order = platform_text_compare(&a->platform.name, &b->platform.name);
#if EXACT_APPLE
        if (!order) order = (!a->platform.values || !b->platform.values ? !!a->platform.values - !!b->platform.values : ((*a->platform.values) > (*b->platform.values)) - ((*a->platform.values) < (*b->platform.values)));
#endif
        return order;
    }
    case HOST_TEXT_CUSTOM: {
        return 0;
    }
    default:
        return 0;
    }
}
struct text_source text_source_clone(const struct text_source *x) {
    struct text_source copy = *x;
    copy.host = SHARE(copy.host);
#if EXACT_BUTTON_METRICS
    copy.buttons = SHARE(copy.buttons);
#endif
    return copy;
}
bool text_source_equal(const struct text_source *a, const struct text_source *b) {
    return (a->host == b->host || (a->host && b->host && host_text_equal(a->host, b->host)))
#if EXACT_BUTTON_METRICS
        && (a->buttons == b->buttons || (a->buttons && b->buttons && button_metrics_equal(a->buttons, b->buttons)))
#endif
#if EXACT_SWITCH_CONTROL
        && i32_x2_equal(&a->switch_size, &b->switch_size)
#endif
#if EXACT_HOST_APPKIT && EXACT_SELECT_CONTROL
        && body_font_equal(a->popup_font, b->popup_font)
#endif
        ;
}
int text_source_compare(const struct text_source *a, const struct text_source *b) {
    int order = 0;
    if (!order) order = (!a->host || !b->host ? !!a->host - !!b->host : host_text_compare(a->host, b->host));
#if EXACT_BUTTON_METRICS
    if (!order) order = (!a->buttons || !b->buttons ? !!a->buttons - !!b->buttons : button_metrics_compare(a->buttons, b->buttons));
#endif
#if EXACT_SWITCH_CONTROL
    if (!order) order = i32_x2_compare(&a->switch_size, &b->switch_size);
#endif
#if EXACT_HOST_APPKIT && EXACT_SELECT_CONTROL
    if (!order) order = body_font_compare(a->popup_font, b->popup_font);
#endif
    return order;
}
struct text_source text_source_default(void) {
    return (struct text_source){
#if EXACT_HOST_APPKIT && EXACT_SELECT_CONTROL
        .popup_font = body_font_default(),
#endif
    };
}
struct layout_links layout_links_clone(const struct layout_links *x) {
    struct layout_links copy = *x;
    copy.text = text_source_clone(&copy.text);
    copy.retiring = copy.retiring ? BOX(pending_step_list_clone(*copy.retiring)) : nullptr;
    return copy;
}
bool layout_links_equal(const struct layout_links *a, const struct layout_links *b) {
    return text_source_equal(&a->text, &b->text) && a->borders == b->borders && a->driver == b->driver && (a->retiring == b->retiring || (a->retiring && b->retiring && pending_step_list_equal((*a->retiring), (*b->retiring))));
}
int layout_links_compare(const struct layout_links *a, const struct layout_links *b) {
    int order = text_source_compare(&a->text, &b->text);
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : (!a->retiring || !b->retiring ? !!a->retiring - !!b->retiring : pending_step_list_compare((*a->retiring), (*b->retiring)));
}
struct layout_links layout_links_default(void) {
    return (struct layout_links){.text = text_source_default()};
}
struct env_layout_env_option env_layout_env_option_clone(struct env_layout_env_option x) {
    return x;
}
bool env_layout_env_option_equal(struct env_layout_env_option a, struct env_layout_env_option b) {
    return a.some == b.some && (!a.some || env_layout_env_equal(&a.value, &b.value));
}
int env_layout_env_option_compare(struct env_layout_env_option a, struct env_layout_env_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return env_layout_env_compare(&a.value, &b.value);
}
struct font_column font_column_clone(struct font_column x) {
    return x;
}
bool font_column_equal(struct font_column a, struct font_column b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && named_named_equal(a.second, b.second)));
}
int font_column_compare(struct font_column a, struct font_column b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : named_named_compare(a.second, b.second));
}
struct session_inputs session_inputs_clone(const struct session_inputs *x) {
    struct session_inputs copy = *x;
#if EXACT_BUTTON_METRICS
    copy.buttons = SHARE(copy.buttons);
#endif
#if EXACT_APPLE
    copy.pixels = SHARE(copy.pixels);
#endif
    return copy;
}
bool session_inputs_equal(const struct session_inputs *a, const struct session_inputs *b) {
    return true
#if EXACT_MARKDOWN_RUNS
        && a->markdown_runs == b->markdown_runs
#endif
        && f32_x2_option_equal(a->viewport_points, b->viewport_points)
        && i32_x4_equal(&a->insets, &b->insets)
        && env_layout_env_option_equal(a->layout_env, b->layout_env)
        && a->viewport_preferences == b->viewport_preferences
        && a->id == b->id
        && a->measure == b->measure
#if EXACT_BUTTON_METRICS
        && (a->buttons == b->buttons || (a->buttons && b->buttons && button_metrics_equal(a->buttons, b->buttons)))
#endif
#if EXACT_SWITCH_CONTROL
        && i32_x2_option_equal(a->switch_size, b->switch_size)
#endif
        && font_column_equal(a->column, b->column)
        && body_font_equal(a->body, b->body)
        && border_grid_option_equal(a->border_grid, b->border_grid)
#if EXACT_APPLE
        && (a->pixels == b->pixels || (a->pixels && b->pixels && (*a->pixels) == (*b->pixels)))
#endif
        && a->driver == b->driver
        && a->native_button_sizing == b->native_button_sizing
#if EXACT_TIER2_TEXT
        && a->driver_instance == b->driver_instance
        && a->shaper_attach == b->shaper_attach
#endif
        ;
}
int session_inputs_compare(const struct session_inputs *a, const struct session_inputs *b) {
    int order = 0;
#if EXACT_MARKDOWN_RUNS
    if (!order) order = 0;
#endif
    if (!order) order = f32_x2_option_compare(a->viewport_points, b->viewport_points);
    if (!order) order = i32_x4_compare(&a->insets, &b->insets);
    if (!order) order = env_layout_env_option_compare(a->layout_env, b->layout_env);
    if (!order) order = (a->viewport_preferences > b->viewport_preferences) - (a->viewport_preferences < b->viewport_preferences);
    if (!order) order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = 0;
#if EXACT_BUTTON_METRICS
    if (!order) order = (!a->buttons || !b->buttons ? !!a->buttons - !!b->buttons : button_metrics_compare(a->buttons, b->buttons));
#endif
#if EXACT_SWITCH_CONTROL
    if (!order) order = i32_x2_option_compare(a->switch_size, b->switch_size);
#endif
    if (!order) order = font_column_compare(a->column, b->column);
    if (!order) order = body_font_compare(a->body, b->body);
    if (!order) order = border_grid_option_compare(a->border_grid, b->border_grid);
#if EXACT_APPLE
    if (!order) order = (!a->pixels || !b->pixels ? !!a->pixels - !!b->pixels : ((*a->pixels) > (*b->pixels)) - ((*a->pixels) < (*b->pixels)));
#endif
    if (!order) order = 0;
    if (!order) order = (a->native_button_sizing > b->native_button_sizing) - (a->native_button_sizing < b->native_button_sizing);
#if EXACT_TIER2_TEXT
    if (!order) order = 0;
    if (!order) order = 0;
#endif
    return order;
}
struct slot_id_u64_pair_list slot_id_u64_pair_list_clone(struct slot_id_u64_pair_list x) {
    struct slot_id_u64_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_u64_pair_list_equal(struct slot_id_u64_pair_list a, struct slot_id_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_u64_pair_list_compare(struct slot_id_u64_pair_list a, struct slot_id_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_scene_delta_text_map slot_id_scene_delta_text_map_clone(struct slot_id_scene_delta_text_map x) {
    struct slot_id_scene_delta_text_map copy = COPY(x);
    return copy;
}
bool slot_id_scene_delta_text_map_equal(struct slot_id_scene_delta_text_map a, struct slot_id_scene_delta_text_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && scene_delta_text_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_scene_delta_text_map_compare(struct slot_id_scene_delta_text_map a, struct slot_id_scene_delta_text_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = scene_delta_text_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u32_map slot_id_u32_map_clone(struct slot_id_u32_map x) {
    struct slot_id_u32_map copy = COPY(x);
    return copy;
}
bool slot_id_u32_map_equal(struct slot_id_u32_map a, struct slot_id_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slot_id_u32_map_compare(struct slot_id_u32_map a, struct slot_id_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct split_sites split_sites_clone(const struct split_sites *x) {
    struct split_sites copy = *x;
    copy.keyed = slot_id_u64_pair_list_clone(copy.keyed);
    copy.presentations = slot_id_scene_delta_text_map_clone(copy.presentations);
    copy.placeholders = slot_id_list_clone(copy.placeholders);
    copy.widths = slot_id_u32_map_clone(copy.widths);
    copy.outlets = slot_id_list_clone(copy.outlets);
    return copy;
}
bool split_sites_equal(const struct split_sites *a, const struct split_sites *b) {
    return slot_id_u64_pair_list_equal(a->keyed, b->keyed) && slot_id_scene_delta_text_map_equal(a->presentations, b->presentations) && slot_id_list_equal(a->placeholders, b->placeholders) && slot_id_u32_map_equal(a->widths, b->widths) && slot_id_list_equal(a->outlets, b->outlets);
}
int split_sites_compare(const struct split_sites *a, const struct split_sites *b) {
    int order = slot_id_u64_pair_list_compare(a->keyed, b->keyed);
    if (!order) order = slot_id_scene_delta_text_map_compare(a->presentations, b->presentations);
    if (!order) order = slot_id_list_compare(a->placeholders, b->placeholders);
    if (!order) order = slot_id_u32_map_compare(a->widths, b->widths);
    return order ? order : slot_id_list_compare(a->outlets, b->outlets);
}
struct core_verdict core_verdict_clone(struct core_verdict x) {
    return x;
}
bool core_verdict_equal(struct core_verdict a, struct core_verdict b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORE_VERDICT_DOOR:
        return a.door == b.door;
    case CORE_VERDICT_REFUSED:
        return refusal_cause_equal(a.refused, b.refused);
    default:
        return true;
    }
}
int core_verdict_compare(struct core_verdict a, struct core_verdict b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORE_VERDICT_DOOR: {
        return (a.door > b.door) - (a.door < b.door);
    }
    case CORE_VERDICT_REFUSED: {
        return refusal_cause_compare(a.refused, b.refused);
    }
    default:
        return 0;
    }
}
struct meta_x64_box_list meta_x64_box_list_clone(struct meta_x64_box_list x) {
    struct meta_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool meta_x64_box_list_equal(struct meta_x64_box_list a, struct meta_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && meta_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int meta_x64_box_list_compare(struct meta_x64_box_list a, struct meta_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : meta_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_meta core_slot_pages_meta_clone(const struct core_slot_pages_meta *x) {
    struct core_slot_pages_meta copy = *x;
    copy.pages = meta_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_meta_equal(const struct core_slot_pages_meta *a, const struct core_slot_pages_meta *b) {
    return meta_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_meta_compare(const struct core_slot_pages_meta *a, const struct core_slot_pages_meta *b) {
    return meta_x64_box_list_compare(a->pages, b->pages);
}
struct frozen frozen_clone(const struct frozen *x) {
    return *x;
}
bool frozen_equal(const struct frozen *a, const struct frozen *b) {
    return a->epoch == b->epoch && a->first_plus_one == b->first_plus_one && a->last == b->last;
}
int frozen_compare(const struct frozen *a, const struct frozen *b) {
    int order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    if (!order) order = (a->first_plus_one > b->first_plus_one) - (a->first_plus_one < b->first_plus_one);
    return order ? order : (a->last > b->last) - (a->last < b->last);
}
struct frozen_option frozen_option_clone(struct frozen_option x) {
    return x;
}
bool frozen_option_equal(struct frozen_option a, struct frozen_option b) {
    return a.some == b.some && (!a.some || frozen_equal(&a.value, &b.value));
}
int frozen_option_compare(struct frozen_option a, struct frozen_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return frozen_compare(&a.value, &b.value);
}
struct slot_allocator slot_allocator_clone(const struct slot_allocator *x) {
    struct slot_allocator copy = *x;
    copy.rows = core_slot_pages_meta_clone(&copy.rows);
    copy.removed = copy.removed ? BOX(*copy.removed) : nullptr;
    return copy;
}
bool slot_allocator_equal(const struct slot_allocator *a, const struct slot_allocator *b) {
    return heads_equal(&a->heads, &b->heads) && core_slot_pages_meta_equal(&a->rows, &b->rows) && frozen_option_equal(a->frozen, b->frozen) && (a->removed == b->removed || (a->removed && b->removed && removed_pages_x1_equal(a->removed, b->removed)));
}
int slot_allocator_compare(const struct slot_allocator *a, const struct slot_allocator *b) {
    int order = heads_compare(&a->heads, &b->heads);
    if (!order) order = core_slot_pages_meta_compare(&a->rows, &b->rows);
    if (!order) order = frozen_option_compare(a->frozen, b->frozen);
    return order ? order : (!a->removed || !b->removed ? !!a->removed - !!b->removed : removed_pages_x1_compare(a->removed, b->removed));
}
struct slot_allocator slot_allocator_default(void) {
    return (struct slot_allocator){.rows = core_slot_pages_meta_default()};
}
struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list_clone(struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list x) {
    struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(u32_scene_delta_text_properties_properties_pair_pair_option_x64_clone((*item))) : nullptr;
    return copy;
}
bool u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list_equal(struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list a, struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_scene_delta_text_properties_properties_pair_pair_option_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list_compare(struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list a, struct u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_scene_delta_text_properties_properties_pair_pair_option_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_clone(const struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *x) {
    struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option copy = *x;
    copy.pages = u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_equal(const struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *a, const struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *b) {
    return u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_compare(const struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *a, const struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *b) {
    return u32_scene_delta_text_properties_properties_pair_pair_option_x64_box_list_compare(a->pages, b->pages);
}
struct paged_column_scene_delta_text_properties_properties_pair paged_column_scene_delta_text_properties_properties_pair_clone(const struct paged_column_scene_delta_text_properties_properties_pair *x) {
    struct paged_column_scene_delta_text_properties_properties_pair copy = *x;
    copy.rows = core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_clone(&copy.rows);
    return copy;
}
bool paged_column_scene_delta_text_properties_properties_pair_equal(const struct paged_column_scene_delta_text_properties_properties_pair *a, const struct paged_column_scene_delta_text_properties_properties_pair *b) {
    return core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_equal(&a->rows, &b->rows);
}
int paged_column_scene_delta_text_properties_properties_pair_compare(const struct paged_column_scene_delta_text_properties_properties_pair *a, const struct paged_column_scene_delta_text_properties_properties_pair *b) {
    return core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_compare(&a->rows, &b->rows);
}
struct property_storage property_storage_clone(const struct property_storage *x) {
    return *x;
}
bool property_storage_equal(const struct property_storage *a, const struct property_storage *b) {
    return a->pool == b->pool;
}
int property_storage_compare(const struct property_storage *a, const struct property_storage *b) {
    return (a->pool > b->pool) - (a->pool < b->pool);
}
struct positions_option positions_option_clone(struct positions_option x) {
    struct positions_option copy = x;
    if (copy.some) copy.value = positions_clone(&copy.value);
    return copy;
}
bool positions_option_equal(struct positions_option a, struct positions_option b) {
    return a.some == b.some && (!a.some || positions_equal(&a.value, &b.value));
}
int positions_option_compare(struct positions_option a, struct positions_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return positions_compare(&a.value, &b.value);
}
struct scene_delta_link_text_node scene_delta_link_text_node_clone(const struct scene_delta_link_text_node *x) {
    struct scene_delta_link_text_node copy = *x;
    copy.page = SHARE(copy.page);
    return copy;
}
bool scene_delta_link_text_node_equal(const struct scene_delta_link_text_node *a, const struct scene_delta_link_text_node *b) {
    return (a->page == b->page || (a->page && b->page && scene_delta_page_text_node_equal(a->page, b->page))) && a->len == b->len && a->shift == b->shift;
}
int scene_delta_link_text_node_compare(const struct scene_delta_link_text_node *a, const struct scene_delta_link_text_node *b) {
    int order = (!a->page || !b->page ? !!a->page - !!b->page : scene_delta_page_text_node_compare(a->page, b->page));
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : (a->shift > b->shift) - (a->shift < b->shift);
}
struct scene_delta_link_text_node_option scene_delta_link_text_node_option_clone(struct scene_delta_link_text_node_option x) {
    struct scene_delta_link_text_node_option copy = x;
    if (copy.some) copy.value = scene_delta_link_text_node_clone(&copy.value);
    return copy;
}
bool scene_delta_link_text_node_option_equal(struct scene_delta_link_text_node_option a, struct scene_delta_link_text_node_option b) {
    return a.some == b.some && (!a.some || scene_delta_link_text_node_equal(&a.value, &b.value));
}
int scene_delta_link_text_node_option_compare(struct scene_delta_link_text_node_option a, struct scene_delta_link_text_node_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_link_text_node_compare(&a.value, &b.value);
}
struct scene_delta_tree_text_node scene_delta_tree_text_node_clone(const struct scene_delta_tree_text_node *x) {
    struct scene_delta_tree_text_node copy = *x;
    copy.root = scene_delta_link_text_node_option_clone(copy.root);
    return copy;
}
bool scene_delta_tree_text_node_equal(const struct scene_delta_tree_text_node *a, const struct scene_delta_tree_text_node *b) {
    return scene_delta_link_text_node_option_equal(a->root, b->root);
}
int scene_delta_tree_text_node_compare(const struct scene_delta_tree_text_node *a, const struct scene_delta_tree_text_node *b) {
    return scene_delta_link_text_node_option_compare(a->root, b->root);
}
struct node_sets node_sets_clone(const struct node_sets *x) {
    struct node_sets copy = *x;
    copy.root = SHARE(copy.root);
    return copy;
}
bool node_sets_equal(const struct node_sets *a, const struct node_sets *b) {
    return (a->root == b->root || (a->root && b->root && dir_equal(a->root, b->root)));
}
int node_sets_compare(const struct node_sets *a, const struct node_sets *b) {
    return (!a->root || !b->root ? !!a->root - !!b->root : dir_compare(a->root, b->root));
}
struct node_sets_option node_sets_option_clone(struct node_sets_option x) {
    struct node_sets_option copy = x;
    if (copy.some) copy.value = node_sets_clone(&copy.value);
    return copy;
}
bool node_sets_option_equal(struct node_sets_option a, struct node_sets_option b) {
    return a.some == b.some && (!a.some || node_sets_equal(&a.value, &b.value));
}
int node_sets_option_compare(struct node_sets_option a, struct node_sets_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_sets_compare(&a.value, &b.value);
}
struct reader_projection reader_projection_clone(const struct reader_projection *x) {
    struct reader_projection copy = *x;
#if EXACT_POSITIONS
    copy.positions = positions_option_clone(copy.positions);
#endif
    copy.nodes = scene_delta_tree_text_node_clone(&copy.nodes);
    copy.sets = node_sets_option_clone(copy.sets);
    copy.orders = directory_directory_child_order_clone(&copy.orders);
    copy.extended = directory_directory_extended_clone(&copy.extended);
    copy.numbers = directory_directory_slot_id_clone(&copy.numbers);
    return copy;
}
bool reader_projection_equal(const struct reader_projection *a, const struct reader_projection *b) {
    return true
#if EXACT_POSITIONS
        && positions_option_equal(a->positions, b->positions)
#endif
        && a->epoch == b->epoch
        && scene_delta_tree_text_node_equal(&a->nodes, &b->nodes)
        && node_sets_option_equal(a->sets, b->sets)
        && directory_directory_child_order_equal(&a->orders, &b->orders)
        && directory_directory_extended_equal(&a->extended, &b->extended)
        && directory_directory_slot_id_equal(&a->numbers, &b->numbers);
}
int reader_projection_compare(const struct reader_projection *a, const struct reader_projection *b) {
    int order = 0;
#if EXACT_POSITIONS
    if (!order) order = positions_option_compare(a->positions, b->positions);
#endif
    if (!order) order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    if (!order) order = scene_delta_tree_text_node_compare(&a->nodes, &b->nodes);
    if (!order) order = node_sets_option_compare(a->sets, b->sets);
    if (!order) order = directory_directory_child_order_compare(&a->orders, &b->orders);
    if (!order) order = directory_directory_extended_compare(&a->extended, &b->extended);
    if (!order) order = directory_directory_slot_id_compare(&a->numbers, &b->numbers);
    return order;
}
struct reader_projection reader_projection_default(void) {
    return (struct reader_projection){.nodes = scene_delta_tree_text_node_default(), .orders = directory_directory_child_order_default(), .extended = directory_directory_extended_default(), .numbers = directory_directory_slot_id_default()};
}
struct scene_delta_link_edit_record scene_delta_link_edit_record_clone(const struct scene_delta_link_edit_record *x) {
    struct scene_delta_link_edit_record copy = *x;
    copy.page = SHARE(copy.page);
    return copy;
}
bool scene_delta_link_edit_record_equal(const struct scene_delta_link_edit_record *a, const struct scene_delta_link_edit_record *b) {
    return (a->page == b->page || (a->page && b->page && scene_delta_page_edit_record_equal(a->page, b->page))) && a->len == b->len && a->shift == b->shift;
}
int scene_delta_link_edit_record_compare(const struct scene_delta_link_edit_record *a, const struct scene_delta_link_edit_record *b) {
    int order = (!a->page || !b->page ? !!a->page - !!b->page : scene_delta_page_edit_record_compare(a->page, b->page));
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : (a->shift > b->shift) - (a->shift < b->shift);
}
struct scene_delta_link_edit_record_option scene_delta_link_edit_record_option_clone(struct scene_delta_link_edit_record_option x) {
    struct scene_delta_link_edit_record_option copy = x;
    if (copy.some) copy.value = scene_delta_link_edit_record_clone(&copy.value);
    return copy;
}
bool scene_delta_link_edit_record_option_equal(struct scene_delta_link_edit_record_option a, struct scene_delta_link_edit_record_option b) {
    return a.some == b.some && (!a.some || scene_delta_link_edit_record_equal(&a.value, &b.value));
}
int scene_delta_link_edit_record_option_compare(struct scene_delta_link_edit_record_option a, struct scene_delta_link_edit_record_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_link_edit_record_compare(&a.value, &b.value);
}
struct scene_delta_tree_edit_record scene_delta_tree_edit_record_clone(const struct scene_delta_tree_edit_record *x) {
    struct scene_delta_tree_edit_record copy = *x;
    copy.root = scene_delta_link_edit_record_option_clone(copy.root);
    return copy;
}
bool scene_delta_tree_edit_record_equal(const struct scene_delta_tree_edit_record *a, const struct scene_delta_tree_edit_record *b) {
    return scene_delta_link_edit_record_option_equal(a->root, b->root);
}
int scene_delta_tree_edit_record_compare(const struct scene_delta_tree_edit_record *a, const struct scene_delta_tree_edit_record *b) {
    return scene_delta_link_edit_record_option_compare(a->root, b->root);
}
struct scene_delta_link_pending_splices scene_delta_link_pending_splices_clone(const struct scene_delta_link_pending_splices *x) {
    struct scene_delta_link_pending_splices copy = *x;
    copy.page = SHARE(copy.page);
    return copy;
}
bool scene_delta_link_pending_splices_equal(const struct scene_delta_link_pending_splices *a, const struct scene_delta_link_pending_splices *b) {
    return (a->page == b->page || (a->page && b->page && scene_delta_page_pending_splices_equal(a->page, b->page))) && a->len == b->len && a->shift == b->shift;
}
int scene_delta_link_pending_splices_compare(const struct scene_delta_link_pending_splices *a, const struct scene_delta_link_pending_splices *b) {
    int order = (!a->page || !b->page ? !!a->page - !!b->page : scene_delta_page_pending_splices_compare(a->page, b->page));
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : (a->shift > b->shift) - (a->shift < b->shift);
}
struct scene_delta_link_pending_splices_option scene_delta_link_pending_splices_option_clone(struct scene_delta_link_pending_splices_option x) {
    struct scene_delta_link_pending_splices_option copy = x;
    if (copy.some) copy.value = scene_delta_link_pending_splices_clone(&copy.value);
    return copy;
}
bool scene_delta_link_pending_splices_option_equal(struct scene_delta_link_pending_splices_option a, struct scene_delta_link_pending_splices_option b) {
    return a.some == b.some && (!a.some || scene_delta_link_pending_splices_equal(&a.value, &b.value));
}
int scene_delta_link_pending_splices_option_compare(struct scene_delta_link_pending_splices_option a, struct scene_delta_link_pending_splices_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_link_pending_splices_compare(&a.value, &b.value);
}
struct scene_delta_tree_pending_splices scene_delta_tree_pending_splices_clone(const struct scene_delta_tree_pending_splices *x) {
    struct scene_delta_tree_pending_splices copy = *x;
    copy.root = scene_delta_link_pending_splices_option_clone(copy.root);
    return copy;
}
bool scene_delta_tree_pending_splices_equal(const struct scene_delta_tree_pending_splices *a, const struct scene_delta_tree_pending_splices *b) {
    return scene_delta_link_pending_splices_option_equal(a->root, b->root);
}
int scene_delta_tree_pending_splices_compare(const struct scene_delta_tree_pending_splices *a, const struct scene_delta_tree_pending_splices *b) {
    return scene_delta_link_pending_splices_option_compare(a->root, b->root);
}
struct scene_delta_tree_pending_splices_option scene_delta_tree_pending_splices_option_clone(struct scene_delta_tree_pending_splices_option x) {
    struct scene_delta_tree_pending_splices_option copy = x;
    if (copy.some) copy.value = scene_delta_tree_pending_splices_clone(&copy.value);
    return copy;
}
bool scene_delta_tree_pending_splices_option_equal(struct scene_delta_tree_pending_splices_option a, struct scene_delta_tree_pending_splices_option b) {
    return a.some == b.some && (!a.some || scene_delta_tree_pending_splices_equal(&a.value, &b.value));
}
int scene_delta_tree_pending_splices_option_compare(struct scene_delta_tree_pending_splices_option a, struct scene_delta_tree_pending_splices_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_tree_pending_splices_compare(&a.value, &b.value);
}
struct scene_delta_pending scene_delta_pending_clone(const struct scene_delta_pending *x) {
    struct scene_delta_pending copy = *x;
#if EXACT_POSITIONS
    copy.positions = positions_option_clone(copy.positions);
#endif
    copy.edits = scene_delta_tree_edit_record_clone(&copy.edits);
    copy.children = scene_delta_tree_pending_splices_option_clone(copy.children);
    return copy;
}
bool scene_delta_pending_equal(const struct scene_delta_pending *a, const struct scene_delta_pending *b) {
    return true
#if EXACT_POSITIONS
        && positions_option_equal(a->positions, b->positions)
#endif
        && a->updates == b->updates
        && a->updated_slots == b->updated_slots
        && scene_delta_tree_edit_record_equal(&a->edits, &b->edits)
        && scene_delta_tree_pending_splices_option_equal(a->children, b->children)
        && a->bytes == b->bytes;
}
int scene_delta_pending_compare(const struct scene_delta_pending *a, const struct scene_delta_pending *b) {
    int order = 0;
#if EXACT_POSITIONS
    if (!order) order = positions_option_compare(a->positions, b->positions);
#endif
    if (!order) order = (a->updates > b->updates) - (a->updates < b->updates);
    if (!order) order = (a->updated_slots > b->updated_slots) - (a->updated_slots < b->updated_slots);
    if (!order) order = scene_delta_tree_edit_record_compare(&a->edits, &b->edits);
    if (!order) order = scene_delta_tree_pending_splices_option_compare(a->children, b->children);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    return order;
}
struct scene_delta_pending scene_delta_pending_default(void) {
    return (struct scene_delta_pending){.edits = scene_delta_tree_edit_record_default()};
}
struct scene_delta_scene scene_delta_scene_clone(const struct scene_delta_scene *x) {
    struct scene_delta_scene copy = *x;
    copy.reader = reader_projection_clone(&copy.reader);
    copy.pending = scene_delta_pending_clone(&copy.pending);
    return copy;
}
bool scene_delta_scene_equal(const struct scene_delta_scene *a, const struct scene_delta_scene *b) {
    return reader_projection_equal(&a->reader, &b->reader) && a->acked == b->acked && u64_option_equal(a->flight, b->flight) && scene_delta_pending_equal(&a->pending, &b->pending);
}
int scene_delta_scene_compare(const struct scene_delta_scene *a, const struct scene_delta_scene *b) {
    int order = reader_projection_compare(&a->reader, &b->reader);
    if (!order) order = (a->acked > b->acked) - (a->acked < b->acked);
    if (!order) order = u64_option_compare(a->flight, b->flight);
    return order ? order : scene_delta_pending_compare(&a->pending, &b->pending);
}
struct scene_delta_scene scene_delta_scene_default(void) {
    return (struct scene_delta_scene){.reader = reader_projection_default(), .pending = scene_delta_pending_default()};
}
struct core_slot_pages_u32_size_pair_option core_slot_pages_u32_size_pair_option_clone(const struct core_slot_pages_u32_size_pair_option *x) {
    struct core_slot_pages_u32_size_pair_option copy = *x;
    copy.pages = u32_size_pair_option_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_u32_size_pair_option_equal(const struct core_slot_pages_u32_size_pair_option *a, const struct core_slot_pages_u32_size_pair_option *b) {
    return u32_size_pair_option_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_u32_size_pair_option_compare(const struct core_slot_pages_u32_size_pair_option *a, const struct core_slot_pages_u32_size_pair_option *b) {
    return u32_size_pair_option_x64_box_list_compare(a->pages, b->pages);
}
struct paged_column_size paged_column_size_clone(const struct paged_column_size *x) {
    struct paged_column_size copy = *x;
    copy.rows = core_slot_pages_u32_size_pair_option_clone(&copy.rows);
    return copy;
}
bool paged_column_size_equal(const struct paged_column_size *a, const struct paged_column_size *b) {
    return core_slot_pages_u32_size_pair_option_equal(&a->rows, &b->rows);
}
int paged_column_size_compare(const struct paged_column_size *a, const struct paged_column_size *b) {
    return core_slot_pages_u32_size_pair_option_compare(&a->rows, &b->rows);
}
struct table_work_table_work table_work_table_work_clone(const struct table_work_table_work *x) {
    return *x;
}
bool table_work_table_work_equal(const struct table_work_table_work *a, const struct table_work_table_work *b) {
    (void)a;
    (void)b;
    return true;
}
int table_work_table_work_compare(const struct table_work_table_work *a, const struct table_work_table_work *b) {
    (void)a;
    (void)b;
    return 0;
}
struct core_session core_session_clone(const struct core_session *x) {
    struct core_session copy = *x;
    copy.keyed = keyed_collections_clone(&copy.keyed);
    copy.layout = layout_seam_clone(&copy.layout);
    copy.layout_links = layout_links_clone(&copy.layout_links);
    copy.refused_box = copy.refused_box ? BOX(slot_id_core_fault_slice_triple_keyed_row_option_pair_x1_clone(copy.refused_box)) : nullptr;
    copy.demand = demand_graph_clone(&copy.demand);
    copy.evaluation = demand_turn_clone(&copy.evaluation);
    copy.door = completion_door_clone(&copy.door);
    copy.arena = slot_allocator_clone(&copy.arena);
    copy.nodes = paged_column_scene_delta_text_properties_properties_pair_clone(&copy.nodes);
    copy.scene = scene_delta_scene_clone(&copy.scene);
    copy.scratch = turn_scratch_clone(&copy.scratch);
    copy.staged_text = paged_column_size_clone(&copy.staged_text);
    copy.protocol = pre_admission_reserve_clone(&copy.protocol);
    copy.effects = u64_list_clone(copy.effects);
    copy.timers = capability_record_list_clone(copy.timers);
    copy.text_bindings = directory_directory_demand_cell_id_list_clone(&copy.text_bindings);
    return copy;
}
bool core_session_equal(const struct core_session *a, const struct core_session *b) {
    return keyed_collections_equal(&a->keyed, &b->keyed) && layout_seam_equal(&a->layout, &b->layout) && layout_links_equal(&a->layout_links, &b->layout_links) && (a->refused_box == b->refused_box || (a->refused_box && b->refused_box && slot_id_core_fault_slice_triple_keyed_row_option_pair_x1_equal(a->refused_box, b->refused_box))) && demand_graph_equal(&a->demand, &b->demand) && demand_turn_equal(&a->evaluation, &b->evaluation) && completion_door_equal(&a->door, &b->door) && slot_allocator_equal(&a->arena, &b->arena) && paged_column_scene_delta_text_properties_properties_pair_equal(&a->nodes, &b->nodes) && property_storage_equal(&a->properties, &b->properties) && scene_delta_scene_equal(&a->scene, &b->scene) && turn_scratch_equal(&a->scratch, &b->scratch) && paged_column_size_equal(&a->staged_text, &b->staged_text) && pre_admission_reserve_equal(&a->protocol, &b->protocol) && a->refusal_end == b->refusal_end && a->settled_records == b->settled_records && u64_list_equal(a->effects, b->effects) && capability_record_list_equal(a->timers, b->timers) && journal_limits_equal(a->limits, b->limits) && table_work_table_work_equal(&a->table, &b->table) && directory_directory_demand_cell_id_list_equal(&a->text_bindings, &b->text_bindings);
}
int core_session_compare(const struct core_session *a, const struct core_session *b) {
    int order = keyed_collections_compare(&a->keyed, &b->keyed);
    if (!order) order = layout_seam_compare(&a->layout, &b->layout);
    if (!order) order = layout_links_compare(&a->layout_links, &b->layout_links);
    if (!order) order = (!a->refused_box || !b->refused_box ? !!a->refused_box - !!b->refused_box : slot_id_core_fault_slice_triple_keyed_row_option_pair_x1_compare(a->refused_box, b->refused_box));
    if (!order) order = demand_graph_compare(&a->demand, &b->demand);
    if (!order) order = demand_turn_compare(&a->evaluation, &b->evaluation);
    if (!order) order = completion_door_compare(&a->door, &b->door);
    if (!order) order = slot_allocator_compare(&a->arena, &b->arena);
    if (!order) order = paged_column_scene_delta_text_properties_properties_pair_compare(&a->nodes, &b->nodes);
    if (!order) order = property_storage_compare(&a->properties, &b->properties);
    if (!order) order = scene_delta_scene_compare(&a->scene, &b->scene);
    if (!order) order = turn_scratch_compare(&a->scratch, &b->scratch);
    if (!order) order = paged_column_size_compare(&a->staged_text, &b->staged_text);
    if (!order) order = pre_admission_reserve_compare(&a->protocol, &b->protocol);
    if (!order) order = (a->refusal_end > b->refusal_end) - (a->refusal_end < b->refusal_end);
    if (!order) order = (a->settled_records > b->settled_records) - (a->settled_records < b->settled_records);
    if (!order) order = u64_list_compare(a->effects, b->effects);
    if (!order) order = capability_record_list_compare(a->timers, b->timers);
    if (!order) order = journal_limits_compare(a->limits, b->limits);
    if (!order) order = table_work_table_work_compare(&a->table, &b->table);
    return order ? order : directory_directory_demand_cell_id_list_compare(&a->text_bindings, &b->text_bindings);
}
struct time_write time_write_clone(struct time_write x) {
    return x;
}
bool time_write_equal(struct time_write a, struct time_write b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TIME_WRITE_TAG:
        return slice_option_equal(a.tag, b.tag);
    case TIME_WRITE_DATETIME:
        return f64_option_equal(a.datetime, b.datetime);
    case TIME_WRITE_START:
        return f64_option_equal(a.start, b.start);
    case TIME_WRITE_END:
        return f64_option_equal(a.end, b.end);
    case TIME_WRITE_FORMAT:
        return slice_option_equal(a.format, b.format);
    default:
        return true;
    }
}
int time_write_compare(struct time_write a, struct time_write b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TIME_WRITE_TAG: {
        return slice_option_compare(a.tag, b.tag);
    }
    case TIME_WRITE_DATETIME: {
        return f64_option_compare(a.datetime, b.datetime);
    }
    case TIME_WRITE_START: {
        return f64_option_compare(a.start, b.start);
    }
    case TIME_WRITE_END: {
        return f64_option_compare(a.end, b.end);
    }
    case TIME_WRITE_FORMAT: {
        return slice_option_compare(a.format, b.format);
    }
    default:
        return 0;
    }
}
struct core_fault_option core_fault_option_clone(struct core_fault_option x) {
    return x;
}
bool core_fault_option_equal(struct core_fault_option a, struct core_fault_option b) {
    return a.some == b.some && (!a.some || core_fault_equal(a.value, b.value));
}
int core_fault_option_compare(struct core_fault_option a, struct core_fault_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_fault_compare(a.value, b.value);
}
struct slot_id_inline_changes_u8_triple slot_id_inline_changes_u8_triple_clone(struct slot_id_inline_changes_u8_triple x) {
    return x;
}
bool slot_id_inline_changes_u8_triple_equal(struct slot_id_inline_changes_u8_triple a, struct slot_id_inline_changes_u8_triple b) {
    return slot_id_equal(a.first, b.first) && inline_changes_equal(a.second, b.second) && a.third == b.third;
}
int slot_id_inline_changes_u8_triple_compare(struct slot_id_inline_changes_u8_triple a, struct slot_id_inline_changes_u8_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = inline_changes_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slot_id_inline_changes_u8_triple_option slot_id_inline_changes_u8_triple_option_clone(struct slot_id_inline_changes_u8_triple_option x) {
    return x;
}
bool slot_id_inline_changes_u8_triple_option_equal(struct slot_id_inline_changes_u8_triple_option a, struct slot_id_inline_changes_u8_triple_option b) {
    return a.some == b.some && (!a.some || slot_id_inline_changes_u8_triple_equal(a.value, b.value));
}
int slot_id_inline_changes_u8_triple_option_compare(struct slot_id_inline_changes_u8_triple_option a, struct slot_id_inline_changes_u8_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_inline_changes_u8_triple_compare(a.value, b.value);
}
struct core_turn core_turn_clone(const struct core_turn *x) {
    return *x;
}
bool core_turn_equal(const struct core_turn *a, const struct core_turn *b) {
    return (a->session == b->session || (a->session && b->session && core_session_equal(a->session, b->session))) && a->baked == b->baked && core_fault_option_equal(a->fault, b->fault) && slot_id_inline_changes_u8_triple_option_equal(a->style_run, b->style_run);
}
int core_turn_compare(const struct core_turn *a, const struct core_turn *b) {
    int order = (!a->session || !b->session ? !!a->session - !!b->session : core_session_compare(a->session, b->session));
    if (!order) order = 0;
    if (!order) order = core_fault_option_compare(a->fault, b->fault);
    return order ? order : slot_id_inline_changes_u8_triple_option_compare(a->style_run, b->style_run);
}
struct order_tree_counts order_tree_counts_clone(struct order_tree_counts x) {
    return x;
}
bool order_tree_counts_equal(struct order_tree_counts a, struct order_tree_counts b) {
    return a.logical_count == b.logical_count && a.rendered_count == b.rendered_count;
}
int order_tree_counts_compare(struct order_tree_counts a, struct order_tree_counts b) {
    int order = (a.logical_count > b.logical_count) - (a.logical_count < b.logical_count);
    return order ? order : (a.rendered_count > b.rendered_count) - (a.rendered_count < b.rendered_count);
}
struct order_tree_path order_tree_path_clone(const struct order_tree_path *x) {
    return *x;
}
bool order_tree_path_equal(const struct order_tree_path *a, const struct order_tree_path *b) {
    return u64_size_pair_x9_equal(&a->blocks, &b->blocks) && a->depth == b->depth && order_tree_counts_equal(a->before, b->before);
}
int order_tree_path_compare(const struct order_tree_path *a, const struct order_tree_path *b) {
    int order = u64_size_pair_x9_compare(&a->blocks, &b->blocks);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    return order ? order : order_tree_counts_compare(a->before, b->before);
}
struct order_tree_target order_tree_target_clone(struct order_tree_target x) {
    return x;
}
bool order_tree_target_equal(struct order_tree_target a, struct order_tree_target b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ORDER_TREE_TARGET_CHILD:
        return a.child == b.child;
    case ORDER_TREE_TARGET_ROW:
        return slot_id_equal(a.row, b.row);
    default:
        return true;
    }
}
int order_tree_target_compare(struct order_tree_target a, struct order_tree_target b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ORDER_TREE_TARGET_CHILD: {
        return (a.child > b.child) - (a.child < b.child);
    }
    case ORDER_TREE_TARGET_ROW: {
        return slot_id_compare(a.row, b.row);
    }
    default:
        return 0;
    }
}
struct order_tree_entry order_tree_entry_clone(struct order_tree_entry x) {
    return x;
}
bool order_tree_entry_equal(struct order_tree_entry a, struct order_tree_entry b) {
    return order_tree_target_equal(a.target, b.target) && order_tree_counts_equal(a.counts, b.counts);
}
int order_tree_entry_compare(struct order_tree_entry a, struct order_tree_entry b) {
    int order = order_tree_target_compare(a.target, b.target);
    return order ? order : order_tree_counts_compare(a.counts, b.counts);
}
struct order_tree_entry_list order_tree_entry_list_clone(struct order_tree_entry_list x) {
    struct order_tree_entry_list copy = COPY(x);
    return copy;
}
bool order_tree_entry_list_equal(struct order_tree_entry_list a, struct order_tree_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(order_tree_entry_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int order_tree_entry_list_compare(struct order_tree_entry_list a, struct order_tree_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = order_tree_entry_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct order_tree_block order_tree_block_clone(const struct order_tree_block *x) {
    struct order_tree_block copy = *x;
    copy.entries = order_tree_entry_list_clone(copy.entries);
    return copy;
}
bool order_tree_block_equal(const struct order_tree_block *a, const struct order_tree_block *b) {
    return u64_option_equal(a->parent, b->parent) && order_tree_entry_list_equal(a->entries, b->entries);
}
int order_tree_block_compare(const struct order_tree_block *a, const struct order_tree_block *b) {
    int order = u64_option_compare(a->parent, b->parent);
    return order ? order : order_tree_entry_list_compare(a->entries, b->entries);
}
bool storage_storage_equal(const struct storage_storage *a, const struct storage_storage *b) {
    return (a->arena == b->arena || (a->arena && b->arena && storage_arena_equal(a->arena, b->arena))) && a->root == b->root;
}
int storage_storage_compare(const struct storage_storage *a, const struct storage_storage *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : storage_arena_compare(a->arena, b->arena));
    return order ? order : (a->root > b->root) - (a->root < b->root);
}
struct b_tree b_tree_clone(const struct b_tree *x) {
    struct b_tree copy = *x;
    copy.storage = storage_storage_clone(&copy.storage);
    return copy;
}
bool b_tree_equal(const struct b_tree *a, const struct b_tree *b) {
    return storage_storage_equal(&a->storage, &b->storage) && a->root == b->root && a->next == b->next && order_tree_counts_equal(a->counts, b->counts);
}
int b_tree_compare(const struct b_tree *a, const struct b_tree *b) {
    int order = storage_storage_compare(&a->storage, &b->storage);
    if (!order) order = (a->root > b->root) - (a->root < b->root);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    return order ? order : order_tree_counts_compare(a->counts, b->counts);
}
struct order_tree_tree_cursor order_tree_tree_cursor_clone(const struct order_tree_tree_cursor *x) {
    return *x;
}
bool order_tree_tree_cursor_equal(const struct order_tree_tree_cursor *a, const struct order_tree_tree_cursor *b) {
    return (a->tree == b->tree || (a->tree && b->tree && b_tree_equal(a->tree, b->tree))) && size_x9_equal(&a->blocks, &b->blocks) && u8_x9_equal(&a->positions, &b->positions) && a->depth == b->depth && a->remaining == b->remaining;
}
int order_tree_tree_cursor_compare(const struct order_tree_tree_cursor *a, const struct order_tree_tree_cursor *b) {
    int order = (!a->tree || !b->tree ? !!a->tree - !!b->tree : b_tree_compare(a->tree, b->tree));
    if (!order) order = size_x9_compare(&a->blocks, &b->blocks);
    if (!order) order = u8_x9_compare(&a->positions, &b->positions);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    return order ? order : (a->remaining > b->remaining) - (a->remaining < b->remaining);
}
struct cursor_kind cursor_kind_clone(const struct cursor_kind *x) {
    struct cursor_kind copy = *x;
    switch (copy.kind) {
    case CURSOR_KIND_SLICE:
        copy.slice = slot_id_u32_pair_list_clone(copy.slice);
        break;
    default:
        break;
    }
    return copy;
}
bool cursor_kind_equal(const struct cursor_kind *a, const struct cursor_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CURSOR_KIND_SLICE:
        return slot_id_u32_pair_list_equal(a->slice, b->slice);
    case CURSOR_KIND_TREE:
        return order_tree_tree_cursor_equal(&a->tree, &b->tree);
    default:
        return true;
    }
}
int cursor_kind_compare(const struct cursor_kind *a, const struct cursor_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CURSOR_KIND_SLICE: {
        return slot_id_u32_pair_list_compare(a->slice, b->slice);
    }
    case CURSOR_KIND_TREE: {
        return order_tree_tree_cursor_compare(&a->tree, &b->tree);
    }
    default:
        return 0;
    }
}
struct order_cursor order_cursor_clone(const struct order_cursor *x) {
    struct order_cursor copy = *x;
    copy.kind = cursor_kind_clone(&copy.kind);
    return copy;
}
bool order_cursor_equal(const struct order_cursor *a, const struct order_cursor *b) {
    return cursor_kind_equal(&a->kind, &b->kind);
}
int order_cursor_compare(const struct order_cursor *a, const struct order_cursor *b) {
    return cursor_kind_compare(&a->kind, &b->kind);
}
struct core_storage_node core_storage_node_clone(const struct core_storage_node *x) {
    struct core_storage_node copy = *x;
    switch (copy.kind) {
    case CORE_STORAGE_NODE_BLOCK:
        copy.block.second = order_tree_block_clone(&copy.block.second);
        break;
    default:
        break;
    }
    return copy;
}
bool core_storage_node_equal(const struct core_storage_node *a, const struct core_storage_node *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_STORAGE_NODE_FORK:
        return a->fork.bit == b->fork.bit && size_x2_equal(&a->fork.children, &b->fork.children);
    case CORE_STORAGE_NODE_BLOCK:
        return a->block.first == b->block.first && order_tree_block_equal(&a->block.second, &b->block.second);
    case CORE_STORAGE_NODE_LOCATION:
        return a->location.first == b->location.first && a->location.second == b->location.second;
    default:
        return true;
    }
}
int core_storage_node_compare(const struct core_storage_node *a, const struct core_storage_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_STORAGE_NODE_FORK: {
        int order = (a->fork.bit > b->fork.bit) - (a->fork.bit < b->fork.bit);
        return order ? order : size_x2_compare(&a->fork.children, &b->fork.children);
    }
    case CORE_STORAGE_NODE_BLOCK: {
        int order = (a->block.first > b->block.first) - (a->block.first < b->block.first);
        return order ? order : order_tree_block_compare(&a->block.second, &b->block.second);
    }
    case CORE_STORAGE_NODE_LOCATION: {
        int order = (a->location.first > b->location.first) - (a->location.first < b->location.first);
        return order ? order : (a->location.second > b->location.second) - (a->location.second < b->location.second);
    }
    default:
        return 0;
    }
}
struct storage_slot storage_slot_clone(const struct storage_slot *x) {
    struct storage_slot copy = *x;
    copy.node = core_storage_node_clone(&copy.node);
    return copy;
}
bool storage_slot_equal(const struct storage_slot *a, const struct storage_slot *b) {
    return a->owners == b->owners && core_storage_node_equal(&a->node, &b->node);
}
int storage_slot_compare(const struct storage_slot *a, const struct storage_slot *b) {
    int order = (a->owners > b->owners) - (a->owners < b->owners);
    return order ? order : core_storage_node_compare(&a->node, &b->node);
}
struct storage_slot_list storage_slot_list_clone(struct storage_slot_list x) {
    struct storage_slot_list copy = COPY(x);
    EACH (item, copy) *item = storage_slot_clone(item);
    return copy;
}
bool storage_slot_list_equal(struct storage_slot_list a, struct storage_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(storage_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int storage_slot_list_compare(struct storage_slot_list a, struct storage_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = storage_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_storage_pages_list core_storage_pages_list_clone(struct core_storage_pages_list x) {
    struct core_storage_pages_list copy = COPY(x);
    EACH (item, copy) *item = core_storage_pages_clone(item);
    return copy;
}
bool core_storage_pages_list_equal(struct core_storage_pages_list a, struct core_storage_pages_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_storage_pages_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_storage_pages_list_compare(struct core_storage_pages_list a, struct core_storage_pages_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_storage_pages_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_storage_pages core_storage_pages_clone(const struct core_storage_pages *x) {
    struct core_storage_pages copy = *x;
    switch (copy.kind) {
    case CORE_STORAGE_PAGES_LEAF:
        copy.leaf.slots = storage_slot_list_clone(copy.leaf.slots);
        break;
    case CORE_STORAGE_PAGES_BRANCH:
        copy.branch.children = core_storage_pages_list_clone(copy.branch.children);
        break;
    default:
        break;
    }
    return copy;
}
bool core_storage_pages_equal(const struct core_storage_pages *a, const struct core_storage_pages *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_STORAGE_PAGES_LEAF:
        return a->leaf.used == b->leaf.used && storage_slot_list_equal(a->leaf.slots, b->leaf.slots);
    case CORE_STORAGE_PAGES_BRANCH:
        return a->branch.full == b->branch.full && core_storage_pages_list_equal(a->branch.children, b->branch.children);
    default:
        return true;
    }
}
int core_storage_pages_compare(const struct core_storage_pages *a, const struct core_storage_pages *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_STORAGE_PAGES_LEAF: {
        int order = (a->leaf.used > b->leaf.used) - (a->leaf.used < b->leaf.used);
        return order ? order : storage_slot_list_compare(a->leaf.slots, b->leaf.slots);
    }
    case CORE_STORAGE_PAGES_BRANCH: {
        int order = (a->branch.full > b->branch.full) - (a->branch.full < b->branch.full);
        return order ? order : core_storage_pages_list_compare(a->branch.children, b->branch.children);
    }
    default:
        return 0;
    }
}
struct storage_arena storage_arena_clone(const struct storage_arena *x) {
    struct storage_arena copy = *x;
    copy.first = storage_slot_clone(&copy.first);
    copy.pages = core_storage_pages_clone(&copy.pages);
    return copy;
}
bool storage_arena_equal(const struct storage_arena *a, const struct storage_arena *b) {
    return storage_slot_equal(&a->first, &b->first) && core_storage_pages_equal(&a->pages, &b->pages) && a->levels == b->levels;
}
int storage_arena_compare(const struct storage_arena *a, const struct storage_arena *b) {
    int order = storage_slot_compare(&a->first, &b->first);
    if (!order) order = core_storage_pages_compare(&a->pages, &b->pages);
    return order ? order : (a->levels > b->levels) - (a->levels < b->levels);
}
struct storage_link storage_link_clone(struct storage_link x) {
    return x;
}
bool storage_link_equal(struct storage_link a, struct storage_link b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case STORAGE_LINK_CHILD:
        return a.child.first == b.child.first && a.child.second == b.child.second;
    default:
        return true;
    }
}
int storage_link_compare(struct storage_link a, struct storage_link b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case STORAGE_LINK_CHILD: {
        int order = (a.child.first > b.child.first) - (a.child.first < b.child.first);
        return order ? order : (a.child.second > b.child.second) - (a.child.second < b.child.second);
    }
    default:
        return 0;
    }
}
struct passed passed_clone(struct passed x) {
    return x;
}
bool passed_equal(struct passed a, struct passed b) {
    return a.fork == b.fork && a.bit == b.bit && a.side == b.side && a.owned == b.owned;
}
int passed_compare(struct passed a, struct passed b) {
    int order = (a.fork > b.fork) - (a.fork < b.fork);
    if (!order) order = (a.bit > b.bit) - (a.bit < b.bit);
    if (!order) order = (a.side > b.side) - (a.side < b.side);
    return order ? order : (a.owned > b.owned) - (a.owned < b.owned);
}
bool ordered_ordered_slice_slot_id_equal(const struct ordered_ordered_slice_slot_id *a, const struct ordered_ordered_slice_slot_id *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_slice_slot_id_compare(const struct ordered_ordered_slice_slot_id *a, const struct ordered_ordered_slice_slot_id *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
bool ordered_ordered_slot_id_live_node_equal(const struct ordered_ordered_slot_id_live_node *a, const struct ordered_ordered_slot_id_live_node *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_slot_id_live_node_compare(const struct ordered_ordered_slot_id_live_node *a, const struct ordered_ordered_slot_id_live_node *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
bool ordered_ordered_slice_size_equal(const struct ordered_ordered_slice_size *a, const struct ordered_ordered_slice_size *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_slice_size_compare(const struct ordered_ordered_slice_size *a, const struct ordered_ordered_slice_size *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
bool ordered_ordered_size_ordered_ordered_slice_unit_equal(const struct ordered_ordered_size_ordered_ordered_slice_unit *a, const struct ordered_ordered_size_ordered_ordered_slice_unit *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_size_ordered_ordered_slice_unit_compare(const struct ordered_ordered_size_ordered_ordered_slice_unit *a, const struct ordered_ordered_size_ordered_ordered_slice_unit *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
bool ordered_ordered_slice_unit_equal(const struct ordered_ordered_slice_unit *a, const struct ordered_ordered_slice_unit *b) {
    return a->root == b->root && a->len == b->len;
}
int ordered_ordered_slice_unit_compare(const struct ordered_ordered_slice_unit *a, const struct ordered_ordered_slice_unit *b) {
    int order = 0;
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
struct layout_output_option layout_output_option_clone(struct layout_output_option x) {
    return x;
}
bool layout_output_option_equal(struct layout_output_option a, struct layout_output_option b) {
    return a.some == b.some && (!a.some || layout_output_equal(&a.value, &b.value));
}
int layout_output_option_compare(struct layout_output_option a, struct layout_output_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_output_compare(&a.value, &b.value);
}
struct text_node text_node_clone(const struct text_node *x) {
    struct text_node copy = *x;
    copy.properties = properties_properties_clone(&copy.properties);
    return copy;
}
bool text_node_equal(const struct text_node *a, const struct text_node *b) {
    return a->mount_generation == b->mount_generation && a->number == b->number && slot_id_equal(a->id, b->id) && scene_delta_text_equal(&a->text, &b->text) && properties_properties_equal(&a->properties, &b->properties) && layout_output_option_equal(a->layout, b->layout);
}
int text_node_compare(const struct text_node *a, const struct text_node *b) {
    int order = (a->mount_generation > b->mount_generation) - (a->mount_generation < b->mount_generation);
    if (!order) order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = slot_id_compare(a->id, b->id);
    if (!order) order = scene_delta_text_compare(&a->text, &b->text);
    if (!order) order = properties_properties_compare(&a->properties, &b->properties);
    return order ? order : layout_output_option_compare(a->layout, b->layout);
}
struct scene_delta_link_text_node_option_x16 scene_delta_link_text_node_option_x16_clone(const struct scene_delta_link_text_node_option_x16 *x) {
    struct scene_delta_link_text_node_option_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = scene_delta_link_text_node_option_clone(copy.at[i]);
    return copy;
}
bool scene_delta_link_text_node_option_x16_equal(const struct scene_delta_link_text_node_option_x16 *a, const struct scene_delta_link_text_node_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(scene_delta_link_text_node_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int scene_delta_link_text_node_option_x16_compare(const struct scene_delta_link_text_node_option_x16 *a, const struct scene_delta_link_text_node_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = scene_delta_link_text_node_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_node_shared_x16 text_node_shared_x16_clone(const struct text_node_shared_x16 *x) {
    struct text_node_shared_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = SHARE(copy.at[i]);
    return copy;
}
bool text_node_shared_x16_equal(const struct text_node_shared_x16 *a, const struct text_node_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && text_node_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int text_node_shared_x16_compare(const struct text_node_shared_x16 *a, const struct text_node_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : text_node_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct scene_delta_page_text_node scene_delta_page_text_node_clone(const struct scene_delta_page_text_node *x) {
    struct scene_delta_page_text_node copy = *x;
    switch (copy.kind) {
    case SCENE_DELTA_PAGE_TEXT_NODE_BRANCH:
        copy.branch = scene_delta_link_text_node_option_x16_clone(&copy.branch);
        break;
    case SCENE_DELTA_PAGE_TEXT_NODE_LEAF:
        copy.leaf.rows = text_node_shared_x16_clone(&copy.leaf.rows);
        break;
    default:
        break;
    }
    return copy;
}
bool scene_delta_page_text_node_equal(const struct scene_delta_page_text_node *a, const struct scene_delta_page_text_node *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCENE_DELTA_PAGE_TEXT_NODE_BRANCH:
        return scene_delta_link_text_node_option_x16_equal(&a->branch, &b->branch);
    case SCENE_DELTA_PAGE_TEXT_NODE_LEAF:
        return a->leaf.occupied == b->leaf.occupied && text_node_shared_x16_equal(&a->leaf.rows, &b->leaf.rows);
    default:
        return true;
    }
}
int scene_delta_page_text_node_compare(const struct scene_delta_page_text_node *a, const struct scene_delta_page_text_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCENE_DELTA_PAGE_TEXT_NODE_BRANCH: {
        return scene_delta_link_text_node_option_x16_compare(&a->branch, &b->branch);
    }
    case SCENE_DELTA_PAGE_TEXT_NODE_LEAF: {
        int order = (a->leaf.occupied > b->leaf.occupied) - (a->leaf.occupied < b->leaf.occupied);
        return order ? order : text_node_shared_x16_compare(&a->leaf.rows, &b->leaf.rows);
    }
    default:
        return 0;
    }
}
struct scene_delta_link_edit_record_option_x16 scene_delta_link_edit_record_option_x16_clone(const struct scene_delta_link_edit_record_option_x16 *x) {
    struct scene_delta_link_edit_record_option_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = scene_delta_link_edit_record_option_clone(copy.at[i]);
    return copy;
}
bool scene_delta_link_edit_record_option_x16_equal(const struct scene_delta_link_edit_record_option_x16 *a, const struct scene_delta_link_edit_record_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(scene_delta_link_edit_record_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int scene_delta_link_edit_record_option_x16_compare(const struct scene_delta_link_edit_record_option_x16 *a, const struct scene_delta_link_edit_record_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = scene_delta_link_edit_record_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct edit_record_shared_x16 edit_record_shared_x16_clone(const struct edit_record_shared_x16 *x) {
    struct edit_record_shared_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = SHARE(copy.at[i]);
    return copy;
}
bool edit_record_shared_x16_equal(const struct edit_record_shared_x16 *a, const struct edit_record_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && edit_record_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int edit_record_shared_x16_compare(const struct edit_record_shared_x16 *a, const struct edit_record_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : edit_record_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct scene_delta_page_edit_record scene_delta_page_edit_record_clone(const struct scene_delta_page_edit_record *x) {
    struct scene_delta_page_edit_record copy = *x;
    switch (copy.kind) {
    case SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH:
        copy.branch = scene_delta_link_edit_record_option_x16_clone(&copy.branch);
        break;
    case SCENE_DELTA_PAGE_EDIT_RECORD_LEAF:
        copy.leaf.rows = edit_record_shared_x16_clone(&copy.leaf.rows);
        break;
    default:
        break;
    }
    return copy;
}
bool scene_delta_page_edit_record_equal(const struct scene_delta_page_edit_record *a, const struct scene_delta_page_edit_record *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH:
        return scene_delta_link_edit_record_option_x16_equal(&a->branch, &b->branch);
    case SCENE_DELTA_PAGE_EDIT_RECORD_LEAF:
        return a->leaf.occupied == b->leaf.occupied && edit_record_shared_x16_equal(&a->leaf.rows, &b->leaf.rows);
    default:
        return true;
    }
}
int scene_delta_page_edit_record_compare(const struct scene_delta_page_edit_record *a, const struct scene_delta_page_edit_record *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH: {
        return scene_delta_link_edit_record_option_x16_compare(&a->branch, &b->branch);
    }
    case SCENE_DELTA_PAGE_EDIT_RECORD_LEAF: {
        int order = (a->leaf.occupied > b->leaf.occupied) - (a->leaf.occupied < b->leaf.occupied);
        return order ? order : edit_record_shared_x16_compare(&a->leaf.rows, &b->leaf.rows);
    }
    default:
        return 0;
    }
}
struct scene_delta_link_pending_splices_option_x16 scene_delta_link_pending_splices_option_x16_clone(const struct scene_delta_link_pending_splices_option_x16 *x) {
    struct scene_delta_link_pending_splices_option_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = scene_delta_link_pending_splices_option_clone(copy.at[i]);
    return copy;
}
bool scene_delta_link_pending_splices_option_x16_equal(const struct scene_delta_link_pending_splices_option_x16 *a, const struct scene_delta_link_pending_splices_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(scene_delta_link_pending_splices_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int scene_delta_link_pending_splices_option_x16_compare(const struct scene_delta_link_pending_splices_option_x16 *a, const struct scene_delta_link_pending_splices_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = scene_delta_link_pending_splices_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct pending_splices_shared_x16 pending_splices_shared_x16_clone(const struct pending_splices_shared_x16 *x) {
    struct pending_splices_shared_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = SHARE(copy.at[i]);
    return copy;
}
bool pending_splices_shared_x16_equal(const struct pending_splices_shared_x16 *a, const struct pending_splices_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && pending_splices_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int pending_splices_shared_x16_compare(const struct pending_splices_shared_x16 *a, const struct pending_splices_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : pending_splices_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct scene_delta_page_pending_splices scene_delta_page_pending_splices_clone(const struct scene_delta_page_pending_splices *x) {
    struct scene_delta_page_pending_splices copy = *x;
    switch (copy.kind) {
    case SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH:
        copy.branch = scene_delta_link_pending_splices_option_x16_clone(&copy.branch);
        break;
    case SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF:
        copy.leaf.rows = pending_splices_shared_x16_clone(&copy.leaf.rows);
        break;
    default:
        break;
    }
    return copy;
}
bool scene_delta_page_pending_splices_equal(const struct scene_delta_page_pending_splices *a, const struct scene_delta_page_pending_splices *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH:
        return scene_delta_link_pending_splices_option_x16_equal(&a->branch, &b->branch);
    case SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF:
        return a->leaf.occupied == b->leaf.occupied && pending_splices_shared_x16_equal(&a->leaf.rows, &b->leaf.rows);
    default:
        return true;
    }
}
int scene_delta_page_pending_splices_compare(const struct scene_delta_page_pending_splices *a, const struct scene_delta_page_pending_splices *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH: {
        return scene_delta_link_pending_splices_option_x16_compare(&a->branch, &b->branch);
    }
    case SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF: {
        int order = (a->leaf.occupied > b->leaf.occupied) - (a->leaf.occupied < b->leaf.occupied);
        return order ? order : pending_splices_shared_x16_compare(&a->leaf.rows, &b->leaf.rows);
    }
    default:
        return 0;
    }
}
struct text_query text_query_clone(const struct text_query *x) {
    return *x;
}
bool text_query_equal(const struct text_query *a, const struct text_query *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TEXT_QUERY_FIELD:
        return slice_option_equal(a->field.mask, b->field.mask);
    default:
        return true;
    }
}
int text_query_compare(const struct text_query *a, const struct text_query *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TEXT_QUERY_FIELD: {
        return slice_option_compare(a->field.mask, b->field.mask);
    }
    default:
        return 0;
    }
}
struct stored_edit stored_edit_clone(const struct stored_edit *x) {
    struct stored_edit copy = *x;
    switch (copy.kind) {
    case STORED_EDIT_CREATED:
        copy.created = SHARE(copy.created);
        break;
    case STORED_EDIT_UPDATED:
        copy.updated = SHARE(copy.updated);
        break;
    default:
        break;
    }
    return copy;
}
bool stored_edit_equal(const struct stored_edit *a, const struct stored_edit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STORED_EDIT_CREATED:
        return (a->created == b->created || (a->created && b->created && text_node_equal(a->created, b->created)));
    case STORED_EDIT_UPDATED:
        return (a->updated == b->updated || (a->updated && b->updated && text_node_equal(a->updated, b->updated)));
    case STORED_EDIT_REMOVED:
        return slot_id_equal(a->removed, b->removed);
    default:
        return true;
    }
}
int stored_edit_compare(const struct stored_edit *a, const struct stored_edit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STORED_EDIT_CREATED: {
        return (!a->created || !b->created ? !!a->created - !!b->created : text_node_compare(a->created, b->created));
    }
    case STORED_EDIT_UPDATED: {
        return (!a->updated || !b->updated ? !!a->updated - !!b->updated : text_node_compare(a->updated, b->updated));
    }
    case STORED_EDIT_REMOVED: {
        return slot_id_compare(a->removed, b->removed);
    }
    default:
        return 0;
    }
}
struct scene_base scene_base_clone(struct scene_base x) {
    return x;
}
bool scene_base_equal(struct scene_base a, struct scene_base b) {
    return a.acknowledged == b.acknowledged && u64_option_equal(a.frozen, b.frozen) && a.head == b.head;
}
int scene_base_compare(struct scene_base a, struct scene_base b) {
    int order = (a.acknowledged > b.acknowledged) - (a.acknowledged < b.acknowledged);
    if (!order) order = u64_option_compare(a.frozen, b.frozen);
    return order ? order : (a.head > b.head) - (a.head < b.head);
}
struct splice_edit splice_edit_clone(const struct splice_edit *x) {
    struct splice_edit copy = *x;
    switch (copy.kind) {
    case SPLICE_EDIT_REPLACE:
        copy.replace.insert = slot_id_list_clone(copy.replace.insert);
        break;
    default:
        break;
    }
    return copy;
}
bool splice_edit_equal(const struct splice_edit *a, const struct splice_edit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SPLICE_EDIT_REQUIRE:
        return a->require.index == b->require.index && slot_id_equal(a->require.handle, b->require.handle);
    case SPLICE_EDIT_REPLACE:
        return a->replace.index == b->replace.index && a->replace.remove == b->replace.remove && slot_id_list_equal(a->replace.insert, b->replace.insert);
    case SPLICE_EDIT_MOVE:
        return a->move.index == b->move.index && a->move.count == b->move.count && a->move.dest_after_removal == b->move.dest_after_removal;
    default:
        return true;
    }
}
int splice_edit_compare(const struct splice_edit *a, const struct splice_edit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SPLICE_EDIT_REQUIRE: {
        int order = (a->require.index > b->require.index) - (a->require.index < b->require.index);
        return order ? order : slot_id_compare(a->require.handle, b->require.handle);
    }
    case SPLICE_EDIT_REPLACE: {
        int order = (a->replace.index > b->replace.index) - (a->replace.index < b->replace.index);
        if (!order) order = (a->replace.remove > b->replace.remove) - (a->replace.remove < b->replace.remove);
        return order ? order : slot_id_list_compare(a->replace.insert, b->replace.insert);
    }
    case SPLICE_EDIT_MOVE: {
        int order = (a->move.index > b->move.index) - (a->move.index < b->move.index);
        if (!order) order = (a->move.count > b->move.count) - (a->move.count < b->move.count);
        return order ? order : (a->move.dest_after_removal > b->move.dest_after_removal) - (a->move.dest_after_removal < b->move.dest_after_removal);
    }
    default:
        return 0;
    }
}
struct splice_edit_list splice_edit_list_clone(struct splice_edit_list x) {
    struct splice_edit_list copy = COPY(x);
    EACH (item, copy) *item = splice_edit_clone(item);
    return copy;
}
bool splice_edit_list_equal(struct splice_edit_list a, struct splice_edit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(splice_edit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int splice_edit_list_compare(struct splice_edit_list a, struct splice_edit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = splice_edit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct staged_edits staged_edits_clone(const struct staged_edits *x) {
    struct staged_edits copy = *x;
    switch (copy.kind) {
    case STAGED_EDITS_ONE:
        copy.one = splice_edit_clone(&copy.one);
        break;
    case STAGED_EDITS_MANY:
        copy.many = splice_edit_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool staged_edits_equal(const struct staged_edits *a, const struct staged_edits *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STAGED_EDITS_ONE:
        return splice_edit_equal(&a->one, &b->one);
    case STAGED_EDITS_MANY:
        return splice_edit_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int staged_edits_compare(const struct staged_edits *a, const struct staged_edits *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STAGED_EDITS_ONE: {
        return splice_edit_compare(&a->one, &b->one);
    }
    case STAGED_EDITS_MANY: {
        return splice_edit_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct splice_batch splice_batch_clone(const struct splice_batch *x) {
    struct splice_batch copy = *x;
    copy.edits = staged_edits_clone(&copy.edits);
    return copy;
}
bool splice_batch_equal(const struct splice_batch *a, const struct splice_batch *b) {
    return scene_base_equal(a->base, b->base) && slot_id_equal(a->parent, b->parent) && staged_edits_equal(&a->edits, &b->edits);
}
int splice_batch_compare(const struct splice_batch *a, const struct splice_batch *b) {
    int order = scene_base_compare(a->base, b->base);
    if (!order) order = slot_id_compare(a->parent, b->parent);
    return order ? order : staged_edits_compare(&a->edits, &b->edits);
}
struct edit_record edit_record_clone(const struct edit_record *x) {
    struct edit_record copy = *x;
    copy.original = SHARE(copy.original);
    copy.edit = stored_edit_clone(&copy.edit);
    return copy;
}
bool edit_record_equal(const struct edit_record *a, const struct edit_record *b) {
    return (a->original == b->original || (a->original && b->original && text_node_equal(a->original, b->original))) && stored_edit_equal(&a->edit, &b->edit) && a->directed == b->directed && a->promoted == b->promoted && a->extended == b->extended;
}
int edit_record_compare(const struct edit_record *a, const struct edit_record *b) {
    int order = (!a->original || !b->original ? !!a->original - !!b->original : text_node_compare(a->original, b->original));
    if (!order) order = stored_edit_compare(&a->edit, &b->edit);
    if (!order) order = (a->directed > b->directed) - (a->directed < b->directed);
    if (!order) order = (a->promoted > b->promoted) - (a->promoted < b->promoted);
    return order ? order : (a->extended > b->extended) - (a->extended < b->extended);
}
struct text_node_list text_node_list_clone(struct text_node_list x) {
    struct text_node_list copy = COPY(x);
    EACH (item, copy) *item = text_node_clone(item);
    return copy;
}
bool text_node_list_equal(struct text_node_list a, struct text_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int text_node_list_compare(struct text_node_list a, struct text_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_delta_moved_list scene_delta_moved_list_clone(struct scene_delta_moved_list x) {
    struct scene_delta_moved_list copy = COPY(x);
    return copy;
}
bool scene_delta_moved_list_equal(struct scene_delta_moved_list a, struct scene_delta_moved_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_delta_moved_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_delta_moved_list_compare(struct scene_delta_moved_list a, struct scene_delta_moved_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_delta_moved_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pending_change pending_change_clone(const struct pending_change *x) {
    struct pending_change copy = *x;
    copy.updated = text_node_list_clone(copy.updated);
    copy.created = slot_id_list_clone(copy.created);
    copy.removed = slot_id_list_clone(copy.removed);
    copy.parents = slot_id_list_clone(copy.parents);
    copy.moved = scene_delta_moved_list_clone(copy.moved);
    return copy;
}
bool pending_change_equal(const struct pending_change *a, const struct pending_change *b) {
    return text_node_list_equal(a->updated, b->updated) && slot_id_list_equal(a->created, b->created) && slot_id_list_equal(a->removed, b->removed) && slot_id_list_equal(a->parents, b->parents) && scene_delta_moved_list_equal(a->moved, b->moved);
}
int pending_change_compare(const struct pending_change *a, const struct pending_change *b) {
    int order = text_node_list_compare(a->updated, b->updated);
    if (!order) order = slot_id_list_compare(a->created, b->created);
    if (!order) order = slot_id_list_compare(a->removed, b->removed);
    if (!order) order = slot_id_list_compare(a->parents, b->parents);
    return order ? order : scene_delta_moved_list_compare(a->moved, b->moved);
}
struct scene_delta_moved scene_delta_moved_clone(struct scene_delta_moved x) {
    return x;
}
bool scene_delta_moved_equal(struct scene_delta_moved a, struct scene_delta_moved b) {
    return slot_id_equal(a.id, b.id) && a.number == b.number && u32_x2_equal(&a.from, &b.from) && u32_x2_equal(&a.to, &b.to);
}
int scene_delta_moved_compare(struct scene_delta_moved a, struct scene_delta_moved b) {
    int order = slot_id_compare(a.id, b.id);
    if (!order) order = (a.number > b.number) - (a.number < b.number);
    if (!order) order = u32_x2_compare(&a.from, &b.from);
    return order ? order : u32_x2_compare(&a.to, &b.to);
}
struct pending_item pending_item_clone(const struct pending_item *x) {
    return *x;
}
bool pending_item_equal(const struct pending_item *a, const struct pending_item *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PENDING_ITEM_UPDATED:
        return (a->updated == b->updated || (a->updated && b->updated && text_node_equal(a->updated, b->updated)));
    case PENDING_ITEM_CREATED:
        return (a->created == b->created || (a->created && b->created && text_node_equal(a->created, b->created)));
    case PENDING_ITEM_REMOVED:
        return slot_id_equal(a->removed, b->removed);
    case PENDING_ITEM_PARENT:
        return slot_id_equal(a->parent, b->parent);
    default:
        return true;
    }
}
int pending_item_compare(const struct pending_item *a, const struct pending_item *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PENDING_ITEM_UPDATED: {
        return (!a->updated || !b->updated ? !!a->updated - !!b->updated : text_node_compare(a->updated, b->updated));
    }
    case PENDING_ITEM_CREATED: {
        return (!a->created || !b->created ? !!a->created - !!b->created : text_node_compare(a->created, b->created));
    }
    case PENDING_ITEM_REMOVED: {
        return slot_id_compare(a->removed, b->removed);
    }
    case PENDING_ITEM_PARENT: {
        return slot_id_compare(a->parent, b->parent);
    }
    default:
        return 0;
    }
}
struct directed_page directed_page_clone(const struct directed_page *x) {
    return *x;
}
bool directed_page_equal(const struct directed_page *a, const struct directed_page *b) {
    return u64_x64_equal(&a->words, &b->words) && a->count == b->count;
}
int directed_page_compare(const struct directed_page *a, const struct directed_page *b) {
    int order = u64_x64_compare(&a->words, &b->words);
    return order ? order : (a->count > b->count) - (a->count < b->count);
}
struct directed_page_shared_x16 directed_page_shared_x16_clone(const struct directed_page_shared_x16 *x) {
    struct directed_page_shared_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = SHARE(copy.at[i]);
    return copy;
}
bool directed_page_shared_x16_equal(const struct directed_page_shared_x16 *a, const struct directed_page_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && directed_page_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int directed_page_shared_x16_compare(const struct directed_page_shared_x16 *a, const struct directed_page_shared_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : directed_page_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct dir_shared_x2 dir_shared_x2_clone(const struct dir_shared_x2 *x) {
    struct dir_shared_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = SHARE(copy.at[i]);
    return copy;
}
bool dir_shared_x2_equal(const struct dir_shared_x2 *a, const struct dir_shared_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && dir_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int dir_shared_x2_compare(const struct dir_shared_x2 *a, const struct dir_shared_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : dir_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct dir dir_clone(const struct dir *x) {
    struct dir copy = *x;
    copy.pages = directed_page_shared_x16_clone(&copy.pages);
    copy.others = dir_shared_x2_clone(&copy.others);
    return copy;
}
bool dir_equal(const struct dir *a, const struct dir *b) {
    return directed_page_shared_x16_equal(&a->pages, &b->pages) && dir_shared_x2_equal(&a->others, &b->others);
}
int dir_compare(const struct dir *a, const struct dir *b) {
    int order = directed_page_shared_x16_compare(&a->pages, &b->pages);
    return order ? order : dir_shared_x2_compare(&a->others, &b->others);
}
struct scene_delta_page_edit_record_shared_size_pair scene_delta_page_edit_record_shared_size_pair_clone(struct scene_delta_page_edit_record_shared_size_pair x) {
    struct scene_delta_page_edit_record_shared_size_pair copy = x;
    copy.first = SHARE(copy.first);
    return copy;
}
bool scene_delta_page_edit_record_shared_size_pair_equal(struct scene_delta_page_edit_record_shared_size_pair a, struct scene_delta_page_edit_record_shared_size_pair b) {
    return (a.first == b.first || (a.first && b.first && scene_delta_page_edit_record_equal(a.first, b.first))) && a.second == b.second;
}
int scene_delta_page_edit_record_shared_size_pair_compare(struct scene_delta_page_edit_record_shared_size_pair a, struct scene_delta_page_edit_record_shared_size_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : scene_delta_page_edit_record_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct scene_delta_page_edit_record_shared_size_pair_option scene_delta_page_edit_record_shared_size_pair_option_clone(struct scene_delta_page_edit_record_shared_size_pair_option x) {
    struct scene_delta_page_edit_record_shared_size_pair_option copy = x;
    if (copy.some) copy.value = scene_delta_page_edit_record_shared_size_pair_clone(copy.value);
    return copy;
}
bool scene_delta_page_edit_record_shared_size_pair_option_equal(struct scene_delta_page_edit_record_shared_size_pair_option a, struct scene_delta_page_edit_record_shared_size_pair_option b) {
    return a.some == b.some && (!a.some || scene_delta_page_edit_record_shared_size_pair_equal(a.value, b.value));
}
int scene_delta_page_edit_record_shared_size_pair_option_compare(struct scene_delta_page_edit_record_shared_size_pair_option a, struct scene_delta_page_edit_record_shared_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_page_edit_record_shared_size_pair_compare(a.value, b.value);
}
struct scene_delta_page_edit_record_shared_size_pair_option_x4 scene_delta_page_edit_record_shared_size_pair_option_x4_clone(const struct scene_delta_page_edit_record_shared_size_pair_option_x4 *x) {
    struct scene_delta_page_edit_record_shared_size_pair_option_x4 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = scene_delta_page_edit_record_shared_size_pair_option_clone(copy.at[i]);
    return copy;
}
bool scene_delta_page_edit_record_shared_size_pair_option_x4_equal(const struct scene_delta_page_edit_record_shared_size_pair_option_x4 *a, const struct scene_delta_page_edit_record_shared_size_pair_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(scene_delta_page_edit_record_shared_size_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int scene_delta_page_edit_record_shared_size_pair_option_x4_compare(const struct scene_delta_page_edit_record_shared_size_pair_option_x4 *a, const struct scene_delta_page_edit_record_shared_size_pair_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = scene_delta_page_edit_record_shared_size_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct encode_tree_cursor_edit_record encode_tree_cursor_edit_record_clone(const struct encode_tree_cursor_edit_record *x) {
    struct encode_tree_cursor_edit_record copy = *x;
    copy.stack = scene_delta_page_edit_record_shared_size_pair_option_x4_clone(&copy.stack);
    return copy;
}
bool encode_tree_cursor_edit_record_equal(const struct encode_tree_cursor_edit_record *a, const struct encode_tree_cursor_edit_record *b) {
    return (a->tree == b->tree || (a->tree && b->tree && scene_delta_tree_edit_record_equal(a->tree, b->tree))) && scene_delta_page_edit_record_shared_size_pair_option_x4_equal(&a->stack, &b->stack) && a->depth == b->depth;
}
int encode_tree_cursor_edit_record_compare(const struct encode_tree_cursor_edit_record *a, const struct encode_tree_cursor_edit_record *b) {
    int order = (!a->tree || !b->tree ? !!a->tree - !!b->tree : scene_delta_tree_edit_record_compare(a->tree, b->tree));
    if (!order) order = scene_delta_page_edit_record_shared_size_pair_option_x4_compare(&a->stack, &b->stack);
    return order ? order : (a->depth > b->depth) - (a->depth < b->depth);
}
struct scene_delta_page_pending_splices_shared_size_pair scene_delta_page_pending_splices_shared_size_pair_clone(struct scene_delta_page_pending_splices_shared_size_pair x) {
    struct scene_delta_page_pending_splices_shared_size_pair copy = x;
    copy.first = SHARE(copy.first);
    return copy;
}
bool scene_delta_page_pending_splices_shared_size_pair_equal(struct scene_delta_page_pending_splices_shared_size_pair a, struct scene_delta_page_pending_splices_shared_size_pair b) {
    return (a.first == b.first || (a.first && b.first && scene_delta_page_pending_splices_equal(a.first, b.first))) && a.second == b.second;
}
int scene_delta_page_pending_splices_shared_size_pair_compare(struct scene_delta_page_pending_splices_shared_size_pair a, struct scene_delta_page_pending_splices_shared_size_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : scene_delta_page_pending_splices_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct scene_delta_page_pending_splices_shared_size_pair_option scene_delta_page_pending_splices_shared_size_pair_option_clone(struct scene_delta_page_pending_splices_shared_size_pair_option x) {
    struct scene_delta_page_pending_splices_shared_size_pair_option copy = x;
    if (copy.some) copy.value = scene_delta_page_pending_splices_shared_size_pair_clone(copy.value);
    return copy;
}
bool scene_delta_page_pending_splices_shared_size_pair_option_equal(struct scene_delta_page_pending_splices_shared_size_pair_option a, struct scene_delta_page_pending_splices_shared_size_pair_option b) {
    return a.some == b.some && (!a.some || scene_delta_page_pending_splices_shared_size_pair_equal(a.value, b.value));
}
int scene_delta_page_pending_splices_shared_size_pair_option_compare(struct scene_delta_page_pending_splices_shared_size_pair_option a, struct scene_delta_page_pending_splices_shared_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_page_pending_splices_shared_size_pair_compare(a.value, b.value);
}
struct scene_delta_page_pending_splices_shared_size_pair_option_x4 scene_delta_page_pending_splices_shared_size_pair_option_x4_clone(const struct scene_delta_page_pending_splices_shared_size_pair_option_x4 *x) {
    struct scene_delta_page_pending_splices_shared_size_pair_option_x4 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = scene_delta_page_pending_splices_shared_size_pair_option_clone(copy.at[i]);
    return copy;
}
bool scene_delta_page_pending_splices_shared_size_pair_option_x4_equal(const struct scene_delta_page_pending_splices_shared_size_pair_option_x4 *a, const struct scene_delta_page_pending_splices_shared_size_pair_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(scene_delta_page_pending_splices_shared_size_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int scene_delta_page_pending_splices_shared_size_pair_option_x4_compare(const struct scene_delta_page_pending_splices_shared_size_pair_option_x4 *a, const struct scene_delta_page_pending_splices_shared_size_pair_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = scene_delta_page_pending_splices_shared_size_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct encode_tree_cursor_pending_splices encode_tree_cursor_pending_splices_clone(const struct encode_tree_cursor_pending_splices *x) {
    struct encode_tree_cursor_pending_splices copy = *x;
    copy.stack = scene_delta_page_pending_splices_shared_size_pair_option_x4_clone(&copy.stack);
    return copy;
}
bool encode_tree_cursor_pending_splices_equal(const struct encode_tree_cursor_pending_splices *a, const struct encode_tree_cursor_pending_splices *b) {
    return (a->tree == b->tree || (a->tree && b->tree && scene_delta_tree_pending_splices_equal(a->tree, b->tree))) && scene_delta_page_pending_splices_shared_size_pair_option_x4_equal(&a->stack, &b->stack) && a->depth == b->depth;
}
int encode_tree_cursor_pending_splices_compare(const struct encode_tree_cursor_pending_splices *a, const struct encode_tree_cursor_pending_splices *b) {
    int order = (!a->tree || !b->tree ? !!a->tree - !!b->tree : scene_delta_tree_pending_splices_compare(a->tree, b->tree));
    if (!order) order = scene_delta_page_pending_splices_shared_size_pair_option_x4_compare(&a->stack, &b->stack);
    return order ? order : (a->depth > b->depth) - (a->depth < b->depth);
}
struct columns_value columns_value_clone(const struct columns_value *x) {
    return *x;
}
bool columns_value_equal(const struct columns_value *a, const struct columns_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COLUMNS_VALUE_STR:
        return scene_delta_text_equal(&a->str, &b->str);
    case COLUMNS_VALUE_BOOL:
        return a->bool_ == b->bool_;
    case COLUMNS_VALUE_INT:
        return a->int_ == b->int_;
    case COLUMNS_VALUE_FLOAT:
        return a->float_ == b->float_;
    default:
        return true;
    }
}
int columns_value_compare(const struct columns_value *a, const struct columns_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COLUMNS_VALUE_STR: {
        return scene_delta_text_compare(&a->str, &b->str);
    }
    case COLUMNS_VALUE_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case COLUMNS_VALUE_INT: {
        return (a->int_ > b->int_) - (a->int_ < b->int_);
    }
    case COLUMNS_VALUE_FLOAT: {
        return (a->float_ > b->float_) - (a->float_ < b->float_);
    }
    default:
        return 0;
    }
}
struct u16_columns_value_pair_list u16_columns_value_pair_list_clone(struct u16_columns_value_pair_list x) {
    struct u16_columns_value_pair_list copy = COPY(x);
    return copy;
}
bool u16_columns_value_pair_list_equal(struct u16_columns_value_pair_list a, struct u16_columns_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_columns_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u16_columns_value_pair_list_compare(struct u16_columns_value_pair_list a, struct u16_columns_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_columns_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_columns_rows core_columns_rows_clone(const struct core_columns_rows *x) {
    struct core_columns_rows copy = *x;
    copy.value = u16_columns_value_pair_list_clone(copy.value);
    return copy;
}
bool core_columns_rows_equal(const struct core_columns_rows *a, const struct core_columns_rows *b) {
    return u16_columns_value_pair_list_equal(a->value, b->value);
}
int core_columns_rows_compare(const struct core_columns_rows *a, const struct core_columns_rows *b) {
    return u16_columns_value_pair_list_compare(a->value, b->value);
}
struct columns_value_option columns_value_option_clone(struct columns_value_option x) {
    return x;
}
bool columns_value_option_equal(struct columns_value_option a, struct columns_value_option b) {
    return a.some == b.some && (!a.some || columns_value_equal(&a.value, &b.value));
}
int columns_value_option_compare(struct columns_value_option a, struct columns_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return columns_value_compare(&a.value, &b.value);
}
struct columns_staged columns_staged_clone(const struct columns_staged *x) {
    return *x;
}
bool columns_staged_equal(const struct columns_staged *a, const struct columns_staged *b) {
    return (a->link == b->link || (a->link && b->link && columns_link_equal(a->link, b->link))) && a->column == b->column && columns_value_option_equal(a->value, b->value) && a->refused == b->refused;
}
int columns_staged_compare(const struct columns_staged *a, const struct columns_staged *b) {
    int order = (!a->link || !b->link ? !!a->link - !!b->link : columns_link_compare(a->link, b->link));
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = columns_value_option_compare(a->value, b->value);
    return order ? order : (a->refused > b->refused) - (a->refused < b->refused);
}
struct columns_carried columns_carried_clone(const struct columns_carried *x) {
    return *x;
}
bool columns_carried_equal(const struct columns_carried *a, const struct columns_carried *b) {
    return a->value == b->value;
}
int columns_carried_compare(const struct columns_carried *a, const struct columns_carried *b) {
    return 0;
}
struct columns_link columns_link_clone(const struct columns_link *x) {
    return *x;
}
bool columns_link_equal(const struct columns_link *a, const struct columns_link *b) {
    return a->value == b->value && a->write == b->write && a->number == b->number && a->line == b->line && a->lines == b->lines;
}
int columns_link_compare(const struct columns_link *a, const struct columns_link *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct host_publication host_publication_clone(const struct host_publication *x) {
    return *x;
}
bool host_publication_equal(const struct host_publication *a, const struct host_publication *b) {
    return a->dirty == b->dirty
        && a->offset_only == b->offset_only
        && a->route == b->route
#if EXACT_TIER2_TEXT
        && a->force_whole == b->force_whole
#endif
        && u64_u64_pair_option_equal(a->flight, b->flight)
        && u64_option_equal(a->recovery, b->recovery)
        && a->acknowledged == b->acknowledged;
}
int host_publication_compare(const struct host_publication *a, const struct host_publication *b) {
    int order = 0;
    if (!order) order = (a->dirty > b->dirty) - (a->dirty < b->dirty);
    if (!order) order = (a->offset_only > b->offset_only) - (a->offset_only < b->offset_only);
    if (!order) order = (a->route > b->route) - (a->route < b->route);
#if EXACT_TIER2_TEXT
    if (!order) order = (a->force_whole > b->force_whole) - (a->force_whole < b->force_whole);
#endif
    if (!order) order = u64_u64_pair_option_compare(a->flight, b->flight);
    if (!order) order = u64_option_compare(a->recovery, b->recovery);
    if (!order) order = (a->acknowledged > b->acknowledged) - (a->acknowledged < b->acknowledged);
    return order;
}
struct string_property_scene_delta_text_pair string_property_scene_delta_text_pair_clone(const struct string_property_scene_delta_text_pair *x) {
    return *x;
}
bool string_property_scene_delta_text_pair_equal(const struct string_property_scene_delta_text_pair *a, const struct string_property_scene_delta_text_pair *b) {
    return a->first == b->first && scene_delta_text_equal(&a->second, &b->second);
}
int string_property_scene_delta_text_pair_compare(const struct string_property_scene_delta_text_pair *a, const struct string_property_scene_delta_text_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : scene_delta_text_compare(&a->second, &b->second);
}
struct string_property_scene_delta_text_pair_list string_property_scene_delta_text_pair_list_clone(struct string_property_scene_delta_text_pair_list x) {
    struct string_property_scene_delta_text_pair_list copy = COPY(x);
    return copy;
}
bool string_property_scene_delta_text_pair_list_equal(struct string_property_scene_delta_text_pair_list a, struct string_property_scene_delta_text_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(string_property_scene_delta_text_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int string_property_scene_delta_text_pair_list_compare(struct string_property_scene_delta_text_pair_list a, struct string_property_scene_delta_text_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = string_property_scene_delta_text_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct strings strings_clone(const struct strings *x) {
    struct strings copy = *x;
    switch (copy.kind) {
    case STRINGS_MANY:
        copy.many = string_property_scene_delta_text_pair_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool strings_equal(const struct strings *a, const struct strings *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STRINGS_ONE:
        return string_property_scene_delta_text_pair_equal(&a->one, &b->one);
    case STRINGS_MANY:
        return string_property_scene_delta_text_pair_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int strings_compare(const struct strings *a, const struct strings *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STRINGS_ONE: {
        return string_property_scene_delta_text_pair_compare(&a->one, &b->one);
    }
    case STRINGS_MANY: {
        return string_property_scene_delta_text_pair_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct properties_fields properties_fields_clone(const struct properties_fields *x) {
    struct properties_fields copy = *x;
    copy.strings = strings_clone(&copy.strings);
    return copy;
}
bool properties_fields_equal(const struct properties_fields *a, const struct properties_fields *b) {
    return u32_option_equal(a->role, b->role) && u32_option_equal(a->level, b->level) && strings_equal(&a->strings, &b->strings);
}
int properties_fields_compare(const struct properties_fields *a, const struct properties_fields *b) {
    int order = u32_option_compare(a->role, b->role);
    if (!order) order = u32_option_compare(a->level, b->level);
    return order ? order : strings_compare(&a->strings, &b->strings);
}
struct u64_properties_properties_pair u64_properties_properties_pair_clone(const struct u64_properties_properties_pair *x) {
    struct u64_properties_properties_pair copy = *x;
    copy.second = properties_properties_clone(&copy.second);
    return copy;
}
bool u64_properties_properties_pair_equal(const struct u64_properties_properties_pair *a, const struct u64_properties_properties_pair *b) {
    return a->first == b->first && properties_properties_equal(&a->second, &b->second);
}
int u64_properties_properties_pair_compare(const struct u64_properties_properties_pair *a, const struct u64_properties_properties_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : properties_properties_compare(&a->second, &b->second);
}
struct u64_properties_properties_pair_option u64_properties_properties_pair_option_clone(struct u64_properties_properties_pair_option x) {
    struct u64_properties_properties_pair_option copy = x;
    if (copy.some) copy.value = u64_properties_properties_pair_clone(&copy.value);
    return copy;
}
bool u64_properties_properties_pair_option_equal(struct u64_properties_properties_pair_option a, struct u64_properties_properties_pair_option b) {
    return a.some == b.some && (!a.some || u64_properties_properties_pair_equal(&a.value, &b.value));
}
int u64_properties_properties_pair_option_compare(struct u64_properties_properties_pair_option a, struct u64_properties_properties_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_properties_properties_pair_compare(&a.value, &b.value);
}
struct u64_properties_properties_pair_option_x2 u64_properties_properties_pair_option_x2_clone(const struct u64_properties_properties_pair_option_x2 *x) {
    struct u64_properties_properties_pair_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u64_properties_properties_pair_option_clone(copy.at[i]);
    return copy;
}
bool u64_properties_properties_pair_option_x2_equal(const struct u64_properties_properties_pair_option_x2 *a, const struct u64_properties_properties_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_properties_properties_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u64_properties_properties_pair_option_x2_compare(const struct u64_properties_properties_pair_option_x2 *a, const struct u64_properties_properties_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_properties_properties_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_properties_properties_pair_option_x2_x32 u64_properties_properties_pair_option_x2_x32_clone(const struct u64_properties_properties_pair_option_x2_x32 *x) {
    struct u64_properties_properties_pair_option_x2_x32 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u64_properties_properties_pair_option_x2_clone(&copy.at[i]);
    return copy;
}
bool u64_properties_properties_pair_option_x2_x32_equal(const struct u64_properties_properties_pair_option_x2_x32 *a, const struct u64_properties_properties_pair_option_x2_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_properties_properties_pair_option_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int u64_properties_properties_pair_option_x2_x32_compare(const struct u64_properties_properties_pair_option_x2_x32 *a, const struct u64_properties_properties_pair_option_x2_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_properties_properties_pair_option_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct recent_properties_properties recent_properties_properties_clone(const struct recent_properties_properties *x) {
    struct recent_properties_properties copy = *x;
    copy.value = u64_properties_properties_pair_option_x2_x32_clone(&copy.value);
    return copy;
}
bool recent_properties_properties_equal(const struct recent_properties_properties *a, const struct recent_properties_properties *b) {
    return u64_properties_properties_pair_option_x2_x32_equal(&a->value, &b->value);
}
int recent_properties_properties_compare(const struct recent_properties_properties *a, const struct recent_properties_properties *b) {
    return u64_properties_properties_pair_option_x2_x32_compare(&a->value, &b->value);
}
struct u64_styles_part_mut_pair u64_styles_part_mut_pair_clone(struct u64_styles_part_mut_pair x) {
    return x;
}
bool u64_styles_part_mut_pair_equal(struct u64_styles_part_mut_pair a, struct u64_styles_part_mut_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_styles_part_mut_pair_compare(struct u64_styles_part_mut_pair a, struct u64_styles_part_mut_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : 0;
}
struct u64_styles_part_mut_pair_option u64_styles_part_mut_pair_option_clone(struct u64_styles_part_mut_pair_option x) {
    return x;
}
bool u64_styles_part_mut_pair_option_equal(struct u64_styles_part_mut_pair_option a, struct u64_styles_part_mut_pair_option b) {
    return a.some == b.some && (!a.some || u64_styles_part_mut_pair_equal(a.value, b.value));
}
int u64_styles_part_mut_pair_option_compare(struct u64_styles_part_mut_pair_option a, struct u64_styles_part_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_styles_part_mut_pair_compare(a.value, b.value);
}
struct u64_styles_part_mut_pair_option_x2 u64_styles_part_mut_pair_option_x2_clone(const struct u64_styles_part_mut_pair_option_x2 *x) {
    return *x;
}
bool u64_styles_part_mut_pair_option_x2_equal(const struct u64_styles_part_mut_pair_option_x2 *a, const struct u64_styles_part_mut_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_styles_part_mut_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u64_styles_part_mut_pair_option_x2_compare(const struct u64_styles_part_mut_pair_option_x2 *a, const struct u64_styles_part_mut_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_styles_part_mut_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_styles_part_mut_pair_option_x2_x32 u64_styles_part_mut_pair_option_x2_x32_clone(const struct u64_styles_part_mut_pair_option_x2_x32 *x) {
    return *x;
}
bool u64_styles_part_mut_pair_option_x2_x32_equal(const struct u64_styles_part_mut_pair_option_x2_x32 *a, const struct u64_styles_part_mut_pair_option_x2_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_styles_part_mut_pair_option_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int u64_styles_part_mut_pair_option_x2_x32_compare(const struct u64_styles_part_mut_pair_option_x2_x32 *a, const struct u64_styles_part_mut_pair_option_x2_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_styles_part_mut_pair_option_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct recent_styles_part_mut recent_styles_part_mut_clone(const struct recent_styles_part_mut *x) {
    return *x;
}
bool recent_styles_part_mut_equal(const struct recent_styles_part_mut *a, const struct recent_styles_part_mut *b) {
    return u64_styles_part_mut_pair_option_x2_x32_equal(&a->value, &b->value);
}
int recent_styles_part_mut_compare(const struct recent_styles_part_mut *a, const struct recent_styles_part_mut *b) {
    return u64_styles_part_mut_pair_option_x2_x32_compare(&a->value, &b->value);
}
struct recent_properties recent_properties_clone(const struct recent_properties *x) {
    struct recent_properties copy = *x;
    copy.slots = recent_properties_properties_clone(&copy.slots);
    return copy;
}
bool recent_properties_equal(const struct recent_properties *a, const struct recent_properties *b) {
    return recent_properties_properties_equal(&a->slots, &b->slots) && recent_styles_part_mut_equal(&a->parts, &b->parts);
}
int recent_properties_compare(const struct recent_properties *a, const struct recent_properties *b) {
    int order = recent_properties_properties_compare(&a->slots, &b->slots);
    return order ? order : recent_styles_part_mut_compare(&a->parts, &b->parts);
}
struct recent_properties recent_properties_default(void) {
    return (struct recent_properties){.slots = recent_properties_properties_default(), .parts = recent_styles_part_mut_default()};
}
struct operand operand_clone(struct operand x) {
    return x;
}
bool operand_equal(struct operand a, struct operand b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case OPERAND_TEXT:
        return slice_equal(a.text, b.text);
    case OPERAND_BOOL:
        return a.bool_ == b.bool_;
    case OPERAND_LEVEL:
        return a.level == b.level;
    case OPERAND_NUMBER:
        return a.number == b.number;
    default:
        return true;
    }
}
int operand_compare(struct operand a, struct operand b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case OPERAND_TEXT: {
        return slice_compare(a.text, b.text);
    }
    case OPERAND_BOOL: {
        return (a.bool_ > b.bool_) - (a.bool_ < b.bool_);
    }
    case OPERAND_LEVEL: {
        return (a.level > b.level) - (a.level < b.level);
    }
    case OPERAND_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    default:
        return 0;
    }
}
struct properties_typography properties_typography_clone(const struct properties_typography *x) {
    return *x;
}
bool properties_typography_equal(const struct properties_typography *a, const struct properties_typography *b) {
    return f32_option_equal(a->font, b->font)
        && u32_x2_option_equal(a->color, b->color)
        && a->weight == b->weight
        && a->own_weight == b->own_weight
        && a->alignment == b->alignment
        && a->direction == b->direction
        && a->baseline == b->baseline
        && a->line_height == b->line_height
        && a->has_line_height == b->has_line_height
#if EXACT_TYPOGRAPHY
        && text_face_equal(a->face, b->face)
#endif
        ;
}
int properties_typography_compare(const struct properties_typography *a, const struct properties_typography *b) {
    int order = 0;
    if (!order) order = f32_option_compare(a->font, b->font);
    if (!order) order = u32_x2_option_compare(a->color, b->color);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->own_weight > b->own_weight) - (a->own_weight < b->own_weight);
    if (!order) order = (a->alignment > b->alignment) - (a->alignment < b->alignment);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (a->line_height > b->line_height) - (a->line_height < b->line_height);
    if (!order) order = (a->has_line_height > b->has_line_height) - (a->has_line_height < b->has_line_height);
#if EXACT_TYPOGRAPHY
    if (!order) order = text_face_compare(a->face, b->face);
#endif
    return order;
}
struct properties_typography_option properties_typography_option_clone(struct properties_typography_option x) {
    return x;
}
bool properties_typography_option_equal(struct properties_typography_option a, struct properties_typography_option b) {
    return a.some == b.some && (!a.some || properties_typography_equal(&a.value, &b.value));
}
int properties_typography_option_compare(struct properties_typography_option a, struct properties_typography_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return properties_typography_compare(&a.value, &b.value);
}
struct display_fields display_fields_clone(const struct display_fields *x) {
    return *x;
}
bool display_fields_equal(const struct display_fields *a, const struct display_fields *b) {
    return properties_typography_option_equal(a->typography, b->typography) && u32_option_equal(a->role, b->role) && u32_f32_u32_triple_option_equal(a->heading, b->heading) && slice_option_equal(a->label, b->label) && slice_option_equal(a->text, b->text);
}
int display_fields_compare(const struct display_fields *a, const struct display_fields *b) {
    int order = properties_typography_option_compare(a->typography, b->typography);
    if (!order) order = u32_option_compare(a->role, b->role);
    if (!order) order = u32_f32_u32_triple_option_compare(a->heading, b->heading);
    if (!order) order = slice_option_compare(a->label, b->label);
    return order ? order : slice_option_compare(a->text, b->text);
}
struct image_fields image_fields_clone(const struct image_fields *x) {
    return *x;
}
bool image_fields_equal(const struct image_fields *a, const struct image_fields *b) {
    return a->kind == b->kind && slice_equal(a->source, b->source) && u32_x2_option_equal(a->tint, b->tint);
}
int image_fields_compare(const struct image_fields *a, const struct image_fields *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->source, b->source);
    return order ? order : u32_x2_option_compare(a->tint, b->tint);
}
struct styles_part_mut_list styles_part_mut_list_clone(struct styles_part_mut_list x) {
    struct styles_part_mut_list copy = COPY(x);
    return copy;
}
bool styles_part_mut_list_equal(struct styles_part_mut_list a, struct styles_part_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int styles_part_mut_list_compare(struct styles_part_mut_list a, struct styles_part_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = 0;
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_styles_retained core_styles_retained_clone(const struct core_styles_retained *x) {
    struct core_styles_retained copy = *x;
    switch (copy.kind) {
    case CORE_STYLES_RETAINED_PLAIN:
        copy.plain = properties_fields_clone(&copy.plain);
        break;
    case CORE_STYLES_RETAINED_EXTENDED:
        copy.extended.own = copy.extended.own ? BOX(properties_fields_clone(copy.extended.own)) : nullptr;
        copy.extended.parts = styles_part_mut_list_clone(copy.extended.parts);
        break;
    default:
        break;
    }
    return copy;
}
bool core_styles_retained_equal(const struct core_styles_retained *a, const struct core_styles_retained *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_STYLES_RETAINED_PLAIN:
        return properties_fields_equal(&a->plain, &b->plain);
    case CORE_STYLES_RETAINED_EXTENDED:
        return (a->extended.own == b->extended.own || (a->extended.own && b->extended.own && properties_fields_equal(a->extended.own, b->extended.own))) && styles_part_mut_list_equal(a->extended.parts, b->extended.parts);
    default:
        return true;
    }
}
int core_styles_retained_compare(const struct core_styles_retained *a, const struct core_styles_retained *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_STYLES_RETAINED_PLAIN: {
        return properties_fields_compare(&a->plain, &b->plain);
    }
    case CORE_STYLES_RETAINED_EXTENDED: {
        int order = (!a->extended.own || !b->extended.own ? !!a->extended.own - !!b->extended.own : properties_fields_compare(a->extended.own, b->extended.own));
        return order ? order : styles_part_mut_list_compare(a->extended.parts, b->extended.parts);
    }
    default:
        return 0;
    }
}
struct map_part_u32_x2 map_part_u32_x2_clone(const struct map_part_u32_x2 *x) {
    struct map_part_u32_x2 copy = *x;
    copy.value = u16_u32_x2_pair_list_clone(copy.value);
    return copy;
}
bool map_part_u32_x2_equal(const struct map_part_u32_x2 *a, const struct map_part_u32_x2 *b) {
    return u16_u32_x2_pair_list_equal(a->value, b->value);
}
int map_part_u32_x2_compare(const struct map_part_u32_x2 *a, const struct map_part_u32_x2 *b) {
    return u16_u32_x2_pair_list_compare(a->value, b->value);
}
struct map_part_u32 map_part_u32_clone(const struct map_part_u32 *x) {
    struct map_part_u32 copy = *x;
    copy.value = u16_u32_pair_list_clone(copy.value);
    return copy;
}
bool map_part_u32_equal(const struct map_part_u32 *a, const struct map_part_u32 *b) {
    return u16_u32_pair_list_equal(a->value, b->value);
}
int map_part_u32_compare(const struct map_part_u32 *a, const struct map_part_u32 *b) {
    return u16_u32_pair_list_compare(a->value, b->value);
}
struct slot_set slot_set_clone(const struct slot_set *x) {
    struct slot_set copy = *x;
    switch (copy.kind) {
    case SLOT_SET_MANY:
        copy.many = directory_directory_slot_id_clone(&copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool slot_set_equal(const struct slot_set *a, const struct slot_set *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SLOT_SET_ONE:
        return slot_id_equal(a->one, b->one);
    case SLOT_SET_MANY:
        return directory_directory_slot_id_equal(&a->many, &b->many);
    default:
        return true;
    }
}
int slot_set_compare(const struct slot_set *a, const struct slot_set *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SLOT_SET_ONE: {
        return slot_id_compare(a->one, b->one);
    }
    case SLOT_SET_MANY: {
        return directory_directory_slot_id_compare(&a->many, &b->many);
    }
    default:
        return 0;
    }
}
struct slice_slot_set_pair_list slice_slot_set_pair_list_clone(struct slice_slot_set_pair_list x) {
    struct slice_slot_set_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_slot_set_pair_clone(item);
    return copy;
}
bool slice_slot_set_pair_list_equal(struct slice_slot_set_pair_list a, struct slice_slot_set_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slot_set_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slot_set_pair_list_compare(struct slice_slot_set_pair_list a, struct slice_slot_set_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slot_set_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct name_bucket name_bucket_clone(const struct name_bucket *x) {
    struct name_bucket copy = *x;
    switch (copy.kind) {
    case NAME_BUCKET_ONE:
        copy.one.second = slot_set_clone(&copy.one.second);
        break;
    case NAME_BUCKET_MANY:
        copy.many = slice_slot_set_pair_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool name_bucket_equal(const struct name_bucket *a, const struct name_bucket *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case NAME_BUCKET_ONE:
        return slice_equal(a->one.first, b->one.first) && slot_set_equal(&a->one.second, &b->one.second);
    case NAME_BUCKET_MANY:
        return slice_slot_set_pair_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int name_bucket_compare(const struct name_bucket *a, const struct name_bucket *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case NAME_BUCKET_ONE: {
        int order = slice_compare(a->one.first, b->one.first);
        return order ? order : slot_set_compare(&a->one.second, &b->one.second);
    }
    case NAME_BUCKET_MANY: {
        return slice_slot_set_pair_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct scene_names_names scene_names_names_clone(const struct scene_names_names *x) {
    struct scene_names_names copy = *x;
    copy.order = directory_directory_slot_id_slice_option_bool_triple_clone(&copy.order);
    copy.buckets = directory_directory_name_bucket_clone(&copy.buckets);
    return copy;
}
bool scene_names_names_equal(const struct scene_names_names *a, const struct scene_names_names *b) {
    return directory_directory_slot_id_slice_option_bool_triple_equal(&a->order, &b->order) && directory_directory_name_bucket_equal(&a->buckets, &b->buckets);
}
int scene_names_names_compare(const struct scene_names_names *a, const struct scene_names_names *b) {
    int order = directory_directory_slot_id_slice_option_bool_triple_compare(&a->order, &b->order);
    return order ? order : directory_directory_name_bucket_compare(&a->buckets, &b->buckets);
}
struct scene_names_names scene_names_names_default(void) {
    return (struct scene_names_names){.order = directory_directory_slot_id_slice_option_bool_triple_default(), .buckets = directory_directory_name_bucket_default()};
}
struct region_position region_position_clone(struct region_position x) {
    return x;
}
bool region_position_equal(struct region_position a, struct region_position b) {
    return slot_id_equal(a.parent, b.parent) && a.cut == b.cut;
}
int region_position_compare(struct region_position a, struct region_position b) {
    int order = slot_id_compare(a.parent, b.parent);
    return order ? order : (a.cut > b.cut) - (a.cut < b.cut);
}
struct u32_slot_id_pair_list_shared_list u32_slot_id_pair_list_shared_list_clone(struct u32_slot_id_pair_list_shared_list x) {
    struct u32_slot_id_pair_list_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool u32_slot_id_pair_list_shared_list_equal(struct u32_slot_id_pair_list_shared_list a, struct u32_slot_id_pair_list_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_slot_id_pair_list_equal((*a.at[i]), (*b.at[i])))))) return false;
    return true;
}
int u32_slot_id_pair_list_shared_list_compare(struct u32_slot_id_pair_list_shared_list a, struct u32_slot_id_pair_list_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_slot_id_pair_list_compare((*a.at[i]), (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct number_index_slot_id number_index_slot_id_clone(const struct number_index_slot_id *x) {
    struct number_index_slot_id copy = *x;
    copy.value = u32_slot_id_pair_list_shared_list_clone(copy.value);
    return copy;
}
int number_index_slot_id_compare(const struct number_index_slot_id *a, const struct number_index_slot_id *b) {
    return u32_slot_id_pair_list_shared_list_compare(a->value, b->value);
}
struct u32_slot_id_u32_pair_pair_list_shared_list u32_slot_id_u32_pair_pair_list_shared_list_clone(struct u32_slot_id_u32_pair_pair_list_shared_list x) {
    struct u32_slot_id_u32_pair_pair_list_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool u32_slot_id_u32_pair_pair_list_shared_list_equal(struct u32_slot_id_u32_pair_pair_list_shared_list a, struct u32_slot_id_u32_pair_pair_list_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_slot_id_u32_pair_pair_list_equal((*a.at[i]), (*b.at[i])))))) return false;
    return true;
}
int u32_slot_id_u32_pair_pair_list_shared_list_compare(struct u32_slot_id_u32_pair_pair_list_shared_list a, struct u32_slot_id_u32_pair_pair_list_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_slot_id_u32_pair_pair_list_compare((*a.at[i]), (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct number_index_slot_id_u32_pair number_index_slot_id_u32_pair_clone(const struct number_index_slot_id_u32_pair *x) {
    struct number_index_slot_id_u32_pair copy = *x;
    copy.value = u32_slot_id_u32_pair_pair_list_shared_list_clone(copy.value);
    return copy;
}
int number_index_slot_id_u32_pair_compare(const struct number_index_slot_id_u32_pair *a, const struct number_index_slot_id_u32_pair *b) {
    return u32_slot_id_u32_pair_pair_list_shared_list_compare(a->value, b->value);
}
struct reused_numbers reused_numbers_clone(const struct reused_numbers *x) {
    struct reused_numbers copy = *x;
    copy.rebound = number_index_slot_id_u32_pair_clone(&copy.rebound);
    copy.by_number = number_index_slot_id_clone(&copy.by_number);
    return copy;
}
bool reused_numbers_equal(const struct reused_numbers *a, const struct reused_numbers *b) {
    return number_index_slot_id_u32_pair_equal(&a->rebound, &b->rebound) && number_index_slot_id_equal(&a->by_number, &b->by_number);
}
int reused_numbers_compare(const struct reused_numbers *a, const struct reused_numbers *b) {
    int order = number_index_slot_id_u32_pair_compare(&a->rebound, &b->rebound);
    return order ? order : number_index_slot_id_compare(&a->by_number, &b->by_number);
}
struct reused_numbers reused_numbers_default(void) {
    return (struct reused_numbers){.rebound = number_index_slot_id_u32_pair_default(), .by_number = number_index_slot_id_default()};
}
struct node_numbers node_numbers_clone(const struct node_numbers *x) {
    struct node_numbers copy = *x;
    copy.reused = SHARE(copy.reused);
    copy.scroll_offsets = SHARE(copy.scroll_offsets);
    return copy;
}
bool node_numbers_equal(const struct node_numbers *a, const struct node_numbers *b) {
    return (a->reused == b->reused || (a->reused && b->reused && reused_numbers_equal(a->reused, b->reused))) && (a->scroll_offsets == b->scroll_offsets || (a->scroll_offsets && b->scroll_offsets && slot_id_f64_f64_pair_map_equal((*a->scroll_offsets), (*b->scroll_offsets))));
}
int node_numbers_compare(const struct node_numbers *a, const struct node_numbers *b) {
    int order = (!a->reused || !b->reused ? !!a->reused - !!b->reused : reused_numbers_compare(a->reused, b->reused));
    return order ? order : (!a->scroll_offsets || !b->scroll_offsets ? !!a->scroll_offsets - !!b->scroll_offsets : slot_id_f64_f64_pair_map_compare((*a->scroll_offsets), (*b->scroll_offsets)));
}
struct staged_numbers staged_numbers_clone(const struct staged_numbers *x) {
    struct staged_numbers copy = *x;
    copy.by_id = slot_id_u32_map_clone(copy.by_id);
    copy.order = slot_id_u32_pair_list_clone(copy.order);
    return copy;
}
bool staged_numbers_equal(const struct staged_numbers *a, const struct staged_numbers *b) {
    return slot_id_u32_map_equal(a->by_id, b->by_id) && slot_id_u32_pair_list_equal(a->order, b->order);
}
int staged_numbers_compare(const struct staged_numbers *a, const struct staged_numbers *b) {
    int order = slot_id_u32_map_compare(a->by_id, b->by_id);
    return order ? order : slot_id_u32_pair_list_compare(a->order, b->order);
}
struct host_row host_row_clone(const struct host_row *x) {
    struct host_row copy = *x;
    copy.children = u32_list_clone(copy.children);
    copy.row = text_node_clone(&copy.row);
    return copy;
}
bool host_row_equal(const struct host_row *a, const struct host_row *b) {
    return a->node == b->node && a->generation == b->generation && u32_list_equal(a->children, b->children) && text_node_equal(&a->row, &b->row) && u32_option_equal(a->outlet, b->outlet) && u64_option_equal(a->key, b->key);
}
int host_row_compare(const struct host_row *a, const struct host_row *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = u32_list_compare(a->children, b->children);
    if (!order) order = text_node_compare(&a->row, &b->row);
    if (!order) order = u32_option_compare(a->outlet, b->outlet);
    return order ? order : u64_option_compare(a->key, b->key);
}
struct published_rows published_rows_clone(const struct published_rows *x) {
    struct published_rows copy = *x;
    copy.initial = u32_x64_shared_list_clone(copy.initial);
    copy.reused = directory_directory_u32_clone(&copy.reused);
    return copy;
}
bool published_rows_equal(const struct published_rows *a, const struct published_rows *b) {
    return u32_x64_shared_list_equal(a->initial, b->initial) && directory_directory_u32_equal(&a->reused, &b->reused);
}
int published_rows_compare(const struct published_rows *a, const struct published_rows *b) {
    int order = u32_x64_shared_list_compare(a->initial, b->initial);
    return order ? order : directory_directory_u32_compare(&a->reused, &b->reused);
}
struct published_rows published_rows_default(void) {
    return (struct published_rows){.reused = directory_directory_u32_default()};
}
struct core_navigation_node core_navigation_node_clone(const struct core_navigation_node *x) {
    struct core_navigation_node copy = *x;
    copy.children = u32_list_clone(copy.children);
    return copy;
}
bool core_navigation_node_equal(const struct core_navigation_node *a, const struct core_navigation_node *b) {
    return a->facts == b->facts && u32_list_equal(a->children, b->children) && slice_option_equal(a->name, b->name) && a->start == b->start && a->end == b->end;
}
int core_navigation_node_compare(const struct core_navigation_node *a, const struct core_navigation_node *b) {
    int order = (a->facts > b->facts) - (a->facts < b->facts);
    if (!order) order = u32_list_compare(a->children, b->children);
    if (!order) order = slice_option_compare(a->name, b->name);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    return order ? order : (a->end > b->end) - (a->end < b->end);
}
struct shared_entry_slice shared_entry_slice_clone(const struct shared_entry_slice *x) {
    return *x;
}
bool shared_entry_slice_equal(const struct shared_entry_slice *a, const struct shared_entry_slice *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_SLICE_LIVE:
        return a->live.first == b->live.first && slice_equal(a->live.second, b->live.second);
    default:
        return true;
    }
}
int shared_entry_slice_compare(const struct shared_entry_slice *a, const struct shared_entry_slice *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_SLICE_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : slice_compare(a->live.second, b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_refusal_cause_option shared_entry_refusal_cause_option_clone(const struct shared_entry_refusal_cause_option *x) {
    return *x;
}
bool shared_entry_refusal_cause_option_equal(const struct shared_entry_refusal_cause_option *a, const struct shared_entry_refusal_cause_option *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_REFUSAL_CAUSE_OPTION_LIVE:
        return a->live.first == b->live.first && refusal_cause_option_equal(a->live.second, b->live.second);
    default:
        return true;
    }
}
int shared_entry_refusal_cause_option_compare(const struct shared_entry_refusal_cause_option *a, const struct shared_entry_refusal_cause_option *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_REFUSAL_CAUSE_OPTION_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : refusal_cause_option_compare(a->live.second, b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_stored_style shared_entry_stored_style_clone(const struct shared_entry_stored_style *x) {
    struct shared_entry_stored_style copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_STORED_STYLE_LIVE:
        copy.live.second = stored_style_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_stored_style_equal(const struct shared_entry_stored_style *a, const struct shared_entry_stored_style *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_STORED_STYLE_LIVE:
        return a->live.first == b->live.first && stored_style_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_stored_style_compare(const struct shared_entry_stored_style *a, const struct shared_entry_stored_style *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_STORED_STYLE_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : stored_style_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_storage_arena shared_entry_storage_arena_clone(const struct shared_entry_storage_arena *x) {
    struct shared_entry_storage_arena copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_STORAGE_ARENA_LIVE:
        copy.live.second = storage_arena_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_storage_arena_equal(const struct shared_entry_storage_arena *a, const struct shared_entry_storage_arena *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_STORAGE_ARENA_LIVE:
        return a->live.first == b->live.first && storage_arena_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_storage_arena_compare(const struct shared_entry_storage_arena *a, const struct shared_entry_storage_arena *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_STORAGE_ARENA_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : storage_arena_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_edit_record shared_entry_edit_record_clone(const struct shared_entry_edit_record *x) {
    struct shared_entry_edit_record copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_EDIT_RECORD_LIVE:
        copy.live.second = edit_record_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_edit_record_equal(const struct shared_entry_edit_record *a, const struct shared_entry_edit_record *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_EDIT_RECORD_LIVE:
        return a->live.first == b->live.first && edit_record_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_edit_record_compare(const struct shared_entry_edit_record *a, const struct shared_entry_edit_record *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_EDIT_RECORD_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : edit_record_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_scene_delta_page_edit_record shared_entry_scene_delta_page_edit_record_clone(const struct shared_entry_scene_delta_page_edit_record *x) {
    struct shared_entry_scene_delta_page_edit_record copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_EDIT_RECORD_LIVE:
        copy.live.second = scene_delta_page_edit_record_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_scene_delta_page_edit_record_equal(const struct shared_entry_scene_delta_page_edit_record *a, const struct shared_entry_scene_delta_page_edit_record *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_EDIT_RECORD_LIVE:
        return a->live.first == b->live.first && scene_delta_page_edit_record_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_scene_delta_page_edit_record_compare(const struct shared_entry_scene_delta_page_edit_record *a, const struct shared_entry_scene_delta_page_edit_record *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_EDIT_RECORD_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : scene_delta_page_edit_record_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_scene_delta_page_text_node shared_entry_scene_delta_page_text_node_clone(const struct shared_entry_scene_delta_page_text_node *x) {
    struct shared_entry_scene_delta_page_text_node copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_TEXT_NODE_LIVE:
        copy.live.second = scene_delta_page_text_node_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_scene_delta_page_text_node_equal(const struct shared_entry_scene_delta_page_text_node *a, const struct shared_entry_scene_delta_page_text_node *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_TEXT_NODE_LIVE:
        return a->live.first == b->live.first && scene_delta_page_text_node_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_scene_delta_page_text_node_compare(const struct shared_entry_scene_delta_page_text_node *a, const struct shared_entry_scene_delta_page_text_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_TEXT_NODE_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : scene_delta_page_text_node_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_scene_delta_page_pending_splices shared_entry_scene_delta_page_pending_splices_clone(const struct shared_entry_scene_delta_page_pending_splices *x) {
    struct shared_entry_scene_delta_page_pending_splices copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_PENDING_SPLICES_LIVE:
        copy.live.second = scene_delta_page_pending_splices_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_scene_delta_page_pending_splices_equal(const struct shared_entry_scene_delta_page_pending_splices *a, const struct shared_entry_scene_delta_page_pending_splices *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_PENDING_SPLICES_LIVE:
        return a->live.first == b->live.first && scene_delta_page_pending_splices_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_scene_delta_page_pending_splices_compare(const struct shared_entry_scene_delta_page_pending_splices *a, const struct shared_entry_scene_delta_page_pending_splices *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_SCENE_DELTA_PAGE_PENDING_SPLICES_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : scene_delta_page_pending_splices_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_text_node shared_entry_text_node_clone(const struct shared_entry_text_node *x) {
    struct shared_entry_text_node copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_TEXT_NODE_LIVE:
        copy.live.second = text_node_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_text_node_equal(const struct shared_entry_text_node *a, const struct shared_entry_text_node *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_TEXT_NODE_LIVE:
        return a->live.first == b->live.first && text_node_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_text_node_compare(const struct shared_entry_text_node *a, const struct shared_entry_text_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_TEXT_NODE_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : text_node_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_dir shared_entry_dir_clone(const struct shared_entry_dir *x) {
    struct shared_entry_dir copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_DIR_LIVE:
        copy.live.second = dir_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_dir_equal(const struct shared_entry_dir *a, const struct shared_entry_dir *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_DIR_LIVE:
        return a->live.first == b->live.first && dir_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_dir_compare(const struct shared_entry_dir *a, const struct shared_entry_dir *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_DIR_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : dir_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_directed_page shared_entry_directed_page_clone(const struct shared_entry_directed_page *x) {
    return *x;
}
bool shared_entry_directed_page_equal(const struct shared_entry_directed_page *a, const struct shared_entry_directed_page *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_DIRECTED_PAGE_LIVE:
        return a->live.first == b->live.first && directed_page_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_directed_page_compare(const struct shared_entry_directed_page *a, const struct shared_entry_directed_page *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_DIRECTED_PAGE_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : directed_page_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct shared_entry_core_styles_retained shared_entry_core_styles_retained_clone(const struct shared_entry_core_styles_retained *x) {
    struct shared_entry_core_styles_retained copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_CORE_STYLES_RETAINED_LIVE:
        copy.live.second = core_styles_retained_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_core_styles_retained_equal(const struct shared_entry_core_styles_retained *a, const struct shared_entry_core_styles_retained *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_CORE_STYLES_RETAINED_LIVE:
        return a->live.first == b->live.first && core_styles_retained_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_core_styles_retained_compare(const struct shared_entry_core_styles_retained *a, const struct shared_entry_core_styles_retained *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_CORE_STYLES_RETAINED_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : core_styles_retained_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct slot_id_x2 slot_id_x2_clone(const struct slot_id_x2 *x) {
    return *x;
}
bool slot_id_x2_equal(const struct slot_id_x2 *a, const struct slot_id_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slot_id_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slot_id_x2_compare(const struct slot_id_x2 *a, const struct slot_id_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slot_id_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct rope rope_clone(const struct rope *x) {
    struct rope copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool rope_equal(const struct rope *a, const struct rope *b) {
    return (a->value == b->value || (a->value && b->value && core_splices_node_equal(a->value, b->value)));
}
int rope_compare(const struct rope *a, const struct rope *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : core_splices_node_compare(a->value, b->value));
}
struct order_repr order_repr_clone(const struct order_repr *x) {
    struct order_repr copy = *x;
    switch (copy.kind) {
    case ORDER_REPR_ROPE:
        copy.rope = rope_clone(&copy.rope);
        break;
    default:
        break;
    }
    return copy;
}
bool order_repr_equal(const struct order_repr *a, const struct order_repr *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ORDER_REPR_ONE:
        return slot_id_equal(a->one, b->one);
    case ORDER_REPR_TWO:
        return slot_id_x2_equal(&a->two, &b->two);
    case ORDER_REPR_ROPE:
        return rope_equal(&a->rope, &b->rope);
    default:
        return true;
    }
}
int order_repr_compare(const struct order_repr *a, const struct order_repr *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ORDER_REPR_ONE: {
        return slot_id_compare(a->one, b->one);
    }
    case ORDER_REPR_TWO: {
        return slot_id_x2_compare(&a->two, &b->two);
    }
    case ORDER_REPR_ROPE: {
        return rope_compare(&a->rope, &b->rope);
    }
    default:
        return 0;
    }
}
struct child_order child_order_clone(const struct child_order *x) {
    struct child_order copy = *x;
    copy.value = order_repr_clone(&copy.value);
    return copy;
}
bool child_order_equal(const struct child_order *a, const struct child_order *b) {
    return order_repr_equal(&a->value, &b->value);
}
int child_order_compare(const struct child_order *a, const struct child_order *b) {
    return order_repr_compare(&a->value, &b->value);
}
struct origins origins_clone(const struct origins *x) {
    struct origins copy = *x;
    switch (copy.kind) {
    case ORIGINS_EDITED:
        copy.edited = rope_clone(&copy.edited);
        break;
    case ORIGINS_MOVED:
        copy.moved.spans = rope_clone(&copy.moved.spans);
        copy.moved.originals = rope_clone(&copy.moved.originals);
        break;
    default:
        break;
    }
    return copy;
}
bool origins_equal(const struct origins *a, const struct origins *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ORIGINS_EDITED:
        return rope_equal(&a->edited, &b->edited);
    case ORIGINS_MOVED:
        return rope_equal(&a->moved.spans, &b->moved.spans) && rope_equal(&a->moved.originals, &b->moved.originals);
    default:
        return true;
    }
}
int origins_compare(const struct origins *a, const struct origins *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ORIGINS_EDITED: {
        return rope_compare(&a->edited, &b->edited);
    }
    case ORIGINS_MOVED: {
        int order = rope_compare(&a->moved.spans, &b->moved.spans);
        return order ? order : rope_compare(&a->moved.originals, &b->moved.originals);
    }
    default:
        return 0;
    }
}
struct pending_splices pending_splices_clone(const struct pending_splices *x) {
    struct pending_splices copy = *x;
    copy.order = child_order_clone(&copy.order);
    copy.origins = origins_clone(&copy.origins);
    return copy;
}
bool pending_splices_equal(const struct pending_splices *a, const struct pending_splices *b) {
    return scene_base_equal(a->base, b->base) && slot_id_equal(a->parent, b->parent) && a->base_len == b->base_len && child_order_equal(&a->order, &b->order) && origins_equal(&a->origins, &b->origins);
}
int pending_splices_compare(const struct pending_splices *a, const struct pending_splices *b) {
    int order = scene_base_compare(a->base, b->base);
    if (!order) order = slot_id_compare(a->parent, b->parent);
    if (!order) order = (a->base_len > b->base_len) - (a->base_len < b->base_len);
    if (!order) order = child_order_compare(&a->order, &b->order);
    return order ? order : origins_compare(&a->origins, &b->origins);
}
struct shared_entry_pending_splices shared_entry_pending_splices_clone(const struct shared_entry_pending_splices *x) {
    struct shared_entry_pending_splices copy = *x;
    switch (copy.kind) {
    case SHARED_ENTRY_PENDING_SPLICES_LIVE:
        copy.live.second = pending_splices_clone(&copy.live.second);
        break;
    default:
        break;
    }
    return copy;
}
bool shared_entry_pending_splices_equal(const struct shared_entry_pending_splices *a, const struct shared_entry_pending_splices *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARED_ENTRY_PENDING_SPLICES_LIVE:
        return a->live.first == b->live.first && pending_splices_equal(&a->live.second, &b->live.second);
    default:
        return true;
    }
}
int shared_entry_pending_splices_compare(const struct shared_entry_pending_splices *a, const struct shared_entry_pending_splices *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARED_ENTRY_PENDING_SPLICES_LIVE: {
        int order = (a->live.first > b->live.first) - (a->live.first < b->live.first);
        return order ? order : pending_splices_compare(&a->live.second, &b->live.second);
    }
    default:
        return 0;
    }
}
struct core_slot_pages_u32_u32_str_id_option_pair_pair_option core_slot_pages_u32_u32_str_id_option_pair_pair_option_clone(const struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *x) {
    struct core_slot_pages_u32_u32_str_id_option_pair_pair_option copy = *x;
    copy.pages = u32_u32_str_id_option_pair_pair_option_x64_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_u32_u32_str_id_option_pair_pair_option_equal(const struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *a, const struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *b) {
    return u32_u32_str_id_option_pair_pair_option_x64_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_u32_u32_str_id_option_pair_pair_option_compare(const struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *a, const struct core_slot_pages_u32_u32_str_id_option_pair_pair_option *b) {
    return u32_u32_str_id_option_pair_pair_option_x64_box_list_compare(a->pages, b->pages);
}
struct shared_entry_slice_x16_box_list shared_entry_slice_x16_box_list_clone(struct shared_entry_slice_x16_box_list x) {
    struct shared_entry_slice_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool shared_entry_slice_x16_box_list_equal(struct shared_entry_slice_x16_box_list a, struct shared_entry_slice_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_slice_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_slice_x16_box_list_compare(struct shared_entry_slice_x16_box_list a, struct shared_entry_slice_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_slice_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_slice core_slot_pages_shared_entry_slice_clone(const struct core_slot_pages_shared_entry_slice *x) {
    struct core_slot_pages_shared_entry_slice copy = *x;
    copy.pages = shared_entry_slice_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_slice_equal(const struct core_slot_pages_shared_entry_slice *a, const struct core_slot_pages_shared_entry_slice *b) {
    return shared_entry_slice_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_slice_compare(const struct core_slot_pages_shared_entry_slice *a, const struct core_slot_pages_shared_entry_slice *b) {
    return shared_entry_slice_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_refusal_cause_option_x16_box_list shared_entry_refusal_cause_option_x16_box_list_clone(struct shared_entry_refusal_cause_option_x16_box_list x) {
    struct shared_entry_refusal_cause_option_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool shared_entry_refusal_cause_option_x16_box_list_equal(struct shared_entry_refusal_cause_option_x16_box_list a, struct shared_entry_refusal_cause_option_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_refusal_cause_option_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_refusal_cause_option_x16_box_list_compare(struct shared_entry_refusal_cause_option_x16_box_list a, struct shared_entry_refusal_cause_option_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_refusal_cause_option_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_refusal_cause_option core_slot_pages_shared_entry_refusal_cause_option_clone(const struct core_slot_pages_shared_entry_refusal_cause_option *x) {
    struct core_slot_pages_shared_entry_refusal_cause_option copy = *x;
    copy.pages = shared_entry_refusal_cause_option_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_refusal_cause_option_equal(const struct core_slot_pages_shared_entry_refusal_cause_option *a, const struct core_slot_pages_shared_entry_refusal_cause_option *b) {
    return shared_entry_refusal_cause_option_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_refusal_cause_option_compare(const struct core_slot_pages_shared_entry_refusal_cause_option *a, const struct core_slot_pages_shared_entry_refusal_cause_option *b) {
    return shared_entry_refusal_cause_option_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_stored_style_x16_box_list shared_entry_stored_style_x16_box_list_clone(struct shared_entry_stored_style_x16_box_list x) {
    struct shared_entry_stored_style_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_stored_style_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_stored_style_x16_box_list_equal(struct shared_entry_stored_style_x16_box_list a, struct shared_entry_stored_style_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_stored_style_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_stored_style_x16_box_list_compare(struct shared_entry_stored_style_x16_box_list a, struct shared_entry_stored_style_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_stored_style_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_stored_style core_slot_pages_shared_entry_stored_style_clone(const struct core_slot_pages_shared_entry_stored_style *x) {
    struct core_slot_pages_shared_entry_stored_style copy = *x;
    copy.pages = shared_entry_stored_style_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_stored_style_equal(const struct core_slot_pages_shared_entry_stored_style *a, const struct core_slot_pages_shared_entry_stored_style *b) {
    return shared_entry_stored_style_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_stored_style_compare(const struct core_slot_pages_shared_entry_stored_style *a, const struct core_slot_pages_shared_entry_stored_style *b) {
    return shared_entry_stored_style_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_storage_arena_x16_box_list shared_entry_storage_arena_x16_box_list_clone(struct shared_entry_storage_arena_x16_box_list x) {
    struct shared_entry_storage_arena_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_storage_arena_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_storage_arena_x16_box_list_equal(struct shared_entry_storage_arena_x16_box_list a, struct shared_entry_storage_arena_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_storage_arena_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_storage_arena_x16_box_list_compare(struct shared_entry_storage_arena_x16_box_list a, struct shared_entry_storage_arena_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_storage_arena_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_storage_arena core_slot_pages_shared_entry_storage_arena_clone(const struct core_slot_pages_shared_entry_storage_arena *x) {
    struct core_slot_pages_shared_entry_storage_arena copy = *x;
    copy.pages = shared_entry_storage_arena_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_storage_arena_equal(const struct core_slot_pages_shared_entry_storage_arena *a, const struct core_slot_pages_shared_entry_storage_arena *b) {
    return shared_entry_storage_arena_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_storage_arena_compare(const struct core_slot_pages_shared_entry_storage_arena *a, const struct core_slot_pages_shared_entry_storage_arena *b) {
    return shared_entry_storage_arena_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_edit_record_x16_box_list shared_entry_edit_record_x16_box_list_clone(struct shared_entry_edit_record_x16_box_list x) {
    struct shared_entry_edit_record_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_edit_record_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_edit_record_x16_box_list_equal(struct shared_entry_edit_record_x16_box_list a, struct shared_entry_edit_record_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_edit_record_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_edit_record_x16_box_list_compare(struct shared_entry_edit_record_x16_box_list a, struct shared_entry_edit_record_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_edit_record_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_edit_record core_slot_pages_shared_entry_edit_record_clone(const struct core_slot_pages_shared_entry_edit_record *x) {
    struct core_slot_pages_shared_entry_edit_record copy = *x;
    copy.pages = shared_entry_edit_record_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_edit_record_equal(const struct core_slot_pages_shared_entry_edit_record *a, const struct core_slot_pages_shared_entry_edit_record *b) {
    return shared_entry_edit_record_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_edit_record_compare(const struct core_slot_pages_shared_entry_edit_record *a, const struct core_slot_pages_shared_entry_edit_record *b) {
    return shared_entry_edit_record_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_scene_delta_page_edit_record_x16_box_list shared_entry_scene_delta_page_edit_record_x16_box_list_clone(struct shared_entry_scene_delta_page_edit_record_x16_box_list x) {
    struct shared_entry_scene_delta_page_edit_record_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_scene_delta_page_edit_record_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_scene_delta_page_edit_record_x16_box_list_equal(struct shared_entry_scene_delta_page_edit_record_x16_box_list a, struct shared_entry_scene_delta_page_edit_record_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_scene_delta_page_edit_record_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_scene_delta_page_edit_record_x16_box_list_compare(struct shared_entry_scene_delta_page_edit_record_x16_box_list a, struct shared_entry_scene_delta_page_edit_record_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_scene_delta_page_edit_record_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_scene_delta_page_edit_record core_slot_pages_shared_entry_scene_delta_page_edit_record_clone(const struct core_slot_pages_shared_entry_scene_delta_page_edit_record *x) {
    struct core_slot_pages_shared_entry_scene_delta_page_edit_record copy = *x;
    copy.pages = shared_entry_scene_delta_page_edit_record_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_scene_delta_page_edit_record_equal(const struct core_slot_pages_shared_entry_scene_delta_page_edit_record *a, const struct core_slot_pages_shared_entry_scene_delta_page_edit_record *b) {
    return shared_entry_scene_delta_page_edit_record_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_scene_delta_page_edit_record_compare(const struct core_slot_pages_shared_entry_scene_delta_page_edit_record *a, const struct core_slot_pages_shared_entry_scene_delta_page_edit_record *b) {
    return shared_entry_scene_delta_page_edit_record_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_scene_delta_page_text_node_x16_box_list shared_entry_scene_delta_page_text_node_x16_box_list_clone(struct shared_entry_scene_delta_page_text_node_x16_box_list x) {
    struct shared_entry_scene_delta_page_text_node_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_scene_delta_page_text_node_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_scene_delta_page_text_node_x16_box_list_equal(struct shared_entry_scene_delta_page_text_node_x16_box_list a, struct shared_entry_scene_delta_page_text_node_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_scene_delta_page_text_node_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_scene_delta_page_text_node_x16_box_list_compare(struct shared_entry_scene_delta_page_text_node_x16_box_list a, struct shared_entry_scene_delta_page_text_node_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_scene_delta_page_text_node_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_scene_delta_page_text_node core_slot_pages_shared_entry_scene_delta_page_text_node_clone(const struct core_slot_pages_shared_entry_scene_delta_page_text_node *x) {
    struct core_slot_pages_shared_entry_scene_delta_page_text_node copy = *x;
    copy.pages = shared_entry_scene_delta_page_text_node_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_scene_delta_page_text_node_equal(const struct core_slot_pages_shared_entry_scene_delta_page_text_node *a, const struct core_slot_pages_shared_entry_scene_delta_page_text_node *b) {
    return shared_entry_scene_delta_page_text_node_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_scene_delta_page_text_node_compare(const struct core_slot_pages_shared_entry_scene_delta_page_text_node *a, const struct core_slot_pages_shared_entry_scene_delta_page_text_node *b) {
    return shared_entry_scene_delta_page_text_node_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_scene_delta_page_pending_splices_x16_box_list shared_entry_scene_delta_page_pending_splices_x16_box_list_clone(struct shared_entry_scene_delta_page_pending_splices_x16_box_list x) {
    struct shared_entry_scene_delta_page_pending_splices_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_scene_delta_page_pending_splices_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_scene_delta_page_pending_splices_x16_box_list_equal(struct shared_entry_scene_delta_page_pending_splices_x16_box_list a, struct shared_entry_scene_delta_page_pending_splices_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_scene_delta_page_pending_splices_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_scene_delta_page_pending_splices_x16_box_list_compare(struct shared_entry_scene_delta_page_pending_splices_x16_box_list a, struct shared_entry_scene_delta_page_pending_splices_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_scene_delta_page_pending_splices_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_scene_delta_page_pending_splices core_slot_pages_shared_entry_scene_delta_page_pending_splices_clone(const struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *x) {
    struct core_slot_pages_shared_entry_scene_delta_page_pending_splices copy = *x;
    copy.pages = shared_entry_scene_delta_page_pending_splices_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_scene_delta_page_pending_splices_equal(const struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *a, const struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *b) {
    return shared_entry_scene_delta_page_pending_splices_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_scene_delta_page_pending_splices_compare(const struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *a, const struct core_slot_pages_shared_entry_scene_delta_page_pending_splices *b) {
    return shared_entry_scene_delta_page_pending_splices_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_text_node_x16_box_list shared_entry_text_node_x16_box_list_clone(struct shared_entry_text_node_x16_box_list x) {
    struct shared_entry_text_node_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_text_node_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_text_node_x16_box_list_equal(struct shared_entry_text_node_x16_box_list a, struct shared_entry_text_node_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_text_node_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_text_node_x16_box_list_compare(struct shared_entry_text_node_x16_box_list a, struct shared_entry_text_node_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_text_node_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_text_node core_slot_pages_shared_entry_text_node_clone(const struct core_slot_pages_shared_entry_text_node *x) {
    struct core_slot_pages_shared_entry_text_node copy = *x;
    copy.pages = shared_entry_text_node_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_text_node_equal(const struct core_slot_pages_shared_entry_text_node *a, const struct core_slot_pages_shared_entry_text_node *b) {
    return shared_entry_text_node_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_text_node_compare(const struct core_slot_pages_shared_entry_text_node *a, const struct core_slot_pages_shared_entry_text_node *b) {
    return shared_entry_text_node_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_dir_x16_box_list shared_entry_dir_x16_box_list_clone(struct shared_entry_dir_x16_box_list x) {
    struct shared_entry_dir_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_dir_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_dir_x16_box_list_equal(struct shared_entry_dir_x16_box_list a, struct shared_entry_dir_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_dir_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_dir_x16_box_list_compare(struct shared_entry_dir_x16_box_list a, struct shared_entry_dir_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_dir_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_dir core_slot_pages_shared_entry_dir_clone(const struct core_slot_pages_shared_entry_dir *x) {
    struct core_slot_pages_shared_entry_dir copy = *x;
    copy.pages = shared_entry_dir_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_dir_equal(const struct core_slot_pages_shared_entry_dir *a, const struct core_slot_pages_shared_entry_dir *b) {
    return shared_entry_dir_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_dir_compare(const struct core_slot_pages_shared_entry_dir *a, const struct core_slot_pages_shared_entry_dir *b) {
    return shared_entry_dir_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_directed_page_x16_box_list shared_entry_directed_page_x16_box_list_clone(struct shared_entry_directed_page_x16_box_list x) {
    struct shared_entry_directed_page_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool shared_entry_directed_page_x16_box_list_equal(struct shared_entry_directed_page_x16_box_list a, struct shared_entry_directed_page_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_directed_page_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_directed_page_x16_box_list_compare(struct shared_entry_directed_page_x16_box_list a, struct shared_entry_directed_page_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_directed_page_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_directed_page core_slot_pages_shared_entry_directed_page_clone(const struct core_slot_pages_shared_entry_directed_page *x) {
    struct core_slot_pages_shared_entry_directed_page copy = *x;
    copy.pages = shared_entry_directed_page_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_directed_page_equal(const struct core_slot_pages_shared_entry_directed_page *a, const struct core_slot_pages_shared_entry_directed_page *b) {
    return shared_entry_directed_page_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_directed_page_compare(const struct core_slot_pages_shared_entry_directed_page *a, const struct core_slot_pages_shared_entry_directed_page *b) {
    return shared_entry_directed_page_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_core_styles_retained_x16_box_list shared_entry_core_styles_retained_x16_box_list_clone(struct shared_entry_core_styles_retained_x16_box_list x) {
    struct shared_entry_core_styles_retained_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_core_styles_retained_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_core_styles_retained_x16_box_list_equal(struct shared_entry_core_styles_retained_x16_box_list a, struct shared_entry_core_styles_retained_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_core_styles_retained_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_core_styles_retained_x16_box_list_compare(struct shared_entry_core_styles_retained_x16_box_list a, struct shared_entry_core_styles_retained_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_core_styles_retained_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_core_styles_retained core_slot_pages_shared_entry_core_styles_retained_clone(const struct core_slot_pages_shared_entry_core_styles_retained *x) {
    struct core_slot_pages_shared_entry_core_styles_retained copy = *x;
    copy.pages = shared_entry_core_styles_retained_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_core_styles_retained_equal(const struct core_slot_pages_shared_entry_core_styles_retained *a, const struct core_slot_pages_shared_entry_core_styles_retained *b) {
    return shared_entry_core_styles_retained_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_core_styles_retained_compare(const struct core_slot_pages_shared_entry_core_styles_retained *a, const struct core_slot_pages_shared_entry_core_styles_retained *b) {
    return shared_entry_core_styles_retained_x16_box_list_compare(a->pages, b->pages);
}
struct shared_entry_pending_splices_x16_box_list shared_entry_pending_splices_x16_box_list_clone(struct shared_entry_pending_splices_x16_box_list x) {
    struct shared_entry_pending_splices_x16_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(shared_entry_pending_splices_x16_clone((*item))) : nullptr;
    return copy;
}
bool shared_entry_pending_splices_x16_box_list_equal(struct shared_entry_pending_splices_x16_box_list a, struct shared_entry_pending_splices_x16_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shared_entry_pending_splices_x16_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shared_entry_pending_splices_x16_box_list_compare(struct shared_entry_pending_splices_x16_box_list a, struct shared_entry_pending_splices_x16_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shared_entry_pending_splices_x16_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_slot_pages_shared_entry_pending_splices core_slot_pages_shared_entry_pending_splices_clone(const struct core_slot_pages_shared_entry_pending_splices *x) {
    struct core_slot_pages_shared_entry_pending_splices copy = *x;
    copy.pages = shared_entry_pending_splices_x16_box_list_clone(copy.pages);
    return copy;
}
bool core_slot_pages_shared_entry_pending_splices_equal(const struct core_slot_pages_shared_entry_pending_splices *a, const struct core_slot_pages_shared_entry_pending_splices *b) {
    return shared_entry_pending_splices_x16_box_list_equal(a->pages, b->pages);
}
int core_slot_pages_shared_entry_pending_splices_compare(const struct core_slot_pages_shared_entry_pending_splices *a, const struct core_slot_pages_shared_entry_pending_splices *b) {
    return shared_entry_pending_splices_x16_box_list_compare(a->pages, b->pages);
}
struct paged_column_u32_str_id_option_pair paged_column_u32_str_id_option_pair_clone(const struct paged_column_u32_str_id_option_pair *x) {
    struct paged_column_u32_str_id_option_pair copy = *x;
    copy.rows = core_slot_pages_u32_u32_str_id_option_pair_pair_option_clone(&copy.rows);
    return copy;
}
bool paged_column_u32_str_id_option_pair_equal(const struct paged_column_u32_str_id_option_pair *a, const struct paged_column_u32_str_id_option_pair *b) {
    return core_slot_pages_u32_u32_str_id_option_pair_pair_option_equal(&a->rows, &b->rows);
}
int paged_column_u32_str_id_option_pair_compare(const struct paged_column_u32_str_id_option_pair *a, const struct paged_column_u32_str_id_option_pair *b) {
    return core_slot_pages_u32_u32_str_id_option_pair_pair_option_compare(&a->rows, &b->rows);
}
struct removed_pages removed_pages_clone(const struct removed_pages *x) {
    return *x;
}
bool removed_pages_equal(const struct removed_pages *a, const struct removed_pages *b) {
    return u64_x16_equal(&a->value, &b->value);
}
int removed_pages_compare(const struct removed_pages *a, const struct removed_pages *b) {
    return u64_x16_compare(&a->value, &b->value);
}
struct splices_source splices_source_clone(const struct splices_source *x) {
    struct splices_source copy = *x;
    switch (copy.kind) {
    case SPLICES_SOURCE_CHILDREN:
        copy.children = slot_id_list_clone(copy.children);
        break;
    default:
        break;
    }
    return copy;
}
bool splices_source_equal(const struct splices_source *a, const struct splices_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SPLICES_SOURCE_CHILDREN:
        return slot_id_list_equal(a->children, b->children);
    default:
        return true;
    }
}
int splices_source_compare(const struct splices_source *a, const struct splices_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SPLICES_SOURCE_CHILDREN: {
        return slot_id_list_compare(a->children, b->children);
    }
    default:
        return 0;
    }
}
struct splices_span splices_span_clone(const struct splices_span *x) {
    struct splices_span copy = *x;
    copy.source = splices_source_clone(&copy.source);
    return copy;
}
bool splices_span_equal(const struct splices_span *a, const struct splices_span *b) {
    return splices_source_equal(&a->source, &b->source) && a->start == b->start && a->len == b->len;
}
int splices_span_compare(const struct splices_span *a, const struct splices_span *b) {
    int order = splices_source_compare(&a->source, &b->source);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
struct splices_kind splices_kind_clone(const struct splices_kind *x) {
    struct splices_kind copy = *x;
    switch (copy.kind) {
    case SPLICES_KIND_LEAF:
        copy.leaf = splices_span_clone(&copy.leaf);
        break;
    case SPLICES_KIND_FORK:
        copy.fork.first = rope_clone(&copy.fork.first);
        copy.fork.second = rope_clone(&copy.fork.second);
        break;
    default:
        break;
    }
    return copy;
}
bool splices_kind_equal(const struct splices_kind *a, const struct splices_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SPLICES_KIND_LEAF:
        return splices_span_equal(&a->leaf, &b->leaf);
    case SPLICES_KIND_FORK:
        return rope_equal(&a->fork.first, &b->fork.first) && rope_equal(&a->fork.second, &b->fork.second);
    default:
        return true;
    }
}
int splices_kind_compare(const struct splices_kind *a, const struct splices_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SPLICES_KIND_LEAF: {
        return splices_span_compare(&a->leaf, &b->leaf);
    }
    case SPLICES_KIND_FORK: {
        int order = rope_compare(&a->fork.first, &b->fork.first);
        return order ? order : rope_compare(&a->fork.second, &b->fork.second);
    }
    default:
        return 0;
    }
}
struct core_splices_node core_splices_node_clone(const struct core_splices_node *x) {
    struct core_splices_node copy = *x;
    copy.kind = splices_kind_clone(&copy.kind);
    return copy;
}
bool core_splices_node_equal(const struct core_splices_node *a, const struct core_splices_node *b) {
    return a->len == b->len && a->height == b->height && a->retains == b->retains && a->inserted == b->inserted && u32_option_equal(a->first_base, b->first_base) && u32_option_equal(a->end_base, b->end_base) && a->monotone == b->monotone && splices_kind_equal(&a->kind, &b->kind);
}
int core_splices_node_compare(const struct core_splices_node *a, const struct core_splices_node *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->retains > b->retains) - (a->retains < b->retains);
    if (!order) order = (a->inserted > b->inserted) - (a->inserted < b->inserted);
    if (!order) order = u32_option_compare(a->first_base, b->first_base);
    if (!order) order = u32_option_compare(a->end_base, b->end_base);
    if (!order) order = (a->monotone > b->monotone) - (a->monotone < b->monotone);
    return order ? order : splices_kind_compare(&a->kind, &b->kind);
}
struct u32_slot_id_pair_list u32_slot_id_pair_list_clone(struct u32_slot_id_pair_list x) {
    struct u32_slot_id_pair_list copy = COPY(x);
    return copy;
}
bool u32_slot_id_pair_list_equal(struct u32_slot_id_pair_list a, struct u32_slot_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slot_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_slot_id_pair_list_compare(struct u32_slot_id_pair_list a, struct u32_slot_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slot_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct turn_splices turn_splices_clone(const struct turn_splices *x) {
    struct turn_splices copy = *x;
    copy.anchors = u32_slot_id_pair_list_clone(copy.anchors);
    copy.edits = splice_edit_list_clone(copy.edits);
    return copy;
}
bool turn_splices_equal(const struct turn_splices *a, const struct turn_splices *b) {
    return scene_base_equal(a->base, b->base) && slot_id_equal(a->parent, b->parent) && u32_slot_id_pair_list_equal(a->anchors, b->anchors) && splice_edit_list_equal(a->edits, b->edits) && a->head == b->head;
}
int turn_splices_compare(const struct turn_splices *a, const struct turn_splices *b) {
    int order = scene_base_compare(a->base, b->base);
    if (!order) order = slot_id_compare(a->parent, b->parent);
    if (!order) order = u32_slot_id_pair_list_compare(a->anchors, b->anchors);
    if (!order) order = splice_edit_list_compare(a->edits, b->edits);
    return order ? order : (a->head > b->head) - (a->head < b->head);
}
struct style_operand style_operand_clone(const struct style_operand *x) {
    return *x;
}
bool style_operand_equal(const struct style_operand *a, const struct style_operand *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STYLE_OPERAND_VALUE:
        return value_style_value_equal(a->value, b->value);
    case STYLE_OPERAND_IMPLIED:
        return value_style_value_equal(a->implied, b->implied);
    case STYLE_OPERAND_VAR:
        return a->var.token == b->var.token && value_style_value_option_equal(a->var.fallback, b->var.fallback);
    default:
        return true;
    }
}
int style_operand_compare(const struct style_operand *a, const struct style_operand *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STYLE_OPERAND_VALUE: {
        return value_style_value_compare(a->value, b->value);
    }
    case STYLE_OPERAND_IMPLIED: {
        return value_style_value_compare(a->implied, b->implied);
    }
    case STYLE_OPERAND_VAR: {
        int order = (a->var.token > b->var.token) - (a->var.token < b->var.token);
        return order ? order : value_style_value_option_compare(a->var.fallback, b->var.fallback);
    }
    default:
        return 0;
    }
}
struct selector selector_clone(struct selector x) {
    return x;
}
bool selector_equal(struct selector a, struct selector b) {
    return a.hover == b.hover && a.focus == b.focus && a.last_child == b.last_child && u16_u16_pair_option_equal(a.attribute, b.attribute);
}
int selector_compare(struct selector a, struct selector b) {
    int order = (a.hover > b.hover) - (a.hover < b.hover);
    if (!order) order = (a.focus > b.focus) - (a.focus < b.focus);
    if (!order) order = (a.last_child > b.last_child) - (a.last_child < b.last_child);
    return order ? order : u16_u16_pair_option_compare(a.attribute, b.attribute);
}
struct style_rule style_rule_clone(const struct style_rule *x) {
    return *x;
}
bool style_rule_equal(const struct style_rule *a, const struct style_rule *b) {
    return selector_equal(a->selector, b->selector) && a->specificity == b->specificity && a->order == b->order && style_prop_id_equal(a->property, b->property) && style_operand_equal(&a->operand, &b->operand);
}
int style_rule_compare(const struct style_rule *a, const struct style_rule *b) {
    int order = selector_compare(a->selector, b->selector);
    if (!order) order = (a->specificity > b->specificity) - (a->specificity < b->specificity);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = style_prop_id_compare(a->property, b->property);
    return order ? order : style_operand_compare(&a->operand, &b->operand);
}
struct core_style_ir_input core_style_ir_input_clone(struct core_style_ir_input x) {
    return x;
}
bool core_style_ir_input_equal(struct core_style_ir_input a, struct core_style_ir_input b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORE_STYLE_IR_INPUT_ATTRIBUTE:
        return a.attribute == b.attribute;
    default:
        return true;
    }
}
int core_style_ir_input_compare(struct core_style_ir_input a, struct core_style_ir_input b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORE_STYLE_IR_INPUT_ATTRIBUTE: {
        return (a.attribute > b.attribute) - (a.attribute < b.attribute);
    }
    default:
        return 0;
    }
}
struct style_rule_list style_rule_list_clone(struct style_rule_list x) {
    struct style_rule_list copy = COPY(x);
    return copy;
}
bool style_rule_list_equal(struct style_rule_list a, struct style_rule_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_rule_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_rule_list_compare(struct style_rule_list a, struct style_rule_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_rule_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_style_ir_input_size_pair_list core_style_ir_input_size_pair_list_clone(struct core_style_ir_input_size_pair_list x) {
    struct core_style_ir_input_size_pair_list copy = COPY(x);
    return copy;
}
bool core_style_ir_input_size_pair_list_equal(struct core_style_ir_input_size_pair_list a, struct core_style_ir_input_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_style_ir_input_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_style_ir_input_size_pair_list_compare(struct core_style_ir_input_size_pair_list a, struct core_style_ir_input_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_style_ir_input_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_ir style_ir_clone(const struct style_ir *x) {
    struct style_ir copy = *x;
    copy.rules = style_rule_list_clone(copy.rules);
    copy.subscriptions = core_style_ir_input_size_pair_list_clone(copy.subscriptions);
    return copy;
}
bool style_ir_equal(const struct style_ir *a, const struct style_ir *b) {
    return style_rule_list_equal(a->rules, b->rules) && core_style_ir_input_size_pair_list_equal(a->subscriptions, b->subscriptions);
}
int style_ir_compare(const struct style_ir *a, const struct style_ir *b) {
    int order = style_rule_list_compare(a->rules, b->rules);
    return order ? order : core_style_ir_input_size_pair_list_compare(a->subscriptions, b->subscriptions);
}
struct literal_literal literal_literal_clone(struct literal_literal x) {
    return x;
}
bool literal_literal_equal(struct literal_literal a, struct literal_literal b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LITERAL_LITERAL_BOOL:
        return a.bool_ == b.bool_;
    case LITERAL_LITERAL_NUMBER:
        return a.number == b.number;
    case LITERAL_LITERAL_STR:
        return slice_equal(a.str, b.str);
    default:
        return true;
    }
}
int literal_literal_compare(struct literal_literal a, struct literal_literal b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LITERAL_LITERAL_BOOL: {
        return (a.bool_ > b.bool_) - (a.bool_ < b.bool_);
    }
    case LITERAL_LITERAL_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case LITERAL_LITERAL_STR: {
        return slice_compare(a.str, b.str);
    }
    default:
        return 0;
    }
}
struct named_row named_row_clone(const struct named_row *x) {
    return *x;
}
bool named_row_equal(const struct named_row *a, const struct named_row *b) {
    return f32_x13_equal(&a->sizes, &b->sizes) && f32_x13_equal(&a->ios_pitches, &b->ios_pitches) && u16_x4_equal(&a->weights, &b->weights) && u32_x4_equal(&a->leading, &b->leading);
}
int named_row_compare(const struct named_row *a, const struct named_row *b) {
    int order = f32_x13_compare(&a->sizes, &b->sizes);
    if (!order) order = f32_x13_compare(&a->ios_pitches, &b->ios_pitches);
    if (!order) order = u16_x4_compare(&a->weights, &b->weights);
    return order ? order : u32_x4_compare(&a->leading, &b->leading);
}
struct named_named named_named_clone(const struct named_named *x) {
    return *x;
}
bool named_named_equal(const struct named_named *a, const struct named_named *b) {
    return a->length == b->length && a->start == b->start && a->id == b->id && a->rem_line_height == b->rem_line_height && a->hold == b->hold && a->mark == b->mark && a->toggle == b->toggle && a->restyle == b->restyle;
}
int named_named_compare(const struct named_named *a, const struct named_named *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct named_held named_held_clone(const struct named_held *x) {
    struct named_held copy = *x;
    copy.marks = u64_list_clone(copy.marks);
    copy.pages = u32_list_clone(copy.pages);
    return copy;
}
bool named_held_equal(const struct named_held *a, const struct named_held *b) {
    return (a->link == b->link || (a->link && b->link && named_named_equal(a->link, b->link))) && a->paint == b->paint && u64_list_equal(a->marks, b->marks) && u32_list_equal(a->pages, b->pages);
}
int named_held_compare(const struct named_held *a, const struct named_held *b) {
    int order = (!a->link || !b->link ? !!a->link - !!b->link : named_named_compare(a->link, b->link));
    if (!order) order = 0;
    if (!order) order = u64_list_compare(a->marks, b->marks);
    return order ? order : u32_list_compare(a->pages, b->pages);
}
struct named_start named_start_clone(struct named_start x) {
    return x;
}
bool named_start_equal(struct named_start a, struct named_start b) {
    return a.column == b.column && u16_f32_pair_equal(a.font, b.font) && a.shorthand == b.shorthand && a.own_leading == b.own_leading && body_font_equal(a.body, b.body);
}
int named_start_compare(struct named_start a, struct named_start b) {
    int order = (a.column > b.column) - (a.column < b.column);
    if (!order) order = u16_f32_pair_compare(a.font, b.font);
    if (!order) order = (a.shorthand > b.shorthand) - (a.shorthand < b.shorthand);
    if (!order) order = (a.own_leading > b.own_leading) - (a.own_leading < b.own_leading);
    return order ? order : body_font_compare(a.body, b.body);
}
struct tokens_resolution tokens_resolution_clone(const struct tokens_resolution *x) {
    return *x;
}
bool tokens_resolution_equal(const struct tokens_resolution *a, const struct tokens_resolution *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TOKENS_RESOLUTION_FRESH:
        return style_operand_equal(&a->fresh, &b->fresh);
    case TOKENS_RESOLUTION_ACTIVE:
        return a->active == b->active;
    case TOKENS_RESOLUTION_DONE:
        return value_style_value_option_equal(a->done, b->done);
    default:
        return true;
    }
}
int tokens_resolution_compare(const struct tokens_resolution *a, const struct tokens_resolution *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TOKENS_RESOLUTION_FRESH: {
        return style_operand_compare(&a->fresh, &b->fresh);
    }
    case TOKENS_RESOLUTION_ACTIVE: {
        return (a->active > b->active) - (a->active < b->active);
    }
    case TOKENS_RESOLUTION_DONE: {
        return value_style_value_option_compare(a->done, b->done);
    }
    default:
        return 0;
    }
}
struct tokens_declaration tokens_declaration_clone(const struct tokens_declaration *x) {
    return *x;
}
bool tokens_declaration_equal(const struct tokens_declaration *a, const struct tokens_declaration *b) {
    return a->token == b->token && a->order == b->order && tokens_resolution_equal(&a->resolution, &b->resolution);
}
int tokens_declaration_compare(const struct tokens_declaration *a, const struct tokens_declaration *b) {
    int order = (a->token > b->token) - (a->token < b->token);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    return order ? order : tokens_resolution_compare(&a->resolution, &b->resolution);
}
struct table_counters table_counters_clone(const struct table_counters *x) {
    return *x;
}
bool table_counters_equal(const struct table_counters *a, const struct table_counters *b) {
    return a->rows_rendered == b->rows_rendered && a->rows_reconciled == b->rows_reconciled && a->bindings_run == b->bindings_run && a->keys_compared == b->keys_compared && a->rows_visited == b->rows_visited && a->window_item_comparisons == b->window_item_comparisons && a->ports_visited == b->ports_visited && a->port_schedule_entries == b->port_schedule_entries && a->port_subscriber_entries == b->port_subscriber_entries && a->port_subscriber_cells == b->port_subscriber_cells && a->port_registry_entries == b->port_registry_entries && a->sites_projected == b->sites_projected && a->pending_projected == b->pending_projected && a->entries_compared == b->entries_compared && a->commit_reclaims == b->commit_reclaims && a->acknowledgement_visits == b->acknowledgement_visits && a->bytes_copied == b->bytes_copied && a->positions_shifted == b->positions_shifted && a->positions_visited == b->positions_visited && a->whole_projections == b->whole_projections && a->orders_recomposed == b->orders_recomposed;
}
int table_counters_compare(const struct table_counters *a, const struct table_counters *b) {
    int order = (a->rows_rendered > b->rows_rendered) - (a->rows_rendered < b->rows_rendered);
    if (!order) order = (a->rows_reconciled > b->rows_reconciled) - (a->rows_reconciled < b->rows_reconciled);
    if (!order) order = (a->bindings_run > b->bindings_run) - (a->bindings_run < b->bindings_run);
    if (!order) order = (a->keys_compared > b->keys_compared) - (a->keys_compared < b->keys_compared);
    if (!order) order = (a->rows_visited > b->rows_visited) - (a->rows_visited < b->rows_visited);
    if (!order) order = (a->window_item_comparisons > b->window_item_comparisons) - (a->window_item_comparisons < b->window_item_comparisons);
    if (!order) order = (a->ports_visited > b->ports_visited) - (a->ports_visited < b->ports_visited);
    if (!order) order = (a->port_schedule_entries > b->port_schedule_entries) - (a->port_schedule_entries < b->port_schedule_entries);
    if (!order) order = (a->port_subscriber_entries > b->port_subscriber_entries) - (a->port_subscriber_entries < b->port_subscriber_entries);
    if (!order) order = (a->port_subscriber_cells > b->port_subscriber_cells) - (a->port_subscriber_cells < b->port_subscriber_cells);
    if (!order) order = (a->port_registry_entries > b->port_registry_entries) - (a->port_registry_entries < b->port_registry_entries);
    if (!order) order = (a->sites_projected > b->sites_projected) - (a->sites_projected < b->sites_projected);
    if (!order) order = (a->pending_projected > b->pending_projected) - (a->pending_projected < b->pending_projected);
    if (!order) order = (a->entries_compared > b->entries_compared) - (a->entries_compared < b->entries_compared);
    if (!order) order = (a->commit_reclaims > b->commit_reclaims) - (a->commit_reclaims < b->commit_reclaims);
    if (!order) order = (a->acknowledgement_visits > b->acknowledgement_visits) - (a->acknowledgement_visits < b->acknowledgement_visits);
    if (!order) order = (a->bytes_copied > b->bytes_copied) - (a->bytes_copied < b->bytes_copied);
    if (!order) order = (a->positions_shifted > b->positions_shifted) - (a->positions_shifted < b->positions_shifted);
    if (!order) order = (a->positions_visited > b->positions_visited) - (a->positions_visited < b->positions_visited);
    if (!order) order = (a->whole_projections > b->whole_projections) - (a->whole_projections < b->whole_projections);
    return order ? order : (a->orders_recomposed > b->orders_recomposed) - (a->orders_recomposed < b->orders_recomposed);
}
struct vm_admission vm_admission_clone(const struct vm_admission *x) {
    struct vm_admission copy = *x;
    copy.used = slice_size_map_clone(copy.used);
    copy.missing = slice_size_map_clone(copy.missing);
    return copy;
}
bool vm_admission_equal(const struct vm_admission *a, const struct vm_admission *b) {
    return slice_size_map_equal(a->used, b->used) && slice_size_map_equal(a->missing, b->missing);
}
int vm_admission_compare(const struct vm_admission *a, const struct vm_admission *b) {
    int order = slice_size_map_compare(a->used, b->used);
    return order ? order : slice_size_map_compare(a->missing, b->missing);
}
struct key_index key_index_clone(const struct key_index *x) {
    struct key_index copy = *x;
    copy.slots = u32_list_clone(copy.slots);
    copy.keys = u128_list_clone(copy.keys);
    return copy;
}
bool key_index_equal(const struct key_index *a, const struct key_index *b) {
    return u32_list_equal(a->slots, b->slots) && u128_list_equal(a->keys, b->keys);
}
int key_index_compare(const struct key_index *a, const struct key_index *b) {
    int order = u32_list_compare(a->slots, b->slots);
    return order ? order : u128_list_compare(a->keys, b->keys);
}
struct key_table_u32_option_plan_code_bool_triple_list key_table_u32_option_plan_code_bool_triple_list_clone(const struct key_table_u32_option_plan_code_bool_triple_list *x) {
    struct key_table_u32_option_plan_code_bool_triple_list copy = *x;
    copy.index = key_index_clone(&copy.index);
    copy.values = u32_option_plan_code_bool_triple_list_list_clone(copy.values);
    return copy;
}
bool key_table_u32_option_plan_code_bool_triple_list_equal(const struct key_table_u32_option_plan_code_bool_triple_list *a, const struct key_table_u32_option_plan_code_bool_triple_list *b) {
    return key_index_equal(&a->index, &b->index) && u32_option_plan_code_bool_triple_list_list_equal(a->values, b->values);
}
int key_table_u32_option_plan_code_bool_triple_list_compare(const struct key_table_u32_option_plan_code_bool_triple_list *a, const struct key_table_u32_option_plan_code_bool_triple_list *b) {
    int order = key_index_compare(&a->index, &b->index);
    return order ? order : u32_option_plan_code_bool_triple_list_list_compare(a->values, b->values);
}
struct key_table_u32_option_list key_table_u32_option_list_clone(const struct key_table_u32_option_list *x) {
    struct key_table_u32_option_list copy = *x;
    copy.index = key_index_clone(&copy.index);
    copy.values = u32_option_list_list_clone(copy.values);
    return copy;
}
bool key_table_u32_option_list_equal(const struct key_table_u32_option_list *a, const struct key_table_u32_option_list *b) {
    return key_index_equal(&a->index, &b->index) && u32_option_list_list_equal(a->values, b->values);
}
int key_table_u32_option_list_compare(const struct key_table_u32_option_list *a, const struct key_table_u32_option_list *b) {
    int order = key_index_compare(&a->index, &b->index);
    return order ? order : u32_option_list_list_compare(a->values, b->values);
}
struct key_table_bool key_table_bool_clone(const struct key_table_bool *x) {
    struct key_table_bool copy = *x;
    copy.index = key_index_clone(&copy.index);
    copy.values = bool_list_clone(copy.values);
    return copy;
}
bool key_table_bool_equal(const struct key_table_bool *a, const struct key_table_bool *b) {
    return key_index_equal(&a->index, &b->index) && bool_list_equal(a->values, b->values);
}
int key_table_bool_compare(const struct key_table_bool *a, const struct key_table_bool *b) {
    int order = key_index_compare(&a->index, &b->index);
    return order ? order : bool_list_compare(a->values, b->values);
}
struct key_table_size key_table_size_clone(const struct key_table_size *x) {
    struct key_table_size copy = *x;
    copy.index = key_index_clone(&copy.index);
    copy.values = size_list_clone(copy.values);
    return copy;
}
bool key_table_size_equal(const struct key_table_size *a, const struct key_table_size *b) {
    return key_index_equal(&a->index, &b->index) && size_list_equal(a->values, b->values);
}
int key_table_size_compare(const struct key_table_size *a, const struct key_table_size *b) {
    int order = key_index_compare(&a->index, &b->index);
    return order ? order : size_list_compare(a->values, b->values);
}
struct key_table_type_kind_detail_pair_option key_table_type_kind_detail_pair_option_clone(const struct key_table_type_kind_detail_pair_option *x) {
    struct key_table_type_kind_detail_pair_option copy = *x;
    copy.index = key_index_clone(&copy.index);
    copy.values = type_kind_detail_pair_option_list_clone(copy.values);
    return copy;
}
bool key_table_type_kind_detail_pair_option_equal(const struct key_table_type_kind_detail_pair_option *a, const struct key_table_type_kind_detail_pair_option *b) {
    return key_index_equal(&a->index, &b->index) && type_kind_detail_pair_option_list_equal(a->values, b->values);
}
int key_table_type_kind_detail_pair_option_compare(const struct key_table_type_kind_detail_pair_option *a, const struct key_table_type_kind_detail_pair_option *b) {
    int order = key_index_compare(&a->index, &b->index);
    return order ? order : type_kind_detail_pair_option_list_compare(a->values, b->values);
}
struct bodies_index bodies_index_clone(const struct bodies_index *x) {
    struct bodies_index copy = *x;
    copy.directory = u32_x2_list_clone(copy.directory);
    copy.data = u8_list_clone(copy.data);
    return copy;
}
bool bodies_index_equal(const struct bodies_index *a, const struct bodies_index *b) {
    return u32_x2_list_equal(a->directory, b->directory) && u8_list_equal(a->data, b->data) && a->hashed == b->hashed;
}
int bodies_index_compare(const struct bodies_index *a, const struct bodies_index *b) {
    int order = u32_x2_list_compare(a->directory, b->directory);
    if (!order) order = u8_list_compare(a->data, b->data);
    return order ? order : (a->hashed > b->hashed) - (a->hashed < b->hashed);
}
struct request_queue request_queue_clone(const struct request_queue *x) {
    struct request_queue copy = *x;
    copy.rows = directory_directory_u32_range_clone(&copy.rows);
    return copy;
}
bool request_queue_equal(const struct request_queue *a, const struct request_queue *b) {
    return a->head == b->head && a->tail == b->tail && directory_directory_u32_range_equal(&a->rows, &b->rows);
}
int request_queue_compare(const struct request_queue *a, const struct request_queue *b) {
    int order = (a->head > b->head) - (a->head < b->head);
    if (!order) order = (a->tail > b->tail) - (a->tail < b->tail);
    return order ? order : directory_directory_u32_range_compare(&a->rows, &b->rows);
}
struct request_queue_x3 request_queue_x3_clone(const struct request_queue_x3 *x) {
    struct request_queue_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = request_queue_clone(&copy.at[i]);
    return copy;
}
bool request_queue_x3_equal(const struct request_queue_x3 *a, const struct request_queue_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(request_queue_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int request_queue_x3_compare(const struct request_queue_x3 *a, const struct request_queue_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = request_queue_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct window_window window_window_clone(const struct window_window *x) {
    struct window_window copy = *x;
    copy.pending = request_queue_x3_clone(&copy.pending);
    copy.members = directory_directory_slot_id_clone(&copy.members);
    return copy;
}
bool window_window_equal(const struct window_window *a, const struct window_window *b) {
    return a->len == b->len && u32_range_equal(a->visible, b->visible) && a->version == b->version && request_queue_x3_equal(&a->pending, &b->pending) && directory_directory_slot_id_equal(&a->members, &b->members);
}
int window_window_compare(const struct window_window *a, const struct window_window *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = u32_range_compare(a->visible, b->visible);
    if (!order) order = (a->version > b->version) - (a->version < b->version);
    if (!order) order = request_queue_x3_compare(&a->pending, &b->pending);
    return order ? order : directory_directory_slot_id_compare(&a->members, &b->members);
}
struct window2d_cell_id window2d_cell_id_clone(struct window2d_cell_id x) {
    return x;
}
bool window2d_cell_id_equal(struct window2d_cell_id a, struct window2d_cell_id b) {
    return a.value == b.value;
}
int window2d_cell_id_compare(struct window2d_cell_id a, struct window2d_cell_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct slot_id_option_list slot_id_option_list_clone(struct slot_id_option_list x) {
    struct slot_id_option_list copy = COPY(x);
    return copy;
}
bool slot_id_option_list_equal(struct slot_id_option_list a, struct slot_id_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_option_list_compare(struct slot_id_option_list a, struct slot_id_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_slot_id pages_page_slot_id_clone(const struct pages_page_slot_id *x) {
    struct pages_page_slot_id copy = *x;
    copy.slots = slot_id_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_slot_id_equal(const struct pages_page_slot_id *a, const struct pages_page_slot_id *b) {
    return a->number == b->number && slot_id_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_slot_id_compare(const struct pages_page_slot_id *a, const struct pages_page_slot_id *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = slot_id_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct pages_page_slot_id_box_list pages_page_slot_id_box_list_clone(struct pages_page_slot_id_box_list x) {
    struct pages_page_slot_id_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_slot_id_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_slot_id_box_list_equal(struct pages_page_slot_id_box_list a, struct pages_page_slot_id_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_slot_id_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_slot_id_box_list_compare(struct pages_page_slot_id_box_list a, struct pages_page_slot_id_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_slot_id_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_slot_id layout_pages_pages_slot_id_clone(const struct layout_pages_pages_slot_id *x) {
    struct layout_pages_pages_slot_id copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_slot_id_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_slot_id_equal(const struct layout_pages_pages_slot_id *a, const struct layout_pages_pages_slot_id *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_slot_id_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_slot_id_compare(const struct layout_pages_pages_slot_id *a, const struct layout_pages_pages_slot_id *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_slot_id_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct slot_id_stacking_inputs_map slot_id_stacking_inputs_map_clone(struct slot_id_stacking_inputs_map x) {
    struct slot_id_stacking_inputs_map copy = COPY(x);
    return copy;
}
bool slot_id_stacking_inputs_map_equal(struct slot_id_stacking_inputs_map a, struct slot_id_stacking_inputs_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && stacking_inputs_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_stacking_inputs_map_compare(struct slot_id_stacking_inputs_map a, struct slot_id_stacking_inputs_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = stacking_inputs_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
bool scene_stacking_retained_slot_id_equal(const struct scene_stacking_retained_slot_id *a, const struct scene_stacking_retained_slot_id *b) {
    return slot_id_stacking_inputs_map_equal(a->inputs, b->inputs) && (a->written == b->written || (a->written && b->written && (*a->written) == (*b->written)));
}
int scene_stacking_retained_slot_id_compare(const struct scene_stacking_retained_slot_id *a, const struct scene_stacking_retained_slot_id *b) {
    int order = slot_id_stacking_inputs_map_compare(a->inputs, b->inputs);
    return order ? order : (!a->written || !b->written ? !!a->written - !!b->written : ((*a->written) > (*b->written)) - ((*a->written) < (*b->written)));
}
struct directory_directory_unit_list directory_directory_unit_list_clone(struct directory_directory_unit_list x) {
    struct directory_directory_unit_list copy = COPY(x);
    EACH (item, copy) *item = directory_directory_unit_clone(item);
    return copy;
}
bool directory_directory_unit_list_equal(struct directory_directory_unit_list a, struct directory_directory_unit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(directory_directory_unit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int directory_directory_unit_list_compare(struct directory_directory_unit_list a, struct directory_directory_unit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = directory_directory_unit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_source_plan_value_list bindings_source_plan_value_list_clone(struct bindings_source_plan_value_list x) {
    struct bindings_source_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = bindings_source_plan_value_clone(item);
    return copy;
}
bool bindings_source_plan_value_list_equal(struct bindings_source_plan_value_list a, struct bindings_source_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_source_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bindings_source_plan_value_list_compare(struct bindings_source_plan_value_list a, struct bindings_source_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_source_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_source_plan_value_list_size_plan_value_map_pair bindings_source_plan_value_list_size_plan_value_map_pair_clone(const struct bindings_source_plan_value_list_size_plan_value_map_pair *x) {
    struct bindings_source_plan_value_list_size_plan_value_map_pair copy = *x;
    copy.first = bindings_source_plan_value_list_clone(copy.first);
    copy.second = size_plan_value_map_clone(copy.second);
    return copy;
}
bool bindings_source_plan_value_list_size_plan_value_map_pair_equal(const struct bindings_source_plan_value_list_size_plan_value_map_pair *a, const struct bindings_source_plan_value_list_size_plan_value_map_pair *b) {
    return bindings_source_plan_value_list_equal(a->first, b->first) && size_plan_value_map_equal(a->second, b->second);
}
int bindings_source_plan_value_list_size_plan_value_map_pair_compare(const struct bindings_source_plan_value_list_size_plan_value_map_pair *a, const struct bindings_source_plan_value_list_size_plan_value_map_pair *b) {
    int order = bindings_source_plan_value_list_compare(a->first, b->first);
    return order ? order : size_plan_value_map_compare(a->second, b->second);
}
struct bindings_source_plan_value_list_size_plan_value_map_pair_option bindings_source_plan_value_list_size_plan_value_map_pair_option_clone(struct bindings_source_plan_value_list_size_plan_value_map_pair_option x) {
    struct bindings_source_plan_value_list_size_plan_value_map_pair_option copy = x;
    if (copy.some) copy.value = bindings_source_plan_value_list_size_plan_value_map_pair_clone(&copy.value);
    return copy;
}
bool bindings_source_plan_value_list_size_plan_value_map_pair_option_equal(struct bindings_source_plan_value_list_size_plan_value_map_pair_option a, struct bindings_source_plan_value_list_size_plan_value_map_pair_option b) {
    return a.some == b.some && (!a.some || bindings_source_plan_value_list_size_plan_value_map_pair_equal(&a.value, &b.value));
}
int bindings_source_plan_value_list_size_plan_value_map_pair_option_compare(struct bindings_source_plan_value_list_size_plan_value_map_pair_option a, struct bindings_source_plan_value_list_size_plan_value_map_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bindings_source_plan_value_list_size_plan_value_map_pair_compare(&a.value, &b.value);
}
struct siblings_plan_value_mut_size_set_mut_pair siblings_plan_value_mut_size_set_mut_pair_clone(struct siblings_plan_value_mut_size_set_mut_pair x) {
    return x;
}
bool siblings_plan_value_mut_size_set_mut_pair_equal(struct siblings_plan_value_mut_size_set_mut_pair a, struct siblings_plan_value_mut_size_set_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && siblings_plan_value_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && size_set_equal((*a.second), (*b.second))));
}
int siblings_plan_value_mut_size_set_mut_pair_compare(struct siblings_plan_value_mut_size_set_mut_pair a, struct siblings_plan_value_mut_size_set_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : siblings_plan_value_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : size_set_compare((*a.second), (*b.second)));
}
struct siblings_plan_value_mut_size_set_mut_pair_option siblings_plan_value_mut_size_set_mut_pair_option_clone(struct siblings_plan_value_mut_size_set_mut_pair_option x) {
    return x;
}
bool siblings_plan_value_mut_size_set_mut_pair_option_equal(struct siblings_plan_value_mut_size_set_mut_pair_option a, struct siblings_plan_value_mut_size_set_mut_pair_option b) {
    return a.some == b.some && (!a.some || siblings_plan_value_mut_size_set_mut_pair_equal(a.value, b.value));
}
int siblings_plan_value_mut_size_set_mut_pair_option_compare(struct siblings_plan_value_mut_size_set_mut_pair_option a, struct siblings_plan_value_mut_size_set_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return siblings_plan_value_mut_size_set_mut_pair_compare(a.value, b.value);
}
struct slice_refreshed_plan_value_pair slice_refreshed_plan_value_pair_clone(const struct slice_refreshed_plan_value_pair *x) {
    struct slice_refreshed_plan_value_pair copy = *x;
    copy.second = refreshed_plan_value_clone(&copy.second);
    return copy;
}
bool slice_refreshed_plan_value_pair_equal(const struct slice_refreshed_plan_value_pair *a, const struct slice_refreshed_plan_value_pair *b) {
    return slice_equal(a->first, b->first) && refreshed_plan_value_equal(&a->second, &b->second);
}
int slice_refreshed_plan_value_pair_compare(const struct slice_refreshed_plan_value_pair *a, const struct slice_refreshed_plan_value_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : refreshed_plan_value_compare(&a->second, &b->second);
}
struct size_properties_field_pair size_properties_field_pair_clone(struct size_properties_field_pair x) {
    return x;
}
bool size_properties_field_pair_equal(struct size_properties_field_pair a, struct size_properties_field_pair b) {
    return a.first == b.first && properties_field_equal(a.second, b.second);
}
int size_properties_field_pair_compare(struct size_properties_field_pair a, struct size_properties_field_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : properties_field_compare(a.second, b.second);
}
struct u16_value_style_value_option_pair_list u16_value_style_value_option_pair_list_clone(struct u16_value_style_value_option_pair_list x) {
    struct u16_value_style_value_option_pair_list copy = COPY(x);
    return copy;
}
bool u16_value_style_value_option_pair_list_equal(struct u16_value_style_value_option_pair_list a, struct u16_value_style_value_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_value_style_value_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_value_style_value_option_pair_list_compare(struct u16_value_style_value_option_pair_list a, struct u16_value_style_value_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_value_style_value_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_value_style_value_option_pair u16_value_style_value_option_pair_clone(struct u16_value_style_value_option_pair x) {
    return x;
}
bool u16_value_style_value_option_pair_equal(struct u16_value_style_value_option_pair a, struct u16_value_style_value_option_pair b) {
    return a.first == b.first && value_style_value_option_equal(a.second, b.second);
}
int u16_value_style_value_option_pair_compare(struct u16_value_style_value_option_pair a, struct u16_value_style_value_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : value_style_value_option_compare(a.second, b.second);
}
struct slot_id_size_i32_i32_tuple slot_id_size_i32_i32_tuple_clone(struct slot_id_size_i32_i32_tuple x) {
    return x;
}
bool slot_id_size_i32_i32_tuple_equal(struct slot_id_size_i32_i32_tuple a, struct slot_id_size_i32_i32_tuple b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int slot_id_size_i32_i32_tuple_compare(struct slot_id_size_i32_i32_tuple a, struct slot_id_size_i32_i32_tuple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct slot_id_core_fault_slice_triple slot_id_core_fault_slice_triple_clone(const struct slot_id_core_fault_slice_triple *x) {
    return *x;
}
bool slot_id_core_fault_slice_triple_equal(const struct slot_id_core_fault_slice_triple *a, const struct slot_id_core_fault_slice_triple *b) {
    return slot_id_equal(a->first, b->first) && core_fault_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int slot_id_core_fault_slice_triple_compare(const struct slot_id_core_fault_slice_triple *a, const struct slot_id_core_fault_slice_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = core_fault_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slot_id_core_fault_slice_triple_option slot_id_core_fault_slice_triple_option_clone(struct slot_id_core_fault_slice_triple_option x) {
    return x;
}
bool slot_id_core_fault_slice_triple_option_equal(struct slot_id_core_fault_slice_triple_option a, struct slot_id_core_fault_slice_triple_option b) {
    return a.some == b.some && (!a.some || slot_id_core_fault_slice_triple_equal(&a.value, &b.value));
}
int slot_id_core_fault_slice_triple_option_compare(struct slot_id_core_fault_slice_triple_option a, struct slot_id_core_fault_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_core_fault_slice_triple_compare(&a.value, &b.value);
}
struct measurement_f32_x3_option_pair measurement_f32_x3_option_pair_clone(const struct measurement_f32_x3_option_pair *x) {
    return *x;
}
bool measurement_f32_x3_option_pair_equal(const struct measurement_f32_x3_option_pair *a, const struct measurement_f32_x3_option_pair *b) {
    return measurement_equal(a->first, b->first) && f32_x3_option_equal(a->second, b->second);
}
int measurement_f32_x3_option_pair_compare(const struct measurement_f32_x3_option_pair *a, const struct measurement_f32_x3_option_pair *b) {
    int order = measurement_compare(a->first, b->first);
    return order ? order : f32_x3_option_compare(a->second, b->second);
}
struct constraints_option constraints_option_clone(struct constraints_option x) {
    return x;
}
bool constraints_option_equal(struct constraints_option a, struct constraints_option b) {
    return a.some == b.some && (!a.some || constraints_equal(a.value, b.value));
}
int constraints_option_compare(struct constraints_option a, struct constraints_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return constraints_compare(a.value, b.value);
}
struct slot_id_view_regions_map slot_id_view_regions_map_clone(struct slot_id_view_regions_map x) {
    struct slot_id_view_regions_map copy = COPY(x);
    EACH (item, copy) {
        item->value = view_regions_clone(&item->value);
    }
    return copy;
}
bool slot_id_view_regions_map_equal(struct slot_id_view_regions_map a, struct slot_id_view_regions_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && view_regions_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_view_regions_map_compare(struct slot_id_view_regions_map a, struct slot_id_view_regions_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = view_regions_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_view_regions_map_option slot_id_view_regions_map_option_clone(struct slot_id_view_regions_map_option x) {
    struct slot_id_view_regions_map_option copy = x;
    if (copy.some) copy.value = slot_id_view_regions_map_clone(copy.value);
    return copy;
}
bool slot_id_view_regions_map_option_equal(struct slot_id_view_regions_map_option a, struct slot_id_view_regions_map_option b) {
    return a.some == b.some && (!a.some || slot_id_view_regions_map_equal(a.value, b.value));
}
int slot_id_view_regions_map_option_compare(struct slot_id_view_regions_map_option a, struct slot_id_view_regions_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_view_regions_map_compare(a.value, b.value);
}
struct owner_block_option owner_block_option_clone(struct owner_block_option x) {
    return x;
}
bool owner_block_option_equal(struct owner_block_option a, struct owner_block_option b) {
    return a.some == b.some && (!a.some || owner_block_equal(&a.value, &b.value));
}
int owner_block_option_compare(struct owner_block_option a, struct owner_block_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owner_block_compare(&a.value, &b.value);
}
struct u32_local_plan_value_shared_pair u32_local_plan_value_shared_pair_clone(struct u32_local_plan_value_shared_pair x) {
    struct u32_local_plan_value_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool u32_local_plan_value_shared_pair_equal(struct u32_local_plan_value_shared_pair a, struct u32_local_plan_value_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && local_plan_value_equal(a.second, b.second)));
}
int u32_local_plan_value_shared_pair_compare(struct u32_local_plan_value_shared_pair a, struct u32_local_plan_value_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : local_plan_value_compare(a.second, b.second));
}
struct f64_f64_body_font_triple f64_f64_body_font_triple_clone(struct f64_f64_body_font_triple x) {
    return x;
}
bool f64_f64_body_font_triple_equal(struct f64_f64_body_font_triple a, struct f64_f64_body_font_triple b) {
    return a.first == b.first && a.second == b.second && body_font_equal(a.third, b.third);
}
int f64_f64_body_font_triple_compare(struct f64_f64_body_font_triple a, struct f64_f64_body_font_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : body_font_compare(a.third, b.third);
}
struct f64_f64_body_font_triple_option f64_f64_body_font_triple_option_clone(struct f64_f64_body_font_triple_option x) {
    return x;
}
bool f64_f64_body_font_triple_option_equal(struct f64_f64_body_font_triple_option a, struct f64_f64_body_font_triple_option b) {
    return a.some == b.some && (!a.some || f64_f64_body_font_triple_equal(a.value, b.value));
}
int f64_f64_body_font_triple_option_compare(struct f64_f64_body_font_triple_option a, struct f64_f64_body_font_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_body_font_triple_compare(a.value, b.value);
}
struct core_style_ir_input_size_pair core_style_ir_input_size_pair_clone(struct core_style_ir_input_size_pair x) {
    return x;
}
bool core_style_ir_input_size_pair_equal(struct core_style_ir_input_size_pair a, struct core_style_ir_input_size_pair b) {
    return core_style_ir_input_equal(a.first, b.first) && a.second == b.second;
}
int core_style_ir_input_size_pair_compare(struct core_style_ir_input_size_pair a, struct core_style_ir_input_size_pair b) {
    int order = core_style_ir_input_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slot_id_bool_pair slot_id_bool_pair_clone(struct slot_id_bool_pair x) {
    return x;
}
bool slot_id_bool_pair_equal(struct slot_id_bool_pair a, struct slot_id_bool_pair b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second;
}
int slot_id_bool_pair_compare(struct slot_id_bool_pair a, struct slot_id_bool_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_layout_row_pair_list_list u32_layout_row_pair_list_list_clone(struct u32_layout_row_pair_list_list x) {
    struct u32_layout_row_pair_list_list copy = COPY(x);
    EACH (item, copy) *item = u32_layout_row_pair_list_clone((*item));
    return copy;
}
bool u32_layout_row_pair_list_list_equal(struct u32_layout_row_pair_list_list a, struct u32_layout_row_pair_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_layout_row_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_layout_row_pair_list_list_compare(struct u32_layout_row_pair_list_list a, struct u32_layout_row_pair_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_layout_row_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_layout_row_pair_list_list_x1 u32_layout_row_pair_list_list_x1_clone(const struct u32_layout_row_pair_list_list_x1 *x) {
    struct u32_layout_row_pair_list_list_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u32_layout_row_pair_list_list_clone(copy.at[i]);
    return copy;
}
bool u32_layout_row_pair_list_list_x1_equal(const struct u32_layout_row_pair_list_list_x1 *a, const struct u32_layout_row_pair_list_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_layout_row_pair_list_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_layout_row_pair_list_list_x1_compare(const struct u32_layout_row_pair_list_list_x1 *a, const struct u32_layout_row_pair_list_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_layout_row_pair_list_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_layout_row_pair_list u32_layout_row_pair_list_clone(struct u32_layout_row_pair_list x) {
    struct u32_layout_row_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_layout_row_pair_clone(item);
    return copy;
}
bool u32_layout_row_pair_list_equal(struct u32_layout_row_pair_list a, struct u32_layout_row_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_layout_row_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_layout_row_pair_list_compare(struct u32_layout_row_pair_list a, struct u32_layout_row_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_layout_row_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_layout_row_pair u32_layout_row_pair_clone(const struct u32_layout_row_pair *x) {
    struct u32_layout_row_pair copy = *x;
    copy.second = layout_row_clone(&copy.second);
    return copy;
}
bool u32_layout_row_pair_equal(const struct u32_layout_row_pair *a, const struct u32_layout_row_pair *b) {
    return a->first == b->first && layout_row_equal(&a->second, &b->second);
}
int u32_layout_row_pair_compare(const struct u32_layout_row_pair *a, const struct u32_layout_row_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : layout_row_compare(&a->second, &b->second);
}
struct u16_style_operand_pair u16_style_operand_pair_clone(const struct u16_style_operand_pair *x) {
    return *x;
}
bool u16_style_operand_pair_equal(const struct u16_style_operand_pair *a, const struct u16_style_operand_pair *b) {
    return a->first == b->first && style_operand_equal(&a->second, &b->second);
}
int u16_style_operand_pair_compare(const struct u16_style_operand_pair *a, const struct u16_style_operand_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : style_operand_compare(&a->second, &b->second);
}
struct u16_slot_id_pair_list u16_slot_id_pair_list_clone(struct u16_slot_id_pair_list x) {
    struct u16_slot_id_pair_list copy = COPY(x);
    return copy;
}
bool u16_slot_id_pair_list_equal(struct u16_slot_id_pair_list a, struct u16_slot_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_slot_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_slot_id_pair_list_compare(struct u16_slot_id_pair_list a, struct u16_slot_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_slot_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_slot_id_pair_list_x1 u16_slot_id_pair_list_x1_clone(const struct u16_slot_id_pair_list_x1 *x) {
    struct u16_slot_id_pair_list_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u16_slot_id_pair_list_clone(copy.at[i]);
    return copy;
}
bool u16_slot_id_pair_list_x1_equal(const struct u16_slot_id_pair_list_x1 *a, const struct u16_slot_id_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u16_slot_id_pair_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u16_slot_id_pair_list_x1_compare(const struct u16_slot_id_pair_list_x1 *a, const struct u16_slot_id_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u16_slot_id_pair_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_interior_x1 layout_interior_x1_clone(const struct layout_interior_x1 *x) {
    return *x;
}
bool layout_interior_x1_equal(const struct layout_interior_x1 *a, const struct layout_interior_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_interior_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int layout_interior_x1_compare(const struct layout_interior_x1 *a, const struct layout_interior_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_interior_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct touch_stamp_x64 touch_stamp_x64_clone(const struct touch_stamp_x64 *x) {
    return *x;
}
bool touch_stamp_x64_equal(const struct touch_stamp_x64 *a, const struct touch_stamp_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(touch_stamp_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int touch_stamp_x64_compare(const struct touch_stamp_x64 *a, const struct touch_stamp_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = touch_stamp_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct font_calculation_option font_calculation_option_clone(struct font_calculation_option x) {
    return x;
}
bool font_calculation_option_equal(struct font_calculation_option a, struct font_calculation_option b) {
    return a.some == b.some && (!a.some || font_calculation_equal(a.value, b.value));
}
int font_calculation_option_compare(struct font_calculation_option a, struct font_calculation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_calculation_compare(a.value, b.value);
}
struct u32_layout_row_pair_option u32_layout_row_pair_option_clone(struct u32_layout_row_pair_option x) {
    struct u32_layout_row_pair_option copy = x;
    if (copy.some) copy.value = u32_layout_row_pair_clone(&copy.value);
    return copy;
}
bool u32_layout_row_pair_option_equal(struct u32_layout_row_pair_option a, struct u32_layout_row_pair_option b) {
    return a.some == b.some && (!a.some || u32_layout_row_pair_equal(&a.value, &b.value));
}
int u32_layout_row_pair_option_compare(struct u32_layout_row_pair_option a, struct u32_layout_row_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_layout_row_pair_compare(&a.value, &b.value);
}
struct u32_layout_row_pair_option_x64 u32_layout_row_pair_option_x64_clone(const struct u32_layout_row_pair_option_x64 *x) {
    struct u32_layout_row_pair_option_x64 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u32_layout_row_pair_option_clone(copy.at[i]);
    return copy;
}
bool u32_layout_row_pair_option_x64_equal(const struct u32_layout_row_pair_option_x64 *a, const struct u32_layout_row_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_layout_row_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_layout_row_pair_option_x64_compare(const struct u32_layout_row_pair_option_x64 *a, const struct u32_layout_row_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_layout_row_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct keyed_row_option keyed_row_option_clone(struct keyed_row_option x) {
    struct keyed_row_option copy = x;
    if (copy.some) copy.value = keyed_row_clone(&copy.value);
    return copy;
}
bool keyed_row_option_equal(struct keyed_row_option a, struct keyed_row_option b) {
    return a.some == b.some && (!a.some || keyed_row_equal(&a.value, &b.value));
}
int keyed_row_option_compare(struct keyed_row_option a, struct keyed_row_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return keyed_row_compare(&a.value, &b.value);
}
struct slot_id_core_fault_slice_triple_keyed_row_option_pair slot_id_core_fault_slice_triple_keyed_row_option_pair_clone(const struct slot_id_core_fault_slice_triple_keyed_row_option_pair *x) {
    struct slot_id_core_fault_slice_triple_keyed_row_option_pair copy = *x;
    copy.second = keyed_row_option_clone(copy.second);
    return copy;
}
bool slot_id_core_fault_slice_triple_keyed_row_option_pair_equal(const struct slot_id_core_fault_slice_triple_keyed_row_option_pair *a, const struct slot_id_core_fault_slice_triple_keyed_row_option_pair *b) {
    return slot_id_core_fault_slice_triple_equal(&a->first, &b->first) && keyed_row_option_equal(a->second, b->second);
}
int slot_id_core_fault_slice_triple_keyed_row_option_pair_compare(const struct slot_id_core_fault_slice_triple_keyed_row_option_pair *a, const struct slot_id_core_fault_slice_triple_keyed_row_option_pair *b) {
    int order = slot_id_core_fault_slice_triple_compare(&a->first, &b->first);
    return order ? order : keyed_row_option_compare(a->second, b->second);
}
struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 slot_id_core_fault_slice_triple_keyed_row_option_pair_x1_clone(const struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 *x) {
    struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slot_id_core_fault_slice_triple_keyed_row_option_pair_clone(&copy.at[i]);
    return copy;
}
bool slot_id_core_fault_slice_triple_keyed_row_option_pair_x1_equal(const struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 *a, const struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slot_id_core_fault_slice_triple_keyed_row_option_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slot_id_core_fault_slice_triple_keyed_row_option_pair_x1_compare(const struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 *a, const struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slot_id_core_fault_slice_triple_keyed_row_option_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct keyed_scalar_x7 keyed_scalar_x7_clone(const struct keyed_scalar_x7 *x) {
    struct keyed_scalar_x7 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = keyed_scalar_clone(&copy.at[i]);
    return copy;
}
bool keyed_scalar_x7_equal(const struct keyed_scalar_x7 *a, const struct keyed_scalar_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(keyed_scalar_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int keyed_scalar_x7_compare(const struct keyed_scalar_x7 *a, const struct keyed_scalar_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = keyed_scalar_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct demand_cell_id_demand_value_pair demand_cell_id_demand_value_pair_clone(struct demand_cell_id_demand_value_pair x) {
    return x;
}
bool demand_cell_id_demand_value_pair_equal(struct demand_cell_id_demand_value_pair a, struct demand_cell_id_demand_value_pair b) {
    return demand_cell_id_equal(a.first, b.first) && demand_value_equal(a.second, b.second);
}
int demand_cell_id_demand_value_pair_compare(struct demand_cell_id_demand_value_pair a, struct demand_cell_id_demand_value_pair b) {
    int order = demand_cell_id_compare(a.first, b.first);
    return order ? order : demand_value_compare(a.second, b.second);
}
struct demand_cell_id_root_kind_pair demand_cell_id_root_kind_pair_clone(struct demand_cell_id_root_kind_pair x) {
    return x;
}
bool demand_cell_id_root_kind_pair_equal(struct demand_cell_id_root_kind_pair a, struct demand_cell_id_root_kind_pair b) {
    return demand_cell_id_equal(a.first, b.first) && a.second == b.second;
}
int demand_cell_id_root_kind_pair_compare(struct demand_cell_id_root_kind_pair a, struct demand_cell_id_root_kind_pair b) {
    int order = demand_cell_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct door_ticket_x64 door_ticket_x64_clone(const struct door_ticket_x64 *x) {
    struct door_ticket_x64 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = door_ticket_clone(&copy.at[i]);
    return copy;
}
bool door_ticket_x64_equal(const struct door_ticket_x64 *a, const struct door_ticket_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(door_ticket_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int door_ticket_x64_compare(const struct door_ticket_x64 *a, const struct door_ticket_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = door_ticket_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct meta_x64 meta_x64_clone(const struct meta_x64 *x) {
    return *x;
}
bool meta_x64_equal(const struct meta_x64 *a, const struct meta_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(meta_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int meta_x64_compare(const struct meta_x64 *a, const struct meta_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = meta_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct removed_pages_x1 removed_pages_x1_clone(const struct removed_pages_x1 *x) {
    return *x;
}
bool removed_pages_x1_equal(const struct removed_pages_x1 *a, const struct removed_pages_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(removed_pages_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int removed_pages_x1_compare(const struct removed_pages_x1 *a, const struct removed_pages_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = removed_pages_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 u32_scene_delta_text_properties_properties_pair_pair_option_x64_clone(const struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 *x) {
    struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u32_scene_delta_text_properties_properties_pair_pair_option_clone(copy.at[i]);
    return copy;
}
bool u32_scene_delta_text_properties_properties_pair_pair_option_x64_equal(const struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 *a, const struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_scene_delta_text_properties_properties_pair_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_scene_delta_text_properties_properties_pair_pair_option_x64_compare(const struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 *a, const struct u32_scene_delta_text_properties_properties_pair_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_scene_delta_text_properties_properties_pair_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_columns_value_ref_pair u16_columns_value_ref_pair_clone(struct u16_columns_value_ref_pair x) {
    return x;
}
bool u16_columns_value_ref_pair_equal(struct u16_columns_value_ref_pair a, struct u16_columns_value_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && columns_value_equal(a.second, b.second)));
}
int u16_columns_value_ref_pair_compare(struct u16_columns_value_ref_pair a, struct u16_columns_value_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : columns_value_compare(a.second, b.second));
}
struct u16_columns_value_ref_pair_option u16_columns_value_ref_pair_option_clone(struct u16_columns_value_ref_pair_option x) {
    return x;
}
bool u16_columns_value_ref_pair_option_equal(struct u16_columns_value_ref_pair_option a, struct u16_columns_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || u16_columns_value_ref_pair_equal(a.value, b.value));
}
int u16_columns_value_ref_pair_option_compare(struct u16_columns_value_ref_pair_option a, struct u16_columns_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_columns_value_ref_pair_compare(a.value, b.value);
}
struct slot_id_u32_f32_x4_x3_triple slot_id_u32_f32_x4_x3_triple_clone(const struct slot_id_u32_f32_x4_x3_triple *x) {
    return *x;
}
bool slot_id_u32_f32_x4_x3_triple_equal(const struct slot_id_u32_f32_x4_x3_triple *a, const struct slot_id_u32_f32_x4_x3_triple *b) {
    return slot_id_equal(a->first, b->first) && a->second == b->second && f32_x4_x3_equal(&a->third, &b->third);
}
int slot_id_u32_f32_x4_x3_triple_compare(const struct slot_id_u32_f32_x4_x3_triple *a, const struct slot_id_u32_f32_x4_x3_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : f32_x4_x3_compare(&a->third, &b->third);
}
struct slot_id_u32_f32_x4_x3_triple_option slot_id_u32_f32_x4_x3_triple_option_clone(struct slot_id_u32_f32_x4_x3_triple_option x) {
    return x;
}
bool slot_id_u32_f32_x4_x3_triple_option_equal(struct slot_id_u32_f32_x4_x3_triple_option a, struct slot_id_u32_f32_x4_x3_triple_option b) {
    return a.some == b.some && (!a.some || slot_id_u32_f32_x4_x3_triple_equal(&a.value, &b.value));
}
int slot_id_u32_f32_x4_x3_triple_option_compare(struct slot_id_u32_f32_x4_x3_triple_option a, struct slot_id_u32_f32_x4_x3_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_u32_f32_x4_x3_triple_compare(&a.value, &b.value);
}
struct slot_id_size_map slot_id_size_map_clone(struct slot_id_size_map x) {
    struct slot_id_size_map copy = COPY(x);
    return copy;
}
bool slot_id_size_map_equal(struct slot_id_size_map a, struct slot_id_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slot_id_size_map_compare(struct slot_id_size_map a, struct slot_id_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct instances_context_plan_value_list instances_context_plan_value_list_clone(struct instances_context_plan_value_list x) {
    struct instances_context_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = instances_context_plan_value_clone(item);
    return copy;
}
bool instances_context_plan_value_list_equal(struct instances_context_plan_value_list a, struct instances_context_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(instances_context_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int instances_context_plan_value_list_compare(struct instances_context_plan_value_list a, struct instances_context_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = instances_context_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct properties_field_u32_pair properties_field_u32_pair_clone(struct properties_field_u32_pair x) {
    return x;
}
bool properties_field_u32_pair_equal(struct properties_field_u32_pair a, struct properties_field_u32_pair b) {
    return properties_field_equal(a.first, b.first) && a.second == b.second;
}
int properties_field_u32_pair_compare(struct properties_field_u32_pair a, struct properties_field_u32_pair b) {
    int order = properties_field_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct field_entry_u32_list field_entry_u32_list_clone(struct field_entry_u32_list x) {
    struct field_entry_u32_list copy = COPY(x);
    return copy;
}
bool field_entry_u32_list_equal(struct field_entry_u32_list a, struct field_entry_u32_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_entry_u32_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int field_entry_u32_list_compare(struct field_entry_u32_list a, struct field_entry_u32_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_entry_u32_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_tree_node_plan_value_list_size_pair core_tree_node_plan_value_list_size_pair_clone(const struct core_tree_node_plan_value_list_size_pair *x) {
    struct core_tree_node_plan_value_list_size_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    return copy;
}
bool core_tree_node_plan_value_list_size_pair_equal(const struct core_tree_node_plan_value_list_size_pair *a, const struct core_tree_node_plan_value_list_size_pair *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && a->second == b->second;
}
int core_tree_node_plan_value_list_size_pair_compare(const struct core_tree_node_plan_value_list_size_pair *a, const struct core_tree_node_plan_value_list_size_pair *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct properties_field_plan_value_option_pair properties_field_plan_value_option_pair_clone(const struct properties_field_plan_value_option_pair *x) {
    struct properties_field_plan_value_option_pair copy = *x;
    copy.second = plan_value_option_clone(copy.second);
    return copy;
}
bool properties_field_plan_value_option_pair_equal(const struct properties_field_plan_value_option_pair *a, const struct properties_field_plan_value_option_pair *b) {
    return properties_field_equal(a->first, b->first) && plan_value_option_equal(a->second, b->second);
}
int properties_field_plan_value_option_pair_compare(const struct properties_field_plan_value_option_pair *a, const struct properties_field_plan_value_option_pair *b) {
    int order = properties_field_compare(a->first, b->first);
    return order ? order : plan_value_option_compare(a->second, b->second);
}
struct core_tree_node_plan_value_list_instances_instances_plan_value_pair core_tree_node_plan_value_list_instances_instances_plan_value_pair_clone(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *x) {
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    copy.second = instances_instances_plan_value_clone(&copy.second);
    return copy;
}
bool core_tree_node_plan_value_list_instances_instances_plan_value_pair_equal(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && instances_instances_plan_value_equal(&a->second, &b->second);
}
int core_tree_node_plan_value_list_instances_instances_plan_value_pair_compare(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    return order ? order : instances_instances_plan_value_compare(&a->second, &b->second);
}
struct core_tree_node_plan_value_list_any_pair core_tree_node_plan_value_list_any_pair_clone(const struct core_tree_node_plan_value_list_any_pair *x) {
    struct core_tree_node_plan_value_list_any_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    return copy;
}
bool core_tree_node_plan_value_list_any_pair_equal(const struct core_tree_node_plan_value_list_any_pair *a, const struct core_tree_node_plan_value_list_any_pair *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && any_equal(a->second, b->second);
}
int core_tree_node_plan_value_list_any_pair_compare(const struct core_tree_node_plan_value_list_any_pair *a, const struct core_tree_node_plan_value_list_any_pair *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    return order ? order : any_compare(a->second, b->second);
}
struct u32_slice_instances_context_plan_value_ref_triple u32_slice_instances_context_plan_value_ref_triple_clone(struct u32_slice_instances_context_plan_value_ref_triple x) {
    return x;
}
bool u32_slice_instances_context_plan_value_ref_triple_equal(struct u32_slice_instances_context_plan_value_ref_triple a, struct u32_slice_instances_context_plan_value_ref_triple b) {
    return a.first == b.first && slice_equal(a.second, b.second) && (a.third == b.third || (a.third && b.third && instances_context_plan_value_equal(a.third, b.third)));
}
int u32_slice_instances_context_plan_value_ref_triple_compare(struct u32_slice_instances_context_plan_value_ref_triple a, struct u32_slice_instances_context_plan_value_ref_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = slice_compare(a.second, b.second);
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : instances_context_plan_value_compare(a.third, b.third));
}
struct u16_columns_value_pair u16_columns_value_pair_clone(const struct u16_columns_value_pair *x) {
    return *x;
}
bool u16_columns_value_pair_equal(const struct u16_columns_value_pair *a, const struct u16_columns_value_pair *b) {
    return a->first == b->first && columns_value_equal(&a->second, &b->second);
}
int u16_columns_value_pair_compare(const struct u16_columns_value_pair *a, const struct u16_columns_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : columns_value_compare(&a->second, &b->second);
}
struct columns_kind_option columns_kind_option_clone(struct columns_kind_option x) {
    return x;
}
bool columns_kind_option_equal(struct columns_kind_option a, struct columns_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int columns_kind_option_compare(struct columns_kind_option a, struct columns_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bindings_readers_list bindings_readers_list_clone(struct bindings_readers_list x) {
    struct bindings_readers_list copy = COPY(x);
    EACH (item, copy) *item = bindings_readers_clone(item);
    return copy;
}
bool bindings_readers_list_equal(struct bindings_readers_list a, struct bindings_readers_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_readers_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bindings_readers_list_compare(struct bindings_readers_list a, struct bindings_readers_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_readers_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_pair slot_id_slice_pair_clone(struct slot_id_slice_pair x) {
    return x;
}
bool slot_id_slice_pair_equal(struct slot_id_slice_pair a, struct slot_id_slice_pair b) {
    return slot_id_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int slot_id_slice_pair_compare(struct slot_id_slice_pair a, struct slot_id_slice_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slot_id_slice_pair_option slot_id_slice_pair_option_clone(struct slot_id_slice_pair_option x) {
    return x;
}
bool slot_id_slice_pair_option_equal(struct slot_id_slice_pair_option a, struct slot_id_slice_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_slice_pair_equal(a.value, b.value));
}
int slot_id_slice_pair_option_compare(struct slot_id_slice_pair_option a, struct slot_id_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slice_pair_compare(a.value, b.value);
}
struct style_operand_option style_operand_option_clone(struct style_operand_option x) {
    return x;
}
bool style_operand_option_equal(struct style_operand_option a, struct style_operand_option b) {
    return a.some == b.some && (!a.some || style_operand_equal(&a.value, &b.value));
}
int style_operand_option_compare(struct style_operand_option a, struct style_operand_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_operand_compare(&a.value, &b.value);
}
struct style_operand_option_x9 style_operand_option_x9_clone(const struct style_operand_option_x9 *x) {
    return *x;
}
bool style_operand_option_x9_equal(const struct style_operand_option_x9 *a, const struct style_operand_option_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_operand_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int style_operand_option_x9_compare(const struct style_operand_option_x9 *a, const struct style_operand_option_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_operand_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_site_lookup style_site_lookup_clone(struct style_site_lookup x) {
    return x;
}
bool style_site_lookup_equal(struct style_site_lookup a, struct style_site_lookup b) {
    return a.call == b.call;
}
int style_site_lookup_compare(struct style_site_lookup a, struct style_site_lookup b) {
    return 0;
}
struct style_value_reader style_value_reader_clone(struct style_value_reader x) {
    return x;
}
bool style_value_reader_equal(struct style_value_reader a, struct style_value_reader b) {
    return a.call == b.call;
}
int style_value_reader_compare(struct style_value_reader a, struct style_value_reader b) {
    return 0;
}
struct schedule_interval_u32_option schedule_interval_u32_option_clone(struct schedule_interval_u32_option x) {
    return x;
}
bool schedule_interval_u32_option_equal(struct schedule_interval_u32_option a, struct schedule_interval_u32_option b) {
    return a.some == b.some && (!a.some || schedule_interval_u32_equal(a.value, b.value));
}
int schedule_interval_u32_option_compare(struct schedule_interval_u32_option a, struct schedule_interval_u32_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return schedule_interval_u32_compare(a.value, b.value);
}
struct instances_instances_plan_value_option instances_instances_plan_value_option_clone(struct instances_instances_plan_value_option x) {
    struct instances_instances_plan_value_option copy = x;
    if (copy.some) copy.value = instances_instances_plan_value_clone(&copy.value);
    return copy;
}
bool instances_instances_plan_value_option_equal(struct instances_instances_plan_value_option a, struct instances_instances_plan_value_option b) {
    return a.some == b.some && (!a.some || instances_instances_plan_value_equal(&a.value, &b.value));
}
int instances_instances_plan_value_option_compare(struct instances_instances_plan_value_option a, struct instances_instances_plan_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return instances_instances_plan_value_compare(&a.value, &b.value);
}
struct refreshed_plan_value_list refreshed_plan_value_list_clone(struct refreshed_plan_value_list x) {
    struct refreshed_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = refreshed_plan_value_clone(item);
    return copy;
}
bool refreshed_plan_value_list_equal(struct refreshed_plan_value_list a, struct refreshed_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(refreshed_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int refreshed_plan_value_list_compare(struct refreshed_plan_value_list a, struct refreshed_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = refreshed_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_directory_directory_unit_map size_directory_directory_unit_map_clone(struct size_directory_directory_unit_map x) {
    struct size_directory_directory_unit_map copy = COPY(x);
    EACH (item, copy) {
        item->value = directory_directory_unit_clone(&item->value);
    }
    return copy;
}
bool size_directory_directory_unit_map_equal(struct size_directory_directory_unit_map a, struct size_directory_directory_unit_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && directory_directory_unit_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_directory_directory_unit_map_compare(struct size_directory_directory_unit_map a, struct size_directory_directory_unit_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = directory_directory_unit_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_map slot_id_slice_map_clone(struct slot_id_slice_map x) {
    struct slot_id_slice_map copy = COPY(x);
    return copy;
}
bool slot_id_slice_map_equal(struct slot_id_slice_map a, struct slot_id_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_slice_map_compare(struct slot_id_slice_map a, struct slot_id_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_kind_computed_style_shared_style_box_style_shared_triple_list layout_kind_computed_style_shared_style_box_style_shared_triple_list_clone(struct layout_kind_computed_style_shared_style_box_style_shared_triple_list x) {
    struct layout_kind_computed_style_shared_style_box_style_shared_triple_list copy = COPY(x);
    EACH (item, copy) *item = layout_kind_computed_style_shared_style_box_style_shared_triple_clone((*item));
    return copy;
}
bool layout_kind_computed_style_shared_style_box_style_shared_triple_list_equal(struct layout_kind_computed_style_shared_style_box_style_shared_triple_list a, struct layout_kind_computed_style_shared_style_box_style_shared_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_kind_computed_style_shared_style_box_style_shared_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int layout_kind_computed_style_shared_style_box_style_shared_triple_list_compare(struct layout_kind_computed_style_shared_style_box_style_shared_triple_list a, struct layout_kind_computed_style_shared_style_box_style_shared_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_kind_computed_style_shared_style_box_style_shared_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_kind_computed_style_shared_style_box_style_shared_triple layout_kind_computed_style_shared_style_box_style_shared_triple_clone(struct layout_kind_computed_style_shared_style_box_style_shared_triple x) {
    struct layout_kind_computed_style_shared_style_box_style_shared_triple copy = x;
    copy.second = SHARE(copy.second);
    copy.third = SHARE(copy.third);
    return copy;
}
bool layout_kind_computed_style_shared_style_box_style_shared_triple_equal(struct layout_kind_computed_style_shared_style_box_style_shared_triple a, struct layout_kind_computed_style_shared_style_box_style_shared_triple b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && computed_style_equal(a.second, b.second))) && (a.third == b.third || (a.third && b.third && style_box_style_equal(a.third, b.third)));
}
int layout_kind_computed_style_shared_style_box_style_shared_triple_compare(struct layout_kind_computed_style_shared_style_box_style_shared_triple a, struct layout_kind_computed_style_shared_style_box_style_shared_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (!a.second || !b.second ? !!a.second - !!b.second : computed_style_compare(a.second, b.second));
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : style_box_style_compare(a.third, b.third));
}
struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option layout_kind_computed_style_shared_style_box_style_shared_triple_list_option_clone(struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option x) {
    struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option copy = x;
    if (copy.some) copy.value = layout_kind_computed_style_shared_style_box_style_shared_triple_list_clone(copy.value);
    return copy;
}
bool layout_kind_computed_style_shared_style_box_style_shared_triple_list_option_equal(struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option a, struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option b) {
    return a.some == b.some && (!a.some || layout_kind_computed_style_shared_style_box_style_shared_triple_list_equal(a.value, b.value));
}
int layout_kind_computed_style_shared_style_box_style_shared_triple_list_option_compare(struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option a, struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_kind_computed_style_shared_style_box_style_shared_triple_list_compare(a.value, b.value);
}
struct slot_id_f32_f32_pair_map slot_id_f32_f32_pair_map_clone(struct slot_id_f32_f32_pair_map x) {
    struct slot_id_f32_f32_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_f32_f32_pair_map_equal(struct slot_id_f32_f32_pair_map a, struct slot_id_f32_f32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && f32_f32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_f32_f32_pair_map_compare(struct slot_id_f32_f32_pair_map a, struct slot_id_f32_f32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f32_f32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_f32_i32_pair_map slot_id_f32_i32_pair_map_clone(struct slot_id_f32_i32_pair_map x) {
    struct slot_id_f32_i32_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_f32_i32_pair_map_equal(struct slot_id_f32_i32_pair_map a, struct slot_id_f32_i32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && f32_i32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_f32_i32_pair_map_compare(struct slot_id_f32_i32_pair_map a, struct slot_id_f32_i32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f32_i32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_f32_i32_pair_map_x1 slot_id_f32_i32_pair_map_x1_clone(const struct slot_id_f32_i32_pair_map_x1 *x) {
    struct slot_id_f32_i32_pair_map_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slot_id_f32_i32_pair_map_clone(copy.at[i]);
    return copy;
}
bool slot_id_f32_i32_pair_map_x1_equal(const struct slot_id_f32_i32_pair_map_x1 *a, const struct slot_id_f32_i32_pair_map_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slot_id_f32_i32_pair_map_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slot_id_f32_i32_pair_map_x1_compare(const struct slot_id_f32_i32_pair_map_x1 *a, const struct slot_id_f32_i32_pair_map_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slot_id_f32_i32_pair_map_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slot_id_f32_i32_pair_map_x0 slot_id_f32_i32_pair_map_x0_clone(const struct slot_id_f32_i32_pair_map_x0 *x) {
    struct slot_id_f32_i32_pair_map_x0 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slot_id_f32_i32_pair_map_clone(copy.at[i]);
    return copy;
}
bool slot_id_f32_i32_pair_map_x0_equal(const struct slot_id_f32_i32_pair_map_x0 *a, const struct slot_id_f32_i32_pair_map_x0 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slot_id_f32_i32_pair_map_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slot_id_f32_i32_pair_map_x0_compare(const struct slot_id_f32_i32_pair_map_x0 *a, const struct slot_id_f32_i32_pair_map_x0 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slot_id_f32_i32_pair_map_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slot_id_owned_text_run_list_map slot_id_owned_text_run_list_map_clone(struct slot_id_owned_text_run_list_map x) {
    struct slot_id_owned_text_run_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = owned_text_run_list_clone(item->value);
    }
    return copy;
}
bool slot_id_owned_text_run_list_map_equal(struct slot_id_owned_text_run_list_map a, struct slot_id_owned_text_run_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && owned_text_run_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_owned_text_run_list_map_compare(struct slot_id_owned_text_run_list_map a, struct slot_id_owned_text_run_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = owned_text_run_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct env_layout_env_box_option env_layout_env_box_option_clone(struct env_layout_env_box_option x) {
    struct env_layout_env_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(*copy.value) : nullptr;
    return copy;
}
bool env_layout_env_box_option_equal(struct env_layout_env_box_option a, struct env_layout_env_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && env_layout_env_equal(a.value, b.value))));
}
int env_layout_env_box_option_compare(struct env_layout_env_box_option a, struct env_layout_env_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : env_layout_env_compare(a.value, b.value));
}
struct slot_id_f32_x2_map slot_id_f32_x2_map_clone(struct slot_id_f32_x2_map x) {
    struct slot_id_f32_x2_map copy = COPY(x);
    return copy;
}
bool slot_id_f32_x2_map_equal(struct slot_id_f32_x2_map a, struct slot_id_f32_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && f32_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_f32_x2_map_compare(struct slot_id_f32_x2_map a, struct slot_id_f32_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f32_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_font_calculation_mut_pair f32_font_calculation_mut_pair_clone(struct f32_font_calculation_mut_pair x) {
    return x;
}
bool f32_font_calculation_mut_pair_equal(struct f32_font_calculation_mut_pair a, struct f32_font_calculation_mut_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && font_calculation_equal((*a.second), (*b.second))));
}
int f32_font_calculation_mut_pair_compare(struct f32_font_calculation_mut_pair a, struct f32_font_calculation_mut_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : font_calculation_compare((*a.second), (*b.second)));
}
struct f32_font_calculation_mut_pair_option f32_font_calculation_mut_pair_option_clone(struct f32_font_calculation_mut_pair_option x) {
    return x;
}
bool f32_font_calculation_mut_pair_option_equal(struct f32_font_calculation_mut_pair_option a, struct f32_font_calculation_mut_pair_option b) {
    return a.some == b.some && (!a.some || f32_font_calculation_mut_pair_equal(a.value, b.value));
}
int f32_font_calculation_mut_pair_option_compare(struct f32_font_calculation_mut_pair_option a, struct f32_font_calculation_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_font_calculation_mut_pair_compare(a.value, b.value);
}
struct font_size_option font_size_option_clone(struct font_size_option x) {
    return x;
}
bool font_size_option_equal(struct font_size_option a, struct font_size_option b) {
    return a.some == b.some && (!a.some || font_size_equal(a.value, b.value));
}
int font_size_option_compare(struct font_size_option a, struct font_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_size_compare(a.value, b.value);
}
struct body_font_option body_font_option_clone(struct body_font_option x) {
    return x;
}
bool body_font_option_equal(struct body_font_option a, struct body_font_option b) {
    return a.some == b.some && (!a.some || body_font_equal(a.value, b.value));
}
int body_font_option_compare(struct body_font_option a, struct body_font_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return body_font_compare(a.value, b.value);
}
struct slot_id_bool_pair_option slot_id_bool_pair_option_clone(struct slot_id_bool_pair_option x) {
    return x;
}
bool slot_id_bool_pair_option_equal(struct slot_id_bool_pair_option a, struct slot_id_bool_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_bool_pair_equal(a.value, b.value));
}
int slot_id_bool_pair_option_compare(struct slot_id_bool_pair_option a, struct slot_id_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_bool_pair_compare(a.value, b.value);
}
struct slot_id_core_fault_pair slot_id_core_fault_pair_clone(struct slot_id_core_fault_pair x) {
    return x;
}
bool slot_id_core_fault_pair_equal(struct slot_id_core_fault_pair a, struct slot_id_core_fault_pair b) {
    return slot_id_equal(a.first, b.first) && core_fault_equal(a.second, b.second);
}
int slot_id_core_fault_pair_compare(struct slot_id_core_fault_pair a, struct slot_id_core_fault_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : core_fault_compare(a.second, b.second);
}
struct slot_id_core_fault_pair_option slot_id_core_fault_pair_option_clone(struct slot_id_core_fault_pair_option x) {
    return x;
}
bool slot_id_core_fault_pair_option_equal(struct slot_id_core_fault_pair_option a, struct slot_id_core_fault_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_core_fault_pair_equal(a.value, b.value));
}
int slot_id_core_fault_pair_option_compare(struct slot_id_core_fault_pair_option a, struct slot_id_core_fault_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_core_fault_pair_compare(a.value, b.value);
}
struct slot_id_i32_x2_map slot_id_i32_x2_map_clone(struct slot_id_i32_x2_map x) {
    struct slot_id_i32_x2_map copy = COPY(x);
    return copy;
}
bool slot_id_i32_x2_map_equal(struct slot_id_i32_x2_map a, struct slot_id_i32_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && i32_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_i32_x2_map_compare(struct slot_id_i32_x2_map a, struct slot_id_i32_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = i32_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_i32_option_x4_map slot_id_i32_option_x4_map_clone(struct slot_id_i32_option_x4_map x) {
    struct slot_id_i32_option_x4_map copy = COPY(x);
    return copy;
}
bool slot_id_i32_option_x4_map_equal(struct slot_id_i32_option_x4_map a, struct slot_id_i32_option_x4_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && i32_option_x4_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_i32_option_x4_map_compare(struct slot_id_i32_option_x4_map a, struct slot_id_i32_option_x4_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = i32_option_x4_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_i32_i32_option_pair_map slot_id_i32_i32_option_pair_map_clone(struct slot_id_i32_i32_option_pair_map x) {
    struct slot_id_i32_i32_option_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_i32_i32_option_pair_map_equal(struct slot_id_i32_i32_option_pair_map a, struct slot_id_i32_i32_option_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && i32_i32_option_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_i32_i32_option_pair_map_compare(struct slot_id_i32_i32_option_pair_map a, struct slot_id_i32_i32_option_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = i32_i32_option_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_owner_block_map slot_id_owner_block_map_clone(struct slot_id_owner_block_map x) {
    struct slot_id_owner_block_map copy = COPY(x);
    return copy;
}
bool slot_id_owner_block_map_equal(struct slot_id_owner_block_map a, struct slot_id_owner_block_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && owner_block_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_owner_block_map_compare(struct slot_id_owner_block_map a, struct slot_id_owner_block_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = owner_block_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slot_id_list_map slot_id_slot_id_list_map_clone(struct slot_id_slot_id_list_map x) {
    struct slot_id_slot_id_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slot_id_list_clone(item->value);
    }
    return copy;
}
bool slot_id_slot_id_list_map_equal(struct slot_id_slot_id_list_map a, struct slot_id_slot_id_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && slot_id_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_slot_id_list_map_compare(struct slot_id_slot_id_list_map a, struct slot_id_slot_id_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slot_id_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u32_option_u32_option_pair_map slot_id_u32_option_u32_option_pair_map_clone(struct slot_id_u32_option_u32_option_pair_map x) {
    struct slot_id_u32_option_u32_option_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_u32_option_u32_option_pair_map_equal(struct slot_id_u32_option_u32_option_pair_map a, struct slot_id_u32_option_u32_option_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && u32_option_u32_option_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_u32_option_u32_option_pair_map_compare(struct slot_id_u32_option_u32_option_pair_map a, struct slot_id_u32_option_u32_option_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_option_u32_option_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i32_measurement_pair i32_measurement_pair_clone(struct i32_measurement_pair x) {
    return x;
}
bool i32_measurement_pair_equal(struct i32_measurement_pair a, struct i32_measurement_pair b) {
    return a.first == b.first && measurement_equal(a.second, b.second);
}
int i32_measurement_pair_compare(struct i32_measurement_pair a, struct i32_measurement_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : measurement_compare(a.second, b.second);
}
struct i32_measurement_pair_option i32_measurement_pair_option_clone(struct i32_measurement_pair_option x) {
    return x;
}
bool i32_measurement_pair_option_equal(struct i32_measurement_pair_option a, struct i32_measurement_pair_option b) {
    return a.some == b.some && (!a.some || i32_measurement_pair_equal(a.value, b.value));
}
int i32_measurement_pair_option_compare(struct i32_measurement_pair_option a, struct i32_measurement_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_measurement_pair_compare(a.value, b.value);
}
struct measurement_i32_option_pair measurement_i32_option_pair_clone(struct measurement_i32_option_pair x) {
    return x;
}
bool measurement_i32_option_pair_equal(struct measurement_i32_option_pair a, struct measurement_i32_option_pair b) {
    return measurement_equal(a.first, b.first) && i32_option_equal(a.second, b.second);
}
int measurement_i32_option_pair_compare(struct measurement_i32_option_pair a, struct measurement_i32_option_pair b) {
    int order = measurement_compare(a.first, b.first);
    return order ? order : i32_option_compare(a.second, b.second);
}
struct measurement_i32_option_pair_option measurement_i32_option_pair_option_clone(struct measurement_i32_option_pair_option x) {
    return x;
}
bool measurement_i32_option_pair_option_equal(struct measurement_i32_option_pair_option a, struct measurement_i32_option_pair_option b) {
    return a.some == b.some && (!a.some || measurement_i32_option_pair_equal(a.value, b.value));
}
int measurement_i32_option_pair_option_compare(struct measurement_i32_option_pair_option a, struct measurement_i32_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return measurement_i32_option_pair_compare(a.value, b.value);
}
struct slot_id_lines_id_map slot_id_lines_id_map_clone(struct slot_id_lines_id_map x) {
    struct slot_id_lines_id_map copy = COPY(x);
    return copy;
}
bool slot_id_lines_id_map_equal(struct slot_id_lines_id_map a, struct slot_id_lines_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && lines_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_lines_id_map_compare(struct slot_id_lines_id_map a, struct slot_id_lines_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = lines_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_node_key_list_map slot_id_node_key_list_map_clone(struct slot_id_node_key_list_map x) {
    struct slot_id_node_key_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = node_key_list_clone(item->value);
    }
    return copy;
}
bool slot_id_node_key_list_map_equal(struct slot_id_node_key_list_map a, struct slot_id_node_key_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && node_key_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_node_key_list_map_compare(struct slot_id_node_key_list_map a, struct slot_id_node_key_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = node_key_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct properties_field_option_slice_result properties_field_option_slice_result_clone(const struct properties_field_option_slice_result *x) {
    return *x;
}
bool properties_field_option_slice_result_equal(const struct properties_field_option_slice_result *a, const struct properties_field_option_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? properties_field_option_equal(a->value, b->value) : slice_equal(a->error, b->error);
}
int properties_field_option_slice_result_compare(const struct properties_field_option_slice_result *a, const struct properties_field_option_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? properties_field_option_compare(a->value, b->value) : slice_compare(a->error, b->error);
}
struct bindings_row_properties_field_option_slice_result_pair bindings_row_properties_field_option_slice_result_pair_clone(const struct bindings_row_properties_field_option_slice_result_pair *x) {
    return *x;
}
bool bindings_row_properties_field_option_slice_result_pair_equal(const struct bindings_row_properties_field_option_slice_result_pair *a, const struct bindings_row_properties_field_option_slice_result_pair *b) {
    return bindings_row_equal(a->first, b->first) && properties_field_option_slice_result_equal(&a->second, &b->second);
}
int bindings_row_properties_field_option_slice_result_pair_compare(const struct bindings_row_properties_field_option_slice_result_pair *a, const struct bindings_row_properties_field_option_slice_result_pair *b) {
    int order = bindings_row_compare(a->first, b->first);
    return order ? order : properties_field_option_slice_result_compare(&a->second, &b->second);
}
struct bindings_row_properties_field_option_slice_result_pair_option bindings_row_properties_field_option_slice_result_pair_option_clone(struct bindings_row_properties_field_option_slice_result_pair_option x) {
    return x;
}
bool bindings_row_properties_field_option_slice_result_pair_option_equal(struct bindings_row_properties_field_option_slice_result_pair_option a, struct bindings_row_properties_field_option_slice_result_pair_option b) {
    return a.some == b.some && (!a.some || bindings_row_properties_field_option_slice_result_pair_equal(&a.value, &b.value));
}
int bindings_row_properties_field_option_slice_result_pair_option_compare(struct bindings_row_properties_field_option_slice_result_pair_option a, struct bindings_row_properties_field_option_slice_result_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bindings_row_properties_field_option_slice_result_pair_compare(&a.value, &b.value);
}
struct slot_id_f32_x2_pair_list slot_id_f32_x2_pair_list_clone(struct slot_id_f32_x2_pair_list x) {
    struct slot_id_f32_x2_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_f32_x2_pair_list_equal(struct slot_id_f32_x2_pair_list a, struct slot_id_f32_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_f32_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_f32_x2_pair_list_compare(struct slot_id_f32_x2_pair_list a, struct slot_id_f32_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_f32_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_f32_x2_pair slot_id_f32_x2_pair_clone(const struct slot_id_f32_x2_pair *x) {
    return *x;
}
bool slot_id_f32_x2_pair_equal(const struct slot_id_f32_x2_pair *a, const struct slot_id_f32_x2_pair *b) {
    return slot_id_equal(a->first, b->first) && f32_x2_equal(&a->second, &b->second);
}
int slot_id_f32_x2_pair_compare(const struct slot_id_f32_x2_pair *a, const struct slot_id_f32_x2_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : f32_x2_compare(&a->second, &b->second);
}
struct slot_id_node_key_list_pair_list slot_id_node_key_list_pair_list_clone(struct slot_id_node_key_list_pair_list x) {
    struct slot_id_node_key_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_node_key_list_pair_clone(item);
    return copy;
}
bool slot_id_node_key_list_pair_list_equal(struct slot_id_node_key_list_pair_list a, struct slot_id_node_key_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_node_key_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_node_key_list_pair_list_compare(struct slot_id_node_key_list_pair_list a, struct slot_id_node_key_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_node_key_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_node_key_list_pair slot_id_node_key_list_pair_clone(const struct slot_id_node_key_list_pair *x) {
    struct slot_id_node_key_list_pair copy = *x;
    copy.second = node_key_list_clone(copy.second);
    return copy;
}
bool slot_id_node_key_list_pair_equal(const struct slot_id_node_key_list_pair *a, const struct slot_id_node_key_list_pair *b) {
    return slot_id_equal(a->first, b->first) && node_key_list_equal(a->second, b->second);
}
int slot_id_node_key_list_pair_compare(const struct slot_id_node_key_list_pair *a, const struct slot_id_node_key_list_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : node_key_list_compare(a->second, b->second);
}
struct slot_id_lines_id_pair_list slot_id_lines_id_pair_list_clone(struct slot_id_lines_id_pair_list x) {
    struct slot_id_lines_id_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_lines_id_pair_list_equal(struct slot_id_lines_id_pair_list a, struct slot_id_lines_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_lines_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_lines_id_pair_list_compare(struct slot_id_lines_id_pair_list a, struct slot_id_lines_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_lines_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_lines_id_pair slot_id_lines_id_pair_clone(struct slot_id_lines_id_pair x) {
    return x;
}
bool slot_id_lines_id_pair_equal(struct slot_id_lines_id_pair a, struct slot_id_lines_id_pair b) {
    return slot_id_equal(a.first, b.first) && lines_id_equal(a.second, b.second);
}
int slot_id_lines_id_pair_compare(struct slot_id_lines_id_pair a, struct slot_id_lines_id_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : lines_id_compare(a.second, b.second);
}
struct properties_properties_bool_pair properties_properties_bool_pair_clone(const struct properties_properties_bool_pair *x) {
    struct properties_properties_bool_pair copy = *x;
    copy.first = properties_properties_clone(&copy.first);
    return copy;
}
bool properties_properties_bool_pair_equal(const struct properties_properties_bool_pair *a, const struct properties_properties_bool_pair *b) {
    return properties_properties_equal(&a->first, &b->first) && a->second == b->second;
}
int properties_properties_bool_pair_compare(const struct properties_properties_bool_pair *a, const struct properties_properties_bool_pair *b) {
    int order = properties_properties_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct properties_properties_bool_pair_option properties_properties_bool_pair_option_clone(struct properties_properties_bool_pair_option x) {
    struct properties_properties_bool_pair_option copy = x;
    if (copy.some) copy.value = properties_properties_bool_pair_clone(&copy.value);
    return copy;
}
bool properties_properties_bool_pair_option_equal(struct properties_properties_bool_pair_option a, struct properties_properties_bool_pair_option b) {
    return a.some == b.some && (!a.some || properties_properties_bool_pair_equal(&a.value, &b.value));
}
int properties_properties_bool_pair_option_compare(struct properties_properties_bool_pair_option a, struct properties_properties_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return properties_properties_bool_pair_compare(&a.value, &b.value);
}
struct slot_id_stacking_inputs_pair_list slot_id_stacking_inputs_pair_list_clone(struct slot_id_stacking_inputs_pair_list x) {
    struct slot_id_stacking_inputs_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_stacking_inputs_pair_list_equal(struct slot_id_stacking_inputs_pair_list a, struct slot_id_stacking_inputs_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_stacking_inputs_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_stacking_inputs_pair_list_compare(struct slot_id_stacking_inputs_pair_list a, struct slot_id_stacking_inputs_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_stacking_inputs_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_stacking_inputs_pair slot_id_stacking_inputs_pair_clone(struct slot_id_stacking_inputs_pair x) {
    return x;
}
bool slot_id_stacking_inputs_pair_equal(struct slot_id_stacking_inputs_pair a, struct slot_id_stacking_inputs_pair b) {
    return slot_id_equal(a.first, b.first) && stacking_inputs_equal(a.second, b.second);
}
int slot_id_stacking_inputs_pair_compare(struct slot_id_stacking_inputs_pair a, struct slot_id_stacking_inputs_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : stacking_inputs_compare(a.second, b.second);
}
struct slot_id_slot_id_option_slice_option_f64_x2_tuple slot_id_slot_id_option_slice_option_f64_x2_tuple_clone(const struct slot_id_slot_id_option_slice_option_f64_x2_tuple *x) {
    return *x;
}
bool slot_id_slot_id_option_slice_option_f64_x2_tuple_equal(const struct slot_id_slot_id_option_slice_option_f64_x2_tuple *a, const struct slot_id_slot_id_option_slice_option_f64_x2_tuple *b) {
    return slot_id_equal(a->first, b->first) && slot_id_option_equal(a->second, b->second) && slice_option_equal(a->third, b->third) && f64_x2_equal(&a->fourth, &b->fourth);
}
int slot_id_slot_id_option_slice_option_f64_x2_tuple_compare(const struct slot_id_slot_id_option_slice_option_f64_x2_tuple *a, const struct slot_id_slot_id_option_slice_option_f64_x2_tuple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = slot_id_option_compare(a->second, b->second);
    if (!order) order = slice_option_compare(a->third, b->third);
    return order ? order : f64_x2_compare(&a->fourth, &b->fourth);
}
struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option slot_id_slot_id_option_slice_option_f64_x2_tuple_option_clone(struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option x) {
    return x;
}
bool slot_id_slot_id_option_slice_option_f64_x2_tuple_option_equal(struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option a, struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option b) {
    return a.some == b.some && (!a.some || slot_id_slot_id_option_slice_option_f64_x2_tuple_equal(&a.value, &b.value));
}
int slot_id_slot_id_option_slice_option_f64_x2_tuple_option_compare(struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option a, struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slot_id_option_slice_option_f64_x2_tuple_compare(&a.value, &b.value);
}
struct demand_cell_id_port_option_pair_list demand_cell_id_port_option_pair_list_clone(struct demand_cell_id_port_option_pair_list x) {
    struct demand_cell_id_port_option_pair_list copy = COPY(x);
    return copy;
}
bool demand_cell_id_port_option_pair_list_equal(struct demand_cell_id_port_option_pair_list a, struct demand_cell_id_port_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(demand_cell_id_port_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int demand_cell_id_port_option_pair_list_compare(struct demand_cell_id_port_option_pair_list a, struct demand_cell_id_port_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = demand_cell_id_port_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct demand_cell_id_port_option_pair demand_cell_id_port_option_pair_clone(struct demand_cell_id_port_option_pair x) {
    return x;
}
bool demand_cell_id_port_option_pair_equal(struct demand_cell_id_port_option_pair a, struct demand_cell_id_port_option_pair b) {
    return demand_cell_id_equal(a.first, b.first) && port_option_equal(a.second, b.second);
}
int demand_cell_id_port_option_pair_compare(struct demand_cell_id_port_option_pair a, struct demand_cell_id_port_option_pair b) {
    int order = demand_cell_id_compare(a.first, b.first);
    return order ? order : port_option_compare(a.second, b.second);
}
struct slot_id_slice_bool_triple_list slot_id_slice_bool_triple_list_clone(struct slot_id_slice_bool_triple_list x) {
    struct slot_id_slice_bool_triple_list copy = COPY(x);
    return copy;
}
bool slot_id_slice_bool_triple_list_equal(struct slot_id_slice_bool_triple_list a, struct slot_id_slice_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_slice_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_slice_bool_triple_list_compare(struct slot_id_slice_bool_triple_list a, struct slot_id_slice_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_slice_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_bool_triple slot_id_slice_bool_triple_clone(struct slot_id_slice_bool_triple x) {
    return x;
}
bool slot_id_slice_bool_triple_equal(struct slot_id_slice_bool_triple a, struct slot_id_slice_bool_triple b) {
    return slot_id_equal(a.first, b.first) && slice_equal(a.second, b.second) && a.third == b.third;
}
int slot_id_slice_bool_triple_compare(struct slot_id_slice_bool_triple a, struct slot_id_slice_bool_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = slice_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct siblings_part_plan_value_ref_list siblings_part_plan_value_ref_list_clone(struct siblings_part_plan_value_ref_list x) {
    struct siblings_part_plan_value_ref_list copy = COPY(x);
    return copy;
}
bool siblings_part_plan_value_ref_list_equal(struct siblings_part_plan_value_ref_list a, struct siblings_part_plan_value_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && siblings_part_plan_value_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int siblings_part_plan_value_ref_list_compare(struct siblings_part_plan_value_ref_list a, struct siblings_part_plan_value_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : siblings_part_plan_value_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tree_placed_plan_value_list tree_placed_plan_value_list_clone(struct tree_placed_plan_value_list x) {
    struct tree_placed_plan_value_list copy = COPY(x);
    EACH (item, copy) *item = tree_placed_plan_value_clone(item);
    return copy;
}
bool tree_placed_plan_value_list_equal(struct tree_placed_plan_value_list a, struct tree_placed_plan_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tree_placed_plan_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tree_placed_plan_value_list_compare(struct tree_placed_plan_value_list a, struct tree_placed_plan_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tree_placed_plan_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_plan_value_option_triple_list slot_id_slice_plan_value_option_triple_list_clone(struct slot_id_slice_plan_value_option_triple_list x) {
    struct slot_id_slice_plan_value_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_slice_plan_value_option_triple_clone(item);
    return copy;
}
bool slot_id_slice_plan_value_option_triple_list_equal(struct slot_id_slice_plan_value_option_triple_list a, struct slot_id_slice_plan_value_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_slice_plan_value_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_slice_plan_value_option_triple_list_compare(struct slot_id_slice_plan_value_option_triple_list a, struct slot_id_slice_plan_value_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_slice_plan_value_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_plan_value_option_triple slot_id_slice_plan_value_option_triple_clone(const struct slot_id_slice_plan_value_option_triple *x) {
    struct slot_id_slice_plan_value_option_triple copy = *x;
    copy.third = plan_value_option_clone(copy.third);
    return copy;
}
bool slot_id_slice_plan_value_option_triple_equal(const struct slot_id_slice_plan_value_option_triple *a, const struct slot_id_slice_plan_value_option_triple *b) {
    return slot_id_equal(a->first, b->first) && slice_equal(a->second, b->second) && plan_value_option_equal(a->third, b->third);
}
int slot_id_slice_plan_value_option_triple_compare(const struct slot_id_slice_plan_value_option_triple *a, const struct slot_id_slice_plan_value_option_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : plan_value_option_compare(a->third, b->third);
}
struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_clone(struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple x) {
    return x;
}
bool slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_equal(struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple a, struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple b) {
    return slot_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && slice_equal((*a.second), (*b.second)))) && (a.third == b.third || (a.third && b.third && plan_value_equal(a.third, b.third))) && a.fourth == b.fourth && a.fifth == b.fifth;
}
int slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_compare(struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple a, struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = (!a.second || !b.second ? !!a.second - !!b.second : slice_compare((*a.second), (*b.second)));
    if (!order) order = (!a.third || !b.third ? !!a.third - !!b.third : plan_value_compare(a.third, b.third));
    if (!order) order = (a.fourth > b.fourth) - (a.fourth < b.fourth);
    return order ? order : (a.fifth > b.fifth) - (a.fifth < b.fifth);
}
struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option_clone(struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option x) {
    return x;
}
bool slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option_equal(struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option a, struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option b) {
    return a.some == b.some && (!a.some || slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_equal(a.value, b.value));
}
int slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option_compare(struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option a, struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_compare(a.value, b.value);
}
struct inline_style_size_pair inline_style_size_pair_clone(const struct inline_style_size_pair *x) {
    struct inline_style_size_pair copy = *x;
    copy.first = inline_style_clone(&copy.first);
    return copy;
}
bool inline_style_size_pair_equal(const struct inline_style_size_pair *a, const struct inline_style_size_pair *b) {
    return inline_style_equal(&a->first, &b->first) && a->second == b->second;
}
int inline_style_size_pair_compare(const struct inline_style_size_pair *a, const struct inline_style_size_pair *b) {
    int order = inline_style_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list_clone(struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list x) {
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_clone(item);
    return copy;
}
bool slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list_equal(struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list a, struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list_compare(struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list a, struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_clone(const struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *x) {
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple copy = *x;
    copy.second = core_tree_node_plan_value_list_clone(copy.second);
    copy.third = siblings_part_plan_value_list_clone(copy.third);
    return copy;
}
bool slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_equal(const struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *a, const struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *b) {
    return slot_id_equal(a->first, b->first) && core_tree_node_plan_value_list_equal(a->second, b->second) && siblings_part_plan_value_list_equal(a->third, b->third);
}
int slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_compare(const struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *a, const struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = core_tree_node_plan_value_list_compare(a->second, b->second);
    return order ? order : siblings_part_plan_value_list_compare(a->third, b->third);
}
struct size_box_summary_pair_list size_box_summary_pair_list_clone(struct size_box_summary_pair_list x) {
    struct size_box_summary_pair_list copy = COPY(x);
    return copy;
}
bool size_box_summary_pair_list_equal(struct size_box_summary_pair_list a, struct size_box_summary_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_box_summary_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_box_summary_pair_list_compare(struct size_box_summary_pair_list a, struct size_box_summary_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_box_summary_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_box_summary_pair size_box_summary_pair_clone(struct size_box_summary_pair x) {
    return x;
}
bool size_box_summary_pair_equal(struct size_box_summary_pair a, struct size_box_summary_pair b) {
    return a.first == b.first && box_summary_equal(a.second, b.second);
}
int size_box_summary_pair_compare(struct size_box_summary_pair a, struct size_box_summary_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : box_summary_compare(a.second, b.second);
}
struct box_summary_list box_summary_list_clone(struct box_summary_list x) {
    struct box_summary_list copy = COPY(x);
    return copy;
}
bool box_summary_list_equal(struct box_summary_list a, struct box_summary_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(box_summary_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int box_summary_list_compare(struct box_summary_list a, struct box_summary_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = box_summary_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct positioned_gap_option positioned_gap_option_clone(struct positioned_gap_option x) {
    return x;
}
bool positioned_gap_option_equal(struct positioned_gap_option a, struct positioned_gap_option b) {
    return a.some == b.some && (!a.some || positioned_gap_equal(&a.value, &b.value));
}
int positioned_gap_option_compare(struct positioned_gap_option a, struct positioned_gap_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return positioned_gap_compare(&a.value, &b.value);
}
struct typography_rows_slice_list_pair typography_rows_slice_list_pair_clone(const struct typography_rows_slice_list_pair *x) {
    struct typography_rows_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool typography_rows_slice_list_pair_equal(const struct typography_rows_slice_list_pair *a, const struct typography_rows_slice_list_pair *b) {
    return typography_rows_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int typography_rows_slice_list_pair_compare(const struct typography_rows_slice_list_pair *a, const struct typography_rows_slice_list_pair *b) {
    int order = typography_rows_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct storage_link_option storage_link_option_clone(struct storage_link_option x) {
    return x;
}
bool storage_link_option_equal(struct storage_link_option a, struct storage_link_option b) {
    return a.some == b.some && (!a.some || storage_link_equal(a.value, b.value));
}
int storage_link_option_compare(struct storage_link_option a, struct storage_link_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return storage_link_compare(a.value, b.value);
}
struct passed_list passed_list_clone(struct passed_list x) {
    struct passed_list copy = COPY(x);
    return copy;
}
bool passed_list_equal(struct passed_list a, struct passed_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(passed_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int passed_list_compare(struct passed_list a, struct passed_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = passed_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slot_id_map slice_slot_id_map_clone(struct slice_slot_id_map x) {
    struct slice_slot_id_map copy = COPY(x);
    return copy;
}
bool slice_slot_id_map_equal(struct slice_slot_id_map a, struct slice_slot_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slot_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slot_id_map_compare(struct slice_slot_id_map a, struct slice_slot_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slot_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slot_id_pair_list slice_slot_id_pair_list_clone(struct slice_slot_id_pair_list x) {
    struct slice_slot_id_pair_list copy = COPY(x);
    return copy;
}
bool slice_slot_id_pair_list_equal(struct slice_slot_id_pair_list a, struct slice_slot_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slot_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_slot_id_pair_list_compare(struct slice_slot_id_pair_list a, struct slice_slot_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slot_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slot_id_pair slice_slot_id_pair_clone(struct slice_slot_id_pair x) {
    return x;
}
bool slice_slot_id_pair_equal(struct slice_slot_id_pair a, struct slice_slot_id_pair b) {
    return slice_equal(a.first, b.first) && slot_id_equal(a.second, b.second);
}
int slice_slot_id_pair_compare(struct slice_slot_id_pair a, struct slice_slot_id_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : slot_id_compare(a.second, b.second);
}
struct u16_columns_value_pair_option u16_columns_value_pair_option_clone(struct u16_columns_value_pair_option x) {
    return x;
}
bool u16_columns_value_pair_option_equal(struct u16_columns_value_pair_option a, struct u16_columns_value_pair_option b) {
    return a.some == b.some && (!a.some || u16_columns_value_pair_equal(&a.value, &b.value));
}
int u16_columns_value_pair_option_compare(struct u16_columns_value_pair_option a, struct u16_columns_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_columns_value_pair_compare(&a.value, &b.value);
}
struct string_property_scene_delta_text_pair_option string_property_scene_delta_text_pair_option_clone(struct string_property_scene_delta_text_pair_option x) {
    return x;
}
bool string_property_scene_delta_text_pair_option_equal(struct string_property_scene_delta_text_pair_option a, struct string_property_scene_delta_text_pair_option b) {
    return a.some == b.some && (!a.some || string_property_scene_delta_text_pair_equal(&a.value, &b.value));
}
int string_property_scene_delta_text_pair_option_compare(struct string_property_scene_delta_text_pair_option a, struct string_property_scene_delta_text_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return string_property_scene_delta_text_pair_compare(&a.value, &b.value);
}
struct u32_slot_id_pair u32_slot_id_pair_clone(struct u32_slot_id_pair x) {
    return x;
}
bool u32_slot_id_pair_equal(struct u32_slot_id_pair a, struct u32_slot_id_pair b) {
    return a.first == b.first && slot_id_equal(a.second, b.second);
}
int u32_slot_id_pair_compare(struct u32_slot_id_pair a, struct u32_slot_id_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slot_id_compare(a.second, b.second);
}
struct u32_slot_id_u32_pair_pair_list u32_slot_id_u32_pair_pair_list_clone(struct u32_slot_id_u32_pair_pair_list x) {
    struct u32_slot_id_u32_pair_pair_list copy = COPY(x);
    return copy;
}
bool u32_slot_id_u32_pair_pair_list_equal(struct u32_slot_id_u32_pair_pair_list a, struct u32_slot_id_u32_pair_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slot_id_u32_pair_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_slot_id_u32_pair_pair_list_compare(struct u32_slot_id_u32_pair_pair_list a, struct u32_slot_id_u32_pair_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slot_id_u32_pair_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slot_id_u32_pair_pair u32_slot_id_u32_pair_pair_clone(struct u32_slot_id_u32_pair_pair x) {
    return x;
}
bool u32_slot_id_u32_pair_pair_equal(struct u32_slot_id_u32_pair_pair a, struct u32_slot_id_u32_pair_pair b) {
    return a.first == b.first && slot_id_u32_pair_equal(a.second, b.second);
}
int u32_slot_id_u32_pair_pair_compare(struct u32_slot_id_u32_pair_pair a, struct u32_slot_id_u32_pair_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slot_id_u32_pair_compare(a.second, b.second);
}
struct b_tree_x1 b_tree_x1_clone(const struct b_tree_x1 *x) {
    struct b_tree_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = b_tree_clone(&copy.at[i]);
    return copy;
}
bool b_tree_x1_equal(const struct b_tree_x1 *a, const struct b_tree_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(b_tree_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int b_tree_x1_compare(const struct b_tree_x1 *a, const struct b_tree_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = b_tree_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct splice_edit_list_list splice_edit_list_list_clone(struct splice_edit_list_list x) {
    struct splice_edit_list_list copy = COPY(x);
    EACH (item, copy) *item = splice_edit_list_clone((*item));
    return copy;
}
bool splice_edit_list_list_equal(struct splice_edit_list_list a, struct splice_edit_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(splice_edit_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int splice_edit_list_list_compare(struct splice_edit_list_list a, struct splice_edit_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = splice_edit_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tokens_declaration_list tokens_declaration_list_clone(struct tokens_declaration_list x) {
    struct tokens_declaration_list copy = COPY(x);
    return copy;
}
bool tokens_declaration_list_equal(struct tokens_declaration_list a, struct tokens_declaration_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tokens_declaration_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tokens_declaration_list_compare(struct tokens_declaration_list a, struct tokens_declaration_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tokens_declaration_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct named_row_x12 named_row_x12_clone(const struct named_row_x12 *x) {
    return *x;
}
bool named_row_x12_equal(const struct named_row_x12 *a, const struct named_row_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(named_row_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int named_row_x12_compare(const struct named_row_x12 *a, const struct named_row_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = named_row_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_keyed_row_pair_list u64_keyed_row_pair_list_clone(struct u64_keyed_row_pair_list x) {
    struct u64_keyed_row_pair_list copy = COPY(x);
    EACH (item, copy) *item = u64_keyed_row_pair_clone(item);
    return copy;
}
bool u64_keyed_row_pair_list_equal(struct u64_keyed_row_pair_list a, struct u64_keyed_row_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_keyed_row_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_keyed_row_pair_list_compare(struct u64_keyed_row_pair_list a, struct u64_keyed_row_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_keyed_row_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_keyed_row_pair u64_keyed_row_pair_clone(const struct u64_keyed_row_pair *x) {
    struct u64_keyed_row_pair copy = *x;
    copy.second = keyed_row_clone(&copy.second);
    return copy;
}
bool u64_keyed_row_pair_equal(const struct u64_keyed_row_pair *a, const struct u64_keyed_row_pair *b) {
    return a->first == b->first && keyed_row_equal(&a->second, &b->second);
}
int u64_keyed_row_pair_compare(const struct u64_keyed_row_pair *a, const struct u64_keyed_row_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : keyed_row_compare(&a->second, &b->second);
}
struct session_inputs_option session_inputs_option_clone(struct session_inputs_option x) {
    struct session_inputs_option copy = x;
    if (copy.some) copy.value = session_inputs_clone(&copy.value);
    return copy;
}
bool session_inputs_option_equal(struct session_inputs_option a, struct session_inputs_option b) {
    return a.some == b.some && (!a.some || session_inputs_equal(&a.value, &b.value));
}
int session_inputs_option_compare(struct session_inputs_option a, struct session_inputs_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return session_inputs_compare(&a.value, &b.value);
}
struct extended_option extended_option_clone(struct extended_option x) {
    return x;
}
bool extended_option_equal(struct extended_option a, struct extended_option b) {
    return a.some == b.some && (!a.some || extended_equal(&a.value, &b.value));
}
int extended_option_compare(struct extended_option a, struct extended_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return extended_compare(&a.value, &b.value);
}
struct slice_slot_set_pair slice_slot_set_pair_clone(const struct slice_slot_set_pair *x) {
    struct slice_slot_set_pair copy = *x;
    copy.second = slot_set_clone(&copy.second);
    return copy;
}
bool slice_slot_set_pair_equal(const struct slice_slot_set_pair *a, const struct slice_slot_set_pair *b) {
    return slice_equal(a->first, b->first) && slot_set_equal(&a->second, &b->second);
}
int slice_slot_set_pair_compare(const struct slice_slot_set_pair *a, const struct slice_slot_set_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slot_set_compare(&a->second, &b->second);
}
struct slot_id_slice_option_bool_triple slot_id_slice_option_bool_triple_clone(const struct slot_id_slice_option_bool_triple *x) {
    return *x;
}
bool slot_id_slice_option_bool_triple_equal(const struct slot_id_slice_option_bool_triple *a, const struct slot_id_slice_option_bool_triple *b) {
    return slot_id_equal(a->first, b->first) && slice_option_equal(a->second, b->second) && a->third == b->third;
}
int slot_id_slice_option_bool_triple_compare(const struct slot_id_slice_option_bool_triple *a, const struct slot_id_slice_option_bool_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = slice_option_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct size_text_node_pair_list size_text_node_pair_list_clone(struct size_text_node_pair_list x) {
    struct size_text_node_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_text_node_pair_clone(item);
    return copy;
}
bool size_text_node_pair_list_equal(struct size_text_node_pair_list a, struct size_text_node_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_text_node_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_text_node_pair_list_compare(struct size_text_node_pair_list a, struct size_text_node_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_text_node_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_text_node_pair size_text_node_pair_clone(const struct size_text_node_pair *x) {
    struct size_text_node_pair copy = *x;
    copy.second = text_node_clone(&copy.second);
    return copy;
}
bool size_text_node_pair_equal(const struct size_text_node_pair *a, const struct size_text_node_pair *b) {
    return a->first == b->first && text_node_equal(&a->second, &b->second);
}
int size_text_node_pair_compare(const struct size_text_node_pair *a, const struct size_text_node_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : text_node_compare(&a->second, &b->second);
}
struct slot_id_layout_row_ref_pair_list slot_id_layout_row_ref_pair_list_clone(struct slot_id_layout_row_ref_pair_list x) {
    struct slot_id_layout_row_ref_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_layout_row_ref_pair_list_equal(struct slot_id_layout_row_ref_pair_list a, struct slot_id_layout_row_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_layout_row_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_layout_row_ref_pair_list_compare(struct slot_id_layout_row_ref_pair_list a, struct slot_id_layout_row_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_layout_row_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_layout_row_ref_pair slot_id_layout_row_ref_pair_clone(struct slot_id_layout_row_ref_pair x) {
    return x;
}
bool slot_id_layout_row_ref_pair_equal(struct slot_id_layout_row_ref_pair a, struct slot_id_layout_row_ref_pair b) {
    return slot_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && layout_row_equal(a.second, b.second)));
}
int slot_id_layout_row_ref_pair_compare(struct slot_id_layout_row_ref_pair a, struct slot_id_layout_row_ref_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : layout_row_compare(a.second, b.second));
}
struct layout_row_option layout_row_option_clone(struct layout_row_option x) {
    struct layout_row_option copy = x;
    if (copy.some) copy.value = layout_row_clone(&copy.value);
    return copy;
}
bool layout_row_option_equal(struct layout_row_option a, struct layout_row_option b) {
    return a.some == b.some && (!a.some || layout_row_equal(&a.value, &b.value));
}
int layout_row_option_compare(struct layout_row_option a, struct layout_row_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_row_compare(&a.value, &b.value);
}
struct scene_delta_text_properties_properties_pair_option scene_delta_text_properties_properties_pair_option_clone(struct scene_delta_text_properties_properties_pair_option x) {
    struct scene_delta_text_properties_properties_pair_option copy = x;
    if (copy.some) copy.value = scene_delta_text_properties_properties_pair_clone(&copy.value);
    return copy;
}
bool scene_delta_text_properties_properties_pair_option_equal(struct scene_delta_text_properties_properties_pair_option a, struct scene_delta_text_properties_properties_pair_option b) {
    return a.some == b.some && (!a.some || scene_delta_text_properties_properties_pair_equal(&a.value, &b.value));
}
int scene_delta_text_properties_properties_pair_option_compare(struct scene_delta_text_properties_properties_pair_option a, struct scene_delta_text_properties_properties_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_text_properties_properties_pair_compare(&a.value, &b.value);
}
struct property_write_ref_list property_write_ref_list_clone(struct property_write_ref_list x) {
    struct property_write_ref_list copy = COPY(x);
    return copy;
}
bool property_write_ref_list_equal(struct property_write_ref_list a, struct property_write_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && property_write_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int property_write_ref_list_compare(struct property_write_ref_list a, struct property_write_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : property_write_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct properties_field_option_option_x256 properties_field_option_option_x256_clone(const struct properties_field_option_option_x256 *x) {
    return *x;
}
bool properties_field_option_option_x256_equal(const struct properties_field_option_option_x256 *a, const struct properties_field_option_option_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(properties_field_option_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int properties_field_option_option_x256_compare(const struct properties_field_option_option_x256 *a, const struct properties_field_option_option_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = properties_field_option_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_node_option text_node_option_clone(struct text_node_option x) {
    struct text_node_option copy = x;
    if (copy.some) copy.value = text_node_clone(&copy.value);
    return copy;
}
bool text_node_option_equal(struct text_node_option a, struct text_node_option b) {
    return a.some == b.some && (!a.some || text_node_equal(&a.value, &b.value));
}
int text_node_option_compare(struct text_node_option a, struct text_node_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_node_compare(&a.value, &b.value);
}
struct text_query_option text_query_option_clone(struct text_query_option x) {
    return x;
}
bool text_query_option_equal(struct text_query_option a, struct text_query_option b) {
    return a.some == b.some && (!a.some || text_query_equal(&a.value, &b.value));
}
int text_query_option_compare(struct text_query_option a, struct text_query_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_query_compare(&a.value, &b.value);
}
struct text_node_slot_id_list_pair_core_fault_result_list text_node_slot_id_list_pair_core_fault_result_list_clone(struct text_node_slot_id_list_pair_core_fault_result_list x) {
    struct text_node_slot_id_list_pair_core_fault_result_list copy = COPY(x);
    EACH (item, copy) *item = text_node_slot_id_list_pair_core_fault_result_clone(item);
    return copy;
}
bool text_node_slot_id_list_pair_core_fault_result_list_equal(struct text_node_slot_id_list_pair_core_fault_result_list a, struct text_node_slot_id_list_pair_core_fault_result_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_node_slot_id_list_pair_core_fault_result_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int text_node_slot_id_list_pair_core_fault_result_list_compare(struct text_node_slot_id_list_pair_core_fault_result_list a, struct text_node_slot_id_list_pair_core_fault_result_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_node_slot_id_list_pair_core_fault_result_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_node_slot_id_list_pair text_node_slot_id_list_pair_clone(const struct text_node_slot_id_list_pair *x) {
    struct text_node_slot_id_list_pair copy = *x;
    copy.first = text_node_clone(&copy.first);
    copy.second = slot_id_list_clone(copy.second);
    return copy;
}
bool text_node_slot_id_list_pair_equal(const struct text_node_slot_id_list_pair *a, const struct text_node_slot_id_list_pair *b) {
    return text_node_equal(&a->first, &b->first) && slot_id_list_equal(a->second, b->second);
}
int text_node_slot_id_list_pair_compare(const struct text_node_slot_id_list_pair *a, const struct text_node_slot_id_list_pair *b) {
    int order = text_node_compare(&a->first, &b->first);
    return order ? order : slot_id_list_compare(a->second, b->second);
}
struct text_node_slot_id_list_pair_core_fault_result text_node_slot_id_list_pair_core_fault_result_clone(const struct text_node_slot_id_list_pair_core_fault_result *x) {
    struct text_node_slot_id_list_pair_core_fault_result copy = *x;
    if (copy.ok) copy.value = text_node_slot_id_list_pair_clone(&copy.value);
    return copy;
}
bool text_node_slot_id_list_pair_core_fault_result_equal(const struct text_node_slot_id_list_pair_core_fault_result *a, const struct text_node_slot_id_list_pair_core_fault_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? text_node_slot_id_list_pair_equal(&a->value, &b->value) : core_fault_equal(a->error, b->error);
}
int text_node_slot_id_list_pair_core_fault_result_compare(const struct text_node_slot_id_list_pair_core_fault_result *a, const struct text_node_slot_id_list_pair_core_fault_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? text_node_slot_id_list_pair_compare(&a->value, &b->value) : core_fault_compare(a->error, b->error);
}
struct host_row_core_fault_result_list host_row_core_fault_result_list_clone(struct host_row_core_fault_result_list x) {
    struct host_row_core_fault_result_list copy = COPY(x);
    EACH (item, copy) *item = host_row_core_fault_result_clone(item);
    return copy;
}
bool host_row_core_fault_result_list_equal(struct host_row_core_fault_result_list a, struct host_row_core_fault_result_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(host_row_core_fault_result_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int host_row_core_fault_result_list_compare(struct host_row_core_fault_result_list a, struct host_row_core_fault_result_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = host_row_core_fault_result_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_row_core_fault_result host_row_core_fault_result_clone(const struct host_row_core_fault_result *x) {
    struct host_row_core_fault_result copy = *x;
    if (copy.ok) copy.value = host_row_clone(&copy.value);
    return copy;
}
bool host_row_core_fault_result_equal(const struct host_row_core_fault_result *a, const struct host_row_core_fault_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? host_row_equal(&a->value, &b->value) : core_fault_equal(a->error, b->error);
}
int host_row_core_fault_result_compare(const struct host_row_core_fault_result *a, const struct host_row_core_fault_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? host_row_compare(&a->value, &b->value) : core_fault_compare(a->error, b->error);
}
struct slot_id_option_option slot_id_option_option_clone(struct slot_id_option_option x) {
    return x;
}
bool slot_id_option_option_equal(struct slot_id_option_option a, struct slot_id_option_option b) {
    return a.some == b.some && (!a.some || slot_id_option_equal(a.value, b.value));
}
int slot_id_option_option_compare(struct slot_id_option_option a, struct slot_id_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_option_compare(a.value, b.value);
}
struct value_flex_direction_option value_flex_direction_option_clone(struct value_flex_direction_option x) {
    return x;
}
bool value_flex_direction_option_equal(struct value_flex_direction_option a, struct value_flex_direction_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int value_flex_direction_option_compare(struct value_flex_direction_option a, struct value_flex_direction_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scroll_bounds_option scroll_bounds_option_clone(struct scroll_bounds_option x) {
    return x;
}
bool scroll_bounds_option_equal(struct scroll_bounds_option a, struct scroll_bounds_option b) {
    return a.some == b.some && (!a.some || scroll_bounds_equal(&a.value, &b.value));
}
int scroll_bounds_option_compare(struct scroll_bounds_option a, struct scroll_bounds_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_bounds_compare(&a.value, &b.value);
}
struct shared_entry_slice_x16 shared_entry_slice_x16_clone(const struct shared_entry_slice_x16 *x) {
    return *x;
}
bool shared_entry_slice_x16_equal(const struct shared_entry_slice_x16 *a, const struct shared_entry_slice_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_slice_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_slice_x16_compare(const struct shared_entry_slice_x16 *a, const struct shared_entry_slice_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_slice_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_refusal_cause_option_x16 shared_entry_refusal_cause_option_x16_clone(const struct shared_entry_refusal_cause_option_x16 *x) {
    return *x;
}
bool shared_entry_refusal_cause_option_x16_equal(const struct shared_entry_refusal_cause_option_x16 *a, const struct shared_entry_refusal_cause_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_refusal_cause_option_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_refusal_cause_option_x16_compare(const struct shared_entry_refusal_cause_option_x16 *a, const struct shared_entry_refusal_cause_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_refusal_cause_option_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_stored_style_x16 shared_entry_stored_style_x16_clone(const struct shared_entry_stored_style_x16 *x) {
    struct shared_entry_stored_style_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_stored_style_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_stored_style_x16_equal(const struct shared_entry_stored_style_x16 *a, const struct shared_entry_stored_style_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_stored_style_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_stored_style_x16_compare(const struct shared_entry_stored_style_x16 *a, const struct shared_entry_stored_style_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_stored_style_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_storage_arena_x16 shared_entry_storage_arena_x16_clone(const struct shared_entry_storage_arena_x16 *x) {
    struct shared_entry_storage_arena_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_storage_arena_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_storage_arena_x16_equal(const struct shared_entry_storage_arena_x16 *a, const struct shared_entry_storage_arena_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_storage_arena_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_storage_arena_x16_compare(const struct shared_entry_storage_arena_x16 *a, const struct shared_entry_storage_arena_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_storage_arena_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_edit_record_x16 shared_entry_edit_record_x16_clone(const struct shared_entry_edit_record_x16 *x) {
    struct shared_entry_edit_record_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_edit_record_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_edit_record_x16_equal(const struct shared_entry_edit_record_x16 *a, const struct shared_entry_edit_record_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_edit_record_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_edit_record_x16_compare(const struct shared_entry_edit_record_x16 *a, const struct shared_entry_edit_record_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_edit_record_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_scene_delta_page_edit_record_x16 shared_entry_scene_delta_page_edit_record_x16_clone(const struct shared_entry_scene_delta_page_edit_record_x16 *x) {
    struct shared_entry_scene_delta_page_edit_record_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_scene_delta_page_edit_record_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_scene_delta_page_edit_record_x16_equal(const struct shared_entry_scene_delta_page_edit_record_x16 *a, const struct shared_entry_scene_delta_page_edit_record_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_scene_delta_page_edit_record_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_scene_delta_page_edit_record_x16_compare(const struct shared_entry_scene_delta_page_edit_record_x16 *a, const struct shared_entry_scene_delta_page_edit_record_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_scene_delta_page_edit_record_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_scene_delta_page_text_node_x16 shared_entry_scene_delta_page_text_node_x16_clone(const struct shared_entry_scene_delta_page_text_node_x16 *x) {
    struct shared_entry_scene_delta_page_text_node_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_scene_delta_page_text_node_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_scene_delta_page_text_node_x16_equal(const struct shared_entry_scene_delta_page_text_node_x16 *a, const struct shared_entry_scene_delta_page_text_node_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_scene_delta_page_text_node_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_scene_delta_page_text_node_x16_compare(const struct shared_entry_scene_delta_page_text_node_x16 *a, const struct shared_entry_scene_delta_page_text_node_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_scene_delta_page_text_node_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_scene_delta_page_pending_splices_x16 shared_entry_scene_delta_page_pending_splices_x16_clone(const struct shared_entry_scene_delta_page_pending_splices_x16 *x) {
    struct shared_entry_scene_delta_page_pending_splices_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_scene_delta_page_pending_splices_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_scene_delta_page_pending_splices_x16_equal(const struct shared_entry_scene_delta_page_pending_splices_x16 *a, const struct shared_entry_scene_delta_page_pending_splices_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_scene_delta_page_pending_splices_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_scene_delta_page_pending_splices_x16_compare(const struct shared_entry_scene_delta_page_pending_splices_x16 *a, const struct shared_entry_scene_delta_page_pending_splices_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_scene_delta_page_pending_splices_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_text_node_x16 shared_entry_text_node_x16_clone(const struct shared_entry_text_node_x16 *x) {
    struct shared_entry_text_node_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_text_node_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_text_node_x16_equal(const struct shared_entry_text_node_x16 *a, const struct shared_entry_text_node_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_text_node_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_text_node_x16_compare(const struct shared_entry_text_node_x16 *a, const struct shared_entry_text_node_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_text_node_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_dir_x16 shared_entry_dir_x16_clone(const struct shared_entry_dir_x16 *x) {
    struct shared_entry_dir_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_dir_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_dir_x16_equal(const struct shared_entry_dir_x16 *a, const struct shared_entry_dir_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_dir_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_dir_x16_compare(const struct shared_entry_dir_x16 *a, const struct shared_entry_dir_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_dir_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_directed_page_x16 shared_entry_directed_page_x16_clone(const struct shared_entry_directed_page_x16 *x) {
    return *x;
}
bool shared_entry_directed_page_x16_equal(const struct shared_entry_directed_page_x16 *a, const struct shared_entry_directed_page_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_directed_page_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_directed_page_x16_compare(const struct shared_entry_directed_page_x16 *a, const struct shared_entry_directed_page_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_directed_page_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_core_styles_retained_x16 shared_entry_core_styles_retained_x16_clone(const struct shared_entry_core_styles_retained_x16 *x) {
    struct shared_entry_core_styles_retained_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_core_styles_retained_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_core_styles_retained_x16_equal(const struct shared_entry_core_styles_retained_x16 *a, const struct shared_entry_core_styles_retained_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_core_styles_retained_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_core_styles_retained_x16_compare(const struct shared_entry_core_styles_retained_x16 *a, const struct shared_entry_core_styles_retained_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_core_styles_retained_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shared_entry_pending_splices_x16 shared_entry_pending_splices_x16_clone(const struct shared_entry_pending_splices_x16 *x) {
    struct shared_entry_pending_splices_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = shared_entry_pending_splices_clone(&copy.at[i]);
    return copy;
}
bool shared_entry_pending_splices_x16_equal(const struct shared_entry_pending_splices_x16 *a, const struct shared_entry_pending_splices_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shared_entry_pending_splices_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int shared_entry_pending_splices_x16_compare(const struct shared_entry_pending_splices_x16 *a, const struct shared_entry_pending_splices_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shared_entry_pending_splices_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct journal_revision_dedup_stamp_pair journal_revision_dedup_stamp_pair_clone(struct journal_revision_dedup_stamp_pair x) {
    return x;
}
bool journal_revision_dedup_stamp_pair_equal(struct journal_revision_dedup_stamp_pair a, struct journal_revision_dedup_stamp_pair b) {
    return journal_revision_equal(a.first, b.first) && dedup_stamp_equal(a.second, b.second);
}
int journal_revision_dedup_stamp_pair_compare(struct journal_revision_dedup_stamp_pair a, struct journal_revision_dedup_stamp_pair b) {
    int order = journal_revision_compare(a.first, b.first);
    return order ? order : dedup_stamp_compare(a.second, b.second);
}
struct operand_option operand_option_clone(struct operand_option x) {
    return x;
}
bool operand_option_equal(struct operand_option a, struct operand_option b) {
    return a.some == b.some && (!a.some || operand_equal(a.value, b.value));
}
int operand_option_compare(struct operand_option a, struct operand_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return operand_compare(a.value, b.value);
}
struct passed_x32 passed_x32_clone(const struct passed_x32 *x) {
    return *x;
}
bool passed_x32_equal(const struct passed_x32 *a, const struct passed_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(passed_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int passed_x32_compare(const struct passed_x32 *a, const struct passed_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = passed_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slot_id_plan_value_list_pair_list slot_id_plan_value_list_pair_list_clone(struct slot_id_plan_value_list_pair_list x) {
    struct slot_id_plan_value_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_plan_value_list_pair_clone(item);
    return copy;
}
bool slot_id_plan_value_list_pair_list_equal(struct slot_id_plan_value_list_pair_list a, struct slot_id_plan_value_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_plan_value_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_plan_value_list_pair_list_compare(struct slot_id_plan_value_list_pair_list a, struct slot_id_plan_value_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_plan_value_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_plan_value_list_pair slot_id_plan_value_list_pair_clone(const struct slot_id_plan_value_list_pair *x) {
    struct slot_id_plan_value_list_pair copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool slot_id_plan_value_list_pair_equal(const struct slot_id_plan_value_list_pair *a, const struct slot_id_plan_value_list_pair *b) {
    return slot_id_equal(a->first, b->first) && plan_value_list_equal(a->second, b->second);
}
int slot_id_plan_value_list_pair_compare(const struct slot_id_plan_value_list_pair *a, const struct slot_id_plan_value_list_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : plan_value_list_compare(a->second, b->second);
}
struct layout_kind_x37 layout_kind_x37_clone(const struct layout_kind_x37 *x) {
    return *x;
}
bool layout_kind_x37_equal(const struct layout_kind_x37 *a, const struct layout_kind_x37 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int layout_kind_x37_compare(const struct layout_kind_x37 *a, const struct layout_kind_x37 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_kind_option layout_kind_option_clone(struct layout_kind_option x) {
    return x;
}
bool layout_kind_option_equal(struct layout_kind_option a, struct layout_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int layout_kind_option_compare(struct layout_kind_option a, struct layout_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct core_style_ir_input_u16_option_pair core_style_ir_input_u16_option_pair_clone(struct core_style_ir_input_u16_option_pair x) {
    return x;
}
bool core_style_ir_input_u16_option_pair_equal(struct core_style_ir_input_u16_option_pair a, struct core_style_ir_input_u16_option_pair b) {
    return core_style_ir_input_equal(a.first, b.first) && u16_option_equal(a.second, b.second);
}
int core_style_ir_input_u16_option_pair_compare(struct core_style_ir_input_u16_option_pair a, struct core_style_ir_input_u16_option_pair b) {
    int order = core_style_ir_input_compare(a.first, b.first);
    return order ? order : u16_option_compare(a.second, b.second);
}
struct core_style_ir_input_u16_option_pair_option core_style_ir_input_u16_option_pair_option_clone(struct core_style_ir_input_u16_option_pair_option x) {
    return x;
}
bool core_style_ir_input_u16_option_pair_option_equal(struct core_style_ir_input_u16_option_pair_option a, struct core_style_ir_input_u16_option_pair_option b) {
    return a.some == b.some && (!a.some || core_style_ir_input_u16_option_pair_equal(a.value, b.value));
}
int core_style_ir_input_u16_option_pair_option_compare(struct core_style_ir_input_u16_option_pair_option a, struct core_style_ir_input_u16_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_style_ir_input_u16_option_pair_compare(a.value, b.value);
}
struct core_demand_sample_option core_demand_sample_option_clone(struct core_demand_sample_option x) {
    return x;
}
bool core_demand_sample_option_equal(struct core_demand_sample_option a, struct core_demand_sample_option b) {
    return a.some == b.some && (!a.some || core_demand_sample_equal(a.value, b.value));
}
int core_demand_sample_option_compare(struct core_demand_sample_option a, struct core_demand_sample_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_demand_sample_compare(a.value, b.value);
}
struct keyed_scalar_list_list keyed_scalar_list_list_clone(struct keyed_scalar_list_list x) {
    struct keyed_scalar_list_list copy = COPY(x);
    EACH (item, copy) *item = keyed_scalar_list_clone((*item));
    return copy;
}
bool keyed_scalar_list_list_equal(struct keyed_scalar_list_list a, struct keyed_scalar_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyed_scalar_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int keyed_scalar_list_list_compare(struct keyed_scalar_list_list a, struct keyed_scalar_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyed_scalar_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_list_u32_list_pair slot_id_list_u32_list_pair_clone(const struct slot_id_list_u32_list_pair *x) {
    struct slot_id_list_u32_list_pair copy = *x;
    copy.first = slot_id_list_clone(copy.first);
    copy.second = u32_list_clone(copy.second);
    return copy;
}
bool slot_id_list_u32_list_pair_equal(const struct slot_id_list_u32_list_pair *a, const struct slot_id_list_u32_list_pair *b) {
    return slot_id_list_equal(a->first, b->first) && u32_list_equal(a->second, b->second);
}
int slot_id_list_u32_list_pair_compare(const struct slot_id_list_u32_list_pair *a, const struct slot_id_list_u32_list_pair *b) {
    int order = slot_id_list_compare(a->first, b->first);
    return order ? order : u32_list_compare(a->second, b->second);
}
struct slot_id_list_u32_list_pair_option slot_id_list_u32_list_pair_option_clone(struct slot_id_list_u32_list_pair_option x) {
    struct slot_id_list_u32_list_pair_option copy = x;
    if (copy.some) copy.value = slot_id_list_u32_list_pair_clone(&copy.value);
    return copy;
}
bool slot_id_list_u32_list_pair_option_equal(struct slot_id_list_u32_list_pair_option a, struct slot_id_list_u32_list_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_list_u32_list_pair_equal(&a.value, &b.value));
}
int slot_id_list_u32_list_pair_option_compare(struct slot_id_list_u32_list_pair_option a, struct slot_id_list_u32_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_list_u32_list_pair_compare(&a.value, &b.value);
}
struct slot_id_u64_pair slot_id_u64_pair_clone(struct slot_id_u64_pair x) {
    return x;
}
bool slot_id_u64_pair_equal(struct slot_id_u64_pair a, struct slot_id_u64_pair b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second;
}
int slot_id_u64_pair_compare(struct slot_id_u64_pair a, struct slot_id_u64_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct region_position_option region_position_option_clone(struct region_position_option x) {
    return x;
}
bool region_position_option_equal(struct region_position_option a, struct region_position_option b) {
    return a.some == b.some && (!a.some || region_position_equal(a.value, b.value));
}
int region_position_option_compare(struct region_position_option a, struct region_position_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return region_position_compare(a.value, b.value);
}
struct slot_id_i32_x2_pair slot_id_i32_x2_pair_clone(const struct slot_id_i32_x2_pair *x) {
    return *x;
}
bool slot_id_i32_x2_pair_equal(const struct slot_id_i32_x2_pair *a, const struct slot_id_i32_x2_pair *b) {
    return slot_id_equal(a->first, b->first) && i32_x2_equal(&a->second, &b->second);
}
int slot_id_i32_x2_pair_compare(const struct slot_id_i32_x2_pair *a, const struct slot_id_i32_x2_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : i32_x2_compare(&a->second, &b->second);
}
struct refreshed_plan_value_option refreshed_plan_value_option_clone(struct refreshed_plan_value_option x) {
    struct refreshed_plan_value_option copy = x;
    if (copy.some) copy.value = refreshed_plan_value_clone(&copy.value);
    return copy;
}
bool refreshed_plan_value_option_equal(struct refreshed_plan_value_option a, struct refreshed_plan_value_option b) {
    return a.some == b.some && (!a.some || refreshed_plan_value_equal(&a.value, &b.value));
}
int refreshed_plan_value_option_compare(struct refreshed_plan_value_option a, struct refreshed_plan_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return refreshed_plan_value_compare(&a.value, &b.value);
}
struct slice_core_fault_result slice_core_fault_result_clone(const struct slice_core_fault_result *x) {
    return *x;
}
bool slice_core_fault_result_equal(const struct slice_core_fault_result *a, const struct slice_core_fault_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? slice_equal(a->value, b->value) : core_fault_equal(a->error, b->error);
}
int slice_core_fault_result_compare(const struct slice_core_fault_result *a, const struct slice_core_fault_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? slice_compare(a->value, b->value) : core_fault_compare(a->error, b->error);
}
struct slice_core_fault_result_option slice_core_fault_result_option_clone(struct slice_core_fault_result_option x) {
    return x;
}
bool slice_core_fault_result_option_equal(struct slice_core_fault_result_option a, struct slice_core_fault_result_option b) {
    return a.some == b.some && (!a.some || slice_core_fault_result_equal(&a.value, &b.value));
}
int slice_core_fault_result_option_compare(struct slice_core_fault_result_option a, struct slice_core_fault_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_core_fault_result_compare(&a.value, &b.value);
}
struct segment_rect_list segment_rect_list_clone(struct segment_rect_list x) {
    struct segment_rect_list copy = COPY(x);
    return copy;
}
bool segment_rect_list_equal(struct segment_rect_list a, struct segment_rect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(segment_rect_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int segment_rect_list_compare(struct segment_rect_list a, struct segment_rect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = segment_rect_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct segment_rect_option segment_rect_option_clone(struct segment_rect_option x) {
    return x;
}
bool segment_rect_option_equal(struct segment_rect_option a, struct segment_rect_option b) {
    return a.some == b.some && (!a.some || segment_rect_equal(a.value, b.value));
}
int segment_rect_option_compare(struct segment_rect_option a, struct segment_rect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return segment_rect_compare(a.value, b.value);
}
struct inline_style_option inline_style_option_clone(struct inline_style_option x) {
    struct inline_style_option copy = x;
    if (copy.some) copy.value = inline_style_clone(&copy.value);
    return copy;
}
bool inline_style_option_equal(struct inline_style_option a, struct inline_style_option b) {
    return a.some == b.some && (!a.some || inline_style_equal(&a.value, &b.value));
}
int inline_style_option_compare(struct inline_style_option a, struct inline_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_style_compare(&a.value, &b.value);
}
struct layout_output_extended_option_pair layout_output_extended_option_pair_clone(const struct layout_output_extended_option_pair *x) {
    return *x;
}
bool layout_output_extended_option_pair_equal(const struct layout_output_extended_option_pair *a, const struct layout_output_extended_option_pair *b) {
    return layout_output_equal(&a->first, &b->first) && extended_option_equal(a->second, b->second);
}
int layout_output_extended_option_pair_compare(const struct layout_output_extended_option_pair *a, const struct layout_output_extended_option_pair *b) {
    int order = layout_output_compare(&a->first, &b->first);
    return order ? order : extended_option_compare(a->second, b->second);
}
struct layout_output_extended_option_pair_option layout_output_extended_option_pair_option_clone(struct layout_output_extended_option_pair_option x) {
    return x;
}
bool layout_output_extended_option_pair_option_equal(struct layout_output_extended_option_pair_option a, struct layout_output_extended_option_pair_option b) {
    return a.some == b.some && (!a.some || layout_output_extended_option_pair_equal(&a.value, &b.value));
}
int layout_output_extended_option_pair_option_compare(struct layout_output_extended_option_pair_option a, struct layout_output_extended_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_output_extended_option_pair_compare(&a.value, &b.value);
}
struct slot_freezer slot_freezer_clone(struct slot_freezer x) {
    return x;
}
bool slot_freezer_equal(struct slot_freezer a, struct slot_freezer b) {
    return a.call == b.call;
}
int slot_freezer_compare(struct slot_freezer a, struct slot_freezer b) {
    return 0;
}
struct bool_value_style_value_pair bool_value_style_value_pair_clone(struct bool_value_style_value_pair x) {
    return x;
}
bool bool_value_style_value_pair_equal(struct bool_value_style_value_pair a, struct bool_value_style_value_pair b) {
    return a.first == b.first && value_style_value_equal(a.second, b.second);
}
int bool_value_style_value_pair_compare(struct bool_value_style_value_pair a, struct bool_value_style_value_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : value_style_value_compare(a.second, b.second);
}
struct core_schedule_place_list core_schedule_place_list_clone(struct core_schedule_place_list x) {
    struct core_schedule_place_list copy = COPY(x);
    return copy;
}
bool core_schedule_place_list_equal(struct core_schedule_place_list a, struct core_schedule_place_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_schedule_place_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_schedule_place_list_compare(struct core_schedule_place_list a, struct core_schedule_place_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_schedule_place_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_layout_row_pair_option_option u32_layout_row_pair_option_option_clone(struct u32_layout_row_pair_option_option x) {
    struct u32_layout_row_pair_option_option copy = x;
    if (copy.some) copy.value = u32_layout_row_pair_option_clone(copy.value);
    return copy;
}
bool u32_layout_row_pair_option_option_equal(struct u32_layout_row_pair_option_option a, struct u32_layout_row_pair_option_option b) {
    return a.some == b.some && (!a.some || u32_layout_row_pair_option_equal(a.value, b.value));
}
int u32_layout_row_pair_option_option_compare(struct u32_layout_row_pair_option_option a, struct u32_layout_row_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_layout_row_pair_option_compare(a.value, b.value);
}
struct u32_scene_delta_text_properties_properties_pair_pair_option_option u32_scene_delta_text_properties_properties_pair_pair_option_option_clone(struct u32_scene_delta_text_properties_properties_pair_pair_option_option x) {
    struct u32_scene_delta_text_properties_properties_pair_pair_option_option copy = x;
    if (copy.some) copy.value = u32_scene_delta_text_properties_properties_pair_pair_option_clone(copy.value);
    return copy;
}
bool u32_scene_delta_text_properties_properties_pair_pair_option_option_equal(struct u32_scene_delta_text_properties_properties_pair_pair_option_option a, struct u32_scene_delta_text_properties_properties_pair_pair_option_option b) {
    return a.some == b.some && (!a.some || u32_scene_delta_text_properties_properties_pair_pair_option_equal(a.value, b.value));
}
int u32_scene_delta_text_properties_properties_pair_pair_option_option_compare(struct u32_scene_delta_text_properties_properties_pair_pair_option_option a, struct u32_scene_delta_text_properties_properties_pair_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_scene_delta_text_properties_properties_pair_pair_option_compare(a.value, b.value);
}
struct touch_stamp_option touch_stamp_option_clone(struct touch_stamp_option x) {
    return x;
}
bool touch_stamp_option_equal(struct touch_stamp_option a, struct touch_stamp_option b) {
    return a.some == b.some && (!a.some || touch_stamp_equal(a.value, b.value));
}
int touch_stamp_option_compare(struct touch_stamp_option a, struct touch_stamp_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return touch_stamp_compare(a.value, b.value);
}
struct meta_option meta_option_clone(struct meta_option x) {
    return x;
}
bool meta_option_equal(struct meta_option a, struct meta_option b) {
    return a.some == b.some && (!a.some || meta_equal(a.value, b.value));
}
int meta_option_compare(struct meta_option a, struct meta_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return meta_compare(a.value, b.value);
}
struct u32_u32_layout_row_pair_option_pair_list u32_u32_layout_row_pair_option_pair_list_clone(struct u32_u32_layout_row_pair_option_pair_list x) {
    struct u32_u32_layout_row_pair_option_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_u32_layout_row_pair_option_pair_clone(item);
    return copy;
}
bool u32_u32_layout_row_pair_option_pair_list_equal(struct u32_u32_layout_row_pair_option_pair_list a, struct u32_u32_layout_row_pair_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_layout_row_pair_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_u32_layout_row_pair_option_pair_list_compare(struct u32_u32_layout_row_pair_option_pair_list a, struct u32_u32_layout_row_pair_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_layout_row_pair_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_layout_row_pair_option_pair u32_u32_layout_row_pair_option_pair_clone(const struct u32_u32_layout_row_pair_option_pair *x) {
    struct u32_u32_layout_row_pair_option_pair copy = *x;
    copy.second = u32_layout_row_pair_option_clone(copy.second);
    return copy;
}
bool u32_u32_layout_row_pair_option_pair_equal(const struct u32_u32_layout_row_pair_option_pair *a, const struct u32_u32_layout_row_pair_option_pair *b) {
    return a->first == b->first && u32_layout_row_pair_option_equal(a->second, b->second);
}
int u32_u32_layout_row_pair_option_pair_compare(const struct u32_u32_layout_row_pair_option_pair *a, const struct u32_u32_layout_row_pair_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_layout_row_pair_option_compare(a->second, b->second);
}
struct font_column_option font_column_option_clone(struct font_column_option x) {
    return x;
}
bool font_column_option_equal(struct font_column_option a, struct font_column_option b) {
    return a.some == b.some && (!a.some || font_column_equal(a.value, b.value));
}
int font_column_option_compare(struct font_column_option a, struct font_column_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_column_compare(a.value, b.value);
}
struct slot_id_u32_pair_option slot_id_u32_pair_option_clone(struct slot_id_u32_pair_option x) {
    return x;
}
bool slot_id_u32_pair_option_equal(struct slot_id_u32_pair_option a, struct slot_id_u32_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_u32_pair_equal(a.value, b.value));
}
int slot_id_u32_pair_option_compare(struct slot_id_u32_pair_option a, struct slot_id_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_u32_pair_compare(a.value, b.value);
}
struct layout_refusal_key_option layout_refusal_key_option_clone(struct layout_refusal_key_option x) {
    return x;
}
bool layout_refusal_key_option_equal(struct layout_refusal_key_option a, struct layout_refusal_key_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int layout_refusal_key_option_compare(struct layout_refusal_key_option a, struct layout_refusal_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct layout_refusal_key_slice_pair_list layout_refusal_key_slice_pair_list_clone(struct layout_refusal_key_slice_pair_list x) {
    struct layout_refusal_key_slice_pair_list copy = COPY(x);
    return copy;
}
bool layout_refusal_key_slice_pair_list_equal(struct layout_refusal_key_slice_pair_list a, struct layout_refusal_key_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_refusal_key_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int layout_refusal_key_slice_pair_list_compare(struct layout_refusal_key_slice_pair_list a, struct layout_refusal_key_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_refusal_key_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_refusal_key_slice_pair layout_refusal_key_slice_pair_clone(struct layout_refusal_key_slice_pair x) {
    return x;
}
bool layout_refusal_key_slice_pair_equal(struct layout_refusal_key_slice_pair a, struct layout_refusal_key_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int layout_refusal_key_slice_pair_compare(struct layout_refusal_key_slice_pair a, struct layout_refusal_key_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct order_tree_path_option order_tree_path_option_clone(struct order_tree_path_option x) {
    return x;
}
bool order_tree_path_option_equal(struct order_tree_path_option a, struct order_tree_path_option b) {
    return a.some == b.some && (!a.some || order_tree_path_equal(&a.value, &b.value));
}
int order_tree_path_option_compare(struct order_tree_path_option a, struct order_tree_path_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return order_tree_path_compare(&a.value, &b.value);
}
struct u32_order_tree_counts_pair u32_order_tree_counts_pair_clone(struct u32_order_tree_counts_pair x) {
    return x;
}
bool u32_order_tree_counts_pair_equal(struct u32_order_tree_counts_pair a, struct u32_order_tree_counts_pair b) {
    return a.first == b.first && order_tree_counts_equal(a.second, b.second);
}
int u32_order_tree_counts_pair_compare(struct u32_order_tree_counts_pair a, struct u32_order_tree_counts_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : order_tree_counts_compare(a.second, b.second);
}
struct stored_edit_bool_bool_text_node_shared_tuple stored_edit_bool_bool_text_node_shared_tuple_clone(const struct stored_edit_bool_bool_text_node_shared_tuple *x) {
    struct stored_edit_bool_bool_text_node_shared_tuple copy = *x;
    copy.first = stored_edit_clone(&copy.first);
    copy.fourth = SHARE(copy.fourth);
    return copy;
}
bool stored_edit_bool_bool_text_node_shared_tuple_equal(const struct stored_edit_bool_bool_text_node_shared_tuple *a, const struct stored_edit_bool_bool_text_node_shared_tuple *b) {
    return stored_edit_equal(&a->first, &b->first) && a->second == b->second && a->third == b->third && (a->fourth == b->fourth || (a->fourth && b->fourth && text_node_equal(a->fourth, b->fourth)));
}
int stored_edit_bool_bool_text_node_shared_tuple_compare(const struct stored_edit_bool_bool_text_node_shared_tuple *a, const struct stored_edit_bool_bool_text_node_shared_tuple *b) {
    int order = stored_edit_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : (!a->fourth || !b->fourth ? !!a->fourth - !!b->fourth : text_node_compare(a->fourth, b->fourth));
}
struct stored_edit_bool_bool_text_node_shared_tuple_option stored_edit_bool_bool_text_node_shared_tuple_option_clone(struct stored_edit_bool_bool_text_node_shared_tuple_option x) {
    struct stored_edit_bool_bool_text_node_shared_tuple_option copy = x;
    if (copy.some) copy.value = stored_edit_bool_bool_text_node_shared_tuple_clone(&copy.value);
    return copy;
}
bool stored_edit_bool_bool_text_node_shared_tuple_option_equal(struct stored_edit_bool_bool_text_node_shared_tuple_option a, struct stored_edit_bool_bool_text_node_shared_tuple_option b) {
    return a.some == b.some && (!a.some || stored_edit_bool_bool_text_node_shared_tuple_equal(&a.value, &b.value));
}
int stored_edit_bool_bool_text_node_shared_tuple_option_compare(struct stored_edit_bool_bool_text_node_shared_tuple_option a, struct stored_edit_bool_bool_text_node_shared_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stored_edit_bool_bool_text_node_shared_tuple_compare(&a.value, &b.value);
}
struct binding_use_list binding_use_list_clone(struct binding_use_list x) {
    struct binding_use_list copy = COPY(x);
    return copy;
}
bool binding_use_list_equal(struct binding_use_list a, struct binding_use_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(binding_use_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int binding_use_list_compare(struct binding_use_list a, struct binding_use_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = binding_use_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct image_fields_option image_fields_option_clone(struct image_fields_option x) {
    return x;
}
bool image_fields_option_equal(struct image_fields_option a, struct image_fields_option b) {
    return a.some == b.some && (!a.some || image_fields_equal(&a.value, &b.value));
}
int image_fields_option_compare(struct image_fields_option a, struct image_fields_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return image_fields_compare(&a.value, &b.value);
}
struct style_prop_id_x4 style_prop_id_x4_clone(const struct style_prop_id_x4 *x) {
    return *x;
}
bool style_prop_id_x4_equal(const struct style_prop_id_x4 *a, const struct style_prop_id_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_prop_id_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int style_prop_id_x4_compare(const struct style_prop_id_x4 *a, const struct style_prop_id_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_prop_id_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scene_delta_moved_option scene_delta_moved_option_clone(struct scene_delta_moved_option x) {
    return x;
}
bool scene_delta_moved_option_equal(struct scene_delta_moved_option a, struct scene_delta_moved_option b) {
    return a.some == b.some && (!a.some || scene_delta_moved_equal(a.value, b.value));
}
int scene_delta_moved_option_compare(struct scene_delta_moved_option a, struct scene_delta_moved_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_moved_compare(a.value, b.value);
}
struct scene_delta_text_ref_option scene_delta_text_ref_option_clone(struct scene_delta_text_ref_option x) {
    return x;
}
bool scene_delta_text_ref_option_equal(struct scene_delta_text_ref_option a, struct scene_delta_text_ref_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && scene_delta_text_equal(a.value, b.value))));
}
int scene_delta_text_ref_option_compare(struct scene_delta_text_ref_option a, struct scene_delta_text_ref_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : scene_delta_text_compare(a.value, b.value));
}
struct slice_option_u32_local_plan_value_shared_pair_list_option_pair slice_option_u32_local_plan_value_shared_pair_list_option_pair_clone(const struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *x) {
    struct slice_option_u32_local_plan_value_shared_pair_list_option_pair copy = *x;
    copy.second = u32_local_plan_value_shared_pair_list_option_clone(copy.second);
    return copy;
}
bool slice_option_u32_local_plan_value_shared_pair_list_option_pair_equal(const struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *a, const struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *b) {
    return slice_option_equal(a->first, b->first) && u32_local_plan_value_shared_pair_list_option_equal(a->second, b->second);
}
int slice_option_u32_local_plan_value_shared_pair_list_option_pair_compare(const struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *a, const struct slice_option_u32_local_plan_value_shared_pair_list_option_pair *b) {
    int order = slice_option_compare(a->first, b->first);
    return order ? order : u32_local_plan_value_shared_pair_list_option_compare(a->second, b->second);
}
struct slice_u32_instances_context_plan_value_triple_list slice_u32_instances_context_plan_value_triple_list_clone(struct slice_u32_instances_context_plan_value_triple_list x) {
    struct slice_u32_instances_context_plan_value_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_u32_instances_context_plan_value_triple_clone(item);
    return copy;
}
bool slice_u32_instances_context_plan_value_triple_list_equal(struct slice_u32_instances_context_plan_value_triple_list a, struct slice_u32_instances_context_plan_value_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u32_instances_context_plan_value_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_u32_instances_context_plan_value_triple_list_compare(struct slice_u32_instances_context_plan_value_triple_list a, struct slice_u32_instances_context_plan_value_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u32_instances_context_plan_value_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_instances_context_plan_value_triple slice_u32_instances_context_plan_value_triple_clone(const struct slice_u32_instances_context_plan_value_triple *x) {
    struct slice_u32_instances_context_plan_value_triple copy = *x;
    copy.third = instances_context_plan_value_clone(&copy.third);
    return copy;
}
bool slice_u32_instances_context_plan_value_triple_equal(const struct slice_u32_instances_context_plan_value_triple *a, const struct slice_u32_instances_context_plan_value_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && instances_context_plan_value_equal(&a->third, &b->third);
}
int slice_u32_instances_context_plan_value_triple_compare(const struct slice_u32_instances_context_plan_value_triple *a, const struct slice_u32_instances_context_plan_value_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : instances_context_plan_value_compare(&a->third, &b->third);
}
struct plan_value_ref_instances_context_plan_value_pair_list plan_value_ref_instances_context_plan_value_pair_list_clone(struct plan_value_ref_instances_context_plan_value_pair_list x) {
    struct plan_value_ref_instances_context_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = plan_value_ref_instances_context_plan_value_pair_clone(item);
    return copy;
}
bool plan_value_ref_instances_context_plan_value_pair_list_equal(struct plan_value_ref_instances_context_plan_value_pair_list a, struct plan_value_ref_instances_context_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_value_ref_instances_context_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plan_value_ref_instances_context_plan_value_pair_list_compare(struct plan_value_ref_instances_context_plan_value_pair_list a, struct plan_value_ref_instances_context_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_value_ref_instances_context_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_value_ref_instances_context_plan_value_pair plan_value_ref_instances_context_plan_value_pair_clone(const struct plan_value_ref_instances_context_plan_value_pair *x) {
    struct plan_value_ref_instances_context_plan_value_pair copy = *x;
    copy.second = instances_context_plan_value_clone(&copy.second);
    return copy;
}
bool plan_value_ref_instances_context_plan_value_pair_equal(const struct plan_value_ref_instances_context_plan_value_pair *a, const struct plan_value_ref_instances_context_plan_value_pair *b) {
    return (a->first == b->first || (a->first && b->first && plan_value_equal(a->first, b->first))) && instances_context_plan_value_equal(&a->second, &b->second);
}
int plan_value_ref_instances_context_plan_value_pair_compare(const struct plan_value_ref_instances_context_plan_value_pair *a, const struct plan_value_ref_instances_context_plan_value_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : plan_value_compare(a->first, b->first));
    return order ? order : instances_context_plan_value_compare(&a->second, &b->second);
}
struct instances_context_plan_value_option instances_context_plan_value_option_clone(struct instances_context_plan_value_option x) {
    struct instances_context_plan_value_option copy = x;
    if (copy.some) copy.value = instances_context_plan_value_clone(&copy.value);
    return copy;
}
bool instances_context_plan_value_option_equal(struct instances_context_plan_value_option a, struct instances_context_plan_value_option b) {
    return a.some == b.some && (!a.some || instances_context_plan_value_equal(&a.value, &b.value));
}
int instances_context_plan_value_option_compare(struct instances_context_plan_value_option a, struct instances_context_plan_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return instances_context_plan_value_compare(&a.value, &b.value);
}
struct u32_instances_context_plan_value_pair u32_instances_context_plan_value_pair_clone(const struct u32_instances_context_plan_value_pair *x) {
    struct u32_instances_context_plan_value_pair copy = *x;
    copy.second = instances_context_plan_value_clone(&copy.second);
    return copy;
}
bool u32_instances_context_plan_value_pair_equal(const struct u32_instances_context_plan_value_pair *a, const struct u32_instances_context_plan_value_pair *b) {
    return a->first == b->first && instances_context_plan_value_equal(&a->second, &b->second);
}
int u32_instances_context_plan_value_pair_compare(const struct u32_instances_context_plan_value_pair *a, const struct u32_instances_context_plan_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : instances_context_plan_value_compare(&a->second, &b->second);
}
struct slot_id_f64_f64_pair_map slot_id_f64_f64_pair_map_clone(struct slot_id_f64_f64_pair_map x) {
    struct slot_id_f64_f64_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_f64_f64_pair_map_equal(struct slot_id_f64_f64_pair_map a, struct slot_id_f64_f64_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && f64_f64_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_f64_f64_pair_map_compare(struct slot_id_f64_f64_pair_map a, struct slot_id_f64_f64_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f64_f64_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_option_slot_id_option_pair slot_id_option_slot_id_option_pair_clone(struct slot_id_option_slot_id_option_pair x) {
    return x;
}
bool slot_id_option_slot_id_option_pair_equal(struct slot_id_option_slot_id_option_pair a, struct slot_id_option_slot_id_option_pair b) {
    return slot_id_option_equal(a.first, b.first) && slot_id_option_equal(a.second, b.second);
}
int slot_id_option_slot_id_option_pair_compare(struct slot_id_option_slot_id_option_pair a, struct slot_id_option_slot_id_option_pair b) {
    int order = slot_id_option_compare(a.first, b.first);
    return order ? order : slot_id_option_compare(a.second, b.second);
}
struct slot_id_option_slot_id_option_pair_option slot_id_option_slot_id_option_pair_option_clone(struct slot_id_option_slot_id_option_pair_option x) {
    return x;
}
bool slot_id_option_slot_id_option_pair_option_equal(struct slot_id_option_slot_id_option_pair_option a, struct slot_id_option_slot_id_option_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_option_slot_id_option_pair_equal(a.value, b.value));
}
int slot_id_option_slot_id_option_pair_option_compare(struct slot_id_option_slot_id_option_pair_option a, struct slot_id_option_slot_id_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_option_slot_id_option_pair_compare(a.value, b.value);
}
struct properties_properties_option properties_properties_option_clone(struct properties_properties_option x) {
    struct properties_properties_option copy = x;
    if (copy.some) copy.value = properties_properties_clone(&copy.value);
    return copy;
}
bool properties_properties_option_equal(struct properties_properties_option a, struct properties_properties_option b) {
    return a.some == b.some && (!a.some || properties_properties_equal(&a.value, &b.value));
}
int properties_properties_option_compare(struct properties_properties_option a, struct properties_properties_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return properties_properties_compare(&a.value, &b.value);
}
struct field_run_option field_run_option_clone(struct field_run_option x) {
    return x;
}
bool field_run_option_equal(struct field_run_option a, struct field_run_option b) {
    return a.some == b.some && (!a.some || field_run_equal(a.value, b.value));
}
int field_run_option_compare(struct field_run_option a, struct field_run_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return field_run_compare(a.value, b.value);
}
struct scroll_port_option scroll_port_option_clone(struct scroll_port_option x) {
    return x;
}
bool scroll_port_option_equal(struct scroll_port_option a, struct scroll_port_option b) {
    return a.some == b.some && (!a.some || scroll_port_equal(&a.value, &b.value));
}
int scroll_port_option_compare(struct scroll_port_option a, struct scroll_port_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_port_compare(&a.value, &b.value);
}
struct layout_seam_rect_slot_id_option_pair layout_seam_rect_slot_id_option_pair_clone(struct layout_seam_rect_slot_id_option_pair x) {
    return x;
}
bool layout_seam_rect_slot_id_option_pair_equal(struct layout_seam_rect_slot_id_option_pair a, struct layout_seam_rect_slot_id_option_pair b) {
    return layout_seam_rect_equal(a.first, b.first) && slot_id_option_equal(a.second, b.second);
}
int layout_seam_rect_slot_id_option_pair_compare(struct layout_seam_rect_slot_id_option_pair a, struct layout_seam_rect_slot_id_option_pair b) {
    int order = layout_seam_rect_compare(a.first, b.first);
    return order ? order : slot_id_option_compare(a.second, b.second);
}
struct layout_seam_rect_slot_id_option_pair_option layout_seam_rect_slot_id_option_pair_option_clone(struct layout_seam_rect_slot_id_option_pair_option x) {
    return x;
}
bool layout_seam_rect_slot_id_option_pair_option_equal(struct layout_seam_rect_slot_id_option_pair_option a, struct layout_seam_rect_slot_id_option_pair_option b) {
    return a.some == b.some && (!a.some || layout_seam_rect_slot_id_option_pair_equal(a.value, b.value));
}
int layout_seam_rect_slot_id_option_pair_option_compare(struct layout_seam_rect_slot_id_option_pair_option a, struct layout_seam_rect_slot_id_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_seam_rect_slot_id_option_pair_compare(a.value, b.value);
}
struct splice_edit_x1 splice_edit_x1_clone(const struct splice_edit_x1 *x) {
    struct splice_edit_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = splice_edit_clone(&copy.at[i]);
    return copy;
}
bool splice_edit_x1_equal(const struct splice_edit_x1 *a, const struct splice_edit_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(splice_edit_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int splice_edit_x1_compare(const struct splice_edit_x1 *a, const struct splice_edit_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = splice_edit_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct splice_edit_x2 splice_edit_x2_clone(const struct splice_edit_x2 *x) {
    struct splice_edit_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = splice_edit_clone(&copy.at[i]);
    return copy;
}
bool splice_edit_x2_equal(const struct splice_edit_x2 *a, const struct splice_edit_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(splice_edit_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int splice_edit_x2_compare(const struct splice_edit_x2 *a, const struct splice_edit_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = splice_edit_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct schedule_group_option schedule_group_option_clone(struct schedule_group_option x) {
    return x;
}
bool schedule_group_option_equal(struct schedule_group_option a, struct schedule_group_option b) {
    return a.some == b.some && (!a.some || schedule_group_equal(a.value, b.value));
}
int schedule_group_option_compare(struct schedule_group_option a, struct schedule_group_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return schedule_group_compare(a.value, b.value);
}
struct size_ordered_ordered_slice_unit_ref_pair size_ordered_ordered_slice_unit_ref_pair_clone(struct size_ordered_ordered_slice_unit_ref_pair x) {
    return x;
}
bool size_ordered_ordered_slice_unit_ref_pair_equal(struct size_ordered_ordered_slice_unit_ref_pair a, struct size_ordered_ordered_slice_unit_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && ordered_ordered_slice_unit_equal(a.second, b.second)));
}
int size_ordered_ordered_slice_unit_ref_pair_compare(struct size_ordered_ordered_slice_unit_ref_pair a, struct size_ordered_ordered_slice_unit_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : ordered_ordered_slice_unit_compare(a.second, b.second));
}
struct size_ordered_ordered_slice_unit_ref_pair_option size_ordered_ordered_slice_unit_ref_pair_option_clone(struct size_ordered_ordered_slice_unit_ref_pair_option x) {
    return x;
}
bool size_ordered_ordered_slice_unit_ref_pair_option_equal(struct size_ordered_ordered_slice_unit_ref_pair_option a, struct size_ordered_ordered_slice_unit_ref_pair_option b) {
    return a.some == b.some && (!a.some || size_ordered_ordered_slice_unit_ref_pair_equal(a.value, b.value));
}
int size_ordered_ordered_slice_unit_ref_pair_option_compare(struct size_ordered_ordered_slice_unit_ref_pair_option a, struct size_ordered_ordered_slice_unit_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_ordered_ordered_slice_unit_ref_pair_compare(a.value, b.value);
}
struct slice_instances_frame_plan_value_shared_pair slice_instances_frame_plan_value_shared_pair_clone(struct slice_instances_frame_plan_value_shared_pair x) {
    struct slice_instances_frame_plan_value_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool slice_instances_frame_plan_value_shared_pair_equal(struct slice_instances_frame_plan_value_shared_pair a, struct slice_instances_frame_plan_value_shared_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && instances_frame_plan_value_equal(a.second, b.second)));
}
int slice_instances_frame_plan_value_shared_pair_compare(struct slice_instances_frame_plan_value_shared_pair a, struct slice_instances_frame_plan_value_shared_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : instances_frame_plan_value_compare(a.second, b.second));
}
struct slice_instances_frame_plan_value_shared_pair_option slice_instances_frame_plan_value_shared_pair_option_clone(struct slice_instances_frame_plan_value_shared_pair_option x) {
    struct slice_instances_frame_plan_value_shared_pair_option copy = x;
    if (copy.some) copy.value = slice_instances_frame_plan_value_shared_pair_clone(copy.value);
    return copy;
}
bool slice_instances_frame_plan_value_shared_pair_option_equal(struct slice_instances_frame_plan_value_shared_pair_option a, struct slice_instances_frame_plan_value_shared_pair_option b) {
    return a.some == b.some && (!a.some || slice_instances_frame_plan_value_shared_pair_equal(a.value, b.value));
}
int slice_instances_frame_plan_value_shared_pair_option_compare(struct slice_instances_frame_plan_value_shared_pair_option a, struct slice_instances_frame_plan_value_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_instances_frame_plan_value_shared_pair_compare(a.value, b.value);
}
struct slice_slot_id_pair_option slice_slot_id_pair_option_clone(struct slice_slot_id_pair_option x) {
    return x;
}
bool slice_slot_id_pair_option_equal(struct slice_slot_id_pair_option a, struct slice_slot_id_pair_option b) {
    return a.some == b.some && (!a.some || slice_slot_id_pair_equal(a.value, b.value));
}
int slice_slot_id_pair_option_compare(struct slice_slot_id_pair_option a, struct slice_slot_id_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slot_id_pair_compare(a.value, b.value);
}
struct slice_u32_instances_context_plan_value_pair_ref_pair slice_u32_instances_context_plan_value_pair_ref_pair_clone(struct slice_u32_instances_context_plan_value_pair_ref_pair x) {
    return x;
}
bool slice_u32_instances_context_plan_value_pair_ref_pair_equal(struct slice_u32_instances_context_plan_value_pair_ref_pair a, struct slice_u32_instances_context_plan_value_pair_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && u32_instances_context_plan_value_pair_equal(a.second, b.second)));
}
int slice_u32_instances_context_plan_value_pair_ref_pair_compare(struct slice_u32_instances_context_plan_value_pair_ref_pair a, struct slice_u32_instances_context_plan_value_pair_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : u32_instances_context_plan_value_pair_compare(a.second, b.second));
}
struct slice_u32_instances_context_plan_value_pair_ref_pair_option slice_u32_instances_context_plan_value_pair_ref_pair_option_clone(struct slice_u32_instances_context_plan_value_pair_ref_pair_option x) {
    return x;
}
bool slice_u32_instances_context_plan_value_pair_ref_pair_option_equal(struct slice_u32_instances_context_plan_value_pair_ref_pair_option a, struct slice_u32_instances_context_plan_value_pair_ref_pair_option b) {
    return a.some == b.some && (!a.some || slice_u32_instances_context_plan_value_pair_ref_pair_equal(a.value, b.value));
}
int slice_u32_instances_context_plan_value_pair_ref_pair_option_compare(struct slice_u32_instances_context_plan_value_pair_ref_pair_option a, struct slice_u32_instances_context_plan_value_pair_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u32_instances_context_plan_value_pair_ref_pair_compare(a.value, b.value);
}
struct size_ordered_ordered_slice_unit_ref_pair_list size_ordered_ordered_slice_unit_ref_pair_list_clone(struct size_ordered_ordered_slice_unit_ref_pair_list x) {
    struct size_ordered_ordered_slice_unit_ref_pair_list copy = COPY(x);
    return copy;
}
bool size_ordered_ordered_slice_unit_ref_pair_list_equal(struct size_ordered_ordered_slice_unit_ref_pair_list a, struct size_ordered_ordered_slice_unit_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_ordered_ordered_slice_unit_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_ordered_ordered_slice_unit_ref_pair_list_compare(struct size_ordered_ordered_slice_unit_ref_pair_list a, struct size_ordered_ordered_slice_unit_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_ordered_ordered_slice_unit_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_instances_frame_plan_value_shared_pair_list slice_instances_frame_plan_value_shared_pair_list_clone(struct slice_instances_frame_plan_value_shared_pair_list x) {
    struct slice_instances_frame_plan_value_shared_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_instances_frame_plan_value_shared_pair_clone((*item));
    return copy;
}
bool slice_instances_frame_plan_value_shared_pair_list_equal(struct slice_instances_frame_plan_value_shared_pair_list a, struct slice_instances_frame_plan_value_shared_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_instances_frame_plan_value_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_instances_frame_plan_value_shared_pair_list_compare(struct slice_instances_frame_plan_value_shared_pair_list a, struct slice_instances_frame_plan_value_shared_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_instances_frame_plan_value_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_x2_constraints_i32_x4_triple i64_x2_constraints_i32_x4_triple_clone(const struct i64_x2_constraints_i32_x4_triple *x) {
    return *x;
}
bool i64_x2_constraints_i32_x4_triple_equal(const struct i64_x2_constraints_i32_x4_triple *a, const struct i64_x2_constraints_i32_x4_triple *b) {
    return i64_x2_equal(&a->first, &b->first) && constraints_equal(a->second, b->second) && i32_x4_equal(&a->third, &b->third);
}
int i64_x2_constraints_i32_x4_triple_compare(const struct i64_x2_constraints_i32_x4_triple *a, const struct i64_x2_constraints_i32_x4_triple *b) {
    int order = i64_x2_compare(&a->first, &b->first);
    if (!order) order = constraints_compare(a->second, b->second);
    return order ? order : i32_x4_compare(&a->third, &b->third);
}
struct owner_block_i64_i64_triple owner_block_i64_i64_triple_clone(const struct owner_block_i64_i64_triple *x) {
    return *x;
}
bool owner_block_i64_i64_triple_equal(const struct owner_block_i64_i64_triple *a, const struct owner_block_i64_i64_triple *b) {
    return owner_block_equal(&a->first, &b->first) && a->second == b->second && a->third == b->third;
}
int owner_block_i64_i64_triple_compare(const struct owner_block_i64_i64_triple *a, const struct owner_block_i64_i64_triple *b) {
    int order = owner_block_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct owner_block_i64_i64_triple_option owner_block_i64_i64_triple_option_clone(struct owner_block_i64_i64_triple_option x) {
    return x;
}
bool owner_block_i64_i64_triple_option_equal(struct owner_block_i64_i64_triple_option a, struct owner_block_i64_i64_triple_option b) {
    return a.some == b.some && (!a.some || owner_block_i64_i64_triple_equal(&a.value, &b.value));
}
int owner_block_i64_i64_triple_option_compare(struct owner_block_i64_i64_triple_option a, struct owner_block_i64_i64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owner_block_i64_i64_triple_compare(&a.value, &b.value);
}
struct pending_change_option pending_change_option_clone(struct pending_change_option x) {
    struct pending_change_option copy = x;
    if (copy.some) copy.value = pending_change_clone(&copy.value);
    return copy;
}
bool pending_change_option_equal(struct pending_change_option a, struct pending_change_option b) {
    return a.some == b.some && (!a.some || pending_change_equal(&a.value, &b.value));
}
int pending_change_option_compare(struct pending_change_option a, struct pending_change_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pending_change_compare(&a.value, &b.value);
}
struct rope_ref_rope_ref_pair rope_ref_rope_ref_pair_clone(struct rope_ref_rope_ref_pair x) {
    return x;
}
bool rope_ref_rope_ref_pair_equal(struct rope_ref_rope_ref_pair a, struct rope_ref_rope_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && rope_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && rope_equal(a.second, b.second)));
}
int rope_ref_rope_ref_pair_compare(struct rope_ref_rope_ref_pair a, struct rope_ref_rope_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : rope_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : rope_compare(a.second, b.second));
}
struct rope_rope_pair rope_rope_pair_clone(const struct rope_rope_pair *x) {
    struct rope_rope_pair copy = *x;
    copy.first = rope_clone(&copy.first);
    copy.second = rope_clone(&copy.second);
    return copy;
}
bool rope_rope_pair_equal(const struct rope_rope_pair *a, const struct rope_rope_pair *b) {
    return rope_equal(&a->first, &b->first) && rope_equal(&a->second, &b->second);
}
int rope_rope_pair_compare(const struct rope_rope_pair *a, const struct rope_rope_pair *b) {
    int order = rope_compare(&a->first, &b->first);
    return order ? order : rope_compare(&a->second, &b->second);
}
struct pending_splices_option pending_splices_option_clone(struct pending_splices_option x) {
    struct pending_splices_option copy = x;
    if (copy.some) copy.value = pending_splices_clone(&copy.value);
    return copy;
}
bool pending_splices_option_equal(struct pending_splices_option a, struct pending_splices_option b) {
    return a.some == b.some && (!a.some || pending_splices_equal(&a.value, &b.value));
}
int pending_splices_option_compare(struct pending_splices_option a, struct pending_splices_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pending_splices_compare(&a.value, &b.value);
}
struct slot_id_option_option_option slot_id_option_option_option_clone(struct slot_id_option_option_option x) {
    return x;
}
bool slot_id_option_option_option_equal(struct slot_id_option_option_option a, struct slot_id_option_option_option b) {
    return a.some == b.some && (!a.some || slot_id_option_option_equal(a.value, b.value));
}
int slot_id_option_option_option_compare(struct slot_id_option_option_option a, struct slot_id_option_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_option_option_compare(a.value, b.value);
}
struct edit_record_option edit_record_option_clone(struct edit_record_option x) {
    struct edit_record_option copy = x;
    if (copy.some) copy.value = edit_record_clone(&copy.value);
    return copy;
}
bool edit_record_option_equal(struct edit_record_option a, struct edit_record_option b) {
    return a.some == b.some && (!a.some || edit_record_equal(&a.value, &b.value));
}
int edit_record_option_compare(struct edit_record_option a, struct edit_record_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return edit_record_compare(&a.value, &b.value);
}
struct instances_frame_plan_value_ref_list instances_frame_plan_value_ref_list_clone(struct instances_frame_plan_value_ref_list x) {
    struct instances_frame_plan_value_ref_list copy = COPY(x);
    return copy;
}
bool instances_frame_plan_value_ref_list_equal(struct instances_frame_plan_value_ref_list a, struct instances_frame_plan_value_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && instances_frame_plan_value_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int instances_frame_plan_value_ref_list_compare(struct instances_frame_plan_value_ref_list a, struct instances_frame_plan_value_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : instances_frame_plan_value_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_local_plan_value_ref_pair slice_local_plan_value_ref_pair_clone(struct slice_local_plan_value_ref_pair x) {
    return x;
}
bool slice_local_plan_value_ref_pair_equal(struct slice_local_plan_value_ref_pair a, struct slice_local_plan_value_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && local_plan_value_equal(a.second, b.second)));
}
int slice_local_plan_value_ref_pair_compare(struct slice_local_plan_value_ref_pair a, struct slice_local_plan_value_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : local_plan_value_compare(a.second, b.second));
}
struct slice_local_plan_value_ref_pair_option slice_local_plan_value_ref_pair_option_clone(struct slice_local_plan_value_ref_pair_option x) {
    return x;
}
bool slice_local_plan_value_ref_pair_option_equal(struct slice_local_plan_value_ref_pair_option a, struct slice_local_plan_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || slice_local_plan_value_ref_pair_equal(a.value, b.value));
}
int slice_local_plan_value_ref_pair_option_compare(struct slice_local_plan_value_ref_pair_option a, struct slice_local_plan_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_local_plan_value_ref_pair_compare(a.value, b.value);
}
struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list_clone(struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list x) {
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list copy = COPY(x);
    EACH (item, copy) *item = u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_clone(item);
    return copy;
}
bool u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list_equal(struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list a, struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list_compare(struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list a, struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_clone(const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *x) {
    struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple copy = *x;
    copy.third = plan_value_list_clone(copy.third);
    return copy;
}
bool u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_equal(const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *a, const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *b) {
    return a->first == b->first && a->second == b->second && plan_value_list_equal(a->third, b->third) && (a->fourth == b->fourth || (a->fourth && b->fourth && instances_context_plan_value_equal(a->fourth, b->fourth)));
}
int u32_u32_plan_value_list_instances_context_plan_value_ref_tuple_compare(const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *a, const struct u32_u32_plan_value_list_instances_context_plan_value_ref_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = plan_value_list_compare(a->third, b->third);
    return order ? order : (!a->fourth || !b->fourth ? !!a->fourth - !!b->fourth : instances_context_plan_value_compare(a->fourth, b->fourth));
}
struct schedule_site_size_pair_list schedule_site_size_pair_list_clone(struct schedule_site_size_pair_list x) {
    struct schedule_site_size_pair_list copy = COPY(x);
    return copy;
}
bool schedule_site_size_pair_list_equal(struct schedule_site_size_pair_list a, struct schedule_site_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(schedule_site_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int schedule_site_size_pair_list_compare(struct schedule_site_size_pair_list a, struct schedule_site_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = schedule_site_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct schedule_site_size_pair schedule_site_size_pair_clone(struct schedule_site_size_pair x) {
    return x;
}
bool schedule_site_size_pair_equal(struct schedule_site_size_pair a, struct schedule_site_size_pair b) {
    return schedule_site_equal(a.first, b.first) && a.second == b.second;
}
int schedule_site_size_pair_compare(struct schedule_site_size_pair a, struct schedule_site_size_pair b) {
    int order = schedule_site_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_instances_context_plan_value_pair_option u32_instances_context_plan_value_pair_option_clone(struct u32_instances_context_plan_value_pair_option x) {
    struct u32_instances_context_plan_value_pair_option copy = x;
    if (copy.some) copy.value = u32_instances_context_plan_value_pair_clone(&copy.value);
    return copy;
}
bool u32_instances_context_plan_value_pair_option_equal(struct u32_instances_context_plan_value_pair_option a, struct u32_instances_context_plan_value_pair_option b) {
    return a.some == b.some && (!a.some || u32_instances_context_plan_value_pair_equal(&a.value, &b.value));
}
int u32_instances_context_plan_value_pair_option_compare(struct u32_instances_context_plan_value_pair_option a, struct u32_instances_context_plan_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_instances_context_plan_value_pair_compare(&a.value, &b.value);
}
struct core_style_ir_input_list core_style_ir_input_list_clone(struct core_style_ir_input_list x) {
    struct core_style_ir_input_list copy = COPY(x);
    return copy;
}
bool core_style_ir_input_list_equal(struct core_style_ir_input_list a, struct core_style_ir_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_style_ir_input_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_style_ir_input_list_compare(struct core_style_ir_input_list a, struct core_style_ir_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_style_ir_input_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyed_scalar_x2 keyed_scalar_x2_clone(const struct keyed_scalar_x2 *x) {
    struct keyed_scalar_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = keyed_scalar_clone(&copy.at[i]);
    return copy;
}
bool keyed_scalar_x2_equal(const struct keyed_scalar_x2 *a, const struct keyed_scalar_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(keyed_scalar_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int keyed_scalar_x2_compare(const struct keyed_scalar_x2 *a, const struct keyed_scalar_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = keyed_scalar_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_slot_id_pair_list u64_slot_id_pair_list_clone(struct u64_slot_id_pair_list x) {
    struct u64_slot_id_pair_list copy = COPY(x);
    return copy;
}
bool u64_slot_id_pair_list_equal(struct u64_slot_id_pair_list a, struct u64_slot_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_slot_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_slot_id_pair_list_compare(struct u64_slot_id_pair_list a, struct u64_slot_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_slot_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_slot_id_pair u64_slot_id_pair_clone(struct u64_slot_id_pair x) {
    return x;
}
bool u64_slot_id_pair_equal(struct u64_slot_id_pair a, struct u64_slot_id_pair b) {
    return a.first == b.first && slot_id_equal(a.second, b.second);
}
int u64_slot_id_pair_compare(struct u64_slot_id_pair a, struct u64_slot_id_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slot_id_compare(a.second, b.second);
}
struct u64_slot_id_slice_option_bool_triple_ref_pair_list u64_slot_id_slice_option_bool_triple_ref_pair_list_clone(struct u64_slot_id_slice_option_bool_triple_ref_pair_list x) {
    struct u64_slot_id_slice_option_bool_triple_ref_pair_list copy = COPY(x);
    return copy;
}
bool u64_slot_id_slice_option_bool_triple_ref_pair_list_equal(struct u64_slot_id_slice_option_bool_triple_ref_pair_list a, struct u64_slot_id_slice_option_bool_triple_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_slot_id_slice_option_bool_triple_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_slot_id_slice_option_bool_triple_ref_pair_list_compare(struct u64_slot_id_slice_option_bool_triple_ref_pair_list a, struct u64_slot_id_slice_option_bool_triple_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_slot_id_slice_option_bool_triple_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_slot_id_slice_option_bool_triple_ref_pair u64_slot_id_slice_option_bool_triple_ref_pair_clone(struct u64_slot_id_slice_option_bool_triple_ref_pair x) {
    return x;
}
bool u64_slot_id_slice_option_bool_triple_ref_pair_equal(struct u64_slot_id_slice_option_bool_triple_ref_pair a, struct u64_slot_id_slice_option_bool_triple_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && slot_id_slice_option_bool_triple_equal(a.second, b.second)));
}
int u64_slot_id_slice_option_bool_triple_ref_pair_compare(struct u64_slot_id_slice_option_bool_triple_ref_pair a, struct u64_slot_id_slice_option_bool_triple_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : slot_id_slice_option_bool_triple_compare(a.second, b.second));
}
struct demand_cell_id_list_option demand_cell_id_list_option_clone(struct demand_cell_id_list_option x) {
    struct demand_cell_id_list_option copy = x;
    if (copy.some) copy.value = demand_cell_id_list_clone(copy.value);
    return copy;
}
bool demand_cell_id_list_option_equal(struct demand_cell_id_list_option a, struct demand_cell_id_list_option b) {
    return a.some == b.some && (!a.some || demand_cell_id_list_equal(a.value, b.value));
}
int demand_cell_id_list_option_compare(struct demand_cell_id_list_option a, struct demand_cell_id_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return demand_cell_id_list_compare(a.value, b.value);
}
struct properties_field_plan_value_option_pair_list_option properties_field_plan_value_option_pair_list_option_clone(struct properties_field_plan_value_option_pair_list_option x) {
    struct properties_field_plan_value_option_pair_list_option copy = x;
    if (copy.some) copy.value = properties_field_plan_value_option_pair_list_clone(copy.value);
    return copy;
}
bool properties_field_plan_value_option_pair_list_option_equal(struct properties_field_plan_value_option_pair_list_option a, struct properties_field_plan_value_option_pair_list_option b) {
    return a.some == b.some && (!a.some || properties_field_plan_value_option_pair_list_equal(a.value, b.value));
}
int properties_field_plan_value_option_pair_list_option_compare(struct properties_field_plan_value_option_pair_list_option a, struct properties_field_plan_value_option_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return properties_field_plan_value_option_pair_list_compare(a.value, b.value);
}
struct positions_ref_positions_ref_pair positions_ref_positions_ref_pair_clone(struct positions_ref_positions_ref_pair x) {
    return x;
}
bool positions_ref_positions_ref_pair_equal(struct positions_ref_positions_ref_pair a, struct positions_ref_positions_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && positions_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && positions_equal(a.second, b.second)));
}
int positions_ref_positions_ref_pair_compare(struct positions_ref_positions_ref_pair a, struct positions_ref_positions_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : positions_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : positions_compare(a.second, b.second));
}
struct positions_ref_positions_ref_pair_option positions_ref_positions_ref_pair_option_clone(struct positions_ref_positions_ref_pair_option x) {
    return x;
}
bool positions_ref_positions_ref_pair_option_equal(struct positions_ref_positions_ref_pair_option a, struct positions_ref_positions_ref_pair_option b) {
    return a.some == b.some && (!a.some || positions_ref_positions_ref_pair_equal(a.value, b.value));
}
int positions_ref_positions_ref_pair_option_compare(struct positions_ref_positions_ref_pair_option a, struct positions_ref_positions_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return positions_ref_positions_ref_pair_compare(a.value, b.value);
}
struct schedule_site_option schedule_site_option_clone(struct schedule_site_option x) {
    return x;
}
bool schedule_site_option_equal(struct schedule_site_option a, struct schedule_site_option b) {
    return a.some == b.some && (!a.some || schedule_site_equal(a.value, b.value));
}
int schedule_site_option_compare(struct schedule_site_option a, struct schedule_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return schedule_site_compare(a.value, b.value);
}
struct siblings_leaves_plan_value_refreshed_plan_value_option_pair siblings_leaves_plan_value_refreshed_plan_value_option_pair_clone(const struct siblings_leaves_plan_value_refreshed_plan_value_option_pair *x) {
    struct siblings_leaves_plan_value_refreshed_plan_value_option_pair copy = *x;
    copy.first = siblings_leaves_plan_value_clone(&copy.first);
    copy.second = refreshed_plan_value_option_clone(copy.second);
    return copy;
}
bool siblings_leaves_plan_value_refreshed_plan_value_option_pair_equal(const struct siblings_leaves_plan_value_refreshed_plan_value_option_pair *a, const struct siblings_leaves_plan_value_refreshed_plan_value_option_pair *b) {
    return siblings_leaves_plan_value_equal(&a->first, &b->first) && refreshed_plan_value_option_equal(a->second, b->second);
}
int siblings_leaves_plan_value_refreshed_plan_value_option_pair_compare(const struct siblings_leaves_plan_value_refreshed_plan_value_option_pair *a, const struct siblings_leaves_plan_value_refreshed_plan_value_option_pair *b) {
    int order = siblings_leaves_plan_value_compare(&a->first, &b->first);
    return order ? order : refreshed_plan_value_option_compare(a->second, b->second);
}
struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option siblings_leaves_plan_value_refreshed_plan_value_option_pair_option_clone(struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option x) {
    struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option copy = x;
    if (copy.some) copy.value = siblings_leaves_plan_value_refreshed_plan_value_option_pair_clone(&copy.value);
    return copy;
}
bool siblings_leaves_plan_value_refreshed_plan_value_option_pair_option_equal(struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option a, struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option b) {
    return a.some == b.some && (!a.some || siblings_leaves_plan_value_refreshed_plan_value_option_pair_equal(&a.value, &b.value));
}
int siblings_leaves_plan_value_refreshed_plan_value_option_pair_option_compare(struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option a, struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return siblings_leaves_plan_value_refreshed_plan_value_option_pair_compare(&a.value, &b.value);
}
struct schedule_group_slice_pair schedule_group_slice_pair_clone(struct schedule_group_slice_pair x) {
    return x;
}
bool schedule_group_slice_pair_equal(struct schedule_group_slice_pair a, struct schedule_group_slice_pair b) {
    return schedule_group_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int schedule_group_slice_pair_compare(struct schedule_group_slice_pair a, struct schedule_group_slice_pair b) {
    int order = schedule_group_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct properties_field_list properties_field_list_clone(struct properties_field_list x) {
    struct properties_field_list copy = COPY(x);
    return copy;
}
bool properties_field_list_equal(struct properties_field_list a, struct properties_field_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(properties_field_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int properties_field_list_compare(struct properties_field_list a, struct properties_field_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = properties_field_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct unit_core_fault_result unit_core_fault_result_clone(const struct unit_core_fault_result *x) {
    return *x;
}
bool unit_core_fault_result_equal(const struct unit_core_fault_result *a, const struct unit_core_fault_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : core_fault_equal(a->error, b->error);
}
int unit_core_fault_result_compare(const struct unit_core_fault_result *a, const struct unit_core_fault_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : core_fault_compare(a->error, b->error);
}
struct u32_list_slot_id_pair_list u32_list_slot_id_pair_list_clone(struct u32_list_slot_id_pair_list x) {
    struct u32_list_slot_id_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_list_slot_id_pair_clone(item);
    return copy;
}
bool u32_list_slot_id_pair_list_equal(struct u32_list_slot_id_pair_list a, struct u32_list_slot_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_list_slot_id_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_list_slot_id_pair_list_compare(struct u32_list_slot_id_pair_list a, struct u32_list_slot_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_list_slot_id_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_list_slot_id_pair_list_option u32_list_slot_id_pair_list_option_clone(struct u32_list_slot_id_pair_list_option x) {
    struct u32_list_slot_id_pair_list_option copy = x;
    if (copy.some) copy.value = u32_list_slot_id_pair_list_clone(copy.value);
    return copy;
}
bool u32_list_slot_id_pair_list_option_equal(struct u32_list_slot_id_pair_list_option a, struct u32_list_slot_id_pair_list_option b) {
    return a.some == b.some && (!a.some || u32_list_slot_id_pair_list_equal(a.value, b.value));
}
int u32_list_slot_id_pair_list_option_compare(struct u32_list_slot_id_pair_list_option a, struct u32_list_slot_id_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_list_slot_id_pair_list_compare(a.value, b.value);
}
struct u32_list_slot_id_pair u32_list_slot_id_pair_clone(const struct u32_list_slot_id_pair *x) {
    struct u32_list_slot_id_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    return copy;
}
bool u32_list_slot_id_pair_equal(const struct u32_list_slot_id_pair *a, const struct u32_list_slot_id_pair *b) {
    return u32_list_equal(a->first, b->first) && slot_id_equal(a->second, b->second);
}
int u32_list_slot_id_pair_compare(const struct u32_list_slot_id_pair *a, const struct u32_list_slot_id_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : slot_id_compare(a->second, b->second);
}
struct slot_id_view_report_map slot_id_view_report_map_clone(struct slot_id_view_report_map x) {
    struct slot_id_view_report_map copy = COPY(x);
    return copy;
}
bool slot_id_view_report_map_equal(struct slot_id_view_report_map a, struct slot_id_view_report_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && view_report_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_view_report_map_compare(struct slot_id_view_report_map a, struct slot_id_view_report_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = view_report_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slot_id_option_map slice_slot_id_option_map_clone(struct slice_slot_id_option_map x) {
    struct slice_slot_id_option_map copy = COPY(x);
    return copy;
}
bool slice_slot_id_option_map_equal(struct slice_slot_id_option_map a, struct slice_slot_id_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slot_id_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slot_id_option_map_compare(struct slice_slot_id_option_map a, struct slice_slot_id_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slot_id_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slot_id_option_map_option slice_slot_id_option_map_option_clone(struct slice_slot_id_option_map_option x) {
    struct slice_slot_id_option_map_option copy = x;
    if (copy.some) copy.value = slice_slot_id_option_map_clone(copy.value);
    return copy;
}
bool slice_slot_id_option_map_option_equal(struct slice_slot_id_option_map_option a, struct slice_slot_id_option_map_option b) {
    return a.some == b.some && (!a.some || slice_slot_id_option_map_equal(a.value, b.value));
}
int slice_slot_id_option_map_option_compare(struct slice_slot_id_option_map_option a, struct slice_slot_id_option_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slot_id_option_map_compare(a.value, b.value);
}
struct slot_id_u64_slot_id_triple_list slot_id_u64_slot_id_triple_list_clone(struct slot_id_u64_slot_id_triple_list x) {
    struct slot_id_u64_slot_id_triple_list copy = COPY(x);
    return copy;
}
bool slot_id_u64_slot_id_triple_list_equal(struct slot_id_u64_slot_id_triple_list a, struct slot_id_u64_slot_id_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u64_slot_id_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_u64_slot_id_triple_list_compare(struct slot_id_u64_slot_id_triple_list a, struct slot_id_u64_slot_id_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u64_slot_id_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u64_slot_id_triple slot_id_u64_slot_id_triple_clone(struct slot_id_u64_slot_id_triple x) {
    return x;
}
bool slot_id_u64_slot_id_triple_equal(struct slot_id_u64_slot_id_triple a, struct slot_id_u64_slot_id_triple b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second && slot_id_equal(a.third, b.third);
}
int slot_id_u64_slot_id_triple_compare(struct slot_id_u64_slot_id_triple a, struct slot_id_u64_slot_id_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slot_id_compare(a.third, b.third);
}
struct style_prop_id_x9 style_prop_id_x9_clone(const struct style_prop_id_x9 *x) {
    return *x;
}
bool style_prop_id_x9_equal(const struct style_prop_id_x9 *a, const struct style_prop_id_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_prop_id_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int style_prop_id_x9_compare(const struct style_prop_id_x9 *a, const struct style_prop_id_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_prop_id_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct instances_instances_plan_value_ref_list instances_instances_plan_value_ref_list_clone(struct instances_instances_plan_value_ref_list x) {
    struct instances_instances_plan_value_ref_list copy = COPY(x);
    return copy;
}
bool instances_instances_plan_value_ref_list_equal(struct instances_instances_plan_value_ref_list a, struct instances_instances_plan_value_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && instances_instances_plan_value_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int instances_instances_plan_value_ref_list_compare(struct instances_instances_plan_value_ref_list a, struct instances_instances_plan_value_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : instances_instances_plan_value_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_properties_field_u16_triple slot_id_properties_field_u16_triple_clone(struct slot_id_properties_field_u16_triple x) {
    return x;
}
bool slot_id_properties_field_u16_triple_equal(struct slot_id_properties_field_u16_triple a, struct slot_id_properties_field_u16_triple b) {
    return slot_id_equal(a.first, b.first) && properties_field_equal(a.second, b.second) && a.third == b.third;
}
int slot_id_properties_field_u16_triple_compare(struct slot_id_properties_field_u16_triple a, struct slot_id_properties_field_u16_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = properties_field_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slot_id_properties_field_pair slot_id_properties_field_pair_clone(struct slot_id_properties_field_pair x) {
    return x;
}
bool slot_id_properties_field_pair_equal(struct slot_id_properties_field_pair a, struct slot_id_properties_field_pair b) {
    return slot_id_equal(a.first, b.first) && properties_field_equal(a.second, b.second);
}
int slot_id_properties_field_pair_compare(struct slot_id_properties_field_pair a, struct slot_id_properties_field_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : properties_field_compare(a.second, b.second);
}
struct u8_generated_style_id_style_prop_id_triple_list u8_generated_style_id_style_prop_id_triple_list_clone(struct u8_generated_style_id_style_prop_id_triple_list x) {
    struct u8_generated_style_id_style_prop_id_triple_list copy = COPY(x);
    return copy;
}
bool u8_generated_style_id_style_prop_id_triple_list_equal(struct u8_generated_style_id_style_prop_id_triple_list a, struct u8_generated_style_id_style_prop_id_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_generated_style_id_style_prop_id_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u8_generated_style_id_style_prop_id_triple_list_compare(struct u8_generated_style_id_style_prop_id_triple_list a, struct u8_generated_style_id_style_prop_id_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_generated_style_id_style_prop_id_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_generated_style_id_style_prop_id_triple u8_generated_style_id_style_prop_id_triple_clone(struct u8_generated_style_id_style_prop_id_triple x) {
    return x;
}
bool u8_generated_style_id_style_prop_id_triple_equal(struct u8_generated_style_id_style_prop_id_triple a, struct u8_generated_style_id_style_prop_id_triple b) {
    return a.first == b.first && a.second == b.second && style_prop_id_equal(a.third, b.third);
}
int u8_generated_style_id_style_prop_id_triple_compare(struct u8_generated_style_id_style_prop_id_triple a, struct u8_generated_style_id_style_prop_id_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : style_prop_id_compare(a.third, b.third);
}
struct style_prop_id_list style_prop_id_list_clone(struct style_prop_id_list x) {
    struct style_prop_id_list copy = COPY(x);
    return copy;
}
bool style_prop_id_list_equal(struct style_prop_id_list a, struct style_prop_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_prop_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int style_prop_id_list_compare(struct style_prop_id_list a, struct style_prop_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_prop_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_prop_id_option style_prop_id_option_clone(struct style_prop_id_option x) {
    return x;
}
bool style_prop_id_option_equal(struct style_prop_id_option a, struct style_prop_id_option b) {
    return a.some == b.some && (!a.some || style_prop_id_equal(a.value, b.value));
}
int style_prop_id_option_compare(struct style_prop_id_option a, struct style_prop_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_prop_id_compare(a.value, b.value);
}
struct core_tree_node_plan_value_list_any_box_pair core_tree_node_plan_value_list_any_box_pair_clone(const struct core_tree_node_plan_value_list_any_box_pair *x) {
    struct core_tree_node_plan_value_list_any_box_pair copy = *x;
    copy.first = core_tree_node_plan_value_list_clone(copy.first);
    copy.second = copy.second ? BOX(*copy.second) : nullptr;
    return copy;
}
bool core_tree_node_plan_value_list_any_box_pair_equal(const struct core_tree_node_plan_value_list_any_box_pair *a, const struct core_tree_node_plan_value_list_any_box_pair *b) {
    return core_tree_node_plan_value_list_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && any_equal((*a->second), (*b->second))));
}
int core_tree_node_plan_value_list_any_box_pair_compare(const struct core_tree_node_plan_value_list_any_box_pair *a, const struct core_tree_node_plan_value_list_any_box_pair *b) {
    int order = core_tree_node_plan_value_list_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : any_compare((*a->second), (*b->second)));
}
struct u32_plan_value_list_instances_context_plan_value_triple u32_plan_value_list_instances_context_plan_value_triple_clone(const struct u32_plan_value_list_instances_context_plan_value_triple *x) {
    struct u32_plan_value_list_instances_context_plan_value_triple copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    copy.third = instances_context_plan_value_clone(&copy.third);
    return copy;
}
bool u32_plan_value_list_instances_context_plan_value_triple_equal(const struct u32_plan_value_list_instances_context_plan_value_triple *a, const struct u32_plan_value_list_instances_context_plan_value_triple *b) {
    return a->first == b->first && plan_value_list_equal(a->second, b->second) && instances_context_plan_value_equal(&a->third, &b->third);
}
int u32_plan_value_list_instances_context_plan_value_triple_compare(const struct u32_plan_value_list_instances_context_plan_value_triple *a, const struct u32_plan_value_list_instances_context_plan_value_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = plan_value_list_compare(a->second, b->second);
    return order ? order : instances_context_plan_value_compare(&a->third, &b->third);
}
struct u32_slice_instances_context_plan_value_u16_size_tuple u32_slice_instances_context_plan_value_u16_size_tuple_clone(const struct u32_slice_instances_context_plan_value_u16_size_tuple *x) {
    struct u32_slice_instances_context_plan_value_u16_size_tuple copy = *x;
    copy.third = instances_context_plan_value_clone(&copy.third);
    return copy;
}
bool u32_slice_instances_context_plan_value_u16_size_tuple_equal(const struct u32_slice_instances_context_plan_value_u16_size_tuple *a, const struct u32_slice_instances_context_plan_value_u16_size_tuple *b) {
    return a->first == b->first && slice_equal(a->second, b->second) && instances_context_plan_value_equal(&a->third, &b->third) && a->fourth == b->fourth && a->fifth == b->fifth;
}
int u32_slice_instances_context_plan_value_u16_size_tuple_compare(const struct u32_slice_instances_context_plan_value_u16_size_tuple *a, const struct u32_slice_instances_context_plan_value_u16_size_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = instances_context_plan_value_compare(&a->third, &b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct u8_u32_list_box_summary_slice_list_tuple_list u8_u32_list_box_summary_slice_list_tuple_list_clone(struct u8_u32_list_box_summary_slice_list_tuple_list x) {
    struct u8_u32_list_box_summary_slice_list_tuple_list copy = COPY(x);
    EACH (item, copy) *item = u8_u32_list_box_summary_slice_list_tuple_clone(item);
    return copy;
}
bool u8_u32_list_box_summary_slice_list_tuple_list_equal(struct u8_u32_list_box_summary_slice_list_tuple_list a, struct u8_u32_list_box_summary_slice_list_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_u32_list_box_summary_slice_list_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u8_u32_list_box_summary_slice_list_tuple_list_compare(struct u8_u32_list_box_summary_slice_list_tuple_list a, struct u8_u32_list_box_summary_slice_list_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_u32_list_box_summary_slice_list_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_u32_list_box_summary_slice_list_tuple u8_u32_list_box_summary_slice_list_tuple_clone(const struct u8_u32_list_box_summary_slice_list_tuple *x) {
    struct u8_u32_list_box_summary_slice_list_tuple copy = *x;
    copy.second = u32_list_clone(copy.second);
    copy.fourth = slice_list_clone(copy.fourth);
    return copy;
}
bool u8_u32_list_box_summary_slice_list_tuple_equal(const struct u8_u32_list_box_summary_slice_list_tuple *a, const struct u8_u32_list_box_summary_slice_list_tuple *b) {
    return a->first == b->first && u32_list_equal(a->second, b->second) && box_summary_equal(a->third, b->third) && slice_list_equal(a->fourth, b->fourth);
}
int u8_u32_list_box_summary_slice_list_tuple_compare(const struct u8_u32_list_box_summary_slice_list_tuple *a, const struct u8_u32_list_box_summary_slice_list_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u32_list_compare(a->second, b->second);
    if (!order) order = box_summary_compare(a->third, b->third);
    return order ? order : slice_list_compare(a->fourth, b->fourth);
}
struct value_style_value_option_x9 value_style_value_option_x9_clone(const struct value_style_value_option_x9 *x) {
    return *x;
}
bool value_style_value_option_x9_equal(const struct value_style_value_option_x9 *a, const struct value_style_value_option_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(value_style_value_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int value_style_value_option_x9_compare(const struct value_style_value_option_x9 *a, const struct value_style_value_option_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = value_style_value_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slot_id_u8_pair slot_id_u8_pair_clone(struct slot_id_u8_pair x) {
    return x;
}
bool slot_id_u8_pair_equal(struct slot_id_u8_pair a, struct slot_id_u8_pair b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second;
}
int slot_id_u8_pair_compare(struct slot_id_u8_pair a, struct slot_id_u8_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slot_id_u8_pair_option slot_id_u8_pair_option_clone(struct slot_id_u8_pair_option x) {
    return x;
}
bool slot_id_u8_pair_option_equal(struct slot_id_u8_pair_option a, struct slot_id_u8_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_u8_pair_equal(a.value, b.value));
}
int slot_id_u8_pair_option_compare(struct slot_id_u8_pair_option a, struct slot_id_u8_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_u8_pair_compare(a.value, b.value);
}
struct slot_id_u8_u32_f32_x4_x3_pair_option_triple slot_id_u8_u32_f32_x4_x3_pair_option_triple_clone(const struct slot_id_u8_u32_f32_x4_x3_pair_option_triple *x) {
    return *x;
}
bool slot_id_u8_u32_f32_x4_x3_pair_option_triple_equal(const struct slot_id_u8_u32_f32_x4_x3_pair_option_triple *a, const struct slot_id_u8_u32_f32_x4_x3_pair_option_triple *b) {
    return slot_id_equal(a->first, b->first) && a->second == b->second && u32_f32_x4_x3_pair_option_equal(a->third, b->third);
}
int slot_id_u8_u32_f32_x4_x3_pair_option_triple_compare(const struct slot_id_u8_u32_f32_x4_x3_pair_option_triple *a, const struct slot_id_u8_u32_f32_x4_x3_pair_option_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : u32_f32_x4_x3_pair_option_compare(a->third, b->third);
}
struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option slot_id_u8_u32_f32_x4_x3_pair_option_triple_option_clone(struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option x) {
    return x;
}
bool slot_id_u8_u32_f32_x4_x3_pair_option_triple_option_equal(struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option a, struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option b) {
    return a.some == b.some && (!a.some || slot_id_u8_u32_f32_x4_x3_pair_option_triple_equal(&a.value, &b.value));
}
int slot_id_u8_u32_f32_x4_x3_pair_option_triple_option_compare(struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option a, struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_u8_u32_f32_x4_x3_pair_option_triple_compare(&a.value, &b.value);
}
struct u64_instances_context_plan_value_map u64_instances_context_plan_value_map_clone(struct u64_instances_context_plan_value_map x) {
    struct u64_instances_context_plan_value_map copy = COPY(x);
    EACH (item, copy) {
        item->value = instances_context_plan_value_clone(&item->value);
    }
    return copy;
}
bool u64_instances_context_plan_value_map_equal(struct u64_instances_context_plan_value_map a, struct u64_instances_context_plan_value_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && instances_context_plan_value_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_instances_context_plan_value_map_compare(struct u64_instances_context_plan_value_map a, struct u64_instances_context_plan_value_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = instances_context_plan_value_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_instances_context_plan_value_ref_pair u32_instances_context_plan_value_ref_pair_clone(struct u32_instances_context_plan_value_ref_pair x) {
    return x;
}
bool u32_instances_context_plan_value_ref_pair_equal(struct u32_instances_context_plan_value_ref_pair a, struct u32_instances_context_plan_value_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && instances_context_plan_value_equal(a.second, b.second)));
}
int u32_instances_context_plan_value_ref_pair_compare(struct u32_instances_context_plan_value_ref_pair a, struct u32_instances_context_plan_value_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : instances_context_plan_value_compare(a.second, b.second));
}
struct u32_instances_context_plan_value_ref_pair_option u32_instances_context_plan_value_ref_pair_option_clone(struct u32_instances_context_plan_value_ref_pair_option x) {
    return x;
}
bool u32_instances_context_plan_value_ref_pair_option_equal(struct u32_instances_context_plan_value_ref_pair_option a, struct u32_instances_context_plan_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || u32_instances_context_plan_value_ref_pair_equal(a.value, b.value));
}
int u32_instances_context_plan_value_ref_pair_option_compare(struct u32_instances_context_plan_value_ref_pair_option a, struct u32_instances_context_plan_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_instances_context_plan_value_ref_pair_compare(a.value, b.value);
}
struct slot_id_slice_slice_list_plan_value_list_tuple_list slot_id_slice_slice_list_plan_value_list_tuple_list_clone(struct slot_id_slice_slice_list_plan_value_list_tuple_list x) {
    struct slot_id_slice_slice_list_plan_value_list_tuple_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_slice_slice_list_plan_value_list_tuple_clone(item);
    return copy;
}
bool slot_id_slice_slice_list_plan_value_list_tuple_list_equal(struct slot_id_slice_slice_list_plan_value_list_tuple_list a, struct slot_id_slice_slice_list_plan_value_list_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_slice_slice_list_plan_value_list_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_slice_slice_list_plan_value_list_tuple_list_compare(struct slot_id_slice_slice_list_plan_value_list_tuple_list a, struct slot_id_slice_slice_list_plan_value_list_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_slice_slice_list_plan_value_list_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_slice_list_plan_value_list_tuple slot_id_slice_slice_list_plan_value_list_tuple_clone(const struct slot_id_slice_slice_list_plan_value_list_tuple *x) {
    struct slot_id_slice_slice_list_plan_value_list_tuple copy = *x;
    copy.third = slice_list_clone(copy.third);
    copy.fourth = plan_value_list_clone(copy.fourth);
    return copy;
}
bool slot_id_slice_slice_list_plan_value_list_tuple_equal(const struct slot_id_slice_slice_list_plan_value_list_tuple *a, const struct slot_id_slice_slice_list_plan_value_list_tuple *b) {
    return slot_id_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_list_equal(a->third, b->third) && plan_value_list_equal(a->fourth, b->fourth);
}
int slot_id_slice_slice_list_plan_value_list_tuple_compare(const struct slot_id_slice_slice_list_plan_value_list_tuple *a, const struct slot_id_slice_slice_list_plan_value_list_tuple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = slice_list_compare(a->third, b->third);
    return order ? order : plan_value_list_compare(a->fourth, b->fourth);
}
struct owner_block_option_bool_pair owner_block_option_bool_pair_clone(const struct owner_block_option_bool_pair *x) {
    return *x;
}
bool owner_block_option_bool_pair_equal(const struct owner_block_option_bool_pair *a, const struct owner_block_option_bool_pair *b) {
    return owner_block_option_equal(a->first, b->first) && a->second == b->second;
}
int owner_block_option_bool_pair_compare(const struct owner_block_option_bool_pair *a, const struct owner_block_option_bool_pair *b) {
    int order = owner_block_option_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct style_prop_id_bool_u64_triple_value_style_value_map style_prop_id_bool_u64_triple_value_style_value_map_clone(struct style_prop_id_bool_u64_triple_value_style_value_map x) {
    struct style_prop_id_bool_u64_triple_value_style_value_map copy = COPY(x);
    return copy;
}
bool style_prop_id_bool_u64_triple_value_style_value_map_equal(struct style_prop_id_bool_u64_triple_value_style_value_map a, struct style_prop_id_bool_u64_triple_value_style_value_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_prop_id_bool_u64_triple_equal(a.at[i].key, b.at[i].key) && value_style_value_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int style_prop_id_bool_u64_triple_value_style_value_map_compare(struct style_prop_id_bool_u64_triple_value_style_value_map a, struct style_prop_id_bool_u64_triple_value_style_value_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_prop_id_bool_u64_triple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = value_style_value_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_prop_id_bool_u64_triple style_prop_id_bool_u64_triple_clone(struct style_prop_id_bool_u64_triple x) {
    return x;
}
bool style_prop_id_bool_u64_triple_equal(struct style_prop_id_bool_u64_triple a, struct style_prop_id_bool_u64_triple b) {
    return style_prop_id_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int style_prop_id_bool_u64_triple_compare(struct style_prop_id_bool_u64_triple a, struct style_prop_id_bool_u64_triple b) {
    int order = style_prop_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct style_prop_id_bool_pair_slice_value_style_value_map_map style_prop_id_bool_pair_slice_value_style_value_map_map_clone(struct style_prop_id_bool_pair_slice_value_style_value_map_map x) {
    struct style_prop_id_bool_pair_slice_value_style_value_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_value_style_value_map_clone(item->value);
    }
    return copy;
}
bool style_prop_id_bool_pair_slice_value_style_value_map_map_equal(struct style_prop_id_bool_pair_slice_value_style_value_map_map a, struct style_prop_id_bool_pair_slice_value_style_value_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_prop_id_bool_pair_equal(a.at[i].key, b.at[i].key) && slice_value_style_value_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int style_prop_id_bool_pair_slice_value_style_value_map_map_compare(struct style_prop_id_bool_pair_slice_value_style_value_map_map a, struct style_prop_id_bool_pair_slice_value_style_value_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_prop_id_bool_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_value_style_value_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_prop_id_bool_pair style_prop_id_bool_pair_clone(struct style_prop_id_bool_pair x) {
    return x;
}
bool style_prop_id_bool_pair_equal(struct style_prop_id_bool_pair a, struct style_prop_id_bool_pair b) {
    return style_prop_id_equal(a.first, b.first) && a.second == b.second;
}
int style_prop_id_bool_pair_compare(struct style_prop_id_bool_pair a, struct style_prop_id_bool_pair b) {
    int order = style_prop_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_value_style_value_map slice_value_style_value_map_clone(struct slice_value_style_value_map x) {
    struct slice_value_style_value_map copy = COPY(x);
    return copy;
}
bool slice_value_style_value_map_equal(struct slice_value_style_value_map a, struct slice_value_style_value_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && value_style_value_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_value_style_value_map_compare(struct slice_value_style_value_map a, struct slice_value_style_value_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = value_style_value_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_prop_id_bool_pair_slice_set_map style_prop_id_bool_pair_slice_set_map_clone(struct style_prop_id_bool_pair_slice_set_map x) {
    struct style_prop_id_bool_pair_slice_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_set_clone(item->value);
    }
    return copy;
}
bool style_prop_id_bool_pair_slice_set_map_equal(struct style_prop_id_bool_pair_slice_set_map a, struct style_prop_id_bool_pair_slice_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_prop_id_bool_pair_equal(a.at[i].key, b.at[i].key) && slice_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int style_prop_id_bool_pair_slice_set_map_compare(struct style_prop_id_bool_pair_slice_set_map a, struct style_prop_id_bool_pair_slice_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_prop_id_bool_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_f64_option_pair slot_id_f64_option_pair_clone(struct slot_id_f64_option_pair x) {
    return x;
}
bool slot_id_f64_option_pair_equal(struct slot_id_f64_option_pair a, struct slot_id_f64_option_pair b) {
    return slot_id_equal(a.first, b.first) && f64_option_equal(a.second, b.second);
}
int slot_id_f64_option_pair_compare(struct slot_id_f64_option_pair a, struct slot_id_f64_option_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : f64_option_compare(a.second, b.second);
}
struct slot_id_f64_option_pair_option slot_id_f64_option_pair_option_clone(struct slot_id_f64_option_pair_option x) {
    return x;
}
bool slot_id_f64_option_pair_option_equal(struct slot_id_f64_option_pair_option a, struct slot_id_f64_option_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_f64_option_pair_equal(a.value, b.value));
}
int slot_id_f64_option_pair_option_compare(struct slot_id_f64_option_pair_option a, struct slot_id_f64_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_f64_option_pair_compare(a.value, b.value);
}
struct slot_id_slot_id_f64_triple slot_id_slot_id_f64_triple_clone(struct slot_id_slot_id_f64_triple x) {
    return x;
}
bool slot_id_slot_id_f64_triple_equal(struct slot_id_slot_id_f64_triple a, struct slot_id_slot_id_f64_triple b) {
    return slot_id_equal(a.first, b.first) && slot_id_equal(a.second, b.second) && a.third == b.third;
}
int slot_id_slot_id_f64_triple_compare(struct slot_id_slot_id_f64_triple a, struct slot_id_slot_id_f64_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = slot_id_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slot_id_slot_id_f64_triple_option slot_id_slot_id_f64_triple_option_clone(struct slot_id_slot_id_f64_triple_option x) {
    return x;
}
bool slot_id_slot_id_f64_triple_option_equal(struct slot_id_slot_id_f64_triple_option a, struct slot_id_slot_id_f64_triple_option b) {
    return a.some == b.some && (!a.some || slot_id_slot_id_f64_triple_equal(a.value, b.value));
}
int slot_id_slot_id_f64_triple_option_compare(struct slot_id_slot_id_f64_triple_option a, struct slot_id_slot_id_f64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slot_id_f64_triple_compare(a.value, b.value);
}
struct properties_field_plan_value_option_pair_mut_list properties_field_plan_value_option_pair_mut_list_clone(struct properties_field_plan_value_option_pair_mut_list x) {
    struct properties_field_plan_value_option_pair_mut_list copy = COPY(x);
    return copy;
}
bool properties_field_plan_value_option_pair_mut_list_equal(struct properties_field_plan_value_option_pair_mut_list a, struct properties_field_plan_value_option_pair_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && properties_field_plan_value_option_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int properties_field_plan_value_option_pair_mut_list_compare(struct properties_field_plan_value_option_pair_mut_list a, struct properties_field_plan_value_option_pair_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : properties_field_plan_value_option_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_bool_option_slot_id_option_triple_list slot_id_bool_option_slot_id_option_triple_list_clone(struct slot_id_bool_option_slot_id_option_triple_list x) {
    struct slot_id_bool_option_slot_id_option_triple_list copy = COPY(x);
    return copy;
}
bool slot_id_bool_option_slot_id_option_triple_list_equal(struct slot_id_bool_option_slot_id_option_triple_list a, struct slot_id_bool_option_slot_id_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_bool_option_slot_id_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_bool_option_slot_id_option_triple_list_compare(struct slot_id_bool_option_slot_id_option_triple_list a, struct slot_id_bool_option_slot_id_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_bool_option_slot_id_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_bool_option_slot_id_option_triple slot_id_bool_option_slot_id_option_triple_clone(const struct slot_id_bool_option_slot_id_option_triple *x) {
    return *x;
}
bool slot_id_bool_option_slot_id_option_triple_equal(const struct slot_id_bool_option_slot_id_option_triple *a, const struct slot_id_bool_option_slot_id_option_triple *b) {
    return slot_id_equal(a->first, b->first) && bool_option_equal(a->second, b->second) && slot_id_option_equal(a->third, b->third);
}
int slot_id_bool_option_slot_id_option_triple_compare(const struct slot_id_bool_option_slot_id_option_triple *a, const struct slot_id_bool_option_slot_id_option_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = bool_option_compare(a->second, b->second);
    return order ? order : slot_id_option_compare(a->third, b->third);
}
struct bool_option_slot_id_option_pair bool_option_slot_id_option_pair_clone(struct bool_option_slot_id_option_pair x) {
    return x;
}
bool bool_option_slot_id_option_pair_equal(struct bool_option_slot_id_option_pair a, struct bool_option_slot_id_option_pair b) {
    return bool_option_equal(a.first, b.first) && slot_id_option_equal(a.second, b.second);
}
int bool_option_slot_id_option_pair_compare(struct bool_option_slot_id_option_pair a, struct bool_option_slot_id_option_pair b) {
    int order = bool_option_compare(a.first, b.first);
    return order ? order : slot_id_option_compare(a.second, b.second);
}
struct slot_id_f32_f32_pair_option_pair_list slot_id_f32_f32_pair_option_pair_list_clone(struct slot_id_f32_f32_pair_option_pair_list x) {
    struct slot_id_f32_f32_pair_option_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_f32_f32_pair_option_pair_list_equal(struct slot_id_f32_f32_pair_option_pair_list a, struct slot_id_f32_f32_pair_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_f32_f32_pair_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_f32_f32_pair_option_pair_list_compare(struct slot_id_f32_f32_pair_option_pair_list a, struct slot_id_f32_f32_pair_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_f32_f32_pair_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_f32_f32_pair_option_pair slot_id_f32_f32_pair_option_pair_clone(struct slot_id_f32_f32_pair_option_pair x) {
    return x;
}
bool slot_id_f32_f32_pair_option_pair_equal(struct slot_id_f32_f32_pair_option_pair a, struct slot_id_f32_f32_pair_option_pair b) {
    return slot_id_equal(a.first, b.first) && f32_f32_pair_option_equal(a.second, b.second);
}
int slot_id_f32_f32_pair_option_pair_compare(struct slot_id_f32_f32_pair_option_pair a, struct slot_id_f32_f32_pair_option_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : f32_f32_pair_option_compare(a.second, b.second);
}
struct size_tree_placed_plan_value_pair_list size_tree_placed_plan_value_pair_list_clone(struct size_tree_placed_plan_value_pair_list x) {
    struct size_tree_placed_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_tree_placed_plan_value_pair_clone(item);
    return copy;
}
bool size_tree_placed_plan_value_pair_list_equal(struct size_tree_placed_plan_value_pair_list a, struct size_tree_placed_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_tree_placed_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_tree_placed_plan_value_pair_list_compare(struct size_tree_placed_plan_value_pair_list a, struct size_tree_placed_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_tree_placed_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair_clone(const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair *x) {
    struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair copy = *x;
    copy.first = tree_placed_plan_value_list_clone(copy.first);
    copy.second = size_tree_placed_plan_value_pair_list_clone(copy.second);
    return copy;
}
bool tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair_equal(const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair *a, const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair *b) {
    return tree_placed_plan_value_list_equal(a->first, b->first) && size_tree_placed_plan_value_pair_list_equal(a->second, b->second);
}
int tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair_compare(const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair *a, const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair *b) {
    int order = tree_placed_plan_value_list_compare(a->first, b->first);
    return order ? order : size_tree_placed_plan_value_pair_list_compare(a->second, b->second);
}
struct size_tree_placed_plan_value_pair size_tree_placed_plan_value_pair_clone(const struct size_tree_placed_plan_value_pair *x) {
    struct size_tree_placed_plan_value_pair copy = *x;
    copy.second = tree_placed_plan_value_clone(&copy.second);
    return copy;
}
bool size_tree_placed_plan_value_pair_equal(const struct size_tree_placed_plan_value_pair *a, const struct size_tree_placed_plan_value_pair *b) {
    return a->first == b->first && tree_placed_plan_value_equal(&a->second, &b->second);
}
int size_tree_placed_plan_value_pair_compare(const struct size_tree_placed_plan_value_pair *a, const struct size_tree_placed_plan_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : tree_placed_plan_value_compare(&a->second, &b->second);
}
struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple_clone(const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple *x) {
    struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple copy = *x;
    copy.first = tree_placed_plan_value_list_clone(copy.first);
    copy.second = size_tree_placed_plan_value_pair_list_clone(copy.second);
    copy.third = size_option_list_clone(copy.third);
    return copy;
}
bool tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple_equal(const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple *a, const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple *b) {
    return tree_placed_plan_value_list_equal(a->first, b->first) && size_tree_placed_plan_value_pair_list_equal(a->second, b->second) && size_option_list_equal(a->third, b->third);
}
int tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple_compare(const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple *a, const struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple *b) {
    int order = tree_placed_plan_value_list_compare(a->first, b->first);
    if (!order) order = size_tree_placed_plan_value_pair_list_compare(a->second, b->second);
    return order ? order : size_option_list_compare(a->third, b->third);
}
struct u32_u8_value_style_value_option_triple_list u32_u8_value_style_value_option_triple_list_clone(struct u32_u8_value_style_value_option_triple_list x) {
    struct u32_u8_value_style_value_option_triple_list copy = COPY(x);
    return copy;
}
bool u32_u8_value_style_value_option_triple_list_equal(struct u32_u8_value_style_value_option_triple_list a, struct u32_u8_value_style_value_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_value_style_value_option_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u8_value_style_value_option_triple_list_compare(struct u32_u8_value_style_value_option_triple_list a, struct u32_u8_value_style_value_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_value_style_value_option_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u8_value_style_value_option_triple u32_u8_value_style_value_option_triple_clone(struct u32_u8_value_style_value_option_triple x) {
    return x;
}
bool u32_u8_value_style_value_option_triple_equal(struct u32_u8_value_style_value_option_triple a, struct u32_u8_value_style_value_option_triple b) {
    return a.first == b.first && a.second == b.second && value_style_value_option_equal(a.third, b.third);
}
int u32_u8_value_style_value_option_triple_compare(struct u32_u8_value_style_value_option_triple a, struct u32_u8_value_style_value_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : value_style_value_option_compare(a.third, b.third);
}
struct slot_id_event_kind_plan_value_option_triple_list slot_id_event_kind_plan_value_option_triple_list_clone(struct slot_id_event_kind_plan_value_option_triple_list x) {
    struct slot_id_event_kind_plan_value_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_event_kind_plan_value_option_triple_clone(item);
    return copy;
}
bool slot_id_event_kind_plan_value_option_triple_list_equal(struct slot_id_event_kind_plan_value_option_triple_list a, struct slot_id_event_kind_plan_value_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_event_kind_plan_value_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_event_kind_plan_value_option_triple_list_compare(struct slot_id_event_kind_plan_value_option_triple_list a, struct slot_id_event_kind_plan_value_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_event_kind_plan_value_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_clone(const struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair *x) {
    struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair copy = *x;
    copy.second = slot_id_event_kind_plan_value_option_triple_list_clone(copy.second);
    return copy;
}
bool slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_equal(const struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair *a, const struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair *b) {
    return slot_id_equal(a->first, b->first) && slot_id_event_kind_plan_value_option_triple_list_equal(a->second, b->second);
}
int slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_compare(const struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair *a, const struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : slot_id_event_kind_plan_value_option_triple_list_compare(a->second, b->second);
}
struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option_clone(struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option x) {
    struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option copy = x;
    if (copy.some) copy.value = slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_clone(&copy.value);
    return copy;
}
bool slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option_equal(struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option a, struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_equal(&a.value, &b.value));
}
int slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option_compare(struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option a, struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_compare(&a.value, &b.value);
}
struct slot_id_event_kind_plan_value_option_triple slot_id_event_kind_plan_value_option_triple_clone(const struct slot_id_event_kind_plan_value_option_triple *x) {
    struct slot_id_event_kind_plan_value_option_triple copy = *x;
    copy.third = plan_value_option_clone(copy.third);
    return copy;
}
bool slot_id_event_kind_plan_value_option_triple_equal(const struct slot_id_event_kind_plan_value_option_triple *a, const struct slot_id_event_kind_plan_value_option_triple *b) {
    return slot_id_equal(a->first, b->first) && a->second == b->second && plan_value_option_equal(a->third, b->third);
}
int slot_id_event_kind_plan_value_option_triple_compare(const struct slot_id_event_kind_plan_value_option_triple *a, const struct slot_id_event_kind_plan_value_option_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : plan_value_option_compare(a->third, b->third);
}
struct scene_target_slot_id_pair scene_target_slot_id_pair_clone(struct scene_target_slot_id_pair x) {
    return x;
}
bool scene_target_slot_id_pair_equal(struct scene_target_slot_id_pair a, struct scene_target_slot_id_pair b) {
    return scene_target_equal(a.first, b.first) && slot_id_equal(a.second, b.second);
}
int scene_target_slot_id_pair_compare(struct scene_target_slot_id_pair a, struct scene_target_slot_id_pair b) {
    int order = scene_target_compare(a.first, b.first);
    return order ? order : slot_id_compare(a.second, b.second);
}
struct scene_target_slot_id_pair_option scene_target_slot_id_pair_option_clone(struct scene_target_slot_id_pair_option x) {
    return x;
}
bool scene_target_slot_id_pair_option_equal(struct scene_target_slot_id_pair_option a, struct scene_target_slot_id_pair_option b) {
    return a.some == b.some && (!a.some || scene_target_slot_id_pair_equal(a.value, b.value));
}
int scene_target_slot_id_pair_option_compare(struct scene_target_slot_id_pair_option a, struct scene_target_slot_id_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_target_slot_id_pair_compare(a.value, b.value);
}
struct closure_8 closure_8_clone(struct closure_8 x) {
    return x;
}
bool closure_8_equal(struct closure_8 a, struct closure_8 b) {
    return a.call == b.call;
}
int closure_8_compare(struct closure_8 a, struct closure_8 b) {
    return 0;
}
struct u32_slot_id_map u32_slot_id_map_clone(struct u32_slot_id_map x) {
    struct u32_slot_id_map copy = COPY(x);
    return copy;
}
bool u32_slot_id_map_equal(struct u32_slot_id_map a, struct u32_slot_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slot_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_slot_id_map_compare(struct u32_slot_id_map a, struct u32_slot_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slot_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_properties_properties_bool_pair_map u32_properties_properties_bool_pair_map_clone(struct u32_properties_properties_bool_pair_map x) {
    struct u32_properties_properties_bool_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = properties_properties_bool_pair_clone(&item->value);
    }
    return copy;
}
bool u32_properties_properties_bool_pair_map_equal(struct u32_properties_properties_bool_pair_map a, struct u32_properties_properties_bool_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && properties_properties_bool_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_properties_properties_bool_pair_map_compare(struct u32_properties_properties_bool_pair_map a, struct u32_properties_properties_bool_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = properties_properties_bool_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u32_f32_x4_pair_map slot_id_u32_f32_x4_pair_map_clone(struct slot_id_u32_f32_x4_pair_map x) {
    struct slot_id_u32_f32_x4_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_u32_f32_x4_pair_map_equal(struct slot_id_u32_f32_x4_pair_map a, struct slot_id_u32_f32_x4_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && u32_f32_x4_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_u32_f32_x4_pair_map_compare(struct slot_id_u32_f32_x4_pair_map a, struct slot_id_u32_f32_x4_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_f32_x4_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u32_pair_set slot_id_u32_pair_set_clone(struct slot_id_u32_pair_set x) {
    struct slot_id_u32_pair_set copy = COPY(x);
    return copy;
}
bool slot_id_u32_pair_set_equal(struct slot_id_u32_pair_set a, struct slot_id_u32_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_u32_pair_set_compare(struct slot_id_u32_pair_set a, struct slot_id_u32_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u64_option_x2_map slot_id_u64_option_x2_map_clone(struct slot_id_u64_option_x2_map x) {
    struct slot_id_u64_option_x2_map copy = COPY(x);
    return copy;
}
bool slot_id_u64_option_x2_map_equal(struct slot_id_u64_option_x2_map a, struct slot_id_u64_option_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && u64_option_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_u64_option_x2_map_compare(struct slot_id_u64_option_x2_map a, struct slot_id_u64_option_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u64_option_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u64_option_x2_map_option slot_id_u64_option_x2_map_option_clone(struct slot_id_u64_option_x2_map_option x) {
    struct slot_id_u64_option_x2_map_option copy = x;
    if (copy.some) copy.value = slot_id_u64_option_x2_map_clone(copy.value);
    return copy;
}
bool slot_id_u64_option_x2_map_option_equal(struct slot_id_u64_option_x2_map_option a, struct slot_id_u64_option_x2_map_option b) {
    return a.some == b.some && (!a.some || slot_id_u64_option_x2_map_equal(a.value, b.value));
}
int slot_id_u64_option_x2_map_option_compare(struct slot_id_u64_option_x2_map_option a, struct slot_id_u64_option_x2_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_u64_option_x2_map_compare(a.value, b.value);
}
struct slot_id_u32_scene_delta_text_pair_map slot_id_u32_scene_delta_text_pair_map_clone(struct slot_id_u32_scene_delta_text_pair_map x) {
    struct slot_id_u32_scene_delta_text_pair_map copy = COPY(x);
    return copy;
}
bool slot_id_u32_scene_delta_text_pair_map_equal(struct slot_id_u32_scene_delta_text_pair_map a, struct slot_id_u32_scene_delta_text_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && u32_scene_delta_text_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_u32_scene_delta_text_pair_map_compare(struct slot_id_u32_scene_delta_text_pair_map a, struct slot_id_u32_scene_delta_text_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_scene_delta_text_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_scene_delta_text_pair u32_scene_delta_text_pair_clone(const struct u32_scene_delta_text_pair *x) {
    return *x;
}
bool u32_scene_delta_text_pair_equal(const struct u32_scene_delta_text_pair *a, const struct u32_scene_delta_text_pair *b) {
    return a->first == b->first && scene_delta_text_equal(&a->second, &b->second);
}
int u32_scene_delta_text_pair_compare(const struct u32_scene_delta_text_pair *a, const struct u32_scene_delta_text_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : scene_delta_text_compare(&a->second, &b->second);
}
struct slot_id_u32_pair_f64_x2_map slot_id_u32_pair_f64_x2_map_clone(struct slot_id_u32_pair_f64_x2_map x) {
    struct slot_id_u32_pair_f64_x2_map copy = COPY(x);
    return copy;
}
bool slot_id_u32_pair_f64_x2_map_equal(struct slot_id_u32_pair_f64_x2_map a, struct slot_id_u32_pair_f64_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u32_pair_equal(a.at[i].key, b.at[i].key) && f64_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_u32_pair_f64_x2_map_compare(struct slot_id_u32_pair_f64_x2_map a, struct slot_id_u32_pair_f64_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f64_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slot_id_slot_id_list_triple slot_id_slot_id_slot_id_list_triple_clone(const struct slot_id_slot_id_slot_id_list_triple *x) {
    struct slot_id_slot_id_slot_id_list_triple copy = *x;
    copy.third = slot_id_list_clone(copy.third);
    return copy;
}
bool slot_id_slot_id_slot_id_list_triple_equal(const struct slot_id_slot_id_slot_id_list_triple *a, const struct slot_id_slot_id_slot_id_list_triple *b) {
    return slot_id_equal(a->first, b->first) && slot_id_equal(a->second, b->second) && slot_id_list_equal(a->third, b->third);
}
int slot_id_slot_id_slot_id_list_triple_compare(const struct slot_id_slot_id_slot_id_list_triple *a, const struct slot_id_slot_id_slot_id_list_triple *b) {
    int order = slot_id_compare(a->first, b->first);
    if (!order) order = slot_id_compare(a->second, b->second);
    return order ? order : slot_id_list_compare(a->third, b->third);
}
struct slot_id_slot_id_slot_id_list_triple_option slot_id_slot_id_slot_id_list_triple_option_clone(struct slot_id_slot_id_slot_id_list_triple_option x) {
    struct slot_id_slot_id_slot_id_list_triple_option copy = x;
    if (copy.some) copy.value = slot_id_slot_id_slot_id_list_triple_clone(&copy.value);
    return copy;
}
bool slot_id_slot_id_slot_id_list_triple_option_equal(struct slot_id_slot_id_slot_id_list_triple_option a, struct slot_id_slot_id_slot_id_list_triple_option b) {
    return a.some == b.some && (!a.some || slot_id_slot_id_slot_id_list_triple_equal(&a.value, &b.value));
}
int slot_id_slot_id_slot_id_list_triple_option_compare(struct slot_id_slot_id_slot_id_list_triple_option a, struct slot_id_slot_id_slot_id_list_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slot_id_slot_id_list_triple_compare(&a.value, &b.value);
}
struct u32_x2_button_metrics_shared_pair u32_x2_button_metrics_shared_pair_clone(const struct u32_x2_button_metrics_shared_pair *x) {
    struct u32_x2_button_metrics_shared_pair copy = *x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool u32_x2_button_metrics_shared_pair_equal(const struct u32_x2_button_metrics_shared_pair *a, const struct u32_x2_button_metrics_shared_pair *b) {
    return u32_x2_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && button_metrics_equal(a->second, b->second)));
}
int u32_x2_button_metrics_shared_pair_compare(const struct u32_x2_button_metrics_shared_pair *a, const struct u32_x2_button_metrics_shared_pair *b) {
    int order = u32_x2_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : button_metrics_compare(a->second, b->second));
}
struct u32_x2_button_metrics_shared_pair_option u32_x2_button_metrics_shared_pair_option_clone(struct u32_x2_button_metrics_shared_pair_option x) {
    struct u32_x2_button_metrics_shared_pair_option copy = x;
    if (copy.some) copy.value = u32_x2_button_metrics_shared_pair_clone(&copy.value);
    return copy;
}
bool u32_x2_button_metrics_shared_pair_option_equal(struct u32_x2_button_metrics_shared_pair_option a, struct u32_x2_button_metrics_shared_pair_option b) {
    return a.some == b.some && (!a.some || u32_x2_button_metrics_shared_pair_equal(&a.value, &b.value));
}
int u32_x2_button_metrics_shared_pair_option_compare(struct u32_x2_button_metrics_shared_pair_option a, struct u32_x2_button_metrics_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x2_button_metrics_shared_pair_compare(&a.value, &b.value);
}
struct owned_text_run_list_owned_text_run_list_mut_pair owned_text_run_list_owned_text_run_list_mut_pair_clone(const struct owned_text_run_list_owned_text_run_list_mut_pair *x) {
    struct owned_text_run_list_owned_text_run_list_mut_pair copy = *x;
    copy.first = owned_text_run_list_clone(copy.first);
    return copy;
}
bool owned_text_run_list_owned_text_run_list_mut_pair_equal(const struct owned_text_run_list_owned_text_run_list_mut_pair *a, const struct owned_text_run_list_owned_text_run_list_mut_pair *b) {
    return owned_text_run_list_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && owned_text_run_list_equal((*a->second), (*b->second))));
}
int owned_text_run_list_owned_text_run_list_mut_pair_compare(const struct owned_text_run_list_owned_text_run_list_mut_pair *a, const struct owned_text_run_list_owned_text_run_list_mut_pair *b) {
    int order = owned_text_run_list_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : owned_text_run_list_compare((*a->second), (*b->second)));
}
struct computed_style_shared_style_box_style_shared_pair computed_style_shared_style_box_style_shared_pair_clone(struct computed_style_shared_style_box_style_shared_pair x) {
    struct computed_style_shared_style_box_style_shared_pair copy = x;
    copy.first = SHARE(copy.first);
    copy.second = SHARE(copy.second);
    return copy;
}
bool computed_style_shared_style_box_style_shared_pair_equal(struct computed_style_shared_style_box_style_shared_pair a, struct computed_style_shared_style_box_style_shared_pair b) {
    return (a.first == b.first || (a.first && b.first && computed_style_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && style_box_style_equal(a.second, b.second)));
}
int computed_style_shared_style_box_style_shared_pair_compare(struct computed_style_shared_style_box_style_shared_pair a, struct computed_style_shared_style_box_style_shared_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : computed_style_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : style_box_style_compare(a.second, b.second));
}
struct computed_style_shared_style_box_style_shared_pair_option computed_style_shared_style_box_style_shared_pair_option_clone(struct computed_style_shared_style_box_style_shared_pair_option x) {
    struct computed_style_shared_style_box_style_shared_pair_option copy = x;
    if (copy.some) copy.value = computed_style_shared_style_box_style_shared_pair_clone(copy.value);
    return copy;
}
bool computed_style_shared_style_box_style_shared_pair_option_equal(struct computed_style_shared_style_box_style_shared_pair_option a, struct computed_style_shared_style_box_style_shared_pair_option b) {
    return a.some == b.some && (!a.some || computed_style_shared_style_box_style_shared_pair_equal(a.value, b.value));
}
int computed_style_shared_style_box_style_shared_pair_option_compare(struct computed_style_shared_style_box_style_shared_pair_option a, struct computed_style_shared_style_box_style_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return computed_style_shared_style_box_style_shared_pair_compare(a.value, b.value);
}
struct slot_id_constraints_pair slot_id_constraints_pair_clone(struct slot_id_constraints_pair x) {
    return x;
}
bool slot_id_constraints_pair_equal(struct slot_id_constraints_pair a, struct slot_id_constraints_pair b) {
    return slot_id_equal(a.first, b.first) && constraints_equal(a.second, b.second);
}
int slot_id_constraints_pair_compare(struct slot_id_constraints_pair a, struct slot_id_constraints_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : constraints_compare(a.second, b.second);
}
struct slot_id_constraints_pair_option slot_id_constraints_pair_option_clone(struct slot_id_constraints_pair_option x) {
    return x;
}
bool slot_id_constraints_pair_option_equal(struct slot_id_constraints_pair_option a, struct slot_id_constraints_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_constraints_pair_equal(a.value, b.value));
}
int slot_id_constraints_pair_option_compare(struct slot_id_constraints_pair_option a, struct slot_id_constraints_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_constraints_pair_compare(a.value, b.value);
}
struct slot_id_option_bool_pair slot_id_option_bool_pair_clone(struct slot_id_option_bool_pair x) {
    return x;
}
bool slot_id_option_bool_pair_equal(struct slot_id_option_bool_pair a, struct slot_id_option_bool_pair b) {
    return slot_id_option_equal(a.first, b.first) && a.second == b.second;
}
int slot_id_option_bool_pair_compare(struct slot_id_option_bool_pair a, struct slot_id_option_bool_pair b) {
    int order = slot_id_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct measurement_core_fault_result measurement_core_fault_result_clone(const struct measurement_core_fault_result *x) {
    return *x;
}
bool measurement_core_fault_result_equal(const struct measurement_core_fault_result *a, const struct measurement_core_fault_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? measurement_equal(a->value, b->value) : core_fault_equal(a->error, b->error);
}
int measurement_core_fault_result_compare(const struct measurement_core_fault_result *a, const struct measurement_core_fault_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? measurement_compare(a->value, b->value) : core_fault_compare(a->error, b->error);
}
struct measurement_core_fault_result_option measurement_core_fault_result_option_clone(struct measurement_core_fault_result_option x) {
    return x;
}
bool measurement_core_fault_result_option_equal(struct measurement_core_fault_result_option a, struct measurement_core_fault_result_option b) {
    return a.some == b.some && (!a.some || measurement_core_fault_result_equal(&a.value, &b.value));
}
int measurement_core_fault_result_option_compare(struct measurement_core_fault_result_option a, struct measurement_core_fault_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return measurement_core_fault_result_compare(&a.value, &b.value);
}
struct owner_block_i64_i64_triple_option_padding_path_pair owner_block_i64_i64_triple_option_padding_path_pair_clone(const struct owner_block_i64_i64_triple_option_padding_path_pair *x) {
    struct owner_block_i64_i64_triple_option_padding_path_pair copy = *x;
    copy.second = padding_path_clone(&copy.second);
    return copy;
}
bool owner_block_i64_i64_triple_option_padding_path_pair_equal(const struct owner_block_i64_i64_triple_option_padding_path_pair *a, const struct owner_block_i64_i64_triple_option_padding_path_pair *b) {
    return owner_block_i64_i64_triple_option_equal(a->first, b->first) && padding_path_equal(&a->second, &b->second);
}
int owner_block_i64_i64_triple_option_padding_path_pair_compare(const struct owner_block_i64_i64_triple_option_padding_path_pair *a, const struct owner_block_i64_i64_triple_option_padding_path_pair *b) {
    int order = owner_block_i64_i64_triple_option_compare(a->first, b->first);
    return order ? order : padding_path_compare(&a->second, &b->second);
}
struct slot_id_owner_block_ref_i64_i64_triple_option_map slot_id_owner_block_ref_i64_i64_triple_option_map_clone(struct slot_id_owner_block_ref_i64_i64_triple_option_map x) {
    struct slot_id_owner_block_ref_i64_i64_triple_option_map copy = COPY(x);
    return copy;
}
bool slot_id_owner_block_ref_i64_i64_triple_option_map_equal(struct slot_id_owner_block_ref_i64_i64_triple_option_map a, struct slot_id_owner_block_ref_i64_i64_triple_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && owner_block_ref_i64_i64_triple_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slot_id_owner_block_ref_i64_i64_triple_option_map_compare(struct slot_id_owner_block_ref_i64_i64_triple_option_map a, struct slot_id_owner_block_ref_i64_i64_triple_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = owner_block_ref_i64_i64_triple_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct owner_block_ref_i64_i64_triple owner_block_ref_i64_i64_triple_clone(struct owner_block_ref_i64_i64_triple x) {
    return x;
}
bool owner_block_ref_i64_i64_triple_equal(struct owner_block_ref_i64_i64_triple a, struct owner_block_ref_i64_i64_triple b) {
    return (a.first == b.first || (a.first && b.first && owner_block_equal(a.first, b.first))) && a.second == b.second && a.third == b.third;
}
int owner_block_ref_i64_i64_triple_compare(struct owner_block_ref_i64_i64_triple a, struct owner_block_ref_i64_i64_triple b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : owner_block_compare(a.first, b.first));
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct owner_block_ref_i64_i64_triple_option owner_block_ref_i64_i64_triple_option_clone(struct owner_block_ref_i64_i64_triple_option x) {
    return x;
}
bool owner_block_ref_i64_i64_triple_option_equal(struct owner_block_ref_i64_i64_triple_option a, struct owner_block_ref_i64_i64_triple_option b) {
    return a.some == b.some && (!a.some || owner_block_ref_i64_i64_triple_equal(a.value, b.value));
}
int owner_block_ref_i64_i64_triple_option_compare(struct owner_block_ref_i64_i64_triple_option a, struct owner_block_ref_i64_i64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owner_block_ref_i64_i64_triple_compare(a.value, b.value);
}
struct slot_id_layout_point_pair_list slot_id_layout_point_pair_list_clone(struct slot_id_layout_point_pair_list x) {
    struct slot_id_layout_point_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_layout_point_pair_list_equal(struct slot_id_layout_point_pair_list a, struct slot_id_layout_point_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_layout_point_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_layout_point_pair_list_compare(struct slot_id_layout_point_pair_list a, struct slot_id_layout_point_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_layout_point_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_layout_point_pair slot_id_layout_point_pair_clone(struct slot_id_layout_point_pair x) {
    return x;
}
bool slot_id_layout_point_pair_equal(struct slot_id_layout_point_pair a, struct slot_id_layout_point_pair b) {
    return slot_id_equal(a.first, b.first) && layout_point_equal(a.second, b.second);
}
int slot_id_layout_point_pair_compare(struct slot_id_layout_point_pair a, struct slot_id_layout_point_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : layout_point_compare(a.second, b.second);
}
struct slot_id_u8_map slot_id_u8_map_clone(struct slot_id_u8_map x) {
    struct slot_id_u8_map copy = COPY(x);
    return copy;
}
bool slot_id_u8_map_equal(struct slot_id_u8_map a, struct slot_id_u8_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slot_id_u8_map_compare(struct slot_id_u8_map a, struct slot_id_u8_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_node_key_option_computed_style_shared_triple node_key_node_key_option_computed_style_shared_triple_clone(struct node_key_node_key_option_computed_style_shared_triple x) {
    struct node_key_node_key_option_computed_style_shared_triple copy = x;
    copy.third = SHARE(copy.third);
    return copy;
}
bool node_key_node_key_option_computed_style_shared_triple_equal(struct node_key_node_key_option_computed_style_shared_triple a, struct node_key_node_key_option_computed_style_shared_triple b) {
    return node_key_equal(a.first, b.first) && node_key_option_equal(a.second, b.second) && (a.third == b.third || (a.third && b.third && computed_style_equal(a.third, b.third)));
}
int node_key_node_key_option_computed_style_shared_triple_compare(struct node_key_node_key_option_computed_style_shared_triple a, struct node_key_node_key_option_computed_style_shared_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = node_key_option_compare(a.second, b.second);
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : computed_style_compare(a.third, b.third));
}
struct measurement_option measurement_option_clone(struct measurement_option x) {
    return x;
}
bool measurement_option_equal(struct measurement_option a, struct measurement_option b) {
    return a.some == b.some && (!a.some || measurement_equal(a.value, b.value));
}
int measurement_option_compare(struct measurement_option a, struct measurement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return measurement_compare(a.value, b.value);
}
struct slot_id_slot_id_pair slot_id_slot_id_pair_clone(struct slot_id_slot_id_pair x) {
    return x;
}
bool slot_id_slot_id_pair_equal(struct slot_id_slot_id_pair a, struct slot_id_slot_id_pair b) {
    return slot_id_equal(a.first, b.first) && slot_id_equal(a.second, b.second);
}
int slot_id_slot_id_pair_compare(struct slot_id_slot_id_pair a, struct slot_id_slot_id_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : slot_id_compare(a.second, b.second);
}
struct slot_id_slot_id_pair_option slot_id_slot_id_pair_option_clone(struct slot_id_slot_id_pair_option x) {
    return x;
}
bool slot_id_slot_id_pair_option_equal(struct slot_id_slot_id_pair_option a, struct slot_id_slot_id_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_slot_id_pair_equal(a.value, b.value));
}
int slot_id_slot_id_pair_option_compare(struct slot_id_slot_id_pair_option a, struct slot_id_slot_id_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slot_id_pair_compare(a.value, b.value);
}
struct slot_id_bool_map slot_id_bool_map_clone(struct slot_id_bool_map x) {
    struct slot_id_bool_map copy = COPY(x);
    return copy;
}
bool slot_id_bool_map_equal(struct slot_id_bool_map a, struct slot_id_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slot_id_bool_map_compare(struct slot_id_bool_map a, struct slot_id_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_list_size_list_pair slot_id_list_size_list_pair_clone(const struct slot_id_list_size_list_pair *x) {
    struct slot_id_list_size_list_pair copy = *x;
    copy.first = slot_id_list_clone(copy.first);
    copy.second = size_list_clone(copy.second);
    return copy;
}
bool slot_id_list_size_list_pair_equal(const struct slot_id_list_size_list_pair *a, const struct slot_id_list_size_list_pair *b) {
    return slot_id_list_equal(a->first, b->first) && size_list_equal(a->second, b->second);
}
int slot_id_list_size_list_pair_compare(const struct slot_id_list_size_list_pair *a, const struct slot_id_list_size_list_pair *b) {
    int order = slot_id_list_compare(a->first, b->first);
    return order ? order : size_list_compare(a->second, b->second);
}
struct slot_id_slice_pair_list slot_id_slice_pair_list_clone(struct slot_id_slice_pair_list x) {
    struct slot_id_slice_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_slice_pair_list_equal(struct slot_id_slice_pair_list a, struct slot_id_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_slice_pair_list_compare(struct slot_id_slice_pair_list a, struct slot_id_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_slice_pair_list_option slot_id_slice_pair_list_option_clone(struct slot_id_slice_pair_list_option x) {
    struct slot_id_slice_pair_list_option copy = x;
    if (copy.some) copy.value = slot_id_slice_pair_list_clone(copy.value);
    return copy;
}
bool slot_id_slice_pair_list_option_equal(struct slot_id_slice_pair_list_option a, struct slot_id_slice_pair_list_option b) {
    return a.some == b.some && (!a.some || slot_id_slice_pair_list_equal(a.value, b.value));
}
int slot_id_slice_pair_list_option_compare(struct slot_id_slice_pair_list_option a, struct slot_id_slice_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_slice_pair_list_compare(a.value, b.value);
}
struct scene_delta_text_ref_scene_delta_text_ref_pair scene_delta_text_ref_scene_delta_text_ref_pair_clone(struct scene_delta_text_ref_scene_delta_text_ref_pair x) {
    return x;
}
bool scene_delta_text_ref_scene_delta_text_ref_pair_equal(struct scene_delta_text_ref_scene_delta_text_ref_pair a, struct scene_delta_text_ref_scene_delta_text_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && scene_delta_text_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && scene_delta_text_equal(a.second, b.second)));
}
int scene_delta_text_ref_scene_delta_text_ref_pair_compare(struct scene_delta_text_ref_scene_delta_text_ref_pair a, struct scene_delta_text_ref_scene_delta_text_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : scene_delta_text_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : scene_delta_text_compare(a.second, b.second));
}
struct scene_delta_text_ref_scene_delta_text_ref_pair_option scene_delta_text_ref_scene_delta_text_ref_pair_option_clone(struct scene_delta_text_ref_scene_delta_text_ref_pair_option x) {
    return x;
}
bool scene_delta_text_ref_scene_delta_text_ref_pair_option_equal(struct scene_delta_text_ref_scene_delta_text_ref_pair_option a, struct scene_delta_text_ref_scene_delta_text_ref_pair_option b) {
    return a.some == b.some && (!a.some || scene_delta_text_ref_scene_delta_text_ref_pair_equal(a.value, b.value));
}
int scene_delta_text_ref_scene_delta_text_ref_pair_option_compare(struct scene_delta_text_ref_scene_delta_text_ref_pair_option a, struct scene_delta_text_ref_scene_delta_text_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_delta_text_ref_scene_delta_text_ref_pair_compare(a.value, b.value);
}
struct constraints_body_font_pair constraints_body_font_pair_clone(struct constraints_body_font_pair x) {
    return x;
}
bool constraints_body_font_pair_equal(struct constraints_body_font_pair a, struct constraints_body_font_pair b) {
    return constraints_equal(a.first, b.first) && body_font_equal(a.second, b.second);
}
int constraints_body_font_pair_compare(struct constraints_body_font_pair a, struct constraints_body_font_pair b) {
    int order = constraints_compare(a.first, b.first);
    return order ? order : body_font_compare(a.second, b.second);
}
struct constraints_body_font_pair_option constraints_body_font_pair_option_clone(struct constraints_body_font_pair_option x) {
    return x;
}
bool constraints_body_font_pair_option_equal(struct constraints_body_font_pair_option a, struct constraints_body_font_pair_option b) {
    return a.some == b.some && (!a.some || constraints_body_font_pair_equal(a.value, b.value));
}
int constraints_body_font_pair_option_compare(struct constraints_body_font_pair_option a, struct constraints_body_font_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return constraints_body_font_pair_compare(a.value, b.value);
}
struct computed_style_option computed_style_option_clone(struct computed_style_option x) {
    struct computed_style_option copy = x;
    if (copy.some) copy.value = computed_style_clone(&copy.value);
    return copy;
}
bool computed_style_option_equal(struct computed_style_option a, struct computed_style_option b) {
    return a.some == b.some && (!a.some || computed_style_equal(&a.value, &b.value));
}
int computed_style_option_compare(struct computed_style_option a, struct computed_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return computed_style_compare(&a.value, &b.value);
}
struct slot_id_set_option slot_id_set_option_clone(struct slot_id_set_option x) {
    struct slot_id_set_option copy = x;
    if (copy.some) copy.value = slot_id_set_clone(copy.value);
    return copy;
}
bool slot_id_set_option_equal(struct slot_id_set_option a, struct slot_id_set_option b) {
    return a.some == b.some && (!a.some || slot_id_set_equal(a.value, b.value));
}
int slot_id_set_option_compare(struct slot_id_set_option a, struct slot_id_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_set_compare(a.value, b.value);
}
struct slot_id_stacking_inputs_pair_list_option slot_id_stacking_inputs_pair_list_option_clone(struct slot_id_stacking_inputs_pair_list_option x) {
    struct slot_id_stacking_inputs_pair_list_option copy = x;
    if (copy.some) copy.value = slot_id_stacking_inputs_pair_list_clone(copy.value);
    return copy;
}
bool slot_id_stacking_inputs_pair_list_option_equal(struct slot_id_stacking_inputs_pair_list_option a, struct slot_id_stacking_inputs_pair_list_option b) {
    return a.some == b.some && (!a.some || slot_id_stacking_inputs_pair_list_equal(a.value, b.value));
}
int slot_id_stacking_inputs_pair_list_option_compare(struct slot_id_stacking_inputs_pair_list_option a, struct slot_id_stacking_inputs_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_stacking_inputs_pair_list_compare(a.value, b.value);
}
struct slot_id_u32_pair_core_fault_result_list slot_id_u32_pair_core_fault_result_list_clone(struct slot_id_u32_pair_core_fault_result_list x) {
    struct slot_id_u32_pair_core_fault_result_list copy = COPY(x);
    return copy;
}
bool slot_id_u32_pair_core_fault_result_list_equal(struct slot_id_u32_pair_core_fault_result_list a, struct slot_id_u32_pair_core_fault_result_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u32_pair_core_fault_result_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_u32_pair_core_fault_result_list_compare(struct slot_id_u32_pair_core_fault_result_list a, struct slot_id_u32_pair_core_fault_result_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u32_pair_core_fault_result_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u32_pair_core_fault_result slot_id_u32_pair_core_fault_result_clone(const struct slot_id_u32_pair_core_fault_result *x) {
    return *x;
}
bool slot_id_u32_pair_core_fault_result_equal(const struct slot_id_u32_pair_core_fault_result *a, const struct slot_id_u32_pair_core_fault_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? slot_id_u32_pair_equal(a->value, b->value) : core_fault_equal(a->error, b->error);
}
int slot_id_u32_pair_core_fault_result_compare(const struct slot_id_u32_pair_core_fault_result *a, const struct slot_id_u32_pair_core_fault_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? slot_id_u32_pair_compare(a->value, b->value) : core_fault_compare(a->error, b->error);
}
struct slot_id_bool_slot_id_option_triple_list slot_id_bool_slot_id_option_triple_list_clone(struct slot_id_bool_slot_id_option_triple_list x) {
    struct slot_id_bool_slot_id_option_triple_list copy = COPY(x);
    return copy;
}
bool slot_id_bool_slot_id_option_triple_list_equal(struct slot_id_bool_slot_id_option_triple_list a, struct slot_id_bool_slot_id_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_bool_slot_id_option_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_bool_slot_id_option_triple_list_compare(struct slot_id_bool_slot_id_option_triple_list a, struct slot_id_bool_slot_id_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_bool_slot_id_option_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_bool_slot_id_option_triple slot_id_bool_slot_id_option_triple_clone(struct slot_id_bool_slot_id_option_triple x) {
    return x;
}
bool slot_id_bool_slot_id_option_triple_equal(struct slot_id_bool_slot_id_option_triple a, struct slot_id_bool_slot_id_option_triple b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second && slot_id_option_equal(a.third, b.third);
}
int slot_id_bool_slot_id_option_triple_compare(struct slot_id_bool_slot_id_option_triple a, struct slot_id_bool_slot_id_option_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slot_id_option_compare(a.third, b.third);
}
struct slot_id_bool_slot_id_option_pair_option_pair_list slot_id_bool_slot_id_option_pair_option_pair_list_clone(struct slot_id_bool_slot_id_option_pair_option_pair_list x) {
    struct slot_id_bool_slot_id_option_pair_option_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_bool_slot_id_option_pair_option_pair_list_equal(struct slot_id_bool_slot_id_option_pair_option_pair_list a, struct slot_id_bool_slot_id_option_pair_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_bool_slot_id_option_pair_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_bool_slot_id_option_pair_option_pair_list_compare(struct slot_id_bool_slot_id_option_pair_option_pair_list a, struct slot_id_bool_slot_id_option_pair_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_bool_slot_id_option_pair_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_slot_id_option_pair bool_slot_id_option_pair_clone(struct bool_slot_id_option_pair x) {
    return x;
}
bool bool_slot_id_option_pair_equal(struct bool_slot_id_option_pair a, struct bool_slot_id_option_pair b) {
    return a.first == b.first && slot_id_option_equal(a.second, b.second);
}
int bool_slot_id_option_pair_compare(struct bool_slot_id_option_pair a, struct bool_slot_id_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slot_id_option_compare(a.second, b.second);
}
struct bool_slot_id_option_pair_option bool_slot_id_option_pair_option_clone(struct bool_slot_id_option_pair_option x) {
    return x;
}
bool bool_slot_id_option_pair_option_equal(struct bool_slot_id_option_pair_option a, struct bool_slot_id_option_pair_option b) {
    return a.some == b.some && (!a.some || bool_slot_id_option_pair_equal(a.value, b.value));
}
int bool_slot_id_option_pair_option_compare(struct bool_slot_id_option_pair_option a, struct bool_slot_id_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_slot_id_option_pair_compare(a.value, b.value);
}
struct slot_id_bool_slot_id_option_pair_option_pair slot_id_bool_slot_id_option_pair_option_pair_clone(const struct slot_id_bool_slot_id_option_pair_option_pair *x) {
    return *x;
}
bool slot_id_bool_slot_id_option_pair_option_pair_equal(const struct slot_id_bool_slot_id_option_pair_option_pair *a, const struct slot_id_bool_slot_id_option_pair_option_pair *b) {
    return slot_id_equal(a->first, b->first) && bool_slot_id_option_pair_option_equal(a->second, b->second);
}
int slot_id_bool_slot_id_option_pair_option_pair_compare(const struct slot_id_bool_slot_id_option_pair_option_pair *a, const struct slot_id_bool_slot_id_option_pair_option_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : bool_slot_id_option_pair_option_compare(a->second, b->second);
}
struct slot_id_plan_value_x3_pair slot_id_plan_value_x3_pair_clone(const struct slot_id_plan_value_x3_pair *x) {
    struct slot_id_plan_value_x3_pair copy = *x;
    copy.second = plan_value_x3_clone(&copy.second);
    return copy;
}
bool slot_id_plan_value_x3_pair_equal(const struct slot_id_plan_value_x3_pair *a, const struct slot_id_plan_value_x3_pair *b) {
    return slot_id_equal(a->first, b->first) && plan_value_x3_equal(&a->second, &b->second);
}
int slot_id_plan_value_x3_pair_compare(const struct slot_id_plan_value_x3_pair *a, const struct slot_id_plan_value_x3_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : plan_value_x3_compare(&a->second, &b->second);
}
struct slot_id_plan_value_x3_pair_option slot_id_plan_value_x3_pair_option_clone(struct slot_id_plan_value_x3_pair_option x) {
    struct slot_id_plan_value_x3_pair_option copy = x;
    if (copy.some) copy.value = slot_id_plan_value_x3_pair_clone(&copy.value);
    return copy;
}
bool slot_id_plan_value_x3_pair_option_equal(struct slot_id_plan_value_x3_pair_option a, struct slot_id_plan_value_x3_pair_option b) {
    return a.some == b.some && (!a.some || slot_id_plan_value_x3_pair_equal(&a.value, &b.value));
}
int slot_id_plan_value_x3_pair_option_compare(struct slot_id_plan_value_x3_pair_option a, struct slot_id_plan_value_x3_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_id_plan_value_x3_pair_compare(&a.value, &b.value);
}
struct slot_id_u32_u32_triple_list slot_id_u32_u32_triple_list_clone(struct slot_id_u32_u32_triple_list x) {
    struct slot_id_u32_u32_triple_list copy = COPY(x);
    return copy;
}
bool slot_id_u32_u32_triple_list_equal(struct slot_id_u32_u32_triple_list a, struct slot_id_u32_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_u32_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_u32_u32_triple_list_compare(struct slot_id_u32_u32_triple_list a, struct slot_id_u32_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_u32_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_u32_u32_triple slot_id_u32_u32_triple_clone(struct slot_id_u32_u32_triple x) {
    return x;
}
bool slot_id_u32_u32_triple_equal(struct slot_id_u32_u32_triple a, struct slot_id_u32_u32_triple b) {
    return slot_id_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int slot_id_u32_u32_triple_compare(struct slot_id_u32_u32_triple a, struct slot_id_u32_u32_triple b) {
    int order = slot_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct named_row_list named_row_list_clone(struct named_row_list x) {
    struct named_row_list copy = COPY(x);
    return copy;
}
bool named_row_list_equal(struct named_row_list a, struct named_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(named_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int named_row_list_compare(struct named_row_list a, struct named_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = named_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_kind_list layout_kind_list_clone(struct layout_kind_list x) {
    struct layout_kind_list copy = COPY(x);
    return copy;
}
bool layout_kind_list_equal(struct layout_kind_list a, struct layout_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int layout_kind_list_compare(struct layout_kind_list a, struct layout_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int button_key_order(const void *a, const void *b) {
    return button_key_compare(&(*(const struct button_key *)a), &(*(const struct button_key *)b));
}
int slot_id_order(const void *a, const void *b) {
    return slot_id_compare((*(const struct slot_id *)a), (*(const struct slot_id *)b));
}
int style_prop_id_bool_u64_triple_order(const void *a, const void *b) {
    return style_prop_id_bool_u64_triple_compare((*(const struct style_prop_id_bool_u64_triple *)a), (*(const struct style_prop_id_bool_u64_triple *)b));
}
int style_prop_id_bool_pair_order(const void *a, const void *b) {
    return style_prop_id_bool_pair_compare((*(const struct style_prop_id_bool_pair *)a), (*(const struct style_prop_id_bool_pair *)b));
}
int slot_id_u32_pair_order(const void *a, const void *b) {
    return slot_id_u32_pair_compare((*(const struct slot_id_u32_pair *)a), (*(const struct slot_id_u32_pair *)b));
}
static bool grid_layout_seam_monospace_as_text_measurer__receipt(void *self, struct slice text, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
static bool grid_layout_seam_monospace_as_text_measurer__field_receipt(void *self, bool multiline, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
static bool grid_layout_seam_monospace_as_text_measurer__unwrapped(void *self, struct slice text, struct measure_font size, int32_t available, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
static bool grid_layout_seam_monospace_as_text_measurer__min_content(void *self, struct slice text, struct measure_font size, struct measurement *out, struct core_fault *error);
static bool grid_layout_seam_monospace_as_text_measurer__point_geometry(void *self);

static bool grid_layout_seam_monospace_as_text_measurer__receipt(void *self, struct slice text, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    return grid_layout_seam_monospace_receipt(self, text, size, width, out, error);
}

static bool grid_layout_seam_monospace_as_text_measurer__field_receipt(void *self, bool multiline, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    return grid_layout_seam_monospace_field_receipt(self, multiline, size, width, out, error);
}

static bool grid_layout_seam_monospace_as_text_measurer__unwrapped(void *self, struct slice text, struct measure_font size, int32_t available, struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    return grid_layout_seam_monospace_unwrapped(self, text, size, available, out, error);
}

static bool grid_layout_seam_monospace_as_text_measurer__min_content(void *self, struct slice text, struct measure_font size, struct measurement *out, struct core_fault *error) {
    return grid_layout_seam_monospace_min_content(self, text, size, out, error);
}

static bool grid_layout_seam_monospace_as_text_measurer__point_geometry(void *self) {
    return grid_layout_seam_monospace_point_geometry(self);
}

struct text_measurer grid_layout_seam_monospace_as_text_measurer(const struct grid_layout_seam_monospace *self) {
    return (struct text_measurer){
        .self = (void *)self,
        .receipt = grid_layout_seam_monospace_as_text_measurer__receipt,
        .field_receipt = grid_layout_seam_monospace_as_text_measurer__field_receipt,
        .unwrapped = grid_layout_seam_monospace_as_text_measurer__unwrapped,
        .min_content = grid_layout_seam_monospace_as_text_measurer__min_content,
        .point_geometry = grid_layout_seam_monospace_as_text_measurer__point_geometry,
    };
}

static bool platform_text_as_text_measurer__receipt(void *self, struct slice text, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
static bool platform_text_as_text_measurer__field_receipt(void *self, bool multiline, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
static bool platform_text_as_text_measurer__unwrapped(void *self, struct slice text, struct measure_font size, int32_t available, struct measurement_f32_x3_option_pair *out, struct core_fault *error);
static bool platform_text_as_text_measurer__min_content(void *self, struct slice text, struct measure_font size, struct measurement *out, struct core_fault *error);
static bool platform_text_as_text_measurer__point_geometry(void *self);

static bool platform_text_as_text_measurer__receipt(void *self, struct slice text, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    return platform_text_receipt(self, text, size, width, out, error);
}

static bool platform_text_as_text_measurer__field_receipt(void *self, bool multiline, struct measure_font size, int32_t width, struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    return platform_text_field_receipt(self, multiline, size, width, out, error);
}

static bool platform_text_as_text_measurer__unwrapped(void *self, struct slice text, struct measure_font size, int32_t available, struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    return platform_text_unwrapped(self, text, size, available, out, error);
}

static bool platform_text_as_text_measurer__min_content(void *self, struct slice text, struct measure_font size, struct measurement *out, struct core_fault *error) {
    return platform_text_min_content(self, text, size, out, error);
}

static bool platform_text_as_text_measurer__point_geometry(void *self) {
    return platform_text_point_geometry(self);
}

struct text_measurer platform_text_as_text_measurer(const struct platform_text *self) {
    return (struct text_measurer){
        .self = (void *)self,
        .receipt = platform_text_as_text_measurer__receipt,
        .field_receipt = platform_text_as_text_measurer__field_receipt,
        .unwrapped = platform_text_as_text_measurer__unwrapped,
        .min_content = platform_text_as_text_measurer__min_content,
        .point_geometry = platform_text_as_text_measurer__point_geometry,
    };
}

static bool subscribed_as_insets_readers__mark(void *self, struct slot_id id, const struct computed_style *before, const struct computed_style *after, struct txn_journal *j, struct core_fault *error);
static void subscribed_as_insets_readers__restore(void *self, struct slot_id id, uint8_t before, uint8_t after);
static bool subscribed_as_insets_readers__reading(void *self, uint8_t edges, struct slot_id_list *out, struct core_fault *error);

static bool subscribed_as_insets_readers__mark(void *self, struct slot_id id, const struct computed_style *before, const struct computed_style *after, struct txn_journal *j, struct core_fault *error) {
    return subscribed_mark(self, id, before, after, j, error);
}

static void subscribed_as_insets_readers__restore(void *self, struct slot_id id, uint8_t before, uint8_t after) {
    subscribed_restore(self, id, before, after);
}

static bool subscribed_as_insets_readers__reading(void *self, uint8_t edges, struct slot_id_list *out, struct core_fault *error) {
    return subscribed_reading(self, edges, out, error);
}

struct insets_readers subscribed_as_insets_readers(const struct subscribed *self) {
    return (struct insets_readers){
        .self = (void *)self,
        .mark = subscribed_as_insets_readers__mark,
        .restore = subscribed_as_insets_readers__restore,
        .reading = subscribed_as_insets_readers__reading,
    };
}

static struct u16_columns_value_pair_list core_columns_rows_as_set__rows(void *self);
static const struct columns_value *core_columns_rows_as_set__get(void *self, uint16_t column);
static bool core_columns_rows_as_set__same(void *self, struct set *other);
static size_t core_columns_rows_as_set__bytes(void *self);
static void core_columns_rows_as_set__encode(void *self, struct u8_list *bytes);

static struct u16_columns_value_pair_list core_columns_rows_as_set__rows(void *self) {
    return core_columns_rows_rows(self);
}

static const struct columns_value *core_columns_rows_as_set__get(void *self, uint16_t column) {
    return core_columns_rows_get(self, column);
}

static bool core_columns_rows_as_set__same(void *self, struct set *other) {
    return core_columns_rows_same(self, other);
}

static size_t core_columns_rows_as_set__bytes(void *self) {
    return core_columns_rows_bytes(self);
}

static void core_columns_rows_as_set__encode(void *self, struct u8_list *bytes) {
    core_columns_rows_encode(self, bytes);
}

struct set core_columns_rows_as_set(const struct core_columns_rows *self) {
    return (struct set){
        .self = (void *)self,
        .rows = core_columns_rows_as_set__rows,
        .get = core_columns_rows_as_set__get,
        .same = core_columns_rows_as_set__same,
        .bytes = core_columns_rows_as_set__bytes,
        .encode = core_columns_rows_as_set__encode,
    };
}

static bool columns_staged_as_properties_change__apply(void *self, struct core_styles_retained *record, struct core_fault *error);
static struct slice_option columns_staged_as_properties_change__refused(void *self);
static struct u16_columns_value_ref_pair_option columns_staged_as_properties_change__column(void *self);

static bool columns_staged_as_properties_change__apply(void *self, struct core_styles_retained *record, struct core_fault *error) {
    return columns_staged_apply(self, record, error);
}

static struct slice_option columns_staged_as_properties_change__refused(void *self) {
    return columns_staged_refused(self);
}

static struct u16_columns_value_ref_pair_option columns_staged_as_properties_change__column(void *self) {
    return columns_staged_column(self);
}

struct properties_change columns_staged_as_properties_change(const struct columns_staged *self) {
    return (struct properties_change){
        .self = (void *)self,
        .apply = columns_staged_as_properties_change__apply,
        .refused = columns_staged_as_properties_change__refused,
        .column = columns_staged_as_properties_change__column,
    };
}

static uint8_t columns_carried_as_styles_part__bit(void *self);
static bool columns_carried_as_styles_part__same(void *self, struct styles_part *other);
static uint64_t columns_carried_as_styles_part__digest(void *self);
static size_t columns_carried_as_styles_part__bytes(void *self);
static void columns_carried_as_styles_part__encode(void *self, struct u8_list *bytes);

static uint8_t columns_carried_as_styles_part__bit(void *self) {
    return columns_carried_bit(self);
}

static bool columns_carried_as_styles_part__same(void *self, struct styles_part *other) {
    return columns_carried_same(self, other);
}

static uint64_t columns_carried_as_styles_part__digest(void *self) {
    return columns_carried_digest(self);
}

static size_t columns_carried_as_styles_part__bytes(void *self) {
    return columns_carried_bytes(self);
}

static void columns_carried_as_styles_part__encode(void *self, struct u8_list *bytes) {
    columns_carried_encode(self, bytes);
}

struct styles_part columns_carried_as_styles_part(const struct columns_carried *self) {
    return (struct styles_part){
        .self = (void *)self,
        .kind = ANY_COLUMNS_CARRIED,
        .bit = columns_carried_as_styles_part__bit,
        .same = columns_carried_as_styles_part__same,
        .digest = columns_carried_as_styles_part__digest,
        .bytes = columns_carried_as_styles_part__bytes,
        .encode = columns_carried_as_styles_part__encode,
    };
}

static uint8_t map_part_u32_as_styles_part__bit(void *self);
static bool map_part_u32_as_styles_part__same(void *self, struct styles_part *other);
static uint64_t map_part_u32_as_styles_part__digest(void *self);
static size_t map_part_u32_as_styles_part__bytes(void *self);
static void map_part_u32_as_styles_part__encode(void *self, struct u8_list *bytes);

static uint8_t map_part_u32_as_styles_part__bit(void *self) {
    return map_part_u32_bit(self);
}

static bool map_part_u32_as_styles_part__same(void *self, struct styles_part *other) {
    return map_part_u32_same(self, other);
}

static uint64_t map_part_u32_as_styles_part__digest(void *self) {
    return map_part_u32_digest(self);
}

static size_t map_part_u32_as_styles_part__bytes(void *self) {
    return map_part_u32_bytes(self);
}

static void map_part_u32_as_styles_part__encode(void *self, struct u8_list *bytes) {
    map_part_u32_encode(self, bytes);
}

struct styles_part map_part_u32_as_styles_part(const struct map_part_u32 *self) {
    return (struct styles_part){
        .self = (void *)self,
        .kind = ANY_MAP_PART_U32,
        .bit = map_part_u32_as_styles_part__bit,
        .same = map_part_u32_as_styles_part__same,
        .digest = map_part_u32_as_styles_part__digest,
        .bytes = map_part_u32_as_styles_part__bytes,
        .encode = map_part_u32_as_styles_part__encode,
    };
}

static uint8_t map_part_u32_x2_as_styles_part__bit(void *self);
static bool map_part_u32_x2_as_styles_part__same(void *self, struct styles_part *other);
static uint64_t map_part_u32_x2_as_styles_part__digest(void *self);
static size_t map_part_u32_x2_as_styles_part__bytes(void *self);
static void map_part_u32_x2_as_styles_part__encode(void *self, struct u8_list *bytes);

static uint8_t map_part_u32_x2_as_styles_part__bit(void *self) {
    return map_part_u32_x2_bit(self);
}

static bool map_part_u32_x2_as_styles_part__same(void *self, struct styles_part *other) {
    return map_part_u32_x2_same(self, other);
}

static uint64_t map_part_u32_x2_as_styles_part__digest(void *self) {
    return map_part_u32_x2_digest(self);
}

static size_t map_part_u32_x2_as_styles_part__bytes(void *self) {
    return map_part_u32_x2_bytes(self);
}

static void map_part_u32_x2_as_styles_part__encode(void *self, struct u8_list *bytes) {
    map_part_u32_x2_encode(self, bytes);
}

struct styles_part map_part_u32_x2_as_styles_part(const struct map_part_u32_x2 *self) {
    return (struct styles_part){
        .self = (void *)self,
        .kind = ANY_MAP_PART_U32_X2,
        .bit = map_part_u32_x2_as_styles_part__bit,
        .same = map_part_u32_x2_as_styles_part__same,
        .digest = map_part_u32_x2_as_styles_part__digest,
        .bytes = map_part_u32_x2_as_styles_part__bytes,
        .encode = map_part_u32_x2_as_styles_part__encode,
    };
}
