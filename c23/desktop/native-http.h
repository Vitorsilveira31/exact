// WinHTTP and NSURLSession both receive complete URLs from the runtime.
// A response can supply a record ID, never a new origin or path component.
#include <stdbool.h>
#include <string.h>

typedef enum { HTTP_DENY, HTTP_JSON, HTTP_CHAT, HTTP_STREAM, HTTP_HELD, HTTP_CONTROL } HttpRoute;
typedef struct {
    HttpRoute route;
    int source, token, status, length;
    char data[65536];
} HttpReply;

#ifndef EX_LOCAL_CHAT_HOST
static const char *after_prefix(const char *s, const char *prefix) {
    size_t n = strlen(prefix);
    return strncmp(s, prefix, n) ? NULL : s + n;
}

static bool wave_query(const char *url, const char *prefix, const char *second) {
    const char *p = after_prefix(url, prefix);
    if (!p) return false;
    size_t n = strspn(p, "0123456789");
    if (!n || n > 16) return false;
    if (!second) return !p[n];
    p = after_prefix(p + n, second);
    if (!p) return false;
    n = strspn(p, "0123456789");
    return n > 0 && n <= 3 && !p[n];
}

static bool item_route(const char *path, bool get, bool patch) {
    if (!path) return false;
    if (!*path) return get;
    if (*path != '/' || (!get && !patch)) return false;
    size_t n = strspn(++path, "0123456789");
    return n && !path[n] && (n < 10 || (n == 10 && strcmp(path, "4294967295") <= 0));
}
#endif

static HttpRoute http_route(int source, const char *url, const char *method, const char *body) {
    size_t size = strlen(body);
    if (size > 65535) return HTTP_DENY;
    bool get = !strcmp(method, "GET") && !size;
    bool post = !strcmp(method, "POST");
#ifdef EX_LOCAL_CHAT_HOST
    (void)source;
    if (get && !strcmp(url, "http://127.0.0.1:11434/api/tags")) return HTTP_CHAT;
    if (!post || !size || strcmp(url, "http://127.0.0.1:11434/api/chat")) return HTTP_DENY;
    static const char stream[] = ",\"stream\":true}";
    size_t n = sizeof stream - 1;
    return size >= n && !strcmp(body + size - n, stream) ? HTTP_STREAM : HTTP_CHAT;
#else
    if (ex_request_count() == 130) {
        if (source < 128 && get && wave_query(url, "http://127.0.0.1:4319/api/hold?wave=", "&lane="))
            return HTTP_HELD;
        if (source == 128 && post && !size && wave_query(url, "http://127.0.0.1:4320/api/open?count=", "&errors="))
            return HTTP_CONTROL;
        if (source == 129 && ((get && !strcmp(url, "http://127.0.0.1:4320/api/stats")) ||
            (post && !size && wave_query(url, "http://127.0.0.1:4320/api/release?wave=", NULL))))
            return HTTP_CONTROL;
        return HTTP_DENY;
    }
    const char *path = after_prefix(url, "http://127.0.0.1:4740/");
    if (path) {
        if (get && !strcmp(path, "board")) return HTTP_JSON;
        if (!post) return HTTP_DENY;
        if (size && !strcmp(path, "edit")) return HTTP_JSON;
        const char *name = after_prefix(path, "select/");
        if (!name) name = after_prefix(path, "deselect/");
        if (!name || !*name || size) return HTTP_DENY;
        size_t n = strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
        return name[n] ? HTTP_DENY : HTTP_JSON;
    }
    bool patch = !strcmp(method, "PATCH") && size;
    if (item_route(after_prefix(url, "http://127.0.0.1:43189/api/items"), get, patch))
        return HTTP_JSON;
    if (after_prefix(url, "https://notes.example/"))
        return item_route(after_prefix(url, "https://notes.example/notes"), get, patch) ? HTTP_JSON : HTTP_DENY;
    if (get && !strcmp(url, "http://127.0.0.1:1/rows")) return HTTP_JSON;
    const char *host = after_prefix(url, "https://");
    if (!get || !host || !*host || *host == '/' || *host == '?') return HTTP_DENY;
    for (const char *p = host; *p; ++p)
        if ((unsigned char)*p <= 32 || *p == 127 || *p == '#' || *p == '\\') return HTTP_DENY;
    size_t n = strcspn(host, "/?");
    if (strcspn(host, "@%") < n) return HTTP_DENY;
    // Keep host aliases of the reserved Notes endpoint out of the
    // general HTTPS reader. Its exact routes were checked above.
    static const char notes[] = "notes.example";
    size_t i = 0;
    while (i < sizeof notes - 1 && (host[i] | 32) == notes[i]) ++i;
    if (i == sizeof notes - 1) {
        if (host[i] == '.') ++i;
        if (i == n || host[i] == ':') return HTTP_DENY;
    }
    return HTTP_JSON;
#endif
}

static int http_timeout(HttpRoute route) {
    if (route == HTTP_STREAM || route == HTTP_CHAT) return 60;
    return route == HTTP_HELD ? 35 : 10;
}

static bool http_streaming(const HttpReply *reply) {
    return reply->route == HTTP_STREAM && reply->status / 100 == 2;
}

// Stop reading at the first excess byte. Completion Storm distinguishes a
// large response from a transport failure using the length alone.
static bool http_append(HttpReply *reply, const void *data, size_t n) {
    bool fixture = reply->route == HTTP_HELD || reply->route == HTTP_CONTROL;
    size_t limit = fixture ? 4096 : sizeof reply->data - 1;
    if ((size_t)reply->length > limit || n > limit - reply->length) {
        if (fixture) reply->length = 4097;
        else reply->status = 0;
        return false;
    }
    memcpy(reply->data + reply->length, data, n);
    reply->length += (int)n;
    return true;
}

static void http_finish(const HttpReply *reply) {
    int i = reply->source, token = reply->token;
    if (ex_request_token(i) != token) return;
    if (http_streaming(reply)) {
        if (!ex_chat_feed(i, token, NULL, 0, 1)) ex_respond_status(i, token, 0, NULL, 0);
        return;
    }
    ex_respond_status(i, token, reply->status, reply->status ? reply->data : NULL,
                      reply->status ? reply->length : 0);
}
