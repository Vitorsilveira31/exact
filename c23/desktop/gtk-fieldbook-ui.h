#include "gtk-fieldbook-layout.h"

// Keep the original Markdown source in the GtkTextBuffer even in preview.
// Hidden ranges remove delimiters only from the rendered text. No links
// are opened, and no content is passed through an HTML renderer.
static void book_tag(GtkTextBuffer *buffer, const char *tag, const char *source,
                     const char *start, const char *end) {
    if (start >= end) return;
    GtkTextIter a, b;
    gtk_text_buffer_get_iter_at_offset(buffer, &a, g_utf8_pointer_to_offset(source, start));
    gtk_text_buffer_get_iter_at_offset(buffer, &b, gtk_text_iter_get_offset(&a) +
                                                   g_utf8_pointer_to_offset(start, end));
    gtk_text_buffer_apply_tag_by_name(buffer, tag, &a, &b);
}

static void book_preview(GtkTextBuffer *buffer, const char *source) {
    if (!g_strcmp0(g_object_get_data(G_OBJECT(buffer), "preview-source"), source)) return;
    g_object_set_data_full(G_OBJECT(buffer), "preview-source", g_strdup(source), g_free);
    if (!gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(buffer), "marker")) {
        gtk_text_buffer_create_tag(buffer, "marker", "invisible", TRUE, NULL);
        gtk_text_buffer_create_tag(buffer, "strong", "weight", PANGO_WEIGHT_BOLD, NULL);
        gtk_text_buffer_create_tag(buffer, "em", "style", PANGO_STYLE_ITALIC, NULL);
        gtk_text_buffer_create_tag(buffer, "mono", "family", "monospace", NULL);
        gtk_text_buffer_create_tag(buffer, "h1", "scale", 1.6, "weight", PANGO_WEIGHT_BOLD, NULL);
        gtk_text_buffer_create_tag(buffer, "h2", "scale", 1.3, "weight", PANGO_WEIGHT_BOLD, NULL);
        gtk_text_buffer_create_tag(buffer, "quote", "left-margin", 14, "style", PANGO_STYLE_ITALIC, NULL);
    }
    bool code = false;
    for (const char *line = source; *line; ) {
        const char *end = line + strcspn(line, "\n");
        const char *at = line;
        if (g_str_has_prefix(line, "```")) {
            code = !code;
            book_tag(buffer, "marker", source, at, end + (*end != 0));
        } else if (code) {
            book_tag(buffer, "mono", source, at, end);
        } else {
            size_t level = strspn(at, "#");
            if (level && level <= 6 && at[level] == ' ') {
                book_tag(buffer, "marker", source, at, at + level + 1);
                at += level + 1;
                book_tag(buffer, level == 1 ? "h1" : "h2", source, at, end);
            }
            if (g_str_has_prefix(at, "> ")) {
                book_tag(buffer, "marker", source, at, at + 2);
                book_tag(buffer, "quote", source, at + 2, end);
                at += 2;
            }
            while (at < end) {
                const char *token = g_str_has_prefix(at, "**") ? "**" :
                                    *at == '*' ? "*" : *at == '`' ? "`" : NULL;
                if (!token) { ++at; continue; }
                int size = strlen(token);
                const char *close = g_strstr_len(at + size, end - at - size, token);
                if (!close || close == at + size) { at += size; continue; }
                book_tag(buffer, "marker", source, at, at + size);
                book_tag(buffer, size == 2 ? "strong" : *token == '`' ? "mono" : "em",
                         source, at + size, close);
                book_tag(buffer, "marker", source, close, close + size);
                at = close + size;
            }
        }
        line = end + (*end != 0);
    }
}

// The workspace keeps drag preferences separate from the fitted values
// published to the Contract. Shrinking a window must not erase a choice.
enum { BOOK_SIDEBAR, BOOK_LIST, BOOK_SPLITS, BOOK_EDITOR_MIN = 420 };
static struct {
    int node[BOOK_SPLITS], defaults[BOOK_SPLITS], preferred[BOOK_SPLITS];
    int available;
    GtkRange *target;
    double initial;
} divider;

static int book_binding(int node) {
    if (!strcmp(ex_id(node), "sidebar-size")) return BOOK_SIDEBAR;
    if (!strcmp(ex_id(node), "list-size")) return BOOK_LIST;
    return -1;
}

