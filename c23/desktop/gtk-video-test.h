// Use the actual local decoder and the same GTK controls as the app.
// Source changes still exercise cancellation and errors. The test build
// rejects remote choices before starting ffprobe.
static bool movie_label(GtkWidget *w, const char *label) {
    return w && GTK_IS_LABEL(w) && !strcmp(gtk_label_get_text(GTK_LABEL(w)), label);
}

static bool movie_wait(GtkWidget *w, const char *label) {
    bool expired = false;
    guint timeout = g_timeout_add_seconds(15, expire, &expired);
    while (!expired && !movie_label(w, label) && !find(window, "video-error"))
        g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(timeout);
    CHECK(movie_label(w, label));
    return movie_label(w, label);
}

static void movie_events(guint ms) {
    bool done = false;
    g_timeout_add(ms, expire, &done);
    while (!done) g_main_context_iteration(NULL, TRUE);
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static void check_video(void) {
    GtkWidget *app = find(window, "player-app"), *video = find(window, "video");
    GtkWidget *source = find(window, "source"), *progress = find(window, "progress");
    GtkWidget *fill = find(window, "progress-fill"), *note = find(window, "note");
    CHECK(app && GTK_IS_DRAWING_AREA(video) && GTK_IS_COMBO_BOX(source) && progress && fill && note);
    if (!app || !video || !source || !progress || !fill || !note) return;
    CHECK(pixel(app, 1, 1) == 0x121212);
    CHECK(!strcmp(atk_object_get_name(gtk_widget_get_accessible(video)), "An animated color study"));
    GtkWidget *elapsed = child_at(progress, 0), *left = child_at(progress, 2);
    GtkWidget *button = find(find(window, "toggle"), NULL);
    if (!movie_wait(elapsed, "0:01")) return;
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(movie_label(left, "-0:09") && movie_label(button, "Pause"));
    CHECK(gtk_widget_get_allocated_height(video) > 300 && gtk_widget_get_allocated_width(fill) > 20);
    CHECK(pixel(video, 10, 50) == 0);
    CHECK(pixel(video, gtk_widget_get_allocated_width(video) / 2, gtk_widget_get_allocated_height(video) / 2) != 0);
    GBytes *running = sample(video);
    wait_for_draws(video, 5);
    CHECK(!same_sample(video, running));
    g_bytes_unref(running);
    tap("toggle");
    CHECK(movie_label(button, "Play"));
    gtk_container_check_resize(GTK_CONTAINER(window));
    GBytes *paused = sample(video);
    movie_events(220);
    CHECK(same_sample(video, paused));
    edit("note", "Um café", TRUE);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "done"));
    tap("forward");
    CHECK(movie_label(elapsed, "0:10") && movie_label(left, "-0:00"));
    movie_events(240);
    CHECK(same_sample(video, paused));
    bool expired = false;
    guint timeout = g_timeout_add_seconds(15, expire, &expired);
    while (!expired && same_sample(video, paused)) movie_events(50);
    if (!expired) g_source_remove(timeout);
    CHECK(!expired && !find(window, "video-error"));
    g_bytes_unref(paused);
    // The last frame precedes EOF by 1/24 s. Check the bar after EOF.
    if (!movie_wait(elapsed, "0:10")) return;
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(gtk_widget_get_allocated_width(fill) >= gtk_widget_get_allocated_width(gtk_widget_get_parent(fill)) - 1);
    tap("back");
    CHECK(movie_label(elapsed, "0:00"));
    tap("rewind");
    tap("toggle");
    if (!movie_wait(elapsed, "0:01")) return;
    tap("toggle");
    gtk_window_resize(GTK_WINDOW(window), 500, 780);
    movie_events(300);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(find(window, "rewind"), app, 0, 0, &x, &y));
    CHECK(x == 20 && y >= 60);
    CHECK(gtk_widget_get_allocated_width(video) == 460);
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(note)), "Um café"));
    tap("fullscreen");
    movie_events(100);
    CHECK(!find(window, "note") && find(window, "video") == video);
    CHECK(gtk_widget_get_allocated_width(video) >= 500);
    key(window, GDK_KEY_Escape, 0);
    CHECK(find(window, "note") == note);
    for (int choice = 1; choice <= 2; ++choice) {
        gtk_combo_box_set_active(GTK_COMBO_BOX(source), choice);
        bool timed_out = false;
        guint timer = g_timeout_add_seconds(4, expire, &timed_out);
        while (!timed_out && !find(window, "video-error")) g_main_context_iteration(NULL, TRUE);
        if (!timed_out) g_source_remove(timer);
        CHECK(!timed_out);
        text("video-error", "Offline test.");
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(source), 0);
    CHECK(!find(window, "video-error"));
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(note)), "Um café"));
    CHECK(movie_wait(left, "-0:10"));
    tap("toggle");
    CHECK(movie_wait(elapsed, "0:01"));
    CHECK(movie_wait(elapsed, "0:09"));
    CHECK(movie_wait(elapsed, "0:00"));
    CHECK(movie_label(left, "-0:10"));
}
