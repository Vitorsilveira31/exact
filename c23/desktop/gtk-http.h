#include <curl/curl.h>

// The UI owns one task per resource. The worker reads a copy of the URL
// and never touches a widget or the runtime's event-scoped strings.
typedef enum { REMOTE, STUDIO, INVENTORY, NOTES, CHAT, HELD, CONTROL, REJECT } Transport;
typedef struct {
    int source, token;
    Transport transport;
    bool post, patch, oversized;
    const char *body;
    char **headers;
#ifdef EX_MODERN_HOST
    bool image, stream;
#endif
    size_t length;
    char json[65536];
    char url[];
} Request;
// Snapshot the optional extension fields before dispatching the worker.
static char **copy_headers(int source) {
    int n=0;
    while (*ex_request_header(source,n,0)) ++n;
    if (!n) return NULL;
    char **lines=g_new0(char *,n+1);
    for (int i=0;i<n;++i) {
        const char *key=ex_request_header(source,i,0), *value=ex_request_header(source,i,1);
        // libcurl sends an explicit empty header for "Key;" and omits "Key:".
        lines[i]=*value ? g_strdup_printf("%s: %s",key,value) : g_strdup_printf("%s;",key);
    }
    return lines;
}

static void free_request(gpointer data) {
    Request *request=data;
    g_strfreev(request->headers);
    g_free(request);
}

static GTask **requests;
static guint redraw_requests;
static int held_workers, control_workers;

// Completion Storm uses only decimal query values on two loopback origins.
static bool local_query(const char *url, const char *prefix, const char *second) {
    if (!g_str_has_prefix(url, prefix)) return false;
    const char *arg = url + strlen(prefix);
    size_t n = strspn(arg, "0123456789");
    if (!n || n > 16) return false;
    arg += n;
    if (!second) return !*arg;
    if (!g_str_has_prefix(arg, second)) return false;
    arg += strlen(second);
    n = strspn(arg, "0123456789");
    return n > 0 && n <= 3 && !arg[n];
}

#ifdef EX_MODERN_HOST
// Match the GTK Studio trial. A card name is one alphanumeric segment.
// In particular a response cannot introduce a query or change the path.
static bool studio_route(const char *url, bool get, bool post) {
    static const char base[] = "http://127.0.0.1:4740/";
    if (!g_str_has_prefix(url, base)) return false;
    const char *path = url + sizeof base - 1;
    if (get) return !strcmp(path, "board");
    if (!post) return false;
    if (!strcmp(path, "edit")) return true;
    if (g_str_has_prefix(path, "select/")) path += strlen("select/");
    else if (g_str_has_prefix(path, "deselect/")) path += strlen("deselect/");
    else return false;
    if (!*path) return false;
    for (; *path; ++path) if (!g_ascii_isalnum(*path)) return false;
    return true;
}

static bool numbered_route(const char *base, const char *url, bool get, bool patch) {
    if (!g_str_has_prefix(url, base)) return false;
    const char *suffix = url + strlen(base);
    if (!*suffix) return get;
    if ((!get && !patch) || *suffix != '/' || !suffix[1]) return false;
    ++suffix;
    size_t digits = strspn(suffix, "0123456789");
    return digits > 0 && digits <= 10 && !suffix[digits] && g_ascii_strtoull(suffix, NULL, 10) <= G_MAXUINT32;
}
#endif

static Transport request_type(int source, const char *url, const char *method) {
    bool get = !strcmp(method, "GET"), post = !strcmp(method, "POST");
#ifdef EX_MODERN_HOST
#ifdef EX_LOCAL_CHAT_HOST
    if (get && !strcmp(url, "http://127.0.0.1:11434/api/tags")) return CHAT;
    if (post && !strcmp(url, "http://127.0.0.1:11434/api/chat")) return CHAT;
    return REJECT;
#endif
#ifdef EX_SHOP_HOST
    if (post && !strcmp(url, "https://shop.example/api")) return REMOTE;
#endif
    if (studio_route(url, get, post)) return STUDIO;
    bool patch = !strcmp(method, "PATCH");
    if (numbered_route("http://127.0.0.1:43189/api/items", url, get, patch)) return INVENTORY;
    if (g_str_has_prefix(url, "https://notes.example/"))
        return numbered_route("https://notes.example/notes", url, get, patch) ? NOTES : REJECT;
    if (get && !strcmp(url, "http://127.0.0.1:1/rows")) return REMOTE;
#endif
    if (ex_request_count() != 130)
        return get && g_str_has_prefix(url, "https://") ? REMOTE : REJECT;
    if (source < 128 && get && local_query(url, "http://127.0.0.1:4319/api/hold?wave=", "&lane="))
        return HELD;
    if (source == 128 && post && local_query(url, "http://127.0.0.1:4320/api/open?count=", "&errors="))
        return CONTROL;
    if (source == 129 && ((get && !strcmp(url, "http://127.0.0.1:4320/api/stats")) ||
        (post && local_query(url, "http://127.0.0.1:4320/api/release?wave=", NULL))))
        return CONTROL;
    return REJECT;
}