static int book_minimum(int slot) {
    GtkRange *range = GTK_RANGE(widgets[divider.node[slot]]);
    return (int)gtk_adjustment_get_lower(gtk_range_get_adjustment(range));
}

static bool book_publish_width(int node, int width) {
    if ((int)number(ex_text(node), 0) == width) return false;
    char text[32];
    g_snprintf(text, sizeof text, "%d", width);
    return ex_input(node, text);
}

// Borrow from the pane next to the editor first, up to the range minima.
// The list's border is outside its range value, as in the GTK 4 splitter.
static void book_fit_widths(int available) {
    if (available <= 1 || ex_dialog() >= 0) return;
    divider.available = available;
    int deficit = BOOK_EDITOR_MIN - available;
    for (int k = 0; k < BOOK_SPLITS; ++k) deficit += divider.preferred[k];
    bool changed = false;
    for (int k = BOOK_SPLITS - 1; k >= 0; --k) {
        int width = divider.preferred[k];
        int reduce = CLAMP(deficit, 0, width - book_minimum(k));
        deficit -= reduce;
        changed |= book_publish_width(divider.node[k], width - reduce);
    }
    if (changed) refresh();
}

static gboolean book_fit_idle(gpointer data) {
    library.fit_idle = 0;
    GtkWidget *viewport = data;
    if (gtk_widget_get_mapped(viewport)) book_fit_widths(gtk_widget_get_allocated_width(viewport));
    return G_SOURCE_REMOVE;
}

static void book_resize(GtkWidget *viewport, GtkAllocation *a, gpointer data) {
    (void)data;
    // GtkBox ignores a new size request during allocation. Coalesce resize
    // notifications and read the final viewport, even if the root scrolls.
    if (!library.fit_idle && a->width != divider.available && ex_dialog() < 0)
        library.fit_idle = g_idle_add_full(G_PRIORITY_HIGH_IDLE, book_fit_idle, g_object_ref(viewport), g_object_unref);
}

static void book_size_change(GtkRange *scale, gpointer data) {
    if (rendering) return;
    int node = GPOINTER_TO_INT(data), slot = book_binding(node);
    int requested = (int)gtk_range_get_value(scale);
    if (slot < 0 || divider.available <= 1) {
        if (book_publish_width(node, requested)) refresh();
        return;
    }
    int other = divider.node[slot == BOOK_LIST ? BOOK_SIDEBAR : BOOK_LIST];
    int limit = divider.available - (int)number(ex_text(other), 0) - BOOK_EDITOR_MIN;
    int width = MIN(requested, MAX(book_minimum(slot), limit));
    divider.preferred[slot] = width;
    if (requested != width) {
        gtk_range_set_value(scale, width);
        return;
    }
    if (book_publish_width(node, width)) refresh();
}

static GtkWidget *book_scale(int i) {
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
        number(property(i, "min"), 1), number(property(i, "max"), 1000), 1);
    gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
    gtk_range_set_round_digits(GTK_RANGE(scale), 0);
    int slot = book_binding(i);
    if (slot >= 0) {
        divider.node[slot] = i;
        divider.preferred[slot] = divider.defaults[slot] = (int)number(ex_text(i), 0);
    }
    gtk_widget_set_opacity(scale, 0);
    g_signal_connect(scale, "value-changed", G_CALLBACK(book_size_change), GINT_TO_POINTER(i));
    return scale;
}

static void book_limit(GtkTextBuffer *buffer, GtkTextIter *at, char *text, int size, gpointer data) {
    (void)at;
    (void)data;
    if (rendering) return;
    char *value = buffer_text(buffer);
    if (strlen(value) + (size < 0 ? strlen(text) : (size_t)size) > 16384)
        g_signal_stop_emission_by_name(buffer, "insert-text");
    g_free(value);
}

static gboolean book_placeholder(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (*ex_text(i) || !*ex_placeholder(i) || gtk_widget_has_focus(w)) return FALSE;
    PangoLayout *layout = gtk_widget_create_pango_layout(w, ex_placeholder(i));
    cairo_set_source_rgba(cr, .45, .46, .50, .9);
    cairo_move_to(cr, 3, 3);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    return FALSE;
}

