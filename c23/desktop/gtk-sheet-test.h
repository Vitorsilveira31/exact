#include <glib/gstdio.h>

extern char *test_sheet_source(const char *path);
extern char *test_sheet_call(int slot, const char *json);
static char *sheet_copy, *sheet_saved;
static int sheet_closes;

void test_chat_output(const char *name, const char *text) {
    if (!strcmp(name, "copyText")) {
        g_free(sheet_copy);
        sheet_copy = g_strdup(text);
    } else if (!strcmp(name, "close")) ++sheet_closes;
    else {
        CHECK(!strcmp(name, "Table.tsv"));
        g_free(sheet_saved);
        sheet_saved = g_strdup(text);
    }
}

static void sheet_wait(void) {
    modern_idle(65);
    for (int i = 0; i < 120 && (ex_sheet_token(0) || ex_sheet_token(1) || ex_sheet_token(2)); ++i)
        modern_idle(12);
    CHECK(!ex_sheet_token(0) && !ex_sheet_token(1) && !ex_sheet_token(2));
    modern_idle(35);
}

static void sheet_input_test(void) {
    char *folder = g_dir_make_tmp("exact-sheet-XXXXXX", NULL);
    CHECK(folder);
    if (!folder) return;
    char *path = g_build_filename(folder, "Two.csv", NULL);
    CHECK(g_file_set_contents(path, "A,B\n2,=A2*3", -1, NULL));
    char *source = test_sheet_source(path);
    CHECK(source && strstr(source, "\"csv\":true") && strstr(source, "A,B\\n2,=A2*3"));
    g_free(source);
    char *large = g_strnfill(65537, '0');
    CHECK(g_file_set_contents(path, large, -1, NULL));
    CHECK(!test_sheet_source(path));
    g_free(large);
    CHECK(!g_remove(path));
    CHECK(!g_rmdir(folder));
    g_free(path);
    g_free(folder);
    char *result = test_sheet_call(1, "[\"A,B\\n2,=A2*3\",[],true,[],0]");
    CHECK(result && strstr(result, "\"result\":\"6\""));
    g_free(result);
    result = test_sheet_call(2, "[[\"3\",\"2\",\"1\"]]");
    CHECK(result && strstr(result, "\"ascending\":") && strstr(result, "\"descending\":"));
    g_free(result);
}

static void sheet_click(const char *address, bool shift) {
    GtkWidget *w = find(window, address);
    while (w && !GTK_IS_BUTTON(w)) w = gtk_widget_get_parent(w);
    CHECK(w);
    if (!w) return;
    if (shift) {
        GdkEvent *event = gdk_event_new(GDK_BUTTON_PRESS);
        event->button.window = g_object_ref(gtk_widget_get_window(w));
        event->button.button = 1;
        event->button.state = GDK_SHIFT_MASK;
        gboolean handled = FALSE;
        g_signal_emit_by_name(w, "button-press-event", event, &handled);
        gdk_event_free(event);
    }
    gtk_button_clicked(GTK_BUTTON(w));
}

static bool sheet_try_close(void) {
    gboolean prevented = FALSE;
    g_signal_emit_by_name(window, "delete-event", NULL, &prevented);
    return prevented;
}

static void check_sheet(void) {
    sheet_wait();
    sheet_input_test();
    CHECK(find(window, "grid"));
    if (!find(window, "grid")) return;
    text("address", "A1");
    text("value-A1", "Item");
    text("value-B2", "24");
    text("value-A6", "Plate");
    tap("headings");
    sheet_wait();
    CHECK(named_widget(window, "On hand"));
    for (char c = 'A'; c <= 'F'; ++c) {
        char header[10], cell[4];
        g_snprintf(header, sizeof header, "column-%c", c);
        g_snprintf(cell, sizeof cell, "%c2", c);
        GtkWidget *top = find(window, header), *below = find(window, cell);
        CHECK(top && below);
        if (!top || !below) continue;
        int x, y, other_x;
        CHECK(gtk_widget_translate_coordinates(top, window, 0, 0, &x, &y));
        CHECK(gtk_widget_translate_coordinates(below, window, 0, 0, &other_x, &y));
        CHECK(x == other_x && gtk_widget_get_allocated_width(top) == gtk_widget_get_allocated_width(below));
    }
    tap("headings");
    sheet_click("value-B2", false);
    text("address", "B2");
    sheet_click("value-B3", true);
    sheet_wait();
    text("range", "B2:B3");
    tap("copy");
    CHECK(!g_strcmp0(sheet_copy, "24\n8"));
    tap("sort");
    sheet_wait();
    tap("ascending");
    sheet_wait();
    text("value-B2", "8");
    text("value-A2", "Vase");
    tap("undo");
    sheet_wait();
    text("value-B2", "24");
    sheet_click("value-B2", false);
    key(window, GDK_KEY_F2, 0);
    sheet_wait();
    GtkWidget *input = find(window, "draft");
    CHECK(GTK_IS_TEXT_VIEW(input));
    if (!GTK_IS_TEXT_VIEW(input)) return;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(input));
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buffer, &start, &end);
    char *draft = gtk_text_buffer_get_text(buffer, &start, &end, TRUE);
    CHECK(!strcmp(draft, "24"));
    g_free(draft);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == input);
    gtk_text_buffer_set_text(buffer, "=B3+2", -1);
    key(window, GDK_KEY_Return, GDK_CONTROL_MASK);
    sheet_wait();
    text("value-B2", "10");
    text("expression", "=B3+2");
    key(window, GDK_KEY_F5, 0);
    text("value-B2", "=B3+2");
    tap("toggle");
    tap("undo");
    sheet_wait();
    text("value-B2", "24");
    tap("redo");
    sheet_wait();
    text("value-B2", "10");
    key(window, GDK_KEY_Down, 0);
    text("address", "B3");
    key(window, GDK_KEY_Right, GDK_SHIFT_MASK);
    text("range", "B3:C3");
    key(window, GDK_KEY_f, GDK_CONTROL_MASK);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "find"));
    edit("find", "A5", FALSE);
    tap("go-to");
    text("address", "A5");
    key(window, GDK_KEY_s, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
    CHECK(sheet_saved && strstr(sheet_saved, "Mug\t=B3+2\tMoss"));
    CHECK(sheet_try_close());
    tap("keep");
    CHECK(!find(window, "discard"));
    CHECK(sheet_try_close());
    tap("discard");
    CHECK(sheet_closes == 1);
    g_free(sheet_copy);
    g_free(sheet_saved);
}
