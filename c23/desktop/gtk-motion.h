// Animated images use the bytes compiled from the Contract. A single
// composited frame per image is sufficient even for an infinite loop.
#include <webp/demux.h>

typedef struct {
    GdkPixbufAnimation *gif;
    GdkPixbufAnimationIter *iter;
    WebPAnimDecoder *webp;
    WebPAnimInfo info;
    gint64 until, epoch;
    GdkPixbuf *frame;
} Picture;

static void picture_clear(Picture *p) {
    g_clear_object(&p->frame);
    g_clear_object(&p->iter);
    g_clear_object(&p->gif);
    if (p->webp) WebPAnimDecoderDelete(p->webp);
    *p = (Picture){0};
}

static void picture_load(Picture *p, int i) {
    const unsigned char *bytes = ex_asset_data(i);
    int size = ex_asset_size(i);
    if (!bytes || size <= 0) return;
    if (size >= 12 && !memcmp(bytes, "RIFF", 4) && !memcmp(bytes + 8, "WEBP", 4)) {
        WebPData data = {bytes, size};
        p->webp = WebPAnimDecoderNew(&data, NULL);
        if (p->webp && !WebPAnimDecoderGetInfo(p->webp, &p->info)) picture_clear(p);
    } else {
        GdkPixbufLoader *loader = gdk_pixbuf_loader_new();
        bool loaded = gdk_pixbuf_loader_write(loader, bytes, size, NULL);
        if (gdk_pixbuf_loader_close(loader, NULL) && loaded) {
            GdkPixbufAnimation *gif = gdk_pixbuf_loader_get_animation(loader);
            if (gif) p->gif = g_object_ref(gif);
        }
        g_object_unref(loader);
    }
}

// GdkPixbufAnimationIter uses GTimeVal, even when a frame clock supplies
// elapsed time rather than a wall-clock timestamp.
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
static void picture_advance(Picture *p, gint64 ms) {
    if (p->gif) {
        if (!p->iter) {
            GTimeVal zero = {0};
            p->iter = gdk_pixbuf_animation_get_iter(p->gif, &zero);
        }
        GTimeVal time = {ms / 1000, ms % 1000 * 1000};
        gdk_pixbuf_animation_iter_advance(p->iter, &time);
        g_set_object(&p->frame, gdk_pixbuf_animation_iter_get_pixbuf(p->iter));
        int delay = gdk_pixbuf_animation_iter_get_delay_time(p->iter);
        p->until = delay < 0 ? -1 : ms + MAX(delay, 1);
    } else if (p->webp) {
        // The decoder timestamps are cumulative within one pass. Once
        // the duration is known, jump straight over any missed cycles.
        while (p->until >= 0 && ms >= p->until) {
            if (!WebPAnimDecoderHasMoreFrames(p->webp)) {
                gint64 period = p->until - p->epoch;
                if (period <= 0 || (p->info.loop_count && ms / period >= p->info.loop_count)) {
                    p->until = -1;
                    break;
                }
                p->epoch = ms / period * period;
                WebPAnimDecoderReset(p->webp);
            }
            uint8_t *rgba;
            int end;
            if (!WebPAnimDecoderGetNext(p->webp, &rgba, &end)) {
                p->until = -1;
                break;
            }
            p->until = p->epoch + end;
            g_clear_object(&p->frame);
            p->frame = gdk_pixbuf_new_from_data(rgba, GDK_COLORSPACE_RGB, TRUE, 8,
                                                 p->info.canvas_width, p->info.canvas_height,
                                                 p->info.canvas_width * 4, NULL, NULL);
        }
    }
}
G_GNUC_END_IGNORE_DEPRECATIONS

