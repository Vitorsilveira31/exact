// SVG Gallery. Every outer SVG is a separate document so that gradients
// with the same id in different component instances stay local. Only
// symbols from the same mounted page may cross between documents.
typedef struct {
    int root;
    char *source;
    GdkPixbuf *pixels;
} Drawing;

static int branch_end(int i) {
    int j = i + 1;
    while (j < ex_count() && ex_parent(j) >= i) ++j;
    return j;
}

static bool drawing_node(int i) {
    if (ex_svg(i)) return !strcmp(ex_tag(i), "svg");
    if (!strcmp(ex_tag(i), "view") && *property(i, "clip-path")) return true;
    if (ex_kind(i) == EX_ROW && ex_width(i) && ex_height(i) && motion_node(i + 1))
        for (int j = i + 1; j < ex_count() && ex_parent(j) == i; j = branch_end(j))
            if (*property(j, "filter") && !*property(j, "transition")) return true;
    return false;
}

static int drawing_height(int i) {
    if (ex_height(i)) return ex_height(i);
    double x, y, w, h;
    if (sscanf(property(i, "viewBox"), "%lf %lf %lf %lf", &x, &y, &w, &h) == 4 &&
        w > 0 && h > 0 && ex_width(i)) return CLAMP(round(h * ex_width(i) / w), 1, 4096);
    return 0;
}

static bool xml_name(const char *s) {
    if (!g_ascii_isalpha(*s)) return false;
    for (++s; *s; ++s)
        if (!g_ascii_isalnum(*s) && *s != '-') return false;
    return true;
}

static void attribute(GString *s, const char *key, const char *value) {
    if (!*value || !xml_name(key)) return;
    if (!strcmp(key, "href")) {
        if (value[0] != '#') return;
        key = "xlink:href";
    }
    // Contract paint servers are local fragment references.
    for (const char *p = value; (p = strstr(p, "url(")); p += 5)
        if (p[4] != '#') return;
    char *escaped = g_markup_escape_text(value, -1);
    g_string_append_printf(s, " %s=\"%s\"", key, escaped);
    g_free(escaped);
}

static char *decimal(double n) {
    char buf[G_ASCII_DTOSTR_BUF_SIZE];
    return g_strdup(g_ascii_dtostr(buf, sizeof buf, n));
}

// The gallery pauses its animations at a negative delay. Resolve their
// authored properties once, before handing the tree to the SVG loader.
static bool paused_color(int i, const char *key, GdkRGBA *out) {
    if (!*property(i, "animation")) return false;
    Animation a = animation(property(i, "animation"));
    if (!a.paused) return false;
    Tween v = tween(&a, key, 0);
    GdkRGBA from, to;
    if (!v.from || !paint_color(i, v.from, &from) || !paint_color(i, v.to, &to)) return false;
    *out = mix_color(from, to, v.fraction);
    return true;
}

static void override_frames(GHashTable *attrs, int i, const Animation *a) {
    for (int j = 0; j < ex_frame_count(); ++j) {
        if (strcmp(a->name, ex_frame_name(j)) || ex_frame_percent(j) != 0) continue;
        const char *key = ex_frame_key(j);
        Tween v = tween(a, key, 0);
        if (!v.from) continue;
        GdkRGBA from, to;
        if (paint_color(i, v.from, &from) && paint_color(i, v.to, &to)) {
            GdkRGBA color = mix_color(from, to, v.fraction);
            g_hash_table_replace(attrs, (gpointer)key, gdk_rgba_to_string(&color));
        } else if (g_ascii_isdigit(*v.from) || *v.from == '-') {
            g_hash_table_replace(attrs, (gpointer)key, decimal(animated_number(a, key, 0, 0)));
        }
    }
}

static const char *lookup(GHashTable *attrs, const char *key) {
    const char *value = g_hash_table_lookup(attrs, key);
    return value ? value : "";
}

