// data/seam/src/listen.rs
#include "seam.h"

// The size of `sockaddr_un`'s `sun_path`: a path takes at most one byte less, for its NUL.
#if defined(__linux__) || defined(__ANDROID__)
enum : size_t { SUN_PATH = 108 };
#else
enum : size_t { SUN_PATH = 104 };
#endif

static struct slice_option listen_grant_prefix(struct slice line);

// listen.rs:92-114
bool listen_unix_path(struct slice address, struct slice *out, struct slice *error) {
    struct slice path = address;
    if (!slice_strip_prefix(address, TEXT("unix:"), &path)) {
        *error = format("exactListen: an address is unix:<absolute path>, not {}", address);
        return false;
    }
    if (!slice_starts(path, TEXT("/"))) {
        *error = TEXT("exactListen: a unix: path is absolute");
        return false;
    }
    if (slice_contains(path, TEXT("\0"))) {
        *error = TEXT("exactListen: a unix: path has no NUL byte");
        return false;
    }
    if (path.length >= SUN_PATH) {
        *error = format("exactListen: a unix: path is at most {} bytes here", SUN_PATH - 1);
        return false;
    }
    bool names_file = slice_ends(path, TEXT("/"));
    EACH (segment, slice_split(path, TEXT("/")))
        names_file |= slice_is(*segment, ".") || slice_is(*segment, "..");
    if (names_file) {
        *error = TEXT("exactListen: a unix: path names a file, with no . or .. segment");
        return false;
    }
    *out = path;
    return true;
}

// listen.rs:118-125
// The prefix a `net.listen` line admits (`unix:` alone admits every path, as the empty prefix),
// or `None` for a line that is not one.
static struct slice_option listen_grant_prefix(struct slice line) {
    struct slice_list words = slice_split_whitespace(line);
    struct slice prefix = {};
    if (words.count != 2 || !slice_is(words.at[0], "net.listen")
        || !slice_strip_prefix(words.at[1], TEXT("unix:"), &prefix))
        return (struct slice_option){};
    return (struct slice_option){true, prefix};
}

// listen.rs:128-136
struct slice_option listen_grant_refusal(struct slice line) {
    struct slice_option prefix = listen_grant_prefix(line);
    if (prefix.some && !prefix.value.length)
        return (struct slice_option){};
    if (prefix.some && slice_starts(prefix.value, TEXT("/")) && !slice_contains(prefix.value, TEXT("\0")))
        return (struct slice_option){};
    return (struct slice_option){
        true, format("`{}`: net.listen admits unix: or unix:<absolute path prefix>", line)};
}

// listen.rs:139-146
bool listen_under(struct slice path, struct slice prefix) {
    while (prefix.length && prefix.at[prefix.length - 1] == '/')
        prefix.length--;
    if (!prefix.length || slice_equal(path, prefix))
        return true;
    struct slice rest = {};
    return slice_strip_prefix(path, prefix, &rest) && slice_starts(rest, TEXT("/"));
}

// The trimmed lines of `text` that are not empty.
static struct slice_list listen_lines(struct slice text) {
    struct slice_list out = {};
    EACH (line, slice_lines(text)) {
        struct slice trimmed = slice_trim(*line);
        if (trimmed.length)
            PUSH(&out, trimmed);
    }
    return out;
}

// listen.rs:152-165
struct slice_option listen_admitting(struct slice spec, struct slice_option scope, struct slice path,
                                     struct slice (*resolve)(void *context, struct slice), void *context) {
    if (scope.some) {
        struct slice_list spec_lines = listen_lines(spec);
        EACH (line, listen_lines(scope.value))
            if (!slice_list_has(spec_lines, *line))
                return (struct slice_option){};
    }
    EACH (line, listen_lines(scope.some ? scope.value : spec)) {
        struct slice_option prefix = listen_grant_prefix(*line);
        if (prefix.some && (!prefix.value.length || listen_under(path, resolve(context, prefix.value))))
            return (struct slice_option){true, *line};
    }
    return (struct slice_option){};
}
