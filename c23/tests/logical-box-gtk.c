// LLP 1261.001. Compare allocations after a direction change against
// engine/core-engine/tests/layout_env_1245/inline_sides.rs.
#include <gtk/gtk.h>
#include <string.h>

static GtkWidget *find(GtkWidget *w, const char *name) {
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), name)) return w;
    if (GTK_IS_LABEL(w) && !strcmp(gtk_label_get_text(GTK_LABEL(w)), name)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, name);
    g_list_free(children);
    return found;
}

static void painted(GdkFrameClock *clock, gboolean *done) {
    (void)clock;
    *done = TRUE;
}

static void settle(GtkWidget *window) {
    // GTK publishes CSS before allocating new child rectangles. Wait for
    // the layout pass that follows the press before measuring the widgets.
    GdkFrameClock *clock = gtk_widget_get_frame_clock(window);
    gboolean done = FALSE;
    gulong listener = g_signal_connect(clock, "after-paint", G_CALLBACK(painted), &done);
    gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);
    gint64 limit = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
    while (!done && g_get_monotonic_time() < limit) {
        g_main_context_iteration(NULL, FALSE);
        if (!done) g_usleep(1000);
    }
    g_signal_handler_disconnect(clock, listener);
    g_assert_true(done);
}

static void edges(GtkWidget *w, int left, int right, int block, int ml, int mr, int mb) {
    g_assert_true(GTK_IS_BOX(w));
    GtkStyleContext *style = gtk_widget_get_style_context(w);
    GtkStateFlags state = gtk_style_context_get_state(style);
    GtkBorder padding, margin;
    gtk_style_context_get_padding(style, state, &padding);
    gtk_style_context_get_margin(style, state, &margin);
    g_assert_cmpint(padding.left, ==, left);
    g_assert_cmpint(padding.right, ==, right);
    g_assert_cmpint(padding.top, ==, block);
    g_assert_cmpint(padding.bottom, ==, block);
    g_assert_cmpint(margin.left, ==, ml);
    g_assert_cmpint(margin.right, ==, mr);
    g_assert_cmpint(margin.top, ==, mb);
    g_assert_cmpint(margin.bottom, ==, mb);
}

static void rect(GtkWidget *parent, const char *id, int left, int top, int width, int height) {
    GtkWidget *child = find(parent, id);
    int x, y;
    g_assert_nonnull(child);
    g_assert_true(gtk_widget_translate_coordinates(child, parent, 0, 0, &x, &y));
    // GTK's widget allocation includes CSS margins. The scene and the
    // browser's getBoundingClientRect() describe the border box.
    GtkStyleContext *style = gtk_widget_get_style_context(child);
    GtkBorder margin;
    gtk_style_context_get_margin(style, gtk_style_context_get_state(style), &margin);
    g_assert_cmpint(x + margin.left, ==, left);
    g_assert_cmpint(y + margin.top, ==, top);
    g_assert_cmpint(gtk_widget_get_allocated_width(child) - margin.left - margin.right, ==, width);
    g_assert_cmpint(gtk_widget_get_allocated_height(child) - margin.top - margin.bottom, ==, height);
}

int test_window(GtkWidget *window, const char *fixture) {
    if (!fixture) fixture = "inline";
    g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, NULL);
    settle(window);
    if (!strcmp(fixture, "original") || !strcmp(fixture, "live")) {
        GtkWidget *label = find(window, "Centered");
        g_assert_true(GTK_IS_LABEL(label));
        GtkWidget *root = gtk_widget_get_parent(label);
        edges(root, 12, 12, 8, 0, 0, 20);
        if (!strcmp(fixture, "live")) {
            GtkWidget *row = find(window, "row");
            edges(row, 16, 4, 0, 8, 4, 0);
            GtkWidget *button = gtk_widget_get_ancestor(find(row, "Grow"), GTK_TYPE_BUTTON);
            g_assert_true(GTK_IS_BUTTON(button));
            gtk_button_clicked(GTK_BUTTON(button));
            settle(window);
            edges(root, 16, 16, 8, 0, 0, 20);
            edges(row, 16, 4, 0, 8, 4, 0);
        }
    } else if (!strcmp(fixture, "fallback")) {
        GtkWidget *side = find(window, "side");
        edges(gtk_widget_get_parent(side), 12, 12, 0, 0, 0, 0);
        edges(side, 4, 0, 0, 0, -2, 0);
        GtkWidget *button = gtk_widget_get_ancestor(find(window, "Swap"), GTK_TYPE_BUTTON);
        g_assert_true(GTK_IS_BUTTON(button));
        gtk_button_clicked(GTK_BUTTON(button));
        settle(window);
        edges(side, 0, 4, 0, -2, 0, 0);
    } else if (!strcmp(fixture, "class")) {
        edges(find(window, "a"), 8, 2, 0, 8, 16, 0);
        edges(find(window, "b"), 8, 12, 0, 0, 0, 0);
    } else {
        if (*fixture) g_assert_cmpstr(fixture, ==, "inline");
        GtkWidget *outer = find(window, "outer"), *inner = find(window, "inner");
        GtkWidget *toggle = find(window, "toggle");
        g_assert_true(GTK_IS_BUTTON(toggle));
        g_assert_nonnull(outer);
        GtkWidget *column = gtk_widget_get_parent(outer);
        for (int step = 0; step < 3; ++step) {
            if (step) {
                gtk_button_clicked(GTK_BUTTON(toggle));
                settle(window);
            }
            if (step == 1) {
                edges(outer, 4, 12, 0, 3, 7, 0);
                edges(inner, 16, 8, 0, 2, 6, 0);
                rect(column, "outer", 3, 0, 190, 10);
                rect(column, "inner", 2, 10, 192, 10);
                rect(column, "content", 7, 0, 174, 10);
                rect(column, "nested", 18, 10, 168, 10);
                rect(column, "start", 20, 20, 16, 8);
                rect(column, "end", 8, 30, 16, 8);
            } else {
                edges(outer, 12, 4, 0, 7, 3, 0);
                edges(inner, 8, 16, 0, 9, 5, 0);
                rect(column, "outer", 7, 0, 190, 10);
                rect(column, "inner", 9, 10, 186, 10);
                rect(column, "content", 19, 0, 174, 10);
                rect(column, "nested", 17, 10, 162, 10);
                rect(column, "start", 164, 20, 16, 8);
                rect(column, "end", 176, 30, 16, 8);
            }
        }
    }
    return 0;
}
