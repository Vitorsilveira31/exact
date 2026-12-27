// Each relative box owns one clipped canvas. Keep a native child for
// every paragraph and shape, with the Contract ID and local coordinates.
// Body text is typeset within each available band in the same coordinates.
static struct {
    gint64 origin;
    int width, height, contact;
    double x, y;
    bool dragging;
    guint resize;
} page;

static void page_time(void) {
    ex_set_time((g_get_monotonic_time() - page.origin) / 1000.);
}

#ifdef EX_REFLOW_HOST
#include "gtk-fonts.h"
#endif

static double flow_size(int i) {
    return number(property(i, "font-size"), ex_font_size(i) ? ex_font_size(i) : 16);
}

static PangoAttrList *flow_style(int i) {
    PangoAttrList *attrs = pango_attr_list_new();
#ifdef EX_REFLOW_HOST
    const char *family = fonts.families[0];
    if (pixels(property(i, "font-weight")) == 700)
        pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
#else
    const char *family = property(i, "font-family");
#endif
    if (*family) pango_attr_list_insert(attrs, pango_attr_family_new(family));
    if (!strcmp(property(i, "font-style"), "italic"))
        pango_attr_list_insert(attrs, pango_attr_style_new(PANGO_STYLE_ITALIC));
    double track = number(property(i, "letter-spacing"), 0);
    if (track) pango_attr_list_insert(attrs, pango_attr_letter_spacing_new(track * PANGO_SCALE));
    pango_attr_list_insert(attrs, pango_attr_size_new_absolute(flow_size(i) * PANGO_SCALE));
    return attrs;
}

static PangoLayout *flow_layout(GtkWidget *w, cairo_t *cr, int i) {
    PangoLayout *layout = gtk_widget_create_pango_layout(w, NULL);
    PangoAttrList *attrs = flow_style(i);
    pango_layout_set_attributes(layout, attrs);
    pango_attr_list_unref(attrs);
    if (cr) {
        int ancestor = i;
        while (ancestor >= 0 && !*ex_color(ancestor)) ancestor = ex_parent(ancestor);
        GdkRGBA color;
        if (ancestor >= 0 && paint_color(i, ex_color(ancestor), &color))
            gdk_cairo_set_source_rgba(cr, &color);
    }
    return layout;
}

// The sceneGeometry resource emits only closed M/L polygons.
static void flow_outline(cairo_t *cr, int i, double width, double height) {
    const char *path = property(i, "clip-path");
    if (!g_str_has_prefix(path, "path('M")) {
        rounded(cr, width, height, number(property(i, "border-radius"), 0));
        return;
    }
    path += 6;
    while (*path == 'M' || *path == 'L') {
        char *end;
        double x = g_ascii_strtod(path + 1, &end);
        double y = g_ascii_strtod(end, &end);
        if (*path == 'M') cairo_move_to(cr, x, y);
        else cairo_line_to(cr, x, y);
        while (*end == ' ') ++end;
        path = end;
    }
    cairo_close_path(cr);
}

static gboolean flow_move(GtkWidget *w, GdkEventMotion *event, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data);
    if (page.contact != i || !(event->state & GDK_BUTTON1_MASK)) return FALSE;
    double dx = event->x_root - page.x, dy = event->y_root - page.y;
    if (!page.dragging && hypot(dx, dy) < 4) return TRUE;
    page.dragging = true;
    page.x = event->x_root;
    page.y = event->y_root;
    if (ex_pointer(i, EX_PAN, dx, dy)) refresh();
    return TRUE;
}

#ifdef EX_REFLOW_HOST
#include "gtk-reflow.h"
#else
typedef struct {
    int node, x, y, width;
    GtkWidget *widget;
    char *geometry;
} FlowChild;

static void free_flow_child(gpointer data) {
    FlowChild *child = data;
    g_free(child->geometry);
    g_free(child);
}

// NULL cr measures auto-height text. Use the same advances for painting.
// The line from Pango contains a byte count, including trailing spaces.
static int paragraph(FlowChild *child, cairo_t *cr) {
    int i = child->node, width = child->width, limit = ex_height(i);
    PangoLayout *layout = flow_layout(child->widget, cr, i);
    const char *text = ex_text(i);
    double y = 0, advance = flow_size(i) * number(property(i, "line-height"), 1.2);
    while (*text && y < (limit ? limit : 32768) && advance >= 1) {
        int n = ex_flow_line(i, child->x, child->y + y, width, advance);
        const char *end = text + strcspn(text, "\n");
        for (int j = 0; j < (n < 0 ? 1 : n) && text < end; ++j) {
            double left = n < 0 ? 0 : ex_flow_left(j);
            double right = n < 0 ? width : ex_flow_right(j);
            if (right - left < 1) continue;
            bool full = left == 0 && right == width;
            pango_layout_set_width(layout, (right - left) * PANGO_SCALE);
            pango_layout_set_wrap(layout, full ? PANGO_WRAP_WORD_CHAR : PANGO_WRAP_WORD);
            pango_layout_set_text(layout, text, end - text);
            PangoLayoutLine *line = pango_layout_get_line_readonly(layout, 0);
            PangoRectangle logical;
            pango_layout_line_get_extents(line, NULL, &logical);
            if (!full && logical.width > (right - left) * PANGO_SCALE) continue;
            if (cr) {
                double baseline = y + advance / 2 - (logical.height * .5 + logical.y) / PANGO_SCALE;
                cairo_move_to(cr, left, baseline);
                pango_cairo_show_layout_line(cr, line);
            }
            text += line->length;
            while (*text == ' ') ++text;
        }
        if (*text == '\n') ++text;
        y += advance;
    }
    g_object_unref(layout);
    return ceil(y);
}

