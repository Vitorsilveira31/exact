// The sample bundles its storefront responses but the image URLs use a
// reserved domain. Keep the original card sizes and background colors.
static void shop_enter(GtkEntry *field, gpointer data) {
    if (!rendering && ex_input(GPOINTER_TO_INT(data), gtk_entry_get_text(field))) refresh();
}

static GtkWidget *shop_entry(int i) {
    GtkWidget *entry = gtk_entry_new();
    g_signal_connect(entry, "activate", G_CALLBACK(shop_enter), GINT_TO_POINTER(i));
    return entry;
}

static GtkWidget *shop_grid(int i) {
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_row_spacing(GTK_GRID(grid), pixels(property(i, "row-gap")));
    gtk_grid_set_column_spacing(GTK_GRID(grid), pixels(property(i, "column-gap")));
    return grid;
}

static void shop_update(GtkWidget *w, int i) {
    if (!ex_visible(i)) return;
    if (!strcmp(ex_tag(i), "item-entry"))
        gtk_entry_set_placeholder_text(GTK_ENTRY(w), ex_placeholder(i));
    if (ex_rich_button(i)) {
        if (!strcmp(ex_role(i), "tab")) update_tab(w, i);
        else if (!strcmp(ex_role(i), "radio")) check_radio(w, ex_checked(i));
        else if (GTK_IS_TOGGLE_BUTTON(w)) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), ex_pressed(i) > 0);
    }
}

static bool shop_gallery(int i) {
    return (ex_event_mask(i) & EX_SCROLL_EVENT) && !strcmp(ex_tag(i), "scroll");
}

static void shop_ratio(GtkWidget *w, GtkAllocation *a, gpointer data) {
    if (a->width < 2) return;
    int i = GPOINTER_TO_INT(data);
    int height = (a->width * 4 + 1) / 3;
    gtk_widget_set_size_request(w, -1, height);
    if (!shop_gallery(i + 1)) return;
    int row = i + 2;
    for (int j = row + 1; j < ex_count() && ex_parent(j) == row; ++j)
        if (widgets[j]) gtk_widget_set_size_request(widgets[j], a->width, -1);
}

// Compose the floating product back button, banner text, carousel and
// cart badge with the normal GtkBox layout beneath each overlay.
static bool shop_floating(int i) {
    return ex_absolute(i) && (!ex_inset(i) || shop_gallery(i)) &&
           strcmp(ex_role(i), "tablist");
}

#ifdef EX_HTTP_HOST
// GTK 4 draws four inset shadows clipped to the button's rounded face.
// A single stroked outline has different coverage at the four corners.
static gboolean shop_button_outline(GtkWidget *w, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    int border = pixels(property(i, "border-width")), radius = pixels(property(i, "border-radius"));
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    GdkRGBA background, edge;
    if (width <= 2*border || height <= 2*border || radius <= border || gtk_widget_has_visible_focus(w) ||
        !gdk_rgba_parse(&background, property(i, "background-color")) ||
        !gdk_rgba_parse(&edge, property(i, "border-color"))) return FALSE;
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    bool composed = layer_background(cr, dest);
    native_outline(cr, width, height, radius);
    gdk_cairo_set_source_rgba(cr, &background);
    cairo_fill(cr);
    int offsets[][2] = {{0,border},{-border,0},{0,-border},{border,0}};
    gdk_cairo_set_source_rgba(cr,&edge);
    cairo_set_fill_rule(cr,CAIRO_FILL_RULE_EVEN_ODD);
    for (size_t j=0; j<G_N_ELEMENTS(offsets); ++j) {
        cairo_save(cr);
        native_outline(cr,width,height,radius);
        cairo_clip(cr);
        cairo_rectangle(cr,0,0,width,height);
        cairo_translate(cr,offsets[j][0],offsets[j][1]);
        native_outline(cr,width,height,radius);
        cairo_fill(cr);
        cairo_restore(cr);
    }
    if (composed) paint_composed(dest, layer, width, height);
    else {
        cairo_set_source_surface(dest, layer, 0, 0);
        cairo_paint(dest);
    }
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    gtk_container_propagate_draw(GTK_CONTAINER(w), gtk_bin_get_child(GTK_BIN(w)), dest);
    return TRUE;
}