#if defined(EX_GTK_TEST) && defined(EX_MODERN_HOST)
bool allows_note(const char *url, const char *method) {
    return request_type(0, url, method) == NOTES;
}

bool allows_inventory(const char *url, const char *method) {
    return request_type(0, url, method) == INVENTORY;
}

bool allows_studio(const char *url, const char *method) {
    return request_type(0, url, method) == STUDIO;
}
#endif

static bool closing;
static void start_requests(void);

static size_t receive(char *data, size_t size, size_t count, void *output) {
    Request *request = output;
    size_t limit = request->transport == HELD || request->transport == CONTROL ? 4096 : sizeof request->json - 1;
    if (!size || count > (limit - request->length) / size) {
        request->oversized = true;
        return 0;
    }
    memcpy(request->json + request->length, data, size * count);
    request->length += size * count;
    return size * count;
}

#ifndef EX_GTK_TEST
static int cancelled(void *cancel, curl_off_t total, curl_off_t done, curl_off_t up, curl_off_t sent) {
    (void)total;
    (void)done;
    (void)up;
    (void)sent;
    return g_cancellable_is_cancelled(cancel);
}

static struct curl_slist *request_headers(Request *request, const char *first) {
    struct curl_slist *headers=curl_slist_append(NULL,first);
    for (char **line=request->headers;headers && line && *line;++line) {
        struct curl_slist *more=curl_slist_append(headers,*line);
        if (!more) curl_slist_free_all(headers);
        headers=more;
    }
    return headers;
}

static long fetch(Request *request, GCancellable *cancel) {
    CURL *curl = curl_easy_init();
    if (!curl) return 0;
    const char *accept = "Accept: application/json";
    bool local = request->transport != REMOTE;
#ifdef EX_MODERN_HOST
    if (request->image) accept = "Accept: image/png";
    if (g_str_has_prefix(request->url, "http://127.0.0.1:1/")) local = true;
#endif
    struct curl_slist *headers = request_headers(request, accept);
    if (headers && local) {
        struct curl_slist *more = curl_slist_append(headers, "Cache-Control: no-store");
        if (!more) {
            curl_easy_cleanup(curl);
            curl_slist_free_all(headers);
            return 0;
        }
        headers = more;
    }
    const char *body = request->body ? request->body : "";
    if (headers && *body) {
        struct curl_slist *more = curl_slist_append(headers, "Content-Type: application/json");
        if (!more) {
            curl_easy_cleanup(curl);
            curl_slist_free_all(headers);
            return 0;
        }
        headers = more;
    }
    const char *url = request->url;
    bool tls = !local || request->transport == NOTES;
    long code = 0;
    if (headers && curl_easy_setopt(curl, CURLOPT_URL, url) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers) == CURLE_OK &&
        (!local || curl_easy_setopt(curl, CURLOPT_PROXY, "") == CURLE_OK) &&
        (!(request->post || request->patch) || curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body) == CURLE_OK) &&
        (!request->patch || curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PATCH") == CURLE_OK) &&
#if LIBCURL_VERSION_NUM >= 0x075500
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, tls ? "https" : "http") == CURLE_OK &&
#else
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS, tls ? CURLPROTO_HTTPS : CURLPROTO_HTTP) == CURLE_OK &&
#endif
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, request->transport == HELD ? 35L : 10L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, request) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, cancelled) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, cancel) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L) == CURLE_OK &&
        (curl_easy_perform(curl) == CURLE_OK || (request->oversized && local)))
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    return code;
}
#endif

#ifdef EX_LOCAL_CHAT_HOST
#include "gtk-chat-http.h"
#endif

static void download(GTask *task, gpointer object, gpointer data, GCancellable *cancel) {
    (void)object;
    Request *request = data;
    long code = 0;
#ifdef EX_LOCAL_CHAT_HOST
    if (request->transport == CHAT && !g_cancellable_is_cancelled(cancel)) {
        code = chat_download(request, cancel);
    } else
#endif
    if (request->transport != REJECT && !g_cancellable_is_cancelled(cancel)) {
#ifdef EX_GTK_TEST
        extern long test_fetch(const char *, curl_write_callback, void *);
        extern long test_local(const char *, bool, curl_write_callback, void *, GCancellable *);
#ifdef EX_MODERN_HOST
        extern long test_studio(const char *, bool, const char *, curl_write_callback, void *);
        extern long test_inventory(const char *, bool, const char *, curl_write_callback, void *);
        extern long test_note(const char *, bool, const char *, curl_write_callback, void *, GCancellable *);
        if (request->transport == NOTES)
            code = test_note(request->url, request->patch, request->body, receive, request, cancel);
        else if (request->transport == INVENTORY)
            code = test_inventory(request->url, request->patch, request->body, receive, request);
        else if (request->transport == STUDIO)
            code = test_studio(request->url, request->post, request->body, receive, request);
        else
#endif
        if (request->transport == REMOTE) code = test_fetch(request->url, receive, request);
        else code = test_local(request->url, request->post, receive, request, cancel);
#else
        code = fetch(request, cancel);
#endif
    }
    if (!request->oversized && !g_utf8_validate(request->json, request->length, NULL)) code = 0;
    g_task_return_int(task, code);
}

