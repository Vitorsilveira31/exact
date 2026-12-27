// The Chat history app reads only the single local JSON document selected
// in the native chooser. A cancelled or rejected read leaves Try again.
#include <webp/decode.h>
static void conversation_scroll(const Json *args);

static void conversation_open(const char *bytes, gsize size) {
    if (size > (1u << 20)) bytes = NULL;
    if (ex_open_document(bytes, bytes ? (int)size : 0)) refresh();
}

#ifdef EX_GTK_TEST
extern GBytes *test_conversation_file(void);
#else
static void conversation_selected(GtkNativeDialog *dialog, int response, gpointer data) {
    (void)data;
    char *content = NULL;
    gsize size = 0;
    if (response == GTK_RESPONSE_ACCEPT) {
        GFile *file = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
        if (file && g_file_is_native(file) &&
            g_file_query_file_type(file, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL) == G_FILE_TYPE_REGULAR) {
            GFileInputStream *input = g_file_read(file, NULL, NULL);
            if (input) {
                gsize cap = (1u << 20) + 1;
                content = g_malloc(cap);
                if (!g_input_stream_read_all(G_INPUT_STREAM(input), content, cap, &size, NULL, NULL))
                    g_clear_pointer(&content, g_free);
                g_object_unref(input);
            }
        }
        g_clear_object(&file);
    }
    if (gtk_native_dialog_get_transient_for(dialog)) conversation_open(content, size);
    g_free(content);
    g_object_unref(dialog);
}
#endif

static gboolean conversation_choose(gpointer data) {
    GtkWindow *window = data;
    if (gtk_widget_in_destruction(GTK_WIDGET(window))) return G_SOURCE_REMOVE;
#ifdef EX_GTK_TEST
    GBytes *body = test_conversation_file();
    gsize n = 0;
    const char *bytes = body ? g_bytes_get_data(body, &n) : NULL;
    conversation_open(bytes, n);
    g_clear_pointer(&body, g_bytes_unref);
#else
    GtkFileChooserNative *open = gtk_file_chooser_native_new("Open conversation", window,
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Open", "_Cancel");
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(open), TRUE);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "JSON conversation");
    gtk_file_filter_add_mime_type(filter, "application/json");
    gtk_file_filter_add_pattern(filter, "*.json");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(open), filter);
    g_signal_connect(open, "response", G_CALLBACK(conversation_selected), NULL);
    gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(open), TRUE);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(open));
#endif
    return G_SOURCE_REMOVE;
}

static gboolean conversation_key(GtkWidget *window, GdkEventKey *event, gpointer data) {
    (void)data;
    guint code = event->keyval;
    int mods = ((event->state & GDK_SHIFT_MASK) ? 1 : 0) | ((event->state & GDK_CONTROL_MASK) ? 2 : 0) |
               ((event->state & GDK_MOD1_MASK) ? 4 : 0) | ((event->state & GDK_META_MASK) ? 8 : 0);
    GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(window));
    if (GTK_IS_ENTRY(focus) && !(mods & 2) &&
        (code == GDK_KEY_Home || code == GDK_KEY_End || code == GDK_KEY_Right || code == GDK_KEY_Left))
        return FALSE;
    if (mods == 2 && code == GDK_KEY_c && GTK_IS_EDITABLE(focus)) return FALSE;
    char letter[2] = {0};
    const char *key = NULL;
    switch (code) {
    case GDK_KEY_F3: key = "F3"; break;
    case GDK_KEY_F5: key = "F5"; break;
    case GDK_KEY_Up: key = "ArrowUp"; break;
    case GDK_KEY_Down: key = "ArrowDown"; break;
    case GDK_KEY_Left: key = "ArrowLeft"; break;
    case GDK_KEY_Right: key = "ArrowRight"; break;
    case GDK_KEY_Escape: key = "Escape"; break;
    case GDK_KEY_Home: key = "Home"; break;
    case GDK_KEY_End: key = "End"; break;
    case GDK_KEY_KP_Enter:
    case GDK_KEY_Return: if (mods != 2) return FALSE; key = "Enter"; break;
    default:
        code = gdk_keyval_to_lower(code);
        if (!(mods & 2) || code < GDK_KEY_a || code > GDK_KEY_z) return FALSE;
        letter[0] = (char)code;
        key = letter;
    }
    if (ex_shortcut(0, key, mods) && ex_prevented()) {
        refresh();
        return TRUE;
    }
    if (mods & 12) return FALSE;
    if (*letter) letter[0] = g_ascii_toupper(letter[0]);
    char shortcut[48];
    g_snprintf(shortcut, sizeof shortcut, "%s%s%s", mods & 2 ? "Control+" : "", mods & 1 ? "Shift+" : "", key);
    for (int i = 0; i < ex_count(); ++i) {
        if (ex_kind(i) != EX_BUTTON || !ex_visible(i) || ex_disabled(i)) continue;
        if (!strcmp(property(i, "aria-keyshortcuts"), shortcut) && ex_press(i)) {
            refresh();
            return TRUE;
        }
    }
    return FALSE;
}

