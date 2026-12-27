// The animation clock is local to the mounted drawing. Replacing a points
// string keeps the playhead. Replacing the animation starts a new one.
typedef struct {
    char name[64], easing[96];
    double duration, delay;
    bool infinite, alternate, paused, both;
} Animation;

typedef struct {
    const char *from, *to;
    double fraction;
} Tween;

static double number(const char *text, double fallback) {
    char *end;
    double value = g_ascii_strtod(text, &end);
    return end == text || !isfinite(value) ? fallback : value;
}

static double milliseconds(const char *text) {
    char *end;
    double t = g_ascii_strtod(text, &end);
    if (end == text || !isfinite(t)) return 0;
    return !strcmp(end, "s") ? t * 1000 : !strcmp(end, "ms") ? t : 0;
}

static Animation animation(const char *rule) {
    Animation a = {0};
    // Keep the arguments of cubic-bezier together as one timing function.
    char *copy = g_strdup(rule), *out = copy;
    bool function = false;
    for (const char *p = rule; *p; ++p) {
        if (*p == '(') function = true;
        if (*p == ')') function = false;
        if (!function || *p != ' ') *out++ = *p;
    }
    *out = 0;
    char duration[32], delay[32];
    int n = sscanf(copy, "%63s %31s %95s %31s", a.name, duration, a.easing, delay);
    if (n >= 2) a.duration = milliseconds(duration);
    if (n >= 3 && g_str_has_suffix(a.easing, ",")) a.easing[strlen(a.easing)-1] = 0;
    if (n == 4) a.delay = milliseconds(delay);
    a.infinite = strstr(copy, " infinite") != NULL;
    a.alternate = strstr(copy, " alternate") != NULL;
    a.both = strstr(copy, " both") != NULL;
    a.paused = strstr(copy, " paused") != NULL;
    g_free(copy);
    return a;
}

static double bezier(double t, double a, double b) {
    double s = 1 - t;
    return 3 * s * t * (s * a + t * b) + t * t * t;
}

static double ease(const char *curve, double p) {
    if (p <= 0 || p >= 1 || !strcmp(curve, "linear")) return p;
    int steps;
    if (sscanf(curve, "steps(%4d)", &steps) == 1 && steps > 0) return floor(p * steps) / steps;
    double x1 = .25, y1 = .1, x2 = .25, y2 = 1;
    if (!strcmp(curve, "ease-out")) {
        x1 = y1 = 0; x2 = .58;
    } else if (!strcmp(curve, "ease-in")) {
        x1 = .42; y1 = 0; x2 = 1;
    } else if (!strcmp(curve, "ease-in-out")) {
        x1 = .42; y1 = 0; x2 = .58;
    } else if (g_str_has_prefix(curve, "cubic-bezier(")) {
        char *end;
        x1 = g_ascii_strtod(curve + 13, &end);
        if (*end == ',') y1 = g_ascii_strtod(end + 1, &end);
        if (*end == ',') x2 = g_ascii_strtod(end + 1, &end);
        if (*end == ',') y2 = g_ascii_strtod(end + 1, &end);
    }
    double lo = 0, hi = 1;
    for (int i = 0; i < 20; ++i) {
        double mid = (lo + hi) / 2;
        if (bezier(mid, x1, x2) < p) lo = mid;
        else hi = mid;
    }
    return bezier((lo + hi) / 2, y1, y2);
}

static Tween tween(const Animation *a, const char *key, double elapsed) {
    Tween value = {0};
    if (a->duration <= 0) return value;
    double p = ((a->paused ? 0 : elapsed) - a->delay) / a->duration;
    if (p < 0 && !a->both) return value;
    p = MAX(0, p);
    if (a->infinite) {
        double cycle = floor(p);
        p -= cycle;
        if (a->alternate && fmod(cycle, 2) >= 1) p = 1 - p;
    } else if (p >= 1 && !a->both)
        return value;
    p = 100 * MIN(p, 1);
    int start = -1, end = 101;
    for (int j = 0; j < ex_frame_count(); ++j) {
        if (strcmp(ex_frame_name(j), a->name) || strcmp(ex_frame_key(j), key)) continue;
        int at = ex_frame_percent(j);
        if (at <= p && at > start) {
            start = at;
            value.from = ex_frame_value(j);
        }
        if (at >= p && at < end) {
            end = at;
            value.to = ex_frame_value(j);
        }
    }
    if (!value.from || !value.to) return (Tween){0};
    const char *curve = a->easing;
    for (int j = 0; j < ex_frame_count(); ++j)
        if (ex_frame_percent(j) == start && !strcmp(ex_frame_name(j), a->name) &&
            !strcmp(ex_frame_key(j), "animation-timing-function"))
            curve = ex_frame_value(j);
    value.fraction = start == end ? 0 : ease(curve, (p - start) / (end - start));
    return value;
}