// SVG 1.1 transform lists use no CSS units. Compose the individual
// translate, rotate and scale around the authored fill-box origin.
static void individual_transform(GHashTable *attrs) {
    const char *rotate = lookup(attrs, "rotate"), *scale = lookup(attrs, "scale");
    const char *translate = lookup(attrs, "translate");
    if (!*rotate && !*scale && !*translate) return;
    double x = number(lookup(attrs, "x"), 0), y = number(lookup(attrs, "y"), 0);
    if (!strcmp(lookup(attrs, "transform-origin"), "center")) {
        x += number(lookup(attrs, "width"), 0) / 2;
        y += number(lookup(attrs, "height"), 0) / 2;
    }
    const char *second = strchr(translate, ' ');
    cairo_matrix_t matrix;
    cairo_matrix_init_translate(&matrix, x + number(translate, 0), y + (second ? number(second, 0) : 0));
    cairo_matrix_rotate(&matrix, number(rotate, 0) * G_PI / 180.);
    double factor = number(scale, 1);
    cairo_matrix_scale(&matrix, factor, factor);
    const char *transform = lookup(attrs, "transform");
    if (g_str_has_prefix(transform, "rotate("))
        cairo_matrix_rotate(&matrix, number(transform + 7, 0) * G_PI / 180.);
    cairo_matrix_translate(&matrix, -x, -y);
    double values[] = {matrix.xx, matrix.yx, matrix.xy, matrix.yy, matrix.x0, matrix.y0};
    GString *value = g_string_new("matrix(");
    for (int j = 0; j < 6; ++j) {
        char *n = decimal(values[j]);
        if (j) g_string_append_c(value, ' ');
        g_string_append(value, n);
        g_free(n);
    }
    g_string_append_c(value, ')');
    g_hash_table_replace(attrs, "transform", g_string_free(value, FALSE));
    const char *keys[] = {"translate", "rotate", "scale", "transform-origin", "transform-box"};
    for (size_t j = 0; j < G_N_ELEMENTS(keys); ++j) g_hash_table_remove(attrs, keys[j]);
}

static void svg_attributes(GString *s, int i, bool oval) {
    GHashTable *attrs = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, g_free);
    for (int j = 0; j < ex_style_count(i); ++j) {
        const char *key = ex_style_key(i, j);
        if (!strcmp(key, "animation") || !strcmp(key, "flex-shrink") || !strcmp(key, "background-color")) continue;
        g_hash_table_replace(attrs, (gpointer)key, g_strdup(ex_style_value(i, j)));
    }
    if (*ex_dom_id(i)) g_hash_table_replace(attrs, "id", g_strdup(ex_dom_id(i)));
    if (*ex_color(i)) g_hash_table_replace(attrs, "color", g_strdup(ex_color(i)));
    if (ex_font_size(i)) g_hash_table_replace(attrs, "font-size", decimal(ex_font_size(i)));
    if (*property(i, "animation")) {
        char **rules = g_strsplit(property(i, "animation"), ", ", -1);
        for (char **rule = rules; *rule; ++rule) {
            Animation a = animation(*rule);
            if (a.paused) override_frames(attrs, i, &a);
        }
        g_strfreev(rules);
    }
    individual_transform(attrs);
    if (*property(i, "marker")) {
        const char *keys[] = {"marker-start", "marker-mid", "marker-end"};
        for (size_t j = 0; j < G_N_ELEMENTS(keys); ++j)
            g_hash_table_replace(attrs, (gpointer)keys[j], g_strdup(property(i, "marker")));
        g_hash_table_remove(attrs, "marker");
    }
    if (*property(i, "clip-path") && *property(i, "transform")) g_hash_table_remove(attrs, "transform");
    if (oval) {
        // Resolve the normalized circular clip in the rectangle's own
        // coordinates. This also works on rotated bounding boxes.
        g_hash_table_remove(attrs, "clip-path");
        g_hash_table_replace(attrs, "rx", decimal(number(property(i, "width"), 0) / 2));
        g_hash_table_replace(attrs, "ry", decimal(number(property(i, "height"), 0) / 2));
    }
    if (*property(i, "filter") && !g_str_has_prefix(property(i, "filter"), "url("))
        g_hash_table_replace(attrs, "color-interpolation-filters", g_strdup("sRGB"));
    if (!strcmp(property(i, "isolation"), "isolate"))
        g_hash_table_replace(attrs, "style", g_strdup("isolation:isolate"));
    if (*property(i, "mix-blend-mode"))
        g_hash_table_replace(attrs, "style", g_strdup_printf("mix-blend-mode:%s", property(i, "mix-blend-mode")));
    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, attrs);
    while (g_hash_table_iter_next(&iter, &key, &value)) attribute(s, key, value);
    g_hash_table_unref(attrs);
}

