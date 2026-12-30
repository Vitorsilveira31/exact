// location/src/url.rs
#include "location.h"

static struct slice url_without_authority(struct slice input);

// Drops `prefix` when the text starts with it.
static struct slice url_strip(struct slice input, struct slice prefix) {
    struct slice rest = input;
    slice_strip_prefix(input, prefix, &rest);
    return rest;
}

// url.rs `path_query` is private to the Rust module and not in the headers. `url_canonical` applies
// it to the text after one leading slash, cleaned again; the input is already clean, so this gives
// the same text.
static struct slice url_path_query_of(struct slice input) {
    return url_canonical(format("/{}", input));
}

// url.rs:42-58
struct slice url_location_of(struct slice href) {
    struct slice input = url_clean(href, true);
    struct slice_slice_pair_option found = url_scheme(input);
    struct slice location = {};
    if (found.some && !slice_equal_ignore_case(found.value.first, TEXT("http"))
        && !slice_equal_ignore_case(found.value.first, TEXT("https"))) {
        struct slice rest = url_strip(found.value.second, TEXT("//"));
        location = url_path_query_of(url_strip(rest, TEXT("/")));
    } else if (found.some) {
        location =
            url_path_query_of(url_without_authority(slice_trim_start_of(found.value.second, TEXT("/\\"))));
    } else {
        location = url_canonical(input);
    }
    struct slice fragment = url_fragment_of(input);
    if (!fragment.length)
        return location;
    return format("{}#{}", location, fragment);
}

// url.rs:178-187
struct slice_slice_pair_option url_scheme(struct slice input) {
    struct slice name = {};
    struct slice rest = {};
    if (!slice_split_once(input, TEXT(":"), &name, &rest))
        return (struct slice_slice_pair_option){};
    if (!name.length || !is_ascii_letter((uint8_t)name.at[0]))
        return (struct slice_slice_pair_option){};
    for (uint32_t i = 1; i < name.length; i++) {
        uint8_t b = (uint8_t)name.at[i];
        if (!is_ascii_alphanumeric(b) && b != '+' && b != '-' && b != '.')
            return (struct slice_slice_pair_option){};
    }
    return (struct slice_slice_pair_option){true, {name, rest}};
}

// url.rs:189-193
static struct slice url_without_authority(struct slice input) {
    uint32_t end = 0;
    while (end < input.length && input.at[end] != '/' && input.at[end] != '\\' && input.at[end] != '?'
           && input.at[end] != '#')
        end++;
    struct slice rest = slice_from(input, end);
    if (rest.length && (rest.at[0] == '/' || rest.at[0] == '\\'))
        return slice_from(rest, 1);
    return rest;
}