static void picture_draw(cairo_t *cr, int i, GdkPixbuf *frame, double width, double height) {
    if (!frame) return;
    double fw = gdk_pixbuf_get_width(frame), fh = gdk_pixbuf_get_height(frame);
    double sx = width / fw, sy = height / fh;
    const char *fit = property(i, "object-fit");
    if (!strcmp(fit, "cover")) sx = sy = MAX(sx, sy);
    if (!strcmp(fit, "contain")) sx = sy = MIN(sx, sy);
    cairo_translate(cr, (width - fw * sx) / 2, (height - fh * sy) / 2);
    cairo_scale(cr, sx, sy);
    gdk_cairo_set_source_pixbuf(cr, frame, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    cairo_rectangle(cr, 0, 0, fw, fh);
    cairo_fill(cr);
}

typedef struct {
    double blur, grayscale, dx, dy, shadow;
    GdkRGBA color;
} Filter;

static Filter read_filter(int i) {
    Filter f = {0};
    const char *s = property(i, "filter");
    const char *blur = strstr(s, "blur("), *gray = strstr(s, "grayscale(");
    if (blur) f.blur = number(blur + 5, 0);
    if (gray) f.grayscale = number(gray + 10, 1);
    char x[32], y[32], radius[32], color[128];
    if (sscanf(s, "drop-shadow(%31s %31s %31s %127[^)])", x, y, radius, color) == 4) {
        f.dx = number(x, 0);
        f.dy = number(y, 0);
        f.shadow = number(radius, 0);
        paint_color(i, color, &f.color);
    }
    return f;
}

static double mix(double a, double b, double t) {
    return (1 - t) * a + t * b;
}

static GdkRGBA mix_color(GdkRGBA a, GdkRGBA b, double t) {
    // Premultiply before interpolating from a transparent shadow.
    double alpha = mix(a.alpha, b.alpha, t);
    if (alpha > 0) t = t * b.alpha / alpha;
    return (GdkRGBA){mix(a.red, b.red, t), mix(a.green, b.green, t), mix(a.blue, b.blue, t), alpha};
}

static Filter mix_filter(Filter a, Filter b, double t) {
    return (Filter){
        mix(a.blur, b.blur, t), mix(a.grayscale, b.grayscale, t), mix(a.dx, b.dx, t),
        mix(a.dy, b.dy, t), mix(a.shadow, b.shadow, t), mix_color(a.color, b.color, t)
    };
}

// The filter fixtures have a solid ink and an alpha mask. Convolve the
// mask in two passes. Keep transparent pixels outside the mask at zero.
static void blur_mask(cairo_surface_t *mask, double sigma) {
    if (sigma < .1) return;
    int width = cairo_image_surface_get_width(mask), height = cairo_image_surface_get_height(mask);
    int stride = cairo_image_surface_get_stride(mask);
    double kernel[49], norm = 0;
    int radius = (int)ceil(3 * MIN(16., sigma));
    for (int k = 0; k <= radius; ++k) {
        kernel[k] = exp(-.5 * k * k / (sigma * sigma));
        norm += k ? 2 * kernel[k] : kernel[k];
    }
    for (int k = 0; k <= radius; ++k) kernel[k] /= norm;
    cairo_surface_flush(mask);
    unsigned char *alpha = cairo_image_surface_get_data(mask);
    double *tmp = g_new(double, width * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            double a = 0;
            for (int j = MAX(0, x - radius); j <= MIN(width - 1, x + radius); ++j)
                a += kernel[abs(j - x)] * alpha[y * stride + j];
            tmp[y * width + x] = a;
        }
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            double a = 0;
            for (int j = MAX(0, y - radius); j <= MIN(height - 1, y + radius); ++j)
                a += kernel[abs(j - y)] * tmp[j * width + x];
            alpha[y * stride + x] = (unsigned char)(a + .5);
        }
    }
    g_free(tmp);
    cairo_surface_mark_dirty(mask);
}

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

static void painted_path(cairo_t *cr, int i, double width, double height) {
    if (!strcmp(ex_tag(i), "circle"))
        cairo_arc(cr, number(property(i, "cx"), 0), number(property(i, "cy"), 0),
                  number(property(i, "r"), 0), 0, 2 * G_PI);
    else
        rounded(cr, width, height, pixels(property(i, "border-radius")));
}

static void filter_pass(cairo_t *cr, int i, int width, int height, double sigma, GdkRGBA ink) {
    if (sigma < .1 || width <= 0 || height <= 0 || width > 1024 || height > 1024) {
        painted_path(cr, i, width, height);
        gdk_cairo_set_source_rgba(cr, &ink);
        cairo_fill(cr);
        return;
    }
    int pad = ceil(3 * MIN(sigma, 16.));
    cairo_surface_t *mask = cairo_image_surface_create(CAIRO_FORMAT_A8, width + 2 * pad, height + 2 * pad);
    cairo_t *mc = cairo_create(mask);
    cairo_translate(mc, pad, pad);
    painted_path(mc, i, width, height);
    cairo_fill(mc);
    cairo_destroy(mc);
    blur_mask(mask, sigma);
    gdk_cairo_set_source_rgba(cr, &ink);
    cairo_mask_surface(cr, mask, -pad, -pad);
    cairo_surface_destroy(mask);
}

static void apply_filter(cairo_t *cr, int i, int width, int height, Filter f, GdkRGBA ink) {
    if (f.color.alpha > 0) {
        cairo_save(cr);
        cairo_translate(cr, f.dx, f.dy);
        filter_pass(cr, i, width, height, f.shadow, f.color);
        cairo_restore(cr);
    }
    double gray = .2126 * ink.red + .7152 * ink.green + .0722 * ink.blue;
    GdkRGBA monochrome = {gray, gray, gray, ink.alpha};
    filter_pass(cr, i, width, height, f.blur, mix_color(ink, monochrome, f.grayscale));
}

