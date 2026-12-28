// Send root-coordinate pointer sequences to the GTK wrappers, just as a
// window-system drag continues after the underlying row moves.
typedef struct {
    GtkWidget *target;
    double x, y;
} TestDrag;

static void drag_button(TestDrag d, GdkEventType type, double dx, double dy) {
    if (!d.target) return;
    GdkEventButton event = {.type=type, .button=GDK_BUTTON_PRIMARY, .time=1200, .x_root=d.x+dx, .y_root=d.y+dy};
    gboolean handled = FALSE;
    g_signal_emit_by_name(d.target, type == GDK_BUTTON_RELEASE ? "button-release-event" : "button-press-event",
                          &event, &handled);
    CHECK(handled);
}

static TestDrag begin_drag(const char *id) {
    GtkWidget *w = find(window, id);
    if (!w) {
        g_printerr("Missing gesture target %s\n", id);
        ++failures;
        return (TestDrag){0};
    }
    GtkWidget *frame = gtk_widget_get_parent(w);
    CHECK(GTK_IS_BUTTON(frame) || GTK_IS_EVENT_BOX(frame));
    int x = 0, y = 0, root_x = 0, root_y = 0;
    gdk_window_get_origin(gtk_widget_get_window(window), &root_x, &root_y);
    CHECK(gtk_widget_translate_coordinates(w, window, gtk_widget_get_allocated_width(w) / 2,
                                            gtk_widget_get_allocated_height(w) / 2, &x, &y));
    TestDrag d = {.target = frame, .x = root_x + x, .y = root_y + y};
    drag_button(d, GDK_BUTTON_PRESS, 0, 0);
    return d;
}

static void drag_move(TestDrag d, double x, double y) {
    if (!d.target) return;
    GdkEventMotion event = {.type=GDK_MOTION_NOTIFY, .time=1250, .state=GDK_BUTTON1_MASK, .x_root=d.x+x, .y_root=d.y+y};
    gboolean handled = FALSE;
    g_signal_emit_by_name(d.target, "motion-notify-event", &event, &handled);
    CHECK(handled);
}

static void drop_at(TestDrag d, double x, double y) {
    drag_move(d, x, y);
    drag_button(d, GDK_BUTTON_RELEASE, x, y);
    modern_idle(45);
}

static int card_axis(const char *id, bool vertical) {
    GtkWidget *w = find(window, id);
    int x = 0, y = 0;
    CHECK(w && gtk_widget_translate_coordinates(w, window, 0, 0, &x, &y));
    return vertical ? y : x;
}

static void check_card_gestures(void) {
    GtkWidget *card = find(window, "swipe-card");
    CHECK(card && gtk_widget_get_allocated_width(card) >= 550);
    int start = card_axis("swipe-card", false);
    TestDrag d = begin_drag("swipe-card");
    drag_move(d, 160, 0);
    modern_idle(60);
    CHECK(card_axis("swipe-card", false) - start == 83);
    drag_button(d, GDK_BUTTON_RELEASE, 160, 0);
    text("swipe-subtitle", "Swipes: 1 (right)");
    modern_idle(45);
    CHECK(card_axis("swipe-card", false) == start);
    // GTK restores the card as soon as the pointer is released. The knee
    // triggers the action even when the drag stops short of the target.
    drop_at(begin_drag("swipe-card"), -63, 0);
    text("swipe-subtitle", "Swipes: 1 (right)");
    drop_at(begin_drag("swipe-card"), -80, 0);
    CHECK(card_axis("swipe-card", false) == start);
    text("swipe-subtitle", "Swipes: 2 (left)");
    drop_at(begin_drag("swipe-row-Row B"), 160, 0);
    CHECK(find(window, "swipe-row-Row B"));
    drop_at(begin_drag("swipe-row-Row B"), -55, 0);
    CHECK(find(window, "swipe-row-Row B"));
    drop_at(begin_drag("swipe-row-Row B"), -60, 0);
    CHECK(!find(window, "swipe-row-Row B"));
    CHECK(find(window, "swipe-row-Row A") && find(window, "swipe-row-Row C"));

    drop_at(begin_drag("hold-drag-card"), 80, 0);
    text("hold-subtitle", "Holds: 0 · Drops: 0");
    d = begin_drag("hold-drag-card");
    modern_idle(390);
    text("hold-subtitle", "Holds: 1 · Drops: 0");
    drop_at(d, 98, 0);
    text("hold-subtitle", "Holds: 1 · Drops: 1");

    d = begin_drag("height-drawer");
    drag_move(d, 0, -36);
    modern_idle(55);
    GtkWidget *drawer = find(window, "height-drawer");
    CHECK(drawer && gtk_widget_get_allocated_height(drawer) == 100);
    text("drawer-subtitle", "Drawer: 64px");
    drop_at(d, 0, -68);
    text("drawer-subtitle", "Drawer: 124px");
    CHECK(drawer && gtk_widget_get_allocated_height(drawer) == 124);
    tap("toggle-drawer");
    modern_idle(55);
    CHECK(drawer && gtk_widget_get_allocated_height(drawer) == 64);

    int top = card_axis("detent-sheet", true);
    drop_at(begin_drag("detent-sheet"), 0, -103);
    text("detent-subtitle", "Detent: -110px");
    CHECK(card_axis("detent-sheet", true) == top - 110);
    d = begin_drag("detent-sheet");
    drag_move(d, 0, -144);
    modern_idle(50);
    GtkWidget *sheet = find(window, "sheet-scroll");
    CHECK(sheet);
    if (sheet) {
        GtkWidget *view = gtk_widget_get_ancestor(sheet, GTK_TYPE_SCROLLED_WINDOW);
        GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(view));
        CHECK(gtk_adjustment_get_value(a) > 0);
        drag_move(d, 0, -100);
        CHECK(gtk_adjustment_get_value(a) == 0);
    }
    drop_at(d, 0, -110);
    text("detent-subtitle", "Detent: -220px");
    tap("close-sheet");
    modern_idle(50);
    CHECK(card_axis("detent-sheet", true) == top);

    int x = card_axis("photo-card", false);
    drop_at(begin_drag("photo-card"), 86, 12);
    text("photo-subtitle", "Photo commits: 1");
    CHECK(card_axis("photo-card", false) == x + 86);
    d = begin_drag("photo-card");
    drag_button(d, GDK_2BUTTON_PRESS, 0, 0);
    modern_idle(50);
    CHECK(card_axis("photo-card", false) == x);
    GtkGesture *zoom = d.target ? g_object_get_data(G_OBJECT(d.target), "zoom") : NULL;
    CHECK(zoom);
    if (zoom) {
        g_signal_emit_by_name(zoom, "begin", NULL);
        g_signal_emit_by_name(zoom, "scale-changed", 1.5);
        g_signal_emit_by_name(zoom, "end", NULL);
        modern_idle(60);
        text("photo-subtitle", "Photo commits: 2");
        CHECK(gtk_widget_get_allocated_height(find(window, "photo-card")) == 96);
        tap("reset-photo");
    }
}

