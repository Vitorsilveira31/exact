// Exercise the widgets in apps/web-fixture/events/app.contract. Leave
// the optional HTTP host off so the test never contacts the example URL.
#include <gtk/gtk.h>

static GtkWidget *control(GtkWidget *w, const char *id) {
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *it = children; it && !found; it = it->next)
        found = control(it->data, id);
    g_list_free(children);
    return found;
}

static void key(GtkWidget *window, const char *id, guint value) {
    gtk_widget_grab_focus(control(window, id));
    GdkEvent *event = gdk_event_new(GDK_KEY_PRESS);
    event->key.window = g_object_ref(gtk_widget_get_window(window));
    event->key.keyval = value;
    GdkSeat *seat = gdk_display_get_default_seat(gtk_widget_get_display(window));
    gdk_event_set_device(event, gdk_seat_get_keyboard(seat));
    gtk_widget_event(window, event);
    event->type = GDK_KEY_RELEASE;
    gtk_widget_event(window, event);
    gdk_event_free(event);
}

static void drain(void) {
    while (g_main_context_iteration(NULL, FALSE)) {}
}

int test_window(GtkWidget *window, const char *step) {
    (void)step;
    gdk_window_focus(gtk_widget_get_window(window), GDK_CURRENT_TIME);
    drain();
    GtkLabel *state = GTK_LABEL(control(window, "state"));
    g_assert_cmpstr(gtk_label_get_text(state), ==, "0||0|0|||||0|0|");
    gtk_button_clicked(GTK_BUTTON(control(window, "press")));
    gtk_entry_set_text(GTK_ENTRY(control(window, "input")), "typed");
    gtk_widget_grab_focus(control(window, "focus"));
    gtk_widget_grab_focus(control(window, "blur"));
    key(window, "key", GDK_KEY_Return);
    key(window, "keyup", GDK_KEY_Escape);
    key(window, "keycapture", GDK_KEY_Tab);
    GtkWidget *change = control(window, "change");
    gtk_widget_grab_focus(change);
    gtk_entry_set_text(GTK_ENTRY(change), "committed");
    g_assert_cmpstr(gtk_label_get_text(state), ==, "1|typed|1|1|Enter|Escape|Tab||0|0|");
    gtk_widget_grab_focus(control(window, "focusin"));
    gtk_widget_grab_focus(control(window, "focusout"));
    gtk_window_set_focus(GTK_WINDOW(window), NULL);
    drain();
    g_assert_cmpstr(gtk_label_get_text(state), ==, "1|typed|1|1|Enter|Escape|Tab|committed|1|1|");
    GtkWidget *scroll = gtk_widget_get_ancestor(control(window, "scroll"), GTK_TYPE_SCROLLED_WINDOW);
    GtkAdjustment *x = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(scroll));
    GtkAdjustment *y = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
    gtk_adjustment_set_value(x, 30);
    gtk_adjustment_set_value(y, 80);
    drain();
    g_assert_cmpstr(gtk_label_get_text(state), ==, "1|typed|1|1|Enter|Escape|Tab|committed|1|1|;30,80");
    gtk_adjustment_set_value(x, 45);
    drain();
    g_assert_cmpstr(gtk_label_get_text(state), ==, "1|typed|1|1|Enter|Escape|Tab|committed|1|1|;30,80;45,80");
    return 0;
}
