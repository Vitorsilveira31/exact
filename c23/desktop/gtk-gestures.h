// Gesture coordinates are always relative to the press, even as a card moves.
// The overlay keeps the card's original footprint in normal document flow.
typedef struct {
    GtkWidget *frame, *box;
    int i, mask;
    guint timeout;
    double x, y, scale, height;
    double start_x, start_y, start_scale, start_height, start_scroll;
    double press_x, press_y, dx, dy, vx, vy, vs, knee;
    guint32 stamp;
    bool down, moved, held, zoom, shrink;
} CardGesture;

// In a vertical flex column a gesture overlay may shrink to the natural
// height of its labels. Keep the authored height as its preferred size.
typedef GtkOverlay ExactCardFrame;
typedef GtkOverlayClass ExactCardFrameClass;
G_DEFINE_TYPE(ExactCardFrame, exact_card_frame, GTK_TYPE_OVERLAY)

static void card_height(GtkWidget *w, int width, int *minimum, int *natural) {
    CardGesture *g = g_object_get_data(G_OBJECT(w), "card-gesture");
    if (!g) { *minimum = *natural = 0; return; }
    if (width <= 0) gtk_widget_get_preferred_height(g->box, minimum, natural);
    else gtk_widget_get_preferred_height_for_width(g->box, width, minimum, natural);
    *natural = MAX(1, lround(g->height));
    *minimum = MIN(*minimum, *natural);
}

static void card_minimum(GtkWidget *w, int *minimum, int *natural) {
    card_height(w, -1, minimum, natural);
}

static void exact_card_frame_class_init(ExactCardFrameClass *klass) {
    GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
    wc->get_preferred_height = card_minimum;
    wc->get_preferred_height_for_width = card_height;
}

static void exact_card_frame_init(ExactCardFrame *g) { (void)g; }

// GTK3 floors the position of a centered row. Round to the nearest
// device-independent pixel like the native scene.
static void align_card_row(GtkWidget *w, GtkAllocation *a, gpointer data) {
    (void)data;
    GtkWidget *parent = gtk_widget_get_parent(w);
    GtkAllocation area;
    gtk_widget_get_allocation(parent, &area);
    int slack = area.height - a->height;
    if (slack > 0 && slack % 2 && a->y == area.y + slack / 2) {
        GtkAllocation aligned = *a;
        aligned.y++;
        gtk_widget_size_allocate(w, &aligned);
    }
}

// Background::apply in host/linux/src/desktop/native.rs applies the same
// fill to GTK's undershoot at either end of a scrollable area. Composite
// its rounded edge onto the frame once in Cairo, as on the GTK 4 host.
static gboolean card_undershoot(GtkWidget *w, cairo_t *dest, gpointer data) {
    GtkAdjustment *axis = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(w));
    double offset = gtk_adjustment_get_value(axis);
    bool top = offset > gtk_adjustment_get_lower(axis);
    bool bottom = offset + gtk_adjustment_get_page_size(axis) < gtk_adjustment_get_upper(axis);
    if (!top && !bottom) return FALSE;
    int i = GPOINTER_TO_INT(data);
    GdkRGBA color;
    if (!paint_color(i, property(i, "background-color"), &color)) return FALSE;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int edge = MIN(40, height); // GtkScrolledWindow UNDERSHOOT_SIZE, in logical pixels
    int radius = pixels(property(i, "border-radius"));
    cairo_surface_t *layer = paint_layer(width, edge, gtk_widget_get_scale_factor(w));
    for (int k = 0; k < 2; ++k) {
        if (!(k ? bottom : top)) continue;
        cairo_save(dest);
        if (k) cairo_translate(dest, 0, height - edge);
        cairo_t *cr = layer ? cairo_create(layer) : dest;
        bool composed = layer && layer_background(cr, dest);
        if (layer && !composed) {
            cairo_destroy(cr);
            cr = dest;
        }
        native_outline(cr, width, edge, radius);
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_fill(cr);
        if (composed) {
            paint_composed(dest, layer, width, edge);
            cairo_destroy(cr);
        }
        cairo_restore(dest);
    }
    if (layer) cairo_surface_destroy(layer);
    return FALSE;
}

