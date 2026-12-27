// Drive the GTK controls and observe their rendered values, including the
// test IDs GTK exposes after an action. Read OS requests through the host
// API, as the Linux orientation drive does without turning the display.
#include "../exact.h"
#include <gtk/gtk.h>
#include <string.h>

static GtkWidget *window;
static int failures;
#define CHECK(expr) do { \
    if (!(expr)) { \
        g_printerr("%s:%d: %s\n", __FILE__, __LINE__, #expr); \
        ++failures; \
    } \
} while (0)

static GtkWidget *find(GtkWidget *w, const char *id) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (id ? !g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id) : GTK_IS_LABEL(w))
        return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next)
        found = find(p->data, id);
    g_list_free(children);
#if defined(EX_SURFACES_HOST) || defined(EX_DUO_HOST)
    extern GtkWidget *current_popover(void);
    if (!found && w == window && current_popover()) return find(current_popover(), id);
#endif
    return found;
}

static void text(const char *id, const char *expected) {
    GtkWidget *w = find(window, id);
    const char *actual = GTK_IS_LABEL(w) ? gtk_label_get_text(GTK_LABEL(w)) : NULL;
    if (g_strcmp0(actual, expected)) {
        g_printerr("%s: expected '%s', got '%s'\n", id ? id : "first text",
                   expected, actual ? actual : "(missing)");
        ++failures;
    }
}

static void tap(const char *id) {
    GtkWidget *w = find(window, id);
    if (!GTK_IS_BUTTON(w) || !gtk_widget_is_sensitive(w)) g_printerr("Missing or inactive button %s\n", id);
    CHECK(GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w));
    if (GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w))
        gtk_button_clicked(GTK_BUTTON(w));
}

static void edit(const char *id, const char *value, gboolean enter) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_ENTRY(w) && gtk_widget_is_sensitive(w));
    if (!GTK_IS_ENTRY(w) || !gtk_widget_is_sensitive(w)) return;
    gtk_entry_set_text(GTK_ENTRY(w), value);
    if (enter) g_signal_emit_by_name(w, "activate");
}

static void blur(const char *id) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_ENTRY(w));
    if (!GTK_IS_ENTRY(w)) return;
    GdkEvent *event = gdk_event_new(GDK_FOCUS_CHANGE);
    event->focus_change.window = g_object_ref(gtk_widget_get_window(w));
    event->focus_change.in = FALSE;
    gtk_widget_send_focus_change(w, event);
    gdk_event_free(event);
}

static GtkWidget *ancestor(GtkWidget *w, const char *id) {
    while (w && (w = gtk_widget_get_parent(w)))
        if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id)) return w;
    return NULL;
}

// The slot hosts in scripts/forma-select-walk.test.mjs must survive as
// separate native subtrees even though the two cards use the same IDs.
static void check_slots(void) {
    text("body", "body");
    text("glyph", "g");
    text("panel-fill", "panel fill");
    text("wrapped", "wrapped");
    GtkWidget *root = find(window, "root");
    GtkWidget *body = find(window, "body");
    GtkWidget *post = find(window, "post");
    GtkWidget *first = ancestor(body, "card");
    GtkWidget *second = ancestor(find(window, "wrapped"), "card");
    CHECK(first && second && first != second);
    CHECK(ancestor(find(window, "glyph"), "card") == first);
    CHECK(post && ancestor(first, "post") == post);
    CHECK(ancestor(second, "outer"));
    CHECK(ancestor(find(window, "panel-fill"), "frame"));
    CHECK(root);
    if (!root || !body || !post) return;
    CHECK(gtk_widget_get_allocated_width(root) == gtk_widget_get_allocated_width(window));
    int x = -1, y = -1;
    CHECK(gtk_widget_translate_coordinates(post, root, 0, 0, &x, &y));
    CHECK(x == 4 && y == 240);
    CHECK(gtk_widget_get_allocated_width(post) == gtk_widget_get_allocated_width(root) - 8);
    CHECK(gtk_widget_translate_coordinates(body, root, 0, 0, &x, &y));
    // Root left/top padding plus the three 2 px insets in Post and Card.
    CHECK(x == 10 && y == 246);
}

static void check_segments(GtkWidget *group) {
    CHECK(GTK_IS_BOX(group));
    if (!GTK_IS_BOX(group)) return;
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(group)), "Choice"));
    GList *children = gtk_container_get_children(GTK_CONTAINER(group));
    CHECK(g_list_length(children) == 3);
    const char *names[] = {"One", "Two", "Three"};
    for (int i = 0; i < 3; ++i) {
        GtkWidget *button = g_list_nth_data(children, i);
        CHECK(GTK_IS_RADIO_BUTTON(button));
        if (!GTK_IS_RADIO_BUTTON(button)) continue;
        CHECK(!g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), names[i]));
        CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)) == (i == 1));
    }
    g_list_free(children);
}

static void check_icon(GtkWidget *button, const char *fixture) {
    CHECK(GTK_IS_BUTTON(button));
    if (!GTK_IS_BUTTON(button)) return;
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(button)), "Add"));
    GtkWidget *face = gtk_bin_get_child(GTK_BIN(button));
    CHECK(GTK_IS_BOX(face));
    if (!GTK_IS_BOX(face)) return;
    GList *children = gtk_container_get_children(GTK_CONTAINER(face));
    GtkWidget *icon = g_list_nth_data(children, 0);
    CHECK(GTK_IS_DRAWING_AREA(icon) && gtk_widget_get_mapped(icon));
    g_list_free(children);
    if (g_str_has_suffix(fixture, "-icon"))
        text("label", "Add");
    else
        CHECK(gtk_widget_get_allocated_width(button) == 36);
    if (!strcmp(fixture, "icon-toggle-checked"))
        CHECK(GTK_IS_TOGGLE_BUTTON(button) && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)));
    const char *style = !strcmp(fixture, "icon-button-tonal") ? "tinted" :
                        !strcmp(fixture, "icon-button-outlined") ? "bordered" :
                        !strcmp(fixture, "filled-button-icon") ? "filled" : "plain";
    CHECK(gtk_style_context_has_class(gtk_widget_get_style_context(button), style));
}

static void check_desk(void) {
    text("heading", "Windows Desk");
    text("status", "Ready");
    GtkWidget *title = find(window, "title");
    GtkWidget *body = find(window, "body");
    GtkWidget *samples = find(window, "samples");
    GtkWidget *font = find(window, "font");
    GtkWidget *pin = find(window, "pin");
    CHECK(GTK_IS_ENTRY(title) && GTK_IS_TEXT_VIEW(body) && GTK_IS_BOX(samples));
    CHECK(GTK_IS_COMBO_BOX_TEXT(font) && GTK_IS_CHECK_BUTTON(pin));
    if (failures) return;
    CHECK(gtk_widget_get_allocated_width(samples) == 210);
    CHECK(gtk_widget_get_allocated_height(samples) == 180);
    CHECK(gtk_widget_get_allocated_height(title) == 38);
    CHECK(gtk_widget_get_allocated_height(font) == 32);
    CHECK(!g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(font)), "Segoe UI"));
    CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(font), "Georgia"));
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(body));
    CHECK(gtk_text_buffer_get_line_count(buffer) > 6);
    tap("checklist");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Today's checklist"));
    tap("scratch");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Scratchpad"));
    tap("pin");
    CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pin)));
    tap("new");
    CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pin)));
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Untitled"));
    CHECK(gtk_text_buffer_get_char_count(buffer) == 0);
    text("status", "Ready");
    gtk_text_buffer_insert_at_cursor(buffer, "Café\nSão Paulo", -1);
    text("status", "Unsaved changes");
    tap("save");
    text("status", "Ready");
    edit("title", "Viagem", FALSE);
    text("status", "Unsaved changes");
    GtkTextIter begin, end;
    gtk_text_buffer_get_bounds(buffer, &begin, &end);
    char *content = gtk_text_buffer_get_text(buffer, &begin, &end, TRUE);
    CHECK(!strcmp(content, "Café\nSão Paulo"));
    g_free(content);
    tap("welcome");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Welcome to Windows Desk"));
    CHECK(!g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(font)), "Georgia"));
    text("status", "Ready");
}

