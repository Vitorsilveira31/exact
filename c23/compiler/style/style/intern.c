// kernel/style/src/style/intern.rs
#include "../style.h"

enum : size_t { SHRINK_MIN_CAP = 64 };
enum : size_t { SCRATCH_KEEP_CAP = 1024 };


// intern.rs:20-28
struct intern_table_u8_list_style_style_calc_entry intern_table_u8_list_style_style_calc_entry_new(void) {
    return (struct intern_table_u8_list_style_style_calc_entry){.scratch = codec_writer_new()};
}

// intern.rs:39-58
struct style_intern_value_u8_list_style_style_calc_entry *
intern_table_u8_list_style_style_calc_entry_insert_locked(
    struct intern_table_u8_list_style_style_calc_entry *t,
    struct intern_table_u8_list_style_style_calc_entry *table, struct u8_list key,
    struct style_style_calc_entry value) {
    // IDs are never reused: a released raw handle cannot alias a new value.
    if (t->next == SIZE_MAX)
        UNREACHABLE("calculation handle space");
    t->next++;
    if (t->next > SIZE_MAX >> 3)
        UNREACHABLE("calculation handle space");
    struct style_intern_value_u8_list_style_style_calc_entry *entry =
        BOX((struct style_intern_value_u8_list_style_style_calc_entry){
            .id = t->next,
            .key = u8_list_clone(key),
            .value = value,
            .table = table,
        });
    u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_put(&t->keys, key, entry);
    size_style_intern_value_u8_list_style_style_calc_entry_shared_map_put(&t->ids, entry->id, entry);
    size_t peak = t->peak > t->keys.count ? t->peak : t->keys.count;
    t->peak = peak > t->ids.count ? peak : t->ids.count;
    return entry;
}

// intern.rs:73-90
struct style_intern_value_u8_list_style_style_calc_entry *
intern_table_u8_list_style_style_calc_entry_intern_encoded(
    struct intern_table_u8_list_style_style_calc_entry *table, struct style_style_calc_entry value,
    void (*encode)(void *context, const struct style_style_calc_entry *, struct codec_writer *),
    void *context) {
    codec_writer_clear(&table->scratch);
    encode(context, &value, &table->scratch);
    struct style_intern_value_u8_list_style_style_calc_entry **found =
        u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_get(
            table->keys, codec_writer_as_slice(&table->scratch));
    struct style_intern_value_u8_list_style_style_calc_entry *entry = found ? *found : nullptr;
    if (!entry)
        entry = intern_table_u8_list_style_style_calc_entry_insert_locked(
            table, table, u8_list_clone(codec_writer_as_slice(&table->scratch)), value);
    if (codec_writer_len(&table->scratch) > SCRATCH_KEEP_CAP)
        table->scratch = codec_writer_new();
    return entry;
}

// intern.rs:102-126
void style_intern_value_u8_list_style_style_calc_entry_drop(
    struct style_intern_value_u8_list_style_style_calc_entry *self) {
    struct intern_table_u8_list_style_style_calc_entry *t = self->table;
    // Another thread may have interned the key after our last owner dropped.
    struct style_intern_value_u8_list_style_style_calc_entry **owner =
        u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_get(t->keys, self->key);
    if (owner && *owner == self)
        u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_remove(&t->keys, self->key,
                                                                                    nullptr);
    size_style_intern_value_u8_list_style_style_calc_entry_shared_map_remove(&t->ids, self->id, nullptr);
    if (t->keys.count == 0 && t->ids.count == 0) {
        t->peak = 0;
        t->scratch = codec_writer_new();
    } else {
        size_t live = t->keys.count > t->ids.count ? t->keys.count : t->ids.count;
        if (t->peak > SHRINK_MIN_CAP && live <= t->peak / 4)
            t->peak = live;
    }
}
