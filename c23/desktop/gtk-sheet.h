// Sheet's formulas and sort order are implemented by the original app.ts.
// JavaScriptCore evaluates the build-time module once. Cell data is always
// passed as JSON or native strings, never appended to the program.
#include <sheet-js.h>
#include <jsc/jsc.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <glib/gstdio.h>

enum { SHEET_INPUT = 65536, SHEET_OUTPUT = 4194304, SHEET_DRAFT = 4096 };

static struct {
    JSCContext *context;
    JSCValue *module;
    GtkWindow *window;
    guint scheduled, viewport, draft, closing;
    int width, height;
    bool open, choosing;
    char *replacement;
} sheet;

static void conversation_scroll(const Json *args);
static void sheet_schedule(void);

static bool sheet_start(void) {
    sheet.context = jsc_context_new();
    if (!sheet.context) return false;
    JSCValue *run = jsc_context_evaluate(sheet.context, sheet_js, sizeof sheet_js - 1);
    g_clear_object(&run);
    if (jsc_context_get_exception(sheet.context)) return false;
    sheet.module = jsc_context_get_value(sheet.context, "exactSheet");
    return sheet.module && jsc_value_is_object(sheet.module);
}

static char *sheet_call(int slot, const char *json) {
    if (!sheet.module || !json || (slot != 1 && slot != 2)) return NULL;
    JSCValue *function = jsc_value_object_get_property(sheet.module, slot == 1 ? "calculate" : "sortRows");
    JSCValue *args = jsc_value_new_from_json(sheet.context, json);
    char *text = NULL;
    if (args && jsc_value_is_array(args) && function && jsc_value_is_function(function)) {
        JSCValue *params[5] = {0};
        int count = slot == 1 ? 5 : 1;
        for (int i = 0; i < count; ++i) params[i] = jsc_value_object_get_property_at_index(args, i);
        JSCValue *result = jsc_value_function_callv(function, count, params);
        if (result && !jsc_context_get_exception(sheet.context)) text = jsc_value_to_json(result, 0);
        g_clear_object(&result);
        for (int i = 0; i < count; ++i) g_clear_object(&params[i]);
    }
    g_clear_object(&args);
    g_clear_object(&function);
    if (jsc_context_get_exception(sheet.context)) jsc_context_clear_exception(sheet.context);
    return text;
}

static char *sheet_source(const char *path) {
    if (!sheet.module) return NULL;
    JSCValue *content = NULL;
    bool csv = false;
    if (!path) {
        content = jsc_value_object_get_property(sheet.module, "stock");
    } else {
        const char *suffix = strrchr(path, '.');
        if (!suffix || !g_path_is_absolute(path)) return NULL;
        csv = !g_ascii_strcasecmp(suffix, ".csv");
        if (!csv && g_ascii_strcasecmp(suffix, ".tsv")) return NULL;
        int fd = g_open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0);
        if (fd < 0) return NULL;
        struct stat st;
        if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= 0 && st.st_size <= SHEET_INPUT) {
            char *bytes = g_malloc(SHEET_INPUT + 1);
            int n = 0;
            while (n <= SHEET_INPUT) {
                ssize_t got = read(fd, bytes + n, SHEET_INPUT + 1 - n);
                if (got < 0 && errno == EINTR) continue;
                if (got < 0) n = -1;
                if (got <= 0) break;
                n += (int)got;
            }
            if (n == st.st_size && g_utf8_validate(bytes, n, NULL)) {
                bytes[n] = 0;
                content = jsc_value_new_string(sheet.context,
                    g_str_has_prefix(bytes, "\xef\xbb\xbf") ? bytes + 3 : bytes);
            }
            g_free(bytes);
        }
        close(fd);
    }
    if (!content || !jsc_value_is_string(content)) { g_clear_object(&content); return NULL; }
    JSCValue *input = jsc_value_new_object(sheet.context, NULL, NULL);
    JSCValue *kind = jsc_value_new_boolean(sheet.context, csv);
    jsc_value_object_set_property(input, "text", content);
    jsc_value_object_set_property(input, "csv", kind);
    char *result = jsc_value_to_json(input, 0);
    g_object_unref(kind);
    g_object_unref(content);
    g_object_unref(input);
    return result;
}

