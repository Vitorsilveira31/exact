// Only columns named in the workspace own splitter positions. In
// particular, exclude the new note sheet mounted over these columns.
static bool book_pane(int i) {
    if (ex_parent(i) != 0 || ex_kind(i) != EX_COLUMN) return false;
    const char *name = ex_id(i);
    return !strcmp(name, "sidebar") || !strcmp(name, "note-list-pane") || !strcmp(name, "editor-pane");
}

// The workspace fills the viewport. The timer can exceed the sidebar's
// height, but it cannot make the other panes or the entire window scroll.
typedef GtkBox BookWorkspace;
typedef GtkBoxClass BookWorkspaceClass;
G_DEFINE_TYPE(BookWorkspace, book_workspace, GTK_TYPE_BOX)

static void book_height(GtkWidget *w, int *minimum, int *natural) {
    (void)w;
    *minimum = *natural = 1;
}

static void book_height_for_width(GtkWidget *w, int width, int *minimum, int *natural) {
    (void)width;
    book_height(w, minimum, natural);
}

static void book_workspace_class_init(BookWorkspaceClass *klass) {
    GtkWidgetClass *widget = GTK_WIDGET_CLASS(klass);
    widget->get_preferred_height = book_height;
    widget->get_preferred_height_for_width = book_height_for_width;
}

static void book_workspace_init(BookWorkspace *w) {
    gtk_orientable_set_orientation(GTK_ORIENTABLE(w), GTK_ORIENTATION_HORIZONTAL);
}

// GTK may offer extra space to a fixed-width pane because one of its
// descendants expands. The range values, not those natural requests, set
// the splitter positions. The last pane receives the remaining width.
static void book_panes(GtkWidget *root, GtkAllocation *frame, gpointer data) {
    (void)root;
    (void)data;
    int x = frame->x;
    for (int i = 1; i < ex_count(); ++i) {
        if (!book_pane(i) || !widgets[i] || !ex_visible(i)) continue;
        int width = ex_width(i);
        if (width && strcmp(property(i, "box-sizing"), "border-box"))
            width += pixels(property(i, "border-right-width"));
        if (!width) width = MAX(1, frame->x + frame->width - x);
        GtkAllocation a = {x, frame->y, width, frame->height};
        gtk_widget_size_allocate(widgets[i], &a);
        x += width;
    }
}

static gboolean book_separators(GtkWidget *root, cairo_t *cr, gpointer data) {
    (void)data;
    GdkRGBA edge;
    if (!gtk_style_context_lookup_color(gtk_widget_get_style_context(root), "borders", &edge)) return FALSE;
    // GtkPaned reserves the final logical pixel of each bound width.
    int x = 0;
    for (int i = 1; i < ex_count(); ++i) {
        if (!book_pane(i) || !ex_visible(i) || !ex_width(i)) continue;
        x += ex_width(i);
        cairo_rectangle(cr, x - 1, 0, 1, gtk_widget_get_allocated_height(root));
    }
    gdk_cairo_set_source_rgba(cr, &edge);
    cairo_fill(cr);
    return FALSE;
}

