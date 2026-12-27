// Stocktake asks for the desktop camera portal only after a Scan action.
// Preserve the portal's unique owner from AccessCamera through the call
// that returns the PipeWire descriptor. Never open a video device directly.
enum { CAMERA_W = 640, CAMERA_H = 480 };
static struct {
    int node;
    GdkPixbuf *frame;
#ifndef EX_GTK_TEST
    int service, token;
    guint generation, subscription, timer;
    GDBusConnection *bus;
    GCancellable *cancel;
    GSubprocess *pipe;
    char *owner, *path;
    bool answered, granted, handle;
#else
    bool allowed;
#endif
} scanner = {.node = -1};

static void stop_scanner(void);

#ifdef EX_STOCK_HOST
static gboolean draw_camera(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    if (!scanner.frame) return TRUE;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double scale = MAX(width / CAMERA_W, height / CAMERA_H);
    cairo_translate(cr, (width - CAMERA_W * scale) * .5, (height - CAMERA_H * scale) * .5);
    cairo_scale(cr, scale, scale);
    gdk_cairo_set_source_pixbuf(cr, scanner.frame, 0, 0);
    cairo_paint(cr);
    return TRUE;
}

static void camera_outcome(const char *code) {
    int i = scanner.node;
    stop_scanner();
    if (i >= 0 && ex_visible(i) && ex_event(i, code ? EX_SCANNED : EX_CAMERA_UNAVAILABLE,
                                             code ? code : "Camera unavailable")) refresh();
}

static void camera_frame(GdkPixbuf *image) {
    g_set_object(&scanner.frame, image);
    gtk_widget_queue_draw(widgets[scanner.node]);
    unsigned char *gray = g_malloc(CAMERA_W * CAMERA_H);
    for (int y = 0; y < CAMERA_H; ++y) {
        const guchar *row = gdk_pixbuf_read_pixels(image) + gdk_pixbuf_get_rowstride(image) * y;
        for (int x = 0; x < CAMERA_W; ++x) {
            const guchar *rgb = row + x * 3;
            gray[y * CAMERA_W + x] = (77 * rgb[0] + 150 * rgb[1] + 29 * rgb[2]) >> 8;
        }
    }
    char *code = scan_gray(gray, CAMERA_W, CAMERA_H);
    g_free(gray);
    if (code) camera_outcome(code);
    g_free(code);
}

#else
static void camera_frame(GdkPixbuf *image);
static void camera_outcome(const char *code);
static void reply_flag(int i, int token, bool ok);
#endif

#ifdef EX_GTK_TEST
void test_camera_allow(bool allowed) { scanner.allowed = allowed; }
void test_camera_video(GdkPixbuf *image) {
    if (!ex_visible(scanner.node)) return;
    if (image) camera_frame(image);
    else camera_outcome(NULL);
}
static void request_camera(int i, int token) { reply_flag(i, token, scanner.allowed); }
static void stop_scanner(void) { g_clear_object(&scanner.frame); }
#else

static const char desktop_path[] = "/org/freedesktop/portal/desktop";
static const char camera_iface[] = "org.freedesktop.portal.Camera";
static const char request_iface[] = "org.freedesktop.portal.Request";

static void clear_prompt(void) {
    if (scanner.timer) g_source_remove(scanner.timer);
    scanner.timer = 0;
    if (scanner.subscription)
        g_dbus_connection_signal_unsubscribe(scanner.bus, scanner.subscription);
    scanner.subscription = 0;
    if (scanner.path && !scanner.answered)
        g_dbus_connection_call(scanner.bus, scanner.owner, scanner.path, request_iface, "Close",
                               NULL, NULL, G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL, NULL);
    g_clear_pointer(&scanner.path, g_free);
    scanner.handle = scanner.answered = scanner.granted = false;
}

static void stop_scanner(void) {
    ++scanner.generation;
    if (scanner.cancel) g_cancellable_cancel(scanner.cancel);
    g_clear_object(&scanner.cancel);
    clear_prompt();
    if (scanner.pipe) g_subprocess_force_exit(scanner.pipe);
    g_clear_object(&scanner.pipe);
    g_clear_object(&scanner.frame);
    g_clear_object(&scanner.bus);
    g_clear_pointer(&scanner.owner, g_free);
    scanner.token = 0;
}

