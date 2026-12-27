// Web Mercator map with a bounded, asynchronous tile cache. Read the
// same marker objects and tile settings as the @exact/maps web module.
#include <curl/curl.h>
#include <glib/gstdio.h>
#include <time.h>

#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

enum { TILE = 256, MAX_PINS = 64, MAX_TILES = 96 };
typedef struct {
    int x, y, z;
    guint used;
    gint64 retry;
    GdkPixbuf *image;
    bool busy;
} Tile;

typedef struct {
    GtkWidget *button;
    const Json *badge;
    const char *id, *title, *label;
    double latitude, longitude, order;
    bool active;
} StorePin;

static struct {
    int node, count, pending;
    GtkWidget *layer, *canvas, *zoom_in, *zoom_out;
    StorePin pins[MAX_PINS];
    Document markers;
    double latitude, longitude, zoom, max_zoom, prop_lat, prop_lon, prop_zoom;
    double drag_x, drag_y, pinch_start;
    bool pressed, moved, closing, osm;
    guint rest, frame;
    GCancellable *cancel;
    GHashTable *tiles;
} atlas;

static void free_tile(gpointer data) {
    Tile *tile = data;
    g_clear_object(&tile->image);
    g_free(tile);
}

#ifndef EX_GTK_TEST
static size_t read_tile(char *data, size_t size, size_t count, void *target) {
    GByteArray *bytes = target;
    if (!size || count > (1024 * 1024 - bytes->len) / size) return 0;
    g_byte_array_append(bytes, (guint8 *)data, size * count);
    return size * count;
}

static int stop_tile(void *cancel, curl_off_t total, curl_off_t done, curl_off_t up, curl_off_t sent) {
    (void)total;
    (void)done;
    (void)up;
    (void)sent;
    return g_cancellable_is_cancelled(cancel);
}

static GdkPixbuf *decode_tile(const char *png, size_t n) {
    // Limit dimensions as well as the encoded byte count.
    if (n < 24 || n > 1024 * 1024 || memcmp(png, "\211PNG\r\n\032\n\0\0\0\rIHDR\0\0\1\0\0\0\1\0", 24))
        return NULL;
    GInputStream *stream = g_memory_input_stream_new_from_data(png, n, NULL);
    GdkPixbuf *pixels = gdk_pixbuf_new_from_stream(stream, NULL, NULL);
    g_object_unref(stream);
    return pixels;
}

static GdkPixbuf *fetch_tile(const Tile *tile, GCancellable *cancel) {
    GdkPixbuf *pixels = NULL;
    char *name = g_strdup_printf("%d-%d-%d.png", tile->z, tile->x, tile->y);
    char *dir = g_build_filename(g_get_user_cache_dir(), "exact", "osm", NULL);
    char *path = g_build_filename(dir, name, NULL);
    GStatBuf file;
    char *png = NULL;
    gsize n = 0;
    // Keep ordinary OSM tiles for at least a week and retain stale
    // tiles when offline. Do not request areas outside the viewport.
    if (!g_stat(path, &file) && file.st_size < 1024 * 1024 &&
        g_file_get_contents(path, &png, &n, NULL)) {
        pixels = decode_tile(png, n);
        g_free(png);
    }
    if ((!pixels || time(NULL) - file.st_mtime >= 7 * 86400) && !g_cancellable_is_cancelled(cancel)) {
        GByteArray *body = g_byte_array_new();
        char *url = g_strdup_printf("https://tile.openstreetmap.org/%d/%d/%d.png", tile->z, tile->x, tile->y);
        CURL *curl = curl_easy_init();
        long status = 0;
        if (curl && curl_easy_setopt(curl, CURLOPT_URL, url) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_USERAGENT, "ExactMapDemo/1.0 (Linux GTK; com.exact.mapdemo)") == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, read_tile) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, body) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stop_tile) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_XFERINFODATA, cancel) == CURLE_OK &&
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L) == CURLE_OK &&
            curl_easy_perform(curl) == CURLE_OK &&
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status) == CURLE_OK && status == 200) {
            GdkPixbuf *next = decode_tile((const char *)body->data, body->len);
            if (next) {
                g_clear_object(&pixels);
                pixels = next;
                if (!g_mkdir_with_parents(dir, 0700))
                    g_file_set_contents(path, (const char *)body->data, body->len, NULL);
            }
        }
        curl_easy_cleanup(curl);
        g_free(url);
        g_byte_array_unref(body);
    }
    g_free(path);
    g_free(dir);
    g_free(name);
    return pixels;
}
#endif

