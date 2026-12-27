// The Variable Type poster uses the embedded variable face in Pango.
// Fontconfig registrations are private to this process. Keep the backing
// file alive until the Pango layouts have been released.
#include <errno.h>
#include <fontconfig/fontconfig.h>
#include <unistd.h>

typedef struct {
    double weight, stretch, slant, x, y, scale;
} Axes;

typedef struct {
    int surface, rows, pad, handle;
    int width, height;
    bool reduced, held, dragging, touched;
    GtkWidget *canvas, *slider;
    char *path;
    guint tick;
    gint64 started, changed;
    Axes target, from;
    Animation font_motion, grip_motion, size_motion;
} Poster;

static bool load_face(Poster *p) {
    int file = g_file_open_tmp("exact-font-XXXXXX", &p->path, NULL);
    if (file < 0) return false;
    int size = ex_face_size(0), copied = 0;
    const unsigned char *bytes = ex_face_data(0);
    while (bytes && copied < size) {
        ssize_t n = write(file, bytes + copied, size - copied);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        copied += n;
    }
    if (close(file) || copied != size || !FcConfigAppFontAddFile(NULL, (FcChar8 *)p->path)) return false;
    pango_font_map_changed(pango_cairo_font_map_get_default());
    return true;
}

static void free_face(Poster *p) {
    if (p->path) {
        unlink(p->path);
        g_free(p->path);
    }
}

static double elapsed_ms(Poster *p, gint64 time) {
    return MAX(0, frame_time(p->canvas) - time) / 1000.;
}

static double fraction(Animation *a, double ms) {
    return a->duration > 0 ? ease(a->easing, CLAMP((ms - a->delay) / a->duration, 0., 1.)) : 1;
}

static Axes axes_at(Poster *p) {
    double elapsed = elapsed_ms(p, p->changed);
    double t = fraction(&p->font_motion, elapsed), u = fraction(&p->grip_motion, elapsed);
    return (Axes){
        mix(p->from.weight, p->target.weight, t), mix(p->from.stretch, p->target.stretch, t),
        mix(p->from.slant, p->target.slant, t), mix(p->from.x, p->target.x, u),
        mix(p->from.y, p->target.y, u), mix(p->from.scale, p->target.scale, fraction(&p->size_motion, elapsed))
    };
}

static gboolean type_tick(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    Poster *p = data;
    gtk_widget_queue_draw(w);
    double ms = elapsed_ms(p, p->changed);
    if (ms <= MAX(p->grip_motion.duration, p->size_motion.duration))
        gtk_widget_queue_draw(p->slider);
    if (!p->reduced || ms < p->font_motion.duration || ms < p->grip_motion.duration ||
        ms < p->size_motion.duration) return G_SOURCE_CONTINUE;
    p->tick = 0;
    return G_SOURCE_REMOVE;
}

static void poster_update(Poster *p, bool interactive) {
    int row = p->rows + 1;
    const char *variation = property(row, "font-variation-settings");
    const char *slant = strchr(variation, ' ');
    const char *translate = property(p->handle, "translate");
    const char *y = strchr(translate, ' ');
    Axes target = {
        number(property(row, "font-weight"), 400), number(property(row, "font-stretch"), 100),
        slant ? number(slant, 0) : 0, number(translate, 0), y ? number(y, 0) : 0,
        number(property(p->handle, "scale"), 1)
    };
    p->from = interactive ? axes_at(p) : target;
    p->target = target;
    p->changed = frame_time(p->canvas);
    if (interactive) p->touched = true;
    const char *grip = property(p->handle, "transition");
    const char *size = strstr(grip, "scale ");
    p->font_motion = animation(property(row, "transition"));
    p->grip_motion = g_str_has_prefix(grip, "translate ") ? animation(grip) : (Animation){0};
    p->size_motion = size ? animation(size) : (Animation){0};
    atk_object_set_description(gtk_widget_get_accessible(p->slider), property(p->pad, "aria-valuetext"));
    gtk_widget_queue_draw(p->canvas);
    gtk_widget_queue_draw(p->slider);
    if (!p->tick && (!p->reduced || interactive))
        p->tick = gtk_widget_add_tick_callback(p->canvas, type_tick, p, NULL);
}

