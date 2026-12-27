// Local-time departures, with the app's original board, map and artwork.
static struct { int width, height; guint resize; bool reduced; } train_view;

#ifdef EX_GTK_TEST
void train_test_minute(void) {
    train_epoch -= G_USEC_PER_SEC * 60;
    ex_set_time((g_get_monotonic_time() - train_epoch) / 1000);
    if (ex_timer_fire(2)) refresh();
}
#endif

static void train_start(void) {
    gboolean animate = TRUE;
    g_object_get(gtk_settings_get_default(), "gtk-enable-animations", &animate, NULL);
    train_epoch = g_get_monotonic_time();
    train_view.reduced = !animate;
    ex_viewport(480, 760, train_view.reduced, EX_FINE);
}

static void train_close(void) {
    if (train_view.resize) g_source_remove(train_view.resize);
}

static gboolean train_resize(gpointer data) {
    (void)data;
    train_view.resize = 0;
    if (ex_viewport(train_view.width, train_view.height, train_view.reduced, EX_FINE)) refresh();
    return G_SOURCE_REMOVE;
}

static void train_allocation(GtkWidget *widget, GtkAllocation *a, gpointer data) {
    (void)widget;
    (void)data;
    if (train_view.width == a->width && train_view.height == a->height) return;
    train_view.width = a->width;
    train_view.height = a->height;
    if (!train_view.resize) train_view.resize = g_idle_add(train_resize, NULL);
}

static gboolean train_focus(GtkWidget *w, GdkEventFocus *event, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data);
    if (!rendering && ex_visible(i) && ex_train_focus(i, event->in)) refresh();
    return FALSE;
}

static gboolean train_key(GtkWidget *w, GdkEventKey *event, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data), mask = (event->state & GDK_SHIFT_MASK ? 1 : 0) |
        (event->state & GDK_CONTROL_MASK ? 2 : 0) | (event->state & GDK_MOD1_MASK ? 4 : 0) |
        (event->state & GDK_META_MASK ? 8 : 0);
    gunichar code = gdk_keyval_to_unicode(event->keyval);
    char text[8] = {0};
    const char *key = gdk_keyval_name(event->keyval);
    if (code && g_unichar_isprint(code)) {
        g_unichar_to_utf8(code, text);
        key = text;
    } else if (event->keyval == GDK_KEY_Return) key = "Enter";
    else if (event->keyval == GDK_KEY_BackSpace) key = "Backspace";
    if (!key || !ex_shortcut(i, key, mask)) return FALSE;
    bool handled = ex_prevented();
    refresh();
    return handled;
}

// Elliptical gradients use the colors, periods and station seed from
// apps/caltrain/projector. Positions are fractions of the canvas.
static void train_glow(cairo_t *cr, double elapsed, guint rgba, double x, double y, double rx,
                       double ry, double dx, double dy, int period) {
    double angle = 2 * G_PI * elapsed / period;
    double r = (rgba >> 24) / 255., g = ((rgba >> 16) & 255) / 255., b = ((rgba >> 8) & 255) / 255.;
    cairo_save(cr);
    cairo_translate(cr, x + dx * sin(angle), y + dy * cos(angle));
    cairo_scale(cr, rx, ry);
    cairo_pattern_t *light = cairo_pattern_create_radial(0, 0, 0, 0, 0, 1);
    cairo_pattern_add_color_stop_rgba(light, 0, r, g, b, (rgba & 255) / 255.);
    cairo_pattern_add_color_stop_rgba(light, 1, r, g, b, 0);
    cairo_set_source(cr, light);
    cairo_rectangle(cr, -1, -1, 2, 2);
    cairo_fill(cr);
    cairo_pattern_destroy(light);
    cairo_restore(cr);
}

