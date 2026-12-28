// Replay seeded_focus_cycles_deliver_the_final_edit_once from the Linux
// editor suite, including edits between the blur request and its delivery.
#include <gtk/gtk.h>

static GtkWidget *find(GtkWidget *w, const char *name) {
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), name)) return w;
    if (GTK_IS_BUTTON(w) && !g_strcmp0(gtk_button_get_label(GTK_BUTTON(w)), name)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, name);
    g_list_free(children);
    return found;
}

static void drain(void) {
    while (g_main_context_iteration(NULL, FALSE)) {}
}

int test_window(GtkWidget *window, const char *step) {
    (void)step;
    gdk_window_focus(gtk_widget_get_window(window), GDK_CURRENT_TIME);
    drain();
    GtkWidget *editor = find(window, "editor");
    GtkButton *dismiss = GTK_BUTTON(find(window, "dismiss"));
    GtkButton *refocus = GTK_BUTTON(find(window, "Refocus"));
    GtkLabel *trace = GTK_LABEL(find(window, "trace"));
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log ()");
    gtk_widget_grab_focus(editor);
    gtk_widget_grab_focus(editor);
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log in ()");
    gtk_entry_set_text(GTK_ENTRY(editor), "a");
    gtk_button_clicked(dismiss);
    drain();
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log in commit[a] out[a] (a)");
    g_assert_false(gtk_widget_get_focus_on_click(GTK_WIDGET(dismiss)));
    g_assert_null(gtk_window_get_focus(GTK_WINDOW(window)));
    gtk_button_clicked(refocus);
    drain();
    g_assert_true(gtk_window_get_focus(GTK_WINDOW(window)) == editor);
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log in commit[a] out[a] in (a)");
    gtk_button_clicked(dismiss);
    gtk_entry_set_text(GTK_ENTRY(editor), "ab");
    gtk_entry_set_text(GTK_ENTRY(editor), "a");
    drain();
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log in commit[a] out[a] in out[a] (a)");

    // Return commits once. A delayed dismiss must not blur a replacement
    // session on the same widget, even if its node id has not changed.
    gtk_button_clicked(refocus);
    drain();
    gtk_entry_set_text(GTK_ENTRY(editor), "b");
    gtk_widget_activate(editor);
    gtk_widget_activate(editor);
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log in commit[a] out[a] in out[a] in commit[b] (b)");
    gtk_button_clicked(dismiss);
    gtk_window_set_focus(GTK_WINDOW(window), NULL);
    gtk_widget_grab_focus(editor);
    drain();
    g_assert_true(gtk_window_get_focus(GTK_WINDOW(window)) == editor);
    g_assert_cmpstr(gtk_label_get_text(trace), ==, "Log in commit[a] out[a] in out[a] in commit[b] out[b] in (b)");
    return 0;
}
