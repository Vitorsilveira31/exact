// All transfers run in the GTK thread via libcurl's nonblocking multi
// interface. No frame is retained by the host. The C mapper consumes
// each byte slice and signals when the UI snapshot actually changes.
#include <curl/curl.h>
#if LIBCURL_VERSION_NUM < 0x075600
#error Stream Fixture requires libcurl 7.86 or later with WebSocket support.
#endif

typedef struct {
    int index, token;
    CURL *easy;
    bool websocket, binary, close, failed;
#ifdef EX_GTK_TEST
    struct curl_slist *target;
#endif
} Stream;

static CURLM *network;
static Stream *channels;
static guint polling;
static bool dirty_streams;

static size_t stream_data(char *bytes, size_t size, size_t count, void *context) {
    Stream *s = context;
    size_t length = size * count;
    if (length > G_MAXINT || ex_stream_token(s->index) != s->token) return 0;
    bool final = true;
    if (s->websocket) {
        const struct curl_ws_frame *frame = curl_ws_meta(s->easy);
        if (!frame) return 0;
        if (frame->flags & CURLWS_CLOSE) {
            s->close = true;
            return length;
        }
        if (frame->flags & (CURLWS_PING | CURLWS_PONG)) return length;
        if (frame->flags & CURLWS_BINARY) s->binary = true;
        if (frame->flags & CURLWS_TEXT) s->binary = false;
        if (!s->binary) return length;
        final = !frame->bytesleft && !(frame->flags & CURLWS_CONT);
        if (final) s->binary = false;
    } else {
        long status = 0;
        curl_easy_getinfo(s->easy, CURLINFO_RESPONSE_CODE, &status);
        if (status < 200 || status >= 300) return 0;
    }
    int changed = ex_stream_data(s->index, s->token, (unsigned char *)bytes, length, final);
    if (changed == 2) dirty_streams = true;
    return changed ? length : 0;
}

static void close_stream(Stream *s) {
    if (s->easy) {
        curl_multi_remove_handle(network, s->easy);
        curl_easy_cleanup(s->easy);
    }
#ifdef EX_GTK_TEST
    curl_slist_free_all(s->target);
#endif
    *s = (Stream){0};
}

static bool open_stream(Stream *s, int i, int token) {
    const char *url = ex_stream_url(i);
    s->index = i;
    s->token = token;
    s->websocket = !strcmp(url, "ws://127.0.0.1:4340/android");
    if (!s->websocket && strcmp(url, "http://127.0.0.1:4340/ios/stream.avcc") &&
        strcmp(url, "http://127.0.0.1:4340/ios/stream.avcc?split=1024")) return false;
    CURL *easy = s->easy = curl_easy_init();
    if (!easy || !network) return false;
#ifdef EX_GTK_TEST
    // Connect only to this test's private ephemeral loopback listener.
    extern int stream_test_port;
    if (stream_test_port <= 0 || stream_test_port > 65535) return false;
    char destination[96];
    g_snprintf(destination, sizeof destination, "127.0.0.1:4340:127.0.0.1:%d", stream_test_port);
    s->target = curl_slist_append(NULL, destination);
    if (!s->target || curl_easy_setopt(easy, CURLOPT_CONNECT_TO, s->target) != CURLE_OK) return false;
#endif
    return curl_easy_setopt(easy, CURLOPT_URL, url) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_PRIVATE, s) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_PROXY, "") == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_CONNECTTIMEOUT_MS, 3000L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_WRITEFUNCTION, stream_data) == CURLE_OK &&
           curl_easy_setopt(easy, CURLOPT_WRITEDATA, s) == CURLE_OK &&
           curl_multi_add_handle(network, easy) == CURLM_OK;
}

static gboolean poll_streams(gpointer data) {
    (void)data;
    int busy = 0, pending = 0;
    bool failed = curl_multi_perform(network, &busy) != CURLM_OK;
    CURLMsg *msg;
    while ((msg = curl_multi_info_read(network, &pending))) {
        if (msg->msg != CURLMSG_DONE) continue;
        Stream *s = NULL;
        curl_easy_getinfo(msg->easy_handle, CURLINFO_PRIVATE, &s);
        if (s) {
            s->failed = !s->close && msg->data.result != CURLE_OK;
            s->close = true;
        }
    }
    bool active = false;
    for (int i = 0; i < ex_stream_count(); ++i) {
        Stream *s = &channels[i];
        if (!s->token) continue;
        if (failed || s->failed || s->close) {
            const char *error = failed || s->failed ? "stream error" : NULL;
            if (ex_stream_error(i, s->token, error) == 2) dirty_streams = true;
            close_stream(s);
        } else active = true;
    }
    if (!active) polling = 0;
    if (dirty_streams) {
        dirty_streams = false;
        refresh();
    }
    return active ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}

static void update_streams(void) {
    bool active = false;
    for (int i = 0; i < ex_stream_count(); ++i) {
        Stream *s = &channels[i];
        int token = ex_stream_token(i);
        if (token != s->token) {
            close_stream(s);
            if (token) s->failed = !open_stream(s, i, token);
        }
        if (token) active = true;
    }
    if (active && !polling) polling = g_timeout_add(8, poll_streams, NULL);
    if (!active && polling) {
        g_source_remove(polling);
        polling = 0;
    }
}

static void shutdown_streams(void) {
    if (polling) g_source_remove(polling);
    for (int i = 0; i < ex_stream_count(); ++i) close_stream(&channels[i]);
    g_free(channels);
    curl_multi_cleanup(network);
}

typedef struct {
    Animation motion;
    double angle;
    gint64 start;
} Turn;

static gboolean draw_turn(GtkWidget *w, cairo_t *cr, gpointer data) {
    Turn *turn = data;
    GdkFrameClock *clock = gtk_widget_get_frame_clock(w);
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    if (!turn->start) turn->start = now;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double p = ((now - turn->start) / 1000. - turn->motion.delay) / turn->motion.duration;
    cairo_translate(cr, width / 2, height / 2);
    cairo_rotate(cr, turn->angle * ease(turn->motion.easing, p - floor(p)) * G_PI / 180.);
    GdkRGBA accent;
    if (!gtk_style_context_lookup_color(gtk_widget_get_style_context(w), "accent", &accent))
        gdk_rgba_parse(&accent, system_dark ? "#68a5fe" : "#0b66d6");
    gdk_cairo_set_source_rgba(cr, &accent);
    cairo_rectangle(cr, -width / 2, -height / 2, width, height);
    cairo_fill(cr);
    return TRUE;
}

static GtkWidget *turn_widget(int i) {
    Animation a = animation(property(i, "animation"));
    if (a.duration <= 0 || !a.infinite) return NULL;
    for (int j = 0; j < ex_frame_count(); ++j) {
        if (strcmp(ex_frame_name(j), a.name) || strcmp(ex_frame_key(j), "rotate")) continue;
        Turn *turn = g_new0(Turn, 1);
        turn->motion = a;
        turn->angle = number(ex_frame_value(j), 0);
        GtkWidget *w = gtk_drawing_area_new();
        gtk_widget_set_has_window(w, FALSE);
        g_object_set_data_full(G_OBJECT(w), "turn", turn, g_free);
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(expand_clip), NULL);
        g_signal_connect_after(w, "draw", G_CALLBACK(draw_turn), turn);
        gtk_widget_add_tick_callback(w, advance_svg, NULL, NULL);
        return w;
    }
    return NULL;
}