static void svg_element(GString *s, int i, bool root) {
    const char *tag = ex_tag(i);
    if (!ex_visible(i) || !xml_name(tag) || !strcmp(tag, "foreignObject")) return;
    // Keep the clip in its object's local space, including secondary
    // clips that intersect the union of the clip path's own children.
    const char *clip = property(i, "clip-path");
    const char *nested = "";
    bool oval = false;
    if (*clip && strcmp(tag, "clipPath")) {
        int outer = i;
        while (ex_svg(ex_parent(outer))) outer = ex_parent(outer);
        char name[128];
        if (sscanf(clip, "url(#%127[^)])", name) == 1)
            for (int j = outer + 1; j < branch_end(outer); ++j)
                if (!strcmp(ex_tag(j), "clipPath") && !strcmp(ex_dom_id(j), name)) {
                    nested = property(j, "clip-path");
                    int child = j + 1;
                    oval = !strcmp(tag, "rect") && !strcmp(property(j, "clipPathUnits"), "objectBoundingBox") &&
                           branch_end(j) == child + 1 && !strcmp(ex_tag(child), "circle") &&
                           number(property(child, "cx"), 0) == .5 && number(property(child, "cy"), 0) == .5 &&
                           number(property(child, "r"), 0) == .5;
                    break;
                }
    }
    bool wrapper = *nested || (*clip && *property(i, "transform"));
    if (wrapper) {
        g_string_append(s, "<g");
        attribute(s, "transform", property(i, "transform"));
        attribute(s, "clip-path", nested);
        g_string_append_c(s, '>');
    }
    if (!root) g_string_append_printf(s, "<%s", tag);
    else if (!*property(i, "font-family")) attribute(s, "font-family", "sans-serif");
    svg_attributes(s, i, oval);
    g_string_append_c(s, '>');
    if (!strcmp(tag, "text") || !strcmp(tag, "tspan")) {
        char *text = g_markup_escape_text(ex_text(i), -1);
        g_string_append(s, text);
        g_free(text);
    }
    if (root) {
        int end = branch_end(i);
        for (int j = 0; j < ex_count(); ++j) {
            if ((j >= i && j < end) || !ex_visible(j) || strcmp(ex_tag(j), "symbol")) continue;
            g_string_append(s, "<defs>");
            svg_element(s, j, false);
            g_string_append(s, "</defs>");
        }
    }
    for (int j = i + 1; j < ex_count() && ex_parent(j) == i; j = branch_end(j))
        svg_element(s, j, false);
    g_string_append_printf(s, "</%s>", tag);
    if (wrapper) g_string_append(s, "</g>");
}

static void rect_element(GString *s, int i, int x, int y, int width, int height) {
    int border = pixels(property(i, "border-width"));
    int radius = pixels(property(i, "border-radius"));
    g_string_append_printf(s, "<rect width=\"%d\" height=\"%d\" rx=\"%d\"", width - border, height - border, radius);
    char *left = decimal(x + border / 2.), *top = decimal(y + border / 2.);
    attribute(s, "x", left);
    attribute(s, "y", top);
    g_free(left);
    g_free(top);
    attribute(s, "fill", property(i, "background-color"));
    if (border) {
        attribute(s, "stroke", property(i, "border-color"));
        attribute(s, "stroke-width", property(i, "border-width"));
    }
    g_string_append(s, "/>");
}

static void filtered_row(GString *s, int row, int width, int height) {
    int first = row + 1, n = 0;
    for (int j = first; j < ex_count() && ex_parent(j) == row; j = branch_end(j)) ++n;
    int cw = ex_width(first), ch = ex_height(first), gap = ex_gap(row);
    int cols = CLAMP((width + gap) / MAX(cw + gap, 1), 1, n);
    int rows = (n + cols - 1) / cols;
    int left = pixels(property(row, "padding-left"));
    if (!strcmp(property(row, "justify-content"), "center"))
        left = (width - cols * (cw + gap) + gap) / 2;
    int top = (height - rows * (ch + gap) + gap) / 2;
    int k = 0;
    for (int j = first; j < ex_count() && ex_parent(j) == row; j = branch_end(j), ++k) {
        int x = left + (k % cols) * (cw + gap), y = top + (k / cols) * (ch + gap);
        g_string_append(s, "<g color-interpolation-filters=\"sRGB\"");
        attribute(s, "filter", property(j, "filter"));
        g_string_append(s, ">");
        if (!strcmp(ex_tag(j), "image")) {
            int size = ex_asset_size(j);
            if (size > 0) {
                char *bytes = g_base64_encode(ex_asset_data(j), size);
                g_string_append_printf(s, "<image x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" "
                                       "xlink:href=\"data:image/png;base64,%s\"/>", x, y, cw, ch, bytes);
                g_free(bytes);
            }
        } else {
            rect_element(s, j, x, y, cw, ch);
            for (int c = j + 1; c < ex_count() && ex_parent(c) == j; c = branch_end(c))
                rect_element(s, c, x + pixels(property(c, "margin-left")), y + ex_margin_top(c),
                             ex_width(c), ex_height(c));
        }
        g_string_append(s, "</g>");
    }
}

