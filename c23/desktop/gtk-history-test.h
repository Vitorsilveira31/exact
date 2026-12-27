GtkWidget *history_port(int *retained, int *mounted);

static GtkWidget *wait_message(const char *id) {
    bool expired = false;
    guint deadline = g_timeout_add_seconds(6, expire, &expired);
    GtkWidget *item;
    while (!(item = find(window, id)) && !expired)
        g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(deadline);
    if (!item) {
        g_printerr("Expected visible message widget %s\n", id);
        ++failures;
    }
    return item;
}

static void check_history(void) {
    text("page-range", "1–100 of 100");
    if (!wait_message("message-m-000000")) return;
    int retained, mounted;
    GtkWidget *manual = history_port(&retained, &mounted);
    CHECK(GTK_IS_LAYOUT(manual) && retained == 100 && mounted > 0);
    tap("history-1000");
    tap("earlier");
    text("page-range", "801–900 of 1000");
    tap("later");
    text("page-range", "901–1000 of 1000");
    key(manual, GDK_KEY_End, 0);
    CHECK(find(window, "message-m-000999") && !find(window, "reply-m-000999"));

    tap("toggle-bounded");
    tap("batch-32");
    tap("step");
    text("window-range", "800–999 · resident window, not whole history");
    if (!wait_message("reply-m-000999")) return;
    GtkWidget *port = history_port(&retained, &mounted);
    CHECK(port != manual && mounted > 0 && mounted < 24 && mounted == retained);
    tap("reply-m-000999");
    text("reply-target", "Replying to m-000999");
    tap("cancel-reply");
    GtkWidget *hit = find(window, "reply-hit-m-000999");
    CHECK(hit);
    if (!hit) return;
    GtkGesture *drag = g_object_get_data(G_OBJECT(hit), "swipe");
    GtkGesture *hold = g_object_get_data(G_OBJECT(hit), "hold");
    CHECK(GTK_IS_GESTURE_DRAG(drag) && GTK_IS_GESTURE_LONG_PRESS(hold));
    g_signal_emit_by_name(drag, "drag-update", 68., 3.);
    CHECK(gtk_widget_get_margin_start(hit) == 68);
    g_signal_emit_by_name(drag, "drag-end", 68., 3.);
    text("reply-target", "Replying to m-000999");
    tap("cancel-reply");
    g_signal_emit_by_name(hold, "pressed", 1., 1.);
    text("reply-target", "Replying to m-000999");
    key(port, GDK_KEY_Home, 0);
    text("window-range", "700–899 · resident window, not whole history");
    key(port, GDK_KEY_End, 0);
    text("window-range", "799–998 · resident window, not whole history");
    edit("stress-input", "Oi 🎉", TRUE);
    text("stress-echo", "");
    key(port, GDK_KEY_End, 0);
    CHECK(find(window, "message-local-echo"));

    tap("reset");
    tap("history-10000");
    tap("toggle-windowed");
    key(port, GDK_KEY_End, 0);
    CHECK(find(window, "reply-m-009999"));
    tap("start");
    GtkLabel *stats = GTK_LABEL(find(window, "stats"));
    bool expired = false;
    guint deadline = g_timeout_add_seconds(6, expire, &expired);
    while (!expired && strstr(gtk_label_get_text(stats), "revision 0/120"))
        g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(deadline);
    CHECK(!expired);
    tap("pause");
    CHECK(find(window, "reply-m-009999"));

    tap("history-100000");
    CHECK(find(window, "reply-m-099999"));
    tap("toggle-eager");
    CHECK(history_port(&retained, &mounted) == manual);
    CHECK(retained == 100000 && mounted > 0 && mounted < 24);
    key(manual, GDK_KEY_End, 0);
    CHECK(find(window, "message-m-099999"));
    tap("reset");
    char draft[1025] = {0};
    for (int j = 0; j < 512; ++j) strcat(draft, "é");
    edit("stress-input", draft, FALSE);
    text("stress-echo", draft);
    int caret = 512;
    gtk_editable_insert_text(GTK_EDITABLE(find(window, "stress-input")), "a", 1, &caret);
    CHECK(find(window, "draft-error"));
    text("stress-echo", draft);
}
