// The workshop monitor accepts only the local MJPEG feed in app.contract.
// Decode on a worker and exchange just the newest picture with the GTK thread.
#include <curl/curl.h>

enum { VIEW_PLAY = 65536, VIEW_INPUT = 131072, VIEW_STALLED = 262144, VIEW_UNAVAILABLE = 32768 };
enum { VIEW_LIMIT = 8 << 20 };
static const char viewer_url[] = "http://127.0.0.1:8090/frames";
static struct {
    GtkWidget *area;
    int node;
    GThread *thread;
    GCancellable *cancel;
    GMutex lock;
    gint finished;
    GdkPixbuf *pending, *front;
    gint64 deadline, retry;
    guint clock, notice;
    bool dragging, stalled;
} viewer;

typedef struct {
    GByteArray *bytes;
    guint scan;
    bool entropy;
    CURL *curl;
} JpegStream;

static void limit_jpeg(GdkPixbufLoader *loader, int w, int h, gpointer data) {
    if (w > 16384 || h > 16384 || w <= 0 || h <= 0 || (gint64)w * h > 16777216) {
        *(bool *)data = false;
        gdk_pixbuf_loader_set_size(loader, 1, 1);
    }
}

static bool viewer_jpeg(const guint8 *bytes, size_t size) {
    GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type("jpeg", NULL);
    if (!loader) return false;
    bool valid = true;
    g_signal_connect(loader, "size-prepared", G_CALLBACK(limit_jpeg), &valid);
    bool wrote = gdk_pixbuf_loader_write(loader, bytes, size, NULL);
    bool ok = gdk_pixbuf_loader_close(loader, NULL) && wrote && valid;
    GdkPixbuf *image = ok ? gdk_pixbuf_loader_get_pixbuf(loader) : NULL;
    if (image) {
        g_mutex_lock(&viewer.lock);
        g_set_object(&viewer.pending, image);
        g_mutex_unlock(&viewer.lock);
    }
    g_object_unref(loader);
    return image != NULL;
}

// A complete JPEG may occur inside APP1 as a thumbnail. Walk the segment
// lengths and entropy markers just as the app's original FrameReader does.
static bool viewer_bytes(gpointer data, long status, const guint8 *bytes, size_t size) {
    if (status != 200 || size > VIEW_LIMIT || g_cancellable_is_cancelled(viewer.cancel)) return false;
    JpegStream *stream = data;
    GByteArray *buf = stream->bytes;
    g_byte_array_append(buf, bytes, (guint)size);
    while (buf->len >= 2) {
        if (!stream->scan) {
            guint at = 0;
            while (at + 1 < buf->len && (buf->data[at] != 0xff || buf->data[at + 1] != 0xd8)) ++at;
            if (at) g_byte_array_remove_range(buf, 0, at);
            if (buf->len < 2) break;
            stream->scan = 2;
            stream->entropy = false;
        }
        guint i = stream->scan;
        if (i + 1 >= buf->len) break;
        if (buf->data[i] != 0xff) { ++stream->scan; continue; }
        unsigned marker = buf->data[i + 1];
        if (marker == 0xd8) return false;
        if (marker == 0xd9) {
            if (i + 2 > VIEW_LIMIT || !viewer_jpeg(buf->data, i + 2)) return false;
            g_byte_array_remove_range(buf, 0, i + 2);
            stream->scan = 0;
        } else if (marker == 0xff) ++stream->scan;
        else if (!marker || (marker >= 0xd0 && marker <= 0xd7) || (marker == 1 && !stream->entropy))
            stream->scan += 2;
        else {
            if (i + 4 > buf->len) break;
            guint length = buf->data[i + 2] * 256u + buf->data[i + 3];
            if (length < 2) return false;
            if (stream->entropy) {
                switch (marker) {
                case 0xc4: if (length < 19 || length > 2186) return false; break;
                case 0xda: if (length < 8 || length > 14) return false; break;
                case 0xdb: if (length < 67 || length > 518) return false; break;
                case 0xdc: case 0xdd: if (length != 4) return false; break;
                default: return false;
                }
            }
            if (marker == 0xda) stream->entropy = true;
            stream->scan += length + 2;
        }
    }
    return buf->len <= VIEW_LIMIT;
}

#ifdef EX_GTK_TEST
extern void mock_viewer(const char *, GCancellable *, bool (*)(gpointer, long, const guint8 *, size_t), gpointer);
#else
static size_t viewer_write(char *bytes, size_t size, size_t count, void *data) {
    JpegStream *stream = data;
    long code = 0;
    if (!size || count > VIEW_LIMIT / size ||
        curl_easy_getinfo(stream->curl, CURLINFO_RESPONSE_CODE, &code) != CURLE_OK) return 0;
    return viewer_bytes(stream, code, (const guint8 *)bytes, size * count) ? size * count : 0;
}

