// engine/core-engine/src/data/event_decoder.rs
#include "../core-engine.h"

enum : size_t { EVENT_BYTES = 65536 };

#if EXACT_LIVE_STREAMS
// event_decoder.rs:20-25
struct event_decoder_decoder event_decoder_decoder_new(bool ndjson) {
    return (struct event_decoder_decoder){.ndjson = ndjson};
}
#endif

#if EXACT_LIVE_STREAMS
// event_decoder.rs:29-31
bool event_decoder_decoder_unfinished(const struct event_decoder_decoder *self) {
    return self->ndjson && self->line.count > 0;
}
#endif

#if EXACT_LIVE_STREAMS
// event_decoder.rs:34-93
bool event_decoder_decoder_next(struct event_decoder_decoder *self, struct u8_list bytes,
                                struct slice_u8_list_pair_option *out, struct slice *error) {
    for (uint32_t at = 0; at < bytes.count; at++) {
        uint8_t byte = bytes.at[at];
        bool pair = TAKE(&self->after_cr) && byte == '\n';
        // The LF of a CRLF belongs to the line before it, whose event may be over.
        if (!(pair && self->total == 0))
            self->total += 1;
        if (self->total > EVENT_BYTES) {
            *error = TEXT("Event exceeds 64 KiB");
            return false;
        }
        if (pair)
            continue;
        // JSON reads the CR of a CRLF as white space.
        if (byte != '\n' && (self->ndjson || byte != '\r')) {
            PUSH(&self->line, byte);
            continue;
        }
        self->after_cr = byte == '\r';
        struct slice text = text_of_bytes(self->line);
        if (!text_is_utf8(text)) {
            *error = TEXT("Event is not UTF-8");
            return false;
        }
        struct slice rest = {};
        if (!self->begun && slice_strip_prefix(text, TEXT("\xef\xbb\xbf"), &rest))
            text = rest;
        self->begun = true;
        if (self->ndjson) {
            bool has_value = slice_trim(text).length > 0;
            struct slice value = slice_copy(text);
            self->line.count = 0;
            self->total = 0;
            if (has_value) {
                *out = (struct slice_u8_list_pair_option){true, {value, SUBLIST(bytes, at + 1, bytes.count)}};
                return true;
            }
            // An empty line keeps the connection from being idle.
            continue;
        }
        bool ended = text.length == 0;
        struct slice before = {};
        struct slice after = {};
        struct slice field = text;
        struct slice value = TEXT("");
        if (slice_split_once(text, TEXT(":"), &before, &after)) {
            field = before;
            value = after;
        }
        if (slice_is(field, "data")) {
            struct slice stripped = {};
            if (slice_strip_prefix(value, TEXT(" "), &stripped))
                value = stripped;
            struct builder joined = {};
            if (self->data.some) {
                put(&joined, self->data.value);
                put_byte(&joined, '\n');
            }
            put(&joined, value);
            self->data = (struct slice_option){true, built(&joined)};
        }
        self->line.count = 0;
        if (ended) {
            self->total = 0;
            if (self->data.some) {
                struct slice data = self->data.value;
                self->data = (struct slice_option){};
                *out = (struct slice_u8_list_pair_option){true, {data, SUBLIST(bytes, at + 1, bytes.count)}};
                return true;
            }
        }
    }
    *out = (struct slice_u8_list_pair_option){};
    return true;
}
#endif