static void poster_viewport(Poster *p, int width, int height) {
    gboolean enabled;
    g_object_get(gtk_widget_get_settings(p->canvas), "gtk-enable-animations", &enabled, NULL);
    if (p->width == width && p->height == height && p->reduced == !enabled) return;
    if (!ex_viewport(width, height, !enabled, EX_FINE)) return;
    p->width = width;
    p->height = height;
    p->reduced = !enabled;
    if (!p->started) p->started = frame_time(p->canvas);
    poster_update(p, false);
}

static void changed_motion(GtkSettings *settings, GParamSpec *param, gpointer data) {
    (void)settings;
    (void)param;
    Poster *p = data;
    poster_viewport(p, p->width, p->height);
}

static gboolean position_pad(GtkOverlay *overlay, GtkWidget *child, GtkAllocation *area, gpointer data) {
    (void)child;
    Poster *p = data;
    int width = gtk_widget_get_allocated_width(GTK_WIDGET(overlay));
    int height = gtk_widget_get_allocated_height(GTK_WIDGET(overlay));
    poster_viewport(p, width, height);
    int pad = p->pad, frame = ex_padding(0);
    *area = (GtkAllocation){
        width - frame - pixels(property(pad, "right")) - ex_width(pad),
        height - frame - pixels(property(pad, "bottom")) - ex_height(pad),
        ex_width(pad), ex_height(pad)
    };
    return TRUE;
}

static void set_brush(cairo_t *cr, int i, const char *name) {
    GdkRGBA color;
    if (paint_color(i, name, &color)) gdk_cairo_set_source_rgba(cr, &color);
}

static void row_layout(PangoLayout *layout, int i, Axes axes, double size) {
    char *weight = decimal(axes.weight), *wdth = decimal(axes.stretch), *slnt = decimal(axes.slant);
    char *variations = g_strdup_printf("wght=%s,wdth=%s,slnt=%s", weight, wdth, slnt);
    PangoFontDescription *desc = pango_font_description_new();
    pango_font_description_set_family(desc, property(i, "font-family"));
    pango_font_description_set_absolute_size(desc, PANGO_SCALE * size);
    pango_font_description_set_variations(desc, variations);
    pango_layout_set_font_description(layout, desc);
    pango_font_description_free(desc);
    g_free(weight);
    g_free(wdth);
    g_free(slnt);
    g_free(variations);
    PangoAttrList *attrs = pango_attr_list_new();
    double tracking = number(property(i, "letter-spacing"), 0);
    pango_attr_list_insert(attrs, pango_attr_letter_spacing_new(round(tracking * PANGO_SCALE)));
    pango_layout_set_attributes(layout, attrs);
    pango_attr_list_unref(attrs);
    pango_layout_set_text(layout, ex_text(i), -1);
}

static gboolean draw_poster(GtkWidget *w, cairo_t *cr, gpointer data) {
    Poster *p = data;
    double frame = ex_padding(0);
    set_brush(cr, 0, property(0, "background-color"));
    cairo_paint(cr);
    double width = p->width - 2 * frame, height = p->height - 2 * frame;
    if (width <= 0 || height <= 0) return TRUE;
    cairo_translate(cr, frame, frame);
    rounded(cr, width, height, pixels(property(p->surface, "border-radius")));
    cairo_clip(cr);
    set_brush(cr, p->surface, property(p->surface, "background-color"));
    cairo_paint(cr);
    double ms = elapsed_ms(p, p->started);
    Axes current = axes_at(p);
    PangoLayout *layout = gtk_widget_create_pango_layout(w, NULL);
    pango_context_set_round_glyph_positions(pango_layout_get_context(layout), FALSE);
    for (int j = p->rows + 1; j < ex_count() && ex_parent(j) == p->rows; ++j) {
        if (!ex_visible(j)) continue;
        double top = number(property(j, "top"), 0);
        double size = number(property(j, "font-size"), ex_font_size(j));
        if (top > height || top + 2 * size < 0) continue;
        const char *rule = property(j, "animation");
        const char *slide = strstr(rule, "slide ");
        Axes axes = current;
        if (!p->touched && slide) {
            Animation arrive = animation(rule);
            for (int k = 0; k < ex_frame_count(); ++k)
                if (!strcmp(ex_frame_name(k), arrive.name) && !strcmp(ex_frame_key(k), "font-weight"))
                    axes.weight = mix(number(ex_frame_value(k), axes.weight), axes.weight, fraction(&arrive, ms));
        }
        row_layout(layout, j, axes, size);
        int tw, th;
        pango_layout_get_size(layout, &tw, &th);
        double x = number(property(j, "left"), 0);
        if (slide) {
            Animation a = animation(slide);
            double t = a.duration ? fmod((ms - a.delay) / a.duration, 1.) : 0;
            if (strstr(slide, "reverse")) t = 1 - t;
            for (int k = 0; k < ex_frame_count(); ++k)
                if (!strcmp(ex_frame_name(k), a.name) && !strcmp(ex_frame_key(k), "translate"))
                    x += t * (tw / (double)PANGO_SCALE) * number(ex_frame_value(k), 0) / 100.;
        }
        double line = size * number(property(j, "line-height"), 1);
        cairo_move_to(cr, x, top + (line - th / (double)PANGO_SCALE) / 2);
        set_brush(cr, j, ex_color(j));
        pango_cairo_show_layout(cr, layout);
    }
    g_object_unref(layout);
    return TRUE;
}