static void card_child(GtkWidget *w, int i) {
    // The worker measures a single caption at 1.5em. Moving labels
    // are recorded at logical size, including on a 1x display.
    if (GTK_IS_LABEL(w) && ex_font_size(i) > 0 && !ex_height(i) && !*property(i, "line-height") &&
        !*property(i, "min-height") && !*property(i, "line-clamp")) {
        int width;
        gtk_widget_get_size_request(w, &width, NULL);
        gtk_widget_set_size_request(w, width, MIN(34, (ex_font_size(i) * 3 + 1) / 2));
        g_object_set_data(G_OBJECT(w), "record-glyphs", GINT_TO_POINTER(1));
        gtk_label_set_yalign(GTK_LABEL(w), .5);
    }
    if (ex_kind(i) == EX_ROW && gtk_widget_get_valign(w) == GTK_ALIGN_CENTER)
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(align_card_row), NULL);
    if ((GTK_IS_BOX(w) || (GTK_IS_BUTTON(w) && ex_rich_button(i))) &&
        !g_object_get_data(G_OBJECT(w), "rounded-fill") && *property(i, "background-color") &&
        pixels(property(i, "border-radius")) > 0 && !*property(i, "border-width") && !*property(i, "border") &&
        !*property(i, "background-image") && !*property(i, "box-shadow") &&
        !*property(i, "filter") && !*property(i, "transition")) {
        GtkWidget *target = w;
        if (!strcmp(ex_tag(i), "scroll")) {
            // Rust styles the scroller itself, including the GTK undershoot.
            // Keep the rounded fill on the fixed frame while the text moves.
            target = g_object_get_data(G_OBJECT(w), "frame");
            GtkWidget *viewport = gtk_widget_get_parent(w);
            if (!GTK_IS_SCROLLED_WINDOW(target) || !GTK_IS_VIEWPORT(viewport)) return;
            g_signal_connect_after(target, "draw", G_CALLBACK(card_undershoot), GINT_TO_POINTER(i));
            GtkCssProvider *provider = gtk_css_provider_new();
            gtk_css_provider_load_from_data(provider, "scrolledwindow,viewport,undershoot {background:transparent;}",
                                            -1, NULL);
            gtk_style_context_add_provider(gtk_widget_get_style_context(viewport), GTK_STYLE_PROVIDER(provider),
                                           GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
            gtk_style_context_add_provider(gtk_widget_get_style_context(target), GTK_STYLE_PROVIDER(provider),
                                           GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
            g_object_unref(provider);
        }
        g_signal_connect(target, "draw", G_CALLBACK(rounded_fill), GINT_TO_POINTER(i));
        g_object_set_data(G_OBJECT(w), "rounded-fill", GINT_TO_POINTER(1));
        apply_theme(w, i);
    }
}

static bool accepts(CardGesture *g, int kind) {
    return (g->mask & (1 << kind)) != 0;
}

static double gesture_option(CardGesture *g, const char *key, double fallback) {
    const char *p = strstr(property(g->i, "gesture"), key);
    return p ? g_ascii_strtod(p + strlen(key), NULL) : fallback;
}

// GestureProgram::measure resolves a percent knee once per drag, before
// the dragged box moves. The threshold and the rubber band share it.
static double swipe_threshold(CardGesture *g) {
    const char *knee = strstr(property(g->i, "gesture"), "knee=");
    if (!knee) return 64;
    char *end;
    double distance = g_ascii_strtod(knee + 5, &end);
    if (!isfinite(distance) || distance <= 0) return 64;
    return *end == '%' ? gtk_widget_get_allocated_width(g->frame) * distance / 100 : distance;
}

static int detent_points(CardGesture *g, double *points, int cap) {
    const char *p = strchr(property(g->i, "gesture"), ',');
    int n = 0;
    while (p && *p == ',' && n < cap) {
        char *end = NULL;
        double value = g_ascii_strtod(p + 1, &end);
        if (end == p + 1 || !isfinite(value)) break;
        points[n++] = value;
        p = end;
    }
    return n;
}

static GtkAdjustment *sheet_adjustment(const CardGesture *g) {
    for (int j = g->i + 1; j < ex_count() && ex_parent(j) >= g->i; ++j) {
        if (!widgets[j] || strcmp(ex_tag(j), "scroll")) continue;
        GtkWidget *frame = g_object_get_data(G_OBJECT(widgets[j]), "frame");
        if (GTK_IS_SCROLLED_WINDOW(frame))
            return gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(frame));
    }
    return NULL;
}

