static int terminal_index(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}

static void check_terminals(void) {
    modern_idle(260);
    GtkWidget *area = find(window, "terminal-1");
    int node = terminal_index("terminal-1");
    CHECK(GTK_IS_DRAWING_AREA(area) && node >= 0);
    if (!area || node < 0) return;
    text("title-1", "shell 1: 10000 lines");
    int width = gtk_widget_get_allocated_width(area);
    int height = gtk_widget_get_allocated_height(area);
    CHECK(gtk_widget_get_allocated_width(window) == 540 && gtk_widget_get_allocated_height(window) == 480);
    CHECK(width == 516 && height == 376);
    GtkWidget *rest = find(window, "rest");
    int x, y;
    CHECK(rest && gtk_widget_translate_coordinates(rest, window, 0, 0, &x, &y) && x == 228 && y == 12);
    unsigned ground = pixel(area, width - 1, height - 1);
    CHECK(ground == 0x0d0d12);
    if (gtk_widget_get_scale_factor(area) == 1)
        CHECK(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(area), "line-height")) == 17);
    tap("rest");
    modern_idle(80);
    CHECK(rest && !gtk_widget_is_sensitive(rest));
    if (rest) CHECK(pixel(rest, 10, 4) == pixel(rest, 10, 30));
    if (gtk_widget_get_scale_factor(area) == 1) {
        // At 8 pixels per cell the line number starts just outside column 45.
        // A partly visible next column does not receive a glyph.
        gtk_window_resize(GTK_WINDOW(window), 390, 480);
        modern_idle(100);
        CHECK(gtk_widget_get_allocated_width(area) == 366);
        CHECK(pixel(area, 363, 9) == ground);
        gtk_window_resize(GTK_WINDOW(window), 540, 480);
        modern_idle(100);
        CHECK(pixel(area, 363, 9) != ground);
    }
    char *newest = g_strdup(ex_terminal_row(node, 0, 15));
    CHECK(*newest && strstr(newest, " ms "));
    GtkGesture *drag = g_object_get_data(G_OBJECT(area), "terminal-drag");
    GtkGesture *zoom = g_object_get_data(G_OBJECT(area), "terminal-zoom");
    CHECK(drag && zoom);
    if (!drag || !zoom) { g_free(newest); return; }
    if (gtk_widget_get_scale_factor(area) == 1) {
        // A gesture carries the text by the requested number of pixels, even
        // when that leaves a partial row above and below the complete rows.
        unsigned ink = pixel(area, 1, 7);
        CHECK(ink != ground);
        g_signal_emit_by_name(drag, "drag-update", 0., 3.);
        CHECK(pixel(area, 1, 10) == ink);
        tap("newest");
        GdkEventScroll wheel = {.type = GDK_SCROLL, .direction = GDK_SCROLL_UP};
        gboolean handled = FALSE;
        g_signal_emit_by_name(area, "scroll-event", &wheel, &handled);
        CHECK(handled && ex_terminal_offset(node, 15) > 0);
        tap("newest");
    }
    g_signal_emit_by_name(drag, "drag-update", 0., 180.);
    CHECK(strcmp(ex_terminal_row(node, 0, 15), newest));
    tap("newest");
    CHECK(!strcmp(ex_terminal_row(node, 0, 15), newest));
    g_free(newest);
    g_signal_emit_by_name(zoom, "scale-changed", 2.);
    CHECK(ex_terminal_size(node) == 26);
    tap("open");
    tap("open");
    modern_idle(120);
    GtkWidget *other = find(window, "terminal-2"), *third = find(window, "terminal-3");
    CHECK(GTK_IS_DRAWING_AREA(other) && GTK_IS_DRAWING_AREA(third));
    if (!other || !third) return;
    CHECK(gtk_widget_get_allocated_width(area) < width * .55);
    CHECK(gtk_widget_get_allocated_width(third) == width);
    CHECK(gtk_widget_get_allocated_height(third) > height * .35);
    CHECK(ex_terminal_size(terminal_index("terminal-2")) == 13);
    tap("open");
    tap("open");
    modern_idle(80);
    text("title-5", "Only four terminals can run at once.");
    CHECK(ex_terminal_frame(terminal_index("terminal-5")) == -1);
    tap("close-2");
    tap("lines");
    modern_idle(250);
    CHECK(!find(window, "terminal-2"));
    text("title-5", "shell 5: 10000 lines");
    CHECK(ex_terminal_size(terminal_index("terminal-1")) == 26);
    tap("measure");
    modern_idle(150);
    int frame = ex_terminal_frame(node);
    CHECK(frame > 1 && strlen(ex_terminal_row(node, 59, 60)) == 200);
    CHECK(pixel(area, 0, 0) != ground);
    modern_idle(110);
    CHECK(ex_terminal_frame(node) > frame);
    tap("rest");
    CHECK(ex_terminal_frame(node) == 0);
    tap("close-5");
    tap("close-4");
    tap("close-3");
    tap("close-1");
    CHECK(!find(window, "terminal-1"));
    tap("open");
    tap("lines");
    modern_idle(210);
    text("title-6", "shell 6: 10000 lines");
}