// Draw the authored field box under the native control. At high
// density the sampled border extends outside the native entry.
static void book_search_frame(cairo_t *cr, GtkWidget *root) {
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i) || strcmp(ex_id(i), "search-input")) continue;
        int x, y, border = pixels(property(i, "border-width"));
        if (!gtk_widget_translate_coordinates(widgets[i], root, 0, 0, &x, &y)) return;
        int width = gtk_widget_get_allocated_width(widgets[i]);
        int height = ex_height(i) + 2 * border, radius = pixels(property(i, "border-radius"));
        GdkRGBA edge, fill;
        if (border <= 0 || width <= 2 * border || height <= 2 * border ||
            !paint_color(i, property(i, "border-color"), &edge) ||
            !paint_color(i, property(i, "background-color"), &fill)) return;
        cairo_save(cr);
        cairo_translate(cr, x, y);
        scene_outline(cr, width, height, radius);
        gdk_cairo_set_source_rgba(cr, &edge);
        cairo_fill(cr);
        cairo_translate(cr, border, border);
        scene_outline(cr, width - 2 * border, height - 2 * border, radius - border);
        gdk_cairo_set_source_rgba(cr, &fill);
        cairo_fill(cr);
        cairo_restore(cr);
        return;
    }
}

// The native entry paints at least 34px high. Deduct overflow from
// the bottom inset so the divider stays on its Contract baseline.
static void book_search(GtkWidget *w, int i) {
    if (g_object_get_data(G_OBJECT(w), "book-search")) return;
    g_object_set_data(G_OBJECT(w), "book-search", GINT_TO_POINTER(1));
    if (ex_font_size(i)) {
        GString *css = g_string_new(NULL);
        g_string_append_printf(css, "entry.native-field {font-size:%dpx;", ex_font_size(i));
        GdkRGBA ink;
        int source = i;
        while (source >= 0 && !*ex_color(source)) source = ex_parent(source);
        if (system_dark && source >= 0 && paint_color(source, ex_color(source), &ink))
            add_color(css, "color", &ink);
        g_string_append_c(css, '}');
        book_style(w, css->str);
        g_string_free(css, TRUE);
    }
    int row = ex_parent(i), header = row >= 0 ? ex_parent(row) : -1;
    if (header < 0 || !widgets[header] || !ex_height(i)) return;
    int inset = pixels(property(header, "padding-bottom"));
    int content = ex_height(i) + 2 * pixels(property(i, "border-width"));
    if (content < 34 && inset > 0) {
        g_autofree char *css = g_strdup_printf("box { padding-bottom:%dpx; }", MAX(0, inset + content - 34));
        book_style(widgets[header], css);
    }
}

static void book_update(GtkWidget *w, int i) {
    book_layout(w, i);
    if (GTK_IS_ENTRY(w) && !strcmp(ex_tag(i), "search")) book_search(w, i);
    int parent = ex_parent(i);
    if (GTK_IS_LABEL(w) && parent >= 0 && i > parent + 1 && ex_kind(parent) == EX_ROW &&
        !strcmp(property(parent, "align-items"), "center")) {
        int pane = parent;
        while (ex_parent(pane) > 0) pane = ex_parent(pane);
        if (!strcmp(ex_id(pane), "note-list-pane")) gtk_widget_set_margin_top(w, 1);
    }
    if (GTK_IS_TEXT_VIEW(w)) {
        GtkTextView *view = GTK_TEXT_VIEW(w);
        GtkTextBuffer *buffer = gtk_text_view_get_buffer(view);
        if (!g_object_get_data(G_OBJECT(w), "book-editor")) {
            g_object_set_data(G_OBJECT(w), "book-editor", GINT_TO_POINTER(1));
            gtk_text_view_set_pixels_below_lines(view, 4);
            gtk_text_view_set_pixels_inside_wrap(view, 4);
            g_signal_connect(buffer, "insert-text", G_CALLBACK(book_limit), NULL);
            g_signal_connect_after(w, "draw", G_CALLBACK(book_placeholder), GINT_TO_POINTER(i));
        }
        gtk_text_view_set_editable(view, strcmp(property(i, "readonly"), "true") != 0);
        if (!strcmp(ex_id(i), "markdown-preview")) book_preview(buffer, ex_text(i));
    }
    if (GTK_IS_RANGE(w)) gtk_range_set_value(GTK_RANGE(w), number(ex_text(i), 0));
    if (GTK_IS_LAYOUT(w) && ex_list_end(i)) {
        gtk_widget_set_vexpand(w, TRUE);
        gtk_widget_set_hexpand(w, TRUE);
        gtk_widget_set_margin_start(w, ex_padding_x(i));
        gtk_widget_set_margin_end(w, ex_padding_x(i));
    }
    if (!strcmp(ex_id(i), "sidebar") || !strcmp(ex_id(i), "note-list-pane"))
        gtk_widget_set_size_request(w, ex_width(i), -1);
    if (!strcmp(ex_id(i), "empty-list") || !strcmp(ex_id(i), "empty-editor")) {
        // Round centered origins up and account for the list pane's
        // trailing divider in the adjoining editor's content width.
        gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
        gtk_widget_set_margin_top(w, 1);
        if (!strcmp(ex_id(i), "empty-editor")) gtk_widget_set_margin_end(w, 1);
        else gtk_widget_set_margin_start(w, 1);
    }
    if (!strcmp(ex_tag(i), "dialog") && !strcmp(ex_id(i), "new-entry-sheet"))
        gtk_widget_set_size_request(w, 448, 384);
}

