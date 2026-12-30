// A headless display for a compiled plan. The display accepts the frame when its file is written.
#include "host.h"
#include "../base/file.h"
#include "../plan/decode.h"

static bool write_frame(struct slice path, struct linux_frame frame, struct slice *error) {
    struct slice header = format("P6\n{} {}\n255\n", frame.width, frame.height);
    uint32_t area = frame.width * frame.height;
    uint32_t count = header.length + 3 * area;
    uint8_t *bytes = allocate(count);
    memcpy(bytes, header.at, header.length);
    uint8_t *p = bytes + header.length;
    for (uint32_t i = 0; i < area; ++i) {
        uint32_t pixel = frame.pixels[i];
        *p++ = (uint8_t)(pixel >> 16);
        *p++ = (uint8_t)(pixel >> 8);
        *p++ = (uint8_t)pixel;
    }
    struct file_error why;
    if (!file_write(path, (struct u8_list){bytes, count, count}, &why)) {
        *error = format("{}: {}", path, why.text);
        return false;
    }
    return true;
}

static bool render(struct slice path, struct slice output, uint32_t width, uint32_t height,
                   struct slice *error) {
    struct u8_list bytes;
    struct file_error why;
    if (!file_read(path, &bytes, &why)) {
        *error = format("{}: {}", path, why.text);
        return false;
    }
    struct plan_input input;
    struct linux_host *host;
    if (!plan_input_decode_bundled(bytes, ALL_MASK, &input, error)
        || !linux_host_boot(input.plan, TEXT("/"), width, height, &host, error)) {
        *error = format("{}: {}", path, *error);
        return false;
    }
    bool ok = true;
    while (ok && linux_host_stale(host)) {
        struct linux_frame frame;
        ok = linux_host_stage(host, &frame, error)
             && write_frame(output, frame, error)
             && linux_host_present(host, frame.revision, error);
    }
    linux_host_close(host);
    return ok;
}

int main(int argc, char **argv) {
    uint32_t width = 640, height = 480;
    if ((argc != 3 && argc != 5)
        || (argc == 5 && (!slice_u32(slice_of(argv[3]), &width) || !slice_u32(slice_of(argv[4]), &height)))) {
        print_error(TEXT("usage: exact-linux <app.plan> <frame.ppm> [width height]\n"));
        return 2;
    }
    struct arena *arena = arena_begin();
    struct slice error = {};
    bool ok = render(slice_of(argv[1]), slice_of(argv[2]), width, height, &error);
    if (!ok)
        print_error(format("{}\n", error));
    arena_end(arena);
    return ok ? 0 : 1;
}
