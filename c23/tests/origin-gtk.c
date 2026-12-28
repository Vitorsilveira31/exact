// Run add, save and reopen as three processes sharing a fresh XDG_DATA_HOME.
// Follow notebook() from host/linux/trials/gtk/desktop_test.py through GTK.
#include "exact.h"
#include <gtk/gtk.h>
#define EX_CONFIG
#include <app.h>

static GtkWidget *find(GtkWidget *view, const char *id) {
    if (!gtk_widget_get_visible(view)) return NULL;
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(view)), id)) return view;
    if (!GTK_IS_CONTAINER(view)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(view));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, id);
    g_list_free(children);
    return found;
}

static void drain(void) {
    while (g_main_context_iteration(NULL, FALSE)) {}
}

static void click(GtkWidget *window, const char *id) {
    GtkWidget *button = find(window, id);
    g_assert_true(GTK_IS_BUTTON(button));
    g_assert_true(gtk_widget_get_mapped(button));
    g_assert_true(gtk_widget_is_sensitive(button));
    gtk_button_clicked(GTK_BUTTON(button));
    g_assert_false(ex_visible(EX_ORIGIN_LIST + 1)); // No stale row binding.
}

static void edit(GtkWidget *window, const char *id, const char *name, const char *text) {
    GtkWidget *entry = find(window, id);
    g_assert_true(GTK_IS_ENTRY(entry));
    g_assert_cmpstr(atk_object_get_name(gtk_widget_get_accessible(entry)), ==, name);
    gtk_entry_set_text(GTK_ENTRY(entry), text);
}

static GtkWidget *note(GtkWidget *window, const char *title, int index) {
    char *id = g_strconcat("open-", title, NULL);
    GtkWidget *button = NULL;
    GtkWidget *port = find(window, "notes");
    g_assert_true(GTK_IS_LAYOUT(port));
    gint64 deadline = g_get_monotonic_time() + 3 * G_USEC_PER_SEC;
    // GtkLayout positions new and moved children on the next frame.
    for (;;) {
        drain();
        int x, y;
        button = find(port, id);
        if (button && gtk_widget_get_mapped(button) &&
            gtk_widget_get_allocated_height(gtk_widget_get_parent(button)) == 48 &&
            gtk_widget_translate_coordinates(button, port, 0, 0, &x, &y) && y == index * 48) break;
        if (g_get_monotonic_time() >= deadline) g_error("Missing %s in row %d", id, index);
        g_usleep(1000);
    }
    g_free(id);
    g_assert_true(GTK_IS_BUTTON(button));
    int left;
    g_assert_true(gtk_widget_translate_coordinates(button, port, 0, 0, &left, NULL));
    g_assert_cmpint(left, ==, 16);
    g_assert_cmpstr(gtk_button_get_label(GTK_BUTTON(button)), ==, title);
    g_assert_cmpstr(atk_object_get_name(gtk_widget_get_accessible(button)), ==, title);
    const char *key = ex_list_key(EX_ORIGIN_LIST, index);
    g_assert_true(*key != 0);
    char *row = g_strconcat("row-", key, NULL);
    g_assert_true(find(port, row) == gtk_widget_get_parent(button));
    g_free(row);
    g_assert_false(ex_visible(EX_ORIGIN_LIST + 1));
    return button;
}

int test_window(GtkWidget *window, const char *step) {
    drain();
    g_assert_nonnull(find(window, "draft"));
    if (!strcmp(step, "add")) {
        g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST), ==, 0);
        edit(window, "draft", "New note", "Olive");
        click(window, "add");
        GtkWidget *olive = g_object_ref(note(window, "Olive", 0));
        edit(window, "draft", "New note", "Birch");
        click(window, "add");
        note(window, "Birch", 0);
        g_assert_true(note(window, "Olive", 1) == olive);
        g_object_unref(olive);
    } else if (!strcmp(step, "save")) {
        GtkWidget *birch = g_object_ref(note(window, "Birch", 0));
        note(window, "Olive", 1);
        char *key = g_strdup(ex_list_key(EX_ORIGIN_LIST, 1));
        edit(window, "draft", "New note", "Café");
        click(window, "open-Olive");
        g_assert_cmpstr(gtk_entry_get_text(GTK_ENTRY(find(window, "title"))), ==, "Olive");
        edit(window, "title", "Title", "Cedar");
        click(window, "save");
        note(window, "Cedar", 0);
        g_assert_cmpstr(ex_list_key(EX_ORIGIN_LIST, 0), ==, key);
        g_free(key);
        g_assert_null(find(window, "open-Olive"));
        // gtk_button_clicked() alone does not simulate GTK's pointer focus.
        gtk_widget_grab_focus(find(window, "done"));
        click(window, "done");
        drain();
        GtkWidget *draft = find(window, "draft");
        g_assert_true(gtk_window_get_focus(GTK_WINDOW(window)) == draft);
        g_assert_cmpstr(gtk_entry_get_text(GTK_ENTRY(draft)), ==, "Café");
        int start, end;
        g_assert_true(gtk_editable_get_selection_bounds(GTK_EDITABLE(draft), &start, &end));
        g_assert_cmpint(start, ==, 0);
        g_assert_cmpint(end, ==, 4);
        g_assert_true(note(window, "Birch", 1) == birch);
        click(window, "open-Birch");
        g_assert_cmpstr(gtk_entry_get_text(GTK_ENTRY(find(window, "title"))), ==, "Birch");
        click(window, "done");
        g_object_unref(birch);
        // The last accepted write also survives closing before the idle callback.
        edit(window, "draft", "New note", "Elm");
        click(window, "add");
    } else {
        g_assert_cmpstr(step, ==, "reopen");
        GtkWidget *elm = g_object_ref(note(window, "Elm", 0));
        note(window, "Cedar", 1);
        note(window, "Birch", 2);
        g_assert_null(find(window, "open-Olive"));
        click(window, "add");
        note(window, "", 0);
        g_assert_true(note(window, "Elm", 1) == elm);
        g_object_unref(elm);
        // A long caption must fit the viewport and keep the full accessible name.
        char *long_title = g_strnfill(256, 'W');
        edit(window, "draft", "New note", long_title);
        click(window, "add");
        GtkWidget *wide = note(window, long_title, 0);
        g_assert_cmpint(gtk_widget_get_allocated_width(wide), <=,
                        gtk_widget_get_allocated_width(find(window, "notes")));
        GtkWidget *label = gtk_bin_get_child(GTK_BIN(wide));
        g_assert_true(pango_layout_is_ellipsized(gtk_label_get_layout(GTK_LABEL(label))));
        g_free(long_title);
    }
    return 0;
}
