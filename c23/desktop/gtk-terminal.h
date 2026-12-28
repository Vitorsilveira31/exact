// Render the terminal example's generated log. There is no shell process.
static guint terminal_timer, terminal_animation;
static bool terminal_advancing;

static bool terminal_canvas(int i) {
    return ex_visible(i) && !strcmp(ex_tag(i), "canvas") && !strcmp(property(i, "surface"), "terminal");
}

static void advance_terminals(bool measurement) {
    bool changed = false;
    double now = g_get_monotonic_time() / 1000.;
    for (int i = 0; i < ex_count(); ++i) {
        if (!terminal_canvas(i) || !gtk_widget_get_mapped(widgets[i])) continue;
        if (strcmp(property(i, "work"), measurement ? "measure" : "lines")) continue;
        if (ex_terminal_tick(i, now)) changed = true;
        gtk_widget_queue_draw(widgets[i]);
    }
    if (changed) {
        terminal_advancing = true;
        refresh();
        terminal_advancing = false;
    }
}

static gboolean terminal_lines(gpointer data) {
    (void)data;
    advance_terminals(false);
    return G_SOURCE_CONTINUE;
}

static gboolean terminal_measure(GtkWidget *root, GdkFrameClock *clock, gpointer data) {
    (void)root; (void)clock; (void)data;
    advance_terminals(true);
    for (int i = 0; i < ex_count(); ++i)
        if (terminal_canvas(i) && ex_terminal_frame(i) > 0) return G_SOURCE_CONTINUE;
    terminal_animation = 0;
    return G_SOURCE_REMOVE;
}

static void stop_terminal_lines(void) {
    if (terminal_timer) g_source_remove(terminal_timer);
    terminal_timer = 0;
}

static void terminal_actions(void) {
    if (terminal_advancing) return;
    bool lines = false, measuring = false;
    double now = g_get_monotonic_time() / 1000.;
    for (int i = 0; i < ex_count(); ++i) {
        if (!terminal_canvas(i)) continue;
        ex_terminal_tick(i, now);
        if (ex_terminal_frame(i) > 0) measuring = true;
        if (!strcmp(property(i, "work"), "lines")) lines = true;
        gtk_widget_queue_draw(widgets[i]);
    }
    if (!lines) stop_terminal_lines();
    else if (!terminal_timer) terminal_timer = g_timeout_add(100, terminal_lines, NULL);
    if (measuring && !terminal_animation)
        terminal_animation = gtk_widget_add_tick_callback(widgets[0], terminal_measure, NULL, NULL);
    if (!measuring && terminal_animation) {
        gtk_widget_remove_tick_callback(widgets[0], terminal_animation);
        terminal_animation = 0;
    }
}

static void measurement_grid(cairo_t *cr, int width, int height, int frame) {
    // One pixel per cell, enlarged without filtering, before drawing the glyphs.
    cairo_surface_t *bg = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 200, 60);
    unsigned char *pixels = cairo_image_surface_get_data(bg);
    if (pixels) {
        for (int y = 0; y < 60; ++y) {
            guint32 *row = (guint32 *)(pixels + y * cairo_image_surface_get_stride(bg));
            for (int x = 0; x < 200; ++x) row[x] = (y * 4 << 16) | (frame % 128 << 8) | (x / 2);
        }
        cairo_surface_mark_dirty(bg);
        cairo_save(cr);
        cairo_scale(cr, width, height);
        cairo_set_source_surface(cr, bg, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
        cairo_paint(cr);
        cairo_restore(cr);
    }
    cairo_surface_destroy(bg);
}

static gboolean terminal_draw(GtkWidget *area, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data), frame = ex_terminal_frame(i);
    if (frame < 0) return TRUE;
    cairo_set_source_rgb(cr, 13. / 255, 13. / 255, 18. / 255);
    cairo_paint(cr);
    // Measure a zero in device pixels, as in the Linux surface glyph provider.
    // Grid rounds the ascent and descent separately before counting rows.
    int scale = gtk_widget_get_scale_factor(area);
    PangoContext *context = pango_font_map_create_context(pango_cairo_font_map_get_default());
    cairo_font_options_t *options = cairo_font_options_create();
    cairo_font_options_set_antialias(options, CAIRO_ANTIALIAS_GRAY);
    pango_cairo_context_set_font_options(context, options);
    cairo_font_options_destroy(options);
    g_autoptr(PangoLayout) layout = pango_layout_new(context);
    g_object_unref(context);
    PangoFontDescription *font = pango_font_description_from_string("monospace");
    pango_font_description_set_absolute_size(font, ex_terminal_size(i) * scale * PANGO_SCALE);
    pango_layout_set_font_description(layout, font);
    pango_font_description_free(font);
    pango_layout_set_text(layout, "0", 1);
    int advance, line;
    pango_layout_get_size(layout, &advance, &line);
    int baseline = pango_layout_get_baseline(layout);
    int top = MAX(1, PANGO_PIXELS_CEIL(baseline));
    int height = top + MAX(0, PANGO_PIXELS_CEIL(line - baseline));
    int width = MAX(1, PANGO_PIXELS(advance));
    g_object_set_data(G_OBJECT(area), "line-height", GINT_TO_POINTER(height));
    int shown = MAX(1, gtk_widget_get_allocated_height(area) * scale / height);
    cairo_scale(cr, 1. / scale, 1. / scale);
    if (frame) measurement_grid(cr, width, height, frame);
    for (int row = 0; row < (frame ? 60 : shown + 1); ++row) {
        const char *text = ex_terminal_row(i, row, frame ? 60 : shown);
        if (!*text) continue;
        if (!frame && strstr(text, " 500 ")) cairo_set_source_rgb(cr, 1, 120. / 255, 110. / 255);
        else cairo_set_source_rgb(cr, 222. / 255, 222. / 255, 222. / 255);
        pango_layout_set_text(layout, text, -1);
        cairo_move_to(cr, 0, row * height + top);
        pango_cairo_show_layout_line(cr, pango_layout_get_line_readonly(layout, 0));
    }
    return TRUE;
}