static void no_camera(void) {
    int i = scanner.service, token = scanner.token;
    stop_scanner();
    if (ex_service_token(i) == token) {
        reply_flag(i, token, false);
        refresh();
    }
}

static gboolean camera_expired(gpointer data) {
    (void)data;
    scanner.timer = 0;
    if (scanner.pipe) camera_outcome(NULL);
    else no_camera();
    return G_SOURCE_REMOVE;
}

typedef struct {
    guint generation;
    GdkPixbuf *image;
} FrameRead;

static void read_camera_frame(void);

static void camera_bytes(GObject *source, GAsyncResult *result, gpointer data) {
    FrameRead *read = data;
    gsize n = 0;
    bool ok = g_input_stream_read_all_finish(G_INPUT_STREAM(source), result, &n, NULL);
    if (read->generation == scanner.generation) {
        if (scanner.timer) g_source_remove(scanner.timer);
        scanner.timer = 0;
        if (ok && n == CAMERA_W * CAMERA_H * 3) {
            camera_frame(read->image);
            if (read->generation == scanner.generation) read_camera_frame();
        } else camera_outcome(NULL);
    }
    g_object_unref(read->image);
    g_free(read);
}

static void read_camera_frame(void) {
    FrameRead *read = g_new(FrameRead, 1);
    read->generation = scanner.generation;
    read->image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, CAMERA_W, CAMERA_H);
    scanner.timer = g_timeout_add_seconds(12, camera_expired, NULL);
    g_input_stream_read_all_async(g_subprocess_get_stdout_pipe(scanner.pipe), gdk_pixbuf_get_pixels(read->image),
                                  CAMERA_W * CAMERA_H * 3, G_PRIORITY_DEFAULT_IDLE, scanner.cancel, camera_bytes, read);
}

static void camera_opened(GObject *obj, GAsyncResult *result, gpointer data) {
    GUnixFDList *fds = NULL;
    GVariant *reply = g_dbus_connection_call_with_unix_fd_list_finish(G_DBUS_CONNECTION(obj), &fds, result, NULL);
    int index = -1;
    if (reply) g_variant_get(reply, "(h)", &index);
    g_clear_pointer(&reply, g_variant_unref);
    int fd = fds && index >= 0 && index < g_unix_fd_list_get_length(fds)
        ? g_unix_fd_list_get(fds, index, NULL) : -1;
    g_clear_object(&fds);
    if (scanner.generation != GPOINTER_TO_UINT(data)) {
        if (fd >= 0) close(fd);
        return;
    }
    if (fd < 0 || scanner.token != ex_service_token(scanner.service)) {
        if (fd >= 0) close(fd);
        no_camera();
        return;
    }
    GSubprocessLauncher *launcher = g_subprocess_launcher_new(
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE);
    g_subprocess_launcher_take_fd(launcher, fd, 3);
    scanner.pipe = g_subprocess_launcher_spawn(launcher, NULL, "gst-launch-1.0", "-q",
        "pipewiresrc", "fd=3", "always-copy=true", "!", "video/x-raw;image/jpeg",
        "!", "decodebin", "!", "videoconvert", "!", "videoscale", "!", "videorate", "!",
        "video/x-raw,format=RGB,width=640,height=480,framerate=10/1,pixel-aspect-ratio=1/1",
        "!", "fdsink", "fd=1", "sync=false", NULL);
    g_object_unref(launcher);
    if (!scanner.pipe) { no_camera(); return; }
    reply_flag(scanner.service, scanner.token, true);
    scanner.token = 0;
    refresh();
    if (scanner.pipe) read_camera_frame();
}

static void camera_decision(void) {
    if (!scanner.answered || !scanner.handle) return;
    if (!scanner.granted) { no_camera(); return; }
    clear_prompt();
    g_dbus_connection_call_with_unix_fd_list(scanner.bus, scanner.owner, desktop_path, camera_iface,
        "OpenPipeWireRemote", g_variant_new("(a{sv})", NULL), G_VARIANT_TYPE("(h)"),
        G_DBUS_CALL_FLAGS_NONE, 10000, NULL, scanner.cancel, camera_opened, GUINT_TO_POINTER(scanner.generation));
}

