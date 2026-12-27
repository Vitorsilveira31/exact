// Launch with EX_GTK_TEST and EX_PERSIST_HOST twice under a fresh XDG_DATA_HOME, first with
// the "edit" argument and then with "reload".
#include <gtk/gtk.h>

static GtkWidget *control(GtkWidget *view, const char *id) {
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(view)), id)) return view;
    if (!GTK_IS_CONTAINER(view)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(view));
    GtkWidget *found = NULL;
    for (GList *it = children; it && !found; it = it->next) found = control(it->data, id);
    g_list_free(children);
    return found;
}

int test_window(GtkWidget *window, const char *step) {
    GtkLabel *label = GTK_LABEL(control(window, "shown"));
    if (!g_strcmp0(step, "edit")) {
        g_assert_cmpstr(gtk_label_get_text(label), ==, "18% C false 1 0");
        gtk_entry_set_text(GTK_ENTRY(control(window, "units")), "café😀");
        gtk_button_clicked(GTK_BUTTON(control(window, "more")));
        gtk_button_clicked(GTK_BUTTON(control(window, "refuse")));
    } else g_assert_cmpstr(step, ==, "reload");
    g_assert_cmpstr(gtk_label_get_text(label), ==, "18.25% café😀 true 2 1");
    return 0;
}
