static gint viewer_starts, viewer_ends, viewer_errors, viewer_drop;

void mock_viewer(const char *url, GCancellable *cancel,
                 bool (*push)(gpointer, long, const guint8 *, size_t), gpointer stream) {
    if (strcmp(url, "http://127.0.0.1:8090/frames")) g_atomic_int_inc(&viewer_errors);
    int attempt = g_atomic_int_add(&viewer_starts, 1);
    static const guint8 header[] = "--frame\r\nContent-Type: image/jpeg\r\n\r\n";
    if (!attempt) {
        if (push(stream, 302, header, sizeof header - 1)) g_atomic_int_inc(&viewer_errors);
    } else if (attempt > 1) {
        GdkPixbuf *image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, 64, 32);
        gdk_pixbuf_fill(image, 0xff0000ff);
        char *bytes = NULL;
        gsize length;
        if (!gdk_pixbuf_save_to_buffer(image, &bytes, &length, "jpeg", NULL, "quality", "98", NULL))
            g_atomic_int_inc(&viewer_errors);
        g_object_unref(image);
        // The APP1 segment includes a miniature SOI/EOI pair, so a raw
        // search for the first EOI would submit an incomplete image.
        const guint8 app[] = {255,216, 255,225, 0,6, 255,216,255,217};
        while (bytes && !g_cancellable_is_cancelled(cancel) && !g_atomic_int_get(&viewer_drop)) {
            if (!push(stream, 200, header, sizeof header - 1)) break;
            for (size_t i = 0; i < sizeof app; ++i)
                if (!push(stream, 200, app + i, 1)) break;
            for (size_t i = 2; i < length; i += 11)
                if (!push(stream, 200, (const guint8 *)bytes + i, MIN(length - i, 11))) break;
            g_usleep(25000);
        }
        g_free(bytes);
    } else while (!g_cancellable_is_cancelled(cancel)) g_usleep(20000);
    g_atomic_int_inc(&viewer_ends);
}

static bool viewer_wait(const char *message, int ms) {
    for (int i = 0; i < ms; i += 20) {
        if (named_widget(window, message)) return true;
        modern_idle(20);
    }
    g_printerr("Missing video state '%s'\n", message);
    ++failures;
    return false;
}

static void video_press(GtkWidget *w, GdkEventType kind, int x, int y) {
    GdkEvent *event = gdk_event_new(kind);
    event->button.window = g_object_ref(gtk_widget_get_window(w));
    event->button.button = 1;
    event->button.x = x;
    event->button.y = y;
    gdk_event_set_device(event, gdk_seat_get_pointer(gdk_display_get_default_seat(gtk_widget_get_display(w))));
    gtk_widget_event(w, event);
    gdk_event_free(event);
}

extern GtkWidget *test_viewer_area(void);
static void check_viewer(void) {
    GtkWidget *area = test_viewer_area();
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(area)), "Workshop monitor"));
    if (!viewer_wait("Stream interrupted", 1000)) return;
    click_name("Pause");
    modern_idle(90);
    CHECK(named_widget(window, "Paused"));
    click_name("Resume");
    if (!viewer_wait("No video for three seconds", 4500) || !viewer_wait("Live", 1800)) return;
    int x = gtk_widget_get_allocated_width(area) / 2;
    int y = gtk_widget_get_allocated_height(area) / 2;
    CHECK(gtk_widget_get_allocated_height(area) == 480);
    CHECK(pixel(area, x, 8) == 0);
    CHECK((pixel(area, x, y) & 0xf00000) == 0xf00000);
    video_press(area, GDK_BUTTON_PRESS, x, 6);
    CHECK(named_widget(window, "Click the picture to focus"));
    video_press(area, GDK_BUTTON_PRESS, x, y);
    CHECK(named_widget(window, "pointerdown") && gtk_window_get_focus(GTK_WINDOW(window)) == area);
    video_press(area, GDK_BUTTON_RELEASE, x, y);
    CHECK(named_widget(window, "pointerup"));
    click_name("Send input to loopback");
    CHECK(named_widget(window, "Input enabled"));
    video_press(area, GDK_BUTTON_PRESS, x, y);
    video_press(area, GDK_BUTTON_RELEASE, x, y);
    viewer_wait("Check the loopback receiver and VIEWER_INPUT_TOKEN.", 500);
    CHECK(named_widget(window, "Send input to loopback"));
    click_name("Pause");
    modern_idle(120);
    CHECK(pixel(area, x, y) == 0 && g_atomic_int_get(&viewer_starts) == g_atomic_int_get(&viewer_ends));
    click_name("Resume");
    if (!viewer_wait("Live", 1000)) return;
    g_atomic_int_set(&viewer_drop, 1);
    viewer_wait("Stream interrupted", 700);
    CHECK(!g_atomic_int_get(&viewer_errors));
}
