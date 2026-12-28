#if defined(EX_LOGICAL_EDGES) && defined(EX_MODERN_HOST)
// A positioned child is outside normal flow. Percentages follow the current
// width of the containing box, and each child can override its direction.
static gboolean place_inline_child(GtkOverlay *layer, GtkWidget *child, GdkRectangle *rect, gpointer data) {
    (void)data;
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "inline-child"));
    int width = gtk_widget_get_allocated_width(GTK_WIDGET(layer));
    float left = ex_inline_offset(i, 0, width, 16.f, NAN);
    float right = ex_inline_offset(i, 1, width, 16.f, NAN);
    int w = ex_full_width(i) ? width : ex_width(i), h = ex_height(i);
    if (!w) gtk_widget_get_preferred_width(child, NULL, &w);
    w = MAX(1, w);
    if (!h) gtk_widget_get_preferred_height_for_width(child, w, NULL, &h);
    double x = isfinite(left) ? (double)left : width - w - (double)right;
    if (!isfinite(x) || x < G_MININT || x > G_MAXINT - w) return FALSE;
    *rect = (GdkRectangle){(int)round(x), pixels(property(i, "top")), w, MAX(1, h)};
    return TRUE;
}

static GtkWidget *inline_frame(int i, GtkWidget *body) {
    if (!ex_relative(i) || !GTK_IS_BOX(body)) return body;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
        if (ex_parent(j) != i || !ex_absolute(j) || !ex_has_inline_offset(j)) continue;
        GtkWidget *layer = gtk_overlay_new();
        gtk_container_add(GTK_CONTAINER(layer), body);
        g_object_set_data(G_OBJECT(body), "inline-layer", layer);
        g_signal_connect(layer, "get-child-position", G_CALLBACK(place_inline_child), NULL);
        return layer;
    }
    return body;
}
#endif

