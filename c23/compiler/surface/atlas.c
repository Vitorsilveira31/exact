// gpu/cells/src/atlas.rs and lib.rs (LLP 1009 D12-D13)
#if EXACT_WORLD_TERMINAL
#include "atlas.h"
#if defined(__wasm__)
#include "../web/surface/terminal-runtime.h"
#else
#include <stdlib.h>
#include <string.h>
#endif

enum { BOLD = 1 << 2, ITALIC = 1 << 4, WIDE = 1 << 8 };
static const uint32_t RIGHT = 1u << 31;

// Place numbers start at one. Unused places form a queue in release order.
struct glyph_place {
    uint64_t key;
    uint32_t next, older, newer, cells;
    uint16_t x, y;
#if defined(__wasm__)
    uint32_t upload;
#endif
};

struct atlas {
    uint32_t limit, side, bytes;
    uint32_t width, height;
    uint64_t revision;
    uint8_t *pixels;
    struct glyph_place *places;
    uint32_t *buckets;
    uint32_t capacity, used;
    uint32_t oldest, newest;
#if defined(__wasm__)
    uint32_t first_upload, last_upload;
#endif
};

struct terminal_cache {
    struct atlas pages[2];
    struct surface_cell *cells;
    uint32_t *held;
    bool *changed, *short_rows;
    uint32_t columns, rows, width, height, baseline;
    float size;
    bool redraw;
};

static void dispose(struct atlas *page) {
    free(page->places);
    free(page->pixels);
    free(page->buckets);
}

static void drop_rows(struct terminal_cache *cache) {
    free(cache->cells);
    free(cache->held);
    free(cache->changed);
    free(cache->short_rows);
}

void terminal_cache_drop(struct terminal_cache *cache) {
    if (!cache)
        return;
    dispose(&cache->pages[0]);
    dispose(&cache->pages[1]);
    drop_rows(cache);
    free(cache);
}

static uint32_t *bucket(struct atlas *page, uint64_t key) {
    uint64_t hash = key ^ (key >> 32) * UINT64_C(0x9e3779b97f4a7c15);
    return &page->buckets[hash % (2 * page->capacity + 1)];
}

static void index_key(struct atlas *page, uint32_t id) {
    struct glyph_place *place = &page->places[id];
    uint32_t *head = bucket(page, place->key);
    place->next = *head;
    *head = id;
}

static bool grow(struct atlas *page) {
    uint32_t side = page->side == 1 ? 256 : 2 * page->side;
    uint32_t across = side / page->width, down = side / page->height;
    uint32_t count = across * down;
    struct glyph_place *places = calloc(count + 1, sizeof *places);
    uint32_t *buckets = calloc(2 * count + 1, sizeof *buckets);
    size_t pitch = side * page->bytes;
    uint8_t *pixels = calloc(side, pitch);
    if (!places || !buckets || !pixels) {
        free(places);
        free(buckets);
        free(pixels);
        return false;
    }
    uint32_t previous = page->side;
    if (page->capacity) {
        memcpy(places, page->places, (page->used + 1) * sizeof *places);
        size_t old_pitch = previous * page->bytes;
        for (uint32_t y = 0; y < previous; ++y)
            memcpy(pixels + y * pitch, page->pixels + y * old_pitch, old_pitch);
    }
    // The old slots keep both their ids and their pixel coordinates.
    uint32_t id = page->used;
    for (uint32_t y = down; y-- > 0;)
        for (uint32_t x = across; x-- > 0;)
            if (!page->capacity || x >= previous / page->width || y >= previous / page->height)
                places[++id] = (struct glyph_place){.x = (uint16_t)x, .y = (uint16_t)y};
    dispose(page);
    page->side = side;
    page->capacity = count;
    page->places = places;
    page->buckets = buckets;
    page->pixels = pixels;
    ++page->revision;
    for (uint32_t i = 1; i <= page->used; ++i)
        index_key(page, i);
    return true;
}

