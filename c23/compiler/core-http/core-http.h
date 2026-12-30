// Descriptor-driven HTTP source ingestion. The byte iterator may cross network chunk boundaries
// even inside UTF-8, an escape or a number.
#ifndef COMPILER_CORE_HTTP_H
#define COMPILER_CORE_HTTP_H
#include "../core/core.h"

struct core_http_json_json_u8_list {
    struct u8_list_list input;
    size_t token_limit;
};

#include "support.h"

// ---- engine/core-http/src/json.rs --------------------------------------------------------------

struct core_http_json_json_u8_list core_http_json_json_u8_list_new(struct u8_list input, size_t token_limit);
bool core_http_json_json_u8_list_next(struct core_http_json_json_u8_list *self, uint8_t *out, struct core_fault *error);
struct u8_option core_http_json_json_u8_list_peek(struct core_http_json_json_u8_list *self);
void core_http_json_json_u8_list_space(struct core_http_json_json_u8_list *self);
bool core_http_json_json_u8_list_take(struct core_http_json_json_u8_list *self, uint8_t b);
bool core_http_json_json_u8_list_expect(struct core_http_json_json_u8_list *self, uint8_t b, struct core_fault *error);
bool core_http_json_json_u8_list_literal(struct core_http_json_json_u8_list *self, struct u8_list tail, struct core_fault *error);
bool core_http_json_json_u8_list_hex(struct core_http_json_json_u8_list *self, size_t *left, uint16_t *out, struct core_fault *error);
// One string token, validated and unescaped, handed to `emit` in pieces: each run of plain ASCII
// as one piece, each escape and each multibyte character as its own. A failure is reported after
// the run before it is emitted, so `emit`'s own refusal of an earlier byte comes first, as when
// every character was a piece.
bool core_http_json_json_u8_list_string(struct core_http_json_json_u8_list *self, bool (*emit)(void *context, struct slice, struct core_fault *error), void *context, struct core_fault *error);
// Which of `names` the member name at the cursor is; a name longer than `max` is none.
bool core_http_json_json_u8_list_name(struct core_http_json_json_u8_list *self, struct slice_list names, size_t max, struct size_option *out, struct core_fault *error);
#endif
