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

static gboolean draw_label(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    const char *code = property(i, "code");
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    if (!*code || !labels.encode) return TRUE;
    // Version 0 auto-selects capacity. Level M, case-sensitive byte input.
    StockQR *qr = labels.encode(code, 0, 1, 2, 1);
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

static void stock_services(void) {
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
