// Stocktake stores only the private C23 inventory. The Contract owns the
// count, ordering and validation rules. The host owns atomic publication.
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <glib/gstdio.h>
#include <gmodule.h>

static char *stock_folder;
static const char stock_name[] = "stock-c23.json";

static int stock_read(int dir, char *out, int capacity) {
    int fd = openat(dir, stock_name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        if (errno != ENOENT) return -1;
        memcpy(out, "[]", 3);
        return 2;
    }
    struct stat sb;
    int n = 0;
    if (fstat(fd, &sb) || !S_ISREG(sb.st_mode) || sb.st_uid != geteuid() ||
        sb.st_size <= 0 || sb.st_size >= capacity) n = -1;
    while (n >= 0 && n < sb.st_size) {
        ssize_t k = read(fd, out + n, sb.st_size - n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) n = -1;
        else n += k;
    }
    close(fd);
    if (n >= 0) out[n] = 0;
    return n;
}

static bool stock_write(int dir, const char *text) {
    char *tmp = g_uuid_string_random();
    int fd = openat(dir, tmp, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) {
        g_free(tmp);
        return false;
    }
    size_t left = strlen(text);
    while (left) {
        ssize_t n = write(fd, text, left);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        text += n;
        left -= n;
    }
    bool ok = !left && !fsync(fd);
    if (close(fd)) ok = false;
    if (ok) ok = renameat(dir, tmp, dir, stock_name) == 0;
    if (ok) ok = fsync(dir) == 0;
    else unlinkat(dir, tmp, 0);
    g_free(tmp);
    return ok;
}

static void tally_stock(int i, int token) {
    if (!stock_folder) {
#ifdef EX_GTK_TEST
        stock_folder = g_dir_make_tmp("exact-gtk-stock-XXXXXX", NULL);
#else
        stock_folder = g_build_filename(g_get_user_data_dir(), "exact", "dev.exact.stocktake", NULL);
#endif
    }
    int dir = -1;
    if (stock_folder && !g_mkdir_with_parents(stock_folder, 0700))
        dir = open(stock_folder, O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_RDONLY);
    bool saved = false;
    struct stat sb;
    if (dir >= 0 && !fstat(dir, &sb) && sb.st_uid == geteuid() && !(sb.st_mode & 0022) &&
        !flock(dir, LOCK_EX | LOCK_NB)) {
        char *bytes = g_malloc(65536);
        int n = stock_read(dir, bytes, 65536);
        const char *next = n > 0 ? ex_stock_update(i, token, bytes, n) : "";
        if (*next) saved = !strcmp(bytes, next) || stock_write(dir, next);
        g_free(bytes);
        ex_stock_commit(i, token, saved);
    } else ex_stock_commit(i, token, 0);
    if (dir >= 0) close(dir);
}

// These two small C library interfaces are loaded only by Stocktake.
// The QR image stays on a whole-pixel grid with a four-module quiet zone.
typedef struct { int version, width; unsigned char *data; } StockQR;
typedef struct {
    GModule *encoder, *decoder;
    StockQR *(*encode)(const char *, int, int, int, int);
    void (*release)(StockQR *);
    void *(*input)(int, int);
    int (*append)(void *, int, int, const unsigned char *);
    void (*free_input)(void *);
    StockQR *(*encode_mask)(void *, int);
    void *(*new_scanner)(void);
    void (*free_scanner)(void *);
    void *(*new_image)(void);
    void (*free_image)(void *);
    void (*format)(void *, unsigned long);
    void (*size)(void *, unsigned, unsigned);
    void (*bytes)(void *, const void *, unsigned long, void (*)(void *));
    int (*scan)(void *, void *);
    const void *(*first)(const void *);
    const char *(*data)(const void *);
    unsigned (*length)(const void *);
    void *scanner;
} StockLabels;
static StockLabels labels;

static bool load_symbols(GModule *lib, const char *name, void *target) {
    gpointer function = NULL;
    if (!lib || !g_module_symbol(lib, name, &function)) return false;
    memcpy(target, &function, sizeof function);
    return true;
}