static void box_ink(cairo_t *cr, int i, double width, double height) {
    double radius = number(property(i, "border-radius"), 0);
    rounded(cr, width, height, radius);
    set_brush(cr, i, property(i, "background-color"));
    cairo_fill(cr);
    char color[32];
    int border;
    if (sscanf(property(i, "border"), "%4dpx solid %31s", &border, color) == 2 && border > 0) {
        cairo_save(cr);
        cairo_translate(cr, border / 2., border / 2.);
        rounded(cr, width - border, height - border, radius - border / 2.);
        set_brush(cr, i, color);
        cairo_set_line_width(cr, border);
        cairo_stroke(cr);
        cairo_restore(cr);
    }
}

static gboolean draw_pad(GtkWidget *w, cairo_t *cr, gpointer data) {
    Poster *p = data;
    int pad = p->pad, h = p->handle;
    int width = ex_width(pad), height = ex_height(pad);
    box_ink(cr, pad, width, height);
    rounded(cr, width, height, pixels(property(pad, "border-radius")));
    cairo_clip(cr);
    cairo_translate(cr, 1, 1);
    for (int i = pad + 1; i < h; ++i) {
        if (ex_parent(i) != pad || !ex_visible(i)) continue;
        double x = number(property(i, "left"), 0) * (width - 2) / 100;
        double y = number(property(i, "top"), 0) * (height - 2) / 100;
        cairo_rectangle(cr, x, y, ex_width(i) ? ex_width(i) : width - 2, ex_height(i) ? ex_height(i) : height - 2);
        set_brush(cr, i, property(i, "background-color"));
        cairo_fill(cr);
    }
    Axes axes = axes_at(p);
    cairo_save(cr);
    cairo_translate(cr, axes.x + ex_width(h) / 2., axes.y + ex_height(h) / 2.);
    cairo_scale(cr, axes.scale, axes.scale);
    for (int i = h; i < ex_count() && (i == h || ex_parent(i) >= h); ++i) {
        if (!ex_visible(i)) continue;
        cairo_save(cr);
        cairo_translate(cr, -ex_width(i) / 2., -ex_height(i) / 2.);
        box_ink(cr, i, ex_width(i), ex_height(i));
        cairo_restore(cr);
    }
    cairo_restore(cr);
    if (gtk_widget_has_visible_focus(w))
        gtk_render_focus(gtk_widget_get_style_context(w), cr, 2, 2, width - 6, height - 6);
    return TRUE;
}