static void load_tile(GTask *task, gpointer source, gpointer data, GCancellable *cancel) {
    (void)source;
#ifdef EX_GTK_TEST
    (void)data;
    (void)cancel;
    // Synthetic local tiles as in the module's plain-tile agent mode.
    GdkPixbuf *image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, TILE, TILE);
    gdk_pixbuf_fill(image, 0xe8ecefff);
#else
    GdkPixbuf *image = fetch_tile(data, cancel);
#endif
    g_task_return_pointer(task, image, image ? g_object_unref : NULL);
}

static void tile_loaded(GObject *source, GAsyncResult *result, gpointer data) {
    (void)source;
    Tile *tile = data;
    tile->image = g_task_propagate_pointer(G_TASK(result), NULL);
    tile->busy = false;
    tile->retry = g_get_monotonic_time() + G_USEC_PER_SEC * 60;
    --atlas.pending;
    if (!atlas.closing) gtk_widget_queue_draw(atlas.canvas);
}

static GdkPixbuf *visible_tile(int z, int x, int y) {
    char key[64];
    g_snprintf(key, sizeof key, "%d/%d/%d", z, x, y);
    Tile *tile = g_hash_table_lookup(atlas.tiles, key);
    if (tile) tile->used = atlas.frame;
    if (tile && (tile->image || tile->busy || tile->retry > g_get_monotonic_time())) return tile->image;
    if (!atlas.osm || atlas.pending >= 2 || atlas.closing) return NULL;
    if (!tile && g_hash_table_size(atlas.tiles) >= MAX_TILES) {
        GHashTableIter iter;
        g_hash_table_iter_init(&iter, atlas.tiles);
        gpointer value, name, oldest = NULL;
        guint first = atlas.frame;
        while (g_hash_table_iter_next(&iter, &name, &value)) {
            Tile *candidate = value;
            if (!candidate->busy && candidate->used < first) {
                oldest = name;
                first = candidate->used;
            }
        }
        if (!oldest) return NULL;
        g_hash_table_remove(atlas.tiles, oldest);
    }
    if (!tile) {
        tile = g_new0(Tile, 1);
        *tile = (Tile){.x = x, .y = y, .z = z, .used = atlas.frame};
        g_hash_table_insert(atlas.tiles, g_strdup(key), tile);
    }
    tile->busy = true;
    ++atlas.pending;
    GTask *task = g_task_new(NULL, atlas.cancel, tile_loaded, tile);
    g_task_set_task_data(task, tile, NULL);
    g_task_run_in_thread(task, load_tile);
    g_object_unref(task);
    return NULL;
}

static double mercator_x(double longitude) {
    return (longitude + 180) / 360;
}

static double mercator_y(double latitude) {
    double s = sin(CLAMP(latitude, -85.05, 85.05) * G_PI / 180);
    return .5 - log((1 + s) / (1 - s)) / (4 * G_PI);
}

static PangoLayout *map_text(GtkWidget *widget, const char *text, int size, bool heavy) {
    PangoLayout *layout = gtk_widget_create_pango_layout(widget, text);
    PangoFontDescription *font = pango_font_description_new();
    pango_font_description_set_family(font, "sans-serif");
    if (heavy) pango_font_description_set_weight(font, PANGO_WEIGHT_SEMIBOLD);
    pango_font_description_set_absolute_size(font, size * PANGO_SCALE);
    pango_layout_set_font_description(layout, font);
    pango_font_description_free(font);
    return layout;
}

