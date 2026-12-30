// engine/core/src/slot.rs: tables of fixed pages of rows, which keep a row in place, written once for
// every type of row. A new page is all zeroes, which is the default of every row here.
#include "core.h"

// Every `core_slot_pages_…` is this list of pages, each null or an array of `SLOT_PAGE_SIZE` rows.
struct [[gnu::may_alias]] slot_pages {
    struct {
        char **at;
        uint32_t count, room;
    } pages;
};

static void *row(const void *table, uint32_t slot, size_t size) {
    const struct slot_pages *self = table;
    size_t page = slot / SLOT_PAGE_SIZE;
    if (page >= self->pages.count || !self->pages.at[page])
        return nullptr;
    return self->pages.at[page] + slot % SLOT_PAGE_SIZE * size;
}

static bool ensure(void *table, uint32_t slot, size_t size, struct core_fault *error) {
    struct slot_pages *self = table;
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){CORE_FAULT_ALLOCATION_REFUSED};
        return false;
    }
    size_t page = slot / SLOT_PAGE_SIZE;
    while (self->pages.count <= page)
        PUSH(&self->pages, nullptr);
    if (!self->pages.at[page])
        self->pages.at[page] = allocate(SLOT_PAGE_SIZE * size);
    return true;
}

static bool discard(void *table, uint32_t slot, struct core_fault *error) {
    struct slot_pages *self = table;
    size_t page = slot / SLOT_PAGE_SIZE;
    if (page >= self->pages.count || !self->pages.at[page]) {
        *error = (struct core_fault){CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    self->pages.at[page] = nullptr;
    return true;
}

// Drops trailing holes. True when indexes beside the pages can shrink too.
static bool trim(void *table) {
    struct slot_pages *self = table;
    while (self->pages.count && !self->pages.at[self->pages.count - 1])
        self->pages.count--;
    if (self->pages.count && (self->pages.room <= 8 || self->pages.count * 4 > self->pages.room))
        return false;
    self->pages.at = copied(self->pages.at, self->pages.count * sizeof *self->pages.at);
    self->pages.room = self->pages.count;
    return true;
}

// Drops every page of a table that a turn made larger than two, when no entry needs to survive.
static void release_if_bulk(void *table) {
    struct slot_pages *self = table;
    uint32_t held = 0;
    EACH (page, self->pages)
        held += *page != nullptr;
    if (held > 2)
        self->pages = (typeof(self->pages)){};
}

// ---- The functions of each table ----------------------------------------------------------------

#define PAGES(name) struct core_slot_pages_##name
#define ROWS(name, ROW)                                                                            \
    PAGES(name) core_slot_pages_##name##_default(void) {                                           \
        return (PAGES(name)){};                                                                    \
    }                                                                                              \
    bool core_slot_pages_##name##_ensure(PAGES(name) * self, uint32_t slot, struct core_fault *error) { \
        return ensure(self, slot, sizeof(ROW), error);                                             \
    }                                                                                              \
    ROW *core_slot_pages_##name##_get_mut(PAGES(name) * self, uint32_t slot) {                     \
        return row(self, slot, sizeof(ROW));                                                       \
    }
// A row read as a copy.
#define GET_ROW(name, ROW)                                                                         \
    ROW##_option core_slot_pages_##name##_get(const PAGES(name) * self, uint32_t slot) {           \
        const ROW *found = row(self, slot, sizeof(ROW));                                           \
        return found ? (ROW##_option){true, *found} : (ROW##_option){};                            \
    }
#define DISCARD_PAGE(name)                                                                         \
    bool core_slot_pages_##name##_discard_page(PAGES(name) * self, uint32_t slot, struct core_fault *error) { \
        return discard(self, slot, error);                                                         \
    }
#define TRIM(name)                                                                                 \
    bool core_slot_pages_##name##_trim(PAGES(name) * self) {                                       \
        return trim(self);                                                                         \
    }
#define RELEASE_IF_BULK(name)                                                                      \
    void core_slot_pages_##name##_release_if_bulk(PAGES(name) * self) {                            \
        release_if_bulk(self);                                                                     \
    }

