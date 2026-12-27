// Exercise the original Linux claims on real GTK allocations and Cairo text.
static void reflow_idle(int ms) {
    bool done = false;
    g_timeout_add(ms, expire, &done);
    while (!done) g_main_context_iteration(NULL, TRUE);
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static void resize_paper(int width) {
    gtk_window_resize(GTK_WINDOW(window), width, 900);
    for (int n = 0; n < 40; ++n) {
        reflow_idle(30);
        if (gtk_widget_get_allocated_width(window) == width) break;
    }
    reflow_idle(40);
    CHECK(gtk_widget_get_allocated_width(window) == width);
}

static GtkWidget *paper_item(const char *name) {
    gtk_container_check_resize(GTK_CONTAINER(window));
    GtkWidget *w = find(window, name);
    if (!w) {
        ++failures;
        g_printerr("Missing Reflow widget %s\n", name);
    }
    return w;
}

static int paper_metric(const char *name, const char *key) {
    GtkWidget *w = paper_item(name);
    if (!w) return 0;
    g_bytes_unref(sample(w));
    if (!g_object_get_data(G_OBJECT(w), "reflow-complete")) {
        ++failures;
        g_printerr("Clipped text in %s at %d\n", name, gtk_widget_get_allocated_width(window));
    }
    return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), key));
}

static void pan_sheet(const char *sheet, const char *name, int dx, int dy) {
    GtkWidget *w = paper_item(sheet), *handle = paper_item(name);
    int x = 0, y = 0;
    CHECK(w && handle && gtk_widget_translate_coordinates(handle, w, 0, 0, &x, &y));
    if (!w || !handle) return;
    x += MIN(gtk_widget_get_allocated_width(handle) / 2, 5);
    y += 50;
    GdkEventButton press = {.type=GDK_BUTTON_PRESS, .button=1, .x=x, .y=y, .x_root=x, .y_root=y};
    GdkEventMotion drag = {.type=GDK_MOTION_NOTIFY, .state=GDK_BUTTON1_MASK, .x_root=x + dx, .y_root=y + dy};
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "button-press-event", &press, &handled);
    CHECK(handled);
    g_signal_emit_by_name(w, "motion-notify-event", &drag, &handled);
    CHECK(handled);
    press.type = GDK_BUTTON_RELEASE;
    g_signal_emit_by_name(w, "button-release-event", &press, &handled);
    CHECK(handled);
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static void check_deck(void) {
    int cards = 0;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || !g_str_has_prefix(ex_id(i), "card-")) continue;
        ++cards;
        GtkWidget *card = paper_item(ex_id(i));
        if (!card) continue;
        int predicted = 0;
        const char *caption = ex_text(i + 5);
        const char *number = strstr(caption, " px predicted");
        while (number && number > caption && g_ascii_isdigit(number[-1])) --number;
        if (!number || sscanf(number, "%d px", &predicted) != 1 ||
            gtk_widget_get_allocated_height(card) != predicted) {
            g_printerr("%s (%s) painted %d expected %d\n", ex_id(i), caption,
                       gtk_widget_get_allocated_height(card), predicted);
            ++failures;
        }
    }
    CHECK(cards == 36);
}

static void check_spread(void) {
    int widths[] = {760, 360, 390, 699, 700, 733, 734, 1033, 1034, 1200, 760};
    tap("scene-spread");
    for (unsigned j = 0; j < G_N_ELEMENTS(widths); ++j) {
        resize_paper(widths[j]);
        GtkWidget *quote = paper_item("spread-quote"), *text = paper_item("spread-quote-text");
        int x = 0, y = 0;
        CHECK(quote && text && gtk_widget_translate_coordinates(text, quote, 0, 0, &x, &y));
        if (quote && text)
            CHECK(y == 20 && y + gtk_widget_get_allocated_height(text) <= gtk_widget_get_allocated_height(quote) - 20);
        CHECK(paper_metric("spread-quote-text", "reflow-lines") > 1);
        CHECK(paper_metric("spread-0", "reflow-lines") > 1);
        for (int n = 1; n <= 2; n++) {
            char id[] = "spread-0";
            id[7] += n;
            if (find(window, id)) CHECK(paper_metric(id, "reflow-lines") > 1);
        }
    }
}

