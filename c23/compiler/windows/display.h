// host/windows/src/lib.rs. The loose preview uses the shared desktop CPU painter.
#ifndef EXACT_WINDOWS_DISPLAY_H
#define EXACT_WINDOWS_DISPLAY_H
#include "../base/common.h"
#include "../linux/host.h"

struct windows_program;
struct windows_size {
    uint32_t width, height;
};

enum windows_input_kind : uint8_t {
    WINDOWS_TICK,
    WINDOWS_EXPOSE,
    WINDOWS_SIZE,
    WINDOWS_RESIZE,
    WINDOWS_CLOSE,
};
struct windows_input {
    enum windows_input_kind kind;
    struct windows_size pixels;
    uint32_t dpi;
};

struct windows_display {
    struct linux_host *host;
    struct windows_size layout, pixels, shown;
    struct linux_frame frame;
};

// The plan, its bytes and URL belong to the caller's arena until the last window closes.
bool windows_decode(struct u8_list bytes, struct slice url, struct windows_program **out,
                    struct slice *error);
bool windows_layout(struct windows_size pixels, uint32_t dpi, struct windows_size *out, struct slice *error);
bool windows_boot(const struct windows_program *program, struct windows_size pixels, uint32_t dpi,
                  struct windows_display *out, struct slice *error);

// Only a successful show publishes a new frame. A close ends delivery without painting.
typedef bool (*windows_show)(void *context, const struct linux_frame *frame, struct windows_size pixels,
                             struct slice *error);
bool windows_deliver(struct windows_display *display, struct windows_input input, windows_show show,
                     void *context, bool *running, struct slice *error);
void windows_close(struct windows_display *display);

#ifdef _WIN32
bool windows_run(const struct windows_program *program, struct slice *error);
#endif
#endif
