double portal_position(GtkWidget *w, guint *generation);

static double await_player(GtkWidget *w, guint *generation) {
    bool expired = false;
    guint deadline = g_timeout_add_seconds(20, expire, &expired);
    while (!expired && portal_position(w, generation) <= 0) g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(deadline);
    CHECK(!expired);
    return portal_position(w, generation);
}

static void shared_counter(const char *id, const char *want) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_BUTTON(w));
    if (w) CHECK(movie_label(find(w, NULL), want));
}

static void check_portal(bool flight) {
    const char *source = flight ? "flight-card" : "card-player";
    const char *destination = flight ? "flight-detail" : "detail-player";
    const char *id = flight ? "flier-video" : "player-video";
    const char *count = flight ? "flier-count" : "player-count";
    const char *remove = flight ? "flight-remove" : "player-remove";
    tap(flight ? "tab-flight" : "tab-player");
    GtkWidget *view = find(window, id);
    CHECK(GTK_IS_DRAWING_AREA(view) && ancestor(view, source));
    if (!view) return;
    guint generation = 0, after = 0;
    double before = await_player(view, &generation);
    movie_events(40);
    CHECK(gtk_widget_get_allocated_height(find(window, source)) == 148);
    tap(count);
    tap(flight ? "flight-open" : "player-open");
    bool stalled = false;
    guint timer = g_timeout_add_seconds(6, expire, &stalled);
    while (!stalled && portal_position(view, &after) == before) g_main_context_iteration(NULL, TRUE);
    if (!stalled) g_source_remove(timer);
    CHECK(!stalled);
    movie_events(40);
    CHECK(find(window, id) == view && ancestor(view, destination));
    CHECK(gtk_widget_get_allocated_height(find(window, destination)) == 320);
    CHECK(portal_position(view, &after) != before && generation == after);
    shared_counter(count, "Count 1");
    tap(flight ? "flight-back" : "watch-back");
    CHECK(find(window, id) == view && ancestor(view, source));
    shared_counter(count, "Count 1");
    tap(remove);
    CHECK(!find(window, count) && !find(window, id));
    tap(remove);
    shared_counter(count, "Count 0");
}

static void check_shared(void) {
    GtkWidget *thumb = find(window, "thumb-p1");
    CHECK(GTK_IS_DRAWING_AREA(thumb) && gtk_widget_get_allocated_height(thumb) == 140);
    CHECK(!find(window, "player") && !find(window, "flier"));
    tap("open-p1");
    movie_events(80);
    GtkWidget *large = find(window, "large");
    CHECK(GTK_IS_DRAWING_AREA(large) && !find(window, "tab-grid"));
    if (!large) return;
    GBytes *first = sample(large);
    tap("ahead-n");
    movie_events(60);
    CHECK(!same_sample(large, first));
    g_bytes_unref(first);
    tap("prev");
    tap("ahead-n");
    tap("ahead-n");
    tap("ahead-n");
    tap("close");
    GtkWidget *last = find(window, "thumb-p12");
    bool expired = false;
    guint timeout = g_timeout_add_seconds(5, expire, &expired);
    int y;
    while (!expired && !(last && gtk_widget_translate_coordinates(last, window, 0, 0, NULL, &y) &&
                         y >= 0 && y + gtk_widget_get_allocated_height(last) <= gtk_widget_get_allocated_height(window)))
        g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(timeout);
    CHECK(!expired);
    tap("tab-list");
    movie_events(100);
    GtkWidget *list = find(window, "long");
    CHECK(GTK_IS_LAYOUT(list) && mounted_records(list) > 0 && mounted_records(list) < 32);
    if (!list) return;
    key(list, GDK_KEY_End, 0);
    CHECK(find(window, "rowthumb-p200") && !find(window, "rowthumb-p1"));
    tap("row-p200");
    tap("back-n");
    tap("close");
    CHECK(find(window, "row-p175") && !find(window, "row-p200"));
    tap("row-p175");
    tap("ahead-n");
    tap("close");
    CHECK(find(window, "row-p200"));
    tap("tab-cards");
    tap("card-c2");
    CHECK(find(window, "card-detail"));
    tap("close-card");
    tap("tab-tasks");
    GtkWidget *todo = find(window, "task-t2");
    tap("task-t2");
    GtkWidget *done = find(window, "task-t2");
    CHECK(done && done != todo);
    if (done) CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(done)), "Undo Charge batteries"));
    tap("task-t2");
    CHECK(find(window, "task-t2") == todo);
    tap("tab-zoom");
    tap("zoom-open-p6");
    CHECK(find(window, "zoom-large") && !strcmp(ex_location(), "/photo/p6"));
    tap("zoom-close");
    tap("tab-routes");
    tap("go-camera");
    CHECK(find(window, "camera"));
    tap("camera-close");
    tap("go-detail");
    tap("go-scanner");
    CHECK(find(window, "scanner"));
    tap("route-back");
    CHECK(find(window, "detail"));
    tap("route-back");
    tap("go-plain");
    CHECK(find(window, "plain"));
    key(window, GDK_KEY_Left, GDK_MOD1_MASK);
    check_portal(false);
    check_portal(true);
    tap("tab-player");
    shared_counter("player-count", "Count 0");
    CHECK(!find(window, "flier"));
}
