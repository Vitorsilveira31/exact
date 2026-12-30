// apps/surface-terminal/src/lib.rs and gpu/cells/src/lib.rs
#ifndef COMPILER_SURFACE_TERMINAL_H
#define COMPILER_SURFACE_TERMINAL_H
#include <stddef.h>
#include <stdint.h>

struct surface_terminal;

struct surface_cell {
    uint32_t glyph;
    uint8_t foreground[4], background[4];
    uint32_t flags;
};
static_assert(sizeof(struct surface_cell) == 16);

struct surface_uniform {
    float view[2], cell[2], slot[2], margin, offset;
    uint32_t columns, rows, top;
    float line, underline, strike;
    uint32_t cursor, shape, selected[2], padding[2];
    float paper[4], cursor_color[4], selection_color[4];
};
static_assert(sizeof(struct surface_uniform) == 128);
static_assert(offsetof(struct surface_uniform, paper) == 80);

// The grid borrows storage until the next draw. Visible row r occupies (top + r) % rows.
struct surface_terminal_frame {
    uint32_t columns, rows, top, cell_width, cell_height, baseline;
    float offset, font_size;
    const struct surface_cell *cells;
    const bool *changed;
    struct surface_uniform uniform;
    // Non-null only when the reader needs an update. Coordinates are in points.
    const char *description;
    size_t length;
    float text_top, text_height;
    bool next_frame;
    uint64_t due_ns; // Zero means no scheduled update.
};

// The worker can wake or send from another thread until drop returns.
struct surface_terminal *surface_terminal_new(void *owner, void (*wake)(void *),
                                              void (*send)(void *, const char *, size_t));
void surface_terminal_drop(struct surface_terminal *terminal);
bool surface_terminal_args(struct surface_terminal *terminal, const char *name, size_t name_len,
                           const char *work, size_t work_len);
void surface_terminal_scroll(struct surface_terminal *terminal, float points);
void surface_terminal_pinch(struct surface_terminal *terminal, float scale);
void surface_terminal_pointer(struct surface_terminal *terminal, uint32_t contact, uint32_t phase, float y);
void surface_terminal_newest(struct surface_terminal *terminal);
float surface_terminal_size(const struct surface_terminal *terminal, float scale);

// View size and metrics of ui-monospace, weight 400, in pixels.
bool surface_terminal_draw(struct surface_terminal *terminal, uint32_t width, uint32_t height,
                           float scale, uint64_t now_ns, float advance, float ascent, float descent,
                           bool read, struct surface_terminal_frame *out);
#endif
