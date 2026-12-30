// host/windows/src/lib.rs, viewport.rs and turns.rs
#include "display.h"

static bool same_size(struct windows_size a, struct windows_size b) {
    return a.width == b.width && a.height == b.height;
}

static uint32_t logical(uint32_t extent, uint32_t dpi) {
    uint64_t scaled = ((uint64_t)extent * 96 + dpi / 2) / dpi;
    return scaled ? (uint32_t)scaled : 1;
}

bool windows_layout(struct windows_size pixels, uint32_t dpi, struct windows_size *out, struct slice *error) {
    if (!dpi || !pixels.width || !pixels.height) {
        *error = TEXT("cannot lay out a window without a client area and DPI");
        return false;
    }
    *out = (struct windows_size){logical(pixels.width, dpi), logical(pixels.height, dpi)};
    return true;
}

static bool resize(struct windows_display *display, struct windows_input input, struct slice *error) {
    // A minimized window keeps the last nonempty layout.
    struct windows_size size = input.pixels;
    if (!size.width || !size.height)
        return true;
    if (input.kind == WINDOWS_RESIZE)
        TRY(windows_layout(input.pixels, input.dpi, &size, error));
    if (!same_size(display->layout, size)) {
        TRY(linux_host_resize(display->host, size.width, size.height, error));
        display->layout = size;
    }
    display->pixels = input.pixels;
    return true;
}

bool windows_deliver(struct windows_display *display, struct windows_input input, windows_show show,
                     void *context, bool *running, struct slice *error) {
    *running = true;
    switch (input.kind) {
    case WINDOWS_CLOSE:
        *running = false;
        return true;
    case WINDOWS_SIZE:
    case WINDOWS_RESIZE:
        TRY(resize(display, input, error));
        break;
    case WINDOWS_EXPOSE:
    case WINDOWS_TICK:
        break;
    }

    // At fractional DPI the destination can change by a pixel without changing layout.
    struct linux_host *host = display->host;
    bool expose = input.kind == WINDOWS_EXPOSE || !same_size(display->shown, display->pixels);
    if (expose && !linux_host_stale(host) && display->frame.pixels) {
        TRY(show(context, &display->frame, display->pixels, error));
        display->shown = display->pixels;
    }
    // An acknowledgement can release the next revision before another input arrives.
    while (linux_host_stale(host)) {
        struct linux_frame next;
        TRY(linux_host_stage(host, &next, error));
        TRY(show(context, &next, display->pixels, error));
        display->frame = next;
        display->shown = display->pixels;
        TRY(linux_host_present(host, next.revision, error));
    }
    return true;
}

void windows_close(struct windows_display *display) {
    if (display->host)
        linux_host_close(display->host);
    *display = (struct windows_display){};
}