static void chat_setup(GtkWindow *window) {
    gtk_window_set_default_size(window, 1140, 800);
    g_signal_connect(window, "key-press-event", G_CALLBACK(conversation_key), NULL);
}

static void conversation_layout(GtkWidget *box, GtkAllocation *a, gpointer data) {
    (void)box;
    int i = GPOINTER_TO_INT(data);
    int left = i + 1, other = left + 1;
    while (other < ex_count() && ex_parent(other) > i) ++other;
    if (other >= ex_count() || ex_parent(other) != i || !widgets[left] || !widgets[other] ||
        !gtk_widget_get_visible(widgets[left]) || !gtk_widget_get_visible(widgets[other])) return;
    int width = lround(a->width * g_ascii_strtod(property(left, "width"), NULL) / 100);
    int x = width + ex_gap(i);
    if (width <= 0 || x >= a->width) return;
    GtkAllocation first = {a->x, a->y, width, a->height};
    GtkAllocation second = {a->x + x, a->y, a->width - x, a->height};
    gtk_widget_size_allocate(widgets[left], &first);
    gtk_widget_size_allocate(widgets[other], &second);
}

static void conversation_limit(GdkPixbufLoader *loader, int width, int height, gpointer data) {
    if (width < 1 || height < 1 || (gint64)width * height > 4000000) {
        *(bool *)data = false;
        gdk_pixbuf_loader_set_size(loader, 1, 1);
    }
}

static GdkPixbuf *conversation_decode(const char *source) {
    const char *type = NULL;
    if (g_str_has_prefix(source, "data:image/png;base64,")) type = "png";
    if (g_str_has_prefix(source, "data:image/jpeg;base64,")) type = "jpeg";
    if (strlen(source) > (1u << 20) + 32) return NULL;
    if (g_str_has_prefix(source, "data:image/webp;base64,")) {
        gsize n;
        guchar *bytes = g_base64_decode(strchr(source, ',') + 1, &n);
        int width, height;
        GdkPixbuf *image = NULL;
        if (bytes && WebPGetInfo(bytes, n, &width, &height) && (gint64)width * height <= 4000000) {
            image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
            if (image && !WebPDecodeRGBAInto(bytes, n, gdk_pixbuf_get_pixels(image),
                                             gdk_pixbuf_get_byte_length(image), gdk_pixbuf_get_rowstride(image)))
                g_clear_object(&image);
        }
        g_free(bytes);
        return image;
    }
    if (!type) return NULL;
    GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type(type, NULL);
    if (!loader) return NULL;
    bool valid = true;
    g_signal_connect(loader, "size-prepared", G_CALLBACK(conversation_limit), &valid);
    gsize length;
    guchar *bytes = g_base64_decode(strchr(source, ',') + 1, &length);
    bool wrote = bytes && length && gdk_pixbuf_loader_write(loader, bytes, length, NULL);
    g_free(bytes);
    bool ok = gdk_pixbuf_loader_close(loader, NULL) && wrote && valid;
    GdkPixbuf *picture = ok ? gdk_pixbuf_loader_get_pixbuf(loader) : NULL;
    if (picture) g_object_ref(picture);
    g_object_unref(loader);
    return picture;
}

static gboolean conversation_draw(GtkWidget *w, cairo_t *cr, gpointer data) {
    const char *source = ex_text(GPOINTER_TO_INT(data));
    if (g_strcmp0(g_object_get_data(G_OBJECT(w), "photo-source"), source)) {
        GdkPixbuf *image = conversation_decode(source);
        g_object_set_data_full(G_OBJECT(w), "photo-source", g_strdup(source), g_free);
        g_object_set_data_full(G_OBJECT(w), "photo", image, g_object_unref);
    }
    GdkPixbuf *image = g_object_get_data(G_OBJECT(w), "photo");
    if (!image) return FALSE;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int x = gdk_pixbuf_get_width(image), y = gdk_pixbuf_get_height(image);
    double scale = MIN(width / (double)x, height / (double)y);
    cairo_translate(cr, (width - x * scale) / 2, (height - y * scale) / 2);
    cairo_scale(cr, scale, scale);
    gdk_cairo_set_source_pixbuf(cr, image, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    cairo_rectangle(cr, 0, 0, x, y);
    cairo_fill(cr);
    return TRUE;
}
