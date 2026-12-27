extern GtkWidget *badge_editor(void);
extern GtkWidget *badge_image(void);
extern GtkWidget *badge_slider(void);

static void crop_click(const char *action) {
    GtkWidget *w = badge_editor();
    if (!w) { CHECK(w); return; }
    GtkWidget *label = named_widget(gtk_window_get_titlebar(GTK_WINDOW(w)), action);
    if (!label) label = named_widget(w, action);
    CHECK(label);
    if (label) gtk_button_clicked(GTK_BUTTON(gtk_widget_get_ancestor(label, GTK_TYPE_BUTTON)));
    modern_idle(60);
}

static void check_badge(void) {
    GtkWidget *title = named_widget(window, "Badge");
    CHECK(named_widget(window, "Original") && title);
    if (!title) return;
    GtkWidget *body = gtk_widget_get_parent(gtk_widget_get_parent(title));
    GtkWidget *image = child_at(body, 1);
    CHECK(GTK_IS_DRAWING_AREA(image));
    if (!GTK_IS_DRAWING_AREA(image)) return;
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(image)), "Badge preview"));
    int width = gtk_widget_get_allocated_width(image), height = gtk_widget_get_allocated_height(image);
    int side = MIN(width, height);
    int x = (width - side) / 2 + side / 10, y = (height - side) / 2 + side / 10;
    CHECK(side >= 64 && pixel(image, x, y) == 0xfcd55a);
    GBytes *original = sample(image);
    tap("edit");
    modern_idle(80);
    CHECK(badge_editor() && gtk_window_get_modal(GTK_WINDOW(badge_editor())));
    crop_click("Cancel");
    CHECK(!badge_editor() && named_widget(window, "Cancelled. Your badge is unchanged."));
    CHECK(!find(window, "reset") && same_sample(image, original));
    tap("edit");
    modern_idle(60);
    GtkWidget *area = badge_image();
    CHECK(area);
    if (!area) { g_bytes_unref(original); return; }
    GtkGesture *pinch = g_object_get_data(G_OBJECT(area), "pinch");
    g_signal_emit_by_name(pinch, "begin", NULL);
    g_signal_emit_by_name(pinch, "scale-changed", 2.);
    CHECK(named_widget(badge_editor(), "480 px"));
    GtkGesture *drag = g_object_get_data(G_OBJECT(area), "drag");
    g_signal_emit_by_name(drag, "drag-begin", 0., 0.);
    g_signal_emit_by_name(drag, "drag-update", 8., 24.);
    crop_click("Rotate");
    key(area, GDK_KEY_Right, 0);
    crop_click("Done");
    CHECK(!badge_editor() && named_widget(window, "480 × 480 px"));
    CHECK(find(window, "reset") && named_widget(window, "Edit again"));
    CHECK(pixel(image, x, y) != 0xfcd55a && !same_sample(image, original));
    GBytes *crop = sample(image);
    tap("edit");
    modern_idle(60);
    CHECK(gtk_range_get_value(GTK_RANGE(badge_slider())) == 1.);
    gtk_range_set_value(GTK_RANGE(badge_slider()), 4.);
    CHECK(named_widget(badge_editor(), "240 px"));
    GdkEventKey escape = {.type=GDK_KEY_PRESS, .keyval=GDK_KEY_Escape};
    gboolean handled = FALSE;
    g_signal_emit_by_name(badge_editor(), "key-press-event", &escape, &handled);
    CHECK(handled);
    modern_idle(60);
    CHECK(!badge_editor() && named_widget(window, "Cancelled. Your badge is unchanged."));
    CHECK(named_widget(window, "480 × 480 px") && same_sample(image, crop));
    tap("reset");
    modern_idle(60);
    CHECK(named_widget(window, "Original") && same_sample(image, original));
    g_bytes_unref(original);
    g_bytes_unref(crop);
}