static gboolean train_sky(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    const char *material = property(i, "material"), *station = property(i, "station");
    double t = train_view.reduced ? 0 : (g_get_monotonic_time() - train_epoch) / 1e6;
    guint seed = 7;
    for (const char *s = station; *s; ++s) seed = seed * 31 + (guint8)*s;
    double x = seed % 23 / 22.;
    cairo_save(cr);
    cairo_scale(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
    if (!strcmp(material, "ink")) {
        cairo_set_source_rgb(cr, 244/255., 231/255., 206/255.);
        cairo_paint(cr);
        train_glow(cr, t, 0xfffbf1ff, x, .38, 1.1, .76, 0, 0, 1);
        train_glow(cr, t, 0xc7a56854, .7, .99, .8, .56, 0, 0, 1);
    } else if (!strcmp(material, "crt")) {
        cairo_set_source_rgb(cr, 3/255., 24/255., 22/255.);
        cairo_paint(cr);
        train_glow(cr, t, 0x1cb7744a, .5, .4, .9, .04, 0, .6, 7);
    } else {
        cairo_set_source_rgb(cr, 6/255., 14/255., 42/255.);
        cairo_paint(cr);
        train_glow(cr, t, 0x0b497acc, .26, .6, .93, .75, .08, .06, 17);
        train_glow(cr, t, 0x3834b9bb, .95, .37, .77, .65, -.11, .12, 12);
        train_glow(cr, t, 0x03b6b66e, .12 + x * .6, .27, .55, .21, .24, .17, 8);
        train_glow(cr, t, 0x9185ff73, .5, .96, .9, .29, -.22, .13, 11);
        train_glow(cr, t, 0x4edab17a, .97, .74, .55, .21, -.11, .14, 9);
    }
    cairo_restore(cr);
    return FALSE;
}

static gboolean train_lines(GtkWidget *w, cairo_t *cr, gpointer data) {
    if (strcmp(property(GPOINTER_TO_INT(data), "material"), "crt")) return FALSE;
    int width = gtk_widget_get_allocated_width(w);
    cairo_set_source_rgba(cr, 0, 24/255., 16/255., 44/255.);
    for (int y = 0; y < gtk_widget_get_allocated_height(w); y += 4) cairo_rectangle(cr, 0, y, width, 1);
    cairo_fill(cr);
    return FALSE;
}

static gboolean train_lights(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    int i = GPOINTER_TO_INT(data);
    if (ex_visible(i) && strcmp(property(i, "material"), "ink")) gtk_widget_queue_draw(w);
    return G_SOURCE_CONTINUE;
}

static int train_stations(int map, int *selected) {
    int count = 0;
    const char *station = property(map, "station");
    *selected = -1;
    for (int j = map + 2; j < ex_count() && ex_parent(j) > map; ++j) {
        if (ex_parent(j) != map + 1 || !ex_visible(j)) continue;
        if (g_str_has_prefix(ex_id(j), "map-") && !strcmp(ex_id(j) + 4, station)) *selected = count;
        ++count;
    }
    return count;
}

static void train_stops(GtkWidget *w, GtkAllocation *a, gpointer data) {
    (void)w;
    int map = GPOINTER_TO_INT(data), selected, n = train_stations(map, &selected), index = 0;
    double em = number(property(map, "em"), 16), h = 1.25 * em;
    for (int j = map + 2; j < ex_count() && ex_parent(j) > map; ++j) {
        if (ex_parent(j) != map + 1 || !ex_visible(j) || !widgets[j]) continue;
        double y = 16 + (a->height - 32 - h) * index / MAX(n - 1, 1);
        GtkAllocation row = {a->x, a->y + (int)lround(y), a->width, (int)lround(h)};
        gtk_widget_size_allocate(widgets[j], &row);
        index++;
    }
}

static gboolean train_map(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data), selected;
    int n = train_stations(i, &selected);
    if (!n) return FALSE;
    double em = number(property(i, "em"), 16), k = em / 16, top = 16 + .625 * em;
    double x = gtk_widget_get_allocated_width(w) * .5, bottom = gtk_widget_get_allocated_height(w) - top;
    double spacing = (bottom - top) / MAX(n - 1, 1);
    GdkRGBA rail = {191/255., 191/255., 191/255., 1};
    train_tone(&rail);
    gdk_cairo_set_source_rgba(cr, &rail);
    cairo_rectangle(cr, x - 1.5 * k, top, 3 * k, bottom - top);
    cairo_fill(cr);
    for (int j = 0; j < n; ++j) {
        GdkRGBA color;
        if (!paint_color(i, selected == j ? "AccentColor" : "-exact-system-gray", &color)) continue;
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_arc(cr, x, top + spacing * j, (selected == j ? 7 : 3.5) * k, 0, 2 * G_PI);
        cairo_fill(cr);
    }
    double progress = number(property(i, "progress"), -1);
    if (selected >= 0 && progress >= 0) {
        int from = MIN(selected + 1, n - 1);
        double y = top + spacing * (from + (selected - from) * progress);
        GdkRGBA train = {41/255., 128/255., 230/255., 1};
        train_tone(&train);
        gdk_cairo_set_source_rgba(cr, &train);
        cairo_rectangle(cr, x - 23 * k, y - 5 * k, 10 * k, 10 * k);
        cairo_fill(cr);
    }
    return FALSE;
}

