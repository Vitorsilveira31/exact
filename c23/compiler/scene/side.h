// The tables of rows that a scene has beside its nodes, and what every operation does to each of
// them whatever the type of its row. Code that knows the type uses the typed lists and maps.
#ifndef COMPILER_SCENE_SIDE_H
#define COMPILER_SCENE_SIDE_H
#include "../base/common.h"

struct scene_revision;
struct scene_sides;

// A revision has a list of each table's rows. A scene holds them in a map from the row's key to the
// row and its text; the text's place in a revision (`offset`, `count`) is zero there.
struct side {
    uint32_t table; // enum scene_table
    const char *name;
    bool by_node;  // keyed by node: removing the node removes its row
    bool has_text; // its rows carry a text
    bool sparse;   // one of the tables that few scenes fill; the first `side_of_mut` allocates them all
    bool wide_key; // the key is a `uint64_t`, not a `uint32_t`
    uint16_t size, key_at, offset_at, count_at; // of a row, and of its fields
    uint16_t entry, row_at, text_at;            // of a map's entry, and of its fields
    uint32_t rows, of;                          // places of the list and of the map
    // Null when the row's or the text's values need no check.
    bool (*validate)(const void *row, struct slice *error);
    bool (*validate_text)(const void *row, struct slice text, struct slice *error);
    bool (*equal)(const void *a, const void *b);
};
extern const struct side SIDES[];
extern const uint32_t SIDES_COUNT;
#define EACH_SIDE(side) for (const struct side *side = SIDES; side < SIDES + SIDES_COUNT; side++)

// `Vec<R>` and `Rows<R>` for a row of any table.
struct side_rows {
    void *at;
    uint32_t count, room;
};
struct side_map {
    void *at;
    uint32_t count, room;
};

struct side_rows *side_rows(const struct side *side, const struct scene_revision *r);
const struct side_map *side_of(const struct side *side, const struct scene_sides *s);
// Ask `side_unused` first when an absent table needs nothing.
struct side_map *side_of_mut(const struct side *side, struct scene_sides *s);
bool side_unused(const struct side *side, const struct scene_sides *s); // sparse and empty

// ---- One row ---------------------------------------------------------------------------------

uint64_t side_key(const struct side *side, const void *row);
struct u32_u32_pair;
struct u32_u32_pair side_text(const struct side *side, const void *row); // zeros when it has none
void side_set_text(const struct side *side, void *row, struct u32_u32_pair at);

// ---- The rows of a list ----------------------------------------------------------------------

void *side_row(const struct side *side, struct side_rows rows, uint32_t i);
void side_push(const struct side *side, struct side_rows *rows, const void *row);
#define EACH_ROW(row, side, rows)                                                                  \
    for (char *row = (rows).at, *end_##row = row + (size_t)(rows).count * (side)->size; row < end_##row; row += (side)->size)

// ---- The entries of a map, in the order of their keys ----------------------------------------

uint64_t side_entry_key(const struct side *side, const struct side_map *map, uint32_t i);
void *side_entry_row(const struct side *side, const struct side_map *map, uint32_t i);
struct slice *side_entry_text(const struct side *side, const struct side_map *map, uint32_t i);
bool side_entries_equal(const struct side *side, const struct side_map *a, uint32_t i, const struct side_map *b, uint32_t j);
uint32_t side_find(const struct side *side, const struct side_map *map, uint64_t key); // or `NONE`
// Adds or replaces, and says whether the key was there. The row is copied as it is.
bool side_insert(const struct side *side, struct side_map *map, uint64_t key, const void *row, struct slice text);
bool side_remove(const struct side *side, struct side_map *map, uint64_t key);
void side_remove_at(const struct side *side, struct side_map *map, uint32_t i);
#endif