static void key(GtkWidget *w, guint keyval, GdkModifierType state) {
    GdkEvent *event = gdk_event_new(GDK_KEY_PRESS);
    event->key.window = g_object_ref(gtk_widget_get_window(w));
    event->key.keyval = keyval;
    event->key.state = state;
    gdk_event_set_device(event, gdk_seat_get_keyboard(gdk_display_get_default_seat(gtk_widget_get_display(w))));
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "key-press-event", event, &handled);
    CHECK(handled);
    event->type = GDK_KEY_RELEASE;
    g_signal_emit_by_name(w, "key-release-event", event, &handled);
    gdk_event_free(event);
}

static void check_header(bool push) {
    text(NULL, "Library");
    GtkWidget *title = find(window, NULL);
    if (!title) return;
    GtkWidget *header = gtk_widget_get_parent(title);
    CHECK(atk_object_get_role(gtk_widget_get_accessible(header)) == ATK_ROLE_HEADER);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(title, window, 0, 0, &x, &y));
    CHECK(x == 16);
    // The Rust kernel's 52.6 px heading line and insets round to 53 px.
    CHECK(gtk_widget_get_allocated_height(header) == 53);
    if (!push) return;
    GtkWidget *button = find(window, "push");
    CHECK(GTK_IS_BUTTON(button));
    if (!button) return;
    CHECK(gtk_widget_translate_coordinates(button, window, 0, 0, &x, &y));
    CHECK(x == 0 && y == 453);
    for (int i = 0; i < 2; ++i) {
        tap("push");
        CHECK(!find(window, "push"));
        text(NULL, "Detail");
        if (i == 0) key(window, GDK_KEY_Left, GDK_MOD1_MASK);
        else key(window, GDK_KEY_Back, 0);
        text(NULL, "Library");
        CHECK(find(window, "push") == button);
    }
}

static void check_navigation(GtkWidget *bar) {
    CHECK(GTK_IS_BOX(bar));
    if (!GTK_IS_BOX(bar)) return;
    CHECK(atk_object_get_role(gtk_widget_get_accessible(bar)) == ATK_ROLE_PAGE_TAB_LIST);
    CHECK(gtk_widget_get_allocated_height(bar) == 57);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(bar, window, 0, 0, &x, &y));
    CHECK(x == 0 && y == gtk_widget_get_allocated_height(window) - 57);
    const char *labels[] = {"Home", "Starred", "Settings"};
    const char *panels[] = {"panel-home", "panel-starred", "panel-settings"};
    GList *children = gtk_container_get_children(GTK_CONTAINER(bar));
    CHECK(g_list_length(children) == 3);
    for (int i = 0; i < 3; ++i) {
        GtkWidget *tab = g_list_nth_data(children, i);
        CHECK(GTK_IS_TOGGLE_BUTTON(tab));
        if (!GTK_IS_TOGGLE_BUTTON(tab)) continue;
        AtkObject *accessible = gtk_widget_get_accessible(tab);
        CHECK(atk_object_get_role(accessible) == ATK_ROLE_PAGE_TAB);
        CHECK(!g_strcmp0(atk_object_get_name(accessible), labels[i]));
        CHECK(gtk_widget_get_allocated_width(tab) == gtk_widget_get_allocated_width(bar) / 3);
        CHECK(gtk_widget_get_allocated_height(tab) == 56);
        CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(tab)) == (i == 0));
        if (i > 0) gtk_button_clicked(GTK_BUTTON(tab));
        CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(tab)));
        for (int k = 0; k < 3; ++k) CHECK(!!find(window, panels[k]) == (k == i));
        GtkWidget *panel = find(window, panels[i]);
        if (panel) {
            AtkRelationSet *set = atk_object_ref_relation_set(accessible);
            CHECK(atk_relation_set_contains_target(set, ATK_RELATION_CONTROLLER_FOR,
                                                   gtk_widget_get_accessible(panel)));
            g_object_unref(set);
            if (!i) CHECK(gtk_widget_get_allocated_height(panel) == y);
        }
    }
    if (!failures) {
        GtkWidget *home = children->data, *last = g_list_last(children)->data;
        key(last, GDK_KEY_Right, 0);
        CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == home);
        CHECK(find(window, "panel-settings"));
        gtk_button_clicked(GTK_BUTTON(home));
        CHECK(find(window, "panel-home"));
        CHECK(!find(window, "panel-settings"));
        CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(last)));
    }
    g_list_free(children);
}

// Sample the GTK draw operation after layout. This checks the actual brush
// and the SVG, including a mode change on an already mounted widget.
static unsigned pixel(GtkWidget *w, int x, int y) {
    if (!w) {
        CHECK(w);
        return 0;
    }
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
    cairo_t *cr = cairo_create(surface);
    cairo_translate(cr, -x, -y);
    gtk_widget_draw(w, cr);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    unsigned value;
    memcpy(&value, cairo_image_surface_get_data(surface), sizeof value);
    cairo_surface_destroy(surface);
    return value & 0xffffff;
}

static void check_pin(const char *id, unsigned ground, unsigned card, const char *ink) {
    GtkWidget *preview = find(window, id);
    CHECK(GTK_IS_BOX(preview));
    if (!GTK_IS_BOX(preview)) return;
    CHECK(gtk_widget_get_allocated_width(preview) == 144);
    CHECK(pixel(preview, 5, 20) == ground);
    CHECK(pixel(preview, 24, gtk_widget_get_allocated_height(preview) - 18) == card);
    GtkWidget *label = find(preview, NULL);
    CHECK(GTK_IS_LABEL(label));
    if (!label) return;
    GdkRGBA expected, actual;
    CHECK(gdk_rgba_parse(&expected, ink));
    gtk_style_context_get_color(gtk_widget_get_style_context(label), GTK_STATE_FLAG_NORMAL, &actual);
    CHECK(gdk_rgba_equal(&actual, &expected));
}

static void check_theme(bool dark) {
    GtkWidget *page = find(window, "page"), *card = find(window, "card");
    CHECK(GTK_IS_BOX(page) && GTK_IS_BOX(card));
    if (!page || !card) return;
    CHECK(gtk_widget_get_allocated_height(page) == gtk_widget_get_allocated_height(window));
    CHECK(pixel(page, 1, 1) == (dark ? 0 : 0xffffff));
    CHECK(pixel(find(window, "dim"), 9, 18) == 0x1d9bf0);
    GtkBorder border;
    gtk_style_context_get_border(gtk_widget_get_style_context(card), GTK_STATE_FLAG_NORMAL, &border);
    CHECK(border.left == 1 && border.bottom == 1);
    GList *children = gtk_container_get_children(GTK_CONTAINER(card));
    GtkWidget *gradient = g_list_nth_data(children, 2), *svg = g_list_nth_data(children, 3);
    g_list_free(children);
    CHECK(GTK_IS_BOX(gradient) && GTK_IS_DRAWING_AREA(svg));
    if (!gradient || !svg) return;
    CHECK(gtk_widget_get_allocated_width(svg) == 24);
    CHECK(pixel(svg, 12, 12) == (dark ? 0x1a5c8a : 0x8ecdf8));
    CHECK(pixel(gradient, 8, 12) != pixel(gradient, gtk_widget_get_allocated_width(gradient) - 9, 12));
    check_pin("light", 0xffffff, 0xf1f3f5, "#0f1419");
    check_pin("dim-preview", 0x15202b, 0x1e2732, "#f7f9f9");
    check_pin("black-preview", 0x000000, 0x16181c, "#e7e9ea");
    tap("dim");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(page, 1, 1) == (dark ? 0x15202b : 0xffffff));
    CHECK(pixel(card, 7, 20) == (dark ? 0x1e2732 : 0xf1f3f5));
    CHECK(pixel(svg, 12, 12) == (dark ? 0x2b7bb5 : 0x8ecdf8));
    tap("swap");
    gtk_container_check_resize(GTK_CONTAINER(window));
    check_pin("dim-preview", 0x000000, 0x16181c, "#e7e9ea");
    check_pin("black-preview", 0x15202b, 0x1e2732, "#f7f9f9");
    tap("black");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(page, 1, 1) == (dark ? 0 : 0xffffff));
    CHECK(pixel(card, 7, 20) == (dark ? 0x16181c : 0xf1f3f5));
    check_pin("black-preview", 0x15202b, 0x1e2732, "#f7f9f9");
}