static void remove_idle(struct atlas *page, struct glyph_place *place) {
    if (place->older)
        page->places[place->older].newer = place->newer;
    else
        page->oldest = place->newer;
    if (place->newer)
        page->places[place->newer].older = place->older;
    else
        page->newest = place->older;
    place->older = place->newer = 0;
}

static void release_cell(struct terminal_cache *cache, size_t at) {
    uint32_t id = cache->held[at];
    if (!id)
        return;
    cache->held[at] = 0;
    struct atlas *page = &cache->pages[(cache->cells[at].glyph >> 24) - 1];
    struct glyph_place *place = &page->places[id];
    if (--place->cells)
        return;
    if (page->newest)
        page->places[page->newest].newer = id;
    else
        page->oldest = id;
    place->older = page->newest;
    page->newest = id;
}

static uint32_t lookup(struct atlas *page, uint64_t key) {
    if (!page->used)
        return 0;
    for (uint32_t id = *bucket(page, key); id; id = page->places[id].next) {
        struct glyph_place *place = &page->places[id];
        if (place->key == key) {
            if (!place->cells)
                remove_idle(page, place);
            ++place->cells;
            return id;
        }
    }
    return 0;
}

static uint32_t take_place(struct atlas *page, uint64_t key) {
    uint32_t id;
    if (page->used < page->capacity) {
        id = ++page->used;
    } else {
        id = page->oldest;
        if (!id)
            return 0;
        struct glyph_place *place = &page->places[id];
        remove_idle(page, place);
        uint32_t *link = bucket(page, place->key);
        while (*link != id)
            link = &page->places[*link].next;
        *link = place->next;
    }
    page->places[id].key = key;
    page->places[id].cells = 1;
    index_key(page, id);
    return id;
}

// Copy only the half owned by this cell when the glyph spans two cells.
static void write_slot(struct terminal_cache *cache, struct atlas *page, uint32_t id,
                       const struct terminal_bitmap *bitmap, uint32_t flags) {
    const struct glyph_place *place = &page->places[id];
    uint32_t margin = cache->width / 4;
    int64_t start = flags & RIGHT ? margin : 0;
    int64_t end = (flags & (RIGHT | WIDE)) == WIDE ? margin + cache->width : page->width;
    int64_t left = (int64_t)bitmap->left + margin - (flags & RIGHT ? cache->width : 0);
    int64_t top = (int64_t)cache->baseline - bitmap->top;
    size_t pitch = page->side * page->bytes;
    uint8_t *row = page->pixels + place->y * page->height * pitch + place->x * page->width * page->bytes;
    for (uint32_t y = 0; y < page->height; ++y) {
        memset(row, 0, page->width * page->bytes);
        int64_t source = y - top;
        if (source >= 0 && source < bitmap->height) {
            int64_t x = left < start ? start : left;
            int64_t right = left + bitmap->width > end ? end : left + bitmap->width;
            if (right > x) {
                size_t offset = (size_t)(source * bitmap->width + x - left) * page->bytes;
                memcpy(row + x * page->bytes, bitmap->pixels + offset, (size_t)(right - x) * page->bytes);
            }
        }
        if (y + 1 < page->height)
            row += pitch;
    }
    ++page->revision;
#if defined(__wasm__)
    // Every new slot is held until the next frame. Its number survives atlas growth.
    if (page->last_upload)
        page->places[page->last_upload].upload = id;
    else
        page->first_upload = id;
    page->places[id].upload = 0;
    page->last_upload = id;
#endif
}

