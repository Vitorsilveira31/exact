// Port of apps/badge/modules/cropper/linux. The preview token describes
// a square in the current process's 960-pixel illustration.
typedef struct { int x, y, width, turns; } BadgeSquare;
static const BadgeSquare full_badge = {.width=960};
static struct {
    GtkWidget *window, *area, *zoom, *dimension;
    BadgeSquare crop, start;
    int service, token;
    double initial;
    char session[37];
} badge;

static void badge_color(cairo_t *cr, unsigned rgb) {
    cairo_set_source_rgb(cr, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255.);
}

static void badge_ellipse(cairo_t *cr, double x, double y, double w, double h) {
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, w * .5, h * .5);
    cairo_arc(cr, 0, 0, 1, 0, 2 * G_PI);
    cairo_restore(cr);
}

static void badge_oval(cairo_t *cr, unsigned color, double x, double y, double w, double h) {
    badge_color(cr, color);
    badge_ellipse(cr, x, y, w, h);
    cairo_fill(cr);
}

static void badge_triangle(cairo_t *cr, unsigned color, int x, int y, int x1, int y1, int x2, int y2) {
    badge_color(cr, color);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x1, y1);
    cairo_line_to(cr, x2, y2);
    cairo_fill(cr);
}

static void midnight(cairo_t *cr) {
    const unsigned fur = 0x212137, cream = 0xfff6c8, peach = 0xffbba6, mint = 0x80e2c1;
    badge_color(cr, 0xfcd55a);
    cairo_rectangle(cr, 0, 0, 480, 480);
    cairo_fill(cr);
    const int stars[][3] = {{53,110,20},{235,58,14},{430,157,12},{52,349,11},{402,380,24},{95,434,9}};
    badge_color(cr, cream);
    for (unsigned j = 0; j < G_N_ELEMENTS(stars); ++j) {
        double x = stars[j][0], y = stars[j][1], r = stars[j][2];
        cairo_move_to(cr, x, y - r * 1.4);
        cairo_line_to(cr, x + r * .25, y - r * .3);
        cairo_line_to(cr, x + r, y);
        cairo_line_to(cr, x + r * .25, y + r * .3);
        cairo_line_to(cr, x, y + r * 1.4);
        cairo_line_to(cr, x - r * .25, y + r * .3);
        cairo_line_to(cr, x - r, y);
        cairo_line_to(cr, x - r * .25, y - r * .3);
        cairo_fill(cr);
    }
    badge_oval(cr, fur, 240, 467, 276, 330);
    cairo_save(cr);
    cairo_rectangle(cr, 0, 380, 480, 100);
    cairo_clip(cr);
    badge_oval(cr, 0xf35d3f, 240, 467, 276, 330);
    badge_ellipse(cr, 240, 467, 276, 330);
    cairo_clip(cr);
    badge_color(cr, cream);
    for (int y = 399; y <= 471; y += 36) {
        cairo_rectangle(cr, 0, y, 480, 12);
        cairo_fill(cr);
    }
    cairo_restore(cr);
    badge_triangle(cr, fur, 95,213,117,66,224,147);
    badge_triangle(cr, fur, 256,147,363,66,385,213);
    badge_triangle(cr, peach, 122,172,133,106,188,148);
    badge_triangle(cr, peach, 292,148,347,106,358,172);
    badge_oval(cr, fur, 240, 240, 319, 239);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, 4);
    for (int sign = -1; sign <= 1; sign += 2) {
        badge_color(cr, fur);
        for (int slope = -1; slope <= 1; ++slope) {
            cairo_move_to(cr, 240 + sign * 115, 282 + slope * 11);
            cairo_line_to(cr, 240 + sign * 200, 284 + slope * 31);
            cairo_stroke(cr);
        }
        int x = 240 + sign * 70;
        badge_oval(cr, mint, x, 232, 122, 122);
        badge_oval(cr, fur, x, 232, 105, 105);
        badge_oval(cr, cream, x, 232, 87, 87);
        badge_oval(cr, fur, x + 7, 226, 38, 72);
        badge_oval(cr, 0xffffff, x + 13, 208, 12, 12);
    }
    badge_color(cr, mint);
    cairo_rectangle(cr, 228, 226, 24, 9);
    cairo_fill(cr);
    badge_triangle(cr, peach, 224,275,256,275,240,292);
    badge_color(cr, cream);
    for (int x = 227; x <= 253; x += 26) {
        cairo_arc(cr, x, 293, 13, 0, G_PI);
        cairo_stroke(cr);
    }
}