static void check_forma(bool dark) {
    const char *ids[] = {"window", "pinned", "android-window", "android-pinned"};
    GdkRGBA warm, cool;
    CHECK(gdk_rgba_parse(&warm, dark ? "#ff6b6b" : "#c8102e"));
    CHECK(gdk_rgba_parse(&cool, dark ? "#64b5f6" : "#0a7aff"));
    for (int phase = 0; phase < 2; ++phase) {
        if (phase) tap("flip");
        for (size_t i = 0; i < G_N_ELEMENTS(ids); ++i) {
            GtkWidget *slot = find(window, ids[i]);
            CHECK(GTK_IS_BOX(slot));
            if (!slot) continue;
            CHECK(gtk_widget_get_allocated_height(slot) == 60);
            GdkRGBA actual;
            bool found = gtk_style_context_lookup_color(gtk_widget_get_style_context(slot),
                                                        "exact_swatch_fill", &actual);
            CHECK(found && gdk_rgba_equal(&actual, (phase || i % 2) ? &cool : &warm));
        }
        // The Apple view and Android hatch have no Linux implementation.
        text("window-said", " ×0");
        text("pinned-said", " ×0");
    }
}

// Follow apps/orientation-fixture/test/drive.mjs, including the dialog
// steps the original headless Linux drive skips.
static void check_orientation(void) {
    CHECK(!ex_orientation() && !ex_wake());
    text("page-word", "Page: none");
    GtkWidget *first = find(window, "page-none"), *last = find(window, "page-sideways");
    CHECK(first && last);
    if (!first || !last) return;
    int x, y, x2, y2;
    CHECK(gtk_widget_translate_coordinates(first, window, 0, 0, &x, &y));
    CHECK(gtk_widget_translate_coordinates(last, window, 0, 0, &x2, &y2));
    CHECK(y2 > y && y2 < y + 2 * (gtk_widget_get_allocated_height(first) + 8));
    tap("page-portrait");
    CHECK(ex_orientation() == 3);
    tap("page-none");
    CHECK(!ex_orientation());
    tap("page-current");
    CHECK(ex_orientation() == 31);
    tap("page-none");
    CHECK(!ex_orientation());
    tap("page-landscape");
    text("page-word", "Page: landscape");
    CHECK(ex_orientation() == 12);
    GtkWidget *open = find(window, "open-dialog");
    CHECK(open);
    if (!open) return;
    gtk_widget_grab_focus(open);
    for (int i = 0; i < 2; ++i) {
        tap("open-dialog");
        CHECK(ex_wake() && ex_orientation() == 12);
        GtkWidget *dialog = find(window, "dialog");
        CHECK(dialog && find(window, "dialog-wakelock") && !gtk_widget_is_sensitive(open));
        if (!dialog) return;
        CHECK(atk_object_get_role(gtk_widget_get_accessible(dialog)) == ATK_ROLE_DIALOG);
        CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "close-dialog"));
        if (i) key(window, GDK_KEY_Escape, 0);
        else tap("close-dialog");
        CHECK(!ex_wake() && !find(window, "dialog") && gtk_widget_is_sensitive(open));
        CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == open);
    }
    tap("page-portrait");
    tap("open-sheet");
    CHECK(!gtk_widget_is_sensitive(open));
    text("sheet-word", "Sheet: landscape");
    CHECK(ex_orientation() == 12);
    tap("sheet-none");
    CHECK(ex_orientation() == 3);
    tap("sheet-landscape");
    tap("open-over");
    CHECK(ex_orientation() == 12 && find(window, "over"));
    GtkWidget *under = find(window, "sheet");
    CHECK(under && !gtk_widget_is_sensitive(under));
    tap("close-over");
    CHECK(under && gtk_widget_is_sensitive(under));
    tap("close-sheet");
    CHECK(ex_orientation() == 3 && !find(window, "sheet"));
    tap("page-none");
    tap("root-portrait");
    tap("open-landscape");
    CHECK(ex_orientation() == 12 && !find(window, "page"));
    text(NULL, "Landscape");
    tap("landscape-back");
    CHECK(ex_orientation() == 3);
    tap("page-any");
    CHECK(ex_orientation() == 15);
    tap("page-portrait");
    tap("side-landscape");
    CHECK(ex_orientation() == -1);
    tap("side-none");
    tap("page-sideways");
    text("page-word", "Page: sideways");
    CHECK(ex_orientation() == 3);
}

#ifdef EX_LISTEN_HOST
#include <errno.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static char *private_dir;
static struct sockaddr_un address = {.sun_family = AF_UNIX};

const char *test_listen_dir(void) {
    if (!private_dir) {
        private_dir = g_dir_make_tmp("exact-listen-XXXXXX", NULL);
        g_assert_nonnull(private_dir);
        int len = g_snprintf(address.sun_path, sizeof address.sun_path, "%s/echo.sock", private_dir);
        g_assert_cmpint(len, <, (int)sizeof address.sun_path);
    }
    return private_dir;
}

static int client(void) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    g_assert_cmpint(fd, >=, 0);
    g_assert_cmpint(connect(fd, (struct sockaddr *)&address, sizeof address), ==, 0);
    return fd;
}

static void send_text(int fd, const char *line) {
    size_t n = strlen(line);
    CHECK(send(fd, line, n, MSG_NOSIGNAL) == (ssize_t)n);
}

static void expect_response(int fd, const char *line) {
    char bytes[2048];
    size_t remain = strlen(line);
    while (remain) {
        ssize_t n = recv(fd, bytes, MIN(remain, sizeof bytes), MSG_DONTWAIT);
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            g_main_context_iteration(NULL, TRUE);
            continue;
        }
        CHECK(n > 0);
        if (n <= 0) return;
        CHECK(!memcmp(bytes, line, n));
        line += n;
        remain -= n;
    }
}

static gboolean listener_deadline(gpointer data) {
    (void)data;
    g_error("Timed out waiting for the fixture's local socket");
    return G_SOURCE_REMOVE;
}

static void await_line(const char *id, const char *value) {
    while (!find(window, id)) g_main_context_iteration(NULL, TRUE);
    text(id, value);
}