static gboolean position_card(GtkOverlay *overlay, GtkWidget *child, GdkRectangle *rect, gpointer data) {
    CardGesture *g = data;
    if (child != g->box) return FALSE;
    int width = gtk_widget_get_allocated_width(GTK_WIDGET(overlay));
    int height = gtk_widget_get_allocated_height(GTK_WIDGET(overlay));
    rect->width = MAX(1, lround(width * g->scale));
    rect->height = MAX(1, lround(height * g->scale));
    rect->x = lround(g->x + (width - rect->width) * .5);
    rect->y = lround(g->y + (height - rect->height) * .5);
    return TRUE;
}

static void show_card(CardGesture *g) {
    if (accepts(g, EX_HEIGHT_RELEASE)) {
        int h = lround(g->height);
        // Keep live drags and expanded detents at their resolved height.
        if (g->shrink && !g->down && h <= gesture_option(g, "min=", 0)) h = -1;
        gtk_widget_set_size_request(g->frame, -1, h);
    }
    gtk_widget_queue_allocate(g->frame);
    gtk_widget_queue_draw(g->frame);
}

static void sync_card(CardGesture *g) {
    if (g->down || g->zoom) return;
    const char *translate = property(g->i, "translate");
    const char *second = strchr(translate, ' ');
    g->x = g_ascii_strtod(translate, NULL);
    g->y = second ? g_ascii_strtod(second + 1, NULL) : 0;
    g->height = ex_height(g->i);
    if (g->height <= 0) g->height = pixels(property(g->i, "height"));
    g->scale = CLAMP(number(property(g->i, "scale"), 1), .1, 8);
    if (accepts(g, EX_DETENT_RELEASE) && g->y == 0) {
        GtkAdjustment *a = sheet_adjustment(g);
        if (a) gtk_adjustment_set_value(a, 0);
    }
    show_card(g);
}

static void emit_card(CardGesture *g, int kind) {
    if (accepts(g, kind) && ex_gesture(g->i, kind, g->x, kind == EX_HEIGHT_RELEASE ? g->height : g->y,
                                       g->scale, g->vx, g->vy, g->vs))
        refresh();
    else sync_card(g);
}

static void clear_hold(CardGesture *g) {
    if (g->timeout) g_source_remove(g->timeout);
    g->timeout = 0;
}

static gboolean held_card(gpointer data) {
    CardGesture *g = data;
    g->timeout = 0;
    if (g->down && !g->moved && ex_visible(g->i)) {
        g->held = true;
        emit_card(g, EX_LONG_PRESS);
    }
    return G_SOURCE_REMOVE;
}

static void cancel_card(CardGesture *g) {
    clear_hold(g);
    g->down = g->zoom = false;
    sync_card(g);
}

static gboolean card_down(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)w;
    CardGesture *g = data;
    if (event->button != GDK_BUTTON_PRIMARY || !ex_visible(g->i)) return FALSE;
    if (event->type == GDK_2BUTTON_PRESS && accepts(g, EX_DOUBLE_CLICK)) {
        cancel_card(g);
        emit_card(g, EX_DOUBLE_CLICK);
        return TRUE;
    }
    if (event->type != GDK_BUTTON_PRESS || g->zoom) return FALSE;
    clear_hold(g);
    g->down = true;
    g->moved = g->held = false;
    g->press_x = event->x_root;
    g->press_y = event->y_root;
    g->dx = g->dy = g->vx = g->vy = g->vs = 0;
    g->start_x = g->x;
    g->start_y = g->y;
    g->start_height = g->height;
    if (accepts(g, EX_SWIPE_LEFT) || accepts(g, EX_SWIPE_RIGHT)) g->knee = swipe_threshold(g);
    g->stamp = event->time;
    if (accepts(g, EX_DETENT_RELEASE)) {
        GtkAdjustment *a = sheet_adjustment(g);
        g->start_scroll = a ? gtk_adjustment_get_value(a) : 0;
    }
    if (accepts(g, EX_LONG_PRESS)) {
        int ms = CLAMP(gesture_option(g, "duration=", .35) * 1000, 1, 60000);
        g->timeout = g_timeout_add(ms, held_card, g);
    }
    return TRUE;
}

