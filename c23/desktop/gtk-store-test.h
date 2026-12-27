// Each run gets a fresh local store from start_store(). Even socket
// builds visit only this test's ephemeral, IPv4 loopback listener.
#include "gtk-socket-test.h"

int live_test_port;
bool reload_snapshot(void);
GtkWidget *history_port(int *retained, int *mounted);

typedef struct {
    GSocketListener *listener;
    GCancellable *stop;
    int completed;
} LiveServer;

static bool read_exact(GInputStream *in, void *data, gsize size) {
    gsize got = 0;
    return g_input_stream_read_all(in, data, size, &got, NULL, NULL) && got == size;
}

static bool read_text_frame(GInputStream *in, char text[2049]) {
    unsigned char h[2], mask[4];
    if (!read_exact(in, h, 2) || h[0] != 0x81 || !(h[1] & 0x80)) return false;
    int n = h[1] & 0x7f;
    if (n == 126) {
        if (!read_exact(in, h, 2)) return false;
        n = h[0] * 256 + h[1];
    } else if (n == 127) return false;
    if (!n || n > 2048 || !read_exact(in, mask, 4) || !read_exact(in, text, n)) return false;
    for (int i = 0; i < n; ++i) text[i] ^= mask[i % 4];
    text[n] = 0;
    return true;
}

static bool send_text_frame(GOutputStream *out, const char *body) {
    gsize n = strlen(body);
    unsigned char head[] = {0x81, 126, n >> 8, n & 255};
    if (n < 126) head[1] = n;
    return send_bytes(out, head, n < 126 ? 2 : 4) && send_bytes(out, body, n);
}

static bool handshake(GDataInputStream *in, GOutputStream *out) {
    g_data_input_stream_set_newline_type(in, G_DATA_STREAM_NEWLINE_TYPE_CR_LF);
    char *request = g_data_input_stream_read_line(in, NULL, NULL, NULL), *key = NULL;
    for (int n = 0; n < 64; ++n) {
        char *line = g_data_input_stream_read_line(in, NULL, NULL, NULL);
        if (!line || !*line) {
            g_free(line);
            break;
        }
        if (!key && g_str_has_prefix(line, "Sec-WebSocket-Key: ")) key = g_strdup(line + 19);
        g_free(line);
    }
    bool ok = request && !strcmp(request, "GET / HTTP/1.1") && key;
    if (ok) upgrade_websocket(out, key);
    g_free(key);
    g_free(request);
    return ok;
}

static bool respond(GInputStream *in, GOutputStream *out, int attempt) {
    char command[2049];
    if (!read_text_frame(in, command) || !strstr(command, "\"type\":\"resume\"") ||
        !strstr(command, attempt == 1 ? "\"after\":1000" : "\"after\":1001")) return false;
    const char *one = "{\"type\":\"message\",\"id\":\"one\",\"sender\":\"server\",\"body\":\"First\",\"sequence\":1001}";
    const char *two = "{\"type\":\"message\",\"id\":\"two\",\"sender\":\"server\",\"body\":\"Second\",\"sequence\":1002}";
    const char *three = "{\"type\":\"message\",\"id\":\"three\",\"sender\":\"server\",\"body\":\"Third\",\"sequence\":1003}";
    // Delivery is duplicated, then skips a cursor. Recovery must resume
    // from the committed prefix. Keep the first connection until retry.
    if (attempt == 1) return send_text_frame(out, one) && send_text_frame(out, one) && send_text_frame(out, three);
    char sender[33], id[39];
    const char *at = strstr(command, "\"sender\":\"");
    if (!at || sscanf(at, "\"sender\":\"%32[0-9a-f]", sender) != 1 || strlen(sender) != 32) return false;
    if (!send_text_frame(out, two) || !send_text_frame(out, three) || !read_text_frame(in, command) ||
        !strstr(command, "\"type\":\"send\"") || !strstr(command, "Queued text")) return false;
    at = strstr(command, "\"id\":\"send-");
    if (!at || sscanf(at, "\"id\":\"%38[a-z0-9-]", id) != 1 || strlen(id) != 37) return false;
    char reply[256];
    g_snprintf(reply, sizeof reply,
        "{\"type\":\"ack\",\"id\":\"%s\",\"sender\":\"%s\",\"body\":\"Queued text\",\"sequence\":1004}", id, sender);
    return send_text_frame(out, reply);
}

