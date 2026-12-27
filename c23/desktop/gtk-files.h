#include "gtk-files-provider.h"

static void conversation_scroll(const Json *args);

static gboolean files_draw(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    const char *id = ex_text(i);
    GdkPixbuf *image = files.photo;
    if (strcmp(ex_id(i), "photo")) {
        if (g_strcmp0(g_object_get_data(G_OBJECT(w), "thumb-id"), id) ||
            GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "thumb-revision")) != files.revision) {
            GdkPixbuf *thumb = files_image(files_lookup(id));
            if (thumb) {
                int x = gdk_pixbuf_get_width(thumb), y = gdk_pixbuf_get_height(thumb);
                double ratio = 1024. / MAX(x, y);
                if (ratio < 1) {
                    GdkPixbuf *small = gdk_pixbuf_scale_simple(thumb, MAX(1, (int)(x * ratio)),
                                                              MAX(1, (int)(y * ratio)), GDK_INTERP_BILINEAR);
                    g_object_unref(thumb);
                    thumb = small;
                }
            }
            g_object_set_data_full(G_OBJECT(w), "thumb-id", g_strdup(id), g_free);
            g_object_set_data(G_OBJECT(w), "thumb-revision", GINT_TO_POINTER(files.revision));
            g_object_set_data_full(G_OBJECT(w), "thumb", thumb, g_object_unref);
        }
        image = g_object_get_data(G_OBJECT(w), "thumb");
    } else if (g_strcmp0(id, files.photo_id)) return FALSE;
    if (!image) return FALSE;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int x = gdk_pixbuf_get_width(image), y = gdk_pixbuf_get_height(image);
    double scale = MIN(width / (double)x, height / (double)y);
    cairo_translate(cr, (width - x * scale) / 2, (height - y * scale) / 2);
    cairo_scale(cr, scale, scale);
    gdk_cairo_set_source_pixbuf(cr, image, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    cairo_rectangle(cr, 0, 0, x, y);
    cairo_fill(cr);
    return TRUE;
}

static void files_read_link(GtkButton *button, gpointer data) {
    (void)button;
    if (ex_press(GPOINTER_TO_INT(data))) refresh();
}

static void files_drag(GtkWidget *w, GdkDragContext *context, GtkSelectionData *selection,
                       guint info, guint time, gpointer data) {
    (void)w; (void)context; (void)info; (void)time;
    if (ex_visible(GPOINTER_TO_INT(data)) && files.text) gtk_selection_data_set_text(selection, files.text, -1);
}

static GtkWidget *files_link(int i) {
    GtkWidget *w = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(w), GTK_RELIEF_NONE);
    gtk_drag_source_set(w, GDK_BUTTON1_MASK, NULL, 0, GDK_ACTION_COPY);
    gtk_drag_source_add_text_targets(w);
    g_signal_connect(w, "drag-data-get", G_CALLBACK(files_drag), GINT_TO_POINTER(i));
    g_signal_connect(w, "clicked", G_CALLBACK(files_read_link), GINT_TO_POINTER(i));
    return w;
}

static void files_update(GtkWidget *w, int i) {
    if (!strcmp(ex_id(i), "drag-text")) {
        for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
            if (ex_kind(j) != EX_TEXT || !ex_visible(j)) continue;
            gtk_button_set_label(GTK_BUTTON(w), ex_text(j));
            break;
        }
    }
    if (!strcmp(ex_tag(i), "image")) gtk_widget_queue_draw(w);
    if (GTK_IS_BOX(w)) {
        gtk_box_set_spacing(GTK_BOX(w), ex_gap(i));
        if (ex_flex(i) > 0 && ex_parent(i) >= 0 && ex_kind(ex_parent(i)) == EX_COLUMN)
            gtk_widget_set_vexpand(w, TRUE);
    }
    if (GTK_IS_ENTRY(w) && *property(i, "maxlength"))
        gtk_entry_set_max_length(GTK_ENTRY(w), pixels(property(i, "maxlength")));
}

static int files_modifiers(guint state) {
    return ((state & GDK_SHIFT_MASK) ? 1 : 0) | ((state & GDK_CONTROL_MASK) ? 2 : 0) |
           ((state & GDK_MOD1_MASK) ? 4 : 0) | ((state & (GDK_META_MASK | GDK_SUPER_MASK)) ? 8 : 0);
}

