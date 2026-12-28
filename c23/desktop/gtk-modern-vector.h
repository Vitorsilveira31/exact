// Emit local SVG geometry and colors without source URLs or stylesheets.
static void vector_attr(GString *s, int i, const char *key) {
    const char *raw = property(i, key);
    if (!*raw) return;
    if (!strcmp(key, "fill") || !strcmp(key, "stroke")) {
        int source = i;
        if (!strcmp(raw, "currentColor")) {
            while (source >= 0 && !*ex_color(source)) source = ex_parent(source);
            if (source >= 0) raw = ex_color(source);
        }
        GdkRGBA color;
        if (source < 0) {
            int owner = i;
            while (owner >= 0 && !widgets[owner]) owner = ex_parent(owner);
            if (owner < 0) return;
            GtkStyleContext *context = gtk_widget_get_style_context(widgets[owner]);
            gtk_style_context_get_color(context, gtk_style_context_get_state(context), &color);
        }
        if (source < 0 || paint_color(source, raw, &color)) {
            char *value = gdk_rgba_to_string(&color);
            g_string_append_printf(s, " %s=\"%s\"", key, value);
            g_free(value);
        } else g_string_append_printf(s, " %s=\"none\"", key);
    } else {
        char *value = g_markup_escape_text(raw, -1);
        g_string_append_printf(s, " %s=\"%s\"", key, value);
        g_free(value);
    }
}

static void modern_vector(GtkWidget *w, int i) {
    int scale = gtk_widget_get_scale_factor(w);
    int width = ex_width(i), height = ex_height(i);
#ifdef EX_FIELDBOOK_HOST
    // A standalone vector on the button's own face uses its full bounds.
    // Icons next to a caption remain at their authored inline size.
    int host = ex_parent(i);
    if (host >= 0 && ex_rich_button(host) && ex_width(host) && ex_height(host) &&
        !strcmp(property(host, "appearance"), "none")) {
        int children = 0;
        for (int j = host + 1; j < ex_count() && ex_parent(j) >= host; ++j)
            if (ex_parent(j) == host && ex_visible(j)) ++children;
        if (children == 1) {
            width = ex_width(host);
            height = ex_height(host);
        }
    }
#endif
    GString *s = g_string_new("<svg xmlns=\"http://www.w3.org/2000/svg\"");
    g_string_append_printf(s, " width=\"%d\" height=\"%d\"", width * scale, height * scale);
    const char *attrs[] = {"viewBox", "fill", "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin"};
    for (size_t k = 0; k < G_N_ELEMENTS(attrs); ++k) vector_attr(s, i, attrs[k]);
    g_string_append_c(s, '>');
    for (int j = i + 1; j < ex_count() && ex_parent(j) == i; ++j) {
        if (!ex_visible(j)) continue;
        if (!strcmp(ex_tag(j), "path")) {
            g_string_append(s, "<path");
            vector_attr(s, j, "d");
        } else if (!strcmp(ex_tag(j), "circle")) {
            g_string_append(s, "<circle");
            vector_attr(s, j, "cx");
            vector_attr(s, j, "cy");
            vector_attr(s, j, "r");
        } else if (!strcmp(ex_tag(j), "rect")) {
            g_string_append(s, "<rect");
            const char *bounds[] = {"x", "y", "width", "height", "rx", "ry"};
            for (size_t k = 0; k < G_N_ELEMENTS(bounds); ++k) vector_attr(s, j, bounds[k]);
        } else continue;
        // Each shape can override the inherited stroke and fill.
        for (size_t k = 1; k < G_N_ELEMENTS(attrs); ++k) vector_attr(s, j, attrs[k]);
        g_string_append(s, "/>");
    }
    g_string_append(s, "</svg>");
    if (!g_strcmp0(g_object_get_data(G_OBJECT(w), "source"), s->str)) {
        g_string_free(s, TRUE);
        return;
    }
#ifdef EX_SVG_ASSET_HOST
    // Preserve subpixel alpha at high density without a pixbuf round trip.
    if (scale > 1 && *property(i, "viewBox")) {
        cairo_rectangle_t area = {0, 0, width, height};
        cairo_surface_t *recording = record_svg((const unsigned char *)s->str, s->len, area);
        if (recording) {
            cairo_surface_t *layer = raster_svg(recording, width, height, scale);
            cairo_surface_destroy(recording);
            if (layer) {
                gtk_image_set_from_surface(GTK_IMAGE(w), layer);
                cairo_surface_destroy(layer);
                g_object_set_data_full(G_OBJECT(w), "source", g_string_free(s, FALSE), g_free);
                return;
            }
        }
    }
#endif
    GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type("svg", NULL);
    if (loader) {
        bool written = gdk_pixbuf_loader_write(loader, (guint8 *)s->str, s->len, NULL);
        if (gdk_pixbuf_loader_close(loader, NULL) && written) {
            GdkPixbuf *pixbuf = gdk_pixbuf_loader_get_pixbuf(loader);
            cairo_surface_t *surface = gdk_cairo_surface_create_from_pixbuf(pixbuf, scale, NULL);
            gtk_image_set_from_surface(GTK_IMAGE(w), surface);
            cairo_surface_destroy(surface);
        }
        g_object_unref(loader);
    }
    g_object_set_data_full(G_OBJECT(w), "source", g_string_free(s, FALSE), g_free);
}