static void check_listener(void) {
    guint timeout = g_timeout_add_seconds(15, listener_deadline, NULL);
    text("path", "/tmp/exact-listen-fixture/echo.sock");
    text("status", "listening");
    CHECK(!find(window, "unsupported"));
    struct stat original, newer;
    CHECK(!stat(address.sun_path, &original) && (original.st_mode & 0777) == 0600);
    int a = client();
    send_text(a, "São Paulo\r\nlater\n");
    expect_response(a, "echo: São Paulo\n");
    await_line("line-1", "1: São Paulo");
    await_line("line-2", "1: later");
    int b = client();
    send_text(b, "later\n");
    await_line("line-3", "2: later");
    GtkWidget *answer = find(window, "answer");
    CHECK(GTK_IS_BUTTON(answer));
    if (GTK_IS_BUTTON(answer))
        CHECK(!g_strcmp0(gtk_button_get_label(GTK_BUTTON(answer)), "Answer later (2)"));
    tap("answer");
    expect_response(a, "later: answered\n");
    await_line("line-4", "1 ended (app)");
    close(a);
    tap("answer");
    expect_response(b, "later: answered\n");
    await_line("line-5", "2 ended (app)");
    close(b);
    a = client();
    send_text(a, "hi\nbye\n");
    expect_response(a, "echo: hi\n");
    await_line("line-7", "3: bye");
    await_line("line-8", "3 ended (app)");
    close(a);
    a = client();
    char limit[952];
    memset(limit, 'a', 950);
    limit[950] = '\r';
    limit[951] = 0;
    send_text(a, limit);
    send_text(a, "\n");
    limit[950] = '\n';
    expect_response(a, "echo: ");
    expect_response(a, limit);
    limit[950] = 'a';
    send_text(a, limit);
    await_line("line-10", "4 ended (overflow)");
    close(a);
    a = client();
    send_text(a, "later\n");
    await_line("line-11", "5: later");
    close(a);
    await_line("line-12", "5 ended (peer)");
    if (GTK_IS_BUTTON(answer))
        CHECK(!g_strcmp0(gtk_button_get_label(GTK_BUTTON(answer)), "Answer later (0)"));
    tap("focus");
    tap("toggle");
    text("status", "off");
    CHECK(stat(address.sun_path, &original) && errno == ENOENT);
    // The test claims a competing socket inside its private directory.
    int other = socket(AF_UNIX, SOCK_STREAM, 0);
    g_assert_cmpint(bind(other, (struct sockaddr *)&address, sizeof address), ==, 0);
    g_assert_cmpint(listen(other, 4), ==, 0);
    CHECK(!stat(address.sun_path, &original));
    tap("toggle");
    text("status", "error AddressInUse: socket is listening");
    tap("take-over");
    text("status", "listening");
    CHECK(!stat(address.sun_path, &newer) && newer.st_ino != original.st_ino);
    close(other);
    a = client();
    send_text(a, "again\n");
    expect_response(a, "echo: again\n");
    close(a);
    // A replacement keeps its name when the displaced holder stops.
    CHECK(!unlink(address.sun_path));
    other = socket(AF_UNIX, SOCK_STREAM, 0);
    g_assert_cmpint(bind(other, (struct sockaddr *)&address, sizeof address), ==, 0);
    g_assert_cmpint(listen(other, 4), ==, 0);
    CHECK(!stat(address.sun_path, &original));
    tap("toggle");
    CHECK(!stat(address.sun_path, &newer) && newer.st_ino == original.st_ino);
    close(other);
    CHECK(!unlink(address.sun_path));
    CHECK(g_file_set_contents(address.sun_path, "keep", 4, NULL));
    tap("toggle");
    text("status", "error Refused: not a user-owned socket");
    tap("toggle");
    CHECK(!stat(address.sun_path, &original) && S_ISREG(original.st_mode) && original.st_size == 4);
    CHECK(!unlink(address.sun_path));
    char *lock = g_strconcat(address.sun_path, ".lock", NULL);
    CHECK(!unlink(lock));
    g_free(lock);
    CHECK(!rmdir(private_dir));
    g_clear_pointer(&private_dir, g_free);
    g_source_remove(timeout);
}
#endif

#ifdef EX_HTTP_HOST
#include <curl/curl.h>
extern void drain_requests(void);

// Only the transfer is replaced. The worker, body limit, delivery on the
// main loop and the Contract's handling of the reply are exercised as usual.
long test_fetch(const char *url, curl_write_callback write_chunk, void *target) {
#ifdef EX_MODERN_HOST
#ifdef EX_LIST_HOST
    if (g_str_has_prefix(url, "https://list.example/")) {
        extern long test_page(const char *url, curl_write_callback write_chunk, void *target);
        return test_page(url, write_chunk, target);
    }
#endif
    if (!strcmp(url, "https://products.example/items")) {
        char products[] = "[{\"id\":12,\"title\":\"Bottle\"}]";
        return write_chunk(products, 1, strlen(products), target) == strlen(products) ? 200 : 0;
    }
    if (!strcmp(url, "http://127.0.0.1:1/rows")) {
        GString *json = g_string_new("[");
        for (int i = 0; i < 12; ++i)
            g_string_append_printf(json, "%s{\"id\":%d,\"url\":\"http://127.0.0.1:1/%s\"}",
                                   i ? "," : "", i, i == 11 ? "slow" : "image");
        g_string_append_c(json, ']');
        bool ok = write_chunk(json->str, 1, json->len, target) == json->len;
        g_string_free(json, TRUE);
        return ok ? 200 : 0;
    }
#endif
    static int berlin;
    char forecast[] = "{\"current\":{\"temperature_2m\":17.8,\"apparent_temperature\":15.1,"
                      "\"wind_speed_10m\":8.3,\"relative_humidity_2m\":81}}";
    char places[] = "{\"results\":[{\"id\":11,\"name\":\"São Paulo\",\"admin1\":\"SP\","
                    "\"country\":\"Brazil\",\"latitude\":-23.55,\"longitude\":-46.63},"
                    "{\"id\":22,\"name\":\"São Pedro\",\"country\":\"Brazil\","
                    "\"latitude\":-22.55,\"longitude\":-47.91}]}";
    char *json = forecast;
    long code = 200;
    if (g_str_has_prefix(url, "https://api.open-meteo.com/v1/forecast?latitude=52.52&longitude=13.41&")) {
        switch (++berlin) {
        case 1: return 0;
        case 2: code = 503; break;
        case 3: {
            char *body = g_malloc0(65536);
            size_t n = write_chunk(body, 1, 65535, target);
            size_t extra = write_chunk(body + 65535, 1, 1, target);
            g_free(body);
            g_assert_cmpuint(n, ==, 65535);
            g_assert_cmpuint(extra, ==, 0);
            return 0;
        }
        }
    } else if (g_str_has_prefix(url, "https://geocoding-api.open-meteo.com/v1/search?name=")) {
        if (strstr(url, "name=S%C3%A3o%20P&count=6&")) json = places;
        else if (strstr(url, "name=zz&count=6&")) json = "{}";
        else g_error("Unexpected query %s", url);
    } else if (!g_str_has_prefix(url, "https://api.open-meteo.com/v1/forecast?latitude=-23.55&longitude=-46.63&"))
        g_error("Unexpected forecast %s", url);
    size_t n = strlen(json);
    return write_chunk(json, 1, 1, target) == 1 && write_chunk(json + 1, 1, n - 1, target) == n - 1
               ? code : 0;
}

static void check_weather(void) {
    GtkWidget *query = find(window, "query");
    CHECK(GTK_IS_SEARCH_ENTRY(query));
    if (!GTK_IS_SEARCH_ENTRY(query)) return;
    CHECK(!g_strcmp0(gtk_entry_get_placeholder_text(GTK_ENTRY(query)), "Find a city"));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(query)), "Find a city"));
    int x, y;
    CHECK(gtk_widget_translate_coordinates(query, window, 0, 0, &x, &y));
    CHECK(x == 20 && y == 20);
    // apps/weather-now/app.test.contract starts with two failed attempts.
    for (int i = 0; i < 3; ++i) {
        drain_requests();
        text("city", "Berlin");
        text("error", "The weather couldn't be reached.");
        CHECK(!find(window, "temp"));
        tap("retry");
        GtkWidget *loading = find(window, "loading");
        CHECK(GTK_IS_SPINNER(loading));
        if (loading) CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(loading)), "Loading"));
    }
    drain_requests();
    text("temp", "18°");
    text("feels", "Feels like 15°");
    text("wind", "Wind 8 km/h · Humidity 81%");
    CHECK(!find(window, "loading") && !find(window, "retry"));
    edit("query", " z ", FALSE);
    drain_requests();
    CHECK(!find(window, "places"));
    edit("query", "zz", FALSE);
    drain_requests();
    text("none", "No places found.");
    edit("query", "  São P ", FALSE);
    drain_requests();
    CHECK(!find(window, "none") && !find(window, "city"));
    GtkWidget *row = find(window, "place-11");
    GtkWidget *second = find(window, "place-22");
    CHECK(GTK_IS_BUTTON(row) && GTK_IS_BUTTON(second));
    if (!row || !second) return;
    CHECK(ancestor(row, "places"));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(row)), "São Paulo SP, Brazil"));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(second)), "São Pedro Brazil"));
    gtk_container_check_resize(GTK_CONTAINER(window));
    GtkWidget *title = find(row, NULL);
    CHECK(GTK_IS_LABEL(title));
    if (GTK_IS_LABEL(title)) {
        CHECK(!strcmp(gtk_label_get_text(GTK_LABEL(title)), "São Paulo"));
        CHECK(gtk_widget_translate_coordinates(title, row, 0, 0, &x, &y));
        CHECK(x == 16 && y == 8);
    }
    // Change the query before the previous response can be delivered.
    edit("query", "zz", FALSE);
    edit("query", "São P", FALSE);
    drain_requests();
    CHECK(!find(window, "none"));
    tap("place-11");
    CHECK(!*gtk_entry_get_text(GTK_ENTRY(query)) && !find(window, "places"));
    drain_requests();
    text("city", "São Paulo");
    text("temp", "18°");
    // The window closes while this request still awaits delivery.
    edit("query", "zz", FALSE);
    CHECK(find(window, "places") && !find(window, "none"));
}
#endif