static void move_card(CardGesture *g, double x, double y, guint32 time) {
    double dx = x - g->press_x, dy = y - g->press_y;
    if (time > g->stamp) {
        double dt = (time - g->stamp) / 1000.;
        g->vx = (dx - g->dx) / dt;
        g->vy = (dy - g->dy) / dt;
    }
    g->dx = dx;
    g->dy = dy;
    g->stamp = time;
    if (!g->moved && hypot(dx, dy) < 7) return;
    g->moved = true;
    clear_hold(g);
    double resistance = gesture_option(g, "resistance=", .2);
    if (accepts(g, EX_HEIGHT_RELEASE)) {
        double low = gesture_option(g, "min=", 0), high = gesture_option(g, "max=", 4096);
        g->height = CLAMP(g->start_height - dy, low, high);
    } else if (accepts(g, EX_DETENT_RELEASE)) {
        double points[16];
        int n = detent_points(g, points, G_N_ELEMENTS(points));
        if (!n) return;
        double next = g->start_y - g->start_scroll + dy;
        GtkAdjustment *a = sheet_adjustment(g);
        if (a) {
            gtk_adjustment_set_value(a, MAX(0., points[0] - next));
            next += gtk_adjustment_get_value(a);
        }
        g->y = CLAMP(next, points[0], points[n-1]);
        g->y += resistance * (next - g->y);
    } else if (accepts(g, EX_SWIPE_LEFT) || accepts(g, EX_SWIPE_RIGHT)) {
        if (!accepts(g, dx < 0 ? EX_SWIPE_LEFT : EX_SWIPE_RIGHT) || fabs(dx) < fabs(dy)) dx = 0;
        g->x = CLAMP(dx, -g->knee, g->knee);
        g->x += (dx - g->x) * resistance;
    } else if (accepts(g, EX_TRANSFORM_RELEASE) || g->held) {
        g->x = g->start_x + dx;
        g->y = g->start_y + dy;
    }
    show_card(g);
}

static gboolean card_move(GtkWidget *w, GdkEventMotion *event, gpointer data) {
    (void)w;
    CardGesture *g = data;
    if (!g->down) return FALSE;
    move_card(g, event->x_root, event->y_root, event->time);
    return TRUE;
}

static gboolean card_up(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)w;
    CardGesture *g = data;
    if (!g->down || event->button != GDK_BUTTON_PRIMARY) return FALSE;
    clear_hold(g);
    if (event->x_root != g->press_x + g->dx || event->y_root != g->press_y + g->dy)
        move_card(g, event->x_root, event->y_root, event->time);
    g->down = false;
    if (g->zoom) return TRUE;
    int kind = 0;
    if (g->moved && accepts(g, EX_HEIGHT_RELEASE)) {
        double low = gesture_option(g, "min=", 0), high = gesture_option(g, "max=", 4096);
        g->height = g->height < (low + high) / 2 ? low : high;
        kind = EX_HEIGHT_RELEASE;
    } else if (g->moved && accepts(g, EX_DETENT_RELEASE)) {
        double points[16];
        int n = detent_points(g, points, G_N_ELEMENTS(points));
        if (n) {
            double nearest = points[0];
            for (int p = 1; p < n; ++p)
                if (fabs(g->y - points[p]) < fabs(g->y - nearest)) nearest = points[p];
            g->y = nearest;
            kind = EX_DETENT_RELEASE;
        }
    } else if (g->moved && accepts(g, EX_TRANSFORM_RELEASE)) kind = EX_TRANSFORM_RELEASE;
    else if (g->held && g->moved) kind = EX_PAN_RELEASE;
    // host/linux/src/desktop/gesture.rs restores the authored position
    // before dispatch. The commit target is independent of recognition.
    else if (g->moved && g->knee > 0 && fabs(g->dx) > fabs(g->dy) && fabs(g->dx) >= g->knee)
        kind = g->dx < 0 ? EX_SWIPE_LEFT : EX_SWIPE_RIGHT;
    if (kind) emit_card(g, kind);
    else sync_card(g);
    return TRUE;
}

static gboolean card_grab_lost(GtkWidget *w, GdkEventGrabBroken *event, gpointer data) {
    (void)w;
    if (!event->keyboard) cancel_card(data);
    return FALSE;
}