static double animated_number(const Animation *a, const char *key, double elapsed, double base) {
    Tween v = tween(a, key, elapsed);
    if (!v.from) return base;
    return (1 - v.fraction) * number(v.from, base) + v.fraction * number(v.to, base);
}

static bool in_viewport(GtkWidget *w) {
    if (!gtk_widget_get_mapped(w)) return false;
    GtkWidget *viewport = gtk_widget_get_ancestor(w, GTK_TYPE_VIEWPORT);
    if (!viewport) return true;
    int x, y;
    return gtk_widget_translate_coordinates(w, viewport, 0, 0, &x, &y) &&
           y < gtk_widget_get_allocated_height(viewport) && y + gtk_widget_get_allocated_height(w) > 0;
}

typedef struct {
    char *rule;
    Animation motion;
    gint64 start;
} Shape;

typedef struct {
    int index, count;
    guint tick;
    Shape shapes[];
} Svg;

static void free_svg(gpointer data) {
    Svg *svg = data;
    for (int j = 0; j < svg->count; ++j) g_free(svg->shapes[j].rule);
    g_free(svg);
}

static gboolean advance_svg(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    (void)data;
    if (in_viewport(w)) gtk_widget_queue_draw(w);
    return G_SOURCE_CONTINUE;
}

static void update_svg(GtkWidget *w) {
    Svg *svg = g_object_get_data(G_OBJECT(w), "svg");
    bool running = false;
    for (int j = 0; j < svg->count; ++j) {
        Shape *shape = &svg->shapes[j];
        const char *rule = property(svg->index + j + 1, "animation");
        if (g_strcmp0(shape->rule, rule)) {
            g_free(shape->rule);
            shape->rule = g_strdup(rule);
            shape->motion = animation(rule);
            shape->start = 0;
        }
        if (shape->motion.duration > 0 && !shape->motion.paused) running = true;
    }
    if (running && !svg->tick) svg->tick = gtk_widget_add_tick_callback(w, advance_svg, NULL, NULL);
    if (!running && svg->tick) {
        gtk_widget_remove_tick_callback(w, svg->tick);
        svg->tick = 0;
    }
    gtk_widget_queue_draw(w);
}

// Build the path while measuring it. SVG's pathLength scales a declared
// dash in authored units to the polyline's actual arc length.
static double polyline(cairo_t *cr, const char *p) {
    double length = 0, px = 0, py = 0;
    bool first = true;
    while (*p) {
        char *end;
        double x = g_ascii_strtod(p, &end);
        if (end == p || *end != ',' || !isfinite(x)) break;
        p = end + 1;
        double y = g_ascii_strtod(p, &end);
        if (end == p || !isfinite(y)) break;
        if (first) cairo_move_to(cr, x, y);
        else {
            length += hypot(x - px, y - py);
            cairo_line_to(cr, x, y);
        }
        px = x;
        py = y;
        p = end;
        first = false;
    }
    return length;
}

static bool svg_ink(int i, const char *key, GdkRGBA *color) {
    const char *name = property(i, key);
    if (!strcmp(name, "currentcolor")) name = ex_color(ex_parent(i));
    return strcmp(name, "none") && paint_color(i, name, color);
}