static void sheet_reply(int slot, int token, char *text) {
    size_t size = text ? strlen(text) : 0;
    if (size > SHEET_OUTPUT) size = 0;
    bool changed = ex_sheet_reply(slot, token, size ? text : NULL, (int)size);
    g_free(text);
    if (changed) refresh();
    else sheet_schedule();
}

#ifdef EX_GTK_TEST
char *test_sheet_source(const char *path) { return sheet_source(path); }
char *test_sheet_call(int slot, const char *args) { return sheet_call(slot, args); }
#else
static void sheet_chosen(GtkNativeDialog *dialog, int response, gpointer data) {
    sheet.choosing = false;
    if (gtk_native_dialog_get_transient_for(dialog)) {
        char *path = response == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog)) : NULL;
        sheet_reply(0, GPOINTER_TO_INT(data), sheet_source(path));
        g_free(path);
    }
    g_object_unref(dialog);
}

static void sheet_chooser(int token) {
    sheet.choosing = true;
    GtkFileChooserNative *open = gtk_file_chooser_native_new("Open a CSV or TSV", sheet.window,
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Open", "_Use Stock.tsv");
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(open), TRUE);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "CSV and TSV");
    const char *patterns[] = {"*.csv", "*.CSV", "*.tsv", "*.TSV"};
    for (unsigned i = 0; i < G_N_ELEMENTS(patterns); ++i) gtk_file_filter_add_pattern(filter, patterns[i]);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(open), filter);
    g_signal_connect(open, "response", G_CALLBACK(sheet_chosen), GINT_TO_POINTER(token));
    gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(open), TRUE);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(open));
}
#endif

static gboolean sheet_work(gpointer data) {
    (void)data;
    sheet.scheduled = 0;
    for (int slot = 0; slot < 3; ++slot) {
        int token = ex_sheet_token(slot);
        if (token <= 0) continue;
#ifndef EX_GTK_TEST
        if (slot == 0 && sheet.open) {
            sheet_chooser(token);
            return G_SOURCE_REMOVE;
        }
#endif
        char *text = slot ? sheet_call(slot, ex_sheet_args(slot)) : sheet_source(NULL);
        sheet_reply(slot, token, text);
        break;
    }
    return G_SOURCE_REMOVE;
}

static void sheet_schedule(void) {
    if (sheet.scheduled || sheet.choosing) return;
    for (int slot = 0; slot < 3; ++slot) {
        if (ex_sheet_token(slot) <= 0) continue;
        sheet.scheduled = g_idle_add(sheet_work, NULL);
        break;
    }
}

static int sheet_node(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (widgets[i] && ex_visible(i) && (!strcmp(id, ex_dom_id(i)) || !strcmp(id, ex_id(i)))) return i;
    return -1;
}

static void sheet_focus(const char *target) {
    if (!target || !*target) return;
    int i = sheet_node(target);
    if (i < 0) return;
    gtk_widget_set_can_focus(widgets[i], TRUE);
    gtk_widget_grab_focus(widgets[i]);
}

static gboolean sheet_replace(gpointer data) {
    (void)data;
    sheet.draft = 0;
    int index = sheet_node("draft");
    if (index >= 0 && GTK_IS_TEXT_VIEW(widgets[index]) && ex_input(index, sheet.replacement)) {
        refresh();
        GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets[index]));
        GtkTextIter end;
        gtk_text_buffer_get_end_iter(buffer, &end);
        gtk_text_buffer_place_cursor(buffer, &end);
        gtk_widget_grab_focus(widgets[index]);
    }
    g_clear_pointer(&sheet.replacement, g_free);
    return G_SOURCE_REMOVE;
}

static void sheet_set_draft(const Json *args) {
    // editCell replaces the entire bounded field and moves the caret
    // to its end. Apply it once after the current effects are drained.
    if (strcmp(json_text(json_member(args, "id")), "draft")) return;
    g_free(sheet.replacement);
    sheet.replacement = g_strdup(json_text(json_member(args, "text")));
    if (!sheet.draft) sheet.draft = g_idle_add(sheet_replace, NULL);
}

