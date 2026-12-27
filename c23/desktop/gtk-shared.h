// The Linux app shows a shared element in its new place without a
// flight. Preserve its destination, scroll position and live media.
#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

typedef struct {
    GdkPixbuf *photo;
    int radius;
    bool cover;
} SharedImage;

static GHashTable *photos;
static guint pending_landing;
static char *return_photo;

static gboolean paint_shared_image(GtkWidget *w, cairo_t *cr, gpointer data) {
    SharedImage *image = data;
    if (!image->photo) return FALSE;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double source_w = gdk_pixbuf_get_width(image->photo), source_h = gdk_pixbuf_get_height(image->photo);
    double scale = image->cover ? MAX(width / source_w, height / source_h)
                                : MIN(width / source_w, height / source_h);
    rounded(cr, width, height, image->radius);
    cairo_clip(cr);
    cairo_translate(cr, (width - source_w * scale) / 2, (height - source_h * scale) / 2);
    cairo_scale(cr, scale, scale);
    gdk_cairo_set_source_pixbuf(cr, image->photo, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
    cairo_paint(cr);
    return FALSE;
}

static GtkWidget *shared_image(void) {
    GtkWidget *w = gtk_drawing_area_new();
    SharedImage *image = g_new0(SharedImage, 1);
    g_object_set_data_full(G_OBJECT(w), "image", image, g_free);
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    g_signal_connect(w, "draw", G_CALLBACK(paint_shared_image), image);
    return w;
}

static void shared_picture(GtkWidget *w, int i) {
    const unsigned char *bytes = ex_asset_data(i);
    if (!ex_visible(i) || !bytes || !ex_asset_size(i)) return;
    if (!photos) photos = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_object_unref);
    GdkPixbuf *photo = g_hash_table_lookup(photos, bytes);
    if (!photo) {
        GInputStream *stream = g_memory_input_stream_new_from_data(bytes, ex_asset_size(i), NULL);
        photo = gdk_pixbuf_new_from_stream(stream, NULL, NULL);
        g_object_unref(stream);
        if (!photo) return;
        g_hash_table_insert(photos, (gpointer)bytes, photo);
    }
    SharedImage *image = g_object_get_data(G_OBJECT(w), "image");
    if (image->photo != photo) {
        image->photo = photo;
        image->radius = pixels(property(i, "border-radius"));
        image->cover = !strcmp(property(i, "object-fit"), "cover");
        gtk_widget_queue_draw(w);
    }
}

static GtkWidget *shared_row(int i, int row) {
    int root = i + 1;
    GtkWidget *button = gtk_button_new(), *image = shared_image(), *title = make_widget(root + 2);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, ex_gap(root));
    style_record(button, root);
    style_record(image, root + 1);
    style_record(title, root + 2);
    shared_picture(image, root + 1);
    gtk_widget_set_size_request(image, ex_width(root + 1), ex_height(root + 1));
    gtk_widget_set_valign(title, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(button), box);
    gtk_box_pack_start(GTK_BOX(box), image, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), title, TRUE, TRUE, 0);
    atk_object_set_name(gtk_widget_get_accessible(button), ex_label(root));
    g_object_set_data(G_OBJECT(button), "row", GINT_TO_POINTER(row));
    g_signal_connect(button, "clicked", G_CALLBACK(press_record), GINT_TO_POINTER(i));
    return button;
}

static void shared_layout(GtkWidget *w, int i) {
    if (ex_height(i)) {
        gtk_widget_set_vexpand(w, FALSE);
        gtk_widget_set_valign(w, GTK_ALIGN_START);
    }
    if (GTK_IS_FLOW_BOX(w) && ex_parent(i + 1) == i) {
        double basis = number(property(i + 1, "flex-basis"), 100);
        int columns = basis > 0 ? CLAMP((int)(100 / basis), 1, 10) : 1;
        gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(w), TRUE);
        gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(w), columns);
        gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(w), columns);
        gtk_widget_set_valign(w, GTK_ALIGN_START);
    }
    if (!strcmp(ex_role(i), "tablist") && GTK_IS_SCROLLED_WINDOW(w)) {
        gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(w), TRUE);
        GtkWidget *tabs = widgets[i];
        gtk_style_context_remove_class(gtk_widget_get_style_context(tabs), "tab-bar");
        gtk_box_set_homogeneous(GTK_BOX(tabs), FALSE);
        gtk_widget_set_halign(tabs, GTK_ALIGN_START);
    }
    if (!strcmp(property(i, "align-self"), "flex-start")) gtk_widget_set_halign(w, GTK_ALIGN_START);
    if (GTK_IS_SCROLLED_WINDOW(w)) {
        GtkWidget *viewport = gtk_bin_get_child(GTK_BIN(w));
        if (GTK_IS_VIEWPORT(viewport)) {
            GtkCssProvider *clear = gtk_css_provider_new();
            gtk_css_provider_load_from_data(clear, "viewport {background:transparent;}", -1, NULL);
            gtk_style_context_add_provider(gtk_widget_get_style_context(viewport), GTK_STYLE_PROVIDER(clear),
                                            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
            g_object_unref(clear);
        }
    }
    if (GTK_IS_BUTTON(w) && ex_rich_button(i)) {
        GtkWidget *box = gtk_bin_get_child(GTK_BIN(w));
        if (!strcmp(property(i, "flex-direction"), "column"))
            gtk_orientable_set_orientation(GTK_ORIENTABLE(box), GTK_ORIENTATION_VERTICAL);
        gtk_widget_set_halign(box, GTK_ALIGN_FILL);
    }
    if (!strcmp(property(i, "justify-content"), "center") && GTK_IS_BOX(w)) {
        if (ex_kind(i) == EX_ROW) gtk_widget_set_halign(w, GTK_ALIGN_CENTER);
        else gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    }
    if (GTK_IS_LABEL(w) && *property(i, "line-clamp")) {
        gtk_label_set_ellipsize(GTK_LABEL(w), PANGO_ELLIPSIZE_END);
        gtk_label_set_lines(GTK_LABEL(w), pixels(property(i, "line-clamp")));
    }
    if (GTK_IS_LABEL(w) && !strcmp(property(i, "text-align"), "center"))
        gtk_label_set_justify(GTK_LABEL(w), GTK_JUSTIFY_CENTER);
}

