#ifdef EX_ORIGIN
// GtkEntry owns editing, input methods and selection state. Only take
// over presentation for a plain entry at rest or with a full selection.
static bool origin_field_value(GtkEntry *entry, bool focused) {
    if (!gtk_entry_get_visibility(entry) || gtk_entry_get_attributes(entry) ||
        gtk_entry_get_alignment(entry) != 0 || gtk_entry_get_progress_fraction(entry) > 0)
        return false;
    if (gtk_widget_get_direction(GTK_WIDGET(entry)) == GTK_TEXT_DIR_RTL) return false;
    if (!focused) return true;
    int from, to;
    return gtk_editable_get_selection_bounds(GTK_EDITABLE(entry), &from, &to) &&
           from == 0 && to == gtk_entry_get_text_length(entry) &&
           !strcmp(pango_layout_get_text(gtk_entry_get_layout(entry)), gtk_entry_get_text(entry));
}

static void origin_field_text(GtkEntry *entry, PangoLayout *layout, cairo_t *cr,
                              GtkAllocation area, int y, cairo_t *dest, bool selected) {
    int extent, scroll, height;
    pango_layout_get_size(layout, &extent, &height);
    g_object_get(entry, "scroll-offset", &scroll, NULL);
    // GtkText clamps the scroll position to the logical advance in whole
    // pixels. Ink extents can include another pixel of trailing antialiasing.
    int limit = MAX(0, extent / PANGO_SCALE - area.width);
    scroll = CLAMP(scroll, 0, limit);
    int x = area.x - scroll;
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
    if (!selected) return;
    // Adwaita overlays its translucent selection on the existing glyphs,
    // then draws the selected foreground through the same clip.
    paint_and_clear(dest, cr);
    cairo_rectangle(cr, x, y, PANGO_PIXELS(extent), PANGO_PIXELS(height));
    cairo_clip(cr);
    if (system_dark) cairo_set_source_rgba(cr, 21./255., 83./255., 158./255., .8);
    else cairo_set_source_rgba(cr, 53./255., 132./255., 228./255., .3);
    cairo_paint(cr);
    paint_and_clear(dest, cr);
    if (system_dark) cairo_set_source_rgb(cr, 238./255., 238./255., 236./255.);
    else cairo_set_source_rgb(cr, 46./255., 52./255., 54./255.);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
}
#endif

// GTK 4 draws a single rounded border and applies the placeholder's
// 55% opacity to the complete text layer, after any authored tint.
// Editing, icons and validation feedback stay with GtkEntry.
static gboolean idle_field(GtkWidget *w, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    GtkEntry *entry = GTK_ENTRY(w);
    GtkStyleContext *style = gtk_widget_get_style_context(w);
    const char *value = gtk_entry_get_text(entry);
    bool focused = gtk_widget_has_focus(w);
#ifdef EX_ORIGIN
    if (focused && !*value) return FALSE;
    if (*value && !origin_field_value(entry, focused)) return FALSE;
#else
    if (*value || focused) return FALSE;
#endif
    if (!gtk_widget_is_sensitive(w) ||
        gtk_style_context_has_class(style, "error") ||
        gtk_entry_get_icon_storage_type(entry, GTK_ENTRY_ICON_PRIMARY) != GTK_IMAGE_EMPTY ||
        gtk_entry_get_icon_storage_type(entry, GTK_ENTRY_ICON_SECONDARY) != GTK_IMAGE_EMPTY) return FALSE;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    GdkRGBA field, *edge = NULL;
    if (width < 10 || height < 10 || !gtk_style_context_lookup_color(style, "field", &field)) return FALSE;
    gtk_style_context_get(style, gtk_style_context_get_state(style), "border-top-color", &edge, NULL);
    if (!edge) return FALSE;
    // GTK 4 paints the focus ring over the normal field border.
    if (focused) gtk_style_context_lookup_color(style, "borders", edge);
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) {
        gdk_rgba_free(edge);
        return FALSE;
    }
    cairo_t *cr = cairo_create(layer);
    cairo_save(cr);
    native_outline(cr, width, height, 5.);
    gdk_cairo_set_source_rgba(cr, &field);
    cairo_fill_preserve(cr);
    paint_and_clear(dest, cr);
    cairo_save(cr);
    cairo_translate(cr, 1, 1);
    native_outline(cr, width - 2, height - 2, 4.);
    cairo_restore(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    gdk_cairo_set_source_rgba(cr, edge);
    gdk_rgba_free(edge);
    cairo_fill(cr);
#ifdef EX_ORIGIN
    if (focused) {
        paint_and_clear(dest, cr);
        // The translucent ring covers the border and its antialiased edges.
        if (system_dark) layer_background(cr, dest);
        origin_focus_outline(cr, width, height);
        paint_and_clear(dest, cr);
    }
#endif
    if (*value || *ex_placeholder(i)) {
        GdkRGBA ink;
        if (*value || !paint_color(i, property(i, "placeholder-color"), &ink))
            gtk_style_context_get_color(style, gtk_style_context_get_state(style), &ink);
        GtkAllocation area;
        gtk_entry_get_text_area(entry, &area);
        // GtkEntry rounds its own Pango metrics when editing. Keep a
        // separate context for the idle text's fractional baseline.
        PangoContext *context = gtk_widget_create_pango_context(w);
        pango_context_set_round_glyph_positions(context, FALSE);
        pango_cairo_context_set_font_options(context, gtk_widget_get_font_options(w));
        PangoLayout *layout = pango_layout_new(context);
        g_object_unref(context);
        pango_layout_set_text(layout, *value ? value : ex_placeholder(i), -1);
        pango_layout_set_single_paragraph_mode(layout, TRUE);
        if (!*value) {
            pango_layout_set_width(layout, MAX(0, area.width) * PANGO_SCALE);
            pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        }
        int h;
        pango_layout_get_pixel_size(layout, NULL, &h);
        cairo_rectangle(cr, area.x, area.y, area.width, area.height);
        cairo_clip(cr);
        int y = area.y + (area.height - h) / 2;
#ifdef EX_ORIGIN
        if (*value) {
            // Composite overlapping glyphs once against the opaque field.
            // The text area excludes the border and rounded corners.
            if (!focused && field.alpha == 1.) {
                gdk_cairo_set_source_rgba(cr, &field);
                cairo_paint(cr);
            }
            gdk_cairo_set_source_rgba(cr, &ink);
            origin_field_text(entry, layout, cr, area, y, dest, focused);
        } else
#endif
        {
            cairo_push_group(cr);
            cairo_move_to(cr, area.x, y);
            gdk_cairo_set_source_rgba(cr, &ink);
            pango_cairo_show_layout(cr, layout);
            cairo_pop_group_to_source(cr);
            cairo_paint_with_alpha(cr, .55);
        }
        g_object_unref(layout);
    }
    cairo_restore(cr);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    return TRUE;
}