// Project the four corners of each departure card onto the deck. GTK
// allocates native buttons at the fitted bounds, keeping keyboard focus,
// hit testing and text selection aligned with the visible fan.
enum { TRAIN_FAN = 7 };
typedef struct {
    double pose[5], velocity[5], target[5];
    int node, index;
} TrainCard;
typedef struct {
    int node;
    gint64 frame;
    guint tick;
    TrainCard cards[TRAIN_FAN];
} TrainDeck;

static void train_target(TrainDeck *deck, TrainCard *card, double h) {
    const char *focus = property(deck->node, "focus");
    const char *id = ex_id(card->node);
    bool selected = g_str_has_prefix(id, "card-") && !strcmp(id + 5, focus);
    card->target[0] = 8 + (TRAIN_FAN - 1 - card->index) * h * .56;
    card->target[1] = -34 * card->index + (selected ? 120 : 0);
    card->target[2] = selected ? 0 : -.3;
    card->target[3] = selected ? 1.04 : 1;
    card->target[4] = !selected && *focus ? .82 : 1;
    if (train_view.reduced || card->pose[3] == 0) memcpy(card->pose, card->target, sizeof card->pose);
}

static gboolean train_fan(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    TrainDeck *deck = data;
    gint64 t = gdk_frame_clock_get_frame_time(clock);
    double left = CLAMP((t - deck->frame) / 1e6, .001, 2.);
    deck->frame = t;
    bool moving = false;
    const double stiffness = 170, damping = 2 * sqrt(stiffness);
    while (left > 0) {
        double dt = MIN(1./120, left);
        for (int j = 0; j < TRAIN_FAN; ++j) {
            TrainCard *c = &deck->cards[j];
            if (!c->node || !ex_visible(c->node)) continue;
            for (int k = 0; k < 5; ++k) {
                double d = c->target[k] - c->pose[k];
                c->velocity[k] += (stiffness * d - damping * c->velocity[k]) * dt;
                c->pose[k] += c->velocity[k] * dt;
                if (fabs(d) > .01 || fabs(c->velocity[k]) > .5) moving = true;
            }
        }
        left -= dt;
    }
    gtk_widget_queue_resize(w);
    if (!moving) deck->tick = 0;
    return moving;
}

static gboolean train_place(GtkOverlay *layer, GtkWidget *child, GdkRectangle *rect, gpointer data) {
    TrainDeck *deck = data;
    TrainCard *card = g_object_get_data(G_OBJECT(child), "train-card");
    if (!card) return FALSE;
    double w = gtk_widget_get_allocated_width(GTK_WIDGET(layer)), h = gtk_widget_get_allocated_height(GTK_WIDGET(layer));
    if (w < 10 || h < 10) return FALSE;
    int height = 0;
    gtk_widget_get_preferred_height_for_width(child, w, NULL, &height);
    train_target(deck, card, MAX(height, 1));
    const double *p = card->pose;
    double half = height * .5, x0 = w, x1 = 0, y0 = h, y1 = 0;
    for (int side = -1; side <= 1; side += 2) {
        double z = p[1] + side * half * p[3] * sin(p[2]);
        double y = p[0] + half * (1 + side * p[3] * cos(p[2]));
        double k = 900 / (900 - z);
        x0 = MIN(x0, w * .5 * (1 - p[3] * k));
        x1 = MAX(x1, w * .5 * (1 + p[3] * k));
        y0 = MIN(y0, h * .5 + (y - h * .5) * k);
        y1 = MAX(y1, h * .5 + (y - h * .5) * k);
    }
    double scale = MIN(1., MIN((w - 8) / MAX(1., x1 - x0), (h - 8) / MAX(1., y1 - y0)));
    rect->width = MAX(1, lround((x1 - x0) * scale));
    rect->height = MAX(height, lround((y1 - y0) * scale));
    rect->x = (int)lround((w - rect->width) * .5);
    rect->y = CLAMP(lround(y0 * scale + h * (1 - scale) * .5), 4, MAX(4, (int)h - 4 - rect->height));
    gtk_widget_set_opacity(child, CLAMP(p[4], 0., 1.));
    return TRUE;
}