static gboolean terminal_scroll(GtkWidget *area, GdkEventScroll *event, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (ex_terminal_frame(i) < 0) return FALSE;
    double delta = event->direction == GDK_SCROLL_DOWN ? 3 :
                   event->direction == GDK_SCROLL_UP ? -3 : event->delta_y;
    if (event->state & GDK_CONTROL_MASK) ex_terminal_zoom(i, pow(1.1, -delta / 3));
    else ex_terminal_scroll(i, delta);
    gtk_widget_queue_draw(area);
    return TRUE;
}

typedef struct {
    int node;
    double last, factor;
} TerminalTouch;

static void terminal_reset(GtkGesture *gesture, GdkEventSequence *sequence, gpointer data) {
    (void)gesture; (void)sequence;
    TerminalTouch *touch = data;
    touch->factor = 1;
    touch->last = 0;
}

static void terminal_drag(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    (void)gesture; (void)dx;
    TerminalTouch *touch = data;
    GtkWidget *area = widgets[touch->node];
    int line = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(area), "line-height"));
    if (line) ex_terminal_scroll(touch->node, (touch->last - dy) * gtk_widget_get_scale_factor(area) / line);
    touch->last = dy;
    gtk_widget_queue_draw(area);
}

static void terminal_scale(GtkGestureZoom *gesture, double scale, gpointer data) {
    (void)gesture;
    TerminalTouch *touch = data;
    if (!isfinite(scale) || !(scale > 0)) return;
    ex_terminal_zoom(touch->node, scale / touch->factor);
    touch->factor = scale;
    gtk_widget_queue_draw(widgets[touch->node]);
}

// The pane flex basis is 45%. Two panes share each line, while the last
// one grows to the available width if it has no neighbour.
static void terminal_layout(GtkWidget *box, GtkAllocation *a, gpointer data) {
    (void)box;
    int parent = GPOINTER_TO_INT(data), count = 0;
    GtkWidget *visible[5];
    for (int i = parent + 1; i < ex_count() && count < 5; ++i)
        if (ex_parent(i) == parent && widgets[i] && gtk_widget_get_visible(widgets[i]))
            visible[count++] = widgets[i];
    int gap = ex_gap(parent), rows = (count + 1) / 2;
    if (!rows) return;
    for (int i = 0; i < count; ++i) {
        int row = i / 2;
        int columns = (i == count - 1 && i % 2 == 0) ? 1 : 2;
        int x = (a->width + gap) * (i % 2) / columns;
        int y = (a->height + gap) * row / rows;
        int w = (a->width + gap) * (i % 2 + 1) / columns - x - gap;
        int h = (a->height + gap) * (row + 1) / rows - y - gap;
        GtkAllocation rect = {a->x + x, a->y + y, MAX(1, w), MAX(1, h)};
        gtk_widget_size_allocate(visible[i], &rect);
    }
}

static GtkWidget *terminal_widget(int i) {
    if (ex_kind(i) == EX_ROW && !strcmp(property(i, "flex-grow"), "1")) {
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, ex_gap(i));
        gtk_widget_set_vexpand(box, TRUE);
        gtk_widget_set_size_request(box, -1, 240);
        g_signal_connect_after(box, "size-allocate", G_CALLBACK(terminal_layout), GINT_TO_POINTER(i));
        return box;
    }
    if (strcmp(ex_tag(i), "canvas")) return NULL;
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_vexpand(area, TRUE);
    gtk_widget_add_events(area, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect(area, "draw", G_CALLBACK(terminal_draw), GINT_TO_POINTER(i));
    g_signal_connect(area, "scroll-event", G_CALLBACK(terminal_scroll), GINT_TO_POINTER(i));
    TerminalTouch *touch = g_new0(TerminalTouch, 1);
    touch->node = i;
    touch->factor = 1;
    g_object_set_data_full(G_OBJECT(area), "terminal-touch", touch, g_free);
    GtkGesture *drag = gtk_gesture_drag_new(area);
    g_signal_connect(drag, "begin", G_CALLBACK(terminal_reset), touch);
    g_signal_connect(drag, "drag-update", G_CALLBACK(terminal_drag), touch);
    g_object_set_data_full(G_OBJECT(area), "terminal-drag", drag, g_object_unref);
    GtkGesture *zoom = gtk_gesture_zoom_new(area);
    g_signal_connect(zoom, "begin", G_CALLBACK(terminal_reset), touch);
    g_signal_connect(zoom, "scale-changed", G_CALLBACK(terminal_scale), touch);
    g_object_set_data_full(G_OBJECT(area), "terminal-zoom", zoom, g_object_unref);
    return area;
}