static void flow_inset(GtkWidget *w, cairo_t *cr, int i, double width, double height) {
    PangoLayout *layout = flow_layout(w, cr, i);
    int padding = ex_padding_x(ex_parent(i));
    if (!strcmp(property(i, "text-align"), "center")) {
        pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);
        pango_layout_set_width(layout, MAX(1, width - padding * 2) * PANGO_SCALE);
    }
    pango_layout_set_text(layout, ex_text(i), -1);
    double line = flow_size(i) * number(property(i, "line-height"), 1.2);
    double y = (height - line * pango_layout_get_line_count(layout)) / 2;
    PangoLayoutIter *iter = pango_layout_get_iter(layout);
    do {
        PangoRectangle logical;
        PangoLayoutLine *part = pango_layout_iter_get_line_readonly(iter);
        pango_layout_iter_get_line_extents(iter, NULL, &logical);
        double baseline = pango_layout_iter_get_baseline(iter) - logical.y - logical.height * .5;
        cairo_move_to(cr, padding + (double)logical.x / PANGO_SCALE, y + line / 2 + baseline / PANGO_SCALE);
        pango_cairo_show_layout_line(cr, part);
        y += line;
    } while (pango_layout_iter_next_line(iter));
    pango_layout_iter_free(iter);
    g_object_unref(layout);
}

static gboolean draw_flow_child(GtkWidget *w, cairo_t *cr, gpointer data) {
    FlowChild *child = data;
    int i = child->node;
    if (ex_kind(i) == EX_TEXT) {
        paragraph(child, cr);
        return FALSE;
    }
    double width = number(property(i, "width"), ex_width(i));
    double height = number(property(i, "height"), ex_height(i));
    cairo_translate(cr, number(property(i, "left"), 0) - child->x,
                    number(property(i, "top"), 0) - child->y);
    flow_outline(cr, i, width, height);
    GdkRGBA color;
    if (paint_color(i, property(i, "background-color"), &color)) {
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_fill_preserve(cr);
    }
    double border = number(property(i, "border-width"), 0);
    if (border && paint_color(i, property(i, "border-color"), &color)) {
        cairo_clip_preserve(cr);
        cairo_set_line_width(cr, 2 * border);
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_stroke(cr);
    }
    cairo_new_path(cr);
    if (ex_parent(i + 1) == i && ex_kind(i + 1) == EX_TEXT)
        flow_inset(w, cr, i + 1, width, height);
    return FALSE;
}

static gboolean flow_contact(GtkWidget *w, GdkEventButton *event, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (event->button != GDK_BUTTON_PRIMARY || !ex_visible(i)) return FALSE;
    if (event->type == GDK_BUTTON_RELEASE) {
        page.contact = -1;
        return TRUE;
    }
    double dx = event->x - gtk_widget_get_allocated_width(w) / 2.;
    double dy = event->y - gtk_widget_get_allocated_height(w) / 2.;
    if (hypot(dx, dy) > ex_width(i) / 2.) return FALSE;
    page.contact = i;
    page.dragging = false;
    page.x = event->x_root;
    page.y = event->y_root;
    return TRUE;
}

static GtkWidget *flow_widget(int box) {
    GtkWidget *w = gtk_layout_new(NULL, NULL);
    for (int i = box + 1; i < ex_count() && ex_parent(i) >= box; ++i) {
        if (ex_parent(i) != box) continue;
        GtkWidget *item = gtk_drawing_area_new();
        FlowChild *child = g_new0(FlowChild, 1);
        child->node = i;
        child->widget = item;
        if (ex_event_mask(i) & EX_PAN) {
            gtk_widget_add_events(item, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK);
            g_signal_connect(item, "button-press-event", G_CALLBACK(flow_contact), GINT_TO_POINTER(i));
            g_signal_connect(item, "button-release-event", G_CALLBACK(flow_contact), GINT_TO_POINTER(i));
            g_signal_connect(item, "motion-notify-event", G_CALLBACK(flow_move), GINT_TO_POINTER(i));
        } else gtk_widget_set_has_window(item, FALSE);
        g_object_set_data_full(G_OBJECT(item), "flow", child, free_flow_child);
        g_signal_connect(item, "draw", G_CALLBACK(draw_flow_child), child);
        gtk_layout_put(GTK_LAYOUT(w), item, 0, 0);
    }
    return w;
}

