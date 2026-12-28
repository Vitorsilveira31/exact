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

static bool document_layout(void) {
    return widgets && widgets[0] && g_object_get_data(G_OBJECT(widgets[0]), "document-state");
}

static bool document_text(int i) {
    bool centered = ex_parent(i) == 0 && ex_full_height(0) &&
                    !strcmp(property(0, "justify-content"), "center");
    bool sized_text = (!strcmp(ex_tag(0), "scroll") || centered) && ex_font_size(i) > 0;
    return (document_layout() || sized_text) && !ex_height(i) && !*property(i, "line-height") &&
           !*property(i, "min-height") && !*property(i, "line-clamp");
}

#if defined(EX_BADGE_HOST) || defined(EX_FRAME_HOST)
// A scene box is a logical-pixel texture. The host tests pixel centers
// inside each fitted corner before scaling the whole texture for display.
static bool rounded_box(cairo_t *dest, int width, int height, int radius, GdkRGBA color) {
    cairo_surface_t *layer = paint_layer(width, height, 1);
    if (!layer) return false;
    cairo_t *cr = cairo_create(layer);
    scene_outline(cr, width, height, radius);
    gdk_cairo_set_source_rgba(cr, &color);
    cairo_fill(cr);
    cairo_destroy(cr);
    // Scale the covered shape before compositing it with its parent.
    cairo_rectangle(dest, 0, 0, width, height);
    cairo_clip(dest);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(dest), CAIRO_EXTEND_PAD);
    cairo_paint(dest);
    cairo_surface_destroy(layer);
    return true;
}
#endif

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
#if defined(EX_BADGE_HOST) || defined(EX_FRAME_HOST)
    if (GTK_IS_BOX(w) && radius > 0 && rounded_box(dest, width, height, radius, color)) {
        cairo_restore(dest);
        return FALSE;
    }
#endif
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
#if !defined(EX_BADGE_HOST) && !defined(EX_FRAME_HOST) && !defined(EX_FIELDBOOK_HOST)
        !strcmp(ex_tag(0), "scroll") &&
#endif
        *property(i, "background-color") &&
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
    bool document = document_layout();
    if (!document && nav && !strcmp(ex_tag(parent), "header")) {
        GtkWidget *root = widgets[0];
        g_object_set_data_full(G_OBJECT(root), "document-state", g_new0(DocumentState, 1), free_document);
        document = true;
    }
    if (!document) return;
    // Marking a navigation landmark does not change the declared flow,
    // spacing or the initial window size.
    AtkObject *a = gtk_widget_get_accessible(w);
    if (GTK_IS_BOX(w)) {
        if (nav) atk_object_set_role(a, ATK_ROLE_LANDMARK);
        else if (!strcmp(tag, "tr")) {
            gtk_orientable_set_orientation(GTK_ORIENTABLE(w), GTK_ORIENTATION_HORIZONTAL);
            gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
            atk_object_set_role(a, ATK_ROLE_TABLE_ROW);
        } else if (!strcmp(tag, "table")) atk_object_set_role(a, ATK_ROLE_TABLE);
        else if (!strcmp(tag, "th")) atk_object_set_role(a, ATK_ROLE_TABLE_COLUMN_HEADER);
        else if (!strcmp(tag, "td")) atk_object_set_role(a, ATK_ROLE_TABLE_CELL);
        else if (!strcmp(tag, "article")) atk_object_set_role(a, ATK_ROLE_ARTICLE);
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

#ifdef EX_SVG_ASSET_HOST
#include <gmodule.h>

// Keep the SVG in logical coordinates until the final paint, like a
// GTK 4 drawing area. A monitor change can reuse the same recording.
// Fall back to the installed pixbuf loader on systems without librsvg.
static cairo_surface_t *record_svg(const unsigned char *bytes, int size, cairo_rectangle_t bounds) {
    static GModule *lib;
    static GObject *(*parse)(const guint8 *, gsize, GError **);
    static gboolean (*render)(GObject *, cairo_t *, const cairo_rectangle_t *, GError **);
    if (!lib) {
        lib = g_module_open("librsvg-2.so.2", G_MODULE_BIND_LOCAL);
        gpointer read, draw;
        if (!lib || !g_module_symbol(lib, "rsvg_handle_new_from_data", &read) ||
            !g_module_symbol(lib, "rsvg_handle_render_document", &draw)) return NULL;
        memcpy(&parse, &read, sizeof read);
        memcpy(&render, &draw, sizeof draw);
    }
    if (!render) return NULL;
    GObject *image = parse(bytes, size, NULL);
    if (!image) return NULL;
    cairo_surface_t *surface = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, &bounds);
    cairo_t *painter = cairo_create(surface);
    bool ok = render(image, painter, &bounds, NULL) && cairo_status(painter) == CAIRO_STATUS_SUCCESS;
    cairo_destroy(painter);
    g_object_unref(image);
    if (ok) return surface;
    cairo_surface_destroy(surface);
    return NULL;
}

