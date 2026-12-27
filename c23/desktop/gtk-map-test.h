static void map_wait(guint ms) {
    bool expired = false;
    g_timeout_add(ms, expire, &expired);
    while (!expired) g_main_context_iteration(NULL, TRUE);
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static void map_pan(GtkWidget *canvas, int dx, int dy) {
    GdkEventButton event = {.type = GDK_BUTTON_PRESS, .button = 1, .x = 180, .y = 130};
    GdkEventMotion move = {.type = GDK_MOTION_NOTIFY, .state = GDK_BUTTON1_MASK, .x = 180 + dx, .y = 130 + dy};
    gboolean handled = FALSE;
    g_signal_emit_by_name(canvas, "button-press-event", &event, &handled);
    CHECK(handled);
    if (dx || dy) {
        g_signal_emit_by_name(canvas, "motion-notify-event", &move, &handled);
        CHECK(handled);
    }
    event.type = GDK_BUTTON_RELEASE;
    g_signal_emit_by_name(canvas, "button-release-event", &event, &handled);
    CHECK(handled);
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static void check_map(bool dark) {
    GtkWidget *layer = find(window, "map"), *canvas = find(window, "map-tiles");
    GtkWidget *coit = find(window, "coit"), *gate = find(window, "chinatown");
    CHECK(layer && canvas && coit && gate && find(window, "ferry") && find(window, "union"));
    if (!layer || !canvas || !coit || !gate) return;
    CHECK(!find(window, "zoom-in") && !find(window, "zoom-out"));
    text("map-attribution", "© OpenStreetMap contributors");
    text("picks", "Pins selected on the map: 0");
    text("selected", "No store selected");
    text("zoom", "Zoom: 15");
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(coit)), "Coit Tower"));
    CHECK(gtk_widget_get_allocated_width(canvas) == 900);
    CHECK(gtk_widget_get_allocated_height(canvas) > 400);
    tap("pick-union");
    text("selected", "Selected: union");
    text("picks", "Pins selected on the map: 0");
    tap("toggle-badges");
    tap("coit");
    tap("coit");
    text("picks", "Pins selected on the map: 1");
    text("selected", "Selected: coit");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(coit)), "Coit Tower, $18"));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(gate)), "Dragon Gate, 4.9 ★"));
    CHECK(pixel(coit, 12, 22) == (dark ? 0x6366f1 : 0x4338ca));
    int x, y, after_x, after_y;
    CHECK(gtk_widget_translate_coordinates(gate, canvas, 0, 0, &x, &y));
    map_pan(canvas, 60, 36);
    map_wait(320);
    CHECK(gtk_widget_translate_coordinates(gate, canvas, 0, 0, &after_x, &after_y));
    CHECK(after_x == x + 60 && after_y == y + 36);
    text("selected", "Selected: coit");
    map_pan(canvas, 0, 0);
    text("selected", "No store selected");
    text("picks", "Pins selected on the map: 2");
    tap("map-zoom-in");
    map_wait(320);
    text("zoom", "Zoom: 16");
    tap("map-zoom-out");
    map_wait(320);
    text("zoom", "Zoom: 15");
    key(canvas, GDK_KEY_Right, 0);
    map_wait(320);
    CHECK(gtk_widget_translate_coordinates(gate, canvas, 0, 0, &after_x, &after_y));
    CHECK(after_x == x - 20 && after_y == y + 36);
    key(canvas, GDK_KEY_minus, 0);
    map_wait(320);
    text("zoom", "Zoom: 14");
    GdkEventScroll event = {.type = GDK_SCROLL, .x = 70, .y = 70, .direction = GDK_SCROLL_UP};
    gboolean handled = FALSE;
    g_signal_emit_by_name(canvas, "scroll-event", &event, &handled);
    CHECK(handled);
    map_wait(320);
    text("zoom", "Zoom: 15");
    tap("toggle-badges");
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(coit)), "Coit Tower"));
    gtk_window_resize(GTK_WINDOW(window), 390, 844);
    bool expired = false;
    guint deadline = g_timeout_add_seconds(4, expire, &expired);
    while (!expired && gtk_widget_get_allocated_width(canvas) != 390) g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(deadline);
    CHECK(!expired);
}
