#include <glib/gstdio.h>

extern const char *test_book_path(void), *test_book_copy(void);
extern int test_book_opens(void);
extern bool test_book_reload(void);

static char *book_test_contents(const char *path) {
    char *body = NULL;
    GStatBuf st;
    CHECK(path && g_file_get_contents(path, &body, NULL, NULL));
    CHECK(path && !g_stat(path, &st) && !(st.st_mode & 077));
    return body ? body : g_strdup("");
}

static GtkWidget *book_command(const char *group, const char *name) {
    GtkWidget *title = named_widget(window, group);
    GtkWidget *item = title ? gtk_widget_get_ancestor(title, GTK_TYPE_MENU_ITEM) : NULL;
    if (!item) return NULL;
    GtkWidget *menu = gtk_menu_item_get_submenu(GTK_MENU_ITEM(item));
    GList *contents = gtk_container_get_children(GTK_CONTAINER(menu));
    GtkWidget *command = NULL;
    for (GList *node = contents; node; node = node->next)
        if (!g_strcmp0(gtk_menu_item_get_label(GTK_MENU_ITEM(node->data)), name)) command = node->data;
    g_list_free(contents);
    return command;
}

static void book_check_widths(int left, int middle) {
    GtkWidget *sidebar = find(window, "sidebar"), *notes = find(window, "note-list-pane");
    GtkWidget *sidebar_size = find(window, "sidebar-size"), *list_size = find(window, "list-size");
    GtkWidget *editor = find(window, "editor-pane");
    CHECK(sidebar && notes && sidebar_size && list_size && editor);
    if (!sidebar || !notes || !sidebar_size || !list_size || !editor) return;
    // The list declares a content-box width with one trailing border.
    for (int n = 0; n < 50; ++n) {
        if (gtk_widget_get_allocated_width(sidebar) == left &&
            gtk_widget_get_allocated_width(notes) == middle + 1) break;
        modern_idle(20);
    }
    CHECK(gtk_range_get_value(GTK_RANGE(sidebar_size)) == left);
    CHECK(gtk_range_get_value(GTK_RANGE(list_size)) == middle);
    CHECK(gtk_widget_get_allocated_width(sidebar) == left);
    CHECK(gtk_widget_get_allocated_width(notes) == middle + 1);
    GtkWidget *port = gtk_widget_get_ancestor(sidebar, GTK_TYPE_VIEWPORT);
    CHECK(port && gtk_widget_get_allocated_width(editor) == gtk_widget_get_allocated_width(port) - left - middle - 1);
}

static void book_drag_edge(GtkGesture *drag, GtkWidget *pane, int distance) {
    int right, top;
    if (!gtk_widget_translate_coordinates(pane, window, gtk_widget_get_allocated_width(pane), 0, &right, &top)) {
        CHECK(FALSE);
        return;
    }
    g_signal_emit_by_name(drag, "drag-begin", (double)right, top + 50.);
    g_signal_emit_by_name(drag, "drag-update", (double)distance, 0.);
    g_signal_emit_by_name(drag, "drag-end", (double)distance, 0.);
}

