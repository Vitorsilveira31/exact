extern guint active_timeout(int i);
extern void train_test_minute(void);

static void check_caltrain(void) {
    modern_idle(180);
    CHECK(find(window, "caltrain-main") && find(window, "home-screen"));
    text("station-name", "Mountain View");
    text("countdown-mv-north-131", "28");
    for (int j = 0; j < 100 && !active_timeout(2); ++j) modern_idle(20);
    CHECK(ex_timer_count() == 3 && active_timeout(2));
    train_test_minute();
    text("countdown-mv-north-131", "27");
    modern_idle(80);
    GtkWidget *line = find(window, "line-map");
    CHECK(line && gtk_widget_get_allocated_height(line) == 240);
    int mid = line ? gtk_widget_get_allocated_width(line) / 2 : 0;
    CHECK(line && pixel(line, mid, 85) == 0xbfbfbf);
    CHECK(line && pixel(line, mid - 18, 190) == 0x2980e6);
    GtkWidget *sky = find(window, "sky");
    CHECK(sky && find(window, "logo"));
    tap("material-ink");
    modern_idle(80);
    tap("material-crt");
    modern_idle(80);
    CHECK(line && pixel(line, 50, 50) == 0x031815);
    tap("material-glass");
    tap("scheme-dark");
    modern_idle(100);
    tap("sky-toggle");
    modern_idle(120);
    CHECK(!find(window, "sky") && find(window, "line-map"));
    text("station-name", "Mountain View");
    tap("sky-toggle");
    tap("scheme-light");
    tap("deck-toggle");
    // Refresh the departures before the newly visible deck is allocated.
    train_test_minute();
    GtkWidget *one = find(window, "card-mv-north-131");
    GtkWidget *two = find(window, "card-mv-north-207");
    GtkWidget *deck = find(window, "deck");
    CHECK(deck && one && two && !find(window, "board-north"));
    if (deck && one && two) {
        // Under load the first frame can arrive after the old fixed wait.
        // Check the projected card positions as soon as both are allocated.
        bool arranged = false;
        for (int n = 0; n < 100 && !arranged; ++n) {
            int x, y1, y2;
            modern_idle(25);
            arranged = gtk_widget_translate_coordinates(one, deck, 0, 0, &x, &y1)
                && gtk_widget_translate_coordinates(two, deck, 0, 0, &x, &y2)
                && y1 > y2 && y2 > 0;
        }
        CHECK(arranged);
        tap("card-mv-north-207");
        for (int n = 0; n < 100 && gtk_widget_get_opacity(one) > .87; ++n) modern_idle(20);
        CHECK(gtk_widget_get_opacity(one) < .9 && gtk_widget_get_opacity(two) > .99);
    }
    tap("deck-toggle");
    tap("open-deck");
    modern_idle(100);
    CHECK(find(window, "deck-screen"));
    tap("deck-card");
    text("deck-message", "deck-tapped");
    tap("deck-back");
    tap("change-station");
    modern_idle(150);
    CHECK(find(window, "stations-screen"));
    GtkWidget *search = find(window, "station-search");
    CHECK(GTK_IS_ENTRY(search));
    if (search) {
        gtk_widget_grab_focus(search);
        GdkEventFocus event = {.type = GDK_FOCUS_CHANGE, .in = TRUE};
        gboolean handled = FALSE;
        g_signal_emit_by_name(search, "focus-in-event", &event, &handled);
        CHECK(find(window, "search-hint"));
        key(search, GDK_KEY_P, GDK_SHIFT_MASK);
        CHECK(named_widget(window, "last key P"));
    }
    edit("station-search", "Palo", FALSE);
    modern_idle(120);
    CHECK(find(window, "station-paloalto") && !find(window, "station-mv"));
    GtkWidget *palo = find(window, "station-paloalto");
    if (palo) {
        gboolean handled = FALSE;
        GdkEventCrossing crossing = {.type = GDK_ENTER_NOTIFY};
        g_signal_emit_by_name(palo, "enter-notify-event", &crossing, &handled);
        CHECK(find(window, "station-hot-paloalto"));
        crossing.type = GDK_LEAVE_NOTIFY;
        g_signal_emit_by_name(palo, "leave-notify-event", &crossing, &handled);
        CHECK(!find(window, "station-hot-paloalto"));
    }
    tap("station-paloalto");
    text("station-name", "Palo Alto");
    CHECK(find(window, "home-screen"));
    tap("change-station");
    CHECK(find(window, "station-mv"));
    tap("stations-back");
}
