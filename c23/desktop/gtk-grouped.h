// Neutral inset-grouped defaults from kernel/tables/schema.json. Headers
// and footers are siblings of the card, as in contract/lower/src/grouped.rs.
#define INSET_LIST_RULES \
    ".exact .inset-list { background-color:@page; }" \
    ".exact .inset-heading { padding:10px 16px; font-weight:600; color:@ink; }" \
    ".exact .inset-card.framed { padding:1px; color:@ink; }" \
    ".exact .inset-card > .inset-row { min-height:52px; padding:0 16px; }" \
    ".exact .inset-card > button.inset-row { border:none; border-radius:0; color:@accent; font-weight:normal; }" \
    ".exact .inset-card > .inset-separated { box-shadow:inset 0 -1px @edge; }"

// host/linux/src/desktop/native.rs::push_insets draws the four edges
// as overlapping inset shadows. Each is clipped to the outer radius.
static gboolean inset_frame(GtkWidget *w, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    GdkRGBA fill, edge;
    if (!parse_color(i, "-exact-background", &fill) || !parse_color(i, "-exact-separator", &edge))
        return FALSE;
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    cairo_t *cr = layer ? cairo_create(layer) : dest;
    cairo_save(cr);
    bool composed = layer && layer_background(cr, dest);
    gdk_cairo_set_source_rgba(cr, &fill);
    native_outline(cr, width, height, 12.);
    cairo_fill(cr);
    const int offset[][2] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
    gdk_cairo_set_source_rgba(cr, &edge);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    for (size_t j = 0; j < G_N_ELEMENTS(offset); ++j) {
        cairo_save(cr);
        native_outline(cr, width, height, 12.);
        cairo_clip(cr);
        cairo_rectangle(cr, 0, 0, width, height);
        cairo_translate(cr, offset[j][0], offset[j][1]);
        native_outline(cr, width, height, 12.);
        cairo_fill(cr);
        cairo_restore(cr);
    }
    cairo_restore(cr);
    if (layer) {
        if (composed) paint_composed(dest, layer, width, height);
        else {
            cairo_set_source_surface(dest, layer, 0, 0);
            cairo_paint(dest);
        }
        cairo_destroy(cr);
        cairo_surface_destroy(layer);
    }
    return FALSE;
}

static void configure_inset(GtkWidget *w, int i) {
    GtkStyleContext *style = gtk_widget_get_style_context(w);
    if (!strcmp(property(i, "listStyle"), "inset-grouped")) {
        gtk_style_context_remove_class(style, "list-rows");
        if (!*property(i, "background-color")) gtk_style_context_add_class(style, "inset-list");
    }
    int parent = ex_parent(i);
    if (inset_section(i)) {
        if (!*property(i, "margin-top") && strcmp(ex_tag(i + 1), "header"))
            gtk_widget_set_margin_top(w, i == parent + 1 ? 16 : 24);
        if (!*property(i, "margin-bottom")) gtk_widget_set_margin_bottom(w, 16);
    } else if (inset_section(parent)) {
        if (!strcmp(ex_tag(i), "header")) {
            gtk_style_context_add_class(style, "inset-heading");
        } else if (!strcmp(ex_tag(i), "footer")) {
            if (!*property(parent, "margin-bottom")) gtk_widget_set_margin_bottom(widgets[parent], 0);
            gtk_widget_set_margin_start(w, 16);
            gtk_widget_set_margin_end(w, 16);
            gtk_widget_set_margin_top(w, 8);
            gtk_widget_set_margin_bottom(w, 6);
        } else if (!ex_explicit_style(i) && !ex_padding_x(i) && !ex_padding(i) && !*property(i, "appearance")) {
            gtk_style_context_add_class(style, "inset-row");
            int next = i + 1;
            while (next < ex_count() && ex_parent(next) >= i) ++next;
            if (strcmp(property(parent, "background-color"), "transparent") &&
                next < ex_count() && ex_parent(next) == parent && strcmp(ex_tag(next), "footer") &&
                !*property(i, "border-bottom-width") && !*property(next, "border-top-width"))
                gtk_style_context_add_class(style, "inset-separated");
        }
    }
}

// The GTK container owns the edge and groups all rows in one rounded
// rectangle. Keep the section itself available for the pinned header.
static GtkWidget *inset_content(GtkWidget *section, int i) {
    if (!inset_section(ex_parent(i)) || !strcmp(ex_tag(i), "header") || !strcmp(ex_tag(i), "footer"))
        return section;
    GtkWidget *card = g_object_get_data(G_OBJECT(section), "inset-card");
    if (!card) {
        card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_style_context_add_class(gtk_widget_get_style_context(card), "inset-card");
        if (strcmp(property(ex_parent(i), "background-color"), "transparent")) {
            gtk_style_context_add_class(gtk_widget_get_style_context(card), "framed");
            g_signal_connect(card, "draw", G_CALLBACK(inset_frame), GINT_TO_POINTER(ex_parent(i)));
        }
        gtk_widget_set_margin_start(card, 16);
        gtk_widget_set_margin_end(card, 16);
        gtk_box_pack_start(GTK_BOX(section), card, FALSE, TRUE, 0);
        gtk_widget_show(card);
        g_object_set_data(G_OBJECT(section), "inset-card", card);
    }
    return card;
}