typedef struct {
    int tile, content;
    bool mounted, is_image;
    guint tick;
    gint64 mounted_at, changed_at;
    char *rule;
    Animation motion, transition;
    Filter before, after;
    Picture picture;
} Motion;

static bool motion_node(int i) {
    return !strcmp(ex_tag(i), "image") || !strcmp(ex_tag(i), "box");
}

static gint64 frame_time(GtkWidget *w) {
    GdkFrameClock *clock = gtk_widget_get_frame_clock(w);
    return clock ? gdk_frame_clock_get_frame_time(clock) : g_get_monotonic_time();
}

#ifdef EX_GTK_TEST
// The tests compare the authored timeline at precise points in addition
// to observing real frames and the after-paint timer.
static int forced_ms = -1;
void motion_clock(int ms) { forced_ms = ms; }
#endif

static gint64 time_since(GtkWidget *w, gint64 start) {
#ifdef EX_GTK_TEST
    if (forced_ms >= 0) return forced_ms;
#endif
    return MAX(0, frame_time(w) - start) / 1000;
}

static gboolean motion_tick(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    Motion *m = data;
    bool redraw = m->mounted;
    if (m->is_image)
        redraw = m->picture.until >= 0 && time_since(w, m->mounted_at) >= m->picture.until;
    if (redraw && in_viewport(w)) gtk_widget_queue_draw(w);
    bool running = m->motion.duration > 0 && !m->motion.paused;
    bool changing = m->changed_at && time_since(w, m->changed_at) < m->transition.duration;
    if (m->mounted && (running || changing || (m->is_image && m->picture.until >= 0)))
        return G_SOURCE_CONTINUE;
    m->tick = 0;
    return G_SOURCE_REMOVE;
}

static void motion_clear(Motion *m) {
    g_clear_pointer(&m->rule, g_free);
    picture_clear(&m->picture);
    m->mounted = false;
    m->changed_at = 0;
}

static void motion_free(gpointer data) {
    motion_clear(data);
    g_free(data);
}

static void motion_update(GtkWidget *w) {
    Motion *m = g_object_get_data(G_OBJECT(w), "motion");
    if (!ex_visible(m->tile)) {
        if (m->tick) gtk_widget_remove_tick_callback(w, m->tick);
        m->tick = 0;
        if (m->mounted) motion_clear(m);
        return;
    }
    const char *filter = property(m->content, "filter");
    if (!m->mounted) {
        m->mounted = true;
        m->mounted_at = frame_time(w);
        if (m->is_image) picture_load(&m->picture, m->tile);
        m->motion = animation(property(m->content, "animation"));
        m->transition = animation(property(m->content, "transition"));
        m->rule = g_strdup(filter);
        m->after = read_filter(m->content);
    } else if (strcmp(m->rule, filter)) {
        m->before = m->after;
        m->after = read_filter(m->content);
        m->changed_at = frame_time(w);
        g_free(m->rule);
        m->rule = g_strdup(filter);
    }
    if (!m->tick && (m->is_image || m->changed_at || (m->motion.duration > 0 && !m->motion.paused)))
        m->tick = gtk_widget_add_tick_callback(w, motion_tick, m, NULL);
    gtk_widget_queue_draw(w);
}

static void transform(cairo_t *cr, int i, const Animation *a, double ms, double width, double height) {
    Tween t = tween(a, "translate", ms);
    if (t.from) {
        const char *a_y = strchr(t.from, ' '), *b_y = strchr(t.to, ' ');
        double x = mix(number(t.from, 0), number(t.to, 0), t.fraction);
        double y = a_y && b_y ? mix(number(a_y, 0), number(b_y, 0), t.fraction) : 0;
        cairo_translate(cr, x, y);
    }
    double ox = 50, oy = 50;
    sscanf(property(i, "transform-origin"), "%lf%% %lf%%", &ox, &oy);
    ox *= width / 100;
    oy *= height / 100;
    cairo_translate(cr, ox, oy);
    cairo_rotate(cr, animated_number(a, "rotate", ms, 0) * G_PI / 180);
    double scale = animated_number(a, "scale", ms, 1);
    if (scale > 0) cairo_scale(cr, scale, scale);
    cairo_translate(cr, -ox, -oy);
}