static void card_zoom_begin(GtkGesture *zoom, GdkEventSequence *sequence, gpointer data) {
    (void)zoom;
    (void)sequence;
    CardGesture *g = data;
    g->zoom = true;
    g->start_scale = g->scale;
    g->vs = 0;
    g->stamp = gtk_get_current_event_time();
}

static void card_zoom(GtkGestureZoom *zoom, double scale, gpointer data) {
    (void)zoom;
    CardGesture *g = data;
    if (!g->zoom || !isfinite(scale)) return;
    double low = gesture_option(g, "min-scale=", .1), high = gesture_option(g, "max-scale=", 8);
    double next = CLAMP(g->start_scale * scale, low, high);
    guint32 time = gtk_get_current_event_time();
    if (time > g->stamp) g->vs = (next - g->scale) * 1000 / (time - g->stamp);
    g->stamp = time;
    g->scale = next;
    show_card(g);
}

static void card_zoom_end(GtkGesture *zoom, GdkEventSequence *sequence, gpointer data) {
    (void)zoom;
    (void)sequence;
    CardGesture *g = data;
    if (!g->zoom) return;
    g->zoom = g->down = false;
    emit_card(g, EX_TRANSFORM_RELEASE);
}

static void card_zoom_cancel(GtkGesture *zoom, GdkEventSequence *sequence, gpointer data) {
    (void)zoom;
    (void)sequence;
    cancel_card(data);
}

static void free_card_gesture(gpointer data) {
    clear_hold(data);
    g_free(data);
}

static GtkWidget *gesture_card(GtkWidget *body, int i) {
    CardGesture *g = g_new0(CardGesture, 1);
    g->i = i;
    g->mask = ex_gesture_mask(i);
    g->shrink = ex_parent(i) == 0 && ex_kind(0) == EX_COLUMN && ex_full_height(0) &&
                !*property(i, "flex-shrink") && !*property(i, "min-height") &&
                (ex_height(i) || (accepts(g, EX_HEIGHT_RELEASE) && pixels(property(i, "height"))));
    if (g->shrink) g_object_set_data(G_OBJECT(widgets[0]), "card-column", GINT_TO_POINTER(1));
    g->frame = g->shrink ? g_object_new(exact_card_frame_get_type(), NULL) : gtk_overlay_new();
    g->box = gtk_event_box_new();
    gtk_container_add(GTK_CONTAINER(g->frame), gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_container_add(GTK_CONTAINER(g->box), body);
    gtk_overlay_add_overlay(GTK_OVERLAY(g->frame), g->box);
    gtk_widget_add_events(g->box, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK);
    g_signal_connect(g->frame, "get-child-position", G_CALLBACK(position_card), g);
    g_signal_connect(g->box, "button-press-event", G_CALLBACK(card_down), g);
    g_signal_connect(g->box, "button-release-event", G_CALLBACK(card_up), g);
    g_signal_connect(g->box, "motion-notify-event", G_CALLBACK(card_move), g);
    g_signal_connect(g->box, "grab-broken-event", G_CALLBACK(card_grab_lost), g);
    if (accepts(g, EX_TRANSFORM_RELEASE)) {
        GtkGesture *zoom = gtk_gesture_zoom_new(g->box);
        g_signal_connect(zoom, "begin", G_CALLBACK(card_zoom_begin), g);
        g_signal_connect(zoom, "scale-changed", G_CALLBACK(card_zoom), g);
        g_signal_connect(zoom, "end", G_CALLBACK(card_zoom_end), g);
        g_signal_connect(zoom, "cancel", G_CALLBACK(card_zoom_cancel), g);
        g_object_set_data_full(G_OBJECT(g->box), "zoom", zoom, g_object_unref);
    }
    g_object_set_data_full(G_OBJECT(g->frame), "card-gesture", g, free_card_gesture);
    g_object_set_data(G_OBJECT(body), "card-gesture", g);
    g_object_set_data(G_OBJECT(body), "frame", g->frame);
    sync_card(g);
    return g->frame;
}

// Reorder only between lists with the same explicitly declared group. Slot
// numbers refer to the target list with the dragged item taken out.
typedef struct {
    GtkWidget *button;
    int row, source, target, slot, initial, before;
    double x, y, dx, dy;
    bool down, moving, keys;
    guint scrolling;
} Grip;

static int list_row_at(int list, int position, int omit) {
    for (int j = list + 1; j < ex_count() && ex_parent(j) >= list; ++j) {
        if (ex_parent(j) != list || j == omit || !ex_visible(j) || !*ex_row_key(j)) continue;
        if (!position--) return j;
    }
    return -1;
}

static int list_positions(int list, int before) {
    int count = 0;
    for (int j = list + 1; j < ex_count() && ex_parent(j) >= list; ++j) {
        if (j == before) break;
        if (ex_parent(j) == list && ex_visible(j) && *ex_row_key(j)) ++count;
    }
    return count;
}

static bool accepts_grip(Grip *g, int j) {
    if (g->source == j) return true;
    const char *group = property(g->source, "reorderGroup");
    return *group && ex_visible(j) && !strcmp(ex_tag(j), "list") &&
           !strcmp(group, property(j, "reorderGroup"));
}

static GtkWidget *grip_view(int list) {
    return gtk_widget_get_ancestor(widgets[list], GTK_TYPE_SCROLLED_WINDOW);
}

static void place_grip(Grip *g, int list, int slot) {
    g->target = list;
    int count = list_positions(list, -1) - (list == g->source ? 1 : 0);
    g->slot = CLAMP(slot, 0, MAX(0, count));
    g->before = list_row_at(list, g->slot, g->row);
    if (!g->moving) return;
    gtk_widget_set_opacity(widgets[g->row], .25);
    gtk_box_reorder_child(GTK_BOX(widgets[g->source]), widgets[g->row],
                          list == g->source ? g->slot : g->initial);
    if (g->keys) {
        GtkWidget *view = grip_view(list);
        if (!view) return;
        GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(view));
        int height = ex_height(g->row);
        gtk_adjustment_clamp_page(a, g->slot * height, (g->slot + 1) * height);
    }
}