static void check_wall(void) {
    tap("scene-wall");
    GtkWidget *scroll = paper_item("wall-scroll");
    if (!scroll) return;
    GtkAdjustment *position = g_object_get_data(G_OBJECT(scroll), "wall-adjustment");
    CHECK(GTK_IS_ADJUSTMENT(position) && gtk_adjustment_get_upper(position) > 65535);
    CHECK(find(window, "wall-0") && find(window, "wall-6") && !find(window, "wall-200"));
    GdkEventScroll wheel = {.type=GDK_SCROLL, .direction=GDK_SCROLL_SMOOTH, .delta_y=6000./44};
    gboolean handled = FALSE;
    g_signal_emit_by_name(scroll, "scroll-event", &wheel, &handled);
    CHECK(handled && gtk_adjustment_get_value(position) == 6000 && !find(window, "wall-0"));
    const int widths[] = {360, 600, 1000, 1001};
    for (unsigned k = 0; k < G_N_ELEMENTS(widths); ++k) {
        resize_paper(widths[k]);
        int seen = 0;
        for (int i = 0; i < ex_count(); ++i) {
            if (!ex_visible(i) || !g_str_has_prefix(ex_id(i), "wall-") || !strcmp(ex_id(i), "wall-scroll")) continue;
            GtkWidget *card = paper_item(ex_id(i));
            if (!card) continue;
            ++seen;
            CHECK(gtk_widget_get_allocated_width(card) == ex_width(i));
            CHECK(gtk_widget_get_allocated_height(card) == ex_height(i));
            int x = 0, y = 0;
            CHECK(gtk_widget_translate_coordinates(card, scroll, 0, 0, &x, &y));
            for (int j = 0; j < ex_style_count(i); ++j) {
                if (!strcmp(ex_style_key(i, j), "left")) CHECK(x == atoi(ex_style_value(i, j)));
                if (!strcmp(ex_style_key(i, j), "top")) CHECK(y + 6000 == atoi(ex_style_value(i, j)));
            }
        }
        CHECK(seen > 6 && seen < 80);
    }
    gtk_adjustment_set_value(position, gtk_adjustment_get_upper(position));
    CHECK(find(window, "wall-1199"));
    resize_paper(1160);
    CHECK(find(window, "wall-1199"));
    tap("scene-wall");
    CHECK(find(window, "wall-0") && gtk_adjustment_get_value(position) == 0);
}

static void check_reflow(bool dark) {
    tap("pause");
    resize_paper(1000);
    GtkWidget *ball = paper_item("ball-1"), *prose = paper_item("balls-prose");
    if (!ball || !prose) return;
    CHECK(pixel(ball, 55, 55) == (dark ? 0xe39a77 : 0xc2603f));
    tap("appearance");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(ball, 55, 55) == 0xe39a77);
    tap("appearance");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(ball, 55, 55) == 0xc2603f);
    GBytes *before = sample(prose);
    reflow_idle(90);
    CHECK(same_sample(prose, before));
    tap("pause");
    wait_for_draws(prose, 4);
    CHECK(!same_sample(prose, before));
    g_bytes_unref(before);
    tap("pause");
    tap("scene-dragon");
    prose = paper_item("dragon-prose");
    if (!prose) return;
    before = sample(prose);
    pan_sheet("manuscript", "dragon", 34, 90);
    CHECK(!same_sample(prose, before));
    g_bytes_unref(before);
    tap("scene-masonry");
    check_deck();
    tap("shuffle");
    check_deck();
    tap("scene-magazine");
    for (int col = 0; col < 3; col++) {
        char id[] = "mag-0";
        id[4] += col;
        CHECK(paper_metric(id, "reflow-lines") == 22);
    }
    pan_sheet("magazine-frame", "magazine-handle", -540, 0);
    GtkWidget *magazine = paper_item("magazine-page");
    CHECK(magazine && gtk_widget_get_allocated_width(magazine) == 380);
    CHECK(!find(window, "mag-1") && paper_metric("mag-0", "reflow-lines") > 22);
    tap("scene-ascii");
    GtkWidget *row = paper_item("row-15");
    if (!row) return;
    int widest = 0;
    for (int i = 0; i < 32; ++i) {
        char id[24];
        g_snprintf(id, sizeof id, "row-%d", i);
        int w = paper_metric(id, "reflow-width");
        widest = MAX(widest, w);
    }
    CHECK(widest >= 396 && widest <= 452);
    before = sample(row);
    tap("ascii-naive");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(!same_sample(row, before));
    tap("ascii-measured");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(same_sample(row, before));
    tap("pause");
    wait_for_draws(row, 3);
    CHECK(!same_sample(row, before));
    g_bytes_unref(before);
    tap("pause");
    check_wall();
    check_spread();
}
