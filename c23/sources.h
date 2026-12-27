// HTTPS source bindings. Hosts supply bytes asynchronously. The same
// completion protocol is used by native hosts, Wasm and headless tests.
#include "json.h"
typedef struct {
    char url[CAP], desired[CAP];
    int token;
    bool changed, failed;
    const Json *value;
    Document doc;
} Resource;
typedef struct {
    const char *pointer;
    const Schema *shape;
} Source;
typedef struct {
    const char *name, *value;
} SourceArg;

static bool unreserved(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '-' || c == '_' || c == '.' || c == '~';
}
[[maybe_unused]] static void source_prepare(Resource *r, const char *pattern, const SourceArg *args,
                                            bool refresh) {
    char *out = r->desired;
    int at = 0;
    out[0] = 0;
    while (*pattern) {
        if (*pattern != '{') {
            at = nav_write(out, at, *pattern++);
            continue;
        }
        ++pattern;
        char field[CAP] = {0};
        int n = 0;
        while (*pattern && *pattern != '}') n = nav_write(field, n, *pattern++);
        const SourceArg *arg = args;
        while (arg->name && !equal(arg->name, field)) ++arg;
        if (!arg->name || !*pattern) { overflow = 1; return; }
        ++pattern;
        for (const char *s = arg->value; *s; ++s)
            at = unreserved(*s) ? nav_write(out, at, *s) : nav_encode(out, at, *s);
    }
    r->changed = refresh || !equal(out, r->url);
}
[[maybe_unused]] static const Json *source_value(const Resource *r) {
    return r->changed ? NULL : r->value;
}
[[maybe_unused]] static bool source_failed(const Resource *r) { return !r->changed && r->failed; }

// Publish intents only after all UI expressions complete successfully.
[[maybe_unused]] static void source_publish(Resource *r, int *sequence) {
    if (!r->changed) return;
    if (*sequence == 2147483647) *sequence = 0;
    r->token = *r->desired ? ++*sequence : 0;
    r->value = NULL;
    r->failed = r->changed = false;
    copy_text(r->url, r->desired);
}
[[maybe_unused]] static const Json *source_read(Resource *r, Source source, const char *bytes, int len) {
    const Json *v = json_read(&r->doc, bytes, len);
    const char *p = source.pointer;
    while (v && *p == '/') {
        char key[CAP] = {0};
        int n = 0;
        ++p;
        while (*p && *p != '/') {
            if (*p == '~' && (p[1] == '0' || p[1] == '1')) {
                key[n++] = p[1] == '0' ? '~' : '/';
                p += 2;
            } else key[n++] = *p++;
        }
        v = json_member(v, key);
    }
    return !*p && json_shape(v, source.shape) ? v : NULL;
}
