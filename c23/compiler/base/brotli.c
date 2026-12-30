// Brotli streams, made by the library in `vendor/brotli`.
#include "command.h"

#include <brotli/encode.h>
#include <stdlib.h>

static bool configured(BrotliEncoderState *encoder, uint32_t quality, uint32_t window, bool font, uint32_t size_hint) {
    return (!font || BrotliEncoderSetParameter(encoder, BROTLI_PARAM_MODE, BROTLI_MODE_FONT)) &&
           BrotliEncoderSetParameter(encoder, BROTLI_PARAM_QUALITY, quality) &&
           (window == 0 || BrotliEncoderSetParameter(encoder, BROTLI_PARAM_LGWIN, window)) &&
           (size_hint == 0 || BrotliEncoderSetParameter(encoder, BROTLI_PARAM_SIZE_HINT, size_hint));
}

// Gives `bytes` to the encoder. `settle` repeats the operation until the encoder has nothing more to write.
static bool run(BrotliEncoderState *encoder, BrotliEncoderOperation operation, struct slice bytes, bool settle,
                struct u8_list *out, size_t *total) {
    const uint8_t *next = (const uint8_t *)bytes.at;
    size_t left = bytes.length;
    size_t before;
    do {
        before = *total;
        size_t room = 0;
        if (!BrotliEncoderCompressStream(encoder, operation, &left, &next, &room, nullptr, nullptr)) return false;
        while (BrotliEncoderHasMoreOutput(encoder)) {
            size_t count = 0;
            const uint8_t *part = BrotliEncoderTakeOutput(encoder, &count);
            *total += count;
            if (out)
                EXTEND(out, ((struct u8_list){(uint8_t *)part, (uint32_t)count, 0}));
        }
    } while (left > 0 || (settle && *total > before));
    return true;
}

// When the input ends where a block ends, the order of the operations decides whether that block is the last one or
// an empty block follows it. A font is one write and then the end. Other bytes go through a reader, which settles
// first.
static bool encode(struct slice bytes, uint32_t quality, uint32_t window, bool font, uint32_t size_hint,
                   struct u8_list *out, size_t *total) {
    BrotliEncoderState *encoder = BrotliEncoderCreateInstance(nullptr, nullptr, nullptr);
    if (encoder == nullptr)
        return false;
    *total = 0;
    const bool written = configured(encoder, quality, window, font, size_hint) &&
                         (bytes.length == 0 || run(encoder, BROTLI_OPERATION_PROCESS, bytes, !font, out, total)) &&
                         run(encoder, BROTLI_OPERATION_FINISH, (struct slice){}, !font, out, total);
    BrotliEncoderDestroyInstance(encoder);
    return written;
}

bool brotli_write(struct slice bytes, uint32_t quality, uint32_t window, bool font, uint32_t size_hint,
                  struct u8_list *out) {
    *out = (struct u8_list){};
    size_t total;
    return encode(bytes, quality, window, font, size_hint, out, &total);
}

bool web_brotli_size(struct slice bytes, uint32_t quality, size_t *size) {
    return encode(bytes, quality, 22, false, 0, nullptr, size);
}
