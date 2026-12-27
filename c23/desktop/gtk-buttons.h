// GTK 4 uses fractional advances and light hinting for text and captions.
static void label_metrics(GtkWidget *w) {
    cairo_font_options_t *options = cairo_font_options_create();
    cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_SLIGHT);
    gtk_widget_set_font_options(w, options);
    cairo_font_options_destroy(options);
    pango_context_set_round_glyph_positions(gtk_widget_get_pango_context(w), FALSE);
}

#ifdef EX_MODERN_HOST
static void button_outline(cairo_t *cr, double width, double height) {
    double r = MIN(5., MIN(width, height) * .5);
    cairo_new_sub_path(cr);
    cairo_arc(cr, width - r, r, r, -G_PI_2, 0);
    cairo_arc(cr, width - r, height - r, r, 0, G_PI_2);
    cairo_arc(cr, r, height - r, r, G_PI_2, G_PI);
    cairo_arc(cr, r, r, r, G_PI, 3 * G_PI_2);
    cairo_close_path(cr);
}

// GTK 4 paints the button shadow only outside the rounded face. GTK 3
// antialiases the same contour twice when styling both layers with CSS.
static gboolean native_button_face(GtkWidget *w, cairo_t *dest, gpointer data) {
    int width = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w);
    int scale = gtk_widget_get_scale_factor(w);
    // Rasterize each layer once at device scale, independently of the display
    // backend. Avoid temporary buffers for unusually large custom allocations.
    if (width <= 0 || height <= 0) return FALSE;
    cairo_t *cr = dest;
    cairo_surface_t *layer = NULL;
    if (width <= 8192 / scale && height < 8192 / scale && width * scale * (height + 1) * scale <= 4194304) {
        layer = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width * scale, (height + 1) * scale);
        if (cairo_surface_status(layer) == CAIRO_STATUS_SUCCESS) {
            cairo_surface_set_device_scale(layer, scale, scale);
            cr = cairo_create(layer);
        }
    }
    cairo_save(cr);
    button_outline(cr, width, height);
    cairo_rectangle(cr, 0, 0, width, height + 1);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_clip(cr);
    cairo_translate(cr, 0, 1);
    button_outline(cr, width, height);
    cairo_set_source_rgba(cr, 0, 0, 0, .07);
    cairo_fill(cr);
    cairo_restore(cr);
    if (cr != dest) {
        cairo_set_source_surface(dest, layer, 0, 0);
        cairo_paint(dest);
        cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
        cairo_paint(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    }
    if (ex_dark(GPOINTER_TO_INT(data), system_dark)) {
        cairo_set_source_rgba(cr, 1, 1, 1, 31./255.);
    } else {
        cairo_pattern_t *fill = cairo_pattern_create_linear(0, height, 0, 0);
        cairo_pattern_add_color_stop_rgb(fill, 2. / height, 246./255., 245./255., 244./255.);
        cairo_pattern_add_color_stop_rgb(fill, 1, 251./255., 250./255., 250./255.);
        cairo_set_source(cr, fill);
        cairo_pattern_destroy(fill);
    }
    button_outline(cr, width, height);
    cairo_fill(cr);
    if (cr != dest) {
        cairo_set_source_surface(dest, layer, 0, 0);
        cairo_paint(dest);
        cairo_destroy(cr);
    }
    if (layer) cairo_surface_destroy(layer);
    return FALSE;
}
#endif

static void update_button(GtkWidget *w, int i, const char *text) {
    GtkWidget *caption = g_object_get_data(G_OBJECT(w), "caption");
    if (caption) {
        GtkStyleContext *context = gtk_widget_get_style_context(w);
        if (*text) gtk_style_context_remove_class(context, "icon-only");
        else gtk_style_context_add_class(context, "icon-only");
        gtk_label_set_text(GTK_LABEL(caption), text);
        gtk_widget_set_visible(caption, *text != 0);
    } else {
        if (g_strcmp0(gtk_button_get_label(GTK_BUTTON(w)), text))
            gtk_button_set_label(GTK_BUTTON(w), text);
        caption = gtk_bin_get_child(GTK_BIN(w));
    }
#ifdef EX_MODERN_HOST
    if (GTK_IS_LABEL(caption) && gtk_style_context_has_class(gtk_widget_get_style_context(w), "native") &&
        gtk_label_get_ellipsize(GTK_LABEL(caption)) != PANGO_ELLIPSIZE_END) {
        label_metrics(caption);
        gtk_label_set_ellipsize(GTK_LABEL(caption), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(caption), 1);
    }
#endif
    set_id(caption, ex_label_id(i));
    if (!strcmp(ex_role(i), "tab"))
        update_tab(w, i);
    else if (GTK_IS_RADIO_BUTTON(w))
        check_radio(w, ex_checked(i));
    else if (GTK_IS_TOGGLE_BUTTON(w))
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), ex_pressed(i) == 1);
}
