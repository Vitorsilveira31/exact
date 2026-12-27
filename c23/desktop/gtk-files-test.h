#include <glib/gstdio.h>
#include <webp/encode.h>
#include <unistd.h>

extern GtkWidget *test_files_popover(void);
static char *files_dir, *files_copied;
static int files_opens;

const char *test_files_directory(void) {
    return files_opens++ ? files_dir : NULL;
}

void test_chat_output(const char *name, const char *text) {
    CHECK(!strcmp(name, "copyText"));
    g_free(files_copied);
    files_copied = g_strdup(text);
}

static const char *files_markdown = "# Path\nA **green** trail\n\nGreen signs";
static const char *synthetic_names[] = {"Alpha.md", "Archive", "Beta.txt", "Blue.jpg", "Coral.png",
                                        "Gold.webp", "Large.txt", "Link.txt"};
static void files_fixture(bool create) {
    if (create) files_dir = g_dir_make_tmp("exact-files-XXXXXX", NULL);
    CHECK(files_dir);
    if (!files_dir) return;
    for (int i = 0; i < 138; ++i) {
        char *name = i < 8 ? g_strdup(synthetic_names[i]) : g_strdup_printf("Test %03d.dat", i);
        char *path = g_build_filename(files_dir, name, NULL);
        if (i == 1) {
            char *inside = g_build_filename(path, "Inside.txt", NULL);
            if (create) {
                CHECK(!g_mkdir(path, 0700));
                CHECK(g_file_set_contents(inside, "Subfolder", -1, NULL));
            } else {
                CHECK(!g_remove(inside));
                CHECK(!g_rmdir(path));
            }
            g_free(inside);
        } else if (!create) CHECK(!g_remove(path));
        else if (i == 0) CHECK(g_file_set_contents(path, files_markdown, -1, NULL));
        else if (i == 2) CHECK(g_file_set_contents(path, "Letters", -1, NULL));
        else if (i >= 3 && i < 6) {
            GdkPixbuf *image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, 80, 40);
            gdk_pixbuf_fill(image, i == 3 ? 0x0055ffff : i == 4 ? 0xff4400ff : 0xffcc00ff);
            if (i == 5) {
                guint8 *bytes = NULL;
                size_t n = WebPEncodeLosslessRGBA(gdk_pixbuf_get_pixels(image), 80, 40,
                                                  gdk_pixbuf_get_rowstride(image), &bytes);
                CHECK(bytes && n > 0 && g_file_set_contents(path, (const char *)bytes, n, NULL));
                WebPFree(bytes);
            } else CHECK(gdk_pixbuf_save(image, path, i == 3 ? "jpeg" : "png", NULL, NULL));
            g_object_unref(image);
        } else if (i == 6) {
            char *large = g_strnfill(12289, 'a');
            CHECK(g_file_set_contents(path, large, -1, NULL));
            g_free(large);
        } else if (i == 7) {
            GFile *link = g_file_new_for_path(path);
            CHECK(g_file_make_symbolic_link(link, "Alpha.md", NULL, NULL));
            g_object_unref(link);
        } else CHECK(g_file_set_contents(path, "", 0, NULL));
        g_free(path);
        g_free(name);
    }
    if (!create) {
        CHECK(!g_rmdir(files_dir));
        g_free(files_dir);
        g_free(files_copied);
    }
}

static void files_wait(void) {
    modern_idle(60);
    for (int i = 0; i < 60 && (ex_files_token(0) || ex_files_token(1) || ex_files_token(2)); ++i)
        modern_idle(10);
    CHECK(!ex_files_token(0) && !ex_files_token(1) && !ex_files_token(2));
    // Rows are added on the next allocation, after the data token clears.
    // Wait for the first visible row to mount on a slow or busy X server.
    for (int i = 0; i < 60; ++i) {
        GtkWidget *port = find(window, "entries");
        if (!port) port = find(window, "names");
        if (!GTK_IS_LAYOUT(port)) break;
        GList *children = gtk_container_get_children(GTK_CONTAINER(port));
        if (children) { g_list_free(children); break; }
        modern_idle(10);
    }
    modern_idle(24);
}

static void files_click(const char *id, guint button, guint modifiers) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_BUTTON(w));
    if (!GTK_IS_BUTTON(w)) return;
    GdkEvent *event = gdk_event_new(GDK_BUTTON_PRESS);
    event->button.window = g_object_ref(gtk_widget_get_window(w));
    event->button.button = button;
    event->button.state = modifiers;
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "button-press-event", event, &handled);
    if (button == 1) gtk_button_clicked(GTK_BUTTON(w));
    gdk_event_free(event);
}