static void move_portal(int i, const char *id) {
    GtkWidget *target = NULL, *content = widgets[i];
    for (int j = 0; j < ex_count(); ++j)
        if (widgets[j] && ex_visible(j) && !strcmp(ex_dom_id(j), id)) {
            target = widgets[j];
            break;
        }
    GtkWidget *old = gtk_widget_get_parent(content);
    if (target && target != old && GTK_IS_BOX(target)) {
        g_object_ref(content);
        gtk_container_remove(GTK_CONTAINER(old), content);
        gtk_box_pack_start(GTK_BOX(target), content, TRUE, TRUE, 0);
        g_object_unref(content);
    }
    gtk_widget_set_visible(content, target && ex_visible(i));
}

static void shared_scroll(const char *args) {
    static Document doc;
    const Json *request = json_read(&doc, args, strlen(args));
    const char *key = json_text(json_member(request, "key"));
    const char *id = json_text(json_member(request, "id"));
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || !ex_list_end(i) || strcmp(ex_dom_id(i), id)) continue;
        RecordList *list = g_object_get_data(G_OBJECT(widgets[i]), "records");
        for (int row = 0; row < list->count; ++row) {
            if (strcmp(ex_list_key(i, row), key)) continue;
            int top = ex_list_offset(i, row), bottom = ex_list_offset(i, row + 1);
            if (top < list->offset) scroll_list_to(list, top);
            else if (bottom > list->offset + list->height) scroll_list_to(list, bottom - list->height);
            return;
        }
    }
}

static gboolean land_photo(gpointer data) {
    GtkWidget *w = data;
    pending_landing = 0;
    GtkWidget *scroll = gtk_widget_get_ancestor(w, GTK_TYPE_SCROLLED_WINDOW);
    if (scroll && gtk_widget_is_visible(w)) {
        GtkWidget *port = gtk_bin_get_child(GTK_BIN(scroll)), *body = gtk_bin_get_child(GTK_BIN(port));
        GtkAdjustment *bar = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
        int top;
        gtk_container_check_resize(GTK_CONTAINER(gtk_widget_get_toplevel(w)));
        if (gtk_widget_translate_coordinates(w, body, 0, 0, NULL, &top))
            gtk_adjustment_clamp_page(bar, top, top + gtk_widget_get_allocated_height(w));
    }
    return G_SOURCE_REMOVE;
}

static void update_shared(void) {
    bool detail = false;
    GtkWidget *landing = NULL;
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i)) continue;
        const char *target = property(i, "portal");
        if (*target) move_portal(i, target);
        if (ex_absolute(i) && ex_parent(i) > 0) detail = true;
        const char *name = property(i, "sharedElement");
        if (!*name || strcmp(ex_tag(i), "image")) continue;
        if (!strcmp(property(i, "object-fit"), "contain")) {
            if (g_strcmp0(return_photo, name)) {
                g_free(return_photo);
                return_photo = g_strdup(name);
            }
        } else if (!g_strcmp0(return_photo, name)) landing = widgets[i];
    }
    for (int i = 0; i < ex_count(); ++i)
        if (widgets[i] && ex_visible(i) && !strcmp(ex_role(i), "tablist")) {
            GtkWidget *frame = g_object_get_data(G_OBJECT(widgets[i]), "frame");
            gtk_widget_set_visible(frame ? frame : widgets[i], !detail);
        }
    if (landing) {
        if (pending_landing) g_source_remove(pending_landing);
        pending_landing = g_idle_add_full(G_PRIORITY_DEFAULT, land_photo, landing, NULL);
        g_clear_pointer(&return_photo, g_free);
    }
    while (*ex_effect_kind()) {
        if (!strcmp(ex_effect_kind(), "scrollIntoView")) shared_scroll(ex_effect_args());
        ex_effect_pop();
    }
}

static void stop_shared(void) {
    if (pending_landing) g_source_remove(pending_landing);
    g_free(return_photo);
    if (photos) g_hash_table_unref(photos);
}

#ifdef EX_GTK_TEST
double portal_position(GtkWidget *w, guint *generation) {
    for (guint j = 0; j < portal_players->len; ++j) {
        Player *ctx = g_ptr_array_index(portal_players, j);
        if (ctx->canvas != w) continue;
        *generation = ctx->mounts;
        return ctx->frame ? ctx->position : -1;
    }
    return -1;
}
#endif
