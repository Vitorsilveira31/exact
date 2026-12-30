// modules/packages/clipboard/src/apple_writer.rs
#include "clipboard.h"
#include "../base/host.h"

#if EXACT_IOS || EXACT_MACOS
// apple_writer.rs:9-23
struct clipboard_writer *exact_clipboard_writer_open(uint64_t session, uint64_t generation, bool granted) {
    HOST_CALL;
    enum modules_target target = EXACT_MACOS ? MODULES_TARGET_MACOS : MODULES_TARGET_IOS;
    struct clipboard_writer_option writer = clipboard_writer_open(session, generation, target, granted);
    if (!writer.some)
        return nullptr;
    return hold(BOX(writer.value));
}

// apple_writer.rs:29-55
bool exact_clipboard_writer_begin(struct clipboard_writer *writer, const uint8_t *text, size_t len,
                                  bool foreground, uint64_t *request) {
    HOST_CALL;
    if (!writer || !request)
        return false;
    if (len > MAX_CLIPBOARD_BYTES || (len != 0 && !text))
        return false;
    struct slice bytes = {};
    if (len)
        bytes = (struct slice){(const char *)text, (uint32_t)len};
    if (!text_is_utf8(bytes))
        return false;
    struct u64_option id = clipboard_writer_begin(writer, bytes, foreground);
    if (!id.some)
        return false;
    *request = id.value;
    return true;
}

// apple_writer.rs:60-68
bool exact_clipboard_writer_finish(struct clipboard_writer *writer, uint64_t request, bool succeeded) {
    HOST_CALL;
    return writer && clipboard_writer_finish(writer, request, succeeded);
}

// apple_writer.rs:73-77
void exact_clipboard_writer_close(struct clipboard_writer *writer) {
    HOST_CALL;
    if (!writer)
        return;
    clipboard_writer_drop(writer);
    let_go(writer);
}
#endif
