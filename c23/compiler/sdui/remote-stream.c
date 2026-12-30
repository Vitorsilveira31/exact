// X3RS records use a little-endian length. Only a split frame needs persistent storage.
#include "../base/flags.h"
#if EXACT_SDUI
#include "remote.h"
#include <string.h>

static uint32_t frame_length(const uint8_t *header) {
    return (uint32_t)header[0] | (uint32_t)header[1] << 8 |
           (uint32_t)header[2] << 16 | (uint32_t)header[3] << 24;
}

static int32_t read_chunk(struct sdui_stream *stream, const uint8_t *bytes, size_t len,
                          bool finite, struct sdui_chunk *out) {
    struct sdui_budget cumulative = {.max_bytes = SDUI_REMOTE_STREAM_BYTES};
    size_t remaining = SDUI_REMOTE_STREAM_BYTES;
    bool done = false;
    while (len) {
        if (done) return EXACT_SDUI_ERR_INVALID_DATA;
        struct u8_list frame = stream->payload;
        if (!frame.room) {
            size_t take = sizeof stream->header - stream->header_len;
            if (take > len) take = len;
            memcpy(stream->header + stream->header_len, bytes, take);
            stream->header_len += (uint32_t)take;
            bytes += take;
            len -= take;
            if (stream->header_len < sizeof stream->header) break;
            stream->header_len = 0;
            uint32_t expected = frame_length(stream->header);
            if (!expected) {
                if (finite) return EXACT_SDUI_ERR_INVALID_DATA;
                if (out->keepalives < UINT32_MAX) out->keepalives++;
                continue;
            }
            if (expected > SDUI_REMOTE_FRAME_BYTES) return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
            if (finite) {
                if (remaining < expected + 4 || out->frames.count >= SDUI_REMOTE_STREAM_FRAMES)
                    return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
                remaining -= expected + 4;
                if (len < expected) return EXACT_SDUI_ERR_INVALID_DATA;
            }
            frame.room = expected;
            if (!len) {
                stream->payload = frame;
                break;
            }
        }
        if (frame.count == 0 && len >= frame.room) {
            frame.at = (uint8_t *)bytes;
            frame.count = frame.room;
            bytes += frame.count;
            len -= frame.count;
        } else {
            if (!frame.at) frame.at = allocate(frame.room);
            size_t take = frame.room - frame.count;
            if (take > len) take = len;
            memcpy(frame.at + frame.count, bytes, take);
            bytes += take;
            len -= take;
            frame.count += (uint32_t)take;
            if (frame.count < frame.room) {
                stream->payload = frame;
                break;
            }
        }
        stream->payload = (struct u8_list){};
        struct sdui_frame decoded = {};
        int32_t error = finite
            ? sdui_decode_budget(SDUI_FIRST_PARTY, frame, &decoded, &cumulative)
            : sdui_decode(SDUI_FIRST_PARTY, frame, &decoded);
        if (error) return error;
        done = finite && decoded.kind == SDUI_DONE;
        PUSH(&out->frames, decoded);
    }
    return finite && !done ? EXACT_SDUI_ERR_INVALID_DATA : EXACT_SDUI_OK;
}

int32_t sdui_read_stream(struct sdui_stream *stream, const uint8_t *bytes, size_t len,
                         bool finite, struct sdui_chunk *out) {
    if (!stream->error) stream->error = read_chunk(stream, bytes, len, finite, out);
    return stream->error;
}
#endif
