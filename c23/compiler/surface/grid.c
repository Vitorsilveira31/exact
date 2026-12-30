// gpu/cells/src/{lib,text}.rs
#if EXACT_WORLD_TERMINAL
#include "grid.h"
#ifdef __wasm__
#include "../web/surface/terminal-runtime.h"
#else
#include <stdlib.h>
#include <string.h>
#endif

void surface_grid_drop(struct surface_grid *grid) {
    free(grid->cells);
    free(grid->scratch);
    free(grid->changed);
}

bool surface_grid_begin(struct surface_grid *grid, uint32_t columns, uint32_t rows, float font_size) {
    if (!columns || !rows || columns > UINT32_MAX / rows)
        return false;
    bool resize = columns != grid->columns || rows != grid->rows;
    if (resize) {
        struct surface_cell *cells = calloc((size_t)columns * rows, sizeof *cells);
        struct surface_cell *scratch = calloc(columns, sizeof *scratch);
        bool *changed = calloc(rows, sizeof *changed);
        if (!cells || !scratch || !changed) {
            free(cells);
            free(scratch);
            free(changed);
            return false;
        }
        surface_grid_drop(grid);
        grid->top = 0;
        grid->cells = cells;
        grid->scratch = scratch;
        grid->changed = changed;
        grid->columns = columns;
        grid->rows = rows;
    }
    bool invalidate = resize || grid->font_size != font_size;
    for (uint32_t i = 0; i < rows; ++i)
        grid->changed[i] = invalidate;
    grid->font_size = font_size;
    return true;
}

static uint32_t physical_row(const struct surface_grid *grid, uint32_t row) {
    return ((uint64_t)grid->top + row) % grid->rows;
}

void surface_grid_scroll(struct surface_grid *grid, uint64_t before, uint64_t after) {
    bool up = after >= before;
    uint64_t distance = up ? after - before : before - after;
    uint32_t count = distance > grid->rows ? grid->rows : (uint32_t)distance;
    if (!up)
        grid->top = physical_row(grid, grid->rows - count);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t row = physical_row(grid, i);
        memset(grid->cells + row * grid->columns, 0, grid->columns * sizeof *grid->cells);
        grid->changed[row] = true;
    }
    if (up)
        grid->top = physical_row(grid, count);
}

void surface_grid_set_row(struct surface_grid *grid, uint32_t row) {
    uint32_t index = physical_row(grid, row);
    struct surface_cell *old = grid->cells + index * grid->columns;
    size_t bytes = grid->columns * sizeof *old;
    if (memcmp(old, grid->scratch, bytes)) {
        memcpy(old, grid->scratch, bytes);
        grid->changed[index] = true;
    }
}

// The terminal emits ASCII and U+00E9. Stop on a complete character at the host's byte limit.
static size_t describe(struct surface_grid *grid, uint32_t first, uint32_t last, uint32_t columns) {
    size_t count = 0;
    const size_t limit = sizeof grid->description - 1;
    for (uint32_t row = first; row < last && count < limit; ++row) {
        if (row != first)
            grid->description[count++] = '\n';
        const struct surface_cell *line = grid->cells + physical_row(grid, row) * grid->columns;
        uint32_t end = columns;
        while (end && line[end - 1].glyph <= ' ')
            --end;
        for (uint32_t i = 0; i < end; ++i) {
            uint32_t glyph = line[i].glyph;
            if (count + (glyph >= 128 ? 2 : 1) > limit)
                return count;
            if (glyph >= 128) {
                grid->description[count++] = (char)(0xc0 | glyph >> 6);
                grid->description[count++] = (char)(0x80 | (glyph & 63));
            } else {
                grid->description[count++] = glyph < ' ' ? ' ' : (char)glyph;
            }
        }
    }
    return count;
}

static void tell(struct surface_grid *grid, uint32_t width, uint32_t height, float scale,
                 uint64_t now, struct surface_terminal_frame *out) {
    grid->stale |= !grid->told || width != grid->width || height != grid->height
                   || scale != grid->scale || grid->offset != out->offset;
    for (uint32_t i = 0; i < grid->rows && !grid->stale; ++i)
        grid->stale = grid->changed[i];
    if (!grid->stale)
        return;
    if (grid->told && now > grid->last && now - grid->last < 1000000000) {
        out->due_ns = grid->last + 1000000000;
        return;
    }
    grid->told = true;
    grid->stale = false;
    grid->last = now;
    grid->width = width;
    grid->height = height;
    grid->scale = scale;
    grid->offset = out->offset;
    uint32_t first = (uint32_t)out->offset / out->cell_height;
    uint64_t last = ((uint64_t)height + (uint32_t)out->offset + out->cell_height - 1) / out->cell_height;
    uint64_t columns = ((uint64_t)width + out->cell_width - 1) / out->cell_width;
    out->length = describe(grid, first, last < grid->rows ? (uint32_t)last : grid->rows,
                           columns < grid->columns ? (uint32_t)columns : grid->columns);
    grid->description[out->length] = 0;
    out->description = grid->description;
    out->text_top = (first * (float)out->cell_height - out->offset) / scale;
    out->text_height = out->cell_height / scale;
}

void surface_grid_frame(struct surface_grid *grid, uint32_t width, uint32_t height, float scale,
                        uint64_t now_ns, bool read, struct surface_terminal_frame *out) {
    out->columns = grid->columns;
    out->rows = grid->rows;
    out->top = grid->top;
    out->cells = grid->cells;
    out->changed = grid->changed;
    out->font_size = grid->font_size;
    uint32_t margin = out->cell_width / 4;
    uint32_t line = (out->cell_height + 8) / 16;
    if (!line)
        line = 1;
    uint32_t underline = out->baseline + line;
    if (underline > out->cell_height - line)
        underline = out->cell_height - line;
    out->uniform = (struct surface_uniform){
        .view = {width, height},
        .cell = {out->cell_width, out->cell_height},
        .slot = {out->cell_width + 2 * margin, out->cell_height},
        .margin = margin,
        .offset = out->offset,
        .columns = grid->columns,
        .rows = grid->rows,
        .top = grid->top,
        .line = line,
        .underline = underline,
        .strike = out->baseline * 3 / 4,
        .cursor = UINT32_MAX,
        .paper = {0, 0, 0, 1},
    };
    if (read)
        tell(grid, width, height, scale, now_ns, out);
    else
        grid->told = false;
}
#endif
