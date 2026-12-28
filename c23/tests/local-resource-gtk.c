// Exercise the Notes route, title input, PATCH and list refresh through
// actual GTK controls. Run save and reopen in separate processes.
#include "exact.h"
#include <gtk/gtk.h>

static GtkWidget *find(GtkWidget *root, const char *id) {
    if (!gtk_widget_get_mapped(root)) return NULL;
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(root)), id)) return root;
    if (!GTK_IS_CONTAINER(root)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(root));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, id);
    g_list_free(children);
    return found;
}

static void settle(GtkWidget *window) {
    while (g_main_context_iteration(NULL, FALSE)) {}
    for (int i = 0; i < ex_request_count(); ++i) g_assert_cmpint(ex_request_token(i), ==, 0);
    g_assert_null(find(window, "retry-list"));
    g_assert_null(find(window, "retry-detail"));
    g_assert_null(find(window, "error"));
}

static void click(GtkWidget *window, GtkWidget *root, const char *id) {
    GtkWidget *button = find(root, id);
    g_assert_true(GTK_IS_BUTTON(button));
    g_assert_true(gtk_widget_is_sensitive(button));
    gtk_button_clicked(GTK_BUTTON(button));
    settle(window);
}

static void row(GtkWidget *window, const char *id, const char *label, const char *title) {
    GtkWidget *button = find(window, id);
    g_assert_true(GTK_IS_BUTTON(button));
    GtkWidget *caption = find(button, label);
    g_assert_true(GTK_IS_LABEL(caption));
    g_assert_cmpstr(gtk_label_get_text(GTK_LABEL(caption)), ==, title);
    g_assert_cmpstr(atk_object_get_name(gtk_widget_get_accessible(button)), ==, title);
}

static GtkEntry *open_note(GtkWidget *window, const char *id, const char *title) {
    click(window, window, id);
    g_assert_true(ex_can_back());
    g_assert_null(find(window, "list"));
    GtkWidget *entry = find(window, "title");
    g_assert_true(GTK_IS_ENTRY(entry));
    g_assert_cmpstr(atk_object_get_name(gtk_widget_get_accessible(entry)), ==, "Title");
    g_assert_cmpstr(gtk_entry_get_text(GTK_ENTRY(entry)), ==, title);
    return GTK_ENTRY(entry);
}

static void back(GtkWidget *window) {
    click(window, gtk_window_get_titlebar(GTK_WINDOW(window)), "back");
    g_assert_false(ex_can_back());
    g_assert_null(find(window, "title"));
    g_assert_nonnull(find(window, "list"));
}

int test_window(GtkWidget *window, const char *step) {
    const char *edited = "Ideas, sorted — \"Café\"";
    bool save = !strcmp(step, "save");
    if (!save) g_assert_cmpstr(step, ==, "reopen");
    settle(window);
    g_assert_nonnull(find(window, "list"));
    row(window, "row-1", "title-1", "Groceries");
    row(window, "row-2", "title-2", save ? "Ideas" : edited);
    GtkEntry *entry = open_note(window, "row-2", save ? "Ideas" : edited);
    if (save) {
        gtk_entry_set_text(entry, edited);
        click(window, window, "save");
        g_assert_cmpstr(gtk_entry_get_text(entry), ==, edited);
    }
    back(window);
    row(window, "row-2", "title-2", edited);
    open_note(window, "row-1", "Groceries");
    back(window);
    row(window, "row-1", "title-1", "Groceries");
    row(window, "row-2", "title-2", edited);
    return 0;
}