static int viewer_cancel(void *data, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
    (void)a; (void)b; (void)c; (void)d;
    return g_cancellable_is_cancelled(data);
}
#endif

static gpointer viewer_worker(gpointer data) {
    (void)data;
    JpegStream stream = {.bytes = g_byte_array_new()};
#ifdef EX_GTK_TEST
    mock_viewer(viewer_url, viewer.cancel, viewer_bytes, &stream);
#else
    CURL *curl = stream.curl = curl_easy_init();
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, viewer_url);
        curl_easy_setopt(curl, CURLOPT_PROXY, "");
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 3000L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, viewer_write);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &stream);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, viewer_cancel);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, viewer.cancel);
        curl_easy_perform(curl);
        curl_easy_cleanup(curl);
    }
#endif
    g_byte_array_unref(stream.bytes);
    g_atomic_int_set(&viewer.finished, 1);
    return NULL;
}

static void viewer_event(int type, const char *message) {
    if (ex_event(viewer.node, type, message) && !rendering) refresh();
}

static void viewer_reset(void) {
    if (viewer.cancel) g_cancellable_cancel(viewer.cancel);
    viewer.dragging = false;
    if (viewer.front) {
        g_clear_object(&viewer.front);
        gtk_widget_set_can_focus(viewer.area, FALSE);
        gtk_widget_queue_draw(viewer.area);
    }
}

static void viewer_join(void) {
    g_thread_join(viewer.thread);
    viewer.thread = NULL;
    g_clear_object(&viewer.pending);
    g_clear_object(&viewer.cancel);
    g_atomic_int_set(&viewer.finished, 0);
}

static bool viewer_online(void) {
    int i = viewer.node;
    return gtk_widget_get_mapped(viewer.area) && ex_visible(i) &&
           !strcmp(property(i, "paused"), "false") && !strcmp(property(i, "source"), viewer_url) &&
           !strcmp(property(i, "format"), "mjpeg");
}

static gboolean viewer_clock(gpointer data) {
    (void)data;
    bool active = viewer_online();
    gint64 now = g_get_monotonic_time();
    if (!active) {
        viewer_reset();
        viewer.retry = 0;
        viewer.stalled = false;
    }
    if (viewer.thread && !g_cancellable_is_cancelled(viewer.cancel)) {
        g_mutex_lock(&viewer.lock);
        GdkPixbuf *frame = g_steal_pointer(&viewer.pending);
        g_mutex_unlock(&viewer.lock);
        if (frame) {
            int width = gdk_pixbuf_get_width(frame), height = gdk_pixbuf_get_height(frame);
            bool fresh = !viewer.front || gdk_pixbuf_get_width(viewer.front) != width ||
                         gdk_pixbuf_get_height(viewer.front) != height;
            g_clear_object(&viewer.front);
            viewer.front = frame;
            viewer.deadline = now + 3000000;
            viewer.stalled = false;
            gtk_widget_set_can_focus(viewer.area, !strcmp(property(viewer.node, "interactive"), "true"));
            gtk_widget_queue_draw(viewer.area);
            if (fresh) {
                char size[96];
                g_snprintf(size, sizeof size, "{\"width\":%d,\"height\":%d}", width, height);
                viewer_event(VIEW_PLAY, size);
            }
        } else if (now >= viewer.deadline || g_atomic_int_get(&viewer.finished)) {
            viewer_reset();
            viewer.retry = now + 500000;
            if (!viewer.stalled) {
                viewer.stalled = true;
                viewer_event(VIEW_STALLED, now >= viewer.deadline ? "No video for three seconds" : "Stream interrupted");
            }
        }
    }
    if (viewer.thread && g_cancellable_is_cancelled(viewer.cancel) && g_atomic_int_get(&viewer.finished)) viewer_join();
    if (active && !viewer.thread && now >= viewer.retry) {
        viewer.deadline = now + 3000000;
        viewer.cancel = g_cancellable_new();
        viewer.thread = g_thread_new("mjpeg", viewer_worker, NULL);
    }
    return G_SOURCE_CONTINUE;
}

static GdkRectangle viewer_rect(void) {
    int width = gtk_widget_get_allocated_width(viewer.area), height = gtk_widget_get_allocated_height(viewer.area);
    int w = gdk_pixbuf_get_width(viewer.front), h = gdk_pixbuf_get_height(viewer.front);
    if (pixels(property(viewer.node, "rotation")) % 180) {
        int t = w; w = h; h = t;
    }
    double scale = MIN((double)width / w, (double)height / h);
    int x = lround(w * scale), y = lround(h * scale);
    return (GdkRectangle){(width - x) / 2, (height - y) / 2, x, y};
}