static void check_fieldbook(void) {
    modern_idle(110);
    CHECK(find(window, "fieldbook-root") && find(window, "empty-list"));
    CHECK(!g_file_test(test_book_path(), G_FILE_TEST_EXISTS));
    GtkWidget *create = book_command("File", "New Note");
    CHECK(create && book_command("View", "Reload"));
    if (create) {
        gtk_menu_item_activate(GTK_MENU_ITEM(create));
        modern_idle(40);
        CHECK(find(window, "new-entry-sheet"));
        tap("sheet-cancel");
    }
    GtkWidget *intro = named_widget(window, "Start writing in Fieldbook");
    GtkWidget *detail = named_widget(window, "Choose New Note");
    int relative = 0;
    CHECK(intro && detail && gtk_widget_translate_coordinates(detail, intro, 0, 0, NULL, &relative) && relative > 0);
    key(window, GDK_KEY_n, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
    CHECK(test_book_opens() == 1);
    GtkWidget *sidebar = find(window, "sidebar");
    GtkWidget *list = find(window, "note-list-pane");
    CHECK(sidebar && gtk_widget_get_allocated_width(sidebar) == 216);
    CHECK(list && gtk_widget_get_allocated_width(list) == 281);
    GtkGesture *drag = g_object_get_data(G_OBJECT(window), "book-divider");
    CHECK(drag);
    if (sidebar && list && drag) {
        int width, height;
        gtk_window_get_size(GTK_WINDOW(window), &width, &height);
        GtkWidget *port = gtk_widget_get_ancestor(sidebar, GTK_TYPE_VIEWPORT);
        int extra = width - gtk_widget_get_allocated_width(port);
        book_drag_edge(drag, sidebar, 26);
        book_check_widths(242, 280);
        book_drag_edge(drag, list, 40);
        book_check_widths(242, 320);
        // Shrink from the right and restore the user's preferred widths
        // when the viewport grows again.
        gtk_window_resize(GTK_WINDOW(window), 920 + extra, height);
        book_check_widths(242, 258);
        gtk_window_resize(GTK_WINDOW(window), 840 + extra, height);
        book_check_widths(206, 214);
        gtk_window_resize(GTK_WINDOW(window), width, height);
        book_check_widths(242, 320);
        // A drag beyond the editor limit cannot shrink the other pane.
        gtk_window_resize(GTK_WINDOW(window), 920 + extra, height);
        book_check_widths(242, 258);
        book_drag_edge(drag, sidebar, 300);
        book_check_widths(242, 258);
        book_drag_edge(drag, list, 300);
        book_check_widths(242, 258);
        // A modal sheet suspends divider edits. Closing it reapplies the
        // fit for the new viewport. Reset must respect the same minimum.
        tap("new-note-btn");
        CHECK(find(window, "new-entry-sheet"));
        gtk_window_resize(GTK_WINDOW(window), 820 + extra, height);
        for (int n = 0; n < 50 && gtk_widget_get_allocated_width(port) != 820; ++n) modern_idle(20);
        CHECK(gtk_widget_get_allocated_width(port) == 820);
        CHECK(gtk_range_get_value(GTK_RANGE(find(window, "sidebar-size"))) == 242);
        CHECK(gtk_range_get_value(GTK_RANGE(find(window, "list-size"))) == 258);
        tap("sheet-cancel");
        book_check_widths(186, 214);
        GtkWidget *reset = book_command("View", "Reset Pane Widths");
        CHECK(reset);
        if (reset) gtk_menu_item_activate(GTK_MENU_ITEM(reset));
        book_check_widths(186, 214);
        gtk_window_resize(GTK_WINDOW(window), 920 + extra, height);
        book_check_widths(216, 280);
        // Only the contents of individual panes can scroll. A short
        // window must not place the whole workspace in a tall viewport.
        for (int h = 540; h <= 580; h += 40) {
            gtk_window_resize(GTK_WINDOW(window), 920 + extra, h);
            for (int n = 0; n < 50 && gtk_widget_get_allocated_height(window) != h; ++n) modern_idle(20);
            int visible = gtk_widget_get_allocated_height(port);
            CHECK(visible < h);
            CHECK(gtk_widget_get_allocated_height(find(window, "fieldbook-root")) == visible);
            CHECK(gtk_widget_get_allocated_height(find(window, "editor-pane")) == visible);
            CHECK(gtk_widget_get_allocated_height(list) == visible);
        }
        gtk_window_resize(GTK_WINDOW(window), 920 + extra, height);
        modern_idle(100);
        book_drag_edge(drag, sidebar, 300);
        book_check_widths(220, 280);
        book_drag_edge(drag, sidebar, -300);
        book_check_widths(184, 280);
        book_drag_edge(drag, list, 300);
        book_check_widths(184, 316);
        gtk_window_resize(GTK_WINDOW(window), width, height);
        for (int n = 0; n < 50 && gtk_widget_get_allocated_width(port) != width - extra; ++n) modern_idle(20);
        CHECK(gtk_widget_get_allocated_width(port) == width - extra);
        book_check_widths(184, 316);
        if (reset) gtk_menu_item_activate(GTK_MENU_ITEM(reset));
        book_check_widths(216, 280);
    }
    tap("mode-short");
    text("timer-display", "05:00");
    tap("timer-toggle");
    modern_idle(1200);
    CHECK(!named_widget(window, "05:00"));
    tap("timer-reset");
    text("timer-display", "05:00");
    key(window, GDK_KEY_n, GDK_CONTROL_MASK);
    modern_idle(40);
    CHECK(find(window, "new-entry-sheet"));
    tap("sheet-cancel");
    CHECK(!find(window, "new-entry-sheet"));
    tap("new-note-btn");
    edit("sheet-title-input", "Field trip", FALSE);
    edit("sheet-tags-input", "forest", FALSE);
    tap("sheet-create");
    modern_idle(100);
    CHECK(!find(window, "new-entry-sheet") && find(window, "note-row-1"));
    text("save-state", "Saved to library");
    GtkWidget *editor = find(window, "editor-body");
    CHECK(GTK_IS_TEXT_VIEW(editor));
    if (!GTK_IS_TEXT_VIEW(editor)) return;
    CHECK(gtk_text_view_get_editable(GTK_TEXT_VIEW(editor)));
    CHECK(gtk_widget_get_allocated_height(editor) >= 160);
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(editor));
    const char *sample = "# Walk\nA **green** trail";
    gtk_text_buffer_set_text(buffer, sample, -1);
    text("unsaved-indicator", "Unsaved changes");
    CHECK(!gtk_widget_get_sensitive(find(window, "new-note-btn")));
    CHECK(ex_book_dirty());
    char *contents = book_test_contents(test_book_path());
    CHECK(strstr(contents, "green") && strstr(contents, "\"draft\":{"));
    g_free(contents);
    tap("preview-btn");
    GtkWidget *preview = find(window, "markdown-preview");
    CHECK(preview && !find(window, "editor-body"));
    if (GTK_IS_TEXT_VIEW(preview)) {
        CHECK(!gtk_text_view_get_editable(GTK_TEXT_VIEW(preview)));
        GtkTextBuffer *rendered = gtk_text_view_get_buffer(GTK_TEXT_VIEW(preview));
        GtkTextIter start, end;
        gtk_text_buffer_get_bounds(rendered, &start, &end);
        char *text = gtk_text_buffer_get_text(rendered, &start, &end, FALSE);
        CHECK(!strcmp(text, "Walk\nA green trail"));
        g_free(text);
    }
    tap("preview-btn");
    tap("assign-folder-work");
    tap("pin-btn");
    key(window, GDK_KEY_s, GDK_CONTROL_MASK);
    CHECK(!ex_book_dirty());
    text("status-note", "Work");
    tap("folder-pinned");
    modern_idle(70);
    CHECK(find(window, "note-row-1"));
    tap("folder-all");
    tap("duplicate-btn");
    modern_idle(70);
    CHECK(named_widget(window, "Field trip (Copy)"));
    tap("delete-btn");
    CHECK(find(window, "delete-confirm"));
    tap("delete-cancel");
    tap("delete-btn");
    tap("delete-confirm-btn");
    modern_idle(50);
    CHECK(!find(window, "delete-confirm"));
    edit("search-input", "missing", FALSE);
    modern_idle(50);
    CHECK(find(window, "empty-list"));
    edit("search-input", "Field", FALSE);
    modern_idle(55);
    tap("note-row-1");
    edit("editor-title", "Discard this", FALSE);
    tap("revert-note");
    CHECK(!ex_book_dirty());
    GtkWidget *title = find(window, "editor-title");
    CHECK(GTK_IS_ENTRY(title));
    if (!GTK_IS_ENTRY(title)) return;
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Field trip"));
    char *large = g_strnfill(16385, 'a');
    gtk_text_buffer_insert_at_cursor(buffer, large, -1);
    g_free(large);
    CHECK(!ex_book_dirty());
    tap("clear-search");
    // An existing snapshot with a local draft restores that draft before
    // accepting another snapshot. Pagination still binds only visible rows.
    GString *many = g_string_new("{\"generation\":96,\"notes\":[");
    for (int i = 96; i >= 1; --i)
        g_string_append_printf(many, "%s{\"id\":%d,\"revision\":%d,\"title\":\"Field %d\","
            "\"body\":\"A short note\",\"folder\":\"work\",\"tags\":\"\",\"pinned\":false,\"done\":false}",
            i < 96 ? "," : "", i, i, i);
    g_string_append(many, "],\"draft\":{\"id\":96,\"revision\":96,\"title\":\"Recovered\","
        "\"body\":\"Saved draft\",\"folder\":\"work\",\"tags\":\"\",\"pinned\":false,\"done\":false}}");
    CHECK(g_file_set_contents_full(test_book_path(), many->str, many->len, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL));
    g_string_free(many, TRUE);
    // Inspect the restored draft synchronously. Pumping the event loop
    // here could let the next one-second clock tick autosave the draft.
    CHECK(test_book_reload());
    CHECK(ex_book_dirty());
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Recovered"));
    tap("revert-note");
    modern_idle(55);
    CHECK(find(window, "note-row-96") && !find(window, "note-row-57"));
    CHECK(named_widget(window, "1 / 3"));
    tap("next-page");
    modern_idle(55);
    CHECK(find(window, "note-row-56") && !find(window, "note-row-96"));
    CHECK(named_widget(window, "2 / 3"));
    tap("previous-page");
    // Simulate a sibling window publishing a valid JSON document and
    // check that this window notices it while its editor is clean.
    const char *other = "{\"generation\":80,\"notes\":[{\"id\":1,\"revision\":80,"
        "\"title\":\"Field study\",\"body\":\"Draft from sibling\",\"folder\":\"work\","
        "\"tags\":\"\",\"pinned\":false,\"done\":false}],\"draft\":null}";
    CHECK(g_file_set_contents_full(test_book_path(), other, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL));
    CHECK(test_book_reload());
    modern_idle(90);
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Field study"));
    edit("editor-title", "Local draft", FALSE);
    CHECK(ex_book_dirty());
    CHECK(g_file_set_contents_full(test_book_path(), other, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL));
    CHECK(!test_book_reload());
    edit("editor-title", "Separate version", FALSE);
    tap("save-note");
    modern_idle(60);
    contents = book_test_contents(test_book_path());
    CHECK(!strcmp(contents, other));
    g_free(contents);
    contents = book_test_contents(test_book_copy());
    CHECK(strstr(contents, "Separate version"));
    CHECK(strstr(gtk_window_get_title(GTK_WINDOW(window)), "Conflict copy"));
    g_free(contents);
}