static void files_menu_press(GtkButton *w, gpointer data) {
    (void)w;
    gtk_popover_popdown(GTK_POPOVER(files.popover));
    if (ex_press(GPOINTER_TO_INT(data))) refresh();
}

static bool files_context(GtkWidget *w, double x, double y) {
    int list = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "files-list")) - 1;
    int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "files-row")) - 1;
    int action = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "files-action"));
    if (list < 0 || !ex_list_bind(list, row)) return false;
    GdkRectangle point = {0, 0, 1, 1};
    gtk_widget_translate_coordinates(w, widgets[0], (int)x, (int)y, &point.x, &point.y);
    bool changed = ex_event(action, 256, "");
    ex_list_bind(list, -1);
    if (!changed) return false;
    refresh();
    // A regular selection focuses Preview. During a context click keep
    // the popover's focus until the user selects or dismisses its menu.
    if (files.focusing) {
        g_source_remove(files.focusing);
        files.focusing = 0;
        g_clear_pointer(&files.focus, g_free);
    }
    if (!files.popover) files.popover = gtk_popover_new(widgets[0]);
    GtkWidget *old = gtk_bin_get_child(GTK_BIN(files.popover));
    if (old) gtk_widget_destroy(old);
    GtkWidget *items = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(items), 6);
    gtk_container_add(GTK_CONTAINER(files.popover), items);
    for (int i = 0; i < ex_count(); ++i) {
        if (ex_kind(i) != EX_BUTTON || strcmp(ex_dom_id(ex_parent(i)), "file-actions") || !ex_visible(i)) continue;
        GtkWidget *button = gtk_button_new_with_label(ex_text(i));
        gtk_widget_set_sensitive(button, !ex_disabled(i));
        gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
        gtk_box_pack_start(GTK_BOX(items), button, FALSE, TRUE, 0);
        g_signal_connect(button, "clicked", G_CALLBACK(files_menu_press), GINT_TO_POINTER(i));
    }
    gtk_widget_show_all(items);
    gtk_popover_set_pointing_to(GTK_POPOVER(files.popover), &point);
    gtk_popover_popup(GTK_POPOVER(files.popover));
    return true;
}

static gboolean files_row_press(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)data;
    if (event->button == 3) return files_context(w, event->x, event->y);
    g_object_set_data(G_OBJECT(w), "file-modifiers", GINT_TO_POINTER(files_modifiers(event->state)));
    return FALSE;
}

static void files_record(GtkWidget *w, int list, int row, int i) {
    if (strcmp(ex_dom_id(list), "entries")) return;
    g_object_set_data_full(G_OBJECT(w), "files-id", g_strdup(ex_dom_id(i)), g_free);
    g_object_set_data(G_OBJECT(w), "files-list", GINT_TO_POINTER(list + 1));
    g_object_set_data(G_OBJECT(w), "files-row", GINT_TO_POINTER(row + 1));
    g_object_set_data(G_OBJECT(w), "files-action", GINT_TO_POINTER(i));
    g_signal_connect(w, "button-press-event", G_CALLBACK(files_row_press), NULL);
}

static GtkWidget *files_by_id(GtkWidget *w, const char *id) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (!g_strcmp0(g_object_get_data(G_OBJECT(w), "files-id"), id)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *match = NULL;
    for (GList *p = children; p && !match; p = p->next) match = files_by_id(p->data, id);
    g_list_free(children);
    return match;
}

static gboolean files_focus(gpointer data) {
    (void)data;
    GtkWidget *match = NULL;
    for (int i = 0; !match && i < ex_count(); ++i)
        if (widgets[i] && ex_visible(i) && (!strcmp(ex_dom_id(i), files.focus) || !strcmp(ex_id(i), files.focus)))
            match = widgets[i];
    if (!match) match = files_by_id(widgets[0], files.focus);
    if (match && gtk_widget_get_mapped(match)) {
        gtk_widget_set_can_focus(match, TRUE);
        gtk_widget_grab_focus(match);
    } else if (++files.attempts < 100) return G_SOURCE_CONTINUE;
    g_clear_pointer(&files.focus, g_free);
    files.focusing = 0;
    return G_SOURCE_REMOVE;
}

