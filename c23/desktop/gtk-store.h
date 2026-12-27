// Large Live List. The C store owns the model, snapshot format, queue,
// acknowledgements and resume policy. Keep GTK I/O on the document's
// main thread. libcurl's multi interface makes the handshake nonblocking.
#include <curl/curl.h>
#include <fcntl.h>
#include <glib/gstdio.h>
#include <sys/stat.h>
#include <unistd.h>

#if LIBCURL_VERSION_NUM < 0x075600
#error Large Live List requires libcurl 7.86 or later with WebSocket support.
#endif

#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

static struct {
    char *dir, *path;
    int saved;
    bool warned;
} storage;

static struct {
    int token;
    guint timer;
    CURLM *multi;
    CURL *easy;
    bool open, failed;
    size_t used, sent;
    char frame[16384];
} transport;

static bool load_snapshot(void) {
    int fd = g_open(storage.path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW, 0);
    if (fd < 0) return errno == ENOENT;
    GStatBuf file_info;
    bool ok = !fstat(fd, &file_info) && S_ISREG(file_info.st_mode) && file_info.st_size > 0 &&
              file_info.st_size <= 4 * 1024 * 1024;
    unsigned char *bytes = ex_store_buffer();
    int used = 0;
    while (ok && used < file_info.st_size) {
        ssize_t n = read(fd, bytes + used, file_info.st_size - used);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) ok = false;
        else used += n;
    }
    close(fd);
    return ok && ex_store_load(bytes, used);
}

static bool save_snapshot(void) {
    int version = ex_store_version();
    if (version == storage.saved) return true;
    int size = ex_store_size();
    GError *error = NULL;
    if (size <= 0 || !g_file_set_contents_full(storage.path, (const char *)ex_store_data(), size,
            G_FILE_SET_CONTENTS_CONSISTENT, 0600, &error)) {
        if (!storage.warned)
            g_printerr("Unable to save conversation: %s\n", error ? error->message : "empty snapshot");
        storage.warned = true;
        g_clear_error(&error);
        return false;
    }
    storage.warned = false;
    storage.saved = version;
    return true;
}

static bool open_snapshot(void) {
    if (!load_snapshot()) return false;
    storage.saved = ex_store_version();
    char *uuid = g_uuid_string_random(), id[33] = {0};
    int k = 0;
    for (char *p = uuid; *p; ++p)
        if (*p != '-') id[k++] = *p;
    g_free(uuid);
    ex_store_client(id);
    return save_snapshot();
}

static bool start_store(void) {
#ifdef EX_GTK_TEST
    storage.dir = g_dir_make_tmp("exact-gtk-live-XXXXXX", NULL);
#else
    storage.dir = g_build_filename(g_get_user_data_dir(), "exact", "large-live-list", NULL);
#endif
    if (!storage.dir || g_mkdir_with_parents(storage.dir, 0700)) return false;
    const char *name = *ex_socket_url() ? "socket.bin" : "fixture.bin";
    storage.path = g_build_filename(storage.dir, name, NULL);
    return open_snapshot();
}

#ifdef EX_GTK_TEST
bool reload_snapshot(void) {
    GStatBuf file_info;
    if (transport.token || g_stat(storage.path, &file_info) || (file_info.st_mode & 077) ||
        file_info.st_size != ex_store_size() || storage.saved != ex_store_version()) return false;
    ex_init();
    if (!open_snapshot()) return false;
    refresh();
    return true;
}
#endif

static void close_transport(void) {
    if (transport.multi && transport.easy) curl_multi_remove_handle(transport.multi, transport.easy);
    if (transport.easy) curl_easy_cleanup(transport.easy);
    if (transport.multi) curl_multi_cleanup(transport.multi);
    transport.easy = NULL;
    transport.multi = NULL;
    transport.open = false;
}

static bool open_transport(void) {
    const char *url = ex_socket_url(), *prefix = "ws://127.0.0.1:";
    if (!g_str_has_prefix(url, prefix) ||
        !g_ascii_string_to_unsigned(url + strlen(prefix), 10, 1, 65535, NULL, NULL))
        return false;
#ifdef EX_GTK_TEST
    extern int live_test_port;
    if (live_test_port < 1 || live_test_port > 65535) return false;
    char local[48];
    g_snprintf(local, sizeof local, "%s%d", prefix, live_test_port);
    url = local;
#endif
    transport.multi = curl_multi_init();
    CURL *easy = transport.easy = curl_easy_init();
    return easy && transport.multi &&
           curl_easy_setopt(easy, CURLOPT_URL, url) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_CONNECT_ONLY, 2L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_CONNECTTIMEOUT_MS, 3000L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_TIMEOUT_MS, 5000L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_PROXY, "") == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
           curl_multi_add_handle(transport.multi, easy) == CURLM_OK;
}