// Keep handing responses to the runtime as they arrive. Repaint the
// potentially hundreds of lane widgets at most once per frame.
static gboolean show_replies(gpointer data) {
    (void)data;
    redraw_requests = 0;
    if (!closing) refresh();
    return G_SOURCE_REMOVE;
}

static void completed(GObject *object, GAsyncResult *result, gpointer data) {
    (void)object;
    (void)data;
    GTask *task = G_TASK(result);
    Request *request = g_task_get_task_data(task);
    requests[request->source] = NULL;
    if (closing) return;
    int code = g_task_propagate_int(task, NULL);
#ifdef EX_LOCAL_CHAT_HOST
    if (request->transport == CHAT && request->stream && code >= 200 && code < 300) {
        if (ex_chat_feed(request->source, request->token, NULL, 0, 1)) refresh();
        else start_requests();
        return;
    }
#endif
    if (request->transport == REMOTE || request->transport == STUDIO || request->transport == INVENTORY ||
        request->transport == NOTES || request->transport == CHAT) {
        // Preserve non-2xx responses so the Contract can surface a refusal.
        if (request->oversized || code < 0) code = 0;
        if (ex_respond_status(request->source, request->token, code,
                              code ? request->json : NULL, code ? (int)request->length : 0)) {
            refresh();
            return;
        }
    } else {
        if (request->transport == HELD) --held_workers;
        if (request->transport == CONTROL) --control_workers;
        if (ex_respond_status(request->source, request->token, MAX(0, code), request->json,
                              request->oversized ? 4097 : (int)request->length)) {
            if (request->transport == CONTROL) {
                refresh();
                return;
            }
            if (!redraw_requests) redraw_requests = g_timeout_add(16, show_replies, NULL);
        }
    }
    start_requests();
}

static void start_requests(void) {
    if (closing) return;
    for (int i = 0; i < ex_request_count(); ++i) {
        int token = ex_request_token(i);
        if (requests[i]) {
            // Typing can change the URL faster than DNS can resolve it.
            // Launch only the latest replacement when this worker stops.
            Request *active = g_task_get_task_data(requests[i]);
            if (active->token != token)
                g_cancellable_cancel(g_task_get_cancellable(requests[i]));
            continue;
        }
        if (token <= 0) continue;
        const char *url = ex_request_url(i);
        const char *method = ex_request_method(i);
        Transport transport = request_type(i, url, method);
        // A held wave must not exhaust the worker pool. Control calls are
        // serialized separately so Release can reach the fixture.
        if (transport == HELD && held_workers >= 2) continue;
        if (transport == CONTROL && control_workers) continue;
        if (transport == HELD) ++held_workers;
        if (transport == CONTROL) ++control_workers;
        size_t size = strlen(url) + 1;
        const char *body = "";
#ifdef EX_MODERN_HOST
        if (transport == STUDIO || transport == INVENTORY || transport == NOTES || transport == CHAT) body = ex_request_body(i);
#ifdef EX_SHOP_HOST
        if (transport == REMOTE && !strcmp(method, "POST")) body = ex_request_body(i);
#endif
#endif
        size_t bytes = strlen(body) + 1;
        Request *request = g_malloc0(sizeof *request + size + bytes);
        memcpy(request->url + size, body, bytes);
        request->body = request->url + size;
        request->headers = copy_headers(i);
        request->source = i;
        request->transport = transport;
#ifdef EX_LOCAL_CHAT_HOST
        // ask() serializes stream last. Match the generated field after
        // any escaped, user-provided model name and message strings.
        request->stream = transport == CHAT && g_str_has_suffix(body, ",\"stream\":true}");
#endif
        request->post = !strcmp(method, "POST");
        request->patch = !strcmp(method, "PATCH");
        request->token = token;
        memcpy(request->url, url, size);
        GCancellable *cancel = g_cancellable_new();
        GTask *task = g_task_new(NULL, cancel, completed, NULL);
        g_object_unref(cancel);
        g_task_set_task_data(task, request, free_request);
        requests[i] = task;
        g_task_run_in_thread(task, download);
        g_object_unref(task);
    }
}

// The callback runs on the GTK thread after the worker releases libcurl.
// Drain cancelled tasks before global cleanup.
void drain_requests(void) {
    for (;;) {
        bool active = redraw_requests != 0;
        for (int i = 0; !active && i < ex_request_count(); ++i) active = requests[i] != NULL;
        if (!active) break;
        g_main_context_iteration(NULL, TRUE);
    }
}