static bool badge_decode(int i, BadgeSquare *out) {
    const char *token = property(i, "token");
    char session[37];
    int n = 0;
    BadgeSquare crop;
    if (sscanf(token, "v1/%36[0-9a-f-]/%3d/%3d/%3d/%1d%n", session, &crop.x, &crop.y, &crop.width,
               &crop.turns, &n) != 5 || !n || token[n] || strcmp(session, badge.session)) return false;
    if (crop.width < 240 || crop.width > 960 || crop.x < 0 || crop.x > 960 - crop.width ||
        crop.y < 0 || crop.y > 960 - crop.width || crop.turns < 0 || crop.turns > 3) return false;
    *out = crop;
    return true;
}

static int badge_side(GtkWidget *w) {
    return MAX(1, MIN(gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w)));
}

static gboolean badge_paint(GtkWidget *w, cairo_t *cr, gpointer data) {
    bool editing = w == badge.area;
    BadgeSquare square = editing ? badge.crop : full_badge;
    bool circle = !editing && badge_decode(GPOINTER_TO_INT(data), &square);
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double side = badge_side(w), radius = side * .5;
    cairo_translate(cr, width * .5, height * .5);
    cairo_save(cr);
    if (circle) {
        cairo_arc(cr, 0, 0, radius, 0, G_PI * 2);
        cairo_clip(cr);
    }
    cairo_translate(cr, -radius, -radius);
    cairo_scale(cr, side / square.width, side / square.width);
    cairo_translate(cr, 480 - square.x, 480 - square.y);
    cairo_rotate(cr, square.turns * G_PI * .5);
    cairo_scale(cr, 2, 2);
    cairo_translate(cr, -240, -240);
    cairo_rectangle(cr, 0, 0, 480, 480);
    cairo_clip(cr);
    midnight(cr);
    cairo_restore(cr);
    if (editing) {
        cairo_rectangle(cr, -width, -height, 2 * width, 2 * height);
        cairo_new_sub_path(cr);
        cairo_arc(cr, 0, 0, radius, 0, 2 * G_PI);
        cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
        cairo_set_source_rgba(cr, .03, .02, .10, .66);
        cairo_fill(cr);
        cairo_arc(cr, 0, 0, radius, 0, 2 * G_PI);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
    }
    return TRUE;
}

// GTK 4 records the module's vector path at logical size and rasterizes
// it on an image surface. Direct X11 drawing rounds stroke edges differently.
static gboolean badge_draw(GtkWidget *w, cairo_t *dest, gpointer data) {
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) return badge_paint(w, dest, data);
    cairo_surface_t *drawing = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, NULL);
    cairo_t *record = cairo_create(drawing);
    badge_paint(w, record, data);
    cairo_destroy(record);
    cairo_t *cr = cairo_create(layer);
    cairo_set_source_surface(cr, drawing, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(drawing);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_surface_destroy(layer);
    return TRUE;
}

static GtkWidget *badge_preview(int i) {
    GtkWidget *w = gtk_drawing_area_new();
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    g_signal_connect(w, "draw", G_CALLBACK(badge_draw), GINT_TO_POINTER(i));
    return w;
}

static void pan_badge(BadgeSquare square, double dx, double dy) {
    square.x = CLAMP(round(square.x - dx), 0, 960 - square.width);
    square.y = CLAMP(round(square.y - dy), 0, 960 - square.width);
    badge.crop = square;
    gtk_widget_queue_draw(badge.area);
}

static void zoom_badge(GtkRange *slider, gpointer data) {
    (void)data;
    int width = lround(960 / CLAMP(gtk_range_get_value(slider), 1., 4.));
    double shift = (width - badge.crop.width) * .5;
    badge.crop.width = width;
    pan_badge(badge.crop, shift, shift);
    char *label = g_strdup_printf("%d px", width);
    gtk_label_set_text(GTK_LABEL(badge.dimension), label);
    g_free(label);
}