static void draw_shape(cairo_t *cr, int i, Shape *shape, gint64 now) {
    if (!shape->start) shape->start = now;
    double ms = (now - shape->start) / 1000.;
    const Animation *a = &shape->motion;
    double opacity = animated_number(a, "opacity", ms, number(property(i, "opacity"), 1));
    if (opacity <= 0) return;
    cairo_save(cr);
    cairo_new_path(cr);
    if (!strcmp(ex_tag(i), "circle")) {
        double r = animated_number(a, "r", ms, number(property(i, "r"), 0));
        if (r > 0)
            cairo_arc(cr, number(property(i, "cx"), 0), number(property(i, "cy"), 0), r, 0, 2 * G_PI);
    } else if (!strcmp(ex_tag(i), "polyline")) {
        double length = polyline(cr, property(i, "points"));
        double path = number(property(i, "pathLength"), length);
        double scale = path > 0 ? length / path : 1;
        double dash = scale * number(property(i, "stroke-dasharray"), 0);
        if (dash > 0) {
            double base = number(property(i, "stroke-dashoffset"), 0);
            cairo_set_dash(cr, &dash, 1, scale * animated_number(a, "stroke-dashoffset", ms, base));
        }
        if (!strcmp(property(i, "stroke-linecap"), "round")) cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        if (!strcmp(property(i, "stroke-linejoin"), "round")) cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    }
    GdkRGBA ink;
    if (svg_ink(i, "fill", &ink)) {
        ink.alpha *= opacity;
        gdk_cairo_set_source_rgba(cr, &ink);
        cairo_fill_preserve(cr);
    }
    if (svg_ink(i, "stroke", &ink)) {
        ink.alpha *= opacity;
        gdk_cairo_set_source_rgba(cr, &ink);
        cairo_set_line_width(cr, number(property(i, "stroke-width"), 1));
        cairo_stroke(cr);
    }
    cairo_new_path(cr);
    cairo_restore(cr);
}

static gboolean draw_svg(GtkWidget *w, cairo_t *cr, gpointer data) {
    Svg *svg = data;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double x, y, vw, vh;
    if (sscanf(property(svg->index, "viewBox"), "%lf %lf %lf %lf", &x, &y, &vw, &vh) == 4 &&
        vw > 0 && vh > 0 && isfinite(x) && isfinite(y) && isfinite(vw) && isfinite(vh)) {
        double scale = MIN(width / vw, height / vh);
        cairo_translate(cr, (width - vw * scale) / 2., (height - vh * scale) / 2.);
        cairo_scale(cr, scale, scale);
        cairo_translate(cr, -x, -y);
    }
    GdkFrameClock *clock = gtk_widget_get_frame_clock(w);
    gint64 now = clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
    for (int j = 0; j < svg->count; ++j) {
        int i = svg->index + j + 1;
        if (ex_visible(i)) draw_shape(cr, i, &svg->shapes[j], now);
    }
    return TRUE;
}

// A visible-overflow SVG can paint beyond its measured box. Its last
// point and ring have their center on the right edge.
static void expand_clip(GtkWidget *w, GtkAllocation *box, gpointer data) {
    (void)data;
    GtkAllocation clip = {box->x - 12, box->y - 12, box->width + 24, box->height + 24};
    gtk_widget_set_clip(w, &clip);
}

static GtkWidget *svg_widget(int i) {
    int count = 0;
    while (ex_parent(i + count + 1) == i) ++count;
    Svg *svg = g_malloc0(sizeof *svg + count * sizeof(Shape));
    svg->index = i;
    svg->count = count;
    GtkWidget *w = gtk_drawing_area_new();
    if (!strcmp(property(i, "overflow"), "visible")) {
        gtk_widget_set_has_window(w, FALSE);
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(expand_clip), NULL);
    }
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    g_object_set_data_full(G_OBJECT(w), "svg", svg, free_svg);
    g_signal_connect_after(w, "draw", G_CALLBACK(draw_svg), svg);
    return w;
}

#if defined(EX_MOTION_HOST) || defined(EX_TYPE_HOST)
static double mix(double a, double b, double t) {
    return (1 - t) * a + t * b;
}

static gint64 frame_time(GtkWidget *w) {
    GdkFrameClock *clock = gtk_widget_get_frame_clock(w);
    return clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
}

static char *decimal(double n) {
    char buf[G_ASCII_DTOSTR_BUF_SIZE];
    return g_strdup(g_ascii_dtostr(buf, sizeof buf, n));
}
#endif

#if defined(EX_MOTION_HOST) || defined(EX_TYPE_HOST) || defined(EX_VIDEO_HOST) || defined(EX_FLOW_HOST) || defined(EX_MAP_HOST)
static void rounded(cairo_t *cr, double width, double height, double radius) {
    double r = MIN(radius, MIN(width, height) / 2);
    if (r <= 0) {
        cairo_rectangle(cr, 0, 0, width, height);
        return;
    }
    cairo_new_sub_path(cr);
    cairo_arc(cr, width - r, r, r, -G_PI_2, 0);
    cairo_arc(cr, width - r, height - r, r, 0, G_PI_2);
    cairo_arc(cr, r, height - r, r, G_PI_2, G_PI);
    cairo_arc(cr, r, r, r, G_PI, 3 * G_PI_2);
    cairo_close_path(cr);
}
#endif