// The two 1-pixel range inputs are the dividers declared in app.json.
// Capture only drags beginning at the edge of a pane. All other pointer
// sequences continue to the controls or the document text selection.
static void book_begin_divider(GtkGestureDrag *gesture, double x, double y, gpointer data) {
    (void)data;
    divider.target = NULL;
    for (int i = 0; i < ex_count() && ex_dialog() < 0; ++i) {
        bool sidebar = !strcmp(ex_id(i), "sidebar");
        if (!sidebar && strcmp(ex_id(i), "note-list-pane")) continue;
        int right, top;
        if (!gtk_widget_translate_coordinates(widgets[i], GTK_WIDGET(library.window),
                gtk_widget_get_allocated_width(widgets[i]), 0, &right, &top) || fabs(x - right) > 5) continue;
        if (y < top || y >= top + gtk_widget_get_allocated_height(widgets[i])) continue;
        int node = divider.node[sidebar ? BOOK_SIDEBAR : BOOK_LIST];
        divider.target = GTK_RANGE(widgets[node]);
        divider.initial = gtk_range_get_value(divider.target);
        gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
        return;
    }
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_DENIED);
}

static void book_move_divider(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    (void)gesture;
    (void)dy;
    (void)data;
    if (divider.target) gtk_range_set_value(divider.target, divider.initial + round(dx));
}

static void book_dividers(void) {
    GtkWidget *viewport = gtk_widget_get_ancestor(widgets[0], GTK_TYPE_VIEWPORT);
    if (!viewport || !divider.node[BOOK_LIST] || !divider.node[BOOK_SIDEBAR]) return;
    g_signal_connect_after(viewport, "size-allocate", G_CALLBACK(book_resize), NULL);
    GtkGesture *drag = gtk_gesture_drag_new(GTK_WIDGET(library.window));
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(drag), GTK_PHASE_CAPTURE);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(book_begin_divider), NULL);
    g_signal_connect(drag, "drag-update", G_CALLBACK(book_move_divider), NULL);
    g_object_set_data_full(G_OBJECT(library.window), "book-divider", drag, g_object_unref);
}

// Keep one native menu command per authored button. Commands track
// visibility, disabled state and the current accessible name.
static GtkWidget *file_menu, *view_menu, *focus_command, *book_bar;

static void book_activate(GtkMenuItem *item, gpointer data) {
    (void)item;
    book_command_press(GPOINTER_TO_INT(data));
}

static void book_reset_panes(GtkMenuItem *item, gpointer data) {
    (void)item;
    (void)data;
    memcpy(divider.preferred, divider.defaults, sizeof divider.preferred);
    book_fit_widths(divider.available);
}

static void book_focus_editor(GtkMenuItem *item, gpointer data) {
    (void)item;
    (void)data;
    GtkWidget *editor = book_editor();
    if (editor) gtk_widget_grab_focus(editor);
}