// The tab divider is part of the logical scene. Sample a single column
// with a pixel of background on each side, including the edge above the bar.
static gboolean shop_tab_divider(GtkWidget *root, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (gtk_widget_get_scale_factor(root) <= 1 || !ex_visible(i)) return FALSE;
    int x, y, line = pixels(property(i, "border-top-width"));
    GdkRGBA face, edge;
    if (line <= 0 || line > gtk_widget_get_allocated_height(widgets[i]) ||
        !gtk_widget_translate_coordinates(widgets[i], root, 0, 0, &x, &y) ||
        !paint_color(i, property(i, "background-color"), &face) ||
        !paint_color(i, property(i, "border-top-color"), &edge)) return FALSE;
    cairo_surface_t *layer = paint_layer(1, line + 2, 1);
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    gdk_cairo_set_source_rgba(cr, &face);
    cairo_paint(cr);
    gdk_cairo_set_source_rgba(cr, &edge);
    cairo_rectangle(cr, 0, 1, 1, line);
    cairo_fill(cr);
    cairo_destroy(cr);
    cairo_save(dest);
    cairo_set_source_surface(dest, layer, x, y - 1);
    cairo_pattern_set_extend(cairo_get_source(dest), CAIRO_EXTEND_PAD);
    cairo_pattern_set_filter(cairo_get_source(dest), CAIRO_FILTER_BILINEAR);
    cairo_rectangle(dest, x, y - 1, gtk_widget_get_allocated_width(widgets[i]), line + 2);
    cairo_fill(dest);
    cairo_restore(dest);
    cairo_surface_destroy(layer);
    return FALSE;
}

// Round cumulative flex boundaries, not the text widths of the three tabs.
static void shop_tab_widths(GtkWidget *box, GtkAllocation *a, gpointer data) {
    (void)box;
    int parent = GPOINTER_TO_INT(data), n = 0;
    for (int j = parent + 1; j < ex_count() && ex_parent(j) >= parent; ++j)
        if (ex_parent(j) == parent && ex_visible(j) && widgets[j]) ++n;
    if (!n) return;
    int at = 0;
    for (int j = parent + 1; j < ex_count() && ex_parent(j) >= parent; ++j) {
        if (ex_parent(j) != parent || !ex_visible(j) || !widgets[j]) continue;
        GtkAllocation child;
        gtk_widget_get_allocation(widgets[j], &child);
        int left = (a->width * at + n/2) / n;
        int right = (a->width * ++at + n/2) / n;
        child.x = a->x + left;
        child.width = MAX(1,right - left);
        gtk_widget_size_allocate(widgets[j], &child);
        // Keep GTK's inward rounding when the tab lost part of a pixel.
        if (child.width * n < a->width) continue;
        for (int k=j+1; k<ex_count() && ex_parent(k)>=j; ++k) {
            if (ex_parent(k)!=j || !ex_visible(k) || !widgets[k]) continue;
            GtkAllocation item;
            gtk_widget_get_allocation(widgets[k],&item);
            if (gtk_widget_get_halign(widgets[k])!=GTK_ALIGN_CENTER) continue;
            double center = (at - .5) * a->width / n;
            item.x = a->x + lround(center - .5 * item.width);
            gtk_widget_size_allocate(widgets[k],&item);
        }
    }
}

#endif

static GtkWidget *shop_layout(int i, GtkWidget *w) {
#ifdef EX_HTTP_HOST
    if (!strcmp(ex_role(i),"tablist")) {
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(shop_tab_widths), GINT_TO_POINTER(i));
        if (ex_parent(i) >= 0)
            g_signal_connect_after(widgets[ex_parent(i)], "draw", G_CALLBACK(shop_tab_divider), GINT_TO_POINTER(i));
    }
#endif
    if (*property(i, "min-width") && !ex_width(i) && !ex_height(i))
        gtk_widget_set_size_request(w, MAX(-1, pixels(property(i, "min-width"))), -1);
    if (*property(i, "margin-left")) gtk_widget_set_margin_start(w, pixels(property(i, "margin-left")));
    if (*property(i, "margin-right")) gtk_widget_set_margin_end(w, pixels(property(i, "margin-right")));
    if (ex_rich_button(i)) {
        GtkWidget *body = gtk_bin_get_child(GTK_BIN(w));
        if (!strcmp(property(i, "justify-content"), "center")) {
            gtk_widget_set_valign(body, GTK_ALIGN_CENTER);
            gtk_widget_set_halign(body, GTK_ALIGN_CENTER);
#ifdef EX_HTTP_HOST
            if (!strcmp(ex_role(i), "tab")) gtk_widget_set_halign(body, GTK_ALIGN_FILL);
#endif
        }
    }
    if (ex_relative(i)) {
        for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
            if (ex_parent(j) != i || !shop_floating(j)) continue;
            GtkWidget *layer = gtk_overlay_new();
            g_object_set_data(G_OBJECT(w), "shop-overlay", layer);
            if (ex_rich_button(i)) {
                GtkWidget *body = g_object_ref(gtk_bin_get_child(GTK_BIN(w)));
                gtk_container_remove(GTK_CONTAINER(w), body);
                gtk_container_add(GTK_CONTAINER(layer), body);
                gtk_container_add(GTK_CONTAINER(w), layer);
                g_object_unref(body);
            } else {
                gtk_container_add(GTK_CONTAINER(layer), w);
                g_object_set_data(G_OBJECT(w), "frame", layer);
                w = layer;
            }
            break;
        }
    }
    if (!strcmp(property(i, "aspect-ratio"), "3 / 4"))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(shop_ratio), GINT_TO_POINTER(i));
    return w;
}