static void sheet_limit(GtkTextBuffer *buffer, GtkTextIter *at, char *text, int n, gpointer data) {
    (void)at;
    (void)data;
    if (rendering) return;
    char *value = buffer_text(buffer);
    if (g_utf8_strlen(value, -1) + g_utf8_strlen(text, n) > SHEET_DRAFT)
        g_signal_stop_emission_by_name(buffer, "insert-text");
    g_free(value);
}

static gboolean sheet_hint(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (*ex_text(i) || gtk_widget_has_focus(w)) return FALSE;
    PangoLayout *layout = gtk_widget_create_pango_layout(w, ex_placeholder(i));
    cairo_set_source_rgba(cr, .45, .48, .53, .9);
    cairo_move_to(cr, 6, 6);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    return FALSE;
}

// A 40-pixel row number and equal-width visible columns share the same
// boundaries in the fixed header and each recycled row.
static void sheet_allocate(GtkWidget *row, GtkAllocation *allocation, gpointer data) {
    (void)data;
    GList *items = gtk_container_get_children(GTK_CONTAINER(row));
    int columns = -1;
    for (GList *it = items; it; it = it->next) if (gtk_widget_get_visible(it->data)) ++columns;
    int space = allocation->width - 40 - columns;
    if (columns > 0 && space >= columns) {
        int index = 0;
        for (GList *it = items; it; it = it->next) {
            GtkWidget *w = it->data;
            if (!gtk_widget_get_visible(w)) continue;
            GtkAllocation child;
            gtk_widget_get_allocation(w, &child);
            child.x = allocation->x + (index ? 40 + index + (index - 1) * space / columns : 0);
            child.width = index ? index * space / columns - (index - 1) * space / columns : 40;
            gtk_widget_size_allocate(w, &child);
            ++index;
        }
    }
    g_list_free(items);
}

static void sheet_update(GtkWidget *w, int i) {
    if (!strcmp(ex_id(i), "all") && !g_object_get_data(G_OBJECT(w), "sheet-head")) {
        g_object_set_data(G_OBJECT(w), "sheet-head", GINT_TO_POINTER(1));
        g_signal_connect_after(gtk_widget_get_parent(w), "size-allocate", G_CALLBACK(sheet_allocate), NULL);
    }
    if (g_str_has_prefix(ex_id(i), "column-") || !strcmp(ex_id(i), "all")) gtk_widget_set_can_focus(w, FALSE);

    if (!strcmp(ex_id(i), "draft") && GTK_IS_TEXT_VIEW(w) && !g_object_get_data(G_OBJECT(w), "sheet-input")) {
        g_object_set_data(G_OBJECT(w), "sheet-input", GINT_TO_POINTER(1));
        GtkTextView *view = GTK_TEXT_VIEW(w);
        gtk_text_view_set_accepts_tab(view, FALSE);
        g_signal_connect(gtk_text_view_get_buffer(view), "insert-text", G_CALLBACK(sheet_limit), NULL);
        g_signal_connect_after(w, "draw", G_CALLBACK(sheet_hint), GINT_TO_POINTER(i));
    }
    if (GTK_IS_BOX(w) && !strcmp(ex_id(i), "selection")) gtk_widget_set_can_focus(w, TRUE);
}

static int sheet_modifiers(guint state) {
    return ((state & GDK_SHIFT_MASK) ? 1 : 0) | ((state & GDK_CONTROL_MASK) ? 2 : 0) |
           ((state & GDK_MOD1_MASK) ? 4 : 0) | ((state & (GDK_META_MASK | GDK_SUPER_MASK)) ? 8 : 0);
}

static gboolean sheet_button(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)data;
    g_object_set_data(G_OBJECT(w), "cell-modifiers", GINT_TO_POINTER(sheet_modifiers(event->state)));
    return FALSE;
}

static const char *sheet_key_name(guint key) {
    switch (key) {
    case GDK_KEY_Up: return "ArrowUp";
    case GDK_KEY_Down: return "ArrowDown";
    case GDK_KEY_Left: return "ArrowLeft";
    case GDK_KEY_Right: return "ArrowRight";
    case GDK_KEY_Page_Up: return "PageUp";
    case GDK_KEY_Page_Down: return "PageDown";
    case GDK_KEY_space: return " ";
    case GDK_KEY_KP_Enter: case GDK_KEY_Return: return "Enter";
    default: return gdk_keyval_name(gdk_keyval_to_lower(key));
    }
}

