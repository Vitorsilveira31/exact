// trust/src/origin.rs (LLP 1193 D2.1)
#include "../../base/flags.h"
#if EXACT_DELIVERY
#include "../trust.h"
#include "../../base/socket.h"

static bool https_host(struct slice host) {
    if (slice_starts(host, TEXT("[")) && slice_ends(host, TEXT("]"))) {
        struct ip_address ip;
        return ip_address_parse(slice_range(host, 1, host.length - 1), &ip) && ip.version == IP_V6;
    }
    slice_strip_suffix(host, TEXT("."), &host);
    if (!host.length || host.length > 253)
        return false;
    EACH (label, slice_split(host, TEXT("."))) {
        if (!label->length || label->length > 63 || label->at[0] == '-' || label->at[label->length - 1] == '-')
            return false;
        for (uint32_t i = 0; i < label->length; i++)
            if (!is_ascii_alphanumeric(label->at[i]) && label->at[i] != '-')
                return false;
    }
    return true;
}

static bool valid_path(struct slice path) {
    static const char punctuation[] = "/-._~!$&'()*+,;=:@";
    for (uint32_t i = 0; i < path.length; i++) {
        unsigned char c = path.at[i];
        if (c == '%') {
            if (path.length - i < 3 || !is_ascii_hex(path.at[i + 1]) || !is_ascii_hex(path.at[i + 2]))
                return false;
            i += 2;
        } else if (!is_ascii_alphanumeric(c) && !memchr(punctuation, c, sizeof punctuation - 1)) {
            return false;
        }
    }
    return true;
}

bool trust_valid_origin_url(struct slice origin, bool allow_loopback_http) {
    struct slice scheme, rest;
    TRY(slice_split_once(origin, TEXT("://"), &scheme, &rest));
    struct slice authority = rest, path = {};
    slice_split_once(rest, TEXT("/"), &authority, &path);
    if (!authority.length || !valid_path(path))
        return false;
    struct slice host = authority, port;
    if (!slice_ends(authority, TEXT("]")) && slice_rsplit_once(authority, TEXT(":"), &host, &port)) {
        for (uint32_t i = 0; i < port.length; ++i)
            if (!is_ascii_digit(port.at[i]))
                return false;
        uint16_t value;
        if (!slice_u16(port, &value) || !value)
            return false;
    }
    if (slice_is(scheme, "https"))
        return https_host(host);
    return allow_loopback_http && slice_is(scheme, "http") && slice_in(host, "127.0.0.1", "[::1]");
}
#endif
