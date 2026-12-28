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

static void check_password(GtkEntry *entry) {
    g_assert_false(gtk_entry_get_visibility(entry));
    g_assert_cmpint(gtk_entry_get_input_purpose(entry), ==, GTK_INPUT_PURPOSE_PASSWORD);
    g_assert_cmpint(gtk_entry_get_input_hints(entry), ==, GTK_INPUT_HINT_NO_SPELLCHECK);
    const char *value = gtk_entry_get_text(entry);
    if (*value) {
        const char *shown = pango_layout_get_text(gtk_entry_get_layout(entry));
        g_assert_cmpint(g_utf8_strlen(shown, -1), ==, g_utf8_strlen(value, -1));
        g_assert_cmpstr(shown, !=, value);
    }
}

static void check_hints(GtkWidget *window) {
    GtkEntry *phone = GTK_ENTRY(find(window, "phone"));
    GtkButton *reveal = GTK_BUTTON(find(window, "reveal"));
    check_password(phone);
    gtk_entry_set_text(phone, "123");
    gtk_button_clicked(reveal);
    g_assert_true(gtk_entry_get_visibility(phone));
    g_assert_cmpstr(pango_layout_get_text(gtk_entry_get_layout(phone)), ==, "123");
    g_assert_cmpint(gtk_entry_get_input_purpose(phone), ==, GTK_INPUT_PURPOSE_PHONE);
    g_assert_cmpint(gtk_entry_get_input_hints(phone), ==,
                    GTK_INPUT_HINT_UPPERCASE_SENTENCES | GTK_INPUT_HINT_WORD_COMPLETION | GTK_INPUT_HINT_SPELLCHECK);
    gtk_button_clicked(reveal);
    check_password(phone);
    g_assert_cmpstr(gtk_entry_get_text(phone), ==, "123");
    GtkEntry *price = GTK_ENTRY(find(window, "price"));
    GtkEntry *site = GTK_ENTRY(find(window, "site"));
    GtkEntry *count = GTK_ENTRY(find(window, "count"));
    g_assert_cmpint(gtk_entry_get_input_purpose(price), ==, GTK_INPUT_PURPOSE_NUMBER);
    g_assert_cmpint(gtk_entry_get_input_hints(price), ==, GTK_INPUT_HINT_NO_SPELLCHECK);
    g_assert_cmpint(gtk_entry_get_input_purpose(site), ==, GTK_INPUT_PURPOSE_URL);
    g_assert_cmpint(gtk_entry_get_input_hints(site), ==, GTK_INPUT_HINT_NONE);
    g_assert_cmpint(gtk_entry_get_input_purpose(count), ==, GTK_INPUT_PURPOSE_DIGITS);
    g_assert_cmpint(gtk_entry_get_input_hints(count), ==, GTK_INPUT_HINT_UPPERCASE_CHARS);
}

int test_window(GtkWidget *window, const char *step) {
    if (!strcmp(step, "password")) {
        GtkEntry *entry = GTK_ENTRY(find(window, "passphrase"));
        check_password(entry);
        gtk_entry_set_text(entry, "sample");
        check_password(entry);
        g_assert_cmpstr(gtk_entry_get_text(entry), ==, "sample");
        return 0;
    }
    if (!strcmp(step, "input-hints")) {
        check_hints(window);
        return 0;
    }
    // Replay seeded_focus_cycles_deliver_the_final_edit_once from the Linux
    // editor suite, including edits between the blur request and its delivery.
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