static GtkWidget *train_stack(int i) {
    GtkWidget *w = gtk_overlay_new();
    TrainDeck *deck = g_new0(TrainDeck, 1);
    deck->node = i;
    gtk_container_add(GTK_CONTAINER(w), gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    g_object_set_data_full(G_OBJECT(w), "train-deck", deck, g_free);
    g_signal_connect(w, "get-child-position", G_CALLBACK(train_place), deck);
    return w;
}

static void train_retarget(GtkWidget *layer) {
    TrainDeck *deck = g_object_get_data(G_OBJECT(layer), "train-deck");
    bool transition = false;
    int selected = 0;
    for (int j = TRAIN_FAN - 1; j >= 0; --j) {
        TrainCard *c = &deck->cards[j];
        if (!c->node || !ex_visible(c->node)) continue;
        GtkWidget *child = widgets[c->node];
        if (!gtk_widget_get_visible(child)) {
            memset(c->pose, 0, sizeof c->pose);
            memset(c->velocity, 0, sizeof c->velocity);
            gtk_overlay_reorder_overlay(GTK_OVERLAY(layer), child, -1);
            continue;
        }
        int height;
        gtk_widget_get_preferred_height_for_width(child, MAX(1, gtk_widget_get_allocated_width(layer)), NULL, &height);
        train_target(deck, c, MAX(height, 1));
        if (c->target[2] == 0) selected = c->node;
        if (c->pose[1] != c->target[1] || c->pose[4] != c->target[4]) transition = true;
        gtk_overlay_reorder_overlay(GTK_OVERLAY(layer), child, -1);
    }
    if (selected) gtk_overlay_reorder_overlay(GTK_OVERLAY(layer), widgets[selected], -1);
    if (transition && !deck->tick && !train_view.reduced) {
        deck->frame = g_get_monotonic_time();
        deck->tick = gtk_widget_add_tick_callback(layer, train_fan, deck, NULL);
    }
    gtk_widget_queue_resize(layer);
}

static bool train_visible(int i) {
    if (!ex_visible(i)) return false;
    if (g_str_has_prefix(ex_id(i), "card-") && !g_object_get_data(G_OBJECT(widgets[i]), "train-card")) return false;
    return true;
}

static bool train_attach(GtkWidget *item, int i, int parent) {
    GtkWidget *box = widgets[parent];
    TrainDeck *deck = g_object_get_data(G_OBJECT(box), "train-deck");
    if (deck) {
        gtk_overlay_add_overlay(GTK_OVERLAY(box), item);
        for (int j = 0; j < TRAIN_FAN; ++j) {
            TrainCard *c = &deck->cards[j];
            if (c->node) continue;
            c->node = i;
            c->index = j;
            g_object_set_data(G_OBJECT(item), "train-card", c);
            break;
        }
        return true;
    }
    if (!strcmp(property(ex_parent(parent), "surface"), "map")) {
        gtk_box_pack_start(GTK_BOX(box), item, TRUE, TRUE, 0);
        return true;
    }
    if (!strcmp(property(ex_parent(ex_parent(parent)), "surface"), "map")) {
        if (ex_kind(i) == EX_COLUMN && !ex_flex(i)) {
            gtk_widget_set_opacity(item, 0);
            gtk_box_set_center_widget(GTK_BOX(box), item);
        } else if (i == parent + 1) gtk_box_pack_start(GTK_BOX(box), item, TRUE, TRUE, 0);
        else gtk_box_pack_end(GTK_BOX(box), item, TRUE, TRUE, 0);
        return true;
    }
    return false;
}

static GtkWidget *train_layout(int i, GtkWidget *w) {
    int parent = ex_parent(i);
    if (parent < 0) g_signal_connect(w, "size-allocate", G_CALLBACK(train_allocation), NULL);
    if (g_str_has_suffix(property(i, "height"), "em") || g_str_has_suffix(property(i, "width"), "em")) {
        int width = g_str_has_suffix(property(i, "width"), "em") ? lround(16 * number(property(i, "width"), 1)) : -1;
        int height = g_str_has_suffix(property(i, "height"), "em") ? lround(16 * number(property(i, "height"), 1)) : -1;
        gtk_widget_set_size_request(w, width, height);
    }
    if (g_str_has_prefix(property(i, "padding-left"), "calc(env(safe-area-inset-left) + 20px)")) {
        gtk_widget_set_margin_start(w, 20);
        gtk_widget_set_margin_end(w, 20);
        gtk_widget_set_margin_top(w, 20);
        gtk_widget_set_margin_bottom(w, 20);
    }
    if (GTK_IS_LABEL(w) && !strcmp(ex_id(i + 1), "search-hint")) {
        gtk_label_set_line_wrap(GTK_LABEL(w), FALSE);
        gtk_label_set_max_width_chars(GTK_LABEL(w), -1);
    }
    if (GTK_IS_BOX(w) && *property(i, "gap"))
        gtk_box_set_spacing(GTK_BOX(w), MAX(0, pixels(property(i, "gap"))));
    const char *surface = property(i, "surface");
    if (!strcmp(surface, "glass")) {
        g_signal_connect(w, "draw", G_CALLBACK(train_sky), GINT_TO_POINTER(i));
        g_signal_connect_after(w, "draw", G_CALLBACK(train_lines), GINT_TO_POINTER(i));
        if (!train_view.reduced) gtk_widget_add_tick_callback(w, train_lights, GINT_TO_POINTER(i), NULL);
    }
    if (!strcmp(surface, "map")) g_signal_connect_after(w, "draw", G_CALLBACK(train_map), GINT_TO_POINTER(i));
    if (!strcmp(property(parent, "surface"), "map"))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(train_stops), GINT_TO_POINTER(parent));
    if (GTK_IS_SCROLLED_WINDOW(w)) {
        GtkWidget *viewport = gtk_bin_get_child(GTK_BIN(w));
        GtkCssProvider *css = gtk_css_provider_new();
        gtk_css_provider_load_from_data(css, "viewport {background:transparent;}", -1, NULL);
        gtk_style_context_add_provider(gtk_widget_get_style_context(viewport), GTK_STYLE_PROVIDER(css),
                                       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
        g_object_unref(css);
    }
    if (GTK_IS_ENTRY(w) || (ex_kind(i) == EX_ROW && ex_pressable(i))) {
        gtk_widget_set_can_focus(w, TRUE);
        g_signal_connect(w, "focus-in-event", G_CALLBACK(train_focus), GINT_TO_POINTER(i));
        if (GTK_IS_ENTRY(w)) {
            g_signal_connect(w, "focus-out-event", G_CALLBACK(train_focus), GINT_TO_POINTER(i));
            g_signal_connect(w, "key-press-event", G_CALLBACK(train_key), GINT_TO_POINTER(i));
        }
    }
    return w;
}

static GdkPixbuf *train_image(GtkWidget *widget, GdkPixbuf *source) {
    if (!train_crt) return source;
    GdkPixbuf *picture = g_object_get_data(G_OBJECT(widget), "train-crt");
    if (picture) return picture;
    picture = gdk_pixbuf_copy(source);
    if (!picture) return source;
    for (int y = 0; y < gdk_pixbuf_get_height(picture); ++y) {
        guchar *p = gdk_pixbuf_get_pixels(picture) + y * gdk_pixbuf_get_rowstride(picture);
        for (int x = 0; x < gdk_pixbuf_get_width(picture); ++x) {
            GdkRGBA color = {p[0] / 255., p[1] / 255., p[2] / 255., 1};
            train_tone(&color);
            p[0] = lround(color.red * 255);
            p[1] = lround(color.green * 255);
            p[2] = lround(color.blue * 255);
            p += gdk_pixbuf_get_n_channels(picture);
        }
    }
    g_object_set_data_full(G_OBJECT(widget), "train-crt", picture, g_object_unref);
    return picture;
}

static void train_update(GtkWidget *w, int i) {
    if (!strcmp(ex_id(i), "logo")) {
        gtk_widget_set_size_request(w, 96, 36);
        gtk_widget_queue_draw(w);
    }
    if (GTK_IS_LABEL(w) && ex_kind(ex_parent(i)) == EX_BUTTON) gtk_label_set_yalign(GTK_LABEL(w), .5);
    if (*property(i, "max-width") && !strcmp(property(i, "align-self"), "center")) {
        GtkWidget *parent = gtk_widget_get_parent(w);
        GtkWidget *target = widgets[ex_parent(i)];
        if (parent != target && GTK_IS_BOX(target) && parent) {
            g_object_ref(w);
            gtk_container_remove(GTK_CONTAINER(parent), w);
            gtk_box_pack_start(GTK_BOX(target), w, FALSE, TRUE, 0);
            g_object_unref(w);
        }
        int margin = MAX(0, (train_view.width - pixels(property(i, "max-width"))) / 2);
        gtk_widget_set_margin_start(w, margin);
        gtk_widget_set_margin_end(w, margin);
    }
    if (!strcmp(property(i, "surface"), "stack")) train_retarget(w);
    if (*property(i, "surface")) gtk_widget_queue_draw(w);
}