static bool shop_attach(GtkWidget *item, int i, int parent) {
    GtkWidget *box = widgets[parent];
#ifdef EX_HTTP_HOST
    // Center the stack as one group. GtkBox's center widget would put its
    // first child below all the text. The border lies outside the height.
    if (GTK_IS_BOX(box) && ex_kind(parent) == EX_COLUMN && ex_flex(parent) &&
        !strcmp(property(parent, "justify-content"), "center")) {
        gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
        int border = pixels(property(i,"border-width"));
        if (border && ex_height(i) && ex_rich_button(i) && GTK_IS_BUTTON(item)) {
            g_signal_connect(item, "draw", G_CALLBACK(shop_button_outline), GINT_TO_POINTER(i));
            gtk_widget_set_margin_top(box, 2 * border);
            gtk_widget_set_size_request(item,-1,ex_height(i)+2*border);
            gtk_widget_set_valign(gtk_bin_get_child(GTK_BIN(item)), GTK_ALIGN_CENTER);
        }
        gtk_box_pack_start(GTK_BOX(box),item,FALSE,TRUE,0);
        return true;
    }
#endif
    if (GTK_IS_LINK_BUTTON(box)) {
        gtk_widget_set_valign(item, GTK_ALIGN_CENTER);
        if (GTK_IS_LABEL(item)) gtk_label_set_yalign(GTK_LABEL(item), .5);
        return false;
    }
    if (GTK_IS_GRID(box)) {
        int n = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(box), "shop-count"));
        gtk_grid_attach(GTK_GRID(box), item, n % 2, n / 2, 1, 1);
        g_object_set_data(G_OBJECT(box), "shop-count", GINT_TO_POINTER(n + 1));
        return true;
    }
    if (!strcmp(property(parent, "justify-content"), "space-between") && i == parent + 1)
        gtk_widget_set_halign(item, GTK_ALIGN_START);
    if (!strcmp(ex_role(i), "tablist")) {
        gtk_box_pack_end(GTK_BOX(box), item, FALSE, TRUE, 0);
        return true;
    }
    GtkWidget *layer = g_object_get_data(G_OBJECT(box), "shop-overlay");
    if (!layer) return false;
    if (!shop_floating(i)) {
        if (!ex_rich_button(parent)) return false;
        GtkWidget *body = gtk_bin_get_child(GTK_BIN(layer));
        gtk_box_pack_start(GTK_BOX(body), item, ex_flex(i) > 0, TRUE, 0);
        return true;
    }
    gtk_overlay_add_overlay(GTK_OVERLAY(layer), item);
    if (ex_inset(i)) {
        gtk_widget_set_halign(item, GTK_ALIGN_FILL);
        gtk_widget_set_valign(item, GTK_ALIGN_FILL);
    } else if (*property(i, "bottom")) {
        gtk_widget_set_valign(item, GTK_ALIGN_END);
        gtk_widget_set_margin_bottom(item, pixels(property(i, "bottom")));
        if (!strcmp(property(i, "pointer-events"), "none")) {
            gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(layer), item, TRUE);
            gtk_widget_set_halign(item, GTK_ALIGN_CENTER);
        }
    } else {
        gtk_widget_set_valign(item, GTK_ALIGN_START);
        gtk_widget_set_margin_top(item, pixels(property(i, "top")));
        bool badge = !strcmp(ex_id(i), "cart-badge");
        gtk_widget_set_halign(item, badge ? GTK_ALIGN_CENTER : GTK_ALIGN_START);
        gtk_widget_set_margin_start(item, badge ? 30 : pixels(property(i, "left")));
    }
    return true;
}

static void shop_record(GtkWidget *w, int i, int list) {
    if (ex_kind(i) == EX_ROW && *property(i, "padding-left"))
        gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
    if (!strcmp(property(i, "aspect-ratio"), "3 / 4")) {
        int width = MAX(1, (gtk_widget_get_allocated_width(widgets[list]) - 44) / 2);
        gtk_widget_set_size_request(w, -1, (width * 4 + 1) / 3);
    }
    if (!strcmp(property(ex_parent(i), "align-items"), "center")) gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    if (GTK_IS_LABEL(w) && !strcmp(property(ex_parent(i), "align-items"), "baseline")) {
        gtk_label_set_max_width_chars(GTK_LABEL(w), -1);
        gtk_label_set_line_wrap(GTK_LABEL(w), FALSE);
    }
}
