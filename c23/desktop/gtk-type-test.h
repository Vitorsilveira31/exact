// Drive real GTK events on the original poster. Check the font that
// Pango selected as well as the changing artwork and accessibility text.
static void pointer_event(GtkWidget *w, GdkEventType type, double x, double y) {
    GdkEvent event = {0};
    event.type = type;
    event.any.window = gtk_widget_get_window(w);
    if (type == GDK_MOTION_NOTIFY) {
        event.motion.x = x;
        event.motion.y = y;
    } else if (type == GDK_BUTTON_PRESS || type == GDK_BUTTON_RELEASE) {
        event.button.x = x;
        event.button.y = y;
        event.button.button = 1;
    }
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "event", &event, &handled);
    CHECK(handled);
}

static void poster_resize(int width, int height) {
    bool expired = false;
    guint timeout = g_timeout_add_seconds(5, expire, &expired);
    gtk_window_resize(GTK_WINDOW(window), width, height);
    while (!expired && (gtk_widget_get_allocated_width(window) != width ||
                        gtk_widget_get_allocated_height(window) != height))
        g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(timeout);
    CHECK(!expired);
}

static const char *poster_style(const char *id, const char *name) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id))
            for (int j = 0; j < ex_style_count(i); ++j)
                if (!strcmp(ex_style_key(i, j), name)) return ex_style_value(i, j);
    return "";
}

static void check_type(void) {
    GtkWidget *pad = find(window, "pad"), *poster = find(window, "poster");
    CHECK(pad && poster);
    if (!pad || !poster) return;
    PangoFontDescription *font = pango_font_description_from_string("Roboto Flex 42");
    PangoFont *face = pango_context_load_font(gtk_widget_get_pango_context(poster), font);
    CHECK(face);
    if (face) {
        PangoFontDescription *resolved = pango_font_describe(face);
        CHECK(!strcmp(pango_font_description_get_family(resolved), "Roboto Flex"));
        pango_font_description_free(resolved);
        g_object_unref(face);
    }
    pango_font_description_free(font);
    GtkSettings *settings = gtk_widget_get_settings(window);
    g_object_set(settings, "gtk-enable-animations", FALSE, NULL);
    CHECK(!strcmp(poster_style("row-0", "animation"), "none"));
    CHECK(pixel(poster, 1, 1) == 0xf2f1f3);
    GBytes *before = sample(poster);
    CHECK(same_sample(poster, before));
    CHECK(gtk_widget_get_allocated_width(pad) == 164 && gtk_widget_get_allocated_height(pad) == 140);
    AtkObject *a = gtk_widget_get_accessible(pad);
    CHECK(atk_object_get_role(a) == ATK_ROLE_SLIDER);
    CHECK(!strcmp(atk_object_get_name(a), "Font width and weight"));
    CHECK(!strcmp(atk_object_get_description(a), "Width 100%, weight 918"));
    pointer_event(pad, GDK_BUTTON_PRESS, 24, 24);
    CHECK(!strcmp(atk_object_get_description(a), "Width 50%, weight 1000"));
    CHECK(!same_sample(poster, before));
    g_bytes_unref(before);
    CHECK(pixel(pad, 24, 24) == 0x2002f5);
    pointer_event(pad, GDK_MOTION_NOTIFY, 161, 151);
    CHECK(!strcmp(atk_object_get_description(a), "Width 150%, weight 100"));
    CHECK(!strcmp(poster_style("handle", "translate"), "116px 92px"));
    pointer_event(pad, GDK_GRAB_BROKEN, 0, 0);
    key(pad, GDK_KEY_Home, 0);
    key(pad, GDK_KEY_Left, GDK_SHIFT_MASK);
    CHECK(!strcmp(atk_object_get_description(a), "Width 90%, weight 944"));
    pointer_event(poster, GDK_BUTTON_PRESS, 70, 40);
    CHECK(!strcmp(atk_object_get_description(a), "Width 90%, weight 1000"));
    CHECK(!strcmp(poster_style("row-0", "font-variation-settings"), "'slnt' -10"));
    pointer_event(poster, GDK_BUTTON_RELEASE, 70, 40);
    CHECK(!strcmp(atk_object_get_description(a), "Width 90%, weight 944"));
    poster_resize(1024, 768);
    CHECK(!strcmp(poster_style("root", "padding"), "24px"));
    CHECK(!*poster_style("row-12", "animation"));
    poster_resize(390, 844);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(pad, window, 0, 0, &x, &y));
    CHECK(x == 390 - ex_padding(0) - 16 - 164 && y == 844 - ex_padding(0) - 16 - 140);
    g_object_set(settings, "gtk-enable-animations", TRUE, NULL);
    CHECK(strstr(poster_style("row-12", "animation"), "slide 40s linear"));
    CHECK(strstr(poster_style("row-1", "animation"), "reverse"));
    before = sample(poster);
    wait_for_draws(poster, 4);
    CHECK(!same_sample(poster, before));
    g_bytes_unref(before);
}
