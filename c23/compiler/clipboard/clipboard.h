// `@exact/clipboard`: W3C Async Clipboard schema, the shared Rust PNG/APNG and HTML sanitizer
// link unit, and TTL temp-file cleanup (LLP 1172.008.000 §3.7, LLP 1172.008 E3).
#ifndef COMPILER_CLIPBOARD_H
#define COMPILER_CLIPBOARD_H
#include "../modules/modules.h"
#include "../door/door.h"
#include "../doubles/doubles.h"

// Bytes Rust allocated and lent to the caller until `exact_clipboard_buffer_free`.
struct exact_clipboard_buffer {
    uint8_t *ptr;
    size_t len;
};

// A sanitize call's status; `exact_clipboard_status_code` names each.
enum exact_clipboard_status : uint8_t {
    EXACT_CLIPBOARD_STATUS_OK = 0,
    EXACT_CLIPBOARD_STATUS_PAYLOAD_TOO_LARGE = 1,
    EXACT_CLIPBOARD_STATUS_INVALID_PNG_SIGNATURE = 2,
    EXACT_CLIPBOARD_STATUS_TRUNCATED_CHUNK = 3,
    EXACT_CLIPBOARD_STATUS_INVALID_CHUNK_TYPE = 4,
    EXACT_CLIPBOARD_STATUS_BAD_CHUNK_CRC = 5,
    EXACT_CLIPBOARD_STATUS_MISSING_IHDR = 6,
    EXACT_CLIPBOARD_STATUS_MISSING_IEND = 7,
    EXACT_CLIPBOARD_STATUS_UNKNOWN_CRITICAL_CHUNK = 8,
    EXACT_CLIPBOARD_STATUS_INVALID_UTF8 = 9,
    EXACT_CLIPBOARD_STATUS_NULL_ARGUMENT = 10,
};

enum sanitize_error_kind : uint8_t {
    SANITIZE_ERROR_PAYLOAD_TOO_LARGE,
    SANITIZE_ERROR_INVALID_PNG_SIGNATURE,
    SANITIZE_ERROR_TRUNCATED_CHUNK,
    SANITIZE_ERROR_INVALID_CHUNK_TYPE,
    SANITIZE_ERROR_BAD_CHUNK_CRC,
    SANITIZE_ERROR_MISSING_IHDR,
    SANITIZE_ERROR_MISSING_IEND,
    SANITIZE_ERROR_UNKNOWN_CRITICAL_CHUNK,
};
struct sanitize_error {
    enum sanitize_error_kind kind;
    union {
        struct {
            size_t bytes;
            size_t max;
        } payload_too_large;
        struct {
            struct u8_x4 chunk_type;
        } invalid_chunk_type;
        struct {
            struct u8_x4 chunk_type;
        } bad_chunk_crc;
        struct {
            struct u8_x4 chunk_type;
        } unknown_critical_chunk;
    };
};

struct sanitize_tag {
    struct slice name;
    bool end;
    struct slice_option href;
};

struct clipboard_writer {
    struct module_door door;
    struct host_coordinator_registry coordinators;
    uint64_t owner;
};

struct sanitize_tag_size_pair {
    struct sanitize_tag first;
    size_t second;
};

struct sanitize_tag_size_pair_option {
    bool some;
    struct sanitize_tag_size_pair value;
};

struct exact_clipboard_status_x11 {
    enum exact_clipboard_status at[11];
};

struct clipboard_writer_option {
    bool some;
    struct clipboard_writer value;
};

struct exact_clipboard_status_list {
    enum exact_clipboard_status *at;
    uint32_t count, room;
};

#include "support.h"

// ---- modules/packages/clipboard/src/apple_writer.rs --------------------------------------------

#if EXACT_IOS || EXACT_MACOS
// The host creates one writer for a mounted session and its compiled grant closure.
struct clipboard_writer *exact_clipboard_writer_open(uint64_t session, uint64_t generation, bool granted);
// # Safety
// The writer is live and exclusive. The UTF-8 input is readable for this call
// and `request` is writable. A successful begin requires one matching finish.
bool exact_clipboard_writer_begin(struct clipboard_writer *writer, const uint8_t *text, size_t len, bool foreground, uint64_t *request);
// # Safety
// The serial presenter owns the writer and reports the outcome of this request.
bool exact_clipboard_writer_finish(struct clipboard_writer *writer, uint64_t request, bool succeeded);
// # Safety
// The caller relinquishes the writer after its last call.
void exact_clipboard_writer_close(struct clipboard_writer *writer);
#endif
// ---- modules/packages/clipboard/src/ffi.rs -----------------------------------------------------