ROWS(meta, struct meta)
GET_ROW(meta, struct meta)
DISCARD_PAGE(meta)

ROWS(door_ticket, struct door_ticket)
DISCARD_PAGE(door_ticket)
const struct door_ticket *core_slot_pages_door_ticket_get(const struct core_slot_pages_door_ticket *self,
                                                          uint32_t slot) {
    return row(self, slot, sizeof(struct door_ticket));
}

ROWS(touch_stamp, struct touch_stamp)
GET_ROW(touch_stamp, struct touch_stamp)
RELEASE_IF_BULK(touch_stamp)

ROWS(u32_layout_row_pair_option, struct u32_layout_row_pair_option)
GET_ROW(u32_layout_row_pair_option, struct u32_layout_row_pair_option)
DISCARD_PAGE(u32_layout_row_pair_option)
TRIM(u32_layout_row_pair_option)

ROWS(u32_scene_delta_text_properties_properties_pair_pair_option,
     struct u32_scene_delta_text_properties_properties_pair_pair_option)
GET_ROW(u32_scene_delta_text_properties_properties_pair_pair_option,
        struct u32_scene_delta_text_properties_properties_pair_pair_option)
DISCARD_PAGE(u32_scene_delta_text_properties_properties_pair_pair_option)
TRIM(u32_scene_delta_text_properties_properties_pair_pair_option)

ROWS(u32_size_pair_option, struct u32_size_pair_option)
GET_ROW(u32_size_pair_option, struct u32_size_pair_option)
RELEASE_IF_BULK(u32_size_pair_option)

ROWS(u32_u32_str_id_option_pair_pair_option, struct u32_u32_str_id_option_pair_pair_option)
GET_ROW(u32_u32_str_id_option_pair_pair_option, struct u32_u32_str_id_option_pair_pair_option)

// ---- Columns: tables whose rows are a generation and a value -----------------------------------

#define COLUMN(name) struct paged_column_##name
#define CELL(name) struct u32_##name##_pair_option
#define CELL_OF(name, self, id) ((CELL(name) *)row(&(self)->rows, (id).slot, sizeof(CELL(name))))
// The value of a slot when it is still that of the same generation.
#define VALUES(name, VALUE)                                                                        \
    static VALUE *value_of_##name(const COLUMN(name) * self, struct slot_id id) {                  \
        CELL(name) *cell = CELL_OF(name, self, id);                                                \
        return cell && cell->some && cell->value.first == id.generation ? &cell->value.second : nullptr; \
    }                                                                                              \
    COLUMN(name) paged_column_##name##_default(void) {                                             \
        return (COLUMN(name)){};                                                                   \
    }                                                                                              \
    bool paged_column_##name##_insert(COLUMN(name) * self, struct slot_id id, VALUE value,         \
                                      struct core_fault *error) {                                  \
        TRY(ensure(&self->rows, id.slot, sizeof(CELL(name)), error));                              \
        CELL(name) *cell = CELL_OF(name, self, id);                                                \
        if (cell->some && cell->value.first != id.generation) {                                    \
            *error = (struct core_fault){CORE_FAULT_STALE_SLOT};                                   \
            return false;                                                                          \
        }                                                                                          \
        *cell = (CELL(name)){true, {id.generation, value}};                                        \
        return true;                                                                               \
    }
#define GET_PLACE(name, VALUE)                                                                     \
    const VALUE *paged_column_##name##_get(const COLUMN(name) * self, struct slot_id id) {         \
        return value_of_##name(self, id);                                                          \
    }                                                                                              \
    VALUE *paged_column_##name##_get_mut(COLUMN(name) * self, struct slot_id id) {                 \
        return value_of_##name(self, id);                                                          \
    }
#define GET_COPY(name, VALUE, OPTION)                                                              \
    OPTION paged_column_##name##_get(const COLUMN(name) * self, struct slot_id id) {               \
        const VALUE *value = value_of_##name(self, id);                                            \
        return value ? (OPTION){true, *value} : (OPTION){};                                        \
    }