static void map_ink(cairo_t *cr, const char *name, const char *fallback) {
    GdkRGBA color;
    if (!paint_color(atlas.node, name, &color)) paint_color(atlas.node, fallback, &color);
    gdk_cairo_set_source_rgba(cr, &color);
}

static gboolean paint_tiles(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)data;
    ++atlas.frame;
    int width = gtk_widget_get_allocated_width(widget), height = gtk_widget_get_allocated_height(widget);
    int z = round(atlas.zoom), side = 1 << z;
    double size = TILE * exp2(atlas.zoom - z);
    double x = width * .5 - mercator_x(atlas.longitude) * size * side;
    double y = height * .5 - mercator_y(atlas.latitude) * size * side;
    map_ink(cr, "#dfe6ea", "");
    cairo_paint(cr);
    for (int j = MAX(0, (int)floor(-y / size)); j < side && y + size * j < height; ++j)
        for (int i = floor(-x / size); x + size * i < width; ++i) {
            GdkPixbuf *image = visible_tile(z, ((i % side) + side) % side, j);
            if (!image) continue;
            cairo_save(cr);
            cairo_translate(cr, x + size * i, y + size * j);
            cairo_scale(cr, size / TILE, size / TILE);
            gdk_cairo_set_source_pixbuf(cr, image, 0, 0);
            cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
            cairo_rectangle(cr, 0, 0, TILE, TILE);
            cairo_fill(cr);
            cairo_restore(cr);
        }
    return FALSE;
}

static void badge_ink(cairo_t *cr, StorePin *pin, const char *key, const char *normal, const char *active) {
    const Json *palette = pin->active ? json_member(pin->badge, "selected") : pin->badge;
    map_ink(cr, json_text(json_member(palette, key)), pin->active ? active : normal);
}

static gboolean paint_pin(GtkWidget *button, cairo_t *cr, gpointer data) {
    StorePin *pin = data;
    int width = gtk_widget_get_allocated_width(button), height = gtk_widget_get_allocated_height(button);
    int left, top;
    if (gtk_widget_translate_coordinates(atlas.canvas, button, 0, 0, &left, &top)) {
        cairo_rectangle(cr, left, top, gtk_widget_get_allocated_width(atlas.canvas), gtk_widget_get_allocated_height(atlas.canvas));
        cairo_clip(cr);
    }
    cairo_translate(cr, width / 2., height / 2.);
    if (*pin->label) {
        PangoLayout *label = map_text(button, pin->label, 13, true);
        int w, h;
        pango_layout_get_pixel_size(label, &w, &h);
        double size = w + 22;
        if (pin->active) cairo_scale(cr, 1.06, 1.06);
        cairo_translate(cr, -size / 2, -14);
        rounded(cr, size, 28, 14);
        badge_ink(cr, pin, "backgroundColor", "light-dark(#ffffff, #1f242c)", "light-dark(#15171c, #ffffff)");
        cairo_fill_preserve(cr);
        bool accent = pin->active && json_member(pin->badge, "selected");
        if (accent || gtk_widget_has_visible_focus(button))
            map_ink(cr, "light-dark(#0a66ff, #60a5fa)", "");
        else badge_ink(cr, pin, "borderColor", "light-dark(#00000024, #ffffff33)", "light-dark(#15171c, #ffffff)");
        cairo_set_line_width(cr, accent || gtk_widget_has_visible_focus(button) ? 2 : 1);
        cairo_stroke(cr);
        badge_ink(cr, pin, "color", "light-dark(#15171c, #f5f7fa)", "light-dark(#ffffff, #15171c)");
        cairo_move_to(cr, 11, (28 - h) * .5);
        pango_cairo_show_layout(cr, label);
        g_object_unref(label);
    } else {
        cairo_save(cr);
        cairo_scale(cr, (pin->active ? 32 : 26) / 28., (pin->active ? 42 : 34) / 38.);
        cairo_translate(cr, -14, -38);
        cairo_move_to(cr, 14, 37);
        cairo_curve_to(cr, 14, 37, 27, 22, 27, 13.5);
        cairo_arc_negative(cr, 14, 13.5, 13, 0, -G_PI);
        cairo_curve_to(cr, 1, 22, 14, 37, 14, 37);
        map_ink(cr, pin->active ? "#c22a1f" : "#ea4335", "");
        cairo_fill_preserve(cr);
        map_ink(cr, gtk_widget_has_visible_focus(button) ? "#0a66ff" : "#ffffff", "");
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
        cairo_arc(cr, 14, 13.5, 4.5, 0, 2 * G_PI);
        cairo_fill(cr);
        cairo_restore(cr);
        PangoLayout *label = map_text(button, pin->title, 12, true);
        int w;
        pango_layout_get_pixel_size(label, &w, NULL);
        cairo_move_to(cr, -w * .5, 0);
        pango_cairo_layout_path(cr, label);
        map_ink(cr, "#ffffff", "");
        cairo_set_line_width(cr, 2);
        cairo_stroke_preserve(cr);
        map_ink(cr, "#15171c", "");
        cairo_fill(cr);
        g_object_unref(label);
    }
    return TRUE;
}