static void start_labels(void) {
    labels.encoder = g_module_open("libqrencode.so.4", G_MODULE_BIND_LOCAL);
    if (!load_symbols(labels.encoder, "QRcode_encodeString", &labels.encode) ||
        !load_symbols(labels.encoder, "QRcode_free", &labels.release))
        labels.encode = NULL;
    if (load_symbols(labels.encoder, "QRinput_new2", &labels.input) &&
        load_symbols(labels.encoder, "QRinput_append", &labels.append) &&
        load_symbols(labels.encoder, "QRinput_free", &labels.free_input))
        load_symbols(labels.encoder, "QRcode_encodeMask", &labels.encode_mask);
    labels.decoder = g_module_open("libzbar.so.0", G_MODULE_BIND_LOCAL);
#define BAR(name, member) load_symbols(labels.decoder, "zbar_" #name, &labels.member)
    if (BAR(image_scanner_create, new_scanner) && BAR(image_scanner_destroy, free_scanner) &&
        BAR(image_create, new_image) && BAR(image_destroy, free_image) &&
        BAR(image_set_format, format) && BAR(image_set_size, size) && BAR(image_set_data, bytes) &&
        BAR(scan_image, scan) && BAR(image_first_symbol, first) && BAR(symbol_get_data, data) &&
        BAR(symbol_get_data_length, length))
        labels.scanner = labels.new_scanner();
#undef BAR
}

static char *scan_gray(const unsigned char *gray, int width, int height) {
    if (!labels.scanner) return NULL;
    void *image = labels.new_image();
    if (!image) return NULL;
    labels.format(image, 0x30303859UL); // ZBar Y800
    labels.size(image, width, height);
    labels.bytes(image, gray, (unsigned long)width * height, NULL);
    char *code = NULL;
    if (labels.scan(labels.scanner, image) > 0) {
        const void *symbol = labels.first(image);
        unsigned n = symbol ? labels.length(symbol) : 0;
        if (n && n <= 4095 && g_utf8_validate(labels.data(symbol), n, NULL))
            code = g_strndup(labels.data(symbol), n);
    }
    labels.free_image(image);
    return code;
}

// Evaluate an ISO QR row or column. Count a 1:1:3:1:1 finder-like pattern
// in both directions, treating the outside of the symbol as clear space.
static int label_line(const unsigned char *p, int n, int stride) {
    int run[177 + 2] = {0}, last = 0, score = 0;
    for (int i = 0; i < n; ++i) {
        if ((p[i * stride] & 1) != (last & 1)) ++last;
        if (++run[last] >= 5) score += run[last] == 5 ? 3 : 1;
    }
    run[0] += n;
    if (last & 1) ++last;
    run[last] += n;
    for (int i = 1; i + 5 <= last; i += 2) {
        int unit = run[i];
        if (run[i + 1] != unit || run[i + 2] != 3 * unit || run[i + 3] != unit ||
            run[i + 4] != unit) continue;
        if (run[i - 1] >= 4 * unit && run[i + 5] >= unit) score += 40;
        if (run[i + 5] >= 4 * unit && run[i - 1] >= unit) score += 40;
    }
    return score;
}

static int label_penalty(StockQR *qr) {
    int n = qr->width, score = 0, dark = 0;
    for (int y = 0; y < n; ++y) {
        const unsigned char *row = qr->data + y * n;
        score += label_line(row, n, 1) + label_line(qr->data + y, n, n);
        for (int x = 0; x < n; ++x) {
            int bit = row[x] & 1;
            dark += bit;
            if (x && y && (row[x - 1] & 1) == bit &&
                (row[x - n] & 1) == bit && (row[x - n - 1] & 1) == bit) score += 3;
        }
    }
    int area = n * n;
    return score + 10 * ((abs(20 * dark - 10 * area) - 1) / area);
}

static void *label_input(const char *code, int level) {
    size_t len = strlen(code);
    int mode = strspn(code, "0123456789") == len ? 0 :
               strspn(code, "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:") == len ? 1 : 2;
    void *in = labels.input(0, level);
    if (in && labels.append(in, mode, (int)len, (const unsigned char *)code)) {
        labels.free_input(in);
        return NULL;
    }
    return in;
}