static size_t encode_scalar(uint32_t scalar, char utf8[4]) {
    if (scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
        return 0;
    if (scalar < 128) {
        utf8[0] = (char)scalar;
        return 1;
    }
    size_t count = scalar < 0x800 ? 2 : scalar < 0x10000 ? 3 : 4;
    for (size_t i = count - 1; i; --i) {
        utf8[i] = (char)(0x80 | (scalar & 63));
        scalar >>= 6;
    }
    utf8[0] = (char)((count == 2 ? 0xc0 : count == 3 ? 0xe0 : 0xf0) | scalar);
    return count;
}

static struct terminal_bitmap draw_cell(struct terminal_fonts *fonts, const struct terminal_cache *cache,
                                        struct surface_cell cell) {
    struct terminal_bitmap bitmap = {};
    char utf8[4];
    size_t length = encode_scalar(cell.glyph, utf8);
    if (length)
        terminal_rasterize(fonts, utf8, length, cache->size, cell.flags & BOLD ? 700 : 400,
                           (cell.flags & ITALIC) != 0, &bitmap);
    return bitmap;
}

static bool pack_row(struct terminal_cache *cache, struct terminal_fonts *fonts,
                     const struct surface_terminal_frame *frame, uint32_t row) {
    uint32_t begin = row * frame->columns;
    struct surface_cell cell = {};
    struct terminal_bitmap bitmap = {};
    bool drawn = false;
    cache->short_rows[row] = false;
    for (uint32_t at = begin; at < begin + frame->columns; ++at) {
        if ((cell.flags & (WIDE | RIGHT)) == WIDE) {
            cell.flags |= RIGHT;
        } else {
            cell = frame->cells[at];
            cell.flags &= ~RIGHT;
            drawn = false;
        }
        struct surface_cell packed = cell;
        packed.glyph = 0;
        if (cell.glyph && cell.glyph != 0x20) {
            uint32_t flags = cell.flags & (BOLD | ITALIC | WIDE | RIGHT);
            uint64_t key = cell.glyph | (uint64_t)flags << 32;
            uint32_t page_index = 0;
            uint32_t id = lookup(&cache->pages[0], key);
            if (!id) {
                page_index = 1;
                id = lookup(&cache->pages[1], key);
            }
            if (!id) {
                if (!drawn) {
                    bitmap = draw_cell(fonts, cache, cell);
                    drawn = true;
                }
                page_index = bitmap.color;
                struct atlas *page = &cache->pages[page_index];
                while (page->used == page->capacity && page->side < page->limit) {
                    if (!grow(page)) {
                        free(bitmap.pixels);
                        return false;
                    }
                }
                id = take_place(page, key);
                if (id)
                    write_slot(cache, page, id, &bitmap, flags);
                else
                    cache->short_rows[row] = true;
            }
            if (id) {
                struct glyph_place place = cache->pages[page_index].places[id];
                cache->held[at] = id;
                packed.glyph = place.x | (uint32_t)place.y << 12 | (page_index + 1) << 24;
            }
        }
        cache->cells[at] = packed;
        if (drawn && (cell.flags & (WIDE | RIGHT)) != WIDE) {
            free(bitmap.pixels);
            bitmap = (struct terminal_bitmap){};
            drawn = false;
        }
    }
    free(bitmap.pixels);
    return true;
}

static bool resize(struct terminal_cache *cache, uint32_t columns, uint32_t rows) {
    size_t count = (size_t)columns * rows;
    struct surface_cell *cells = calloc(count, sizeof *cells);
    uint32_t *held = calloc(count, sizeof *held);
    bool *changed = calloc(rows, sizeof *changed);
    bool *short_rows = calloc(rows, sizeof *short_rows);
    if (!cells || !held || !changed || !short_rows) {
        free(cells);
        free(held);
        free(changed);
        free(short_rows);
        return false;
    }
    for (size_t at = 0; at < (size_t)cache->columns * cache->rows; ++at)
        release_cell(cache, at);
    drop_rows(cache);
    cache->cells = cells;
    cache->held = held;
    cache->changed = changed;
    cache->short_rows = short_rows;
    cache->columns = columns;
    cache->rows = rows;
    cache->redraw = true;
    return true;
}

static void set_face(struct terminal_cache *cache, const struct surface_terminal_frame *frame) {
    cache->size = frame->font_size;
    cache->width = frame->cell_width;
    cache->height = frame->cell_height;
    cache->baseline = frame->baseline;
    for (unsigned i = 0; i < 2; ++i) {
        struct atlas *page = &cache->pages[i];
        dispose(page);
        *page = (struct atlas){.limit = i ? 1024 : 2048, .side = 1, .bytes = i ? 4 : 1,
                               .width = cache->width + 2 * (cache->width / 4), .height = cache->height,
                               .revision = page->revision + 1};
    }
    memset(cache->held, 0, (size_t)cache->columns * cache->rows * sizeof *cache->held);
    cache->redraw = true;
}

static struct terminal_atlas texture(const struct atlas *page) {
    static const uint8_t empty[4] = {};
    struct terminal_atlas texture = {.pixels = page->pixels ? page->pixels : empty,
                                     .width = page->side, .height = page->side, .revision = page->revision};
#if defined(__wasm__)
    texture.updates = page;
#endif
    return texture;
}

#if defined(__wasm__)
bool terminal_atlas_each(const struct terminal_atlas *atlas, void *context,
                         bool (*write)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, const uint8_t *)) {
    const struct atlas *page = atlas->updates;
    if (!page || !page->first_upload)
        return true;
    uint32_t pitch = page->width * page->bytes;
    uint8_t *slot = malloc((size_t)pitch * page->height);
    if (!slot)
        return false;
    bool ok = true;
    for (uint32_t id = page->first_upload; ok && id; id = page->places[id].upload) {
        uint32_t x = page->places[id].x * page->width;
        uint32_t y = page->places[id].y * page->height;
        for (uint32_t i = 0; i < page->height; ++i)
            memcpy(slot + i * pitch, page->pixels + ((y + i) * page->side + x) * page->bytes, pitch);
        ok = write(context, x, y, page->width, page->height, pitch, slot);
    }
    free(slot);
    return ok;
}
#endif