static void files_preview_test(void) {
    tap("open-0");
    files_wait();
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "preview"));
    tap("preview");
    files_wait();
    text("content", files_markdown);
    tap("copy-text");
    CHECK(!g_strcmp0(files_copied, files_markdown));
    tap("expand");
    tap("format");
    text("content", "Path\nA green trail\n\nGreen signs");
    key(window, GDK_KEY_Escape, 0);
    files_wait();
    tap("home");
    files_wait();
    tap("open-0");
    files_click("open-2", 1, GDK_SHIFT_MASK);
    text("range-count", "3 selected on this page");
    tap("copy-range");
    CHECK(!g_strcmp0(files_copied, "Alpha.md\nArchive\nBeta.txt"));
    tap("clear-range");
    tap("open-0");
    files_click("open-2", 1, GDK_CONTROL_MASK);
    text("range-count", "2 selected on this page");
    tap("clear-range");
    files_click("open-2", 3, 0);
    files_wait();
    GtkWidget *popup = test_files_popover();
    GtkWidget *copy = popup ? named_widget(popup, "Copy name") : NULL;
    CHECK(copy && GTK_IS_BUTTON(gtk_widget_get_parent(copy)));
    if (copy && GTK_IS_BUTTON(gtk_widget_get_parent(copy))) gtk_button_clicked(GTK_BUTTON(gtk_widget_get_parent(copy)));
    CHECK(!g_strcmp0(files_copied, "Beta.txt"));
    files_wait();
    tap("open-6");
    tap("preview");
    files_wait();
    CHECK(find(window, "preview-error"));
    tap("home");
    files_wait();
    tap("open-7");
    files_wait();
    CHECK(!find(window, "preview") && named_widget(window, "This item is unavailable"));
}

static void files_browse_test(void) {
    tap("open-1");
    files_wait();
    text("entry-0", "Inside.txt");
    text("location", "Archive");
    tap("back");
    files_wait();
    CHECK(find(window, "forward"));
    tap("forward");
    files_wait();
    CHECK(find(window, "up"));
    tap("up");
    files_wait();
    tap("next");
    files_wait();
    CHECK(named_widget(window, "Page 2"));
    tap("previous");
    files_wait();
    key(window, GDK_KEY_g, GDK_CONTROL_MASK);
    files_wait();
    text("name-0", "Alpha.md");
    key(window, GDK_KEY_End, 0);
    files_wait();
    text("current-name", "Test 137.dat");
    tap("show-name");
    files_wait();
    CHECK(named_widget(window, "Page 2"));
    tap("home");
    files_wait();
    key(window, GDK_KEY_f, GDK_CONTROL_MASK);
    files_wait();
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "filter"));
    edit("filter", "green", FALSE);
    tap("find-text");
    files_wait();
    CHECK(named_widget(window, "1 hit") && named_widget(window, "1 skipped"));
    text("entry-0", "Alpha.md");
    tap("open-0");
    tap("preview");
    files_wait();
    CHECK(named_widget(window, "1 of 2 · Line 2"));
    tap("expand");
    files_wait();
    text("reader-line-2", "A **green** trail");
    key(window, GDK_KEY_F3, 0);
    files_wait();
    CHECK(named_widget(window, "2 of 2 · Line 4"));
    tap("home");
    files_wait();
}

static void files_image_test(void) {
    tap("photos");
    files_wait();
    text("label-0", "Blue.jpg");
    text("label-1", "Coral.png");
    text("label-2", "Gold.webp");
    tap("tile-1");
    files_wait();
    tap("preview");
    files_wait();
    text("dimensions", "80 × 40");
    tap("expand");
    files_wait();
    GtkWidget *photo = find(window, "photo");
    CHECK(photo);
    if (photo) CHECK(pixel(photo, gtk_widget_get_allocated_width(photo) / 2,
                                gtk_widget_get_allocated_height(photo) / 2) == 0xff4400);
    key(window, GDK_KEY_Right, 0);
    files_wait();
    text("detail", "Gold.webp");
    text("dimensions", "80 × 40");
    tap("collapse");
    files_wait();
}

static void check_files(void) {
    files_wait();
    CHECK(files_opens == 1 && named_widget(window, "Cannot open this folder"));
    files_fixture(true);
    tap("home");
    files_wait();
    CHECK(files_opens == 2 && find(window, "entries"));
    if (find(window, "entries")) {
        text("entry-0", "Alpha.md");
        CHECK(!find(window, "entry-127"));
        files_preview_test();
        files_browse_test();
        files_image_test();
    }
    files_fixture(false);
}
