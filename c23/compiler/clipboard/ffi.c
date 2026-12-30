// modules/packages/clipboard/src/ffi.rs
#include "clipboard.h"
#include "../base/host.h"

static const enum exact_clipboard_status EXACT_CLIPBOARD_STATUS_ALL_1[] = {
    EXACT_CLIPBOARD_STATUS_OK,
    EXACT_CLIPBOARD_STATUS_PAYLOAD_TOO_LARGE,
    EXACT_CLIPBOARD_STATUS_INVALID_PNG_SIGNATURE,
    EXACT_CLIPBOARD_STATUS_TRUNCATED_CHUNK,
    EXACT_CLIPBOARD_STATUS_INVALID_CHUNK_TYPE,
    EXACT_CLIPBOARD_STATUS_BAD_CHUNK_CRC,
    EXACT_CLIPBOARD_STATUS_MISSING_IHDR,
    EXACT_CLIPBOARD_STATUS_MISSING_IEND,
    EXACT_CLIPBOARD_STATUS_UNKNOWN_CRITICAL_CHUNK,
    EXACT_CLIPBOARD_STATUS_INVALID_UTF8,
    EXACT_CLIPBOARD_STATUS_NULL_ARGUMENT,
};
const struct exact_clipboard_status_list EXACT_CLIPBOARD_STATUS_ALL = {(void *)EXACT_CLIPBOARD_STATUS_ALL_1,
                                                                       11, 0};

struct slice exact_clipboard_status_code_cstr(enum exact_clipboard_status self);
static bool ffi_sanitize_html_bytes(struct u8_list input, struct u8_list *out,
                                    enum exact_clipboard_status *error);
static bool ffi_plain_text_bytes(struct u8_list clean, struct u8_list *out,
                                 enum exact_clipboard_status *error);
static bool ffi_sanitize_png_bytes(struct u8_list input, struct u8_list *out,
                                   enum exact_clipboard_status *error);

// ffi.rs:27-30
const struct exact_clipboard_buffer EXACT_CLIPBOARD_BUFFER_EMPTY = {nullptr, 0};

// ffi.rs:65-76
enum exact_clipboard_status exact_clipboard_status_of(const struct sanitize_error *error) {
    switch (error->kind) {
    case SANITIZE_ERROR_PAYLOAD_TOO_LARGE:
        return EXACT_CLIPBOARD_STATUS_PAYLOAD_TOO_LARGE;
    case SANITIZE_ERROR_INVALID_PNG_SIGNATURE:
        return EXACT_CLIPBOARD_STATUS_INVALID_PNG_SIGNATURE;
    case SANITIZE_ERROR_TRUNCATED_CHUNK:
        return EXACT_CLIPBOARD_STATUS_TRUNCATED_CHUNK;
    case SANITIZE_ERROR_INVALID_CHUNK_TYPE:
        return EXACT_CLIPBOARD_STATUS_INVALID_CHUNK_TYPE;
    case SANITIZE_ERROR_BAD_CHUNK_CRC:
        return EXACT_CLIPBOARD_STATUS_BAD_CHUNK_CRC;
    case SANITIZE_ERROR_MISSING_IHDR:
        return EXACT_CLIPBOARD_STATUS_MISSING_IHDR;
    case SANITIZE_ERROR_MISSING_IEND:
        return EXACT_CLIPBOARD_STATUS_MISSING_IEND;
    case SANITIZE_ERROR_UNKNOWN_CRITICAL_CHUNK:
        return EXACT_CLIPBOARD_STATUS_UNKNOWN_CRITICAL_CHUNK;
    }
    UNREACHABLE("sanitize error kind");
}

// ffi.rs:78-92
struct slice exact_clipboard_status_code_cstr(enum exact_clipboard_status self) {
    switch (self) {
    case EXACT_CLIPBOARD_STATUS_OK:
        return TEXT("OK");
    case EXACT_CLIPBOARD_STATUS_PAYLOAD_TOO_LARGE:
        return TEXT("PAYLOAD_TOO_LARGE");
    case EXACT_CLIPBOARD_STATUS_INVALID_PNG_SIGNATURE:
        return TEXT("INVALID_PNG_SIGNATURE");
    case EXACT_CLIPBOARD_STATUS_TRUNCATED_CHUNK:
        return TEXT("TRUNCATED_CHUNK");
    case EXACT_CLIPBOARD_STATUS_INVALID_CHUNK_TYPE:
        return TEXT("INVALID_CHUNK_TYPE");
    case EXACT_CLIPBOARD_STATUS_BAD_CHUNK_CRC:
        return TEXT("BAD_CHUNK_CRC");
    case EXACT_CLIPBOARD_STATUS_MISSING_IHDR:
        return TEXT("MISSING_IHDR");
    case EXACT_CLIPBOARD_STATUS_MISSING_IEND:
        return TEXT("MISSING_IEND");
    case EXACT_CLIPBOARD_STATUS_UNKNOWN_CRITICAL_CHUNK:
        return TEXT("UNKNOWN_CRITICAL_CHUNK");
    case EXACT_CLIPBOARD_STATUS_INVALID_UTF8:
        return TEXT("INVALID_UTF8");
    case EXACT_CLIPBOARD_STATUS_NULL_ARGUMENT:
        return TEXT("NULL_ARGUMENT");
    }
    UNREACHABLE("clipboard status");
}