static void release_svg(gpointer surface) {
    cairo_surface_destroy(surface);
}

// Rasterize in an image surface to avoid X11's different edge coverage.
static cairo_surface_t *raster_svg(cairo_surface_t *surface, int width, int height, int scale) {
    cairo_surface_t *layer = paint_layer(width, height, scale);
    if (!layer) return NULL;
    cairo_t *paint = cairo_create(layer);
    cairo_set_source_surface(paint, surface, 0, 0);
    cairo_paint(paint);
    bool ok = cairo_status(paint) == CAIRO_STATUS_SUCCESS;
    cairo_destroy(paint);
    if (ok) return layer;
    cairo_surface_destroy(layer);
    return NULL;
}

static bool draw_svg_asset(GtkWidget *w, cairo_t *cr, int i) {
    const unsigned char *asset = ex_asset_data(i);
    int width = ex_width(i), height = ex_height(i), size = ex_asset_size(i);
    if (!asset || size < 5 || memcmp(asset, "<svg ", 5) || width <= 0 || height <= 0) return false;
    cairo_surface_t *surface = g_object_get_data(G_OBJECT(w), "svg-surface");
    cairo_rectangle_t area;
    if (!surface || asset != g_object_get_data(G_OBJECT(w), "svg-source") ||
        !cairo_recording_surface_get_extents(surface, &area) || area.width != width || area.height != height) {
        surface = record_svg(asset, size, (cairo_rectangle_t){0, 0, width, height});
        if (!surface) return false;
        g_object_set_data(G_OBJECT(w), "svg-source", (gpointer)asset);
        g_object_set_data_full(G_OBJECT(w), "svg-surface", surface, release_svg);
    }
    cairo_surface_t *layer = raster_svg(surface, width, height, gtk_widget_get_scale_factor(w));
    if (!layer) return false;
    cairo_set_source_surface(cr, layer, 0, 0);
    cairo_paint(cr);
    cairo_surface_destroy(layer);
    return true;
}
#endif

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
#ifdef EX_SVG_ASSET_HOST
    if (draw_svg_asset(w, cr, i)) return TRUE;
#endif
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

// GTK 4 invalidates changed glyph runs independently. Cairo rounds the
// coverage of a run at a clip boundary differently from an unclipped run.
typedef struct {
    GdkRectangle viewport;
    int width, thumb, previous_thumb;
    size_t start, end;
    char *text;
} DocumentPaint;

static void free_document_paint(gpointer data) {
    DocumentPaint *last = data;
    g_free(last->text);
    g_free(last);
}

static cairo_region_t *document_damage(DocumentPaint *last, GdkRectangle view, PangoLayout *layout, int x, int y) {
    // A full redraw still clips glyphs at the visible viewport boundary.
    if (full_redraw) return cairo_region_create_rectangle(&view);
    const char *text = pango_layout_get_text(layout);
    if (!gdk_rectangle_equal(&last->viewport, &view)) {
        last->viewport = view;
        last->start = last->end = 0;
        g_clear_pointer(&last->text, g_free);
    }
    if (!last->text) last->text = g_strdup(text);
    else if (strcmp(last->text, text)) {
        // Locate the changed byte range in Pango's UTF-8 indices.
        size_t start = 0, end = strlen(text), old = strlen(last->text);
        while (text[start] && text[start] == last->text[start]) ++start;
        while (end > start && old > start && text[end - 1] == last->text[old - 1]) {
            --end;
            --old;
        }
        last->start = start;
        last->end = end;
        g_free(last->text);
        last->text = g_strdup(text);
    }
    if (last->start >= last->end) return cairo_region_create_rectangle(&view);
    cairo_region_t *damage = cairo_region_create();
    PangoLayoutIter *it = pango_layout_get_iter(layout);
    do {
        PangoLayoutRun *run = pango_layout_iter_get_run_readonly(it);
        if (!run || (size_t)run->item->offset >= last->end ||
            (size_t)(run->item->offset + run->item->length) <= last->start) continue;
        PangoRectangle ink;
        pango_layout_iter_get_run_extents(it, &ink, NULL);
        pango_extents_to_pixels(&ink, NULL);
        // GSK includes one logical pixel around each run for antialiasing.
        GdkRectangle area = {x + ink.x - 1, y + ink.y - 1, ink.width + 2, ink.height + 2};
        cairo_region_union_rectangle(damage, &area);
    } while (pango_layout_iter_next_run(it));
    pango_layout_iter_free(it);
    cairo_region_intersect_rectangle(damage, &view);
    return damage;
}