static bool sweep_gradient(cairo_t *cr, int i, double width, double height) {
    char stops[3][32];
    if (sscanf(property(i, "background-image"), "linear-gradient(90deg, %31[^,], %31[^,], %31[^)])",
               stops[0], stops[1], stops[2]) != 3) return false;
    cairo_pattern_t *pattern = cairo_pattern_create_linear(0, 0, width, 0);
    for (int j = 0; j < 3; ++j) {
        GdkRGBA ink;
        if (paint_color(i, stops[j], &ink))
            cairo_pattern_add_color_stop_rgba(pattern, j * .5, ink.red, ink.green, ink.blue, ink.alpha);
    }
    cairo_rectangle(cr, 0, 0, width, height);
    cairo_set_source(cr, pattern);
    cairo_fill(cr);
    cairo_pattern_destroy(pattern);
    return true;
}

static gboolean draw_motion(GtkWidget *w, cairo_t *cr, gpointer data) {
    Motion *m = data;
    if (!m->mounted) return FALSE;
    int tile = m->tile, i = m->content;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    gint64 ms = time_since(w, m->mounted_at);
    GdkRGBA ink;
    painted_path(cr, tile, width, height);
    if (paint_color(tile, property(tile, "background-color"), &ink)) {
        gdk_cairo_set_source_rgba(cr, &ink);
        cairo_fill_preserve(cr);
    }
    if (m->is_image || !strcmp(property(tile, "overflow"), "hidden")) cairo_clip(cr);
    else cairo_new_path(cr);
    if (m->is_image) {
        picture_advance(&m->picture, ms);
        picture_draw(cr, tile, m->picture.frame, width, height);
        return TRUE;
    }
    if (i != tile && strcmp(ex_tag(i), "circle")) {
        int cw = ex_width(i), ch = ex_height(i);
        if (!strcmp(property(tile, "align-items"), "center")) cairo_translate(cr, (width - cw) / 2, 0);
        if (!strcmp(property(tile, "justify-content"), "center")) cairo_translate(cr, 0, (height - ch) / 2);
        width = cw;
        height = ch;
    }
    transform(cr, i, &m->motion, ms, width, height);
    if (sweep_gradient(cr, i, width, height)) return TRUE;
    Tween color = tween(&m->motion, "background-color", ms);
    GdkRGBA from, to;
    const char *key = !strcmp(ex_tag(i), "circle") ? "fill" : "background-color";
    if (color.from && paint_color(i, color.from, &from) && paint_color(i, color.to, &to))
        ink = mix_color(from, to, color.fraction);
    else if (!paint_color(i, property(i, key), &ink)) return TRUE;
    Filter f = m->after;
    if (m->changed_at && m->transition.duration > 0) {
        double t = MIN(1., time_since(w, m->changed_at) / m->transition.duration);
        f = mix_filter(m->before, f, ease(m->transition.easing, t));
    }
    apply_filter(cr, i, width, height, f, ink);
    return TRUE;
}

static GtkWidget *motion_widget(int i) {
    Motion *m = g_new0(Motion, 1);
    m->tile = m->content = i;
    m->is_image = !strcmp(ex_tag(i), "image");
    // A tile contains at most one moving box or a filtered SVG circle.
    if (ex_parent(i + 1) == i) {
        m->content = i + 1;
        if (!strcmp(ex_tag(i + 1), "svg") && ex_parent(i + 2) == i + 1) m->content = i + 2;
    }
    GtkWidget *w = gtk_drawing_area_new();
    gtk_widget_set_has_window(w, FALSE);
    gtk_widget_set_valign(w, GTK_ALIGN_START);
    if (m->is_image) atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    g_object_set_data_full(G_OBJECT(w), "motion", m, motion_free);
    g_signal_connect_after(w, "draw", G_CALLBACK(draw_motion), m);
    return w;
}

// GtkFlowBox distributes spare width among columns. The Contract uses a
// fixed gap and leaves the end of each line blank. The flow box still
// measures the rows and owns wrapping, focus and accessibility.
static void pack_tiles(GtkWidget *w, GtkAllocation *box, gpointer data) {
    int row = GPOINTER_TO_INT(data);
    int left = pixels(property(row, "padding-left")), right = pixels(property(row, "padding-right"));
    int x = left, y = 0, gap = ex_gap(row);
    int width = ex_width(row + 1), height = ex_height(row + 1);
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    for (GList *child = children; child; child = child->next) {
        if (!gtk_widget_get_visible(child->data)) continue;
        if (x > left && x + width + right > box->width) {
            x = left;
            y += height + gap;
        }
        GtkAllocation tile = {x, y, width, height};
        gtk_widget_size_allocate(child->data, &tile);
        x += width + gap;
    }
    g_list_free(children);
}
