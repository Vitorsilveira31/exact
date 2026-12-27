// HTML-like content in a Contract still uses native GTK widgets. The head
// supplies window metadata and a fragment names a widget in the scroll view.
typedef struct {
    guint scroll;
    char *location;
} DocumentState;

static void free_document(gpointer data) {
    DocumentState *doc = data;
    if (doc->scroll) g_source_remove(doc->scroll);
    g_free(doc->location);
    g_free(doc);
}

static gboolean document_scroll(gpointer data) {
    DocumentState *doc = data;
    doc->scroll = 0;
    GtkWidget *root = widgets[0];
    GtkWidget *frame = gtk_widget_get_ancestor(root, GTK_TYPE_SCROLLED_WINDOW);
    if (!frame || gtk_widget_in_destruction(root)) return G_SOURCE_REMOVE;
    GtkAdjustment *y = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(frame));
    gtk_container_check_resize(GTK_CONTAINER(gtk_widget_get_toplevel(root)));
    int left = 0, top = 0;
    const char *fragment = strchr(doc->location, '#');
    if (fragment && fragment[1]) {
        char *id = g_uri_unescape_string(fragment + 1, NULL);
        for (int i = 0; id && i < ex_count(); ++i) {
            if (!widgets[i] || !ex_visible(i) || strcmp(ex_dom_id(i), id)) continue;
            gtk_widget_translate_coordinates(widgets[i], root, 0, 0, &left, &top);
            break;
        }
        g_free(id);
    }
    gtk_adjustment_set_value(y, MAX(0, top));
    return G_SOURCE_REMOVE;
}

static void update_head(int i) {
    GtkWidget *root = widgets[0];
    GtkWidget *window = gtk_widget_get_toplevel(root);
    if (!GTK_IS_WINDOW(window)) return;
    if (*property(i, "title")) gtk_window_set_title(GTK_WINDOW(window), property(i, "title"));
    atk_object_set_description(gtk_widget_get_accessible(window), property(i, "description"));
    DocumentState *doc = g_object_get_data(G_OBJECT(root), "document-state");
    if (!doc || !g_strcmp0(doc->location, ex_location())) return;
    g_free(doc->location);
    doc->location = g_strdup(ex_location());
    if (!doc->scroll) doc->scroll = g_timeout_add(1, document_scroll, doc);
}

// Scrolled documents use a content box unless box-sizing says otherwise.
static bool content_column(int i) {
    return i > 0 && ex_kind(i) == EX_COLUMN && (ex_width(i) || ex_full_width(i)) &&
           ex_padding_x(i) > 0 && strcmp(property(i, "box-sizing"), "border-box") &&
           !strcmp(ex_tag(0), "scroll");
}

static int column_width(int i) {
    return ex_width(i) - (content_column(i) ? 0 : 2 * ex_padding_x(i));
}

static bool document_text(int i) {
    return !strcmp(ex_tag(0), "scroll") && ex_font_size(i) > 0 && !ex_height(i) &&
           !*property(i, "line-height") && !*property(i, "min-height") &&
           !*property(i, "line-clamp");
}

// The GTK 3 X11 renderer rounds coverage differently at rounded edges.
// Draw simple, solid document fills once against the existing backdrop.
static gboolean rounded_fill(GtkWidget *w, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int radius = pixels(property(i, "border-radius"));
    GdkRGBA color;
    if (!paint_color(i, property(i, "background-color"), &color)) return FALSE;
    GtkBorder margin;
    GtkStyleContext *context = gtk_widget_get_style_context(w);
    gtk_style_context_get_margin(context, gtk_style_context_get_state(context), &margin);
    width -= margin.left + margin.right;
    height -= margin.top + margin.bottom;
    if (width <= 0 || height <= 0) return FALSE;
    cairo_save(dest);
    cairo_translate(dest, margin.left, margin.top);
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    cairo_t *cr = layer ? cairo_create(layer) : dest;
    bool composed = layer && layer_background(cr, dest);
    if (radius > 0) native_outline(cr, width, height, radius);
    else cairo_rectangle(cr, 0, 0, width, height);
    gdk_cairo_set_source_rgba(cr, &color);
    cairo_fill(cr);
    if (layer) {
        if (composed) paint_composed(dest, layer, width, height);
        else {
            cairo_set_source_surface(dest, layer, 0, 0);
            cairo_paint(dest);
        }
        cairo_destroy(cr);
        cairo_surface_destroy(layer);
    }
    cairo_restore(dest);
    return FALSE;
}

