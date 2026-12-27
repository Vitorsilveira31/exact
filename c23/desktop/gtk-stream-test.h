// A private loopback server supplies synthetic app.ts envelopes. The
// production address and any system proxy are never contacted in tests.
int stream_test_port;
typedef struct {
    GSocketListener *listener;
    GCancellable *cancel;
    int redirect, unexpected;
} FixtureServer;

static bool send_bytes(GOutputStream *out, const void *data, gsize length) {
    return g_output_stream_write_all(out, data, length, NULL, NULL, NULL);
}

static void websocket_response(GOutputStream *out, const char *key) {
    // RFC 6455 handshake for libcurl's standard client.
    char *challenge = g_strconcat(key, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", NULL);
    GChecksum *hash = g_checksum_new(G_CHECKSUM_SHA1);
    g_checksum_update(hash, (const guchar *)challenge, -1);
    g_free(challenge);
    guchar bytes[20];
    gsize length = sizeof bytes;
    g_checksum_get_digest(hash, bytes, &length);
    g_checksum_free(hash);
    char *accept = g_base64_encode(bytes, length);
    char *headers = g_strdup_printf("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                                    "Connection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", accept);
    send_bytes(out, headers, strlen(headers));
    g_free(headers);
    g_free(accept);
    // Two binary messages. The first contains a parameter set and
    // the second increments the high-precision presentation timestamp.
    unsigned char message[] = {0x82, 24, 'S','E','M','U',1,1,0,0, 0,0,0,1,0,0,0,8,
                              0,0,0,1,0x67,66,224,30};
    send_bytes(out, message, sizeof message);
    message[7] = 0;
    message[17] = 9;
    send_bytes(out, message, sizeof message);
}

static gpointer serve_fixture(gpointer data) {
    FixtureServer *server = data;
    GPtrArray *open = g_ptr_array_new_with_free_func(g_object_unref);
    while (!g_cancellable_is_cancelled(server->cancel)) {
        GSocketConnection *c = g_socket_listener_accept(server->listener, NULL, server->cancel, NULL);
        if (!c) break;
        g_ptr_array_add(open, c);
        g_socket_set_timeout(g_socket_connection_get_socket(c), 2);
        GDataInputStream *in = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(c)));
        g_filter_input_stream_set_close_base_stream(G_FILTER_INPUT_STREAM(in), FALSE);
        g_data_input_stream_set_newline_type(in, G_DATA_STREAM_NEWLINE_TYPE_CR_LF);
        char *request = g_data_input_stream_read_line(in, NULL, server->cancel, NULL), *key = NULL;
        for (int n = 0; n < 64; ++n) {
            char *line = g_data_input_stream_read_line(in, NULL, server->cancel, NULL);
            if (!line || !*line) {
                g_free(line);
                break;
            }
            if (g_str_has_prefix(line, "Sec-WebSocket-Key: ") && !key) key = g_strdup(line + 19);
            g_free(line);
        }
        g_object_unref(in);
        GOutputStream *out = g_io_stream_get_output_stream(G_IO_STREAM(c));
        if (request && !strcmp(request, "GET /android HTTP/1.1") && key) {
            websocket_response(out, key);
        } else if (request && (!strcmp(request, "GET /ios/stream.avcc HTTP/1.1") ||
                               !strcmp(request, "GET /ios/stream.avcc?split=1024 HTTP/1.1"))) {
            if (g_atomic_int_get(&server->redirect)) {
                const char reply[] = "HTTP/1.1 302 Found\r\nLocation: /refused\r\nContent-Length: 0\r\n\r\n";
                send_bytes(out, reply, sizeof reply - 1);
            } else {
                const char ok[] = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n\r\n";
                const unsigned char avcc[] = {0,0,0,5,1,1,66,224,30, 0,0,0,2,2,1, 0,0,0,3,3,2,3};
                send_bytes(out, ok, sizeof ok - 1);
                if (strstr(request, "split")) {
                    for (size_t j = 0; j < sizeof avcc; ++j) send_bytes(out, avcc + j, 1);
                } else send_bytes(out, avcc, sizeof avcc);
            }
        } else if (request) {
            g_atomic_int_inc(&server->unexpected);
            g_io_stream_close(G_IO_STREAM(c), NULL, NULL);
        }
        g_free(request);
        g_free(key);
    }
    g_ptr_array_unref(open);
    return NULL;
}

static void wait_channels(int n, int http) {
    bool expired = false;
    guint timer = g_timeout_add_seconds(4, expire, &expired);
    while (!expired) {
        int ready = 0;
        for (int i = 0; i < n; ++i)
            if (ex_stream_frames(i) >= 2 || !ex_stream_token(i)) ++ready;
        if (ready == n) break;
        g_main_context_iteration(NULL, TRUE);
    }
    if (!expired) g_source_remove(timer);
    CHECK(!expired);
    for (int i = 0; i < n; ++i) {
        CHECK(ex_stream_frames(i) == 2);
        CHECK(ex_stream_timestamp(i) == (i < http ? 16667. : 4294967305.));
    }
    text("a", "a live");
    text("b", n > 1 ? "b live" : "");
    text("c", n > 2 ? "c live" : "");
}

static void check_streams(void) {
    FixtureServer server = {.listener = g_socket_listener_new(), .cancel = g_cancellable_new()};
    GInetAddress *ip = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
    GSocketAddress *address = g_inet_socket_address_new(ip, 0), *bound = NULL;
    CHECK(g_socket_listener_add_address(server.listener, address, G_SOCKET_TYPE_STREAM,
                                        G_SOCKET_PROTOCOL_TCP, NULL, &bound, NULL));
    g_object_unref(ip);
    g_object_unref(address);
    if (!bound) return;
    stream_test_port = g_inet_socket_address_get_port(G_INET_SOCKET_ADDRESS(bound));
    g_object_unref(bound);
    GThread *thread = g_thread_new("fixture", serve_fixture, &server);
    GtkWidget *spinner = find(window, "spinner");
    CHECK(GTK_IS_DRAWING_AREA(spinner));
    GBytes *initial = sample(spinner);
    wait_for_draws(spinner, 3);
    CHECK(!same_sample(spinner, initial));
    g_bytes_unref(initial);
    tap("ios-split");
    wait_channels(1, 1);
    tap("duo");
    wait_channels(3, 2);
    tap("three-android");
    wait_channels(3, 0);
    tap("three-ios");
    wait_channels(3, 3);
    tap("android");
    wait_channels(1, 0);
    tap("stop");
    text("a", "");
    CHECK(!ex_stream_token(0) && !ex_stream_token(1) && !ex_stream_token(2));
    g_atomic_int_set(&server.redirect, 1);
    tap("ios");
    bool expired = false;
    guint timeout = g_timeout_add_seconds(4, expire, &expired);
    while (ex_stream_token(0) && !expired) g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(timeout);
    CHECK(!expired);
    text("a", "ended");
    tap("stop");
    text("a", "");
    g_cancellable_cancel(server.cancel);
    g_thread_join(thread);
    CHECK(!g_atomic_int_get(&server.unexpected));
    g_object_unref(server.listener);
    g_object_unref(server.cancel);
}