extern const struct exact_clipboard_buffer EXACT_CLIPBOARD_BUFFER_EMPTY;
extern const struct exact_clipboard_status_list EXACT_CLIPBOARD_STATUS_ALL;
enum exact_clipboard_status exact_clipboard_status_of(const struct sanitize_error *error);
struct slice exact_clipboard_status_code_cstr(enum exact_clipboard_status self);
// The wire code, as `SanitizeError::code` names a sanitizer refusal.
struct slice exact_clipboard_status_own_code(enum exact_clipboard_status self);
// # Safety
// `input` points at `len` readable bytes (or `len` is 0); `out` is writable.
int32_t ffi_run(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out, bool (*sanitize)(struct u8_list, struct u8_list *out, enum exact_clipboard_status *error));
// Sanitizes UTF-8 HTML into `out`.
//
// # Safety
// `input` points at `len` readable bytes (or `len` is 0); `out` is writable.
int32_t exact_clipboard_sanitize_html(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out);
// Projects the UTF-8 output of `exact_clipboard_sanitize_html` to plain text.
//
// # Safety
// `input` points at `len` readable bytes (or `len` is 0) and `out` is writable.
int32_t exact_clipboard_plain_text(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out);
// Sanitizes a PNG/APNG into `out`.
//
// # Safety
// `input` points at `len` readable bytes (or `len` is 0); `out` is writable.
int32_t exact_clipboard_sanitize_png(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out);
// Returns a buffer a sanitize call wrote, and empties it; freeing it twice is harmless.
//
// # Safety
// `buffer` is null or holds what a sanitize call wrote (or the empty buffer).
void exact_clipboard_buffer_free(struct exact_clipboard_buffer *buffer);
// The static, NUL-terminated wire code of a status (`UNKNOWN_STATUS` for any other value).
const char *exact_clipboard_status_code(int32_t status);
// ---- modules/packages/clipboard/src/identity.rs ------------------------------------------------

#define IDENTITY_PACKAGE_ID TEXT("@exact/clipboard")
#define IDENTITY_CORE TEXT("core")
// The slice of `writeUrl`.
#define IDENTITY_LINK TEXT("link")
// The slice of `clipboardKinds`.
#define IDENTITY_KINDS TEXT("kinds")
// The slice of the call that finds an address without reading the clipboard.
#define IDENTITY_DETECT TEXT("detect")
#define IDENTITY_READ_TEXT TEXT("readText")
#define IDENTITY_HAS_WEB_URL TEXT("hasProbableWebURL")
#define IDENTITY_WRITE_TEXT TEXT("writeText")
#define IDENTITY_WRITE_HTML TEXT("writeHtml")
#define IDENTITY_WRITE_URL TEXT("writeUrl")
#define IDENTITY_CHANGES TEXT("clipboardKinds")
#define IDENTITY_SENSITIVE TEXT("sensitive")
#define IDENTITY_EXPIRES_IN TEXT("expiresIn")
// The code of a write that Android cannot hand to the system.
#define IDENTITY_TOO_LARGE TEXT("TooLarge")
// ---- modules/packages/clipboard/src/lib.rs -----------------------------------------------------

struct module_schema clipboard_schema(void);
// ---- modules/packages/clipboard/src/sanitize.rs ------------------------------------------------

// Clipboard payload ceiling (64 MiB, matching LLP 1172.008.000 §3.7).
enum : size_t { MAX_CLIPBOARD_BYTES = 67108864 };
extern const struct u8_x8 *const PNG_SIGNATURE;
// Chunks the PNG sanitizer keeps: image data, palette, transparency, colour space and APNG
// animation. Text and metadata chunks are stripped.
extern const struct u8_x4_list ALLOWED_PNG_CHUNKS;
// Tags the HTML sanitizer emits. `br` and `hr` are void.
extern const struct slice_list ALLOWED_TAGS;
// Tags whose whole body is dropped up to the matching end tag.
extern const struct slice_list DROP_BODY_TAGS;
// Deepest nesting of emitted elements.
enum : size_t { SANITIZE_MAX_DEPTH = 256 };
bool sanitize_check_cap(size_t len, struct sanitize_error *error);
// Validates and sanitizes a PNG/APNG payload by the rules in the module comment.
bool sanitize_png(struct u8_list bytes, struct u8_list *out, struct sanitize_error *error);
// IEEE CRC-32 as PNG chunks carry it.
uint32_t sanitize_crc32_ieee(struct u8_list data);
void sanitize_escape_into(struct builder *out, struct slice text);
// The `href` value as emitted: decoded, with C0 controls and DEL removed and outer spaces
// trimmed. `None` unless it begins with an allowed scheme.
struct slice_option sanitize_safe_href(struct slice raw);
// A block separates adjacent runs and each explicit break survives. Omit ruby annotations before
// decoding entities so escaped brackets always stay text.
struct slice sanitize_plain_text(struct slice clean);
// Rebuilds clipboard HTML from the allowlist in the module comment.
bool sanitize_html(struct slice input, struct slice *out, struct sanitize_error *error);
// ---- modules/packages/clipboard/src/writer.rs --------------------------------------------------

struct clipboard_writer_option clipboard_writer_open(uint64_t session, uint64_t generation, enum modules_target target, bool granted);
struct u64_option clipboard_writer_begin(struct clipboard_writer *self, struct slice text, bool foreground);
bool clipboard_writer_finish(struct clipboard_writer *self, uint64_t request, bool succeeded);
void clipboard_writer_drop(struct clipboard_writer *self);
#endif