static void start_grip(Grip *g, bool keys) {
    g->initial = list_positions(g->source, g->row);
    g->keys = g->moving = keys;
    g->down = !keys;
    if (g->down && gtk_widget_get_mapped(g->button)) gtk_grab_add(g->button);
    gtk_widget_grab_focus(g->button);
    place_grip(g, g->source, g->initial);
}

static void clear_grip(Grip *g) {
    if (g->scrolling) g_source_remove(g->scrolling);
    g->scrolling = 0;
    if (gtk_widget_has_grab(g->button)) gtk_grab_remove(g->button);
    g->down = g->keys = g->moving = false;
    gtk_widget_set_opacity(widgets[g->row], 1);
    gtk_box_reorder_child(GTK_BOX(widgets[g->source]), widgets[g->row], g->initial);
}

static void drop_grip(Grip *g) {
    bool changed = g->source != g->target || g->slot != g->initial;
    clear_grip(g);
    if (!changed || !accepts_grip(g, g->target)) return;
    // The runtime reuses the expanded row's storage when applying the drop.
    char *key = g_strdup(ex_row_key(g->row));
    char *before = g_strdup(g->before < 0 ? "" : ex_row_key(g->before));
    if (ex_reorder(g->target, key, before, ex_dom_id(g->source))) {
        refresh();
        for (int i = g->target + 1; i < ex_count() && ex_parent(i) >= g->target; ++i) {
            if (!ex_visible(i) || !*property(i, "reorderFor") || strcmp(ex_row_key(i), key)) continue;
            GtkWidget *button = g_object_get_data(G_OBJECT(widgets[i]), "frame");
            if (button) gtk_widget_grab_focus(button);
            break;
        }
    }
    g_free(before);
    g_free(key);
}

static int other_list(Grip *g, int direction) {
    for (int i = g->target + direction; i >= 0 && i < ex_count(); i += direction)
        if (accepts_grip(g, i)) return i;
    return -1;
}