static gboolean pin_position(GtkOverlay *layer, GtkWidget *child, GdkRectangle *rect, gpointer data) {
    (void)data;
    StorePin *pin = g_object_get_data(G_OBJECT(child), "map-pin");
    if (!pin) return FALSE;
    double x = mercator_x(pin->longitude) - mercator_x(atlas.longitude);
    double y = mercator_y(pin->latitude) - mercator_y(atlas.latitude);
    double size = TILE * exp2(atlas.zoom);
    int width = gtk_widget_get_allocated_width(GTK_WIDGET(layer));
    int height = gtk_widget_get_allocated_height(GTK_WIDGET(layer));
    PangoLayout *layout = map_text(child, *pin->label ? pin->label : pin->title, *pin->label ? 13 : 12, true);
    int label;
    pango_layout_get_pixel_size(layout, &label, NULL);
    g_object_unref(layout);
    rect->width = MAX(44, label + (*pin->label ? 36 : 6));
    rect->height = *pin->label ? 44 : 88;
    rect->x = round((width - rect->width) * .5 + (x - round(x)) * size);
    rect->y = round((height - rect->height) * .5 + y * size);
    // Keep off-screen child windows within the native coordinate range.
    if (rect->x < -rect->width || rect->x > width || rect->y < -rect->height || rect->y > height)
        rect->x = rect->y = -MAX(rect->width, rect->height);
    return TRUE;
}

static void select_pin(const char *id) {
    if (strcmp(id, property(atlas.node, "selected")) && ex_event(atlas.node, EX_CHANGE, id)) refresh();
}

static void pick_pin(GtkWidget *w, gpointer data) {
    (void)w;
    StorePin *pin = data;
    select_pin(pin->id);
}

static int compare_pins(const void *a, const void *b) {
    const StorePin *x = *(StorePin *const *)a, *y = *(StorePin *const *)b;
    if (x->active != y->active) return x->active ? 1 : -1;
    if (x->order != y->order) return x->order > y->order ? 1 : -1;
    return (int)(x - y);
}