// ffi.rs:101-106
// The HTML sanitizer over UTF-8 bytes.
static bool ffi_sanitize_html_bytes(struct u8_list input, struct u8_list *out,
                                    enum exact_clipboard_status *error) {
    struct slice text = text_of_bytes(input);
    if (!text_is_utf8(text)) {
        *error = EXACT_CLIPBOARD_STATUS_INVALID_UTF8;
        return false;
    }
    struct slice html = {};
    struct sanitize_error refusal = {};
    if (!sanitize_html(text, &html, &refusal)) {
        *error = exact_clipboard_status_of(&refusal);
        return false;
    }
    *out = bytes_of_text(html);
    return true;
}

// ffi.rs:108-111
static bool ffi_plain_text_bytes(struct u8_list clean, struct u8_list *out,
                                 enum exact_clipboard_status *error) {
    struct slice html = text_of_bytes(clean);
    if (!text_is_utf8(html)) {
        *error = EXACT_CLIPBOARD_STATUS_INVALID_UTF8;
        return false;
    }
    *out = bytes_of_text(sanitize_plain_text(html));
    return true;
}

// ffi.rs:114-116
// The PNG/APNG sanitizer.
static bool ffi_sanitize_png_bytes(struct u8_list input, struct u8_list *out,
                                   enum exact_clipboard_status *error) {
    struct sanitize_error refusal = {};
    if (!sanitize_png(input, out, &refusal)) {
        *error = exact_clipboard_status_of(&refusal);
        return false;
    }
    return true;
}

// ffi.rs:120-154
int32_t ffi_run(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out,
                bool (*sanitize)(struct u8_list, struct u8_list *out, enum exact_clipboard_status *error)) {
    HOST_CALL;
    if (!out)
        return EXACT_CLIPBOARD_STATUS_NULL_ARGUMENT;
    // Always initialize `*out` immediately so callers cleaning up via
    // `exact_clipboard_buffer_free(&out)` never observe uninitialized memory on any error path.
    *out = EXACT_CLIPBOARD_BUFFER_EMPTY;
    if (!input && len != 0)
        return EXACT_CLIPBOARD_STATUS_NULL_ARGUMENT;
    if (len > UINT32_MAX)
        return EXACT_CLIPBOARD_STATUS_PAYLOAD_TOO_LARGE;
    struct u8_list bytes = {};
    if (len)
        bytes = (struct u8_list){(uint8_t *)input, (uint32_t)len, (uint32_t)len};
    struct u8_list clean = {};
    enum exact_clipboard_status status = EXACT_CLIPBOARD_STATUS_OK;
    if (sanitize(bytes, &clean, &status)) {
        // Rust gives an empty output a non-null pointer too (a dangling one), so the host sees a buffer.
        uint8_t *at = clean.at ? clean.at : NEW(uint8_t);
        *out = (struct exact_clipboard_buffer){.ptr = hold(at), .len = clean.count};
    }
    return status;
}

// ffi.rs:161-168
int32_t exact_clipboard_sanitize_html(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out) {
    return ffi_run(input, len, out, ffi_sanitize_html_bytes);
}

// ffi.rs:175-182
int32_t exact_clipboard_plain_text(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out) {
    return ffi_run(input, len, out, ffi_plain_text_bytes);
}

// ffi.rs:189-196
int32_t exact_clipboard_sanitize_png(const uint8_t *input, size_t len, struct exact_clipboard_buffer *out) {
    return ffi_run(input, len, out, ffi_sanitize_png_bytes);
}

// ffi.rs:203-215
void exact_clipboard_buffer_free(struct exact_clipboard_buffer *buffer) {
    HOST_CALL;
    if (!buffer)
        return;
    if (buffer->ptr)
        let_go(buffer->ptr);
    *buffer = EXACT_CLIPBOARD_BUFFER_EMPTY;
}

// ffi.rs:219-225
const char *exact_clipboard_status_code(int32_t status) {
    EACH (s, EXACT_CLIPBOARD_STATUS_ALL) {
        if ((int32_t)*s == status)
            return exact_clipboard_status_code_cstr(*s).at;
    }
    return TEXT("UNKNOWN_STATUS").at;
}