static void book_style(GtkWidget *w, const char *css) {
    GtkCssProvider *sheet = gtk_css_provider_new();
    gtk_css_provider_load_from_data(sheet, css, -1, NULL);
    gtk_style_context_add_provider(gtk_widget_get_style_context(w), GTK_STYLE_PROVIDER(sheet),
                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
    g_object_unref(sheet);
}

// The native radio face has an intrinsic width even when a compact group
// is narrower than the combined controls. Keep all three choices usable.
static void book_radio_row(GtkWidget *row, GtkAllocation *frame, gpointer data) {
    (void)row;
    int parent = GPOINTER_TO_INT(data), count = 0;
    for (int i = parent + 1; i < ex_count() && ex_parent(i) >= parent; ++i)
        if (ex_parent(i) == parent && ex_visible(i)) ++count;
    if (!count) return;
    int at = frame->x;
    for (int i = parent + 1; i < ex_count() && ex_parent(i) >= parent; ++i) {
        if (ex_parent(i) != parent || !ex_visible(i) || !widgets[i]) continue;
        int width = MAX(64, frame->width / count);
        GtkAllocation a = {at, frame->y, width, frame->height};
        gtk_widget_size_allocate(widgets[i], &a);
        at += width;
    }
}

// GtkPaned anchors a non-resizing start child at its trailing edge.
// Only the native controls move when a radio group is wider than the
// space offered by the pane. Scene backgrounds retain their positions.
static void book_align_controls(GtkWidget *box, GtkAllocation *frame, gpointer data) {
    (void)box;
    int parent = GPOINTER_TO_INT(data), pane = parent;
    while (ex_parent(pane) > 0) pane = ex_parent(pane);
    int overflow = 0;
    for (int j = pane + 1; j < ex_count() && ex_parent(j) >= pane; ++j) {
        if (!ex_visible(j) || strcmp(ex_role(j), "radiogroup")) continue;
        int required = 0;
        for (int k = j + 1; k < ex_count() && ex_parent(k) >= j; ++k)
            if (ex_parent(k) == j && ex_visible(k)) required += 64;
        for (int k = ex_parent(j); k >= pane; k = ex_parent(k))
            required += ex_padding_x(k) + pixels(property(k, "border-width"));
        overflow = MAX(overflow, required - gtk_widget_get_allocated_width(widgets[pane]) + 1);
    }
    if (!overflow) return;
    for (int j = parent + 1; j < ex_count() && ex_parent(j) >= parent; ++j) {
        if (ex_parent(j) != parent || !ex_visible(j) || !widgets[j] || *property(j, "border-width")) continue;
        GtkAllocation a;
        gtk_widget_get_allocation(widgets[j], &a);
        a.x = frame->x + ex_padding_x(parent) + pixels(property(parent, "border-width")) - overflow;
        gtk_widget_size_allocate(widgets[j], &a);
    }
}

static void book_center_caption(GtkWidget *w, GtkAllocation *frame, gpointer data) {
    (void)w;
    GtkWidget *child = data;
    GtkAllocation a;
    gtk_widget_get_allocation(child, &a);
    int dy = frame->height - a.height;
    if (dy > 0 && dy % 2 && a.y == frame->y + dy / 2) {
        ++a.y;
        gtk_widget_size_allocate(child, &a);
    }
}

static gboolean rounded_fill(GtkWidget *, cairo_t *, gpointer);
static void book_search_frame(cairo_t *, GtkWidget *);

static void book_panel(GtkWidget *w, cairo_t *cr, int i) {
    int width = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w), radius = pixels(property(i, "border-radius"));
    int edge = pixels(property(i, "border-width"));
    GdkRGBA line, fill;
    if (!paint_color(i, property(i, "border-color"), &line) ||
        !paint_color(i, property(i, "background-color"), &fill)) return;
    cairo_save(cr);
    scene_outline(cr, width, height, radius);
    gdk_cairo_set_source_rgba(cr, &line);
    cairo_fill(cr);
    cairo_translate(cr, edge, edge);
    if (width > 2 * edge && height > 2 * edge) {
        scene_outline(cr, width - 2 * edge, height - 2 * edge, radius - edge);
        gdk_cairo_set_source_rgba(cr, &fill);
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

static void book_fill(cairo_t *cr, int i, const char *key, int x, int y, int width, int height) {
    GdkRGBA color;
    if (width <= 0 || height <= 0 || !paint_color(i, property(i, key), &color)) return;
    gdk_cairo_set_source_rgba(cr, &color);
    cairo_rectangle(cr, x, y, width, height);
    cairo_fill(cr);
}

// The workspace shares one logical-pixel scene beneath the native
// controls. Scale it as a unit so the sampling at adjacent panel edges
// uses the neighboring color rather than transparent black.
static void book_background(GtkWidget *root, cairo_t *cr) {
    int pane = -1;
    for (int i = 1; i < ex_count(); ++i) {
        GtkWidget *w = widgets[i];
        if (!w || !ex_visible(i)) continue;
        if (ex_parent(i) == 0) pane = book_pane(i) ? i : -1;
        if (pane < 0 || !GTK_IS_BOX(w)) continue;
        int x, y, dx = gtk_widget_get_allocated_width(w), dy = gtk_widget_get_allocated_height(w);
        if (!gtk_widget_translate_coordinates(w, root, 0, 0, &x, &y)) continue;
        if (i == pane) {
            book_fill(cr, i, "background-color", x, y, dx, dy);
            int line = pixels(property(i, "border-right-width"));
            book_fill(cr, i, "border-right-color", x + dx - line, y, line, dy);
        } else if (!strcmp(ex_id(i), "focus-timer")) {
            cairo_save(cr);
            cairo_translate(cr, x, y);
            book_panel(w, cr, i);
            cairo_restore(cr);
        } else if (!strcmp(ex_id(pane), "sidebar")) {
            int line = pixels(property(i, "border-top-width"));
            book_fill(cr, i, "border-top-color", ex_padding_x(pane), y, dx, line);
        } else if (ex_parent(i) == pane && !strcmp(ex_id(pane), "note-list-pane")) {
            int line = pixels(property(i, "border-bottom-width"));
            book_fill(cr, i, "border-bottom-color", x, y + dy - line, dx, line);
        }
    }
    book_search_frame(cr, root);
}

static void book_tile(GtkWidget *root, cairo_t *dest, GdkRectangle tile) {
    int left = MAX(0, tile.x - 1), top = MAX(0, tile.y - 1);
    int right = MIN(gtk_widget_get_allocated_width(root), tile.x + tile.width + 1);
    int bottom = MIN(gtk_widget_get_allocated_height(root), tile.y + tile.height + 1);
    cairo_surface_t *layer = paint_layer(right - left, bottom - top, 1);
    cairo_save(dest);
    cairo_rectangle(dest, tile.x, tile.y, tile.width, tile.height);
    cairo_clip(dest);
    if (layer) {
        cairo_t *cr = cairo_create(layer);
        cairo_translate(cr, -left, -top);
        book_background(root, cr);
        cairo_destroy(cr);
        cairo_set_source_surface(dest, layer, left, top);
        cairo_pattern_set_extend(cairo_get_source(dest), CAIRO_EXTEND_PAD);
        cairo_pattern_set_filter(cairo_get_source(dest), CAIRO_FILTER_BILINEAR);
        cairo_paint(dest);
        cairo_surface_destroy(layer);
    } else book_background(root, dest);
    cairo_restore(dest);
}

static gboolean book_scene(GtkWidget *root, cairo_t *dest, gpointer data) {
    (void)data;
    if (gtk_widget_get_scale_factor(root) == 1) {
        book_background(root, dest);
        return FALSE;
    }
    // An extra logical pixel around a damaged tile supplies both bilinear
    // samples at seams. Each layer uses at most 16 MiB at any scale.
    enum { side = 2046 };
    GdkRectangle clip, bounds = {0, 0, gtk_widget_get_allocated_width(root), gtk_widget_get_allocated_height(root)};
    if (!gdk_cairo_get_clip_rectangle(dest, &clip) || !gdk_rectangle_intersect(&clip, &bounds, &clip))
        return FALSE;
    int right = clip.x + clip.width, bottom = clip.y + clip.height;
    for (int y = clip.y; y < bottom; y += side)
        for (int x = clip.x; x < right; x += side)
            book_tile(root, dest, (GdkRectangle){x, y, MIN(side, right - x), MIN(side, bottom - y)});
    return FALSE;
}

static void book_layout(GtkWidget *w, int i) {
    int pane = i;
    while (ex_parent(pane) > 0) pane = ex_parent(pane);
    if (ex_parent(i) >= 0 && !book_pane(pane)) return;
    if (GTK_IS_RADIO_BUTTON(w) && ex_height(i)) {
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        if (ex_checked(i)) gtk_style_context_add_class(style, "suggested-action");
        else gtk_style_context_remove_class(style, "suggested-action");
        GtkWidget *child = gtk_bin_get_child(GTK_BIN(w));
        if (child) {
            GtkStyleContext *caption = gtk_widget_get_style_context(child);
            if (ex_checked(i) || system_dark) gtk_style_context_add_class(caption, "book-selected");
            else gtk_style_context_remove_class(caption, "book-selected");
        }
    }
    if (g_object_get_data(G_OBJECT(w), "book-layout")) return;
    g_object_set_data(G_OBJECT(w), "book-layout", GINT_TO_POINTER(1));
    int parent = ex_parent(i);
    if (parent < 0) {
        book_style(w, "box {background:transparent;}");
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(book_panes), NULL);
        g_signal_connect(w, "draw", G_CALLBACK(book_scene), NULL);
        g_signal_connect_after(w, "draw", G_CALLBACK(book_separators), NULL);
        return;
    }
    // These hidden ranges supply the splitter values. Their one-pixel
    // height must not reserve a native slider's padding above the timer.
    if (GTK_IS_RANGE(w))
        book_style(w, "scale, scale trough, scale slider, scale highlight {"
                      "padding:0; margin:0; border:0; min-height:1px;}");
    if (book_pane(i)) {
        book_style(w, "box {background:transparent;}");
        gtk_widget_set_hexpand(w, !ex_width(i));
        gtk_widget_set_halign(w, GTK_ALIGN_FILL);
    }
    if (GTK_IS_LABEL(w) && !strcmp(ex_id(pane), "sidebar")) {
        g_object_set_data(G_OBJECT(w), "record-glyphs", GINT_TO_POINTER(1));
        if (ex_padding(i)) gtk_widget_set_margin_start(w, 0);
        if (ex_kind(parent) == EX_BUTTON && !strcmp(property(parent, "justify-content"), "space-between")) {
            gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
            g_signal_connect_after(gtk_widget_get_parent(w), "size-allocate", G_CALLBACK(book_center_caption), w);
        }
    }
    if (!strcmp(ex_id(i), "sidebar") || !strcmp(ex_id(i), "focus-timer"))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(book_align_controls), GINT_TO_POINTER(i));
    if (!strcmp(ex_id(i), "focus-timer"))
        book_style(w, "box {background:transparent; border-color:transparent;}");
    if (GTK_IS_BOX(w) && !strcmp(ex_role(i), "radiogroup") && ex_height(i)) {
        gtk_style_context_remove_class(gtk_widget_get_style_context(w), "segments");
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(book_radio_row), GINT_TO_POINTER(i));
    }
    if (GTK_IS_RADIO_BUTTON(w) && ex_height(i)) {
        book_style(w, "* { min-width:0; min-height:0; padding:0; border:none; background:none;"
                      " box-shadow:0 1px 0 transparent; color:@ink; } *:checked {color:white;}");
        g_signal_connect(w, "draw", G_CALLBACK(native_button_face), GINT_TO_POINTER(i));
        GtkWidget *child = gtk_bin_get_child(GTK_BIN(w));
        if (child) {
            gtk_widget_set_halign(child, GTK_ALIGN_CENTER);
            book_style(child, "* { color:@theme_fg_color; } .book-selected {color:white;}");
        }
    }
    if (GTK_IS_BUTTON(w) && ex_rich_button(i) && !strcmp(property(i, "appearance"), "none")) {
        if (pixels(property(i, "border-radius")) > 0 && *property(i, "background-color") &&
            !g_object_get_data(G_OBJECT(w), "rounded-fill")) {
            g_signal_connect(w, "draw", G_CALLBACK(rounded_fill), GINT_TO_POINTER(i));
            g_object_set_data(G_OBJECT(w), "rounded-fill", GINT_TO_POINTER(1));
            apply_theme(w, i);
        }
        GtkWidget *child = gtk_bin_get_child(GTK_BIN(w));
        gtk_widget_set_valign(child, GTK_ALIGN_CENTER);
        if (!strcmp(ex_id(pane), "sidebar"))
            g_signal_connect_after(w, "size-allocate", G_CALLBACK(book_center_caption), child);
        if (!strcmp(property(i, "justify-content"), "space-between")) {
            gtk_widget_set_halign(child, GTK_ALIGN_FILL);
            GList *items = gtk_container_get_children(GTK_CONTAINER(child));
            if (items) gtk_widget_set_halign(items->data, GTK_ALIGN_START);
            g_list_free(items);
        }
        char *css = g_strdup_printf("button { padding:0 %dpx; }", ex_padding_x(i));
        book_style(w, css);
        g_free(css);
    }
    if (GTK_IS_BOX(w)) {
        GString *css = g_string_new("box {");
        const char *sides[] = {"top", "right", "bottom"};
        for (size_t j = 0; j < G_N_ELEMENTS(sides); ++j) {
            char key[48];
            g_snprintf(key, sizeof key, "border-%s-width", sides[j]);
            int width = pixels(property(i, key));
            g_snprintf(key, sizeof key, "border-%s-color", sides[j]);
            GdkRGBA color;
            if (width > 0 && paint_color(i, property(i, key), &color)) {
                if ((i == pane && !strcmp(sides[j], "right")) ||
                    (!strcmp(sides[j], "top") && !strcmp(ex_id(pane), "sidebar")) ||
                    (!strcmp(sides[j], "bottom") && parent == pane && !strcmp(ex_id(pane), "note-list-pane")))
                    color.alpha = 0.;
                char *rgb = gdk_rgba_to_string(&color);
                g_string_append_printf(css, "border-%s:%dpx solid %s;", sides[j], width, rgb);
                g_free(rgb);
            }
        }
        g_string_append(css, "}");
        if (css->len > 6) book_style(w, css->str);
        g_string_free(css, TRUE);
    }
}
