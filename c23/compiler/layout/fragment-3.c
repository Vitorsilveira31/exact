// layout/api/src/fragment.rs
#include "../layout-block/layout-block.h"

// fragment.rs:214-221, 1270-1278: `Steps` of an iterator takes one value and drops it. No list
// value has a `Drop` with an effect, so a step only counts the values that are left.
struct list_steps {
    uint32_t left;
};

static bool list_steps_step(void *self) {
    struct list_steps *steps = self;
    if (!steps->left)
        return false;
    steps->left--;
    return true;
}

// The steps of a list of `count` values: a boxed iterator over all of them.
static struct fragment_steps *list_steps_box(uint32_t count) {
    struct list_steps *steps = BOX((struct list_steps){count});
    return BOX((struct fragment_steps){steps, list_steps_step});
}

// fragment.rs:1270-1278: a list of at most eight is freed here.
static struct fragment_steps *steps_of_count(uint32_t count) {
    if (count <= 8)
        return nullptr;
    return list_steps_box(count);
}

// fragment.rs:545-549
void fragment_storage_retire_values(struct fragment_storage *self, struct line_record_list values) {
    struct fragment_steps *steps = fragment_steps_of_line_record(values);
    if (steps)
        fragment_pending_push_back(&self->pending,
                                   (struct fragment_release){FRAGMENT_RELEASE_ITEMS, .items = steps});
}

// fragment.rs:900-907
void fragment_arena_retire_values_cached_run(const struct fragment_arena *self,
                                             struct cached_run_list values) {
    struct fragment_steps *steps = fragment_steps_of_cached_run(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_items_item_list(const struct fragment_arena *self,
                                                  struct items_item_list_list values) {
    struct fragment_steps *steps = fragment_steps_of_items_item_list(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_line_record(const struct fragment_arena *self,
                                              struct line_record_list values) {
    struct fragment_steps *steps = fragment_steps_of_line_record(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_lru_slot(const struct fragment_arena *self, struct lru_slot_list values) {
    struct fragment_steps *steps = fragment_steps_of_lru_slot(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_node_key_fragment_id_pair(const struct fragment_arena *self,
                                                            struct node_key_fragment_id_pair_list values) {
    struct fragment_steps *steps = fragment_steps_of_node_key_fragment_id_pair(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_node_key_shape_input_pair(const struct fragment_arena *self,
                                                            struct node_key_shape_input_pair_list values) {
    struct fragment_steps *steps = fragment_steps_of_node_key_shape_input_pair(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_node_key_u32_pair(const struct fragment_arena *self,
                                                    struct node_key_u32_pair_list values) {
    struct fragment_steps *steps = fragment_steps_of_node_key_u32_pair(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_node_key_u32_pair_size_pair(
    const struct fragment_arena *self, struct node_key_u32_pair_size_pair_list values) {
    struct fragment_steps *steps = fragment_steps_of_node_key_u32_pair_size_pair(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_prepared_core_shared(const struct fragment_arena *self,
                                                       struct prepared_core_shared_list values) {
    struct fragment_steps *steps = fragment_steps_of_prepared_core_shared(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_shape_input(const struct fragment_arena *self,
                                              struct shape_input_list values) {
    struct fragment_steps *steps = fragment_steps_of_shape_input(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_shape_input_shaped_run_shared_shape_failure_result_option_pair(
    const struct fragment_arena *self,
    struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list values) {
    struct fragment_steps *steps =
        fragment_steps_of_shape_input_shaped_run_shared_shape_failure_result_option_pair(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:900-907
void fragment_arena_retire_values_style_text_style(const struct fragment_arena *self,
                                                   struct style_text_style_list values) {
    struct fragment_steps *steps = fragment_steps_of_style_text_style(values);
    if (steps)
        fragment_arena_queue(self, steps);
}

// fragment.rs:911-915: a shorter list is dropped by its holder, as any list is.
void fragment_arena_retire_list_glyph_list(const struct fragment_arena *self, struct glyph_list_list list) {
    if (list.count > 8)
        fragment_arena_queue(self, list_steps_box(list.count));
}

// fragment.rs:911-915: a shorter list is dropped by its holder, as any list is.
void fragment_arena_retire_list_prepared_core_shared(const struct fragment_arena *self,
                                                     struct prepared_core_shared_list list) {
    if (list.count > 8)
        fragment_arena_queue(self, list_steps_box(list.count));
}

// fragment.rs:911-915: a shorter list is dropped by its holder, as any list is.
void fragment_arena_retire_list_text_pieces_piece(const struct fragment_arena *self,
                                                  struct text_pieces_piece_list list) {
    if (list.count > 8)
        fragment_arena_queue(self, list_steps_box(list.count));
}

// fragment.rs:1074-1094
struct lines_id_option fragment_arena_poll_lines(const struct fragment_arena *self,
                                                 struct line_intern *lookup, struct job_budget *budget) {
    // The lookup takes the arena it began in at its first poll (`began_in`); its drop gives the lines
    // back to that arena.
    if (!lookup->within)
        lookup->within = self->store;
    struct fragment_storage *store = self->store;
    if (!store->lines)
        store->lines = BOX(interned_lines_as_line_table(BOX(interned_lines_default())));
    struct lines_id_option id = store->lines->poll(store->lines->self, lookup, budget);
    if (!id.some)
        return (struct lines_id_option){};
    // An equal list was held already: the offered one goes a line a step.
    struct line_record_list_option offered = line_intern_take_records(lookup);
    if (offered.some)
        fragment_storage_retire_values(store, offered.value);
    return id;
}

// fragment.rs:1095-1102
struct line_record_list *fragment_arena_lines(const struct fragment_arena *self, struct lines_id id) {
    struct line_table *table = self->store->lines;
    struct line_record_list *records = table ? table->records(table->self, id.value) : nullptr;
    if (!records)
        panic(TEXT("unknown lines"));
    return records;
}

// fragment.rs:1103-1105
struct slice fragment_arena_with_lines(const struct fragment_arena *self, struct lines_id id,
                                       struct slice (*read)(void *context, struct line_record_list),
                                       void *context) {
    return read(context, *fragment_arena_lines(self, id));
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_cached_run(struct cached_run_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_items_item_list(struct items_item_list_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_line_record(struct line_record_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_lru_slot(struct lru_slot_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_node_key_fragment_id_pair(
    struct node_key_fragment_id_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_node_key_shape_input_pair(
    struct node_key_shape_input_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_node_key_u32_pair(struct node_key_u32_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_node_key_u32_pair_size_pair(
    struct node_key_u32_pair_size_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_prepared_core_shared(struct prepared_core_shared_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_shape_input(struct shape_input_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_shape_input_shaped_run_shared_shape_failure_result_option_pair(
    struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_style_text_style(struct style_text_style_list values) {
    return steps_of_count(values.count);
}