bool terminal_cache_prepare(struct terminal_cache **storage, struct terminal_fonts *fonts,
                            const struct surface_terminal_frame *frame, struct terminal_grid *out) {
    if (!frame || !frame->cells || !frame->columns || !frame->rows || frame->columns > UINT32_MAX / frame->rows
        || !frame->cell_width || !frame->cell_height || frame->cell_width > UINT32_MAX / 2)
        return false;
    if (!*storage)
        *storage = calloc(1, sizeof **storage);
    struct terminal_cache *cache = *storage;
    if (!cache)
        return false;
    if ((cache->columns != frame->columns || cache->rows != frame->rows)
        && !resize(cache, frame->columns, frame->rows))
        return false;
    if (cache->size != frame->font_size || cache->width != frame->cell_width
        || cache->height != frame->cell_height || cache->baseline != frame->baseline)
        set_face(cache, frame);
#if defined(__wasm__)
    for (unsigned i = 0; i < 2; ++i)
        cache->pages[i].first_upload = cache->pages[i].last_upload = 0;
#endif
    bool changed = false;
    for (uint32_t row = 0; row < frame->rows; ++row) {
        cache->changed[row] = cache->redraw || !frame->changed || frame->changed[row];
        changed |= cache->changed[row];
    }
    if (changed) {
        // Release every departing row before the first arriving one asks for a slot.
        for (uint32_t row = 0; row < frame->rows; ++row) {
            cache->changed[row] |= cache->short_rows[row];
            if (cache->changed[row])
                for (uint32_t column = 0; column < frame->columns; ++column)
                    release_cell(cache, row * frame->columns + column);
        }
        for (uint32_t row = 0; row < frame->rows; ++row) {
            if (cache->changed[row] && !pack_row(cache, fonts, frame, row)) {
                cache->redraw = true;
                return false;
            }
        }
        cache->redraw = false;
    }
    *out = (struct terminal_grid){.cells = cache->cells, .alpha = texture(&cache->pages[0]),
                                   .color = texture(&cache->pages[1])};
#if defined(__wasm__)
    out->changed = cache->changed;
#endif
    return true;
}
#endif