static void rotate_badge(GtkButton *button, gpointer data) {
    (void)button;
    (void)data;
    BadgeSquare old = badge.crop;
    badge.crop = (BadgeSquare){960 - old.y - old.width, old.x, old.width, (old.turns + 1) % 4};
    gtk_widget_queue_draw(badge.area);
}

static void drag_badge_begin(GtkGestureDrag *drag, double x, double y, gpointer data) {
    (void)drag; (void)x; (void)y; (void)data;
    badge.start = badge.crop;
    gtk_widget_grab_focus(badge.area);
}

static void drag_badge(GtkGestureDrag *drag, double x, double y, gpointer data) {
    (void)drag; (void)data;
    double scale = (double)badge.start.width / badge_side(badge.area);
    pan_badge(badge.start, x * scale, y * scale);
}

static void pinch_badge_begin(GtkGesture *zoom, GdkEventSequence *seq, gpointer data) {
    (void)zoom; (void)seq; (void)data;
    badge.initial = gtk_range_get_value(GTK_RANGE(badge.zoom));
}

static void pinch_badge(GtkGestureZoom *zoom, double scale, gpointer data) {
    (void)zoom; (void)data;
    if (isfinite(scale)) gtk_range_set_value(GTK_RANGE(badge.zoom), badge.initial * scale);
}

static gboolean scroll_badge(GtkWidget *w, GdkEventScroll *e, gpointer data) {
    (void)w; (void)data;
    double dy = e->direction == GDK_SCROLL_SMOOTH ? e->delta_y :
                e->direction == GDK_SCROLL_UP ? -1 : e->direction == GDK_SCROLL_DOWN;
    gtk_range_set_value(GTK_RANGE(badge.zoom), gtk_range_get_value(GTK_RANGE(badge.zoom)) - dy * .25);
    return TRUE;
}

static gboolean badge_key(GtkWidget *w, GdkEventKey *key, gpointer data) {
    (void)w; (void)data;
    switch (key->keyval) {
    case GDK_KEY_Left: pan_badge(badge.crop, -12, 0); return TRUE;
    case GDK_KEY_Right: pan_badge(badge.crop, 12, 0); return TRUE;
    case GDK_KEY_Up: pan_badge(badge.crop, 0, -12); return TRUE;
    case GDK_KEY_Down: pan_badge(badge.crop, 0, 12); return TRUE;
    default: return FALSE;
    }
}

static void badge_finish(bool accept) {
    GtkWidget *editor = badge.window;
    badge.window = badge.area = badge.zoom = badge.dimension = NULL;
    gtk_widget_destroy(editor);
    BadgeSquare s = badge.crop;
    char *result = accept ?
        g_strdup_printf("{\"token\":\"v1/%s/%d/%d/%d/%d\",\"size\":\"%d × %d px\"}",
                        badge.session, s.x, s.y, s.width, s.turns, s.width, s.width) :
        g_strdup("{\"token\":\"\",\"size\":\"\"}");
    if (ex_service_reply(badge.service, badge.token, result, strlen(result))) refresh();
    g_free(result);
}

static void finish_crop(GtkButton *button, gpointer data) {
    (void)button;
    badge_finish(GPOINTER_TO_INT(data));
}

static gboolean badge_escape(GtkWidget *w, GdkEventKey *event, gpointer data) {
    (void)w; (void)data;
    if (event->keyval != GDK_KEY_Escape) return FALSE;
    badge_finish(false);
    return TRUE;
}

static gboolean badge_close(GtkWidget *w, GdkEvent *event, gpointer data) {
    (void)w; (void)event; (void)data;
    badge_finish(false);
    return TRUE;
}

