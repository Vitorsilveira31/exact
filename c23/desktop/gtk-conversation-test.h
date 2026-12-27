#include <webp/encode.h>
static int file_requests;
static char *note_name, *note_text;

void test_chat_output(const char *name, const char *text) {
    g_free(note_name);
    g_free(note_text);
    note_name = g_strdup(name);
    note_text = g_strdup(text);
}

static char *synthetic_photo(const char *type) {
    GdkPixbuf *image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, 320, 160);
    gdk_pixbuf_fill(image, 0xff0000ff);
    char *result = NULL;
    if (!strcmp(type, "webp")) {
        guint8 *bytes = NULL;
        size_t n = WebPEncodeLosslessRGB(gdk_pixbuf_get_pixels(image), 320, 160,
                                          gdk_pixbuf_get_rowstride(image), &bytes);
        if (n) result = g_base64_encode(bytes, n);
        WebPFree(bytes);
    } else {
        if (!strcmp(type, "png")) {
            // Exercise an image whose encoded URI is larger than 64 KiB.
            GRand *random = g_rand_new_with_seed(91);
            guint8 *pixels = gdk_pixbuf_get_pixels(image);
            for (int i = 0; i < 320 * 65 * 3; ++i) pixels[i] = g_rand_int(random) & 255;
            g_rand_free(random);
        }
        char *bytes = NULL;
        gsize length;
        if (gdk_pixbuf_save_to_buffer(image, &bytes, &length, type, NULL, NULL))
            result = g_base64_encode((guint8 *)bytes, length);
        g_free(bytes);
    }
    g_object_unref(image);
    return result;
}

GBytes *test_conversation_file(void) {
    if (!file_requests++) return NULL;
    char *png = synthetic_photo("png"), *jpeg = synthetic_photo("jpeg"), *webp = synthetic_photo("webp");
    CHECK(png && strlen(png) > 65536 && jpeg && webp);
    GString *input = g_string_new("{\"messages\":[");
    g_string_append_printf(input, "{\"role\":\"user\",\"content\":\"Hello?\",\"images\":[\"%s\",\"%s\",\"%s\"]},",
                           png, jpeg, webp);
    g_free(png);
    g_free(jpeg);
    g_free(webp);
    g_string_append(input, "{\"role\":\"assistant\",\"content\":\"**Answer**\\nOne target\\nNext target\"}");
    for (int n = 3; n <= 60; ++n)
        g_string_append_printf(input, ",{\"role\":\"user\",\"content\":\"Message %d\"}", n);
    g_string_append(input, "]}");
    return g_string_free_to_bytes(input);
}

static void check_conversation(void) {
    modern_idle(80);
    CHECK(file_requests == 1 && find(window, "failed"));
    tap("retry");
    modern_idle(240);
    CHECK(file_requests == 2);
    text("position", "1 of 60");
    text("body", "Hello?");
    GtkWidget *timeline = find(window, "timeline");
    CHECK(timeline && find(window, "choose-0") && !find(window, "choose-59"));
    if (!timeline) return;
    int width = gtk_widget_get_allocated_width(timeline);
    CHECK(width > 280 && width < 440);
    for (int n = 1; n <= 3; ++n) {
        tap("view-image");
        modern_idle(70);
        GtkWidget *photo = find(window, "photo");
        CHECK(photo);
        if (!photo) return;
        text("dimensions", "320 × 160");
        int x = gtk_widget_get_allocated_width(photo) / 2, y = gtk_widget_get_allocated_height(photo) / 2;
        CHECK((pixel(photo, x, y) & 0xf00000) == 0xf00000);
    }
    tap("size");
    CHECK(!find(window, "timeline"));
    key(window, GDK_KEY_Escape, 0);
    CHECK(find(window, "timeline") && find(window, "photo"));
    key(window, GDK_KEY_Escape, 0);
    modern_idle(90);
    CHECK(!find(window, "photo"));
    tap("choose-1");
    text("author", "Assistant");
    tap("format-reply");
    text("body", "Answer\nOne target\nNext target");
    tap("copy");
    CHECK(!g_strcmp0(note_name, "copyText") && !g_strcmp0(note_text, "**Answer**\nOne target\nNext target"));
    tap("note");
    CHECK(!g_strcmp0(note_name, "Message 2.md"));
    key(window, GDK_KEY_d, GDK_CONTROL_MASK);
    tap("stars");
    text("position", "2 of 60");
    tap("save-stars");
    CHECK(!g_strcmp0(note_name, "Starred.md") && strstr(note_text, "## Assistant (#2)"));
    tap("stars");
    key(window, GDK_KEY_f, GDK_CONTROL_MASK);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "search"));
    edit("search", "target", false);
    text("hit-count", "1 of 2");
    tap("read-here");
    for (int i = 0; i < 60 && !find(window, "matched-line"); ++i) modern_idle(20);
    text("matched-line", "One target");
    key(window, GDK_KEY_F3, 0);
    modern_idle(110);
    text("matched-line", "Next target");
    tap("context");
    text("matches", "In context");
    tap("context");
    edit("search", "", false);
    tap("latest");
    modern_idle(100);
    text("position", "60 of 60");
    CHECK(find(window, "choose-59") && !find(window, "choose-0"));
    key(window, GDK_KEY_Home, 0);
    tap("read");
    modern_idle(120);
    CHECK(find(window, "thread") && find(window, "details-2"));
    tap("details-2");
    text("position", "2 of 60");
    CHECK(find(window, "timeline"));
    g_clear_pointer(&note_name, g_free);
    g_clear_pointer(&note_text, g_free);
}