static gboolean poster_pointer(GtkWidget *w, GdkEvent *event, gpointer data) {
    Poster *p = data;
    bool slider = w == p->slider;
    bool *down = slider ? &p->dragging : &p->held;
    int node = slider ? p->pad : p->rows, kind;
    double x = 0, y = 0;
    switch (event->type) {
    case GDK_BUTTON_PRESS:
    case GDK_BUTTON_RELEASE:
        if (event->button.button != 1) return FALSE;
        kind = event->type == GDK_BUTTON_PRESS ? EX_DOWN : EX_UP;
        x = event->button.x;
        y = event->button.y;
        break;
    case GDK_MOTION_NOTIFY:
        kind = EX_MOVE;
        x = event->motion.x;
        y = event->motion.y;
        break;
    case GDK_GRAB_BROKEN:
    case GDK_TOUCH_CANCEL:
        kind = EX_CANCEL;
        break;
    default:
        return FALSE;
    }
    if (!(ex_event_mask(node) & kind) || (!*down && kind != EX_DOWN)) return FALSE;
    int inset = slider ? 1 : ex_padding(0);
    if (kind == EX_DOWN && !slider &&
        (x < inset || x >= p->width - inset || y < inset || y >= p->height - inset)) return FALSE;
    if (slider && kind == EX_DOWN) gtk_widget_grab_focus(w);
    if (!ex_pointer(node, kind, x - inset, y - inset)) return FALSE;
    *down = kind == EX_DOWN || kind == EX_MOVE;
    poster_update(p, true);
    return TRUE;
}

static gboolean poster_key(GtkWidget *w, GdkEventKey *event, gpointer data) {
    (void)w;
    Poster *p = data;
    const char *key;
    switch (event->keyval) {
    case GDK_KEY_Up: key = "ArrowUp"; break;
    case GDK_KEY_Down: key = "ArrowDown"; break;
    case GDK_KEY_Left: key = "ArrowLeft"; break;
    case GDK_KEY_Right: key = "ArrowRight"; break;
    case GDK_KEY_Home: key = "Home"; break;
    default: return FALSE;
    }
    if (!ex_key(p->pad, key, (event->state & GDK_SHIFT_MASK) != 0)) return FALSE;
    poster_update(p, true);
    return TRUE;
}

static GtkWidget *poster_area(Poster *p, int node, int name, GCallback paint) {
    GtkWidget *area = gtk_drawing_area_new();
    set_id(area, ex_id(name));
    gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK);
    g_signal_connect(area, "event", G_CALLBACK(poster_pointer), p);
    g_signal_connect_after(area, "draw", paint, p);
    AtkObject *a = gtk_widget_get_accessible(area);
    atk_object_set_name(a, ex_label(node));
    atk_object_set_role(a, node == p->pad ? ATK_ROLE_SLIDER : ATK_ROLE_IMAGE);
    return area;
}

static int run_poster(GtkWidget *window, const char *fixture) {
    Poster p = {0};
    for (int i = 0; i < ex_count(); ++i) {
        if (ex_inset(i) && ex_event_mask(i)) p.rows = i;
        if (ex_event_mask(i) & EX_KEY) p.pad = i;
        if (p.pad && ex_parent(i) == p.pad && *property(i, "translate")) p.handle = i;
    }
    if (!p.rows || !p.pad || !p.handle || !load_face(&p)) {
        g_printerr("Could not load the poster and embedded font.\n");
        free_face(&p);
        return 1;
    }
    p.surface = ex_parent(p.rows);
    GtkWidget *root = gtk_overlay_new();
    set_id(root, ex_id(0));
    p.canvas = poster_area(&p, p.rows, p.surface, G_CALLBACK(draw_poster));
    p.slider = poster_area(&p, p.pad, p.pad, G_CALLBACK(draw_pad));
    gtk_widget_set_can_focus(p.slider, TRUE);
    g_signal_connect(p.slider, "key-press-event", G_CALLBACK(poster_key), &p);
    gtk_container_add(GTK_CONTAINER(root), p.canvas);
    gtk_overlay_add_overlay(GTK_OVERLAY(root), p.slider);
    g_signal_connect(root, "get-child-position", G_CALLBACK(position_pad), &p);
    gtk_container_add(GTK_CONTAINER(window), root);
    GtkSettings *settings = gtk_widget_get_settings(window);
    gulong listener = g_signal_connect(settings, "notify::gtk-enable-animations", G_CALLBACK(changed_motion), &p);
    gtk_widget_show_all(window);
    int status = 0;
#ifdef EX_GTK_TEST
    extern int test_window(GtkWidget *, const char *);
    status = test_window(window, fixture);
#else
    (void)fixture;
    gtk_main();
#endif
    g_signal_handler_disconnect(settings, listener);
    free_face(&p);
    return status;
}
