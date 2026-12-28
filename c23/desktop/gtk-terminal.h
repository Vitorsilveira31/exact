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

// The Linux glyph provider measures in device pixels. Retain a mask per
// character at this size, including the quarter-cell overhang on each side.
typedef struct {
    double size;
    PangoLayout *layout;
    GHashTable *masks;
    int width, height, top, margin;
} TerminalFace;

static void terminal_face_free(gpointer data) {
    TerminalFace *face = data;
    g_object_unref(face->layout);
    g_hash_table_unref(face->masks);
    g_free(face);
}

static void terminal_mask_free(gpointer data) {
    cairo_surface_destroy(data);
}

static TerminalFace *terminal_face(GtkWidget *area, double size) {
    TerminalFace *face = g_object_get_data(G_OBJECT(area), "terminal-face");
    if (face && face->size == size) return face;
    face = g_new0(TerminalFace, 1);
    face->size = size;
    face->masks = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, terminal_mask_free);
    g_autoptr(PangoFontMap) map = pango_cairo_font_map_new();
    PangoContext *context = pango_font_map_create_context(map);
    cairo_font_options_t *options = cairo_font_options_create();
    cairo_font_options_set_antialias(options, CAIRO_ANTIALIAS_GRAY);
    pango_cairo_context_set_font_options(context, options);
    cairo_font_options_destroy(options);
    face->layout = pango_layout_new(context);
    g_object_unref(context);
    PangoFontDescription *font = pango_font_description_from_string("monospace");
    pango_font_description_set_absolute_size(font, size * PANGO_SCALE);
    pango_layout_set_font_description(face->layout, font);
    pango_font_description_free(font);
    pango_layout_set_text(face->layout, "0", 1);
    int advance, line;
    pango_layout_get_size(face->layout, &advance, &line);
    int baseline = pango_layout_get_baseline(face->layout);
    face->top = MAX(1, PANGO_PIXELS_CEIL(baseline));
    face->height = face->top + MAX(0, PANGO_PIXELS_CEIL(line - baseline));
    face->width = MAX(1, PANGO_PIXELS(advance));
    face->margin = face->width / 4;
    g_object_set_data_full(G_OBJECT(area), "terminal-face", face, terminal_face_free);
    g_object_set_data(G_OBJECT(area), "line-height", GINT_TO_POINTER(face->height));
    return face;
}

static cairo_surface_t *terminal_mask(TerminalFace *face, const char *letter) {
    gpointer key = GUINT_TO_POINTER(g_utf8_get_char(letter));
    cairo_surface_t *mask = g_hash_table_lookup(face->masks, key);
    if (mask) return mask;
    mask = cairo_image_surface_create(CAIRO_FORMAT_A8, face->width + 2 * face->margin, face->height);
    cairo_t *cr = cairo_create(mask);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_move_to(cr, face->margin, face->top);
    pango_layout_set_text(face->layout, letter, g_utf8_next_char(letter) - letter);
    pango_cairo_show_layout_line(cr, pango_layout_get_line_readonly(face->layout, 0));
    cairo_destroy(cr);
    cairo_surface_flush(mask);
    g_hash_table_insert(face->masks, key, mask);
    return mask;
}

// The cell shader blends a glyph's coverage with the existing RGB channels
// before rounding. Cairo's source-over rounds the two contributions separately.
static unsigned terminal_over(unsigned ink, unsigned ground, unsigned alpha) {
    unsigned pixel = 0;
    for (int bit = 0; bit < 24; bit += 8) {
        unsigned a = (ink >> bit) & 255, b = (ground >> bit) & 255;
        pixel |= ((a * alpha + b * (255 - alpha) + 127) / 255) << bit;
    }
    return pixel;
}

static void terminal_glyph(cairo_surface_t *target, cairo_surface_t *mask, unsigned ink, int x, int y) {
    int left = MAX(0, -x), right = MIN(cairo_image_surface_get_width(mask), cairo_image_surface_get_width(target) - x);
    int bottom = MIN(cairo_image_surface_get_height(mask), cairo_image_surface_get_height(target) - y);
    unsigned char *coverage = cairo_image_surface_get_data(mask);
    if (!coverage) return;
    for (int row = MAX(0, -y); row < bottom; ++row) {
        unsigned char *alpha = coverage + row * cairo_image_surface_get_stride(mask);
        guint32 *out = (guint32 *)(cairo_image_surface_get_data(target) + (y + row) * cairo_image_surface_get_stride(target));
        for (int col = left; col < right; ++col) {
            if (alpha[col]) out[x + col] = terminal_over(ink, out[x + col], alpha[col]);
        }
    }
}

static gboolean terminal_draw(GtkWidget *area, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data), frame = ex_terminal_frame(i);
    if (frame < 0) return TRUE;
    int scale = gtk_widget_get_scale_factor(area);
    TerminalFace *face = terminal_face(area, ex_terminal_size(i) * scale);
    int w = gtk_widget_get_allocated_width(area) * scale;
    int h = gtk_widget_get_allocated_height(area) * scale;
    int columns = frame ? 200 : MAX(1, w / face->width);
    int shown = frame ? 60 : MAX(1, h / face->height);
    int offset = (int)lround(ex_terminal_offset(i, shown) * face->height);
    cairo_surface_t *target = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    unsigned char *pixels = cairo_image_surface_get_data(target);
    if (pixels) {
        for (int y = 0; y < h; ++y) {
            guint32 *row = (guint32 *)(pixels + y * cairo_image_surface_get_stride(target));
            for (int x = 0; x < w; ++x) {
                row[x] = 0x0d0d12;
                if (frame && y < shown * face->height && x < columns * face->width)
                    row[x] = (y / face->height * 4 << 16) | (frame % 128 << 8) | (x / face->width / 2);
            }
        }
        for (int row = 0; row < (frame ? shown : shown + 2); ++row) {
            const char *text = ex_terminal_row(i, row, shown);
            unsigned ink = !frame && strstr(text, " 500 ") ? 0xff786e : 0xdedede;
            for (int col = 0; *text && col < columns; ++col, text = g_utf8_next_char(text)) {
                if (*text != ' ')
                    terminal_glyph(target, terminal_mask(face, text), ink,
                                   col * face->width - face->margin, row * face->height - offset);
            }
        }
        cairo_surface_mark_dirty(target);
        cairo_surface_set_device_scale(target, scale, scale);
        cairo_set_source_surface(cr, target, 0, 0);
        cairo_paint(cr);
    }
    cairo_surface_destroy(target);
    return TRUE;
}

static gboolean terminal_scroll(GtkWidget *area, GdkEventScroll *event, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (ex_terminal_frame(i) < 0) return FALSE;
    // GTK 4 sends a wheel step in points using the scroller's page size.
    // Precise devices already report the distance rather than a step.
    int line = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(area), "line-height"));
    if (!line) return FALSE;
    double delta = event->delta_y;
    if (event->direction == GDK_SCROLL_UP || event->direction == GDK_SCROLL_DOWN) {
        double step = pow(MAX(1, gtk_widget_get_allocated_height(area)), 2. / 3.);
        delta = event->direction == GDK_SCROLL_DOWN ? step : -step;
    }
    ex_terminal_scroll(i, (float)delta * gtk_widget_get_scale_factor(area) / line);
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