static void map_pins(int i) {
    const char *markers = property(i, "markers");
    const Json *list = json_read(&atlas.markers, markers, strlen(markers));
    int n = list && list->kind == J_ARRAY ? MIN(MAX_PINS, json_count(list)) : 0;
    for (int j = n; j < atlas.count; ++j) {
        gtk_widget_destroy(atlas.pins[j].button);
        atlas.pins[j].button = NULL;
    }
    atlas.count = n;
    StorePin *order[MAX_PINS];
    for (int j = 0; j < n; ++j) {
        const Json *record = json_item(list, j);
        StorePin *pin = &atlas.pins[j];
        order[j] = pin;
        pin->id = json_text(json_member(record, "id"));
        pin->title = json_text(json_member(record, "title"));
        pin->latitude = json_num(json_member(record, "latitude"));
        pin->longitude = json_num(json_member(record, "longitude"));
        pin->badge = json_member(record, "badge");
        pin->label = json_text(json_member(pin->badge, "label"));
        pin->order = json_num(json_member(record, "zIndex"));
        pin->active = !strcmp(pin->id, property(i, "selected"));
        if (!pin->button) {
            pin->button = gtk_button_new();
            g_object_set_data(G_OBJECT(pin->button), "map-pin", pin);
            g_signal_connect(pin->button, "draw", G_CALLBACK(paint_pin), pin);
            g_signal_connect(pin->button, "clicked", G_CALLBACK(pick_pin), pin);
            gtk_overlay_add_overlay(GTK_OVERLAY(atlas.layer), pin->button);
            gtk_widget_show(pin->button);
        }
        set_id(pin->button, pin->id);
        char *caption = g_strconcat(*pin->title ? pin->title : pin->id,
                                    *pin->label ? ", " : "", pin->label, NULL);
        atk_object_set_name(gtk_widget_get_accessible(pin->button), caption);
        g_free(caption);
    }
    qsort(order, n, sizeof *order, compare_pins);
    for (int j = 0; j < n; ++j) {
        gtk_overlay_reorder_overlay(GTK_OVERLAY(atlas.layer), order[j]->button, j);
        gtk_widget_queue_draw(order[j]->button);
    }
}

static void position_map(void) {
    gtk_widget_set_sensitive(atlas.zoom_in, atlas.zoom < atlas.max_zoom);
    gtk_widget_set_sensitive(atlas.zoom_out, atlas.zoom > 1);
    gtk_widget_queue_allocate(atlas.layer);
    gtk_widget_queue_draw(atlas.canvas);
}

static void update_map(int i) {
    // Only a changed camera prop replaces the corresponding panned value.
    double lat = number(property(i, "latitude"), 0), lon = number(property(i, "longitude"), 0);
    double zoom = number(property(i, "zoomLevel"), 1);
    if (lat != atlas.prop_lat) atlas.latitude = atlas.prop_lat = lat;
    if (lon != atlas.prop_lon) atlas.longitude = atlas.prop_lon = lon;
    if (zoom != atlas.prop_zoom) {
        atlas.prop_zoom = zoom;
        atlas.zoom = CLAMP(zoom, 1, atlas.max_zoom);
    }
    map_pins(i);
    position_map();
}

static gboolean report_camera(gpointer data) {
    (void)data;
    atlas.rest = 0;
    char lat[64], lon[64], zoom[64], json[256];
    g_ascii_formatd(lat, sizeof lat, "%.6f", atlas.latitude);
    g_ascii_formatd(lon, sizeof lon, "%.6f", atlas.longitude);
    g_ascii_formatd(zoom, sizeof zoom, "%.3f", atlas.zoom);
    g_snprintf(json, sizeof json, "{\"latitude\":%s,\"longitude\":%s,\"zoom\":%s}", lat, lon, zoom);
    if (ex_event(atlas.node, EX_MOVEEND, json)) refresh();
    return G_SOURCE_REMOVE;
}

static void camera_rest(void) {
    if (atlas.rest) g_source_remove(atlas.rest);
    atlas.rest = g_timeout_add(250, report_camera, NULL);
}

static void move_map(double dx, double dy) {
    double world = TILE * exp2(atlas.zoom);
    double x = mercator_x(atlas.longitude) + dx / world;
    double y = mercator_y(atlas.latitude) + dy / world;
    atlas.longitude = (x - floor(x)) * 360 - 180;
    atlas.latitude = 180 / G_PI * atan(sinh(G_PI * (1 - 2 * CLAMP(y, 0., 1.))));
    position_map();
}

static void zoom_map(double amount, double x, double y) {
    double before = atlas.zoom;
    atlas.zoom = CLAMP(before + amount, 1, atlas.max_zoom);
    double delta = exp2(atlas.zoom - before) - 1;
    move_map(x * delta, y * delta);
    camera_rest();
}

