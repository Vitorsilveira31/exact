// gpu/cells/src/{lib,text}.rs
#ifndef COMPILER_SURFACE_GRID_H
#define COMPILER_SURFACE_GRID_H
#include "terminal.h"

struct surface_grid {
    uint32_t columns, rows, top;
    struct surface_cell *cells, *scratch;
    bool *changed;
    uint32_t width, height;
    float offset, scale, font_size;
    bool told, stale;
    uint64_t last;
    char description[65537];
};

void surface_grid_drop(struct surface_grid *grid);
bool surface_grid_begin(struct surface_grid *grid, uint32_t columns, uint32_t rows, float font_size);
void surface_grid_scroll(struct surface_grid *grid, uint64_t before, uint64_t after);
void surface_grid_set_row(struct surface_grid *grid, uint32_t row);
void surface_grid_frame(struct surface_grid *grid, uint32_t width, uint32_t height, float scale,
                        uint64_t now_ns, bool read, struct surface_terminal_frame *out);
#endif