static void files_request_focus(const char *target) {
    if (!target || !*target) return;
    g_free(files.focus);
    files.focus = g_strdup(target);
    files.attempts = 0;
    if (!files.focusing) files.focusing = g_timeout_add(5, files_focus, NULL);
}

static const char *files_key_name(guint key) {
    switch (key) {
    case GDK_KEY_Up: return "ArrowUp";
    case GDK_KEY_Down: return "ArrowDown";
    case GDK_KEY_Left: return "ArrowLeft";
    case GDK_KEY_Right: return "ArrowRight";
    case GDK_KEY_Page_Up: return "PageUp";
    case GDK_KEY_Page_Down: return "PageDown";
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: return "Enter";
    case GDK_KEY_space: return " ";
    case GDK_KEY_Back: return "BrowserBack";
    case GDK_KEY_Forward: return "BrowserForward";
    default: return gdk_keyval_name(gdk_keyval_to_lower(key));
    }
}

static gboolean files_key(GtkWindow *window, GdkEventKey *event, gpointer data) {
    (void)data;
    static guint held;
    if (event->type == GDK_KEY_RELEASE) {
        if (held == event->keyval) held = 0;
        return FALSE;
    }
    const char *key = files_key_name(event->keyval);
    if (!key || files.choosing) return FALSE;
    GtkWidget *w = gtk_window_get_focus(window);
    int mods = files_modifiers(event->state);
    if (GTK_IS_ENTRY(w)) {
        if (!mods && (!strcmp(key, "Home") || !strcmp(key, "End") || !strcmp(key, "Enter") ||
                      !strcmp(key, "ArrowLeft") || !strcmp(key, "ArrowRight"))) return FALSE;
        if (mods == 2 && (!strcmp(key, "c") || !strcmp(key, "a"))) return FALSE;
    }
    int list = w ? GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "files-list")) - 1 : -1;
    int node = 0;
    if (list >= 0) {
        if (event->keyval == GDK_KEY_Menu || (mods == 1 && event->keyval == GDK_KEY_F10))
            return files_context(w, 20, 12);
        int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "files-row")) - 1;
        if (ex_list_bind(list, row)) node = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "files-action"));
        else list = -1;
    }
    bool handled = ex_shortcut(node, key, mods | (held == event->keyval ? 16 : 0)) && ex_prevented();
    held = event->keyval;
    if (list >= 0) ex_list_bind(list, -1);
    if (handled) { refresh(); return TRUE; }
    char binding[100];
    g_snprintf(binding, sizeof binding, "%s%s%s%s%s", mods & 2 ? "Control+" : "",
               mods & 1 ? "Shift+" : "", mods & 4 ? "Alt+" : "", mods & 8 ? "Meta+" : "", key);
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || ex_kind(i) != EX_BUTTON || !ex_visible(i) || ex_disabled(i)) continue;
        const char *keys = property(i, "aria-keyshortcuts");
        while (*keys) {
            size_t n = strcspn(keys, " ");
            if (strlen(binding) == n && !g_ascii_strncasecmp(keys, binding, n)) {
                if (ex_press(i)) refresh();
                return TRUE;
            }
            keys += n + !!keys[n];
        }
    }
    return FALSE;
}

static gboolean files_viewport(gpointer data) {
    (void)data;
    files.viewport = 0;
    if (ex_viewport(files.width, files.height, 0, EX_FINE)) refresh();
    return G_SOURCE_REMOVE;
}

static void files_allocated(GtkWidget *w, GtkAllocation *a, gpointer data) {
    (void)w;
    (void)data;
    if (files.width == a->width && files.height == a->height) return;
    files.width = a->width;
    files.height = a->height;
    if (!files.viewport) files.viewport = g_idle_add(files_viewport, NULL);
}

static void chat_setup(GtkWindow *window) {
    files.window = window;
    gtk_window_set_default_size(window, 1140, 800);
    g_signal_connect(window, "size-allocate", G_CALLBACK(files_allocated), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(files_key), NULL);
    g_signal_connect(window, "key-release-event", G_CALLBACK(files_key), NULL);
}

#ifdef EX_GTK_TEST
GtkWidget *test_files_popover(void) { return files.popover; }
#endif