static void zoom_clicked(GtkWidget *button, gpointer data) {
    (void)data;
    zoom_map(button == atlas.zoom_in ? 1 : -1, 0, 0);
}

static gboolean map_key(GtkWidget *w, GdkEventKey *event, gpointer data) {
    (void)w;
    (void)data;
    switch (event->keyval) {
    case GDK_KEY_Left: move_map(-80, 0); break;
    case GDK_KEY_Right: move_map(80, 0); break;
    case GDK_KEY_Up: move_map(0, -80); break;
    case GDK_KEY_Down: move_map(0, 80); break;
    case GDK_KEY_equal:
    case GDK_KEY_plus: zoom_map(1, 0, 0); return TRUE;
    case GDK_KEY_minus:
    case GDK_KEY_underscore: zoom_map(-1, 0, 0); return TRUE;
    default: return FALSE;
    }
    camera_rest();
    return TRUE;
}

static gboolean map_pointer(GtkWidget *widget, GdkEventButton *event, gpointer data) {
    (void)data;
    if (event->button != GDK_BUTTON_PRIMARY) return FALSE;
    if (event->type == GDK_BUTTON_RELEASE) {
        if (atlas.pressed && !atlas.moved) select_pin("");
        if (atlas.moved) camera_rest();
        atlas.pressed = false;
    } else {
        gtk_widget_grab_focus(widget);
        atlas.pressed = true;
        atlas.moved = false;
        atlas.drag_x = event->x;
        atlas.drag_y = event->y;
    }
    return TRUE;
}

static gboolean map_drag(GtkWidget *widget, GdkEventMotion *event, gpointer data) {
    (void)widget;
    (void)data;
    if (!atlas.pressed || !(event->state & GDK_BUTTON1_MASK)) return FALSE;
    double dx = event->x - atlas.drag_x, dy = event->y - atlas.drag_y;
    if (dx || dy) atlas.moved = true;
    atlas.drag_x = event->x;
    atlas.drag_y = event->y;
    move_map(-dx, -dy);
    return TRUE;
}

static gboolean map_scroll(GtkWidget *widget, GdkEventScroll *event, gpointer data) {
    (void)data;
    double amount = 0;
    if (event->direction == GDK_SCROLL_UP) amount = 1;
    if (event->direction == GDK_SCROLL_DOWN) amount = -1;
    if (event->direction == GDK_SCROLL_SMOOTH) amount = -.2 * event->delta_y;
    if (!amount) return FALSE;
    zoom_map(amount, event->x - gtk_widget_get_allocated_width(widget) * .5,
             event->y - gtk_widget_get_allocated_height(widget) * .5);
    return TRUE;
}

static void pinch_begin(GtkGesture *zoom, GdkEventSequence *sequence, gpointer data) {
    (void)zoom;
    (void)sequence;
    (void)data;
    atlas.pinch_start = atlas.zoom;
}

static void pinch_zoom(GtkGestureZoom *zoom, double scale, gpointer data) {
    (void)zoom;
    (void)data;
    if (scale > 0) zoom_map(atlas.pinch_start + log2(scale) - atlas.zoom, 0, 0);
}