static GtkWidget *grip_button(const char *id) {
    GtkWidget *w = find(window, id);
    GtkWidget *button = w ? gtk_widget_get_parent(w) : NULL;
    CHECK(GTK_IS_BUTTON(button));
    return GTK_IS_BUTTON(button) ? button : NULL;
}

static void move_action(const char *id, const char *name) {
    GtkWidget *button = grip_button(id);
    if (!button) return;
    gtk_button_clicked(GTK_BUTTON(button));
    GtkWidget *menu = g_object_get_data(G_OBJECT(button), "grip-popover");
    GtkWidget *label = menu ? named_widget(menu, name) : NULL;
    CHECK(label);
    if (label) gtk_button_clicked(GTK_BUTTON(gtk_widget_get_ancestor(label, GTK_TYPE_BUTTON)));
    modern_idle(60);
}

static void check_reorder(void) {
    tap("tab-reorder");
    modern_idle(80);
    text("reorder-status", "Drops: 0 · none");
    GtkWidget *button = grip_button("single-grip-t1");
    if (!button) return;
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(button)), "Reorder t1"));
    int first = card_axis("single-grip-t1", true);
    TestDrag d = begin_drag("single-grip-t1");
    drag_move(d, 0, 50);
    modern_idle(55);
    CHECK(card_axis("single-grip-t2", true) == first);
    drag_button(d, GDK_BUTTON_RELEASE, 0, 50);
    text("reorder-status", "Drops: 1 · t1->t3");
    text("single-summary", "1. Single List (t2, t1, t3, t4)");
    modern_idle(50);
    drop_at(begin_drag("board-grip-c1"), 405, 0);
    text("reorder-status", "Drops: 2 · c1:col-todo->col-done@end");
    text("board-summary", "2. Group Board (Todo: c2,c3 | Done: c1)");

    tap("reset-reorder");
    modern_idle(50);
    button = grip_button("single-grip-t1");
    if (!button) return;
    key(button, GDK_KEY_space, 0);
    key(button, GDK_KEY_Down, 0);
    key(button, GDK_KEY_Escape, 0);
    text("reorder-status", "Drops: 0 · none");
    key(button, GDK_KEY_space, 0);
    key(button, GDK_KEY_Down, 0);
    key(button, GDK_KEY_Return, 0);
    text("reorder-status", "Drops: 1 · t1->t3");
    button = grip_button("board-grip-c1");
    if (!button) return;
    key(button, GDK_KEY_space, 0);
    key(button, GDK_KEY_Right, 0);
    key(button, GDK_KEY_Return, 0);
    text("reorder-status", "Drops: 2 · c1:col-todo->col-done@end");

    tap("reset-reorder");
    modern_idle(60);
    move_action("single-grip-t1", "Move down");
    text("reorder-status", "Drops: 1 · t1->t3");
    move_action("board-grip-c1", "Move to col-done");
    text("reorder-status", "Drops: 2 · c1:col-todo->col-done@end");

    tap("reset-reorder");
    modern_idle(60);
    d = begin_drag("single-grip-t1");
    drag_move(d, 0, 176);
    // Each autoscroll tick advances 14 px. Wait for the actual end
    // before releasing, even when rendering delays the 24 ms timer.
    GtkWidget *scroll = d.target ? gtk_widget_get_ancestor(d.target, GTK_TYPE_SCROLLED_WINDOW) : NULL;
    CHECK(scroll);
    if (scroll) {
        GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
        gint64 deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (gtk_adjustment_get_value(a) + gtk_adjustment_get_page_size(a) < gtk_adjustment_get_upper(a) &&
               g_get_monotonic_time() < deadline) modern_idle(25);
        CHECK(gtk_adjustment_get_value(a) + gtk_adjustment_get_page_size(a) >= gtk_adjustment_get_upper(a));
    }
    drag_button(d, GDK_BUTTON_RELEASE, 0, 176);
    text("reorder-status", "Drops: 1 · t1->end");
    tap("tab-gestures");
    text("hold-subtitle", "Holds: 1 · Drops: 1");
}

static void check_gestures(void) {
    gtk_window_resize(GTK_WINDOW(window), 800, 800);
    modern_idle(100);
    check_card_gestures();
    check_reorder();
}