static gboolean grip_key(GtkWidget *w, GdkEventKey *key, gpointer data) {
    (void)w;
    Grip *g = data;
    if (key->keyval == GDK_KEY_space || key->keyval == GDK_KEY_Return) {
        if (g->keys) drop_grip(g);
        else start_grip(g, true);
        return TRUE;
    }
    if (!g->keys) return FALSE;
    switch (key->keyval) {
    case GDK_KEY_Tab:
    case GDK_KEY_Escape:
        clear_grip(g);
        return key->keyval != GDK_KEY_Tab;
    case GDK_KEY_Down: case GDK_KEY_Up:
        place_grip(g, g->target, g->slot + (key->keyval == GDK_KEY_Down ? 1 : -1));
        return TRUE;
    case GDK_KEY_Left: case GDK_KEY_Right: {
        int target = other_list(g, key->keyval == GDK_KEY_Right ? 1 : -1);
        if (target >= 0) place_grip(g, target, G_MAXINT);
        return TRUE;
    }
    default:
        return FALSE;
    }
}

static void grip_action(GtkButton *button, gpointer data) {
    Grip *g = data;
    int target = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "target"));
    int slot = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "slot"));
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(button), GTK_TYPE_POPOVER);
    gtk_popover_popdown(GTK_POPOVER(popover));
    start_grip(g, true);
    place_grip(g, target, slot);
    drop_grip(g);
}

static void grip_option(Grip *g, GtkWidget *menu, const char *label, int list, int slot) {
    GtkWidget *item = gtk_button_new_with_label(label);
    gtk_box_pack_start(GTK_BOX(menu), item, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(item), "target", GINT_TO_POINTER(list));
    g_object_set_data(G_OBJECT(item), "slot", GINT_TO_POINTER(slot));
    g_signal_connect(item, "clicked", G_CALLBACK(grip_action), g);
}

static void grip_popup(GtkButton *button, gpointer data) {
    Grip *g = data;
    GtkWidget *menu = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    int at = list_positions(g->source, g->row);
    if (at > 0) grip_option(g, menu, "Move up", g->source, at - 1);
    if (list_row_at(g->source, at + 1, -1) >= 0)
        grip_option(g, menu, "Move down", g->source, at + 1);
    for (int i = 0; i < ex_count(); ++i) {
        if (i == g->source || !accepts_grip(g, i)) continue;
        char *label = g_strdup_printf("Move to %s", ex_dom_id(i));
        grip_option(g, menu, label, i, G_MAXINT);
        g_free(label);
    }
    // The relative widget owns its popover. Keep it alive through the
    // close transition and rebuild the actions for each new row binding.
    GtkWidget *popover = g_object_get_data(G_OBJECT(button), "grip-popover");
    if (!popover) {
        popover = gtk_popover_new(GTK_WIDGET(button));
        g_object_set_data(G_OBJECT(button), "grip-popover", popover);
    } else {
        GtkWidget *old = gtk_bin_get_child(GTK_BIN(popover));
        if (old) gtk_widget_destroy(old);
    }
    gtk_container_add(GTK_CONTAINER(popover), menu);
    gtk_widget_show_all(popover);
    gtk_popover_popup(GTK_POPOVER(popover));
}

static gboolean grip_down(GtkWidget *w, GdkEventButton *e, gpointer data) {
    (void)w;
    if (e->type != GDK_BUTTON_PRESS || e->button != GDK_BUTTON_PRIMARY) return FALSE;
    Grip *g = data;
    if (g->keys) clear_grip(g);
    g->x = e->x_root;
    g->y = e->y_root;
    g->dx = g->dy = 0;
    start_grip(g, false);
    return TRUE;
}

static gboolean auto_scroll_grip(gpointer data) {
    Grip *g = data;
    GtkWidget *top = gtk_widget_get_toplevel(g->button);
    int origin_x = 0, origin_y = 0;
    gdk_window_get_origin(gtk_widget_get_window(top), &origin_x, &origin_y);
    double x = g->x + g->dx - origin_x, y = g->y + g->dy - origin_y;
    for (int j = 0; j < ex_count(); ++j) {
        if (!accepts_grip(g, j)) continue;
        GtkWidget *view = grip_view(j);
        int left, upper;
        if (!view || !gtk_widget_translate_coordinates(view, top, 0, 0, &left, &upper)) continue;
        int bottom = upper + gtk_widget_get_allocated_height(view);
        if (x < left || x >= left + gtk_widget_get_allocated_width(view) || y < upper - 18 || y > bottom + 18)
            continue;
        GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(view));
        double offset = gtk_adjustment_get_value(a);
        int step = y <= upper + 28 ? -14 : y >= bottom - 28 ? 14 : 0;
        if (step) gtk_adjustment_set_value(a, offset + step);
        int first = list_row_at(j, 0, -1);
        int height = MAX(1, first >= 0 ? ex_height(first) : ex_height(g->row));
        int slot = floor((y - upper + gtk_adjustment_get_value(a)) / height);
        place_grip(g, j, slot);
        if (step && gtk_adjustment_get_value(a) != offset) return G_SOURCE_CONTINUE;
        g->scrolling = 0;
        return G_SOURCE_REMOVE;
    }
    place_grip(g, g->source, g->initial);
    g->scrolling = 0;
    return G_SOURCE_REMOVE;
}

