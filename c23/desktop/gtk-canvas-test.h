// Check the drawings through GTK, including retained canvas pixels,
// background changes, bitmap resize and actual PNG/JPEG encodings.
extern GBytes *canvas_file(void);

static void canvas_layout(void) {
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static bool canvas_has_ink(GtkWidget *w) {
    if (!GTK_IS_DRAWING_AREA(w)) return false;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    if (width < 1 || height != 100) return false;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t *c = cairo_create(surface);
    gtk_widget_draw(w, c);
    cairo_destroy(c);
    cairo_surface_flush(surface);
    int stride = cairo_image_surface_get_stride(surface);
    unsigned char *p = cairo_image_surface_get_data(surface);
    int differences = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            differences += !!memcmp(p, p + y * stride + 4 * x, 4);
    cairo_surface_destroy(surface);
    return differences > 25;
}

static void check_capture(const char *button, const char *file, int width, unsigned stripe) {
    tap(button);
    canvas_layout();
    bool jpeg = g_str_has_suffix(file, ".jpg");
    int scale = gtk_widget_get_scale_factor(window);
    char message[128];
    g_snprintf(message, sizeof message, "app:/tmp/%s %dx%d @%d image/%s", file,
               width * scale, 100 * scale, scale, jpeg ? "jpeg" : "png");
    text("captured", message);
    GtkWidget *preview = find(window, "cap-file");
    CHECK(GTK_IS_DRAWING_AREA(preview) && gtk_widget_get_allocated_width(preview) == width);
    CHECK(!ex_capture_token() && canvas_file());
    if (!canvas_file()) return;
    gsize length;
    const void *bytes = g_bytes_get_data(canvas_file(), &length);
    CHECK(length > 8 && !memcmp(bytes, jpeg ? "\xff\xd8\xff" : "\x89PNG", jpeg ? 3 : 4));
    GInputStream *input = g_memory_input_stream_new_from_bytes(canvas_file());
    GdkPixbuf *image = gdk_pixbuf_new_from_stream(input, NULL, NULL);
    g_object_unref(input);
    CHECK(image);
    if (!image) return;
    CHECK(gdk_pixbuf_get_width(image) == width * scale);
    CHECK(gdk_pixbuf_get_height(image) == 100 * scale);
    if (!strcmp(file, "blank.png")) {
        CHECK(gdk_pixbuf_get_has_alpha(image) && gdk_pixbuf_get_pixels(image)[3] == 0);
        CHECK(!canvas_has_ink(preview));
    } else {
        CHECK(canvas_has_ink(preview));
        CHECK(pixel(find(window, "cap-annotate"), 40, 96) == stripe);
        if (!jpeg) CHECK(pixel(preview, 40, 96) == stripe);
    }
    g_object_unref(image);
}

static void check_canvas(void) {
    const int counts[] = {0, 8, 7, 5, 5, 7, 2};
    for (int page = 1; page <= 6; ++page) {
        char button[] = "page-1";
        button[5] = '0' + page;
        tap(button);
        canvas_layout();
        int seen = 0;
        for (int i = 0; i < ex_count(); ++i) {
            if (!ex_visible(i) || strcmp(ex_tag(i), "canvas")) continue;
            GtkWidget *w = find(window, ex_id(i));
            ++seen;
            CHECK(GTK_IS_DRAWING_AREA(w) && gtk_widget_get_allocated_width(w) == ex_width(i));
            if (!strcmp(ex_id(i), "fx-reset")) { CHECK(pixel(w, 30, 40) == 0x16a34a); }
            else if (strcmp(ex_id(i), "cap-blank") && !canvas_has_ink(w)) {
                g_printerr("%s not drawn\n", ex_id(i));
                ++failures;
            }
        }
        CHECK(seen == counts[page]);
        if (page == 1) {
            GtkWidget *arc = find(window, "fx-arc");
            CHECK(pixel(arc, 4, 4) == 0xffffff);
            CHECK(pixel(arc, 28, 60) == 0xef4444);
            tap("backdrop");
            canvas_layout();
            CHECK(pixel(arc, 4, 4) == 0 && pixel(arc, 28, 60) == 0xef4444);
            tap("backdrop");
        } else if (page == 3) {
            GtkWidget *dots = find(window, "fx-accumulate");
            unsigned first = pixel(dots, 20, 50);
            CHECK(first != 0xffffff && pixel(dots, 48, 50) == 0xffffff);
            CHECK(pixel(find(window, "fx-resize"), 20, 10) == 0x7c3aed);
            tap("step");
            canvas_layout();
            CHECK(pixel(dots, 20, 50) == first && pixel(dots, 48, 50) != 0xffffff);
            CHECK(pixel(find(window, "fx-stack"), 65, 40) == 0xef4444);
            CHECK(pixel(find(window, "fx-reset"), 20, 10) == 0xffffff);
            CHECK(pixel(find(window, "fx-reset"), 90, 10) == 0x16a34a);
            CHECK(pixel(find(window, "fx-resize"), 20, 10) == 0);
            CHECK(gtk_widget_get_allocated_width(find(window, "fx-resize")) == 110);
        }
    }
    check_capture("capture-annotate", "annotate-1.png", 150, 0xef4444);
    check_capture("capture-blank", "blank.png", 150, 0);
    check_capture("capture-jpeg", "annotate-1.jpg", 150, 0xef4444);
    check_capture("capture-turn", "turn-1.png", 150, 0x2563eb);
    check_capture("capture-resize", "turn-2.png", 160, 0xef4444);
    check_capture("capture-rust", "rust-3.png", 170, 0x2563eb);
    check_capture("capture-rust-jpeg", "rust-4.jpg", 170, 0xef4444);
    tap("capture-refused");
    text("captured", "NotAllowedError: write access requires app:/tmp/");
    CHECK(!find(window, "cap-file"));
    tap("capture-rust-refused");
    text("captured", "NotAllowedError: write access requires app:/tmp/");
    tap("capture-missing");
    text("captured", "NotFoundError: no canvas of this surface is mounted");
}
