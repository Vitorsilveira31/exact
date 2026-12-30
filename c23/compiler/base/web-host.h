// Host parsing of the WHATWG URL Standard, as the url crate does it: domains through UTS 46,
// IPv4 and IPv6 addresses, and opaque hosts of non-special schemes.
#ifndef COMPILER_BASE_WEB_HOST_H
#define COMPILER_BASE_WEB_HOST_H
#include "outside.h"

// The texts of the url crate's `ParseError`.
enum web_error : uint8_t {
    WEB_ERROR_EMPTY_HOST,
    WEB_ERROR_IDNA,
    WEB_ERROR_INVALID_PORT,
    WEB_ERROR_INVALID_IPV4,
    WEB_ERROR_INVALID_IPV6,
    WEB_ERROR_INVALID_DOMAIN_CHARACTER,
    WEB_ERROR_RELATIVE_WITHOUT_BASE,
};
struct slice web_error_text(enum web_error error);

struct web_host {
    enum web_host_kind kind;
    struct slice text; // as `host_str()` prints it
    uint8_t address[16];
};
// `Host::parse` for a special scheme, `Host::parse_opaque` otherwise.
bool web_host_parse(struct slice input, bool special, struct web_host *out, enum web_error *error);
#endif