static gpointer live_server(gpointer data) {
    LiveServer *server = data;
    for (int attempt = 1; attempt <= 2; ++attempt) {
        GSocketConnection *c = g_socket_listener_accept(server->listener, NULL, server->stop, NULL);
        if (!c) break;
        g_socket_set_timeout(g_socket_connection_get_socket(c), 5);
        GDataInputStream *in = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(c)));
        GOutputStream *out = g_io_stream_get_output_stream(G_IO_STREAM(c));
        if (handshake(in, out) && respond(G_INPUT_STREAM(in), out, attempt)) {
            ++server->completed;
            char byte;
            while (g_input_stream_read(G_INPUT_STREAM(in), &byte, 1, server->stop, NULL) > 0) {}
        }
        g_object_unref(in);
        g_object_unref(c);
    }
    return NULL;
}

static bool live_wait(const char *id, const char *expected) {
    bool expired = false;
    guint timer = g_timeout_add_seconds(8, expire, &expired);
    while (!expired) {
        GtkWidget *w = find(window, id);
        if (GTK_IS_LABEL(w) && !strcmp(gtk_label_get_text(GTK_LABEL(w)), expected)) break;
        g_main_context_iteration(NULL, TRUE);
    }
    if (!expired) g_source_remove(timer);
    else text(id, expected);
    return !expired;
}

static void live_connect(void) {
    LiveServer server = {g_socket_listener_new(), g_cancellable_new(), 0};
    GInetAddress *ip = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
    GSocketAddress *address = g_inet_socket_address_new(ip, 0), *bound = NULL;
    CHECK(g_socket_listener_add_address(server.listener, address, G_SOCKET_TYPE_STREAM,
                                        G_SOCKET_PROTOCOL_TCP, NULL, &bound, NULL));
    g_object_unref(ip);
    g_object_unref(address);
    if (!bound) return;
    live_test_port = g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(bound));
    g_object_unref(bound);
    GThread *thread = g_thread_new("live-test", live_server, &server);
    tap("connect");
    if (live_wait("range", "200 loaded / 1004 total")) {
        text("unread", "3 unread");
        text("queued", "0 queued");
        text("message-one", "First");
        text("message-two", "Second");
        text("message-three", "Third");
    }
    tap("disconnect");
    CHECK(!ex_socket_token());
    g_cancellable_cancel(server.stop);
    g_thread_join(thread);
    CHECK(server.completed == 2);
    g_object_unref(server.stop);
    g_object_unref(server.listener);
    CHECK(reload_snapshot());
    text("range", "200 loaded / 1004 total");
    text("queued", "0 queued");
}

static void check_store(void) {
    tap("prepare-1000");
    tap("open");
    text("range", "200 loaded / 1000 total");
    if (!live_wait("message-seed-1000", "Message 1000")) return;
    int retained, mounted;
    GtkWidget *port = history_port(&retained, &mounted);
    CHECK(GTK_IS_LAYOUT(port) && mounted > 1 && mounted < 64 && mounted == retained);
    key(port, GDK_KEY_Home, 0);
    if (!live_wait("message-seed-801", "Message 801")) return;
    key(port, GDK_KEY_End, 0);
    if (!live_wait("message-seed-901", "Message 901")) return;
    CHECK(!find(window, "message-seed-1000"));
    tap("latest");
    if (!live_wait("message-seed-1000", "Message 1000")) return;
    if (!*ex_socket_url()) {
        tap("arrive");
        text("unread", "1 unread");
        text("message-arrival-1001", "Arrival 1001");
        tap("read");
        text("unread", "0 unread");
        tap("offline");
    }
    CHECK(!gtk_widget_is_sensitive(find(window, "send")));
    edit("draft", " Queued text ", TRUE);
    text("queued", "1 queued");
    CHECK(!*gtk_entry_get_text(GTK_ENTRY(find(window, "draft"))));
    CHECK(reload_snapshot());
    text("queued", "1 queued");
    if (*ex_socket_url()) {
        live_connect();
        return;
    }
    tap("online");
    if (!live_wait("queued", "0 queued")) return;
    text("range", "200 loaded / 1002 total");
    tap("offline");
    tap("online");
    CHECK(reload_snapshot());
    text("range", "200 loaded / 1002 total");
    tap("close");
    tap("prepare-100000");
    tap("open");
    if (!live_wait("message-seed-100000", "Message 100000")) return;
    CHECK(ex_store_size() < 1024);
    tap("offline");
    edit("draft", "Offline", FALSE);
    tap("send");
    tap("online");
    CHECK(reload_snapshot());
    CHECK(live_wait("range", "200 loaded / 100001 total"));
    text("queued", "0 queued");
}