// Clip the complete view subtree to the CSS basic shape. Percentages
// refer to the untransformed box. A circle uses the normalized diagonal.
static void clipped_view(cairo_t *cr, int i, double w, double h) {
    double x, y, rx, ry;
    const char *shape = property(i, "clip-path");
    if (sscanf(shape, "circle(%lf%% at %lf%% %lf%%)", &rx, &x, &y) == 3)
        cairo_arc(cr, x*w/100, y*h/100, rx * hypot(w, h) / (100 * G_SQRT2), 0, 2*G_PI);
    else if (sscanf(shape, "ellipse(%lf%% %lf%% at %lf%% %lf%%)", &rx, &ry, &x, &y) == 4 && rx > 0 && ry > 0) {
        cairo_save(cr);
        cairo_translate(cr, x*w/100, y*h/100);
        cairo_scale(cr, rx*w/100, ry*h/100);
        cairo_arc(cr, 0, 0, 1, 0, 2*G_PI);
        cairo_restore(cr);
    } else if (g_str_has_prefix(shape, "polygon(")) {
        const char *p = shape + 8;
        while (sscanf(p, "%lf%% %lf%%", &x, &y) == 2) {
            cairo_line_to(cr, x*w/100, y*h/100);
            const char *comma = strchr(p, ',');
            if (!comma) break;
            p = comma + 1;
        }
        cairo_close_path(cr);
    } else {
        double r2, r3;
        if (sscanf(shape, "inset(%lf%% %lf%% round %lf%% %lfpx / %lfpx %lf%%)",
                   &y, &x, &rx, &r2, &ry, &r3) == 6) {
            double left = x*w/100, top = y*h/100, right = w-left, bottom = h-top;
            rx *= (right-left)/100;
            r3 *= (bottom-top)/100;
            double corners[][4] = {{right-r2,top+r3,r2,r3}, {right-rx,bottom-ry,rx,ry},
                                     {left+r2,bottom-r3,r2,r3}, {left+rx,top+ry,rx,ry}};
            for (int k = 0; k < 4; ++k) {
                double *c = corners[k];
                if (c[2] <= 0 || c[3] <= 0) continue;
                cairo_save(cr);
                cairo_translate(cr, c[0], c[1]);
                cairo_scale(cr, c[2], c[3]);
                cairo_arc(cr, 0, 0, 1, (k-1) * G_PI_2, k * G_PI_2);
                cairo_restore(cr);
            }
            cairo_close_path(cr);
        }
    }
    cairo_clip(cr);
    GdkRGBA ink;
    if (paint_color(i, property(i, "background-color"), &ink)) {
        gdk_cairo_set_source_rgba(cr, &ink);
        cairo_paint(cr);
    }
    for (int j = i + 1; j < ex_count() && ex_parent(j) == i; j = branch_end(j)) {
        if (!paint_color(j, property(j, "background-color"), &ink)) continue;
        gdk_cairo_set_source_rgba(cr, &ink);
        cairo_rectangle(cr, 0, 0, ex_full_width(j) ? w : ex_width(j), ex_height(j));
        cairo_fill(cr);
    }
}

static void free_drawing(gpointer data) {
    Drawing *d = data;
    g_free(d->source);
    g_clear_object(&d->pixels);
    g_free(d);
}

