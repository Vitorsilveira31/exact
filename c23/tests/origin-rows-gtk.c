// Run edit then reopen under one fresh XDG_DATA_HOME per corpus contract.
// Both variants expose only accessible names, not test IDs.
#include "exact.h"
#include <gtk/gtk.h>
#define EX_CONFIG
#include <app.h>

extern int mounted_records(GtkWidget *w);

static GtkWidget *find(GtkWidget *w, GType type, const char *name) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (G_TYPE_CHECK_INSTANCE_TYPE(w, type) &&
        (!name || !g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(w)), name))) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *match = NULL;
    for (GList *p = children; p && !match; p = p->next) match = find(p->data, type, name);
    g_list_free(children);
    return match;
}

static void drain(void) {
    while (g_main_context_iteration(NULL, FALSE)) {}
    g_assert_false(ex_visible(EX_ORIGIN_LIST + 1));
}

static void click(GtkWidget *scope, const char *name) {
    GtkWidget *w = find(scope, GTK_TYPE_BUTTON, name);
    if (!w) g_error("Missing button '%s'", name);
    g_assert_true(gtk_widget_get_mapped(w));
    g_assert_true(gtk_widget_is_sensitive(w));
    gtk_button_clicked(GTK_BUTTON(w));
    drain();
}

static void count(GtkWidget *port, int expected) {
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST), ==, expected);
    g_assert_cmpint(mounted_records(port), ==, expected);
    GList *rows = gtk_container_get_children(GTK_CONTAINER(port));
    g_assert_cmpuint(g_list_length(rows), ==, expected);
    g_list_free(rows);
}

static GtkWidget *row_for(GtkWidget *port, const char *title) {
    GtkWidget *label = find(port, GTK_TYPE_LABEL, title);
    if (!label) g_error("Missing title '%s'", title);
    g_assert_cmpstr(gtk_label_get_text(GTK_LABEL(label)), ==, title);
    GtkWidget *row = gtk_widget_get_parent(label);
    g_assert_true(gtk_widget_get_parent(row) == port);
    char *save = g_strconcat("Replace title of ", title, NULL);
    char *remove = g_strconcat("Remove ", title, NULL);
    g_assert_nonnull(find(row, GTK_TYPE_BUTTON, save));
    g_assert_nonnull(find(row, GTK_TYPE_BUTTON, remove));
    g_free(save);
    g_free(remove);
    return row;
}

static int top(GtkWidget *row) {
    int y = -1;
    gtk_container_child_get(GTK_CONTAINER(gtk_widget_get_parent(row)), row, "y", &y, NULL);
    return y;
}

int test_window(GtkWidget *window, const char *step) {
    drain();
    GtkWidget *port = find(window, GTK_TYPE_LAYOUT, NULL);
    GtkWidget *entry = find(window, GTK_TYPE_ENTRY, "New or replacement title");
    g_assert_nonnull(port);
    g_assert_nonnull(entry);
    g_assert_null(find(window, GTK_TYPE_LABEL, "Notes are unavailable."));
    count(port, 0);
    if (!strcmp(step, "reopen")) return 0;
    g_assert_cmpstr(step, ==, "edit");
    gtk_entry_set_text(GTK_ENTRY(entry), "Olive");
    click(window, "Add note");
    count(port, 1);
    gtk_entry_set_text(GTK_ENTRY(entry), "Birch");
    click(window, "Add note");
    count(port, 2);

    // Both contracts sort by generated ID, so either title could be first.
    GtkWidget *olive = row_for(port, "Olive"), *birch = row_for(port, "Birch");
    bool olive_first = top(olive) == 0;
    GtkWidget *first = olive_first ? olive : birch;
    GtkWidget *second = g_object_ref(olive_first ? birch : olive);
    g_assert_cmpint(top(first), ==, 0);
    g_assert_cmpint(top(second), ==, 48);
    char *key = g_strdup(ex_list_key(EX_ORIGIN_LIST, 1));
    g_assert_cmpstr(ex_list_key(EX_ORIGIN_LIST, 0), <, key);

    gtk_entry_set_text(GTK_ENTRY(entry), "Cedar");
    click(second, olive_first ? "Replace title of Birch" : "Replace title of Olive");
    count(port, 2);
    g_assert_true(row_for(port, "Cedar") == second);
    g_assert_cmpstr(ex_list_key(EX_ORIGIN_LIST, 1), ==, key);
    click(port, olive_first ? "Remove Olive" : "Remove Birch");
    count(port, 1);
    g_assert_true(row_for(port, "Cedar") == second);
    g_assert_cmpint(top(second), ==, 0);

    // Both old buttons now belong to index 0. A stale binding loses the edit.
    gtk_entry_set_text(GTK_ENTRY(entry), "Elm");
    click(second, "Replace title of Cedar");
    g_assert_true(row_for(port, "Elm") == second);
    g_assert_cmpstr(ex_list_key(EX_ORIGIN_LIST, 0), ==, key);
    click(second, "Remove Elm");
    count(port, 0);
    g_object_unref(second);
    g_free(key);
    return 0;
}
