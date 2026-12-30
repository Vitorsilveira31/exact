// Copies, equality and order of the types of clipboard.h.
#include "clipboard.h"

struct exact_clipboard_buffer exact_clipboard_buffer_clone(const struct exact_clipboard_buffer *x) {
    return *x;
}
bool exact_clipboard_buffer_equal(const struct exact_clipboard_buffer *a, const struct exact_clipboard_buffer *b) {
    return (a->ptr == b->ptr || (a->ptr && b->ptr && (*a->ptr) == (*b->ptr))) && a->len == b->len;
}
int exact_clipboard_buffer_compare(const struct exact_clipboard_buffer *a, const struct exact_clipboard_buffer *b) {
    int order = (!a->ptr || !b->ptr ? !!a->ptr - !!b->ptr : ((*a->ptr) > (*b->ptr)) - ((*a->ptr) < (*b->ptr)));
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
struct sanitize_error sanitize_error_clone(const struct sanitize_error *x) {
    return *x;
}
bool sanitize_error_equal(const struct sanitize_error *a, const struct sanitize_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SANITIZE_ERROR_PAYLOAD_TOO_LARGE:
        return a->payload_too_large.bytes == b->payload_too_large.bytes && a->payload_too_large.max == b->payload_too_large.max;
    case SANITIZE_ERROR_INVALID_CHUNK_TYPE:
        return u8_x4_equal(&a->invalid_chunk_type.chunk_type, &b->invalid_chunk_type.chunk_type);
    case SANITIZE_ERROR_BAD_CHUNK_CRC:
        return u8_x4_equal(&a->bad_chunk_crc.chunk_type, &b->bad_chunk_crc.chunk_type);
    case SANITIZE_ERROR_UNKNOWN_CRITICAL_CHUNK:
        return u8_x4_equal(&a->unknown_critical_chunk.chunk_type, &b->unknown_critical_chunk.chunk_type);
    default:
        return true;
    }
}
int sanitize_error_compare(const struct sanitize_error *a, const struct sanitize_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SANITIZE_ERROR_PAYLOAD_TOO_LARGE: {
        int order = (a->payload_too_large.bytes > b->payload_too_large.bytes) - (a->payload_too_large.bytes < b->payload_too_large.bytes);
        return order ? order : (a->payload_too_large.max > b->payload_too_large.max) - (a->payload_too_large.max < b->payload_too_large.max);
    }
    case SANITIZE_ERROR_INVALID_CHUNK_TYPE: {
        return u8_x4_compare(&a->invalid_chunk_type.chunk_type, &b->invalid_chunk_type.chunk_type);
    }
    case SANITIZE_ERROR_BAD_CHUNK_CRC: {
        return u8_x4_compare(&a->bad_chunk_crc.chunk_type, &b->bad_chunk_crc.chunk_type);
    }
    case SANITIZE_ERROR_UNKNOWN_CRITICAL_CHUNK: {
        return u8_x4_compare(&a->unknown_critical_chunk.chunk_type, &b->unknown_critical_chunk.chunk_type);
    }
    default:
        return 0;
    }
}
struct sanitize_tag sanitize_tag_clone(const struct sanitize_tag *x) {
    return *x;
}
bool sanitize_tag_equal(const struct sanitize_tag *a, const struct sanitize_tag *b) {
    return slice_equal(a->name, b->name) && a->end == b->end && slice_option_equal(a->href, b->href);
}
int sanitize_tag_compare(const struct sanitize_tag *a, const struct sanitize_tag *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    return order ? order : slice_option_compare(a->href, b->href);
}
struct clipboard_writer clipboard_writer_clone(const struct clipboard_writer *x) {
    struct clipboard_writer copy = *x;
    copy.door = module_door_clone(&copy.door);
    copy.coordinators = host_coordinator_registry_clone(&copy.coordinators);
    return copy;
}
bool clipboard_writer_equal(const struct clipboard_writer *a, const struct clipboard_writer *b) {
    return module_door_equal(&a->door, &b->door) && host_coordinator_registry_equal(&a->coordinators, &b->coordinators) && a->owner == b->owner;
}
int clipboard_writer_compare(const struct clipboard_writer *a, const struct clipboard_writer *b) {
    int order = module_door_compare(&a->door, &b->door);
    if (!order) order = host_coordinator_registry_compare(&a->coordinators, &b->coordinators);
    return order ? order : (a->owner > b->owner) - (a->owner < b->owner);
}
struct sanitize_tag_size_pair sanitize_tag_size_pair_clone(const struct sanitize_tag_size_pair *x) {
    return *x;
}
bool sanitize_tag_size_pair_equal(const struct sanitize_tag_size_pair *a, const struct sanitize_tag_size_pair *b) {
    return sanitize_tag_equal(&a->first, &b->first) && a->second == b->second;
}
int sanitize_tag_size_pair_compare(const struct sanitize_tag_size_pair *a, const struct sanitize_tag_size_pair *b) {
    int order = sanitize_tag_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct sanitize_tag_size_pair_option sanitize_tag_size_pair_option_clone(struct sanitize_tag_size_pair_option x) {
    return x;
}
bool sanitize_tag_size_pair_option_equal(struct sanitize_tag_size_pair_option a, struct sanitize_tag_size_pair_option b) {
    return a.some == b.some && (!a.some || sanitize_tag_size_pair_equal(&a.value, &b.value));
}
int sanitize_tag_size_pair_option_compare(struct sanitize_tag_size_pair_option a, struct sanitize_tag_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sanitize_tag_size_pair_compare(&a.value, &b.value);
}
struct exact_clipboard_status_x11 exact_clipboard_status_x11_clone(const struct exact_clipboard_status_x11 *x) {
    return *x;
}
bool exact_clipboard_status_x11_equal(const struct exact_clipboard_status_x11 *a, const struct exact_clipboard_status_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int exact_clipboard_status_x11_compare(const struct exact_clipboard_status_x11 *a, const struct exact_clipboard_status_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct clipboard_writer_option clipboard_writer_option_clone(struct clipboard_writer_option x) {
    struct clipboard_writer_option copy = x;
    if (copy.some) copy.value = clipboard_writer_clone(&copy.value);
    return copy;
}
bool clipboard_writer_option_equal(struct clipboard_writer_option a, struct clipboard_writer_option b) {
    return a.some == b.some && (!a.some || clipboard_writer_equal(&a.value, &b.value));
}
int clipboard_writer_option_compare(struct clipboard_writer_option a, struct clipboard_writer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return clipboard_writer_compare(&a.value, &b.value);
}
struct exact_clipboard_status_list exact_clipboard_status_list_clone(struct exact_clipboard_status_list x) {
    struct exact_clipboard_status_list copy = COPY(x);
    return copy;
}
bool exact_clipboard_status_list_equal(struct exact_clipboard_status_list a, struct exact_clipboard_status_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int exact_clipboard_status_list_compare(struct exact_clipboard_status_list a, struct exact_clipboard_status_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