// With a vertical overlay scrollbar, GTK 4 repaints the column and
// the changed thumb together. The resulting region has two horizontal
// bands. Cairo clips glyphs at their shared edge even when the words
// themselves have not changed. Keep the old extent through GTK 3's
// deferred height allocations for the same wrapping width.
static int reflow_boundary(DocumentPaint *last, GtkWidget *w, GtkWidget *port, GdkRectangle view) {
    GtkAdjustment *adj = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(port));
    GtkWidget *scroller = gtk_widget_get_ancestor(port, GTK_TYPE_SCROLLED_WINDOW);
    int width = gtk_widget_get_allocated_width(w);
    double page = gtk_adjustment_get_page_size(adj), extent = gtk_adjustment_get_upper(adj);
    if (full_redraw || !scroller || !gtk_scrolled_window_get_overlay_scrolling(GTK_SCROLLED_WINDOW(scroller)) ||
        gtk_adjustment_get_value(adj) != 0 || page <= 0 || extent <= page) {
        last->previous_thumb = last->thumb = 0;
        return 0;
    }
    if (last->viewport.width != view.width || last->viewport.height != view.height)
        last->previous_thumb = 0;
    else if (last->width != width)
        last->previous_thumb = last->thumb;
    last->width = width;
    // Adwaita leaves two logical pixels at the trailing edge of the thumb.
    last->thumb = MAX(0, (int)(page * (page / extent)) - 2);
    if (!last->previous_thumb || last->previous_thumb == last->thumb) return 0;
    return view.y + MAX(last->previous_thumb, last->thumb);
}

static void render_document_text(GtkWidget *w, cairo_t *cr, PangoLayout *layout, int x, int y, int overhang) {
    GtkStyleContext *style = gtk_widget_get_style_context(w);
    DocumentPaint *last = g_object_get_data(G_OBJECT(w), "document-paint");
    GtkWidget *port = last ? gtk_widget_get_ancestor(w, GTK_TYPE_VIEWPORT) : NULL;
    GdkRectangle view, all;
    if (port && gtk_widget_translate_coordinates(port, w, 0, 0, &view.x, &view.y) &&
        gdk_cairo_get_clip_rectangle(cr, &all)) {
        view.x += overhang;
        view.width = gtk_widget_get_allocated_width(port);
        view.height = gtk_widget_get_allocated_height(port);
        int boundary = reflow_boundary(last, w, port, view);
        cairo_region_t *damage = document_damage(last, view, layout, x, y);
        if (boundary > all.y && boundary < all.y + all.height) {
            GdkRectangle top = {all.x, all.y, all.width, boundary - all.y};
            cairo_region_intersect_rectangle(damage, &top);
        }
        if (cairo_region_contains_rectangle(damage, &all) == CAIRO_REGION_OVERLAP_PART) {
            // Paint the changed part and its complement separately. The
            // complement includes GtkViewport's offscreen scroll cache.
            cairo_save(cr);
            gdk_cairo_region(cr, damage);
            cairo_clip(cr);
            gtk_render_layout(style, cr, x, y, layout);
            cairo_restore(cr);
            cairo_region_t *rest = cairo_region_create_rectangle(&all);
            cairo_region_subtract(rest, damage);
            gdk_cairo_region(cr, rest);
            cairo_clip(cr);
            cairo_region_destroy(rest);
        }
        cairo_region_destroy(damage);
    }
    gtk_render_layout(style, cr, x, y, layout);
}