// Rasterize the actual GTK widget, including any overflow at its edges.
static GBytes *sample(GtkWidget *w) {
    int width = gtk_widget_get_allocated_width(w) + 24;
    int height = gtk_widget_get_allocated_height(w) + 24;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t *cr = cairo_create(surface);
    cairo_translate(cr, 12, 12);
    gtk_widget_draw(w, cr);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    GBytes *pixels = g_bytes_new(cairo_image_surface_get_data(surface),
                                 cairo_image_surface_get_stride(surface) * height);
    cairo_surface_destroy(surface);
    return pixels;
}

static bool same_sample(GtkWidget *w, GBytes *before) {
    GBytes *after = sample(w);
    bool same = g_bytes_equal(before, after);
    g_bytes_unref(after);
    return same;
}

static gboolean count_draw(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)w;
    (void)cr;
    ++*(int *)data;
    return FALSE;
}

static gboolean expire(gpointer data) {
    *(bool *)data = true;
    return G_SOURCE_REMOVE;
}

static void wait_for_draws(GtkWidget *w, int count) {
    int draws = 0;
    bool expired = false;
    gulong handler = g_signal_connect(w, "draw", G_CALLBACK(count_draw), &draws);
    guint deadline = g_timeout_add_seconds(4, expire, &expired);
    while (!expired && draws < count) g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(deadline);
    g_signal_handler_disconnect(w, handler);
    CHECK(draws == count);
}

static void ink(GtkWidget *w, const char *hex) {
    GdkRGBA expected, actual;
    CHECK(gdk_rgba_parse(&expected, hex));
    gtk_style_context_get_color(gtk_widget_get_style_context(w), GTK_STATE_FLAG_NORMAL, &actual);
    CHECK(gdk_rgba_equal(&actual, &expected));
}

static GtkWidget *child_at(GtkWidget *w, int index) {
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *child = g_list_nth_data(children, index);
    g_list_free(children);
    return child;
}

static void check_sparkline(bool dark) {
    const unsigned avatars[] = {0xf59e0b, 0x6366f1, 0x10b981, 0xef4444, 0x0ea5e9, 0xa855f7};
    GtkWidget *page = find(window, "sparkline"), *rows = find(window, "rows");
    GtkWidget *a = find(window, "chart-c0"), *b = find(window, "chart-c1");
    GtkWidget *last = find(window, "chart-c39"), *freeze = find(window, "freeze");
    CHECK(page && rows && a && b && last && freeze);
    if (!page || !rows || !a || !b || !last || !freeze) return;
    CHECK(!strcmp(gtk_label_get_text(GTK_LABEL(find(freeze, NULL))), "Freeze"));
    tap("freeze");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(!strcmp(gtk_label_get_text(GTK_LABEL(find(freeze, NULL))), "Run"));
    CHECK(pixel(page, 1, 1) == (dark ? 0x121212 : 0xffffff));
    CHECK(gtk_widget_get_allocated_height(rows) == 40 * 64);
    for (int i = 0; i < 6; ++i) {
        char id[32];
        g_snprintf(id, sizeof id, "row-c%d", i);
        GtkWidget *row = find(rows, id);
        GtkWidget *avatar = child_at(row, 0), *chart = child_at(row, 2);
        GtkWidget *pill = child_at(child_at(row, 3), 1);
        bool up = gtk_label_get_text(GTK_LABEL(pill))[0] == '+';
        CHECK(up == (i >= 3));
        CHECK(gtk_widget_get_allocated_height(row) == 64);
        CHECK(gtk_widget_get_allocated_width(chart) == 96);
        CHECK(gtk_widget_get_allocated_height(chart) == 32);
        int x, y;
        CHECK(gtk_widget_translate_coordinates(avatar, row, 0, 0, &x, &y));
        CHECK(x == 16 && y == 16);
        CHECK(pixel(avatar, 5, 16) == avatars[i]);
        CHECK(pixel(pill, 3, 10) == (up ? (dark ? 0x4ade80 : 0x15803d) : (dark ? 0xf87171 : 0xb91c1c)));
        ink(find(avatar, NULL), "#000");
        ink(child_at(child_at(row, 1), 1), dark ? "#bdbdbd" : "#474747");
        ink(chart, up ? "#16a34a" : "#dc2626");
        ink(pill, dark ? "#000" : "#fff");
    }
    GBytes *first = sample(a), *second = sample(b);
    CHECK(same_sample(a, first));
    tap("tick");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(!same_sample(a, first));
    CHECK(same_sample(b, second));
    g_bytes_unref(first);
    g_bytes_unref(second);

    tap("freeze");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(!strcmp(gtk_label_get_text(GTK_LABEL(find(freeze, NULL))), "Freeze"));
    first = sample(a);
    wait_for_draws(a, 3);
    CHECK(!same_sample(a, first));
    g_bytes_unref(first);
    GtkWidget *scroll = gtk_widget_get_ancestor(rows, GTK_TYPE_SCROLLED_WINDOW);
    GtkAdjustment *adj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
    gtk_adjustment_set_value(adj, gtk_adjustment_get_upper(adj));
    wait_for_draws(last, 3);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(last, page, 0, 0, &x, &y));
    CHECK(y + 32 <= gtk_widget_get_allocated_height(page));
    CHECK(gtk_widget_translate_coordinates(freeze, page, 0, 0, &x, &y) && y == 10);
}

#ifdef EX_MOTION_HOST
extern void motion_clock(int ms);

static unsigned paint(const char *id, int x, int y) {
    return pixel(find(window, id), x, y);
}

static bool press_at(const char *id, double x, double y) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_DRAWING_AREA(w));
    if (!w) return false;
    GdkEventButton event = {
        .type = GDK_BUTTON_PRESS, .window = gtk_widget_get_window(w), .send_event = TRUE,
        .x = x, .y = y, .button = 1
    };
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "button-press-event", &event, &handled);
    gtk_container_check_resize(GTK_CONTAINER(window));
    return handled;
}

static void gallery_page(int page) {
    char id[32];
    g_snprintf(id, sizeof id, "page-%d", page);
    tap(id);
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(find(window, "gallery"), 1, 1) == 0xffffff);
    CHECK(paint(id, 6, 12) == 0xe2e8f0);
}

