// Exercise the original expression fixture without a network transport.
// Emit the displayed pairs in tree order for comparison to expr-chrome.json.
#include "exact.h"
#include <gtk/gtk.h>
#include <stdio.h>

extern void test_refresh_lists(void);

typedef struct {
    GtkWidget *window;
    int count, bottom;
} Column;

static void inspect(GtkWidget *w, gpointer data) {
    if (!gtk_widget_get_visible(w)) return;
    if (GTK_IS_CONTAINER(w)) gtk_container_foreach(GTK_CONTAINER(w), inspect, data);
    if (!GTK_IS_LABEL(w)) return;
    Column *column = data;
    const char *id = gtk_buildable_get_name(GTK_BUILDABLE(w));
    const char *text = gtk_label_get_text(GTK_LABEL(w));
    g_assert_nonnull(id);
    int x, y;
    g_assert_true(gtk_widget_translate_coordinates(w, column->window, 0, 0, &x, &y));
    int height = gtk_widget_get_allocated_height(w);
    g_assert_cmpint(height, >, 1);
    if (column->count) g_assert_cmpint(y, >=, column->bottom);
    column->bottom = y + height;
    ++column->count;
    printf("%s%c%s%c", id, 0, text, 0);
}

int test_window(GtkWidget *window, const char *rows) {
    gchar *json;
    gsize length;
    g_assert_true(g_file_get_contents(rows, &json, &length, NULL));
    g_assert_cmpint(ex_request_count(), ==, 1);
    g_assert_cmpstr(ex_request_url(0), ==, "https://expr.example/rows");
    g_assert_true(ex_respond(0, ex_request_token(0), json, length));
    g_free(json);
    test_refresh_lists();
    // A subsequent frame must not duplicate the children.
    test_refresh_lists();
    gtk_container_check_resize(GTK_CONTAINER(window));
    while (g_main_context_iteration(NULL, FALSE)) {}
    Column column = {.window = window};
    inspect(window, &column);
    g_assert_cmpint(column.count, ==, 636);
    return 0;
}
