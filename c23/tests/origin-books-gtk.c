// Exercise the original Books contract in docs/site/pages/data.md. Typing
// changes the enabled state of existing rows without a collection write.
#include "exact.h"
#include <gtk/gtk.h>
#define EX_CONFIG
#include <app.h>

static GtkWidget *find(GtkWidget *view, const char *name) {
    if (!gtk_widget_get_visible(view)) return NULL;
    if (!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(view)), name)) return view;
    if (!GTK_IS_CONTAINER(view)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(view));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, name);
    g_list_free(children);
    return found;
}

static void drain(void) {
    while (g_main_context_iteration(NULL, FALSE)) {}
    g_assert_false(ex_visible(EX_ORIGIN_LIST + 1));
}

static GtkWidget *button(GtkWidget *window, const char *name) {
    GtkWidget *w = find(window, name);
    if (!GTK_IS_BUTTON(w)) g_error("Missing button '%s'", name);
    g_assert_true(gtk_widget_get_mapped(w));
    return w;
}

static void click(GtkWidget *window, const char *name) {
    GtkWidget *w = button(window, name);
    g_assert_true(gtk_widget_is_sensitive(w));
    gtk_button_clicked(GTK_BUTTON(w));
    drain();
}

int test_window(GtkWidget *window, const char *step) {
    (void)step;
    drain();
    GtkEntry *title = GTK_ENTRY(find(window, "Title"));
    g_assert_nonnull(title);
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST), ==, 0);
    gtk_entry_set_text(title, "Red");
    click(window, "Add book");
    g_assert_cmpstr(gtk_entry_get_text(title), ==, "");
    g_assert_true(GTK_IS_LABEL(find(window, "Red")));
    GtkWidget *rename = g_object_ref(button(window, "Rename Red"));
    g_assert_false(gtk_widget_is_sensitive(rename));

    gtk_entry_set_text(title, "Blue");
    drain();
    g_assert_true(button(window, "Rename Red") == rename);
    g_assert_true(gtk_widget_is_sensitive(rename));
    gtk_entry_set_text(title, "   ");
    drain();
    g_assert_false(gtk_widget_is_sensitive(rename));
    gtk_entry_set_text(title, "Blue");
    click(window, "Add book");
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST), ==, 2);
    g_assert_false(gtk_widget_is_sensitive(rename));
    g_assert_false(gtk_widget_is_sensitive(button(window, "Rename Blue")));

    click(window, "Mark Red read");
    g_assert_null(find(window, "Mark Red read"));
    g_assert_nonnull(button(window, "Mark Blue read"));
    gtk_entry_set_text(title, "Green");
    drain();
    g_assert_true(gtk_widget_is_sensitive(button(window, "Rename Blue")));
    click(window, "Rename Red");
    g_assert_true(button(window, "Rename Green") == rename);
    g_object_unref(rename);
    g_assert_null(find(window, "Rename Red"));
    g_assert_null(find(window, "Red"));
    g_assert_true(GTK_IS_LABEL(find(window, "Green")));
    g_assert_null(find(window, "Mark Green read"));
    click(window, "Remove Blue");
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST), ==, 1);
    g_assert_null(find(window, "Blue"));
    click(window, "Remove Green");
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST), ==, 0);
    g_assert_null(find(window, "Green"));
    g_assert_null(find(window, "Remove Green"));
    return 0;
}