static void update_drawing(GtkWidget *w) {
    Drawing *d = g_object_get_data(G_OBJECT(w), "drawing");
    int i = d->root;
    if (!ex_visible(i)) {
        g_clear_object(&d->pixels);
        g_clear_pointer(&d->source, g_free);
        return;
    }
    gtk_widget_queue_draw(w);
    if (!strcmp(ex_tag(i), "view")) return;
    int width = ex_width(i), height = drawing_height(i);
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) return;
    GString *s = g_string_new("<svg xmlns=\"http://www.w3.org/2000/svg\" "
                              "xmlns:xlink=\"http://www.w3.org/1999/xlink\"");
    g_string_append_printf(s, " width=\"%d\" height=\"%d\"", width, height);
    if (ex_svg(i))
        svg_element(s, i, true);
    else {
        g_string_append(s, ">");
        filtered_row(s, i, width, height);
        g_string_append(s, "</svg>");
    }
    if (!g_strcmp0(s->str, d->source)) {
        g_string_free(s, TRUE);
        return;
    }
    g_clear_object(&d->pixels);
    g_free(d->source);
    d->source = g_string_free(s, FALSE);
    GError *error = NULL;
    GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type("svg", &error);
    if (loader) {
        gdk_pixbuf_loader_set_size(loader, width, height);
        bool written = gdk_pixbuf_loader_write(loader, (guchar *)d->source, strlen(d->source), &error);
        if (gdk_pixbuf_loader_close(loader, written ? &error : NULL) && written) {
            GdkPixbuf *image = gdk_pixbuf_loader_get_pixbuf(loader);
            if (image) d->pixels = g_object_ref(image);
        }
        g_object_unref(loader);
    }
    if (error) {
        g_printerr("SVG %s: %s\n", ex_id(i), error->message);
        g_error_free(error);
    }
}

static gboolean draw_document(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)w;
    Drawing *d = data;
    int i = d->root;
    if (!strcmp(ex_tag(i), "view")) {
        clipped_view(cr, i, ex_width(i), ex_height(i));
        return TRUE;
    }
    GdkRGBA ground;
    if (paint_color(i, property(i, "background-color"), &ground)) {
        gdk_cairo_set_source_rgba(cr, &ground);
        cairo_paint(cr);
    }
    if (d->pixels) {
        gdk_cairo_set_source_pixbuf(cr, d->pixels, 0, 0);
        cairo_paint(cr);
    }
    return TRUE;
}

// Stage Six tests painted geometry in reverse order. The pointer can
// fall through a transparent veil or bubble from a bar to its group.
static gboolean drawing_press(GtkWidget *w, GdkEventButton *event, gpointer data) {
    if (event->button != 1) return FALSE;
    Drawing *d = data;
    int root = d->root;
    double x = event->x, y = event->y;
    double left, top, width = 0, height = 0;
    if (sscanf(property(root, "viewBox"), "%lf %lf %lf %lf", &left, &top, &width, &height) == 4) {
        x = left + x * width / gtk_widget_get_allocated_width(w);
        y = top + y * height / gtk_widget_get_allocated_height(w);
    }
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1);
    cairo_t *cr = cairo_create(surface);
    int action = -1;
    for (int j = branch_end(root) - 1; j > root; --j) {
        if (!ex_visible(j) || !strcmp(property(j, "pointer-events"), "none")) continue;
        cairo_new_path(cr);
        if (!strcmp(ex_tag(j), "circle")) {
            painted_path(cr, j, width, height);
        } else if (!strcmp(ex_tag(j), "rect")) {
            cairo_rectangle(cr, number(property(j, "x"), 0), number(property(j, "y"), 0),
                             number(property(j, "width"), 0), number(property(j, "height"), 0));
        } else if (!strcmp(ex_tag(j), "polyline"))
            polyline(cr, property(j, "points"));
        else continue;
        cairo_set_line_width(cr, number(property(j, "stroke-width"), 1));
        bool fill = strcmp(property(j, "fill"), "none") && cairo_in_fill(cr, x, y);
        bool stroke = *property(j, "stroke") && strcmp(property(j, "stroke"), "none") && cairo_in_stroke(cr, x, y);
        if (!fill && !stroke) continue;
        for (int at = j; at >= root; at = ex_parent(at))
            if (ex_pressable(at)) {
                action = at;
                break;
            }
        break;
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    if (action < 0 || !ex_press(action)) return FALSE;
    refresh();
    return TRUE;
}

static GtkWidget *drawing_widget(int i) {
    Drawing *d = g_new0(Drawing, 1);
    d->root = i;
    GtkWidget *w = gtk_drawing_area_new();
    gtk_widget_set_valign(w, GTK_ALIGN_START);
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    g_object_set_data_full(G_OBJECT(w), "drawing", d, free_drawing);
    g_signal_connect_after(w, "draw", G_CALLBACK(draw_document), d);
    if (ex_svg(i)) {
        gtk_widget_add_events(w, GDK_BUTTON_PRESS_MASK);
        g_signal_connect(w, "button-press-event", G_CALLBACK(drawing_press), d);
    }
    return w;
}
