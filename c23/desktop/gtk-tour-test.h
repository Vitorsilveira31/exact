static void tour_screen(const char *path, const char *id) {
    CHECK(!strcmp(ex_location(), path));
    CHECK(find(window, id));
}

static void tour_entry(const char *id, const char *value) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_ENTRY(w) && !strcmp(gtk_entry_get_text(GTK_ENTRY(w)), value));
}

static void check_tour(void) {
    tour_screen("/", "lock-screen");
    GtkWidget *clock = find(window, "lock-clock");
    CHECK(gtk_widget_get_allocated_width(window) == 402);
    CHECK(ex_face_count() == 7 && GTK_IS_BUTTON(clock));
    CHECK(gtk_widget_get_allocated_height(clock) >= 155);
    tap("notification-nico");
    tour_screen("/messages/nico", "thread-screen");
    tap("thread-back");
    tour_screen("/", "lock-screen");
    tap("lock-unlock");
    tour_screen("/home", "home-screen");
    tap("app-typetour");
    tour_screen("/settings/display", "display-screen");
    tap("back-settings");
    tour_screen("/settings", "settings-screen");
    GtkSwitch *air = GTK_SWITCH(find(window, "toggle-airplane"));
    GtkSwitch *bt = GTK_SWITCH(find(window, "toggle-bluetooth"));
    CHECK(!gtk_switch_get_active(air) && gtk_switch_get_active(bt));
    gtk_switch_set_active(air, TRUE);
    gtk_switch_set_active(bt, FALSE);
    edit("date", "2026-08-18", TRUE);
    edit("date", "2026-02-29", TRUE);
    tour_entry("date", "2026-08-18");
    edit("time", "16:00", TRUE);
    edit("alarm", "2026-08-19T06:20", TRUE);
    tap("row-display");
    GtkWidget *slider = find(window, "text-size");
    CHECK(GTK_IS_SCALE(slider));
    gtk_widget_grab_focus(slider);
    key(slider, GDK_KEY_Right, 0);
    CHECK(gtk_range_get_value(GTK_RANGE(slider)) == 1.01);
    key(slider, GDK_KEY_Left, 0);
    key(slider, GDK_KEY_Left, 0);
    CHECK(gtk_range_get_value(GTK_RANGE(slider)) == .99);
    gtk_range_set_value(GTK_RANGE(slider), 1.25);
    GtkComboBox *combo = GTK_COMBO_BOX(find(window, "appearance"));
    CHECK(gtk_combo_box_set_active_id(combo, "dark"));
    CHECK(ex_dark(0, 0));
    tap("specimen-later");
    tour_screen("/settings", "settings-screen");
    tour_entry("time", "16:00");
    tour_entry("alarm", "2026-08-19T06:20");
    CHECK(gtk_switch_get_active(air) && !gtk_switch_get_active(bt));
    tap("row-display");
    CHECK(gtk_range_get_value(GTK_RANGE(slider)) == 1.25);
    CHECK(gtk_combo_box_set_active_id(combo, "light"));
    CHECK(!ex_dark(0, 1));
    tap("specimen-install");
    tour_screen("/settings", "settings-screen");
    tap("home-bar");
    tap("dock-messages");
    const char *threads[] = {"nico", "crew", "mom", "james", "builds", "ortega"};
    for (int i = 0; i < 6; ++i) {
        char id[48], path[48];
        g_snprintf(id, sizeof id, "conversation-%s", threads[i]);
        g_snprintf(path, sizeof path, "/messages/%s", threads[i]);
        tap(id);
        tour_screen(path, "thread-screen");
        edit("composer", "Olá", FALSE);
        CHECK(find(window, "send"));
        if (i % 2) tap("send");
        else g_signal_emit_by_name(find(window, "composer"), "activate");
        tour_entry("composer", "");
        CHECK(!find(window, "send"));
        tap("thread-back");
        tour_screen("/messages", "messages-list");
    }
    tap("home-bar");
    tap("dock-settings");
    tap("row-app-lock");
    tour_screen("/", "lock-screen");
    tap("lock-clock");
    tap("home-lock");
    tour_screen("/", "lock-screen");
}
