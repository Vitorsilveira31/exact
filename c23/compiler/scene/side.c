// The operations on a side table whatever the type of its row.
#include "scene.h"

struct side_rows *side_rows(const struct side *side, const struct scene_revision *r) {
    return (struct side_rows *)((char *)r + side->rows);
}

const struct side_map *side_of(const struct side *side, const struct scene_sides *s) {
    const char *holder = side->sparse ? (const char *)scene_sparse_deref(&s->sparse) : (const char *)s;
    return (const struct side_map *)(holder + side->of);
}

struct side_map *side_of_mut(const struct side *side, struct scene_sides *s) {
    char *holder = side->sparse ? (char *)scene_sparse_deref_mut(&s->sparse) : (char *)s;
    return (struct side_map *)(holder + side->of);
}

bool side_unused(const struct side *side, const struct scene_sides *s) {
    return side->sparse && !side_of(side, s)->count;
}

uint64_t side_key(const struct side *side, const void *row) {
    const char *at = (const char *)row + side->key_at;
    return side->wide_key ? *(const uint64_t *)at : *(const uint32_t *)at;
}

struct u32_u32_pair side_text(const struct side *side, const void *row) {
    if (!side->has_text) return (struct u32_u32_pair){};
    const char *at = row;
    return (struct u32_u32_pair){*(const uint32_t *)(at + side->offset_at), *(const uint32_t *)(at + side->count_at)};
}

void side_set_text(const struct side *side, void *row, struct u32_u32_pair at) {
    if (!side->has_text) return;
    *(uint32_t *)((char *)row + side->offset_at) = at.first;
    *(uint32_t *)((char *)row + side->count_at) = at.second;
}

void *side_row(const struct side *side, struct side_rows rows, uint32_t i) {
    return (char *)rows.at + (size_t)i * side->size;
}

void side_push(const struct side *side, struct side_rows *rows, const void *row) {
    if (rows->count >= rows->room) list_grow(&rows->at, &rows->room, rows->count, 1, side->size);
    memcpy(side_row(side, *rows, rows->count++), row, side->size);
}

static char *entry(const struct side *side, const struct side_map *map, uint32_t i) {
    return (char *)map->at + (size_t)i * side->entry;
}

uint64_t side_entry_key(const struct side *side, const struct side_map *map, uint32_t i) {
    return *(const uint64_t *)entry(side, map, i);
}

void *side_entry_row(const struct side *side, const struct side_map *map, uint32_t i) {
    return entry(side, map, i) + side->row_at;
}

struct slice *side_entry_text(const struct side *side, const struct side_map *map, uint32_t i) {
    return (struct slice *)(entry(side, map, i) + side->text_at);
}

bool side_entries_equal(const struct side *side, const struct side_map *a, uint32_t i, const struct side_map *b, uint32_t j) {
    return side->equal(side_entry_row(side, a, i), side_entry_row(side, b, j)) &&
           slice_equal(*side_entry_text(side, a, i), *side_entry_text(side, b, j));
}

uint32_t side_find(const struct side *side, const struct side_map *map, uint64_t key) {
    return sorted_find(map->at, map->count, side->entry, &key, u64_order);
}

bool side_insert(const struct side *side, struct side_map *map, uint64_t key, const void *row, struct slice text) {
    bool added;
    uint32_t i = sorted_add(&map->at, &map->count, &map->room, side->entry, &key, sizeof key, u64_order, &added);
    memcpy(side_entry_row(side, map, i), row, side->size);
    *side_entry_text(side, map, i) = text;
    return !added;
}

void side_remove_at(const struct side *side, struct side_map *map, uint32_t i) {
    memmove(entry(side, map, i), entry(side, map, i + 1), (size_t)(map->count - i - 1) * side->entry);
    map->count--;
}

bool side_remove(const struct side *side, struct side_map *map, uint64_t key) {
    uint32_t i = side_find(side, map, key);
    if (i == NONE) return false;
    side_remove_at(side, map, i);
    return true;
}