static void open_badge(int i, int token) {
    if (badge.window) return;
    if (!*badge.session) {
        char *uuid = g_uuid_string_random();
        g_strlcpy(badge.session, uuid, sizeof badge.session);
        g_free(uuid);
    }
    badge.service = i;
    badge.token = token;
    badge.crop = full_badge;
    badge.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWindow *editor = GTK_WINDOW(badge.window);
    gtk_window_set_title(editor, "Crop badge");
    gtk_window_set_modal(editor, TRUE);
    gtk_window_set_transient_for(editor, GTK_WINDOW(gtk_widget_get_toplevel(widgets[0])));
    gtk_window_set_destroy_with_parent(editor, TRUE);
    gtk_window_set_default_size(editor, 480, 540);
    g_signal_connect(editor, "delete-event", G_CALLBACK(badge_close), NULL);
    g_signal_connect(editor, "key-press-event", G_CALLBACK(badge_escape), NULL);

    GtkWidget *bar = gtk_header_bar_new();
    gtk_header_bar_set_title(GTK_HEADER_BAR(bar), "Crop badge");
    GtkWidget *cancel = gtk_button_new_with_label("Cancel");
    GtkWidget *done = gtk_button_new_with_label("Done");
    gtk_style_context_add_class(gtk_widget_get_style_context(done), "suggested-action");
    g_signal_connect(done, "clicked", G_CALLBACK(finish_crop), GINT_TO_POINTER(1));
    g_signal_connect(cancel, "clicked", G_CALLBACK(finish_crop), NULL);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(bar), cancel);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(bar), done);
    gtk_window_set_titlebar(editor, bar);
    gtk_widget_show_all(bar);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(content), 16);
    gtk_container_add(GTK_CONTAINER(editor), content);
    badge.area = gtk_drawing_area_new();
    gtk_widget_set_can_focus(badge.area, TRUE);
    gtk_widget_set_size_request(badge.area, 196, 196);
    AtkObject *a = gtk_widget_get_accessible(badge.area);
    atk_object_set_role(a, ATK_ROLE_IMAGE);
    atk_object_set_name(a, "Move the illustration with the arrow keys or drag it");
    g_signal_connect(badge.area, "draw", G_CALLBACK(badge_draw), NULL);
    g_signal_connect(badge.area, "key-press-event", G_CALLBACK(badge_key), NULL);
    gtk_widget_add_events(badge.area, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect(badge.area, "scroll-event", G_CALLBACK(scroll_badge), NULL);
    gtk_box_pack_start(GTK_BOX(content), badge.area, TRUE, TRUE, 0);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *rotate = gtk_button_new_with_label("Rotate");
    g_signal_connect(rotate, "clicked", G_CALLBACK(rotate_badge), NULL);
    badge.zoom = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 1, 4, .05);
    gtk_scale_set_draw_value(GTK_SCALE(badge.zoom), FALSE);
    atk_object_set_name(gtk_widget_get_accessible(badge.zoom), "Zoom");
    g_signal_connect(badge.zoom, "value-changed", G_CALLBACK(zoom_badge), NULL);
    badge.dimension = gtk_label_new("960 px");
    gtk_box_pack_start(GTK_BOX(row), rotate, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), gtk_label_new("Zoom"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), badge.zoom, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), badge.dimension, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(content), row, FALSE, FALSE, 0);
    GtkGesture *drag = gtk_gesture_drag_new(badge.area);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(drag_badge_begin), NULL);
    g_signal_connect(drag, "drag-update", G_CALLBACK(drag_badge), NULL);
    g_object_set_data_full(G_OBJECT(badge.area), "drag", drag, g_object_unref);
    GtkGesture *pinch = gtk_gesture_zoom_new(badge.area);
    g_signal_connect(pinch, "begin", G_CALLBACK(pinch_badge_begin), NULL);
    g_signal_connect(pinch, "scale-changed", G_CALLBACK(pinch_badge), NULL);
    g_object_set_data_full(G_OBJECT(badge.area), "pinch", pinch, g_object_unref);
    gtk_widget_show_all(badge.window);
    gtk_window_present(editor);
}

static void badge_services(void) {
    for (int i = 0; i < ex_service_count(); ++i) {
        int token = ex_service_token(i);
        if (token > 0 && !strcmp(ex_service_name(i), "edit")) open_badge(i, token);
    }
}

#ifdef EX_GTK_TEST
GtkWidget *badge_editor(void) { return badge.window; }
GtkWidget *badge_image(void) { return badge.area; }
GtkWidget *badge_slider(void) { return badge.zoom; }
#endif
