// Read the laid-out column twice through the button in contract/corpus/let.contract.
#include <gtk/gtk.h>

static GtkWidget *find(GtkWidget *w, const char *id) {
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, id);
    g_list_free(children);
    return found;
}

static int read_height(GtkWidget *window, GtkWidget *bay, int previous) {
    gint64 deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
    while (gtk_widget_get_allocated_height(bay) <= previous && g_get_monotonic_time() < deadline) {
        if (!g_main_context_iteration(NULL, FALSE)) g_usleep(1000);
    }
    int height = gtk_widget_get_allocated_height(bay);
    g_assert_cmpint(height, >, previous);
    GtkWidget *button = find(window, "read");
    g_assert_true(GTK_IS_BUTTON(button));
    gtk_button_clicked(GTK_BUTTON(button));
    GtkWidget *output = find(window, "room");
    g_assert_true(GTK_IS_LABEL(output));
    char expected[64];
    g_snprintf(expected, sizeof expected, "%d %d", height, 2 * height);
    g_assert_cmpstr(gtk_label_get_text(GTK_LABEL(output)), ==, expected);
    return height;
}

int test_window(GtkWidget *window, const char *fixture) {
    (void)fixture;
    GtkWidget *bay = find(window, "bay");
    g_assert_nonnull(bay);
    int height = read_height(window, bay, 1);
    // Change only the GTK allocation. A cached frame or the Contract's
    // declared height would still produce the first result.
    gtk_widget_set_size_request(bay, -1, height + 40);
    read_height(window, bay, height);
    return 0;
}