static void map_style(GtkWidget *w, const char *css) {
    GtkCssProvider *style = gtk_css_provider_new();
    gtk_css_provider_load_from_data(style, css, -1, NULL);
    gtk_style_context_add_provider(gtk_widget_get_style_context(w), GTK_STYLE_PROVIDER(style),
                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    g_object_unref(style);
}

static GtkWidget *zoom_button(const char *label, const char *id, const char *name) {
    GtkWidget *w = gtk_button_new_with_label(label);
    set_id(w, id);
    atk_object_set_name(gtk_widget_get_accessible(w), name);
    map_style(w, "* { padding: 0; min-height: 0; font-size: 18px; font-weight: 600;"
                 "border-radius: 4px; border: 1px solid #d5d9de; color: #15171c; background: white; }");
    gtk_widget_set_size_request(w, 32, 32);
    g_signal_connect(w, "clicked", G_CALLBACK(zoom_clicked), NULL);
    return w;
}

static GtkWidget *map_widget(int i) {
    atlas.node = i;
    atlas.tiles = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, free_tile);
    atlas.cancel = g_cancellable_new();
    atlas.layer = gtk_overlay_new();
    atlas.canvas = gtk_drawing_area_new();
    set_id(atlas.canvas, "map-tiles");
    gtk_widget_set_can_focus(atlas.canvas, TRUE);
    gtk_widget_set_hexpand(atlas.canvas, TRUE);
    gtk_widget_set_vexpand(atlas.canvas, TRUE);
    gtk_container_add(GTK_CONTAINER(atlas.layer), atlas.canvas);
    gtk_widget_add_events(atlas.canvas, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                          GDK_BUTTON1_MOTION_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK | GDK_TOUCH_MASK);
    g_signal_connect(atlas.layer, "get-child-position", G_CALLBACK(pin_position), NULL);
    g_signal_connect(atlas.canvas, "draw", G_CALLBACK(paint_tiles), NULL);
    g_signal_connect(atlas.canvas, "button-press-event", G_CALLBACK(map_pointer), NULL);
    g_signal_connect(atlas.canvas, "button-release-event", G_CALLBACK(map_pointer), NULL);
    g_signal_connect(atlas.canvas, "motion-notify-event", G_CALLBACK(map_drag), NULL);
    g_signal_connect(atlas.canvas, "scroll-event", G_CALLBACK(map_scroll), NULL);
    g_signal_connect(atlas.canvas, "key-press-event", G_CALLBACK(map_key), NULL);
    GtkGesture *zoom = gtk_gesture_zoom_new(atlas.canvas);
    g_signal_connect(zoom, "begin", G_CALLBACK(pinch_begin), NULL);
    g_signal_connect(zoom, "scale-changed", G_CALLBACK(pinch_zoom), NULL);
    g_object_set_data_full(G_OBJECT(atlas.canvas), "pinch-zoom", zoom, g_object_unref);

    const char *config = ex_map_config();
    const Json *settings = json_read(&atlas.markers, config, strlen(config));
    const char *tiles = json_text(json_member(settings, "tiles"));
    atlas.osm = !strcmp(tiles, "https://tile.openstreetmap.org/{z}/{x}/{y}.png");
    atlas.max_zoom = CLAMP(json_num(json_member(settings, "maxZoom")), 1, 19);
    const char *credit = json_text(json_member(settings, "attribution"));
    GtkWidget *byline = gtk_label_new(credit);
    set_id(byline, "map-attribution");
    gtk_widget_set_halign(byline, GTK_ALIGN_END);
    gtk_widget_set_valign(byline, GTK_ALIGN_END);
    map_style(byline, "* { font-size: 11px; background: rgba(255,255,255,0.8); color: #333; padding: 2px 6px; }");
    gtk_overlay_add_overlay(GTK_OVERLAY(atlas.layer), byline);

    GtkWidget *controls = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(controls, GTK_ALIGN_START);
    gtk_widget_set_valign(controls, GTK_ALIGN_END);
    gtk_widget_set_margin_start(controls, 10);
    gtk_widget_set_margin_bottom(controls, 10);
    atlas.zoom_in = zoom_button("+", "map-zoom-in", "Zoom in");
    atlas.zoom_out = zoom_button("−", "map-zoom-out", "Zoom out");
    gtk_container_add(GTK_CONTAINER(controls), atlas.zoom_in);
    gtk_container_add(GTK_CONTAINER(controls), atlas.zoom_out);
    gtk_overlay_add_overlay(GTK_OVERLAY(atlas.layer), controls);
    return atlas.layer;
}

static void stop_map(void) {
    if (!atlas.layer) return;
    atlas.closing = true;
    if (atlas.rest) g_source_remove(atlas.rest);
    g_cancellable_cancel(atlas.cancel);
    while (atlas.pending) g_main_context_iteration(NULL, TRUE);
    g_object_unref(atlas.cancel);
    g_hash_table_destroy(atlas.tiles);
}