static void check_svg_gallery(void) {
    const unsigned tile = 0xf8fafc;
    gallery_page(1);
    GtkWidget *first = find(window, "fx-shapes"), *ratio = find(window, "fx-ratio");
    CHECK(first && ratio);
    if (!first || !ratio) return;
    CHECK(gtk_widget_get_allocated_width(first) == 120 && gtk_widget_get_allocated_height(first) == 80);
    CHECK(gtk_widget_get_allocated_height(ratio) == 60);
    CHECK(pixel(first, 22, 20) == 0x0ea5e9 && pixel(first, 84, 22) == 0xa855f7);
    CHECK(paint("fx-icon", 60, 40) == 0xe11d48);
    CHECK(paint("fx-style", 60, 23) == tile && paint("fx-style", 96, 23) == 0x0891b2);
    CHECK(paint("fx-style", 60, 54) == tile);
    CHECK(paint("fx-nested", 84, 40) == 0xeab308);
    gallery_page(2);
    CHECK(!find(window, "fx-shapes"));
    CHECK(paint("fx-color", 24, 20) == 0x8a5498);
    CHECK(paint("fx-boxcolor", 10, 10) == 0x0d602c);
    CHECK(paint("fx-spin", 40, 16) == 0x0ea5e9);
    gallery_page(3);
    CHECK(paint("fx-use", 21, 23) == 0xf59e0b && paint("fx-use", 60, 23) == 0x10b981);
    CHECK(paint("fx-sprite", 60, 40) == 0xa855f7);
    CHECK(paint("fx-badge-#f43f5e", 40, 40) != paint("fx-badge-#14b8a6", 40, 40));
    CHECK(paint("fx-order", 88, 40) == 0x22c55e);
    gallery_page(4);
    CHECK(paint("fx-bbox", 94, 44) == 0xa855f7 && paint("fx-bbox", 82, 24) == tile);
    CHECK(paint("fx-rules", 106, 48) == tile);
    CHECK(paint("fx-polygon-small", 30, 8) == 0xef4444 && paint("fx-polygon-small", 2, 38) == tile);
    CHECK(paint("fx-ellipse-percent", 60, 40) == 0x2563eb && paint("fx-ellipse-percent", 1, 1) == tile);
    gallery_page(5);
    bool title = false;
    GtkWidget *axis = find(window, "fx-axis");
    for (int y = 14; y < 30 && !title; ++y)
        for (int x = 30; x < 90 && !title; ++x)
            title = pixel(axis, x, y) != tile;
    CHECK(title);
    gallery_page(6);
    text("picked-label", "none");
    CHECK(press_at("fx-hit", 60, 40));
    text("picked-label", "disc");
    CHECK(paint("fx-hit", 60, 24) == 0x16a34a);
    CHECK(press_at("fx-hit", 5, 5));
    text("picked-label", "back");
    CHECK(press_at("fx-bars", 60, 40));
    text("picked-label", "bars");
    CHECK(paint("fx-bars", 60, 40) == 0xf59e0b);
    CHECK(press_at("fx-bars", 60, 20));
    text("picked-label", "line");
    CHECK(!press_at("fx-bars", 3, 2));
    text("picked-label", "line");
    gallery_page(7);
    CHECK(paint("fx-arrows", 35, 40) == 0xffffff);
    CHECK(paint("fx-arrows", 35, 18) == 0x0f172a);
    gallery_page(8);
    CHECK(paint("fx-mask-lum", 34, 40) == tile && paint("fx-mask-lum", 54, 40) == 0x2563eb);
    CHECK(paint("web-foreign", 60, 40) == 0xe0f2fe);
    gallery_page(9);
    unsigned red = paint("fx-huge-region", 34, 38);
    CHECK((red == 0xef4444 || red == 0xef4545) && paint("fx-huge-region", 90, 40) == tile);
    CHECK(paint("fx-image-filter", 32, 27) == 0xc0392b);
    CHECK(paint("fx-image-filter", 86, 27) != paint("fx-image-filter", 32, 27));
    unsigned gray = paint("fx-box-filter", 21, 40);
    CHECK((gray >> 16) == (gray & 255) && (gray & 255) == ((gray >> 8) & 255));
    gallery_page(10);
    CHECK(paint("fx-geometry", 60, 16) == 0x2563eb && paint("fx-geometry", 90, 56) == 0xa855f7);
    CHECK(paint("fx-mix", 22, 22) != 0x2563eb && paint("fx-mix", 22, 22) != tile);
    gallery_page(1);
    CHECK(pixel(first, 22, 20) == 0x0ea5e9);
}

static void check_motion(void) {
    static const char *tiles[] = {
        "fx-gif", "fx-once", "fx-zero", "fx-large", "fx-webp", "fx-alpha", "fx-round",
        "fx-sweep", "fx-pulse", "fx-spin", "fx-glow", "fx-steps", "fx-tour", "fx-origin",
        "fx-held", "fx-blur", "fx-padded", "fx-shadow", "fx-svgblur"
    };
    const unsigned pale = 0xf1f5f9, black = 0x0f172a;
    const unsigned red = 0xdc2626, blue = 0x2563eb, green = 0x16a34a;
    const unsigned amber = 0xf59e0b, purple = 0x9333ea;
    for (size_t j = 0; j < G_N_ELEMENTS(tiles); ++j) {
        GtkWidget *tile = find(window, tiles[j]);
        CHECK(GTK_IS_DRAWING_AREA(tile));
        if (!tile) return;
        CHECK(gtk_widget_get_allocated_width(tile) == 64 && gtk_widget_get_allocated_height(tile) == 64);
    }
    GtkWidget *gif = find(window, "fx-gif"), *held = find(window, "fx-held");
    int x, y;
    CHECK(gtk_widget_translate_coordinates(find(window, "fx-once"), gif, 0, 0, &x, &y) && x == 72 && y == 0);
    CHECK(!strcmp(atk_object_get_name(gtk_widget_get_accessible(gif)), "Four frames, uneven delays"));
    CHECK(!find(window, "skeleton"));
    CHECK(pixel(gif, 56, 8) == red && pixel(gif, 8, 8) == 0xffffff);
    CHECK(paint("fx-round", 63, 0) == 0);
    CHECK(paint("fx-large", 56, 8) == 0xffffff);
    CHECK(paint("fx-webp", 8, 8) == blue);
    CHECK(paint("fx-alpha", 8, 8) == pale && paint("fx-alpha", 32, 32) != pale);
    CHECK(paint("fx-zero", 56, 8) == green);
    CHECK(paint("fx-glow", 32, 32) == green);
    CHECK(paint("fx-origin", 22, 4) == black);
    CHECK(paint("fx-sweep", 32, 32) == pale);
    CHECK(paint("fx-pulse", 20, 32) == pale);
    CHECK(paint("fx-spin", 32, 20) == pale);
    CHECK(paint("fx-steps", 4, 4) == purple);
    CHECK(paint("fx-blur", 14, 32) != pale && paint("fx-svgblur", 16, 32) != pale);
    CHECK(paint("fx-padded", 32, 32) == green);
    CHECK(paint("fx-shadow", 47, 46) == pale);
    GBytes *fixed = sample(held), *tour = sample(find(window, "fx-tour"));

    // Wait for the real timer. Only animation sampling uses a controlled clock.
    bool expired = false;
    guint deadline = g_timeout_add_seconds(4, expire, &expired);
    while (!expired && ex_timer_delay(0) > 0) g_main_context_iteration(NULL, TRUE);
    if (!expired) g_source_remove(deadline);
    CHECK(!expired && ex_timer_delay(0) == -1);
    gtk_container_check_resize(GTK_CONTAINER(window));
    motion_clock(110);
    CHECK(pixel(gif, 8, 8) == blue);
    CHECK(paint("fx-zero", 56, 8) == amber);
    CHECK(paint("fx-once", 56, 8) == red);
    CHECK(paint("fx-steps", 4, 4) == purple);
    motion_clock(260);
    CHECK(pixel(gif, 8, 8) == blue);
    CHECK(paint("fx-zero", 56, 8) == purple);
    CHECK(paint("fx-webp", 8, 8) == red);
    CHECK(paint("fx-steps", 4, 4) == pale && paint("fx-steps", 10, 10) == purple);
    CHECK(paint("fx-spin", 32, 20) == black);
    motion_clock(340);
    CHECK(pixel(gif, 8, 8) == green);
    CHECK(paint("fx-once", 56, 8) == green);
    motion_clock(505);
    CHECK(pixel(gif, 8, 8) == amber);
    CHECK(paint("fx-sweep", 32, 32) != pale);
    CHECK(paint("fx-pulse", 20, 32) == black);
    CHECK(paint("fx-origin", 22, 4) == pale);
    CHECK(paint("fx-glow", 32, 32) != green);
    CHECK(!same_sample(find(window, "fx-tour"), tour));
    CHECK(same_sample(held, fixed));
    CHECK(paint("fx-webp", 54, 54) == green);
    motion_clock(905);
    CHECK(paint("fx-webp", 54, 54) == blue);
    motion_clock(1805);
    CHECK(paint("fx-once", 56, 8) == green);
    CHECK(paint("fx-webp", 54, 54) == green);
    CHECK(paint("fx-large", 56, 8) == purple);
    CHECK(paint("fx-blur", 14, 32) == pale && paint("fx-svgblur", 16, 32) == pale);
    CHECK(paint("fx-shadow", 47, 46) != pale);
    CHECK(paint("fx-padded", 32, 32) == 0x7f7f7f);
    CHECK(same_sample(held, fixed));
    g_bytes_unref(fixed);
    g_bytes_unref(tour);

    motion_clock(0);
    tap("page-2");
    gtk_container_check_resize(GTK_CONTAINER(window));
    GtkWidget *list = find(window, "skeleton");
    CHECK(list && !find(window, "fx-gif"));
    if (!list) return;
    GtkWidget *avatar = child_at(child_at(list, 0), 0);
    CHECK(gtk_widget_get_allocated_height(list) == 12 * 40 + 11 * 10);
    unsigned idle = pixel(avatar, 20, 20);
    motion_clock(450);
    CHECK(pixel(avatar, 20, 20) != idle);
    motion_clock(-1);
    tap("page-1");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(find(window, "fx-gif") && !find(window, "skeleton"));
    CHECK(paint("fx-padded", 32, 32) == 0x7f7f7f);
    GtkWidget *spin = find(window, "fx-spin");
    GBytes *before = sample(spin);
    wait_for_draws(spin, 3);
    CHECK(!same_sample(spin, before));
    g_bytes_unref(before);
}
#endif

