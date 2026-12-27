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

static void book_size_change(GtkRange *scale, gpointer data) {
    if (rendering) return;
    char text[32];
    g_snprintf(text, sizeof text, "%.0f", gtk_range_get_value(scale));
    if (ex_input(GPOINTER_TO_INT(data), text)) refresh();
}

static GtkWidget *book_scale(int i) {
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
        number(property(i, "min"), 1), number(property(i, "max"), 1000), 1);
    gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
    gtk_range_set_round_digits(GTK_RANGE(scale), 0);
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

static void book_update(GtkWidget *w, int i) {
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
    if (!strcmp(ex_id(i), "empty-list") || !strcmp(ex_id(i), "empty-editor"))
        gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    if (!strcmp(ex_tag(i), "dialog") && !strcmp(ex_id(i), "new-entry-sheet"))
        gtk_widget_set_size_request(w, 448, 384);
}

// The two 1-pixel range inputs are the dividers declared in app.json.
// Capture only drags beginning at the edge of a pane. All other pointer
// sequences continue to the controls or the document text selection.
static struct {
    GtkRange *target;
    double initial;
} divider;

static void book_begin_divider(GtkGestureDrag *gesture, double x, double y, gpointer data) {
    (void)y;
    (void)data;
    divider.target = NULL;
    for (int i = 0; i < ex_count() && ex_dialog() < 0; ++i) {
        bool sidebar = !strcmp(ex_id(i), "sidebar");
        if (!sidebar && strcmp(ex_id(i), "note-list-pane")) continue;
        int right, top;
        if (!gtk_widget_translate_coordinates(widgets[i], GTK_WIDGET(library.window),
                gtk_widget_get_allocated_width(widgets[i]), 0, &right, &top) || fabs(x - right) > 5) continue;
        for (int j = 0; j < ex_count(); ++j) {
            if (strcmp(ex_id(j), sidebar ? "sidebar-size" : "list-size")) continue;
            divider.target = GTK_RANGE(widgets[j]);
            divider.initial = gtk_range_get_value(divider.target);
            gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
            return;
        }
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
    GtkGesture *drag = gtk_gesture_drag_new(GTK_WIDGET(library.window));
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(drag), GTK_PHASE_CAPTURE);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(book_begin_divider), NULL);
    g_signal_connect(drag, "drag-update", G_CALLBACK(book_move_divider), NULL);
    g_object_set_data_full(G_OBJECT(library.window), "book-divider", drag, g_object_unref);
}