static bool flush_frames(void) {
    while (*ex_socket_frame()) {
        const char *frame = ex_socket_frame();
        size_t size = strlen(frame), sent = 0;
        if (transport.sent >= size) return false;
        CURLcode status = curl_ws_send(transport.easy, frame + transport.sent,
            size - transport.sent, &sent, 0, CURLWS_TEXT);
        if (status == CURLE_AGAIN) break;
        if (status != CURLE_OK) return false;
        transport.sent += sent;
        if (transport.sent < size) break;
        ex_socket_pop();
        transport.sent = 0;
    }
    return true;
}

// Bound each poll so incoming bursts cannot monopolize the event loop.
static const char *receive_frames(bool *dirty) {
    for (int k = 0; k < 24; ++k) {
        char chunk[4096];
        const struct curl_ws_frame *meta = NULL;
        size_t n = 0;
        CURLcode status = curl_ws_recv(transport.easy, chunk, sizeof chunk, &n, &meta);
        if (status == CURLE_AGAIN) return NULL;
        if (status == CURLE_GOT_NOTHING) return "close";
        if (status != CURLE_OK || !meta) return "error";
        if (meta->flags & CURLWS_CLOSE) return "close";
        if (meta->flags & (CURLWS_PING | CURLWS_PONG)) continue;
        if ((meta->flags & CURLWS_BINARY) || n >= sizeof transport.frame - transport.used) return "error";
        memcpy(transport.frame + transport.used, chunk, n);
        transport.used += n;
        if (meta->bytesleft || (meta->flags & CURLWS_CONT)) continue;
        transport.frame[transport.used] = 0;
        if (!g_utf8_validate(transport.frame, transport.used, NULL)) return "error";
        transport.used = 0;
        if (!ex_socket_event(transport.token, "message", transport.frame)) return "error";
        *dirty = true;
        if (ex_socket_token() != transport.token) return NULL;
    }
    return NULL;
}

static gboolean poll_transport(gpointer data) {
    (void)data;
    bool dirty = false;
    if (!transport.failed && !transport.open) {
        int busy, pending;
        transport.failed = curl_multi_perform(transport.multi, &busy) != CURLM_OK;
        CURLMsg *event;
        while ((event = curl_multi_info_read(transport.multi, &pending))) {
            if (event->msg != CURLMSG_DONE) continue;
            if (event->data.result != CURLE_OK) transport.failed = true;
            else {
                transport.open = true;
                dirty = ex_socket_event(transport.token, "open", "");
            }
        }
    }
    const char *end = transport.failed ? "error" : NULL;
    if (!end && transport.open) end = receive_frames(&dirty);
    if (!end && transport.open && ex_socket_token() == transport.token && !flush_frames()) end = "error";
    if (end) {
        close_transport();
        transport.timer = 0;
        dirty |= ex_socket_event(transport.token, end, "");
    }
    if (dirty) refresh();
    return end ? G_SOURCE_REMOVE : G_SOURCE_CONTINUE;
}

static void restore_position(const char *args) {
    static Document doc;
    const Json *op = json_read(&doc, args, strlen(args));
    const char *id = json_text(json_member(op, "id"));
    const char *key = json_text(json_member(op, "key"));
    bool end = !strcmp(json_text(json_member(op, "block")), "end");
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || !ex_list_end(i) || strcmp(ex_dom_id(i), id)) continue;
        History *h = g_object_get_data(G_OBJECT(widgets[i]), "history");
        int row = history_lookup(h, key);
        if (row < 0) return;
        if (end && row == h->count - 1) history_position(h, 0, true);
        else {
            // First mount the row, then pin its measured leading or trailing edge.
            history_position(h, h->prefix[row], false);
            history_position(h, end ? h->prefix[row + 1] - h->height : h->prefix[row], false);
        }
        ex_scroll(i, 0, history_top(h));
        break;
    }
}

static void update_store(void) {
    save_snapshot();
    while (*ex_effect_kind()) {
        if (!strcmp(ex_effect_kind(), "scrollIntoView")) restore_position(ex_effect_args());
        ex_effect_pop();
    }
    int token = ex_socket_token();
    if (token == transport.token) return;
    if (transport.timer) g_source_remove(transport.timer);
    close_transport();
    transport = (typeof(transport)){.token = token};
    if (token) {
        transport.failed = !open_transport();
        transport.timer = g_timeout_add(12, poll_transport, NULL);
    }
}

static void stop_store(void) {
    if (transport.timer) g_source_remove(transport.timer);
    close_transport();
    save_snapshot();
#ifdef EX_GTK_TEST
    g_unlink(storage.path);
    g_rmdir(storage.dir);
#endif
    g_free(storage.path);
    g_free(storage.dir);
}
