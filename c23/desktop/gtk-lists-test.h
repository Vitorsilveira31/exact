extern int mounted_records(GtkWidget *w);

static GtkWidget *await_record(const char *id) {
    bool expired = false;
    guint timeout = g_timeout_add_seconds(5, expire, &expired);
    GtkWidget *w;
    while (!(w = find(window, id)) && !expired) g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(timeout);
    gtk_container_check_resize(GTK_CONTAINER(window));
    if (!w) g_printerr("Missing list item: %s\n", id);
    CHECK(w);
    return w;
}

static void record_geometry(GtkWidget *port, const char *id, int x, int y, int width, int height) {
    GtkWidget *w = await_record(id);
    if (!port || !w) return;
    int left, top;
    CHECK(gtk_widget_translate_coordinates(w, port, 0, 0, &left, &top));
    CHECK(x == left && y == top);
    CHECK(gtk_widget_get_allocated_width(w) == width);
    CHECK(gtk_widget_get_allocated_height(w) == height);
}

static void check_carousel(bool dark) {
    GtkWidget *page = find(window, "carousel"), *strip = find(window, "strip");
    if (!await_record("card-0")) return;
    CHECK(pixel(page, 1, 1) == (dark ? 0x121212 : 0xffffff));
    CHECK(mounted_records(strip) > 0 && mounted_records(strip) < 8);
    record_geometry(strip, "card-0", 0, 8, 96, 116);
    record_geometry(strip, "card-1", 104, 8, 120, 116);
    record_geometry(strip, "card-2", 232, 8, 160, 116);
    CHECK(pixel(strip, 20, 20) == 0xb45309);
    CHECK(pixel(strip, 120, 20) == 0x4338ca);
    ink(find(find(window, "card-0"), NULL), "#fff");
    GBytes *first = sample(strip);
    tap("far");
    record_geometry(strip, "card-679", -112, 8, 200, 116);
    CHECK(!find(window, "card-0"));
    key(strip, GDK_KEY_End, 0);
    record_geometry(strip, "card-24999", 272, 8, 200, 116);
    key(strip, GDK_KEY_Home, 0);
    if (!await_record("card-0")) return;
    CHECK(same_sample(strip, first));
    tap("eager");
    strip = find(window, "strip");
    if (!await_record("card-0")) return;
    CHECK(mounted_records(strip) == 2000);
    CHECK(same_sample(strip, first));
    g_bytes_unref(first);

    tap("feed-page");
    GtkWidget *feed = find(window, "feed");
    if (!await_record("card-0-0")) return;
    CHECK(mounted_records(feed) == 200);
    CHECK(mounted_records(find(window, "strip-0")) == 200);
    record_geometry(feed, "post-0", 0, 0, 480, 173);
    record_geometry(feed, "post-1", 0, 173, 480, 81);
    tap("eager");
    feed = find(window, "feed");
    if (!await_record("card-0-0")) return;
    CHECK(mounted_records(feed) > 0 && mounted_records(feed) < 10);
    GtkWidget *inner = find(window, "strip-0");
    CHECK(inner && mounted_records(inner) < 8);
    record_geometry(inner, "card-0-0", 0, 8, 96, 116);
    CHECK(pixel(inner, 20, 20) == 0xb45309);
    GdkEventScroll scroll = {
        .type = GDK_SCROLL, .window = gtk_widget_get_window(inner), .direction = GDK_SCROLL_RIGHT
    };
    gboolean handled = FALSE;
    g_signal_emit_by_name(inner, "scroll-event", &scroll, &handled);
    CHECK(handled);
    record_geometry(inner, "card-0-1", 24, 8, 120, 116);

    tap("feed-far");
    if (!await_record("msg-49-0")) return;
    GtkWidget *inbox = find(window, "inbox-49");
    CHECK(inbox && mounted_records(inbox) < 8);
    record_geometry(feed, "post-49", 0, 189, 480, 341);
    record_geometry(inbox, "msg-49-0", 0, 0, 480, 48);
    key(inbox, GDK_KEY_End, 0);
    record_geometry(inbox, "msg-49-119", 0, 200, 480, 100);
    tap("far");
    CHECK(find(window, "msg-49-119"));
    tap("feed-top");
    if (!await_record("card-0-0")) return;
    CHECK(!find(window, "inbox-49"));
    CHECK(pixel(page, 1, 1) == (dark ? 0x121212 : 0xffffff));
    tap("feed-page");
    CHECK(!find(window, "feed"));
    CHECK(await_record("card-1359"));
}
