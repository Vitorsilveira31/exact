// grants/src/local.rs
#include "grants.h"

static bool local_v4(uint32_t address, bool loopback);
static bool local_v6(const uint8_t address[16], bool loopback);

// Rust's `Ipv4Addr::from_str`: four decimal octets, each without a sign or a leading zero.
static bool local_parse_v4(struct slice text, uint32_t *out) {
    struct slice_list octets = slice_split(text, TEXT("."));
    if (octets.count != 4)
        return false;
    uint32_t address = 0;
    EACH (octet, octets) {
        if (octet->length == 0 || octet->length > 3 || (octet->length > 1 && octet->at[0] == '0'))
            return false;
        uint32_t value = 0;
        for (uint32_t i = 0; i < octet->length; i++) {
            if (!is_ascii_digit(octet->at[i]))
                return false;
            value = value * 10 + (uint32_t)(octet->at[i] - '0');
        }
        if (value > 255)
            return false;
        address = (address << 8) | value;
    }
    *out = address;
    return true;
}

// Rust's `Ipv6Addr::from_str`, read through the WHATWG URL parser as a bracketed host. Text without a
// colon is not an address.
static bool local_parse_v6(struct slice text, uint8_t address[16]) {
    if (!slice_contains(text, TEXT(":")))
        return false;
    // An address has only hex digits, colons and dots. Anything else (`]`, `/`, `#`) would end the host
    // in the URL built below, and the rest would still parse.
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_hex(text.at[i]) && text.at[i] != ':' && text.at[i] != '.')
            return false;
    struct web_url url = {};
    struct slice error = {};
    if (!web_url_parse(format("https://[{}]/", text), &url, &error) || url.host_kind != WEB_HOST_IPV6)
        return false;
    for (uint32_t i = 0; i < 16; i++)
        address[i] = url.address[i];
    return true;
}

// Segment `i` of an IPv6 address, as `Ipv6Addr::segments` gives it.
static uint16_t local_segment(const uint8_t address[16], uint32_t i) {
    return (uint16_t)((address[2 * i] << 8) | address[2 * i + 1]);
}

// The IPv4 address that an IPv4-mapped IPv6 address carries (`Ipv6Addr::to_ipv4_mapped`).
static bool local_mapped_v4(const uint8_t address[16], uint32_t *out) {
    for (uint32_t i = 0; i < 10; i++)
        if (address[i] != 0)
            return false;
    if (address[10] != 0xff || address[11] != 0xff)
        return false;
    *out =
        (uint32_t)address[12] << 24 | (uint32_t)address[13] << 16 | (uint32_t)address[14] << 8 | address[15];
    return true;
}

// local.rs:21-39
bool local_is_local_network(struct slice host, bool loopback) {
    host = slice_ascii_lower(host);
    if (local_is_cloud_metadata(host))
        return false;
    if (slice_starts(host, TEXT("[")) && slice_ends(host, TEXT("]"))) {
        uint8_t address[16] = {};
        struct slice inner = slice_range(host, 1, host.length - 1);
        return local_parse_v6(inner, address) && local_v6(address, loopback);
    }
    uint32_t v4 = 0;
    if (local_parse_v4(host, &v4))
        return local_v4(v4, loopback);
    struct slice name = host;
    if (slice_ends(name, TEXT(".")))
        name = slice_to(name, name.length - 1);
    if (subsumes_host_has_empty_label(name))
        return false;
    return (slice_ends(name, TEXT(".local")) && name.length > TEXT(".local").length)
           || (loopback && slice_is(name, "localhost"));
}

// local.rs:43-56
bool local_is_cloud_metadata(struct slice host) {
    if (slice_starts(host, TEXT("[")) && slice_ends(host, TEXT("]")))
        host = slice_range(host, 1, host.length - 1);
    uint32_t v4 = 0;
    if (local_parse_v4(host, &v4))
        return v4 == 0xa9fea9feu || v4 == 0xa9feaa02u || v4 == 0xa9feaa17u;
    uint8_t address[16] = {};
    if (!local_parse_v6(host, address))
        return false;
    if (local_mapped_v4(address, &v4))
        return v4 == 0xa9fea9feu || v4 == 0xa9feaa02u || v4 == 0xa9feaa17u;
    bool zero_middle = true;
    for (uint32_t i = 2; i < 7; i++)
        zero_middle = zero_middle && local_segment(address, i) == 0;
    uint16_t last = local_segment(address, 7);
    bool unique_local = local_segment(address, 0) == 0xfd00 && local_segment(address, 1) == 0x0ec2
                        && (last == 0x0254 || last == 0x0023);
    bool cloud_container =
        local_segment(address, 0) == 0xfd20 && local_segment(address, 1) == 0x00ce && last == 0x0254;
    return zero_middle && (unique_local || cloud_container);
}

// local.rs:62-75
bool local_is_service_type(struct slice kind) {
    struct slice rest = {};
    if (!slice_strip_suffix(kind, TEXT("._tcp"), &rest) && !slice_strip_suffix(kind, TEXT("._udp"), &rest))
        return false;
    struct slice name = {};
    if (!slice_strip_prefix(rest, TEXT("_"), &name))
        return false;
    if (name.length < 1 || name.length > 15)
        return false;
    bool letter = false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint32_t c = name.at[i];
        if (!is_ascii_alphanumeric(c) && c != '-')
            return false;
        letter = letter || is_ascii_letter(c);
    }
    return letter && name.at[0] != '-' && name.at[name.length - 1] != '-'
           && !slice_contains(name, TEXT("--"));
}

// local.rs:77-79
static bool local_v4(uint32_t address, bool loopback) {
    uint32_t a = address >> 24, b = (address >> 16) & 0xff;
    bool is_private = a == 10 || (a == 172 && (b & 0xf0) == 16) || (a == 192 && b == 168);
    bool link_local = a == 169 && b == 254;
    bool is_loopback = a == 127;
    return is_private || link_local || (loopback && is_loopback);
}

// local.rs:81-87
static bool local_v6(const uint8_t address[16], bool loopback) {
    uint32_t v4 = 0;
    if (local_mapped_v4(address, &v4))
        return local_v4(v4, loopback);
    uint16_t first = local_segment(address, 0);
    bool is_loopback = true;
    for (uint32_t i = 0; i < 15; i++)
        is_loopback = is_loopback && address[i] == 0;
    is_loopback = is_loopback && address[15] == 1;
    return (first & 0xfe00) == 0xfc00 || (first & 0xffc0) == 0xfe80 || (loopback && is_loopback);
}