// GtkAccelLabel rounds the text baseline on X11. The native menu uses
// fractional Pango metrics and a transparent layer at display scale.
static gboolean book_menu_label(GtkWidget *w, cairo_t *dest, gpointer data) {
    (void)data;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    PangoContext *context = gtk_widget_create_pango_context(w);
    pango_cairo_context_set_font_options(context, gtk_widget_get_font_options(w));
    pango_context_set_round_glyph_positions(context, FALSE);
    cairo_set_font_options(cr, gtk_widget_get_font_options(w));
    PangoLayout *layout = pango_layout_new(context);
    pango_layout_set_text(layout, gtk_label_get_text(GTK_LABEL(w)), -1);
    int line;
    pango_layout_get_pixel_size(layout, NULL, &line);
    GdkRGBA ink;
    gtk_style_context_get_color(gtk_widget_get_style_context(w), gtk_widget_get_state_flags(w), &ink);
    gdk_cairo_set_source_rgba(cr, &ink);
    cairo_move_to(cr, 0, (height - line) / 2);
    pango_cairo_show_layout(cr, layout);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    g_object_unref(layout);
    g_object_unref(context);
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    return TRUE;
}

static GtkWidget *book_section(const char *title) {
    GtkWidget *item = gtk_menu_item_new_with_label(title);
    GtkWidget *menu = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(book_bar), item);
    GtkWidget *label = gtk_bin_get_child(GTK_BIN(item));
    label_metrics(label);
    gtk_widget_set_margin_top(label, 1);
    g_signal_connect(label, "draw", G_CALLBACK(book_menu_label), NULL);
    return menu;
}

static GtkWidget *book_shell(GtkWidget *root) {
    GtkWidget *column = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    book_bar = gtk_menu_bar_new();
    GtkCssProvider *sheet = gtk_css_provider_new();
    gtk_css_provider_load_from_data(sheet,
        ".exact menubar { font-size:10pt; background-color:@theme_bg_color; color:@theme_fg_color;"
        " border-bottom:1px solid alpha(black,.1); box-shadow:none; }"
        ".exact menubar > menuitem { padding:0 8px; min-height:26px; }", -1, NULL);
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(book_bar), GTK_STYLE_PROVIDER(sheet),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(sheet);
    file_menu = book_section("File");
    view_menu = book_section("View");
    gtk_box_pack_start(GTK_BOX(column), book_bar, FALSE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(column), root, TRUE, TRUE, 0);
    return column;
}

static GtkWidget *append_command(GtkWidget *menu, const char *name, GCallback callback, gpointer data) {
    GtkWidget *item = name ? gtk_menu_item_new_with_label(name) : gtk_separator_menu_item_new();
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    if (callback) g_signal_connect(item, "activate", callback, data);
    gtk_widget_show(item);
    return item;
}

static void book_commands(void) {
    gtk_widget_set_sensitive(book_bar, ex_dialog() < 0);
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || ex_kind(i) != EX_BUTTON) continue;
        const char *group = property(i, "-exact-menu");
        GtkWidget *menu = !strcmp(group, "file") ? file_menu : !strcmp(group, "view") ? view_menu : NULL;
        if (!menu) continue;
        const char *name = *ex_label(i) ? ex_label(i) : ex_text(i);
        for (int j = i + 1; !*name && j < ex_count() && ex_parent(j) >= i; ++j)
            if (ex_kind(j) == EX_TEXT) name = ex_text(j);
        GtkWidget *item = g_object_get_data(G_OBJECT(widgets[i]), "book-command");
        if (!item) {
            item = append_command(menu, name, G_CALLBACK(book_activate), GINT_TO_POINTER(i));
            g_object_set_data(G_OBJECT(widgets[i]), "book-command", item);
        }
        gtk_menu_item_set_label(GTK_MENU_ITEM(item), name);
        gtk_widget_set_visible(item, ex_visible(i) && *name);
        gtk_widget_set_sensitive(item, !ex_disabled(i));
    }
    if (!focus_command) {
        append_command(file_menu, NULL, NULL, NULL);
        append_command(view_menu, NULL, NULL, NULL);
        GtkWidget *close = gtk_menu_item_new_with_label("Close Window");
        gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), close);
        g_signal_connect_swapped(close, "activate", G_CALLBACK(gtk_window_close), library.window);
        gtk_widget_show(close);
        append_command(view_menu, "Reset Pane Widths", G_CALLBACK(book_reset_panes), NULL);
        focus_command = append_command(view_menu, "Focus Editor", G_CALLBACK(book_focus_editor), NULL);
    }
    gtk_widget_set_sensitive(focus_command, book_editor() != NULL);
}