static void await_probe(const char *expected) {
    bool expired = false;
    guint deadline = g_timeout_add_seconds(4, expire, &expired);
    while (!expired) {
        GtkWidget *result = find(window, "rust-result");
        if (result && !strcmp(gtk_label_get_text(GTK_LABEL(result)), expected)) break;
        g_main_context_iteration(NULL, TRUE);
    }
    if (!expired) g_source_remove(deadline);
    CHECK(!expired);
    text("rust-result", expected);
}

static void check_lab(void) {
    GtkWidget *page = find(window, "update-lab"), *note = find(window, "note");
    CHECK(page && GTK_IS_ENTRY(note));
    if (!page || !GTK_IS_ENTRY(note)) return;
    text("contract-version", "Contract v26");
    GtkWidget *counter = find(window, "counter");
    int x, y;
    CHECK(gtk_widget_translate_coordinates(find(window, "increment"), counter, 0, 0, &x, &y));
    CHECK(x == gtk_widget_get_allocated_width(counter) + 12);
    text("counter", "Counter: 1");
    text("live-status", "Live probes · every 250 ms");
    text("rust-constants", "Baked through Rust: Rust v13 × 2");
    CHECK(pixel(page, 1, 1) == 0xf3f5f9);
    CHECK(gtk_widget_get_allocated_height(note) >= 40);
    ink(note, "#23304a");
    CHECK(!find(window, "run-ts") && !find(window, "run-rust"));
    await_probe("1 → 2");
    text("ts-version", "TS v13");
    text("rust-version", "Rust v13");
    text("rust-executor", "Executor: Native");
    text("ts-result", "1 → 4");

    tap("toggle-live");
    text("live-status", "Live probes paused");
    edit("note", "Um café", FALSE);
    tap("increment");
    text("counter", "Counter: 2");
    text("ts-result", "1 → 4");
    text("rust-result", "1 → 2");
    tap("run-ts");
    text("ts-result", "2 → 8");
    text("rust-result", "1 → 2");
    tap("run-rust");
    text("rust-result", "2 → 4");
    tap("toggle-live");
    CHECK(!find(window, "run-ts") && !find(window, "run-rust"));
    tap("increment");
    await_probe("3 → 6");
    text("ts-result", "3 → 12");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(note)), "Um café"));
    tap("reset");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(note)), "Keep this note through a reload"));
    await_probe("1 → 2");
    text("ts-result", "1 → 4");
}

#ifdef EX_HTTP_HOST
#include "gtk-storm-test.h"
#endif
#ifdef EX_MAP_HOST
#include "gtk-map-test.h"
#endif
#ifdef EX_FLOW_HOST
#include "gtk-flow-test.h"
#endif
#ifdef EX_REFLOW_HOST
#include "gtk-reflow-test.h"
#endif
#ifdef EX_STREAM_HOST
#include "gtk-stream-test.h"
#endif
#if defined(EX_LIST_HOST) && !defined(EX_HISTORY_HOST)
#include "gtk-lists-test.h"
#elif defined(EX_HISTORY_HOST) && !defined(EX_LIVE_LIST_HOST)
#include "gtk-history-test.h"
#elif defined(EX_LIVE_LIST_HOST)
#include "gtk-store-test.h"
#endif
#ifdef EX_SURFACES_HOST
#include "gtk-surfaces-test.h"
#endif
#ifdef EX_VIDEO_HOST
#include "gtk-video-test.h"
#endif
#ifdef EX_SHARED_HOST
#include "gtk-shared-test.h"
#endif
#ifdef EX_CANVAS_HOST
#include "gtk-canvas-test.h"
#endif
#ifdef EX_TYPE_TOUR_HOST
#include "gtk-tour-test.h"
#endif
#ifdef EX_TYPE_HOST
#include "gtk-type-test.h"
#endif

#ifdef EX_MODERN_HOST
#include "gtk-modern-test.h"
#endif