// Mount the contract tree in declaration order. Duo Lab shares a single
// active panel among its routes, so its other examples mount on demand.
static void mount_widgets(GtkWidget *scroll) {
    for (int i = 0; i < ex_count(); ++i) {
#ifdef EX_DUO_HOST
        if (widgets[i] || !ex_visible(i)) continue;
#endif
        if (!strcmp(ex_tag(i), "option") || !strcmp(ex_tag(i), "circle") || !strcmp(ex_tag(i), "polyline")) continue;
        int parent = ex_parent(i);
#ifdef EX_MODERN_HOST
        if (parent >= 0 && (!widgets[parent] || inline_container(parent))) continue;
#endif
#ifdef EX_SURFACES_HOST
        if (parent >= 0 && GTK_IS_LINK_BUTTON(widgets[parent])) continue;
#endif
#ifdef EX_FLOW_HOST
        if (parent >= 0 && (!widgets[parent] || GTK_IS_LAYOUT(widgets[parent]))) continue;
#endif
#ifdef EX_MOTION_HOST
        if (parent >= 0 && (!widgets[parent] || GTK_IS_DRAWING_AREA(widgets[parent]))) continue;
#endif
        widgets[i] = make_widget(i);
        GtkWidget *item = widgets[i];
#if defined(EX_LOGICAL_EDGES) && defined(EX_MODERN_HOST)
        GtkWidget *layer = parent < 0 ? NULL : g_object_get_data(G_OBJECT(widgets[parent]), "inline-layer");
        item = inline_frame(i, item);
#endif
        item = layout_widget(i, item);
#ifdef EX_MOTION_HOST
        if (ex_svg(i) && !ex_height(i) && drawing_height(i))
            gtk_widget_set_size_request(item, ex_width(i), drawing_height(i));
#endif
        if (parent < 0) {
#ifdef EX_MODERN_HOST
            // Paint the whole viewport even when the root has a fixed width.
            if (ex_width(i) > 0 && !ex_full_width(i)) {
                GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
                gtk_style_context_add_class(gtk_widget_get_style_context(page), "page");
                gtk_box_pack_start(GTK_BOX(page), item, ex_full_height(i), TRUE, 0);
                item = page;
            }
#endif
            gtk_container_add(GTK_CONTAINER(scroll), item);
        }
        else if (is_layer(i)) add_layer(item, i);
#if defined(EX_LOGICAL_EDGES) && defined(EX_MODERN_HOST)
        else if (layer && ex_absolute(i) && ex_has_inline_offset(i)) {
            g_object_set_data(G_OBJECT(item), "inline-child", GINT_TO_POINTER(i));
            gtk_overlay_add_overlay(GTK_OVERLAY(layer), item);
        }
#endif
#if defined(EX_SURFACES_HOST) || defined(EX_DUO_HOST)
        else if (*property(i, "popover")) mount_popover(item, i);
#endif
#ifdef EX_SURFACES_HOST
        else if (GTK_IS_GRID(widgets[parent]))
            mount_grid(widgets[parent], item, i);
#endif
#ifdef EX_MODERN_HOST
        else if (module_attach(item, i, parent)) { }
        else if (GTK_IS_LINK_BUTTON(widgets[parent]))
            gtk_container_add(GTK_CONTAINER(widgets[parent]), item);
        else if (!strcmp(ex_tag(parent), "label") || !strcmp(ex_tag(parent), "dl")) {
            gtk_widget_set_valign(item, GTK_ALIGN_CENTER);
            gtk_box_pack_start(GTK_BOX(widgets[parent]), item, i == parent + 1, TRUE, 0);
        }
#endif
        else if (GTK_IS_FLOW_BOX(widgets[parent])) {
#ifdef EX_SHARED_HOST
            gtk_widget_set_halign(item, GTK_ALIGN_FILL);
#elif defined(EX_MODERN_HOST)
            bool grid = !strcmp(property(parent, "display"), "grid");
            if (grid) gtk_widget_set_size_request(item, 16 * 16, -1);
            gtk_widget_set_halign(item, grid ? GTK_ALIGN_FILL : GTK_ALIGN_START);
#else
            gtk_widget_set_halign(item, GTK_ALIGN_START);
#endif
            gtk_flow_box_insert(GTK_FLOW_BOX(widgets[parent]), item, -1);
            gtk_widget_set_can_focus(gtk_widget_get_parent(item), FALSE);
        } else {
            // The current route fills the stack. The runtime keeps all
            // other routes and panels hidden until selected.
            GtkWidget *box = widgets[parent];
#ifdef EX_MODERN_HOST
            GtkWidget *body = g_object_get_data(G_OBJECT(box), "content-column");
            if (body) box = body;
            else box = inset_content(box, i);
#endif
            if (ex_rich_button(parent)) box = gtk_bin_get_child(GTK_BIN(box));
#ifdef EX_TYPE_TOUR_HOST
            pack_tour(GTK_BOX(box), item, i, parent);
            continue;
#endif
#ifdef EX_SHARED_HOST
            if (!strcmp(property(parent, "justify-content"), "center"))
                gtk_box_pack_start(GTK_BOX(box), item, FALSE, TRUE, 0);
            else
#endif
            if (!strcmp(property(parent, "justify-content"), "center") &&
#ifdef EX_MODERN_HOST
#if defined(EX_STOCK_HOST) || defined(EX_FRAME_HOST) || defined(EX_FIELDBOOK_HOST)
                ex_kind(parent) == EX_ROW &&
#endif
                parent != 0 && !ex_rich_button(parent) &&
#endif
                !gtk_box_get_center_widget(GTK_BOX(box)))
                gtk_box_set_center_widget(GTK_BOX(box), item);
#if defined(EX_FLOW_HOST) || defined(EX_SURFACES_HOST) || defined(EX_SHARED_HOST) || defined(EX_MODERN_HOST)
            else if (!strcmp(property(parent, "justify-content"), "space-between") && i == parent + 1)
                gtk_box_pack_start(GTK_BOX(box), item, TRUE, TRUE, 0);
#endif
            else
                gtk_box_pack_start(GTK_BOX(box), item, ex_flex(i) > 0 || ex_absolute(i), TRUE, 0);
        }
#ifdef EX_DUO_HOST
        duo_mounted(item, i);
#endif
#ifdef EX_LIST_HOST
        if (ex_list_end(i)) i = ex_list_end(i) - 1;
#endif
    }
}
