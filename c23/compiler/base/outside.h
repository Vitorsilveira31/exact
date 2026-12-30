// What the compiler takes from other libraries.
#ifndef COMPILER_OUTSIDE_H
#define COMPILER_OUTSIDE_H
#include "common.h"

// ---- SHA-256 (FIPS 180-4) ------------------------------------------------------------------------

struct sha256 {
    uint32_t state[8];
    uint64_t size;
    uint8_t block[64];
};
struct sha256 sha256_start(void);
void sha256_add(struct sha256 *h, struct slice bytes);
struct u8_x32 sha256_finish(struct sha256 *h);
struct u8_x32 sha256(struct slice bytes); // `Sha256::digest(bytes)`
struct slice hex_text(const uint8_t *bytes, size_t count); // lower case, two digits each: `{:x}` of a digest

// ---- JSON without its values read -------------------------------------------------------------------

// `serde_json::from_str::<BTreeMap<String, &RawValue>>`: an object's members, each with the text of its value.
bool json_members(struct slice text, struct slice_slice_map *out, struct slice *error);

// ---- versions (the semver crate, 1.0) --------------------------------------------------------------

struct semver {
    uint64_t major, minor, patch;
    struct slice pre, build;
};
enum semver_operator : uint8_t {
    SEMVER_EXACT,
    SEMVER_GREATER,
    SEMVER_GREATER_EQUAL,
    SEMVER_LESS,
    SEMVER_LESS_EQUAL,
    SEMVER_TILDE,
    SEMVER_CARET,
    SEMVER_WILDCARD,
};
struct semver_comparator {
    enum semver_operator operator;
    uint64_t major;
    bool has_minor, has_patch;
    uint64_t minor, patch;
    struct slice pre;
};
struct semver_range { // `VersionReq`
    struct semver_comparator *at;
    uint32_t count, room;
};
bool semver_parse(struct slice text, struct semver *out, struct slice *error);
bool semver_range_parse(struct slice text, struct semver_range *out, struct slice *error);
bool semver_range_has(struct semver_range range, struct semver version); // `req.matches(&version)`

// ---- URLs (WHATWG, as the url crate, 2.5) ------------------------------------------------------------

enum web_host_kind : uint8_t { WEB_HOST_NONE, WEB_HOST_DOMAIN, WEB_HOST_IPV4, WEB_HOST_IPV6 };
struct web_url {
    struct slice text; // serialized: `as_str()`
    struct slice scheme, username, path;
    struct slice_option password, query, fragment;
    enum web_host_kind host_kind;
    struct slice host; // as `host_str()` prints it, an IPv6 address in its brackets
    uint8_t address[16]; // of an IP address; IPv4 uses the first four
    struct u16_option port; // none for the scheme's own
};
bool web_url_parse(struct slice text, struct web_url *out, struct slice *error); // `Url::parse`
bool web_url_is_loopback(const struct web_url *url); // an address that `is_loopback()`
struct slice web_url_origin(const struct web_url *url); // `origin().ascii_serialization()`
struct u16_option web_url_port(const struct web_url *url); // `port_or_known_default()`

// The fields of a query, decoded: `form_urlencoded::parse`, in their order.
struct slice_slice_pair_list form_fields(struct slice query);

// ---- regular expressions (the regex crate's syntax) -----------------------------------------------------

struct regex;
bool regex_new(struct slice pattern, struct regex **out, struct slice *error);
bool regex_is_match(const struct regex *r, struct slice text); // anywhere in the text

// ---- images ----------------------------------------------------------------------------------------------

// Decodes every row of a PNG file, as the png crate (0.18); false with its message when it cannot.
bool png_check(struct u8_list bytes, struct slice *error);

// ---- languages and names ------------------------------------------------------------------------------------

// Whether the text is a locale whose likely script runs from right to left (CLDR, all languages).
bool locale_is_right_to_left(struct slice text);
// NFD(casefold(NFD(text))): equal for names that differ only in case or in how accents are written.
struct slice text_caseless(struct slice text);

// ---- time zones (tzdb 0.7.4) ----------------------------------------------------------------------------------

struct slice_list time_zone_names(void); // `TZ_NAMES`, in its order
bool time_zone_data(struct slice name, struct u8_list *out); // `raw_tz_by_name`: a TZif file, or false
// ---- TOML and globs ---------------------------------------------------------------------------

// A TOML document as a JSON object, as the toml crate (1.2) reads it into a table whose keys are sorted. A date or
// time is an object with one member, "$__toml_private_datetime", as the crate gives it to serde. False with the
// text of the crate's error, which quotes the line.
bool toml_parse(struct slice text, struct json *out, struct slice *error);
// What `toml::to_string` writes for a table. False with the error's text, such as for a null.
bool toml_print(const struct json *table, struct slice *out, struct slice *error);
// Whether the glob crate's `Pattern::new(pattern)` is valid and matches the whole path, with
// `require_literal_separator` set and the other options at their defaults.
bool glob_matches(struct slice pattern, struct slice path);

#endif
