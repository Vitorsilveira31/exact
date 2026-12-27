#include <sys/stat.h>

extern void test_camera_allow(bool allowed);
extern void test_camera_video(GdkPixbuf *image);
extern const char *stock_clip(void);
extern char *stock_file(void);
extern char *stock_decode(const unsigned char *gray, int width, int height);

static GtkWidget *label_area(GtkWidget *w) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (GTK_IS_DRAWING_AREA(w)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *result = NULL;
    for (GList *p = children; p && !result; p = p->next) result = label_area(p->data);
    g_list_free(children);
    return result;
}

// Read back the actual Cairo QR label and put it in a synthetic camera frame.
static GdkPixbuf *label_frame(int size, const char *code) {
    GtkWidget *w = label_area(window);
    CHECK(w && gtk_widget_get_allocated_width(w) == size && gtk_widget_get_allocated_height(w) == size);
    if (!w) return NULL;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, size, size);
    cairo_t *cr = cairo_create(surface);
    gtk_widget_draw(w, cr);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    unsigned char *gray = g_malloc(size * size);
    unsigned char *rgb = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) gray[y * size + x] = rgb[y * stride + x * 4];
    char *decoded = stock_decode(gray, size, size);
    CHECK(!g_strcmp0(code, decoded));
    g_free(decoded);
    g_free(gray);
    GdkPixbuf *qr = gdk_pixbuf_get_from_surface(surface, 0, 0, size, size);
    GdkPixbuf *frame = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, 640, 480);
    gdk_pixbuf_fill(frame, 0xffffffff);
    gdk_pixbuf_copy_area(qr, 0, 0, size, size, frame, 160, 110);
    g_object_unref(qr);
    cairo_surface_destroy(surface);
    return frame;
}

static void check_stock(void) {
    CHECK(!stock_file());
    GdkPixbuf *sample = label_frame(154, "LIME-42");
    tap("sample");
    text("selected", "LIME-42");
    text("quantity", "1");
    text("total", "Total units · 1");
    char *path = stock_file();
    CHECK(path);
    if (!path) {
        g_clear_object(&sample);
        return;
    }
    struct stat sb;
    CHECK(!stat(path, &sb) && S_ISREG(sb.st_mode) && !(sb.st_mode & 0077));
    tap("more");
    text("quantity", "2");
    tap("less");
    text("quantity", "1");
    tap("copy");
    text("notice", "Label copied");
    CHECK(!g_strcmp0(stock_clip(), "LIME-42"));
    tap("scan");
    CHECK(!find(window, "stop"));
    text("notice", "Camera unavailable. Enter a code instead.");
    test_camera_allow(true);
    tap("scan");
    text("notice", "Point at a product code");
    tap("stop");
    text("notice", "Scanner closed");
    tap("scan");
    test_camera_video(NULL);
    text("notice", "Camera unavailable");
    tap("scan");
    test_camera_video(sample);
    g_clear_object(&sample);
    CHECK(!find(window, "stop"));
    text("selected", "LIME-42");
    text("quantity", "2");
    edit("code", "  A.4_6-b  ", FALSE);
    tap("add");
    text("selected", "A.4_6-b");
    text("total", "Total units · 3");
    modern_idle(60);
    GdkPixbuf *second = label_frame(118, "A.4_6-b");
    g_clear_object(&second);
    tap("list");
    text("summary", "A.4_6-b  ·  1\nLIME-42  ·  2");
    click_name("Done");
    char *saved = NULL;
    CHECK(g_file_get_contents(path, &saved, NULL, NULL));
    CHECK(!g_strcmp0(saved, "[[\"A.4_6-b\",1],[\"LIME-42\",2]]"));
    g_free(saved);
    CHECK(g_file_set_contents(path, "[[\"fresh\",3]]", -1, NULL));
    tap("list");
    text("summary", "fresh  ·  3");
    click_name("Done");
    edit("code", "a+b", FALSE);
    tap("add");
    text("notice", "Use 1–48 letters, digits, dots, underscores or dashes.");
    CHECK(g_file_set_contents(path, "invalid data", -1, NULL));
    tap("sample");
    saved = NULL;
    CHECK(g_file_get_contents(path, &saved, NULL, NULL));
    CHECK(!g_strcmp0(saved, "invalid data"));
    g_free(saved);
    CHECK(g_file_set_contents(path, "[]", -1, NULL));
    tap("sample");
    tap("less");
    text("total", "Total units · 0");
    tap("list");
    text("summary", "No items counted yet");
    g_free(path);
}
