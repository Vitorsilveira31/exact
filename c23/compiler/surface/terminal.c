// apps/surface-terminal/src/lib.rs
#if EXACT_WORLD_TERMINAL
#include "terminal.h"
#include "grid.h"
#include "source.h"
#include "../../engine/base.h"
#ifdef __wasm__
#include "../base/base.h"
#include "../web/surface/terminal-runtime.h"
#include "../web/motion/math.h"
#define ceilf __builtin_ceilf
static float fmaxf(float a, float b) { return a > b ? a : b; }
static float fminf(float a, float b) { return a < b ? a : b; }
#else
#include <math.h>
#include <stdlib.h>
#include <string.h>
#endif

struct surface_terminal {
    void *owner;
    void (*send)(void *, const char *, size_t);
    struct surface_source *source;
    struct surface_grid grid;
    float size;
    bool scrolled, held, measuring;
    float finger;
    double top, line_height;
    uint32_t shown;
    uint64_t first;
    uint64_t *times;
    size_t count, capacity;
};

struct surface_terminal *surface_terminal_new(void *owner, void (*wake)(void *),
                                              void (*send)(void *, const char *, size_t)) {
    if (!wake || !send)
        return nullptr;
    struct surface_terminal *terminal = calloc(1, sizeof *terminal);
    if (!terminal)
        return nullptr;
    terminal->size = 13;
    terminal->owner = owner;
    terminal->send = send;
    terminal->source = surface_source_new(owner, wake, send);
    if (!terminal->source) {
        free(terminal);
        return nullptr;
    }
    return terminal;
}

void surface_terminal_drop(struct surface_terminal *terminal) {
    if (!terminal)
        return;
    surface_source_drop(terminal->source);
    surface_grid_drop(&terminal->grid);
    free(terminal->times);
    free(terminal);
}

#ifdef __wasm__
uint64_t surface_terminal_tick(struct surface_terminal *terminal, uint64_t now_ns) {
    return surface_source_tick(terminal->source, now_ns);
}
#endif

bool surface_terminal_args(struct surface_terminal *terminal, const char *name, size_t name_len,
                           const char *work, size_t work_len) {
    if (!work && work_len)
        return false;
    bool lines = work_len == 5 && !memcmp(work, "lines", 5);
    if (lines && !name && name_len)
        return false;
    surface_source_write(terminal->source, lines, name, name_len);
    terminal->measuring = work_len == 7 && !memcmp(work, "measure", 7);
    terminal->count = 0;
    return true;
}

static double newest(const struct surface_terminal *terminal, const struct surface_log *log) {
    return log->count > terminal->shown ? (double)(log->count - terminal->shown) : 0;
}

void surface_terminal_scroll(struct surface_terminal *terminal, float points) {
    if (!terminal->shown || !isfinite(points))
        return;
    const struct surface_log *log = surface_source_lock(terminal->source);
    double end = newest(terminal, log);
    double top = (terminal->scrolled ? terminal->top : end) + points / terminal->line_height;
    terminal->scrolled = top < end;
    double first = (double)surface_log_first(log);
    terminal->top = top < first ? first : top;
    surface_source_unlock(terminal->source);
}

void surface_terminal_pinch(struct surface_terminal *terminal, float scale) {
    if (isfinite(scale))
        terminal->size = fmaxf(6, fminf(40, terminal->size * scale));
}

void surface_terminal_pointer(struct surface_terminal *terminal, uint32_t contact, uint32_t phase, float y) {
    if (contact || !isfinite(y))
        return;
    if (phase == 1 && terminal->held)
        surface_terminal_scroll(terminal, terminal->finger - y);
    terminal->held = phase == 0 || phase == 1;
    terminal->finger = y;
}

void surface_terminal_newest(struct surface_terminal *terminal) {
    terminal->scrolled = false;
}

float surface_terminal_size(const struct surface_terminal *terminal, float scale) {
    return terminal->size * scale;
}

static void line_cells(struct surface_grid *grid, const struct surface_line *line) {
    memset(grid->scratch, 0, grid->columns * sizeof *grid->scratch);
    if (!line)
        return;
    const unsigned char *p = (const unsigned char *)line->text;
    for (uint32_t i = 0; i < grid->columns && *p; ++i) {
        uint32_t glyph = *p++;
        if (glyph >= 0xc0)
            glyph = ((glyph & 31) << 6) | (*p++ & 63);
        grid->scratch[i] = line->failed
            ? (struct surface_cell){.glyph = glyph, .foreground = {255, 120, 110, 255}}
            : (struct surface_cell){.glyph = glyph, .foreground = {222, 222, 222, 255}};
    }
}