static gboolean grip_move(GtkWidget *w, GdkEventMotion *e, gpointer data) {
    (void)w;
    Grip *g = data;
    if (!g->down) return FALSE;
    g->dx = e->x_root - g->x;
    g->dy = e->y_root - g->y;
    if (!g->moving && hypot(g->dx, g->dy) < 7) return TRUE;
    g->moving = true;
    if (g->scrolling) g_source_remove(g->scrolling);
    g->scrolling = 0;
    if (auto_scroll_grip(g)) g->scrolling = g_timeout_add(24, auto_scroll_grip, g);
    return TRUE;
}

static gboolean grip_up(GtkWidget *w, GdkEventButton *e, gpointer data) {
    Grip *g = data;
    if (e->button != GDK_BUTTON_PRIMARY || !g->down) return FALSE;
    if (g->moving) drop_grip(g);
    else {
        clear_grip(g);
        grip_popup(GTK_BUTTON(w), g);
    }
    return TRUE;
}

static gboolean grip_cancel(GtkWidget *w, GdkEventGrabBroken *event, gpointer data) {
    (void)w;
    Grip *g = data;
    if (!event->keyboard && g->down) clear_grip(g);
    return FALSE;
}

static void free_grip(gpointer data) {
    Grip *g = data;
    if (g->scrolling) g_source_remove(g->scrolling);
    g_free(g);
}

static GtkWidget *grip_frame(GtkWidget *w, int i) {
    Grip *g = g_new0(Grip, 1);
    g->row = ex_parent(i);
    g->source = ex_parent(g->row);
    g->button = gtk_button_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g->button), "grip");
    gtk_container_add(GTK_CONTAINER(g->button), w);
    gtk_widget_add_events(g->button, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK);
    g_signal_connect(g->button, "button-press-event", G_CALLBACK(grip_down), g);
    g_signal_connect(g->button, "motion-notify-event", G_CALLBACK(grip_move), g);
    g_signal_connect(g->button, "button-release-event", G_CALLBACK(grip_up), g);
    g_signal_connect(g->button, "grab-broken-event", G_CALLBACK(grip_cancel), g);
    g_signal_connect(g->button, "key-press-event", G_CALLBACK(grip_key), g);
    g_signal_connect(g->button, "clicked", G_CALLBACK(grip_popup), g);
    g_object_set_data_full(G_OBJECT(g->button), "grip", g, free_grip);
    g_object_set_data(G_OBJECT(w), "frame", g->button);
    return g->button;
}

static GtkWidget *gesture_frame(GtkWidget *w, int i) {
#ifdef EX_DUO_HOST
    if (*property(i, "heightDragFor")) return NULL;
#endif
    if (*property(i, "reorderFor")) return grip_frame(w, i);
    if (ex_gesture_mask(i)) return gesture_card(w, i);
    return NULL;
}

static void update_gesture(GtkWidget *w, int i) {
    CardGesture *g = g_object_get_data(G_OBJECT(w), "card-gesture");
    if (widgets[0] && g_object_get_data(G_OBJECT(widgets[0]), "card-column")) {
        if (!g_object_get_data(G_OBJECT(w), "card-ready")) {
            if (g && g->shrink)
                gtk_widget_set_size_request(g->frame, ex_width(i) ? ex_width(i) : -1, -1);
            card_child(w, i);
            g_object_set_data(G_OBJECT(w), "card-ready", GINT_TO_POINTER(1));
        }
    }
    if (g) {
        if (ex_visible(i)) sync_card(g);
        else cancel_card(g);
    }
    if (*property(i, "reorderFor")) {
        GtkWidget *button = g_object_get_data(G_OBJECT(w), "frame");
        if (button) atk_object_set_name(gtk_widget_get_accessible(button), ex_label(i));
    }
}