static gboolean viewer_draw(GtkWidget *area, cairo_t *cr, gpointer data) {
    (void)data;
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    if (!viewer.front) return TRUE;
    int rotation = pixels(property(viewer.node, "rotation"));
    GdkRectangle fit = viewer_rect();
    cairo_save(cr);
    cairo_translate(cr, fit.x + fit.width * .5, fit.y + fit.height * .5);
    cairo_rotate(cr, rotation * G_PI / 180);
    int w = gdk_pixbuf_get_width(viewer.front), h = gdk_pixbuf_get_height(viewer.front);
    cairo_scale(cr, (rotation % 180 ? fit.height : fit.width) / (double)w,
                    (rotation % 180 ? fit.width : fit.height) / (double)h);
    gdk_cairo_set_source_pixbuf(cr, viewer.front, -w * .5, -h * .5);
    cairo_paint(cr);
    cairo_restore(cr);
    if (gtk_widget_has_focus(area)) {
        cairo_set_source_rgb(cr, .15, .48, 1);
        cairo_set_line_width(cr, 2);
        cairo_rectangle(cr, 1, 1, gtk_widget_get_allocated_width(area) - 2, gtk_widget_get_allocated_height(area) - 2);
        cairo_stroke(cr);
    }
    return TRUE;
}

static gboolean viewer_unavailable(gpointer data) {
    (void)data;
    viewer.notice = 0;
    if (!strcmp(property(viewer.node, "relay"), "true"))
        viewer_event(VIEW_UNAVAILABLE, "Check the loopback receiver and VIEWER_INPUT_TOKEN.");
    return G_SOURCE_REMOVE;
}

static gboolean viewer_interact(GtkWidget *area, GdkEvent *event, gpointer data) {
    (void)data;
    if (!viewer.front || !gtk_widget_get_can_focus(area)) return FALSE;
    const char *kind;
    bool focus = event->type == GDK_FOCUS_CHANGE;
    if (focus) {
        kind = event->focus_change.in ? "focus" : "blur";
        if (!event->focus_change.in) viewer.dragging = false;
        gtk_widget_queue_draw(area);
    } else {
        double x, y;
        GdkRectangle fit = viewer_rect();
        if (!gdk_event_get_coords(event, &x, &y) ||
            (!viewer.dragging && (x < fit.x || x >= fit.x + fit.width || y < fit.y || y >= fit.y + fit.height)))
            return FALSE;
        if (event->type == GDK_BUTTON_PRESS && event->button.button == 1) {
            gtk_widget_grab_focus(area);
            viewer.dragging = true;
            kind = "pointerdown";
        } else if (viewer.dragging && event->type == GDK_BUTTON_RELEASE && event->button.button == 1) {
            viewer.dragging = false;
            kind = "pointerup";
        } else if (viewer.dragging && event->type == GDK_MOTION_NOTIFY) kind = "pointermove";
        else if (event->type == GDK_SCROLL) kind = "scroll";
        else return FALSE;
    }
    char message[64];
    g_snprintf(message, sizeof message, "{\"kind\":\"%s\"}", kind);
    viewer_event(VIEW_INPUT, message);
    // No relay is installed. Never read a token or send local input.
    if (!viewer.notice && !strcmp(property(viewer.node, "relay"), "true"))
        viewer.notice = g_idle_add(viewer_unavailable, NULL);
    return !focus;
}

static GtkWidget *viewer_widget(int i) {
    viewer.node = i;
    GtkWidget *area = viewer.area = gtk_drawing_area_new();
    gtk_window_set_default_size(GTK_WINDOW(gtk_widget_get_toplevel(widgets[0])), 760, 640);
    gtk_widget_set_hexpand(area, TRUE);
    atk_object_set_role(gtk_widget_get_accessible(area), ATK_ROLE_IMAGE);
    gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK |
                          GDK_FOCUS_CHANGE_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect(area, "event", G_CALLBACK(viewer_interact), NULL);
    g_signal_connect(area, "draw", G_CALLBACK(viewer_draw), NULL);
    viewer.clock = g_timeout_add(16, viewer_clock, NULL);
    return area;
}

static void stop_viewer(void) {
    if (viewer.clock) g_source_remove(viewer.clock);
    if (viewer.notice) g_source_remove(viewer.notice);
    if (viewer.thread) {
        g_cancellable_cancel(viewer.cancel);
        viewer_join();
    }
    g_clear_object(&viewer.front);
}

#ifdef EX_GTK_TEST
GtkWidget *test_viewer_area(void) { return viewer.area; }
#endif