static bool fill(struct surface_terminal *terminal, uint32_t width, uint32_t height, float scale,
                 struct surface_terminal_frame *out) {
    uint32_t columns = width / out->cell_width;
    uint32_t shown = height / out->cell_height;
    if (shown > UINT32_MAX - 2)
        return false;
    terminal->shown = shown ? shown : 1;
    terminal->line_height = out->cell_height / (double)scale;
    struct surface_grid *grid = &terminal->grid;
    if (!surface_grid_begin(grid, columns ? columns : 1, terminal->shown + 2,
                            surface_terminal_size(terminal, scale)))
        return false;
    const struct surface_log *log = surface_source_lock(terminal->source);
    double top = terminal->scrolled ? terminal->top : newest(terminal, log);
    if (top < (double)surface_log_first(log))
        top = (double)surface_log_first(log);
    uint64_t first = (uint64_t)top;
    surface_grid_scroll(grid, terminal->first, first);
    terminal->first = first;
    out->offset = (float)round((top - first) * out->cell_height);
    for (uint32_t row = 0; row < grid->rows; ++row) {
        uint64_t number = first + row;
        line_cells(grid, number < log->count ? &log->lines[number % SURFACE_KEPT] : nullptr);
        surface_grid_set_row(grid, row);
    }
    surface_source_unlock(terminal->source);
    return true;
}

static int by_duration(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static void report(struct surface_terminal *terminal, uint64_t elapsed) {
    size_t gaps = terminal->count - 1;
    uint64_t *times = terminal->times;
    for (size_t i = 0; i < gaps; ++i)
        times[i] = times[i + 1] - times[i];
#ifdef __wasm__
    sort(times, gaps, sizeof *times, by_duration);
#else
    qsort(times, gaps, sizeof *times, by_duration);
#endif
    uint64_t median = times[gaps / 2];
    uint64_t longest = times[gaps - 1] / 1000000;
    uint64_t updates = median ? elapsed / median : 0;
    if (median && elapsed % median >= median - median / 2)
        ++updates;
    uint64_t missed = updates > gaps ? updates - gaps : 0;
    char message[128];
    struct builder text = {.at = message, .room = sizeof message};
    put_unsigned(&text, terminal->count);
    put(&text, TEXT(" frames, "));
    put_unsigned(&text, missed);
    put(&text, TEXT(" missed, longest gap "));
    put_unsigned(&text, longest);
    put(&text, TEXT(" ms"));
    terminal->send(terminal->owner, message, text.length);
    terminal->measuring = false;
}

static bool measure(struct surface_terminal *terminal, uint64_t now, float scale) {
    if (terminal->count && now < terminal->times[terminal->count - 1])
        return false;
    if (terminal->count == terminal->capacity) {
        if (terminal->capacity > SIZE_MAX / sizeof *terminal->times / 2)
            return false;
        size_t capacity = terminal->capacity ? terminal->capacity * 2 : 256;
        uint64_t *times = realloc(terminal->times, capacity * sizeof *times);
        if (!times)
            return false;
        terminal->times = times;
        terminal->capacity = capacity;
    }
    terminal->times[terminal->count++] = now;
    uint64_t elapsed = now - terminal->times[0];
    if (elapsed >= UINT64_C(60000000000)) {
        report(terminal, elapsed);
        return true;
    }
    struct surface_grid *grid = &terminal->grid;
    if (!surface_grid_begin(grid, 200, 60, surface_terminal_size(terminal, scale)))
        return false;
    for (uint32_t row = 0; row < grid->rows; ++row) {
        for (uint32_t column = 0; column < grid->columns; ++column) {
            grid->scratch[column] = (struct surface_cell){
                .glyph = 33 + (row * 31 + column * 7 + terminal->count) % 94,
                .foreground = {222, 222, 222, 255},
                .background = {row * 4, terminal->count % 128, column / 2, 255},
            };
        }
        surface_grid_set_row(grid, row);
    }
    return true;
}

bool surface_terminal_draw(struct surface_terminal *terminal, uint32_t width, uint32_t height,
                           float scale, uint64_t now_ns, float advance, float ascent, float descent,
                           bool read, struct surface_terminal_frame *out) {
    if (!(scale > 0) || !isfinite(surface_terminal_size(terminal, scale)) || !isfinite(advance)
        || !isfinite(ascent) || !isfinite(descent))
        return false;
    float baseline = fmaxf(1, ceilf(ascent));
    float cell_height = baseline + fmaxf(0, ceilf(descent));
    float cell_width = fmaxf(1, roundf(advance));
    if (cell_width > UINT16_MAX || cell_height > UINT16_MAX)
        return false;
    *out = (struct surface_terminal_frame){
        .cell_width = (uint32_t)cell_width,
        .cell_height = (uint32_t)cell_height,
        .baseline = (uint32_t)baseline,
    };
    if (terminal->measuring && !measure(terminal, now_ns, scale))
        return false;
    if (!terminal->measuring && !fill(terminal, width, height, scale, out))
        return false;
    surface_grid_frame(&terminal->grid, width, height, scale, now_ns, read, out);
    out->next_frame = terminal->measuring;
    return true;
}
#endif