static void configure_document(GtkWidget *w, int i) {
    const char *tag = ex_tag(i);
    int parent = ex_parent(i);
    if (parent < 0 || !widgets[0]) return;
    if ((GTK_IS_BOX(w) || (GTK_IS_BUTTON(w) && !strcmp(property(i, "appearance"), "none"))) &&
        !strcmp(ex_tag(0), "scroll") && *property(i, "background-color") &&
        pixels(property(i, "border-radius")) > 0 && !*property(i, "border-width") && !*property(i, "border") &&
        !*property(i, "background-image") && !*property(i, "box-shadow") &&
        !*property(i, "filter") && !*property(i, "transition")) {
        g_signal_connect(w, "draw", G_CALLBACK(rounded_fill), GINT_TO_POINTER(i));
        g_object_set_data(G_OBJECT(w), "rounded-fill", GINT_TO_POINTER(1));
    }
    // Separate a fixed content width from the outer box carrying padding.
    if (GTK_IS_BOX(w) && content_column(i) && ex_width(i)) {
        GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, ex_gap(i));
        gtk_box_pack_start(GTK_BOX(w), body, TRUE, TRUE, 0);
        gtk_widget_show(body);
        g_object_set_data(G_OBJECT(w), "content-column", body);
    }
    bool nav = !strcmp(tag, "nav");
    bool document = g_object_get_data(G_OBJECT(widgets[0]), "document-state") != NULL;
    if (!document && nav && !strcmp(ex_tag(parent), "header")) {
        GtkWidget *root = widgets[0];
        g_object_set_data_full(G_OBJECT(root), "document-state", g_new0(DocumentState, 1), free_document);
        gtk_window_set_default_size(GTK_WINDOW(gtk_widget_get_toplevel(root)), 1020, 760);
        if (GTK_IS_BOX(root)) {
            gtk_container_set_border_width(GTK_CONTAINER(root), 16);
            gtk_box_set_spacing(GTK_BOX(root), 12);
        }
        document = true;
    }
    if (!document) return;
    AtkObject *a = gtk_widget_get_accessible(w);
    if (GTK_IS_BOX(w)) {
        if (nav || !strcmp(tag, "tr")) {
            gtk_orientable_set_orientation(GTK_ORIENTABLE(w), GTK_ORIENTATION_HORIZONTAL);
            gtk_box_set_spacing(GTK_BOX(w), 10);
            if (nav) atk_object_set_role(a, ATK_ROLE_LANDMARK);
            else {
                gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
                atk_object_set_role(a, ATK_ROLE_TABLE_ROW);
            }
        } else if (!strcmp(tag, "table")) atk_object_set_role(a, ATK_ROLE_TABLE);
        else if (!strcmp(tag, "th")) atk_object_set_role(a, ATK_ROLE_TABLE_COLUMN_HEADER);
        else if (!strcmp(tag, "td")) atk_object_set_role(a, ATK_ROLE_TABLE_CELL);
        else if (!strcmp(tag, "article")) atk_object_set_role(a, ATK_ROLE_ARTICLE);
        if (!nav && !ex_gap(i)) gtk_box_set_spacing(GTK_BOX(w), 10);
    }
    if (GTK_IS_LABEL(w) && ex_kind(parent) != EX_BUTTON) {
        gtk_label_set_selectable(GTK_LABEL(w), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(w), 1);
    }
    if (GTK_IS_BUTTON(w) || GTK_IS_ENTRY(w) || GTK_IS_LINK_BUTTON(w))
        gtk_widget_set_halign(w, GTK_ALIGN_START);
}

[[maybe_unused]] static void document_code(GtkLabel *label, const char *text, PangoAttrList *attrs) {
    if (!g_str_has_prefix(text, "```\n") || !g_str_has_suffix(text, "\n```") || strlen(text) < 8) return;
    char *code = g_strndup(text + 4, strlen(text) - 8);
    gtk_label_set_text(label, code);
    g_free(code);
    pango_attr_list_insert(attrs, pango_attr_family_new("monospace"));
}

static GdkPixbuf *document_image(GtkWidget *w, int i) {
    const unsigned char *asset = ex_asset_data(i);
    if (!asset || ex_asset_size(i) <= 0) return NULL;
    if (asset != g_object_get_data(G_OBJECT(w), "document-source")) {
        GInputStream *bytes = g_memory_input_stream_new_from_data(asset, ex_asset_size(i), NULL);
        GdkPixbuf *picture = gdk_pixbuf_new_from_stream(bytes, NULL, NULL);
        g_object_unref(bytes);
        g_object_set_data(G_OBJECT(w), "document-source", (gpointer)asset);
        g_object_set_data_full(G_OBJECT(w), "document-image", picture, g_object_unref);
    }
    return g_object_get_data(G_OBJECT(w), "document-image");
}

static gboolean draw_asset(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    if (!ex_visible(i)) return FALSE;
    GdkPixbuf *picture = document_image(w, i);
    if (!picture) return FALSE;
#ifdef EX_CALTRAIN_HOST
    picture = train_image(w, picture);
#endif
    double width = ex_width(i) ? ex_width(i) : gtk_widget_get_allocated_width(w);
    double height = ex_height(i) ? ex_height(i) : width * gdk_pixbuf_get_height(picture) / gdk_pixbuf_get_width(picture);
    cairo_scale(cr, width / gdk_pixbuf_get_width(picture), height / gdk_pixbuf_get_height(picture));
    gdk_cairo_set_source_pixbuf(cr, picture, 0, 0);
    cairo_rectangle(cr, 0, 0, gdk_pixbuf_get_width(picture), gdk_pixbuf_get_height(picture));
    cairo_clip(cr);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    cairo_paint(cr);
    return TRUE;
}

#ifdef EX_GTK_TEST
int gtk_test_visit(const char *path) {
    if (!ex_go(path)) return 0;
    refresh();
    return 1;
}
#endif
