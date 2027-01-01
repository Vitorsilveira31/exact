// host/windows/api/src/package.rs: SHA-256 desktop package framing.
#include "dev-desktop-package.h"
#include "../base/outside.h"
#include <string.h>

bool dev_desktop_package_encode(struct slice header, struct slice_list payloads,
                                struct u8_list *out, struct slice *error) {
    if (!out || !header.at || !header.length || memchr(header.at, '\n', header.length)) {
        if (error)
            *error = TEXT("invalid desktop package header");
        return false;
    }
    size_t payload_length = 0;
    EACH (part, payloads) {
        if (part->length && !part->at) {
            if (error)
                *error = TEXT("invalid desktop package payload");
            return false;
        }
        if (payload_length > SIZE_MAX - part->length) {
            if (error)
                *error = TEXT("desktop package is too large");
            return false;
        }
        payload_length += part->length;
    }
    if (payload_length > SIZE_MAX - header.length - 33
        || payload_length + header.length + 33 > UINT32_MAX) {
        if (error)
            *error = TEXT("desktop package is too large");
        return false;
    }
    uint32_t body_length = (uint32_t)(header.length + 1 + payload_length);
    uint32_t length = body_length + 32;
    uint8_t *bytes = allocate(length);
    uint8_t *body = bytes + 32;
    memcpy(body, header.at, header.length);
    body[header.length] = '\n';
    uint32_t offset = (uint32_t)header.length + 1;
    EACH (part, payloads) {
        if (part->length)
            memcpy(body + offset, part->at, part->length);
        offset += part->length;
    }
    struct u8_x32 digest = sha256((struct slice){(const char *)body, body_length});
    memcpy(bytes, digest.at, sizeof digest.at);
    *out = (struct u8_list){bytes, length, length};
    if (error)
        *error = (struct slice){};
    return true;
}
