// Native adapters for the two surfaces declared by the iOS products.
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
#include "world.h"
#include "metal.h"
#endif
#if EXACT_WORLD_METER
#include "../../surface/meter.h"

static const char *meter_open(world_host *h, void **state) {
    struct surface_meter *meter = heap_allocate(sizeof *meter);
    *meter = surface_meter_new();
    *state = meter;
    world_publish(h, "{\"zoom\":1}", 10);
    return nullptr;
}

static const char *meter_args(world_host *h, void *state, const struct world_value *values) {
    struct surface_meter *meter = state;
    meter->level = values[0].number;
    char buffer[64];
    size_t n = surface_meter_description(meter, buffer);
    world_describe(h, buffer, n, 0, 0, -1, -1);
    return nullptr;
}

static void meter_input(world_host *h, void *state, const struct world_event *event) {
    if (event->kind == WORLD_POINT && event->phase == 0) world_send(h, "tap", 3);
    if (event->kind == WORLD_PINCH) {
        struct surface_meter *meter = state;
        surface_meter_pinch(meter, event->scale);
        char buffer[32];
        size_t n = surface_meter_record(meter, buffer);
        world_publish(h, buffer, n);
    }
}

static const char *meter_draw(world_host *h, void *state, const struct world_view *view,
                              struct world_next *next) {
    (void)view;
    (void)next;
    struct surface_bar bar = surface_meter_bar(state);
    return world_metal_meter(h->metal, &bar);
}

const struct world_product world_meter = {
    .name = "meter", .arguments = {"level"}, .count = 1, .number = {true}, .takes = "level",
    .open = meter_open, .args = meter_args, .input = meter_input, .draw = meter_draw, .close = heap_release,
};
#endif

#if EXACT_WORLD_TERMINAL
#include "../../surface/terminal.h"
#include "glyphs.h"

struct terminal {
    struct surface_terminal *view;
    struct terminal_fonts *fonts;
};

static void terminal_close(void *state) {
    struct terminal *terminal = state;
    if (terminal->view) surface_terminal_drop(terminal->view);
    if (terminal->fonts) terminal_fonts_free(terminal->fonts);
    heap_release(terminal);
}

static const char *terminal_open(world_host *h, void **state) {
    struct terminal *terminal = heap_allocate(sizeof *terminal);
    *state = terminal;
    terminal->fonts = terminal_fonts_new();
    if (!terminal->fonts) return "terminal font creation failed";
    terminal->view = surface_terminal_new(h, world_request, world_send);
    return terminal->view ? nullptr : "terminal source creation failed";
}

static const char *terminal_args(world_host *h, void *state, const struct world_value *values) {
    (void)h;
    struct terminal *terminal = state;
    bool accepted = surface_terminal_args(terminal->view, values[0].text, values[0].length,
                                          values[1].text, values[1].length);
    return accepted ? nullptr : "terminal source could not accept arguments";
}

static void terminal_input(world_host *h, void *state, const struct world_event *event) {
    (void)h;
    struct surface_terminal *view = ((struct terminal *)state)->view;
    switch (event->kind) {
    case WORLD_WHEEL: surface_terminal_scroll(view, event->dy); break;
    case WORLD_PINCH: surface_terminal_pinch(view, event->scale); break;
    case WORLD_POINT: surface_terminal_pointer(view, event->contact, event->phase, event->y); break;
    case WORLD_POST:
        if (event->text.length == 6 && !memcmp(event->text.bytes, "newest", 6))
            surface_terminal_newest(view);
        break;
    default: break;
    }
}

static const char *terminal_draw(world_host *h, void *state, const struct world_view *view,
                                 struct world_next *next) {
    struct terminal *terminal = state;
    float size = surface_terminal_size(terminal->view, view->scale);
    struct terminal_metrics metrics = terminal_metrics(terminal->fonts, size, 400, false);
    struct surface_terminal_frame frame = {};
    struct terminal_grid grid = {};
    if (!surface_terminal_draw(terminal->view, view->width, view->height, view->scale, view->now,
                               metrics.advance, metrics.ascent, metrics.descent, view->read, &frame))
        return "terminal grid update failed";
    if (!terminal_grid_prepare(terminal->fonts, &frame, &grid)) return "terminal glyph upload failed";
    if (frame.description)
        world_describe(h, frame.description, frame.length, frame.text_top, frame.text_height, -1, -1);
    next->frame = frame.next_frame;
    next->due = frame.due_ns;
    return world_metal_terminal(h->metal, &frame, &grid);
}

const struct world_product world_terminal = {
    .name = "terminal", .arguments = {"name", "work"}, .count = 2, .takes = "name and work",
    .open = terminal_open, .args = terminal_args, .input = terminal_input,
    .draw = terminal_draw, .close = terminal_close,
};
#endif