// Match the module's single-segment encoder. Choose the smallest version
// at level M, then use any spare capacity for stronger error correction.
static StockQR *label_encode(const char *code) {
    if (!labels.encode_mask) return labels.encode(code, 0, 1, 2, 1);
    void *input = label_input(code, 1);
    if (!input) return NULL;
    StockQR *best = labels.encode_mask(input, 0);
    if (!best) {
        labels.free_input(input);
        return NULL;
    }
    for (int level = 3; level > 1; --level) {
        void *candidate = label_input(code, level);
        if (!candidate) continue;
        StockQR *qr = labels.encode_mask(candidate, 0);
        if (qr && qr->width == best->width) {
            labels.free_input(input);
            labels.release(best);
            input = candidate;
            best = qr;
            break;
        }
        labels.free_input(candidate);
        if (qr) labels.release(qr);
    }
    int lowest = label_penalty(best);
    for (int mask = 1; mask < 8; ++mask) {
        StockQR *qr = labels.encode_mask(input, mask);
        if (!qr) continue;
        int score = label_penalty(qr);
        if (score < lowest) {
            labels.release(best);
            best = qr;
            lowest = score;
        } else labels.release(qr);
    }
    labels.free_input(input);
    return best;
}

static gboolean draw_label(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    const char *code = property(i, "code");
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    if (!*code || !labels.encode) return TRUE;
    StockQR *qr = label_encode(code);
    if (!qr) return TRUE;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int n = qr->width, step = MIN(width, height) / (n + 8);
    int left = (width - step * n) / 2, top = (height - step * n) / 2;
    cairo_set_source_rgb(cr, 0, 0, 0);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (qr->data[y * n + x] & 1)
                cairo_rectangle(cr, left + x * step, top + y * step, step, step);
    cairo_fill(cr);
    labels.release(qr);
    return TRUE;
}

static void reply_flag(int i, int token, bool ok) {
    ex_service_reply(i, token, ok ? "true" : "false", ok ? 4 : 5);
}

#include "gtk-camera.h"

#ifdef EX_GTK_TEST
static char *copied_label;
bool stock_has_mask_encoder(void) { return labels.encode_mask != NULL; }
const char *stock_clip(void) { return copied_label; }
char *stock_file(void) { return stock_folder ? g_build_filename(stock_folder, stock_name, NULL) : NULL; }
char *stock_decode(const unsigned char *gray, int width, int height) {
    return scan_gray(gray, width, height);
}
#endif

static bool copy_label(int i) {
    // Only a product code from a completed tally can be copied.
    const char *args = ex_service_args(i);
    char text[49];
    int n = 0;
    if (sscanf(args, "{\"text\":\"%48[A-Za-z0-9._-]\"}%n", text, &n) != 1 || !n || args[n]) return false;
#ifdef EX_GTK_TEST
    g_free(copied_label);
    copied_label = g_strdup(text);
#else
    GtkClipboard *clip = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    if (!clip) return false;
    gtk_clipboard_set_text(clip, text, -1);
    gtk_clipboard_store(clip);
#endif
    return true;
}

// A GtkBox treats a requested height as a hard minimum. In the Contract
// a row can shrink down to its tallest child and a button to its text.
typedef struct { int index, basis, minimum; } StockFlex;

static gboolean stock_fit(gpointer data) {
    GtkWidget *viewport = data;
    g_object_set_data(G_OBJECT(viewport), "stock-fit", NULL);
    if (!gtk_widget_get_mapped(viewport)) return G_SOURCE_REMOVE;
    int height, width = gtk_widget_get_allocated_width(viewport);
    gtk_widget_get_preferred_height_for_width(widgets[0], width, &height, NULL);
    int deficit = height - gtk_widget_get_allocated_height(viewport), basis = 0;
    StockFlex *rows = g_new(StockFlex, ex_count());
    int count = 0;
    for (int i = 1; i < ex_count(); ++i) {
        if (ex_parent(i) || !ex_visible(i) || !ex_height(i) || !widgets[i]) continue;
        int minimum = 0;
        if (ex_kind(i) == EX_ROW) {
            for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
                if (ex_parent(j) != i || !widgets[j] || !ex_visible(j)) continue;
                int h;
                gtk_widget_get_preferred_height_for_width(widgets[j],
                    gtk_widget_get_allocated_width(widgets[j]), &h, NULL);
                minimum = MAX(minimum, h);
            }
        } else if (ex_kind(i) == EX_BUTTON) minimum = (3 * ex_font_size(i) + 1) / 2;
        if (!minimum || minimum > ex_height(i)) continue;
        int current;
        gtk_widget_get_size_request(widgets[i], NULL, &current);
        rows[count++] = (StockFlex){i, ex_height(i), minimum};
        deficit += ex_height(i) - current;
        basis += ex_height(i);
    }
    // Freeze items at their minimum, then redistribute the remaining deficit.
    deficit = MAX(0, deficit);
    for (int j = 0; j < count && basis;) {
        StockFlex *row = &rows[j];
        int room = row->basis - row->minimum;
        if (row->basis && (double)deficit * row->basis >= (double)room * basis) {
            basis -= row->basis;
            deficit -= room;
            row->basis = 0;
            j = 0;
        } else ++j;
    }
    for (int j = 0; j < count; ++j) {
        StockFlex row = rows[j];
        GtkWidget *w = widgets[row.index];
        int old, requested, next = row.minimum;
        if (row.basis) {
            int shrink = (int)round((double)deficit * row.basis / basis);
            next = row.basis - shrink;
            deficit -= shrink;
            basis -= row.basis;
        }
        gtk_widget_get_size_request(w, &requested, &old);
        if (old != next) gtk_widget_set_size_request(w, requested, next);
    }
    g_free(rows);
    // The sampled border extends beyond the entry's own damage rectangle.
    if (gtk_widget_get_scale_factor(viewport) > 1) gtk_widget_queue_draw(widgets[0]);
    return G_SOURCE_REMOVE;
}