static gboolean sheet_key(GtkWindow *window, GdkEventKey *event, gpointer data) {
    (void)data;
    GtkWidget *focus = gtk_window_get_focus(window);
    const char *key = sheet_key_name(event->keyval);
    if (!key) return FALSE;
    int mods = sheet_modifiers(event->state);
    if (GTK_IS_TEXT_VIEW(focus) && mods == 2 && !strcmp(key, "Enter")) {
        int apply = sheet_node("commit");
        if (apply >= 0 && !ex_disabled(apply) && ex_press(apply)) refresh();
        return TRUE;
    }
    if ((GTK_IS_TEXT_VIEW(focus) || GTK_IS_ENTRY(focus)) &&
        strcmp(key, "Escape") && strcmp(key, "F3") && strcmp(key, "F5") &&
        !(mods == 2 && !strcmp(key, "f")) && !(mods == 3 && !strcmp(key, "s"))) return FALSE;
    if (ex_shortcut(0, key, mods) && (ex_prevented() || !strcmp(key, "Escape"))) {
        refresh();
        return TRUE;
    }
    if (mods & 12) return FALSE;
    char action[64];
    g_snprintf(action, sizeof action, "%s%s%s", mods & 2 ? "Control+" : "", mods & 1 ? "Shift+" : "", key);
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || ex_kind(i) != EX_BUTTON || !ex_visible(i) || ex_disabled(i)) continue;
        if (!g_ascii_strcasecmp(property(i, "aria-keyshortcuts"), action)) {
            if (ex_press(i)) refresh();
            return TRUE;
        }
    }
    return FALSE;
}

static gboolean sheet_delete(GtkWidget *window, GdkEvent *event, gpointer data) {
    (void)window;
    (void)event;
    (void)data;
    bool changed = ex_event(0, 131072, "");
    bool prevent = changed && ex_prevented();
    if (changed) refresh();
    return prevent;
}

#ifndef EX_GTK_TEST
static gboolean sheet_destroy(gpointer data) {
    (void)data;
    sheet.closing = 0;
    gtk_widget_destroy(GTK_WIDGET(sheet.window));
    return G_SOURCE_REMOVE;
}
#endif

static void sheet_quit(void) {
#ifdef EX_GTK_TEST
    test_chat_output("close", "");
#else
    if (!sheet.closing) sheet.closing = g_idle_add(sheet_destroy, NULL);
#endif
}

static gboolean sheet_viewport(gpointer data) {
    (void)data;
    sheet.viewport = 0;
    if (ex_viewport(sheet.width, sheet.height, 0, EX_FINE)) refresh();
    return G_SOURCE_REMOVE;
}

static void sheet_allocated(GtkWidget *window, GtkAllocation *a, gpointer data) {
    (void)window;
    (void)data;
    if (a->width == sheet.width && a->height == sheet.height) return;
    sheet.width = a->width;
    sheet.height = a->height;
    if (!sheet.viewport) sheet.viewport = g_idle_add(sheet_viewport, NULL);
}

static void chat_setup(GtkWindow *window) {
    sheet.window = window;
    if (!sheet_start()) g_printerr("Could not start the Sheet calculation engine.\n");
    gtk_window_set_default_size(window, 1100, 800);
    g_signal_connect(window, "size-allocate", G_CALLBACK(sheet_allocated), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(sheet_key), NULL);
    g_signal_connect(window, "delete-event", G_CALLBACK(sheet_delete), NULL);
}

static void sheet_close(void) {
    if (sheet.scheduled) g_source_remove(sheet.scheduled);
    if (sheet.draft) g_source_remove(sheet.draft);
    if (sheet.viewport) g_source_remove(sheet.viewport);
    if (sheet.closing) g_source_remove(sheet.closing);
    g_free(sheet.replacement);
    g_clear_object(&sheet.module);
    g_clear_object(&sheet.context);
}