static void camera_response(GDBusConnection *bus, const char *sender, const char *path,
                            const char *iface, const char *name, GVariant *args, gpointer data) {
    (void)bus;
    (void)iface;
    (void)name;
    if (scanner.generation != GPOINTER_TO_UINT(data) || g_strcmp0(sender, scanner.owner) ||
        g_strcmp0(path, scanner.path) || !g_variant_is_of_type(args, G_VARIANT_TYPE("(ua{sv})"))) return;
    guint status = 1;
    g_variant_get_child(args, 0, "u", &status);
    scanner.answered = true;
    scanner.granted = status == 0;
    camera_decision();
}

static void camera_handle(GObject *obj, GAsyncResult *result, gpointer data) {
    GVariant *reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj), result, NULL);
    if (scanner.generation == GPOINTER_TO_UINT(data)) {
        const char *path = NULL;
        if (reply) g_variant_get(reply, "(&o)", &path);
        scanner.handle = path && !g_strcmp0(path, scanner.path);
        if (!scanner.handle) no_camera();
        else camera_decision();
    }
    g_clear_pointer(&reply, g_variant_unref);
}

static void camera_portal(GObject *object, GAsyncResult *result, gpointer data) {
    (void)object;
    GDBusProxy *proxy = g_dbus_proxy_new_for_bus_finish(result, NULL);
    if (scanner.generation != GPOINTER_TO_UINT(data)) { g_clear_object(&proxy); return; }
    if (proxy) {
        scanner.owner = g_dbus_proxy_get_name_owner(proxy);
        scanner.bus = g_object_ref(g_dbus_proxy_get_connection(proxy));
        g_object_unref(proxy);
    }
    if (!scanner.owner || scanner.token != ex_service_token(scanner.service)) {
        no_camera();
        return;
    }
    const char *unique = g_dbus_connection_get_unique_name(scanner.bus);
    if (!unique || unique[0] != ':') { no_camera(); return; }
    char *sender = g_strdelimit(g_strdup(unique + 1), ".", '_');
    char *uuid = g_strdelimit(g_uuid_string_random(), "-", '_');
    char *token = g_strconcat("exact_", uuid, NULL);
    scanner.path = g_strdup_printf("%s/request/%s/%s", desktop_path, sender, token);
    scanner.subscription = g_dbus_connection_signal_subscribe(scanner.bus, scanner.owner, request_iface,
        "Response", scanner.path, NULL, G_DBUS_SIGNAL_FLAGS_NONE, camera_response, data, NULL);
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&options, "{sv}", "handle_token", g_variant_new_string(token));
    g_dbus_connection_call(scanner.bus, scanner.owner, desktop_path, camera_iface, "AccessCamera",
        g_variant_new("(a{sv})", &options), G_VARIANT_TYPE("(o)"), G_DBUS_CALL_FLAGS_NONE,
        10000, scanner.cancel, camera_handle, data);
    g_free(sender);
    g_free(uuid);
    g_free(token);
}

static void request_camera(int i, int token) {
    if (token == scanner.token) return;
    stop_scanner();
    char *tool = g_find_program_in_path("gst-launch-1.0");
    bool supported = tool != NULL;
#ifdef EX_STOCK_HOST
    supported = supported && labels.scanner;
#endif
    g_free(tool);
    if (!supported) { reply_flag(i, token, false); return; }
    scanner.cancel = g_cancellable_new();
    scanner.service = i;
    scanner.token = token;
    scanner.timer = g_timeout_add_seconds(120, camera_expired, NULL);
    g_dbus_proxy_new_for_bus(G_BUS_TYPE_SESSION, G_DBUS_PROXY_FLAGS_DO_NOT_CONNECT_SIGNALS,
                             NULL, "org.freedesktop.portal.Desktop", desktop_path, camera_iface,
                             scanner.cancel, camera_portal, GUINT_TO_POINTER(scanner.generation));
}
#endif

#ifdef EX_STOCK_HOST
static void sync_scanner(void) {
    if (scanner.node < 0 || ex_visible(scanner.node)) return;
#ifndef EX_GTK_TEST
    if (scanner.pipe) stop_scanner();
#else
    stop_scanner();
#endif
}
#endif