static void stock_resize(GtkWidget *viewport, GtkAllocation *a, gpointer data) {
    (void)a;
    (void)data;
    if (g_object_get_data(G_OBJECT(viewport), "stock-fit")) return;
    g_object_set_data(G_OBJECT(viewport), "stock-fit", GINT_TO_POINTER(1));
    g_idle_add_full(G_PRIORITY_HIGH_IDLE, stock_fit, g_object_ref(viewport), g_object_unref);
}

static gboolean rounded_fill(GtkWidget *, cairo_t *, gpointer);
static void button_layout(GtkWidget *, GtkAllocation *, gpointer);

static void stock_css(GtkWidget *w, const char *css) {
    GtkCssProvider *sheet = gtk_css_provider_new();
    gtk_css_provider_load_from_data(sheet, css, -1, NULL);
    gtk_style_context_add_provider(gtk_widget_get_style_context(w), GTK_STYLE_PROVIDER(sheet),
                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    g_object_unref(sheet);
}

// In a three-item space-between row, give the middle item the extra
// width as empty space on both sides. Keep both end controls intrinsic.
static void stock_space(GtkWidget *row) {
    GList *children = gtk_container_get_children(GTK_CONTAINER(row));
    if (g_list_length(children) == 3 && GTK_IS_BUTTON(children->data) &&
        GTK_IS_LABEL(children->next->data) && GTK_IS_BUTTON(children->next->next->data)) {
        GtkBox *box = GTK_BOX(row);
        gtk_box_set_child_packing(box, children->data, FALSE, FALSE, 0, GTK_PACK_START);
        gtk_box_set_child_packing(box, children->next->data, TRUE, TRUE, 0, GTK_PACK_START);
        gtk_widget_set_halign(children->next->data, GTK_ALIGN_CENTER);
        gtk_box_set_child_packing(box, children->next->next->data, FALSE, FALSE, 0, GTK_PACK_START);
    }
    g_list_free(children);
}

// The stock card and field are painted in logical pixels. Include a
// pixel of the parent's background for sampling across the widget edge.
static gboolean stock_frame(GtkWidget *row, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    bool outside = row != widgets[i];
    if (!ex_visible(i) || (outside && gtk_widget_get_scale_factor(row) <= 1)) return FALSE;
    GtkAllocation a;
    gtk_widget_get_allocation(widgets[i], &a);
    int x, y;
    if (!gtk_widget_translate_coordinates(widgets[i], row, 0, 0, &x, &y)) return FALSE;
    const char *border = property(i, "border");
    int parent = ex_parent(i);
    while (parent >= 0 && !*property(parent, "background-color")) parent = ex_parent(parent);
    GdkRGBA edge, ground;
    if (parent < 0 || !paint_color(parent, property(parent, "background-color"), &ground)) return FALSE;
    if (GTK_IS_ENTRY(widgets[i])) {
        if (!g_str_has_prefix(border, "1px solid ") || !paint_color(i, border + strlen("1px solid "), &edge))
            return FALSE;
    } else if (!paint_color(i, property(i, "background-color"), &edge)) return FALSE;
    cairo_surface_t *layer = paint_layer(a.width + 2, a.height + 2, 1);
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    gdk_cairo_set_source_rgba(cr, &ground);
    cairo_paint(cr);
    cairo_translate(cr, 1, 1);
    scene_outline(cr, a.width, a.height, pixels(property(i, "border-radius")));
    gdk_cairo_set_source_rgba(cr, &edge);
    cairo_fill(cr);
    cairo_destroy(cr);
    cairo_save(dest);
    cairo_set_source_surface(dest, layer, x - 1, y - 1);
    cairo_pattern_set_extend(cairo_get_source(dest), CAIRO_EXTEND_PAD);
    cairo_pattern_set_filter(cairo_get_source(dest), CAIRO_FILTER_BILINEAR);
    cairo_rectangle(dest, x - 1, y - 1, a.width + 2, a.height + 2);
    if (outside) cairo_rectangle(dest, x, y, a.width, a.height);
    cairo_set_fill_rule(dest, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_fill(dest);
    cairo_restore(dest);
    cairo_surface_destroy(layer);
    return FALSE;
}

// GTK 4 damages the union of the previous and replacement glyph runs.
// At 1x, bound the single-line update to that surface. Drawing directly
// to X11 can extend antialiasing past the rounded edge of the changed run.
typedef struct {
    int right, damage;
    GtkAllocation box;
    char *text;
} StockNotice;

static void free_stock_notice(gpointer data) {
    StockNotice *last = data;
    g_free(last->text);
    g_free(last);
}

static gboolean stock_notice(GtkWidget *w, cairo_t *dest, gpointer data) {
    StockNotice *last = data;
    GtkLabel *label = GTK_LABEL(w);
    PangoLayout *layout = gtk_label_get_layout(label);
    if (full_redraw || gtk_widget_get_scale_factor(w) != 1 || pango_layout_get_line_count(layout) != 1) {
        g_clear_pointer(&last->text, g_free);
        return FALSE;
    }
    const char *text = gtk_label_get_text(label);
    GtkAllocation box;
    int x, y;
    gtk_widget_get_allocation(w, &box);
    gtk_label_get_layout_offsets(label, &x, &y);
    bool moved = !last->text || !gdk_rectangle_equal(&box, &last->box);
    if (moved || strcmp(text, last->text)) {
        PangoRectangle ink;
        pango_layout_get_extents(layout, &ink, NULL);
        pango_extents_to_pixels(NULL, &ink);
        int right = x - box.x + ink.x + ink.width;
        last->damage = moved ? box.width : MAX(last->right, right);
        last->box = box;
        last->right = right;
        g_free(last->text);
        last->text = g_strdup(text);
    }
    if (last->damage >= box.width) return FALSE;
    cairo_surface_t *layer = paint_layer(last->damage, box.height, 1);
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    bool composed = layer_background(cr, dest);
    if (composed) {
        gtk_render_layout(gtk_widget_get_style_context(w), cr, x - box.x, y - box.y, layout);
        paint_composed(dest, layer, last->damage, box.height);
    }
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    return composed;
}

static void stock_layout(void) {
    GtkWidget *viewport = gtk_widget_get_ancestor(widgets[0], GTK_TYPE_VIEWPORT);
    if (!viewport || g_object_get_data(G_OBJECT(viewport), "stock-layout")) return;
    g_object_set_data(G_OBJECT(viewport), "stock-layout", GINT_TO_POINTER(1));
    g_signal_connect_after(viewport, "size-allocate", G_CALLBACK(stock_resize), NULL);
    for (int i = 1; i < ex_count(); ++i) {
        GtkWidget *w = widgets[i];
        if (!w) continue;
        if (GTK_IS_BOX(w) && ex_kind(i) == EX_ROW && !strcmp(property(i, "justify-content"), "space-between"))
            stock_space(w);
        if (!strcmp(property(i, "overflow-y"), "auto") && GTK_IS_VIEWPORT(gtk_widget_get_parent(w)))
            stock_css(gtk_widget_get_parent(w), "viewport { background: transparent; }");
        if (ex_kind(i) == EX_COLUMN && ex_flex(i) && !strcmp(property(i, "justify-content"), "center"))
            g_signal_connect_after(w, "size-allocate", G_CALLBACK(button_layout), GINT_TO_POINTER(i));
        if ((GTK_IS_BUTTON(w) || GTK_IS_BOX(w)) && *property(i, "background-color") &&
            pixels(property(i, "border-radius")) > 0 && !*property(i, "border") && !*property(i, "border-width") &&
            !g_object_get_data(G_OBJECT(w), "rounded-fill")) {
            g_signal_connect(w, "draw", GTK_IS_BOX(w) ? G_CALLBACK(stock_frame) : G_CALLBACK(rounded_fill),
                             GINT_TO_POINTER(i));
            if (GTK_IS_BOX(w))
                g_signal_connect_after(widgets[0], "draw", G_CALLBACK(stock_frame), GINT_TO_POINTER(i));
            g_object_set_data(G_OBJECT(w), "rounded-fill", GINT_TO_POINTER(1));
        }
        if (GTK_IS_ENTRY(w) && ex_font_size(i) && !*property(i, "appearance")) {
            GString *css = g_string_new(NULL);
            g_string_append_printf(css, "entry.native-field {font-size:%dpx;", ex_font_size(i));
            GdkRGBA ink;
            if (system_dark && paint_color(i, ex_color(i), &ink)) add_color(css, "color", &ink);
            g_string_append(css, "}");
            stock_css(w, css->str);
            g_string_free(css, TRUE);
        }
        if (GTK_IS_ENTRY(w) && ex_height(i) && strcmp(property(i, "box-sizing"), "border-box")) {
            int border = 0, used = 0;
            if (sscanf(property(i, "border"), "%4dpx solid %n", &border, &used) == 1 && used && border > 0) {
                gtk_widget_set_size_request(w, -1, ex_height(i) + 2 * border);
                g_signal_connect_after(widgets[0], "draw", G_CALLBACK(stock_frame), GINT_TO_POINTER(i));
            }
        }
        if (GTK_IS_BUTTON(w) && ex_height(i) && ex_kind(ex_parent(i)) == EX_ROW &&
            !*property(ex_parent(i), "align-items")) gtk_widget_set_valign(w, GTK_ALIGN_START);
        if (GTK_IS_LABEL(w) && ex_font_size(i) && !ex_height(i) && !*property(i, "line-height")) {
            gtk_widget_set_size_request(w, -1, (3 * ex_font_size(i) + 1) / 2);
            gtk_label_set_yalign(GTK_LABEL(w), .5);
            if (!strcmp(ex_id(i), "notice")) {
                StockNotice *last = g_new0(StockNotice, 1);
                g_object_set_data_full(G_OBJECT(w), "stock-notice", last, free_stock_notice);
                g_signal_connect(w, "draw", G_CALLBACK(stock_notice), last);
            }
            if (*property(i, "font-weight")) g_object_set_data(G_OBJECT(w), "record-glyphs", GINT_TO_POINTER(1));
            if (ex_kind(ex_parent(i)) == EX_ROW && !strcmp(property(ex_parent(i), "align-items"), "center"))
                gtk_widget_set_valign(w, GTK_ALIGN_FILL);
        }
    }
}

static void stock_services(void) {
    stock_layout();
    for (int i = 0; i < ex_service_count(); ++i) {
        int token = ex_service_token(i);
        if (token <= 0) continue;
        const char *name = ex_service_name(i);
        if (!strcmp(name, "tally")) tally_stock(i, token);
        else if (!strcmp(name, "copyLabel")) reply_flag(i, token, copy_label(i));
        else if (!strcmp(name, "requestCamera")) request_camera(i, token);
    }
}

static GtkWidget *stock_view(int i) {
    bool label = !strcmp(ex_tag(i), "item-label");
    if (!label && strcmp(ex_tag(i), "camera-box")) return NULL;
    GtkWidget *w = gtk_drawing_area_new();
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    if (!label) scanner.node = i;
    g_signal_connect(w, "draw", label ? G_CALLBACK(draw_label) : G_CALLBACK(draw_camera), GINT_TO_POINTER(i));
    return w;
}

static void stop_stock(void) {
    stop_scanner();
    if (labels.scanner) labels.free_scanner(labels.scanner);
    if (labels.encoder) g_module_close(labels.encoder);
    if (labels.decoder) g_module_close(labels.decoder);
#ifdef EX_GTK_TEST
    g_clear_pointer(&copied_label, g_free);
    if (stock_folder) {
        char *path = stock_file();
        g_unlink(path);
        g_free(path);
        g_rmdir(stock_folder);
    }
#endif
    g_clear_pointer(&stock_folder, g_free);
}