static gboolean drive(gpointer data) {
    const char *fixture = data;
    GtkWidget *specimen = find(window, "specimen");
    if (!strcmp(fixture, "hello")) {
        text(NULL, "Hello world");
#ifdef EX_MODERN_HOST
        CHECK(!g_strcmp0(gtk_window_get_title(GTK_WINDOW(window)), "Hello"));
        CHECK(!gtk_window_get_titlebar(GTK_WINDOW(window)));
#endif
#ifdef EX_MODERN_HOST
    } else if (ex_modern()) {
        check_modern(fixture);
#endif
    } else if (!strcmp(fixture, "select-walk-fixture")) {
        check_slots();
    } else if (!strcmp(fixture, "windows-desk")) {
        check_desk();
#ifdef EX_TYPE_TOUR_HOST
    } else if (!strcmp(fixture, "typetour")) {
        check_tour();
#endif
#ifdef EX_SHARED_HOST
    } else if (!strcmp(fixture, "shared-elements")) {
        check_shared();
#endif
#ifdef EX_CANVAS_HOST
    } else if (!strcmp(fixture, "canvas-gallery")) {
        check_canvas();
#endif
    } else if (!strcmp(fixture, "orientation-fixture")) {
        check_orientation();
    } else if (!strcmp(fixture, "activity-fixture") || !strcmp(fixture, "activity-detail")) {
        text(NULL, "Activity fixture");
        text("route", !strcmp(fixture, "activity-detail") ? "Route detail · 0 presses" : "Route home · 0 presses");
        CHECK(!find(window, "start-departure") && !find(window, "start-elapsed") && !find(window, "start-alert"));
        CHECK(!find(window, "update-first") && !find(window, "end-first") && !find(window, "end-first-kept"));
        CHECK(!find(window, "activity") && !find(window, "send"));
    } else if (!strcmp(fixture, "contacts-calendar-fixture")) {
        const char *actions[] = {"pick", "save", "edit", "raise"};
        for (int i = 0; i <= 4; ++i) {
            if (i) tap(actions[i - 1]);
            text("contacts-status", "prompt unknown");
            text("calendar-status", "prompt unknown");
            text("contacts", "");
            text("calendars", "");
            text("events", "");
            text("chosen", "none");
            text("saved", "");
            text("edited", "");
            for (int j = 0; j < ex_service_count(); ++j) CHECK(!ex_service_token(j));
        }
    } else if (!strcmp(fixture, "geofence-fixture")) {
        text(NULL, "Geofences");
        text("absent", "Geofencing is not available here");
        text("status", "status: false unknown");
        text("count", "fences: 0");
        text("heard", "nothing yet");
        text("arrivals", "arrivals: 0");
        CHECK(!find(window, "arrive-switch") && !find(window, "explain") && !find(window, "add-one"));
    } else if (!strcmp(fixture, "module-fixture")) {
        text("status", "prompt");
        text("here", "none");
        tap("locate");
        text("here", "error POSITION_UNAVAILABLE");
        tap("locate");
        text("status", "prompt");
        text("here", "error POSITION_UNAVAILABLE");
#ifdef EX_LISTEN_HOST
    } else if (!strcmp(fixture, "listen-fixture")) {
        check_listener();
#endif
#ifdef EX_MOTION_HOST
    } else if (!strcmp(fixture, "svg-gallery")) {
        check_svg_gallery();
    } else if (!strcmp(fixture, "motion-gallery")) {
        check_motion();
#endif
#ifdef EX_STREAM_HOST
    } else if (!strcmp(fixture, "stream-fixture")) {
        check_streams();
#endif
#if defined(EX_LIST_HOST) && !defined(EX_HISTORY_HOST)
    } else if (!strcmp(fixture, "carousel") || !strcmp(fixture, "carousel-dark")) {
        check_carousel(g_str_has_suffix(fixture, "-dark"));
#elif defined(EX_HISTORY_HOST) && !defined(EX_LIVE_LIST_HOST)
    } else if (!strcmp(fixture, "messages-stress")) {
        check_history();
#elif defined(EX_LIVE_LIST_HOST)
    } else if (!strcmp(fixture, "large-live-list")) {
        check_store();
#endif
#ifdef EX_SURFACES_HOST
    } else if (!strcmp(fixture, "unsaid") || !strcmp(fixture, "unsaid-dark")) {
        check_unsaid(g_str_has_suffix(fixture, "-dark"));
#endif
#ifdef EX_VIDEO_HOST
    } else if (!strcmp(fixture, "video-player")) {
        check_video();
#endif
#ifdef EX_TYPE_HOST
    } else if (!strcmp(fixture, "variable-type")) {
        check_type();
#endif
#ifdef EX_MAP_HOST
    } else if (!strcmp(fixture, "map-demo") || !strcmp(fixture, "map-demo-dark")) {
        check_map(g_str_has_suffix(fixture, "-dark"));
#endif
#ifdef EX_FLOW_HOST
    } else if (!strcmp(fixture, "textflow")) {
        check_flow();
#endif
#ifdef EX_REFLOW_HOST
    } else if (!strcmp(fixture, "reflow") || !strcmp(fixture, "reflow-dark")) {
        check_reflow(g_str_has_suffix(fixture, "-dark"));
#endif
    } else if (!strcmp(fixture, "update-lab")) {
        check_lab();
    } else if (!strcmp(fixture, "sparkline") || !strcmp(fixture, "sparkline-dark")) {
        check_sparkline(g_str_has_suffix(fixture, "-dark"));
    } else if (!strcmp(fixture, "theme-fixture") || !strcmp(fixture, "theme-fixture-dark")) {
        check_theme(g_str_has_suffix(fixture, "-dark"));
    } else if (!strcmp(fixture, "forma-host") || !strcmp(fixture, "forma-host-dark")) {
        check_forma(g_str_has_suffix(fixture, "-dark"));
#ifdef EX_HTTP_HOST
    } else if (!strcmp(fixture, "completion-storm")) {
        check_storm();
    } else if (!strcmp(fixture, "weather-now")) {
        check_weather();
#endif
    } else if (!strcmp(fixture, "material-specimens")) {
        text(NULL, "Launch with x_plan naming a specimen's plan.");
    } else if (!strcmp(fixture, "navigation-bar")) {
        check_navigation(specimen);
    } else if (!strcmp(fixture, "top-app-bar") || !strcmp(fixture, "top-app-bar-up")) {
        check_header(g_str_has_suffix(fixture, "-up"));
    } else if (!strcmp(fixture, "counter")) {
        text("msg", "hi: 0 (0)");
        tap("inc");
        text("msg", "hi: 1 (2)");
        tap("add");
        text("msg", "hi!: 7 (14)");
    } else if (!strcmp(fixture, "input-change")) {
        edit("first", "Ad", FALSE);
        text("full", "");
        edit("first", "Ada", TRUE);
        text("full", "Ada");
        blur("first");
        edit("last", "Lovelace", FALSE);
        text("full", "Ada");
        blur("last");
        text("full", "Ada Lovelace");
        text("meta", "last 2");
        edit("first", "João", TRUE);
        edit("last", "Gonçalves", TRUE);
        text("full", "João Gonçalves");
        edit("first", "", TRUE);
        text("full", "Gonçalves");
        text("meta", "last 5");
    } else if (!strcmp(fixture, "testid-dynamic")) {
        tap("btn-a");
        text("hits", "1");
        tap("flip");
        tap("btn-a");
        tap("btn-b");
        text("hits", "121");
    } else if (!strcmp(fixture, "when-else")) {
        text("zero", "zero");
        tap("inc");
        text("nonzero", "n=1");
        CHECK(!find(window, "zero"));
        tap("inc");
        CHECK(!find(window, "reset"));
        tap("inc");
        text("many", "many");
        tap("reset");
        text("zero", "zero");
        CHECK(!find(window, "nonzero"));
    } else if (g_str_has_prefix(fixture, "text-field-")) {
        CHECK(GTK_IS_ENTRY(specimen));
        if (GTK_IS_ENTRY(specimen)) {
            CHECK(gtk_widget_is_sensitive(specimen) == !!strcmp(fixture, "text-field-disabled"));
            CHECK(gtk_widget_get_allocated_width(specimen) == 280);
            CHECK(gtk_widget_get_allocated_height(specimen) == 36);
            CHECK(gtk_widget_get_halign(specimen) == GTK_ALIGN_START);
            const char *value = !strcmp(fixture, "text-field-empty") ? "" : "Moby-Dick";
            CHECK(!g_strcmp0(gtk_entry_get_text(GTK_ENTRY(specimen)), value));
            CHECK(!g_strcmp0(gtk_entry_get_placeholder_text(GTK_ENTRY(specimen)), "Title"));
        }
    } else if (!strcmp(fixture, "radio-selected") || !strcmp(fixture, "radio-unselected")) {
        CHECK(GTK_IS_RADIO_BUTTON(specimen));
        if (GTK_IS_RADIO_BUTTON(specimen)) {
            bool checked = !strcmp(fixture, "radio-selected");
            CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(specimen)) == checked);
            CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(specimen)), "Choice"));
        }
    } else if (!strcmp(fixture, "segmented-buttons")) {
        check_segments(specimen);
    } else if (g_str_has_prefix(fixture, "icon-") || g_str_has_suffix(fixture, "-icon")) {
        check_icon(specimen, fixture);
    } else if (!strcmp(fixture, "checkbox-checked") || !strcmp(fixture, "checkbox-unchecked")) {
        CHECK(GTK_IS_CHECK_BUTTON(specimen));
        if (GTK_IS_CHECK_BUTTON(specimen)) {
            bool checked = !strcmp(fixture, "checkbox-checked");
            CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(specimen)) == checked);
            CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(specimen)), "Done"));
        }
    } else if (!strcmp(fixture, "filled-button-disabled") || !strcmp(fixture, "text-button")
               || !strcmp(fixture, "filled-button") || !strcmp(fixture, "tonal-button-disabled")
               || !strcmp(fixture, "tonal-button") || !strcmp(fixture, "outlined-button")) {
        CHECK(GTK_IS_BUTTON(specimen));
        if (GTK_IS_BUTTON(specimen)) {
            bool disabled = g_str_has_suffix(fixture, "-disabled");
            CHECK(gtk_widget_is_sensitive(specimen) == !disabled);
            CHECK(gtk_widget_get_halign(specimen) == GTK_ALIGN_START);
            CHECK(gtk_widget_get_allocated_height(specimen) == 36);
            text("label", "Save");
        }
    } else {
        g_printerr("Unknown GTK fixture '%s'\n", fixture);
        ++failures;
    }
    g_print("%s: %d failure(s)\n", fixture, failures);
    gtk_widget_destroy(window);
    return G_SOURCE_REMOVE;
}

int test_window(GtkWidget *w, const char *fixture) {
    window = w;
    if (g_str_has_prefix(fixture, "theme-fixture") || !strcmp(fixture, "svg-gallery") || g_str_has_prefix(fixture, "unsaid"))
        g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, NULL);
#ifdef EX_MOTION_HOST
    if (!strcmp(fixture, "motion-gallery")) motion_clock(0);
#endif
    g_idle_add(drive, (gpointer)fixture);
    gtk_main();
    return failures != 0;
}