#define REMOVE_VALUE(name, VALUE, OPTION)                                                          \
    OPTION paged_column_##name##_remove(COLUMN(name) * self, struct slot_id id) {                  \
        const VALUE *value = value_of_##name(self, id);                                            \
        if (!value)                                                                                \
            return (OPTION){};                                                                     \
        OPTION taken = {true, *value};                                                             \
        *CELL_OF(name, self, id) = (CELL(name)){};                                                 \
        return taken;                                                                              \
    }
#define DROP_EMPTY_PAGE(name)                                                                      \
    void paged_column_##name##_drop_empty_page(COLUMN(name) * self, size_t page) {                 \
        if (page >= self->rows.pages.count || !self->rows.pages.at[page])                          \
            return;                                                                                \
        for (size_t i = 0; i < SLOT_PAGE_SIZE; i++)                                                \
            if (self->rows.pages.at[page]->at[i].some)                                             \
                return;                                                                            \
        self->rows.pages.at[page] = nullptr;                                                       \
    }

VALUES(layout_row, struct layout_row)
GET_PLACE(layout_row, struct layout_row)
REMOVE_VALUE(layout_row, struct layout_row, struct layout_row_option)
DROP_EMPTY_PAGE(layout_row)

VALUES(scene_delta_text_properties_properties_pair, struct scene_delta_text_properties_properties_pair)
GET_PLACE(scene_delta_text_properties_properties_pair, struct scene_delta_text_properties_properties_pair)
REMOVE_VALUE(scene_delta_text_properties_properties_pair, struct scene_delta_text_properties_properties_pair,
             struct scene_delta_text_properties_properties_pair_option)
DROP_EMPTY_PAGE(scene_delta_text_properties_properties_pair)

VALUES(size, size_t)
GET_COPY(size, size_t, struct size_option)
REMOVE_VALUE(size, size_t, struct size_option)

VALUES(u32_str_id_option_pair, struct u32_str_id_option_pair)
GET_COPY(u32_str_id_option_pair, struct u32_str_id_option_pair, struct u32_str_id_option_pair_option)

// Each row of a present page with its slot, and each value with the slot that it belongs to.
struct u32_u32_layout_row_pair_option_pair_list core_slot_pages_u32_layout_row_pair_option_rows(
    const struct core_slot_pages_u32_layout_row_pair_option *self) {
    struct u32_u32_layout_row_pair_option_pair_list rows = {};
    for (uint32_t slot = 0; slot < self->pages.count * SLOT_PAGE_SIZE; slot++) {
        const struct u32_layout_row_pair_option *found = row(self, slot, sizeof *found);
        if (found)
            PUSH(&rows, ((struct u32_u32_layout_row_pair_option_pair){slot, *found}));
    }
    return rows;
}
struct slot_id_layout_row_ref_pair_list paged_column_layout_row_iter(const struct paged_column_layout_row *self) {
    struct slot_id_layout_row_ref_pair_list rows = {};
    for (uint32_t slot = 0; slot < self->rows.pages.count * SLOT_PAGE_SIZE; slot++) {
        const struct u32_layout_row_pair_option *found = row(&self->rows, slot, sizeof *found);
        if (found && found->some)
            PUSH(&rows, ((struct slot_id_layout_row_ref_pair){{slot, found->value.first}, &found->value.second}));
    }
    return rows;
}

// ---- Boxes ---------------------------------------------------------------------------------------

#define TRY_BOX(name)                                                                              \
    bool slot_try_box_##name(struct name value, struct name##_x1 **out, struct core_fault *) {     \
        *out = BOX(((struct name##_x1){{value}}));                                                 \
        return true;                                                                               \
    }
TRY_BOX(b_tree)
TRY_BOX(layout_interior)
TRY_BOX(removed_pages)
TRY_BOX(slot_id_core_fault_slice_triple_keyed_row_option_pair)
TRY_BOX(u16_slot_id_pair_list)
TRY_BOX(u16_u16_pair_list)
TRY_BOX(u32_layout_row_pair_list_list)