static void layout_flow(GtkWidget *w, int box, bool tick) {
    bool changed = !tick;
    int bottom = 0;
    GList *items = gtk_container_get_children(GTK_CONTAINER(w));
    for (GList *p = items; p; p = p->next) {
        GtkWidget *item = p->data;
        FlowChild *child = g_object_get_data(G_OBJECT(item), "flow");
        int i = child->node;
        bool text = ex_kind(i) == EX_TEXT;
        if (!tick) gtk_widget_set_visible(item, ex_visible(i));
        if (!ex_visible(i) || (tick && text)) continue;
        if (!text) {
            char *geometry = g_strjoin("/", property(i, "left"), property(i, "top"),
                                      property(i, "clip-path"), NULL);
            if (tick && !g_strcmp0(geometry, child->geometry)) {
                g_free(geometry);
                continue;
            }
            g_free(child->geometry);
            child->geometry = geometry;
            changed = true;
        }
        set_id(item, ex_id(i));
        AtkObject *accessible = gtk_widget_get_accessible(item);
        if (!tick) {
            atk_object_set_role(accessible, text ? ATK_ROLE_PARAGRAPH : ATK_ROLE_IMAGE);
            const char *name = text ? ex_text(i) : ex_parent(i + 1) == i ? ex_text(i + 1) : ex_id(i);
            atk_object_set_name(accessible, name);
        }
        double x = number(property(i, "left"), 0);
        double y = number(property(i, "top"), bottom + ex_margin_top(i));
        child->x = floor(x);
        child->y = floor(y);
        child->width = ceil(x + number(property(i, "width"), ex_width(i) ? ex_width(i) : ex_width(box))) - child->x;
        int height = ceil(y + number(property(i, "height"), ex_height(i))) - child->y;
        if (!height && text) height = paragraph(child, NULL);
        if (!ex_absolute(i)) bottom = child->y + height;
        gtk_layout_move(GTK_LAYOUT(w), item, child->x, child->y);
        gtk_widget_set_size_request(item, child->width, height);
    }
    if (changed)
        for (GList *p = items; p; p = p->next) gtk_widget_queue_draw(p->data);
    g_list_free(items);
    if (tick) return;
    int height = ex_height(box) ? ex_height(box) : bottom;
    gtk_layout_set_size(GTK_LAYOUT(w), ex_width(box), height);
    gtk_widget_set_size_request(w, ex_width(box), height);
}

static void flow_tick(void) {
    for (int i = 0; i < ex_count(); ++i)
        if (widgets[i] && GTK_IS_LAYOUT(widgets[i]) && ex_visible(i))
            layout_flow(widgets[i], i, true);
}

static void flow_update(GtkWidget *w, int i) {
    if (page.contact >= 0 && !ex_visible(page.contact)) page.contact = -1;
    if (!ex_visible(i)) return;
    if (GTK_IS_LAYOUT(w)) layout_flow(w, i, false);
    else if (ex_width(i)) gtk_widget_set_size_request(w, ex_width(i), -1);
    if (GTK_IS_LABEL(w)) {
        int parent = ex_parent(i);
        if (ex_kind(parent) == EX_COLUMN && ex_width(ex_parent(parent)))
            gtk_label_set_max_width_chars(GTK_LABEL(w), 1);
        PangoAttrList *attrs = flow_style(i);
        gtk_label_set_attributes(GTK_LABEL(w), attrs);
        pango_attr_list_unref(attrs);
    }
    if (!i) {
        gtk_widget_set_vexpand(w, TRUE);
        gtk_widget_set_valign(w, GTK_ALIGN_FILL);
    }
}

#endif

static gboolean resize_flow(gpointer data) {
    (void)data;
    page.resize = 0;
    if (ex_viewport(page.width, page.height, 0, EX_FINE)) refresh();
    return G_SOURCE_REMOVE;
}

static void flow_viewport(GtkWidget *window, GtkAllocation *size, gpointer data) {
    (void)window;
    (void)data;
    if (size->width == page.width && size->height == page.height) return;
    page.width = size->width;
    page.height = size->height;
    if (!page.resize) page.resize = g_timeout_add(0, resize_flow, NULL);
}

static void start_flow(GtkWidget *window) {
    page.origin = g_get_monotonic_time();
    page.contact = -1;
    page.width = 960;
    page.height = 900;
    gtk_window_set_default_size(GTK_WINDOW(window), page.width, page.height);
    ex_viewport(page.width, page.height, 0, EX_FINE);
    g_signal_connect(window, "size-allocate", G_CALLBACK(flow_viewport), NULL);
}
