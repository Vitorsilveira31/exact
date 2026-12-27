// Common UI operations for local conversations. Payloads are data only.
// No response markup is interpreted as HTML or opened as an external URL.
#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

static void chat_attr(PangoAttrList *attrs, PangoAttribute *attr, guint start, guint end) {
    attr->start_index = start;
    attr->end_index = end;
    pango_attr_list_change(attrs, attr);
}

static void chat_markdown(GtkLabel *label, const char *source, PangoAttrList *attrs) {
    bool code = false;
    GString *out = g_string_new(NULL);
    char **lines = g_strsplit(source, "\n", -1);
    for (int i = 0; lines[i]; ++i) {
        const char *line = lines[i];
        if (g_str_has_prefix(line, "```")) { code = !code; continue; }
        if (out->len) g_string_append_c(out, '\n');
        guint start = out->len;
        if (code) {
            g_string_append(out, line);
            chat_attr(attrs, pango_attr_family_new("monospace"), start, out->len);
            continue;
        }
        size_t heading = strspn(line, "#");
        if (heading > 0 && heading <= 6 && line[heading] == ' ') line += heading + 1;
        else heading = 0;
        if (g_str_has_prefix(line, "- ") || g_str_has_prefix(line, "* ")) {
            g_string_append(out, "• ");
            line += 2;
        }
        while (*line) {
            const char *token = g_str_has_prefix(line, "**") ? "**" :
                                *line == '`' ? "`" : *line == '*' ? "*" : NULL;
            size_t width = token ? strlen(token) : 0;
            const char *end = token ? strstr(line + width, token) : NULL;
            if (!end || end == line + width) {
                g_string_append_c(out, *line++);
                continue;
            }
            guint at = out->len;
            line += width;
            g_string_append_len(out, line, end - line);
            PangoAttribute *font = width == 2 ? pango_attr_weight_new(PANGO_WEIGHT_BOLD) :
                                   *token == '`' ? pango_attr_family_new("monospace") :
                                                   pango_attr_style_new(PANGO_STYLE_ITALIC);
            chat_attr(attrs, font, at, out->len);
            line = end + width;
        }
        if (heading) {
            chat_attr(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD), start, out->len);
            chat_attr(attrs, pango_attr_scale_new(heading == 1 ? 1.6 : heading == 2 ? 1.35 : 1.15),
                      start, out->len);
        }
    }
    gtk_label_set_text(label, out->str);
    gtk_label_set_selectable(label, TRUE);
    g_string_free(out, TRUE);
    g_strfreev(lines);
}

#ifdef EX_GTK_TEST
extern void test_chat_output(const char *name, const char *text);
#else
static void save_selected(GtkNativeDialog *dialog, int response, gpointer data) {
    (void)data;
    if (response == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        const char *bytes = g_object_get_data(G_OBJECT(dialog), "content");
        GError *error = NULL;
        if (path && !g_file_set_contents_full(path, bytes, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600, &error)) {
            GtkWidget *warning = gtk_message_dialog_new(gtk_native_dialog_get_transient_for(dialog),
                GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                "%s", error->message);
            g_signal_connect_swapped(warning, "response", G_CALLBACK(gtk_widget_destroy), warning);
            gtk_widget_show(warning);
            g_clear_error(&error);
        }
        g_free(path);
    }
    g_object_unref(dialog);
}
#endif

static void chat_save(GtkWindow *window, const char *name, const char *text) {
    if (!*name || strchr(name, '/') || !strcmp(name, ".") || !strcmp(name, "..")) return;
#ifdef EX_GTK_TEST
    (void)window;
    test_chat_output(name, text);
#else
    GtkFileChooserNative *save = gtk_file_chooser_native_new("Save", window,
        GTK_FILE_CHOOSER_ACTION_SAVE, "_Save", "_Cancel");
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(save), TRUE);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(save), TRUE);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(save), name);
    g_object_set_data_full(G_OBJECT(save), "content", g_strdup(text), g_free);
    g_signal_connect(save, "response", G_CALLBACK(save_selected), NULL);
    gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(save), TRUE);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(save));
#endif
}

static void chat_copy(const char *text) {
#ifdef EX_GTK_TEST
    test_chat_output("copyText", text);
#else
    gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), text, -1);
#endif
}

#ifdef EX_LOCAL_CHAT_HOST
static gboolean chat_key(GtkWidget *window, GdkEventKey *event, gpointer data) {
    (void)window; (void)data;
    if ((event->state & GDK_CONTROL_MASK) && event->keyval == GDK_KEY_h) {
        for (int i = 0; i < ex_count(); ++i) {
            if (!ex_visible(i) || strcmp(ex_id(i), "history")) continue;
            if (ex_press(i)) refresh();
            return TRUE;
        }
    }
    if (event->keyval != GDK_KEY_Escape || !ex_event(0, 65536, "Escape")) return FALSE;
    bool handled = ex_prevented();
    refresh();
    return handled;
}

static gboolean chat_delete(GtkWidget *window, GdkEvent *event, gpointer data) {
    (void)window; (void)event; (void)data;
    if (!ex_event(0, 131072, "")) return FALSE;
    bool handled = ex_prevented();
    if (handled) refresh();
    return handled;
}

#ifndef EX_GTK_TEST
static gboolean chat_quit(gpointer window) {
    gtk_widget_destroy(window);
    return G_SOURCE_REMOVE;
}
#endif

static void chat_limit(GtkTextBuffer *buffer, GtkTextIter *at, char *text, int size, gpointer data) {
    (void)at;
    if (rendering || size <= 0) return;
    int max = GPOINTER_TO_INT(data);
    if (gtk_text_buffer_get_char_count(buffer) + g_utf8_strlen(text, size) > max)
        g_signal_stop_emission_by_name(buffer, "insert-text");
}

static gboolean chat_placeholder(GtkWidget *w, cairo_t *cr, gpointer data) {
    if (gtk_text_buffer_get_char_count(gtk_text_view_get_buffer(GTK_TEXT_VIEW(w)))) return FALSE;
    PangoLayout *layout = gtk_widget_create_pango_layout(w, ex_placeholder(GPOINTER_TO_INT(data)));
    GdkRGBA ink;
    gtk_style_context_get_color(gtk_widget_get_style_context(w), gtk_widget_get_state_flags(w), &ink);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, .6);
    cairo_move_to(cr, 4, 3);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    return FALSE;
}

static void chat_follow(GtkAdjustment *y, gpointer data) {
    (void)data;
    double max = gtk_adjustment_get_upper(y) - gtk_adjustment_get_page_size(y);
    double *previous = g_object_get_data(G_OBJECT(y), "previous-end");
    if (!previous) {
        previous = g_new0(double, 1);
        g_object_set_data_full(G_OBJECT(y), "previous-end", previous, g_free);
    }
    if (gtk_adjustment_get_value(y) >= *previous - 2) gtk_adjustment_set_value(y, max);
    *previous = max;
}

static void chat_setup(GtkWindow *window) {
    gtk_window_set_default_size(window, 920, 770);
    g_signal_connect(window, "delete-event", G_CALLBACK(chat_delete), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(chat_key), NULL);
    for (int i = 0; i < ex_count(); ++i) {
        GtkWidget *w = widgets[i];
        if (!w) continue;
        if (GTK_IS_TEXT_VIEW(w)) {
            int max = pixels(property(i, "maxlength"));
            if (max) g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(w)), "insert-text",
                                      G_CALLBACK(chat_limit), GINT_TO_POINTER(max));
            g_signal_connect_after(w, "draw", G_CALLBACK(chat_placeholder), GINT_TO_POINTER(i));
        }
        if (!strcmp(property(i, "scrollFollowEnd"), "true")) {
            GtkWidget *frame = gtk_widget_get_ancestor(w, GTK_TYPE_SCROLLED_WINDOW);
            if (frame) g_signal_connect(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(frame)),
                                        "changed", G_CALLBACK(chat_follow), NULL);
        }
    }
}
#endif

#ifdef EX_CHAT_HISTORY_HOST
#include "gtk-conversation.h"
#endif

#ifdef EX_PLAYER_HOST
#include "gtk-player.h"
#endif

#ifdef EX_FILES_HOST
#include "gtk-files.h"
#endif

#ifdef EX_SHEET_HOST
#include "gtk-sheet.h"
#endif

static void chat_effects(void) {
    static bool started;
    GtkWindow *window = GTK_WINDOW(gtk_widget_get_toplevel(widgets[0]));
    if (!started) {
        started = true;
        chat_setup(window);
    }
#ifdef EX_PLAYER_HOST
    player_apply();
    char *target = g_strdup(ex_take_focus_id());
#elif defined(EX_FILES_HOST)
    files_schedule();
    char *target = g_strdup(ex_take_focus_id());
#elif defined(EX_SHEET_HOST)
    sheet_schedule();
    char *target = g_strdup(ex_take_focus_id());
#else
    int target = ex_take_focus_target();
    if (target >= 0 && target < ex_count() && ex_visible(target) && widgets[target]) {
        gtk_widget_set_can_focus(widgets[target], TRUE);
        gtk_widget_grab_focus(widgets[target]);
    }
#endif
    while (*ex_effect_kind()) {
        static Document doc;
        const char *kind = ex_effect_kind();
        const char *args = ex_effect_args();
        const Json *object = json_read(&doc, args, strlen(args));
        const char *text = json_text(json_member(object, "text"));
        if (object && !strcmp(kind, "saveFile"))
            chat_save(window, json_text(json_member(object, "suggestedName")), text);
        else if (object && !strcmp(kind, "copyText")) chat_copy(text);
#if defined(EX_CHAT_HISTORY_HOST) || defined(EX_PLAYER_HOST) || defined(EX_FILES_HOST) || defined(EX_SHEET_HOST)
        else if (object && !strcmp(kind, "scrollIntoView")) conversation_scroll(object);
#endif
#ifdef EX_SHEET_HOST
        else if (object && !strcmp(kind, "setRangeText")) sheet_set_draft(object);
        else if (!strcmp(kind, "close")) sheet_quit();
#endif
#ifdef EX_PLAYER_HOST
        else if (!strcmp(kind, "openPlaylist"))
            g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, player_choose, g_object_ref(window), g_object_unref);
        else if (object && !strcmp(kind, "fastSeek") && media.node >= 0 &&
                 !strcmp(json_text(json_member(object, "id")), ex_dom_id(media.node)))
            player_seek(json_num(json_member(object, "seconds")), media.rate);
#endif
#ifdef EX_CHAT_HISTORY_HOST
        else if (!strcmp(kind, "openDocument"))
            g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, conversation_choose, g_object_ref(window), g_object_unref);
#endif
#ifdef EX_LOCAL_CHAT_HOST
        else if (!strcmp(kind, "close")) {
#ifdef EX_GTK_TEST
            test_chat_output("close", "");
#else
            g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, chat_quit, g_object_ref(window), g_object_unref);
#endif
        }
#endif
        ex_effect_pop();
    }
#ifdef EX_PLAYER_HOST
    player_request_focus(target);
    g_free(target);
#elif defined(EX_FILES_HOST)
    files_request_focus(target);
    g_free(target);
#elif defined(EX_SHEET_HOST)
    sheet_focus(target);
    g_free(target);
#endif
}
