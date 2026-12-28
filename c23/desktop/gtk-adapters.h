// Optional native modules requested by Contract imports.
#if defined(EX_STOCK_HOST) || defined(EX_FRAME_HOST) || defined(EX_BADGE_HOST) || defined(EX_FIELDBOOK_HOST)
// Unlike the native controls, a solid panel is filled on the scene's
// pixel grid. Include a pixel when its center falls inside the corner.
static void scene_outline(cairo_t *cr, int width, int height, int radius) {
    radius = CLAMP(radius, 0, MIN(width, height) / 2);
    cairo_rectangle(cr, 0, radius, width, height - 2 * radius);
    for (int y = 0; y < radius; ++y) {
        double dy = radius - y - .5;
        int x = lround(radius - sqrt((double)radius * radius - dy * dy));
        cairo_rectangle(cr, x, y, width - 2 * x, 1);
        cairo_rectangle(cr, x, height - 1 - y, width - 2 * x, 1);
    }
}
#endif

#ifdef EX_STOCK_HOST
#include "gtk-stock.h"
#endif
#if defined(EX_FRAME_HOST) || defined(EX_BADGE_HOST)
// GTK 4 records the module's vector path at logical size and rasterizes
// it on an image surface. Direct X11 drawing rounds stroke edges differently.
static gboolean module_drawing(GtkWidget *w, cairo_t *dest, gpointer data,
                               gboolean (*paint)(GtkWidget *, cairo_t *, gpointer)) {
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) return paint(w, dest, data);
    cairo_surface_t *drawing = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, NULL);
    cairo_t *record = cairo_create(drawing);
    paint(w, record, data);
    cairo_destroy(record);
    cairo_t *cr = cairo_create(layer);
    cairo_set_source_surface(cr, drawing, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(drawing);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_surface_destroy(layer);
    return TRUE;
}
#endif
#ifdef EX_BADGE_HOST
#include "gtk-badge.h"
#endif
#ifdef EX_FRAME_HOST
#include "gtk-frame.h"
#endif

#ifdef EX_KOMA_HOST
#include "gtk-koma.h"
#endif

#ifdef EX_WEBVIEW_HOST
#include "gtk-panes.h"
#endif

#ifdef EX_VIEWER_HOST
#include "gtk-viewer.h"
#endif

#ifdef EX_TERMINAL_HOST
#include "gtk-terminal.h"
#endif

#if defined(EX_LOCAL_CHAT_HOST) || defined(EX_CHAT_HISTORY_HOST) || defined(EX_PLAYER_HOST) || defined(EX_FILES_HOST) || defined(EX_SHEET_HOST)
#include "gtk-chat.h"
#endif

#ifdef EX_FIELDBOOK_HOST
#include "gtk-fieldbook.h"
#endif

#ifdef EX_SHOP_HOST
#include "gtk-shop.h"
#endif

#ifdef EX_CALTRAIN_HOST
#include "gtk-caltrain.h"
#endif

#ifdef EX_DUO_HOST
#include "gtk-duo.h"
#endif

#include "gtk-input-events.h"
#ifdef EX_LOCAL_RESOURCE_HOST
#include "gtk-local-resource.h"

// A successful edit can enqueue a list refresh in an earlier slot.
// Recheck tokens after every reply, with a bound on chains of requests.
static void local_dispatch(void) {
    int n = ex_request_count();
    for (int round = 0; round <= n; ++round) {
        bool pending = false;
        for (int i = 0; i < n; ++i) {
            int token = ex_request_token(i);
            if (token <= 0) continue;
            g_autoptr(GString) reply = g_string_new(NULL);
            int code = local_fetch(&store, ex_request_method(i), ex_request_url(i),
                                   ex_request_body(i), reply);
            ex_respond_status(i, token, code, reply->str, reply->len);
            pending = true;
        }
        if (!pending) break;
    }
}
#endif
#ifdef EX_ORIGIN
#include "gtk-origin.h"
#endif

static void module_after_update(void) {
    // Cancel an old draft's timeout before a new GTK frame arrives.
    if (delays) after_paint(NULL, NULL);
#ifdef EX_ORIGIN
    origin_schedule();
#endif
#ifdef EX_DUO_HOST
    duo_effects();
#endif
#ifdef EX_NATIVE_INPUT_EVENTS
    // A single focus(id) without other effects uses the direct target.
    int target = ex_take_focus_target();
    if (target >= 0) queue_field_aim(target, false);
#endif
#ifdef EX_ORIGIN
    origin_after_update();
#endif
}

static GtkWidget *module_position(int i, GtkWidget *w) {
#ifdef EX_SHOP_HOST
    return shop_layout(i, w);
#elif defined(EX_CALTRAIN_HOST)
    return train_layout(i, w);
#elif defined(EX_DUO_HOST)
    return duo_layout(i, w);
#else
    (void)i;
    return w;
#endif
}

static bool module_attach(GtkWidget *item, int i, int parent) {
#ifdef EX_SHOP_HOST
    return shop_attach(item, i, parent);
#elif defined(EX_CALTRAIN_HOST)
    return train_attach(item, i, parent);
#elif defined(EX_DUO_HOST)
    return duo_attach(item, i, parent);
#else
    (void)item;
    (void)i;
    (void)parent;
    return false;
#endif
}

static bool module_dismissed;
static bool module_boot(int argc, char **argv) {
    (void)argc;
    (void)argv;
#ifdef EX_LOCAL_RESOURCE_HOST
    if (!local_boot()) return false;
#endif
#ifdef EX_ACCOUNT
    if (!account_boot(argc, argv)) return false;
#elif defined(EX_ORIGIN)
    if (!origin_boot()) return false;
#endif
#ifdef EX_CALTRAIN_HOST
    train_start();
#endif
#ifdef EX_SHEET_HOST
    sheet.open = argc == 2 && !strcmp(argv[1], "--open");
#endif
#ifdef EX_FIELDBOOK_HOST
    if (!book_open(argc, argv, &module_dismissed)) return false;
#endif
#ifdef EX_STOCK_HOST
    start_labels();
#endif
    return true;
}

static void module_actions(void) {
#ifdef EX_LOCAL_RESOURCE_HOST
    local_dispatch();
#endif
#ifdef EX_ACCOUNT
    if (ex_account_request() == EX_SIGN_OUT) {
        // Cancel before exposing the next Sign in control. A second click
        // must not be dropped behind the previous session's idle callback.
        g_clear_handle_id(&origin_store.idle, g_source_remove);
        account_cancel();
        origin_flush();
        account_sign_out();
    }
#endif
#ifdef EX_ORIGIN
    origin_before_update();
#endif
#ifdef EX_DUO_HOST
    duo_begin();
#endif
#ifdef EX_CALTRAIN_HOST
    train_crt = false;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || strcmp(ex_id(i), "sky")) continue;
        train_crt = !strcmp(property(i, "material"), "crt");
        break;
    }
#endif
#ifdef EX_FIELDBOOK_HOST
    book_actions();
#endif
#ifdef EX_TERMINAL_HOST
    terminal_actions();
#endif
#ifdef EX_VIEWER_HOST
    if (viewer.area && !strcmp(property(viewer.node, "paused"), "true")) {
        viewer_reset();
        viewer.retry = 0;
        viewer.stalled = false;
    }
#endif
#ifdef EX_WEBVIEW_HOST
    pane_actions();
#endif
#ifdef EX_SENTRY_HOST
    report_services();
#endif
#ifdef EX_KOMA_HOST
    koma_services();
#endif
#ifdef EX_STOCK_HOST
    stock_services();
    sync_scanner();
#endif
#ifdef EX_BADGE_HOST
    badge_services();
#endif
#ifdef EX_FRAME_HOST
    frame_services();
#endif
}

static void module_close(void) {
#ifdef EX_LOCAL_RESOURCE_HOST
    local_close();
#endif
#ifdef EX_ORIGIN
    origin_close();
#endif
#ifdef EX_DUO_HOST
    duo_close();
#endif
#ifdef EX_CALTRAIN_HOST
    train_close();
#endif
#ifdef EX_SHEET_HOST
    sheet_close();
#endif
#ifdef EX_FILES_HOST
    files_close();
#endif
#ifdef EX_FIELDBOOK_HOST
    book_close();
#endif
#ifdef EX_PLAYER_HOST
    stop_player();
#endif
#ifdef EX_TERMINAL_HOST
    stop_terminal_lines();
#endif
#ifdef EX_VIEWER_HOST
    stop_viewer();
#endif
#ifdef EX_WEBVIEW_HOST
    stop_panes();
#endif
#ifdef EX_SENTRY_HOST
    stop_reporter();
#endif
#ifdef EX_KOMA_HOST
    stop_koma();
#endif
#ifdef EX_STOCK_HOST
    stop_stock();
#endif
#ifdef EX_FRAME_HOST
    stop_finder();
#endif
}

// The GTK host installs the title bar before the first frame when a
// later route or dialog can request Back. See host/linux/src/desktop/entry.rs.
static GtkWidget *window_back;
static void sync_window_back(void) {
    if (!window_back) return;
    bool show = ex_can_back();
    // GTK 3 can expose a hidden header button in the AT-SPI tree.
    AtkObject *accessible = gtk_widget_get_accessible(window_back);
    const char *name = show ? "Back" : "";
    if (g_strcmp0(atk_object_get_name(accessible), name)) atk_object_set_name(accessible, name);
    gtk_widget_set_visible(window_back, show);
}

#ifdef EX_HEADER_BAR
// GTK 4 includes client-side decorations in the requested opening size.
// GTK 3's window size excludes them, so use the actual theme's insets.
static void size_frame(GtkWindow *window, gpointer data) {
    (void)data;
    g_signal_handlers_disconnect_by_func(window, G_CALLBACK(size_frame), NULL);
    int width, height, inner_width, inner_height;
    gtk_window_get_default_size(window, &width, &height);
    gtk_window_get_size(window, &inner_width, &inner_height);
    GdkWindow *frame = gtk_widget_get_window(GTK_WIDGET(window));
    int dx = gdk_window_get_width(frame) - inner_width;
    int dy = gdk_window_get_height(frame) - inner_height;
    if (dx >= 0 && dy >= 0 && width > dx && height > dy && (dx || dy))
        gtk_window_resize(window, width - dx, height - dy);
}

static gboolean go_back(void);
static void window_back_clicked(GtkButton *button, gpointer data) {
    (void)button;
    (void)data;
    go_back();
}
#endif

// GTK 3 assigns focus to the first field when showing a window. On
// GTK 4 a plain editor opens idle. Preserve explicit focus and leave
// subsequent keyboard traversal and pointer editing to GTK.
static void initial_editor(GtkWindow *window, gpointer data) {
    (void)data;
    g_signal_handlers_disconnect_by_func(window, G_CALLBACK(initial_editor), NULL);
    GtkWidget *focus = gtk_window_get_focus(window);
    if (!GTK_IS_ENTRY(focus) || presented >= 0) return;
    for (int i = 0; i < ex_count(); ++i) {
        if (widgets[i] != focus || ex_kind(i) != EX_INPUT) continue;
        if (strcmp(property(i, "autofocus"), "true") && !*property(i, "data-focus-on-show"))
            gtk_window_set_focus(window, NULL);
        break;
    }
}

#ifdef EX_ORIGIN
// GTK 4 retires the temporary keyboard indicator after the last key.
// The focused control and the selection itself remain unchanged.
static guint origin_focus_timer;
static gboolean origin_hide_indicator(gpointer window) {
    origin_focus_timer = 0;
    gtk_window_set_focus_visible(GTK_WINDOW(window), FALSE);
    // Our Cairo ring is independent of GTK 3's disabled CSS outline.
    GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(window));
    if (focus) gtk_widget_queue_draw(focus);
    return G_SOURCE_REMOVE;
}
static gboolean origin_key_activity(GtkWindow *window, GdkEventKey *key, gpointer data) {
    (void)key;
    (void)data;
    g_clear_handle_id(&origin_focus_timer, g_source_remove);
    origin_focus_timer = g_timeout_add_seconds_full(G_PRIORITY_DEFAULT, 3, origin_hide_indicator,
                                                   g_object_ref(window), g_object_unref);
    return FALSE;
}
static void origin_end_indicator(GtkWidget *window, gpointer data) {
    (void)window;
    (void)data;
    g_clear_handle_id(&origin_focus_timer, g_source_remove);
}
#endif
static void configure_window(GtkWindow *window) {
#ifdef EX_ACCOUNT
    account_window(window);
#endif
#ifdef EX_ORIGIN
    g_signal_connect(window, "key-press-event", G_CALLBACK(origin_key_activity), NULL);
    g_signal_connect(window, "key-release-event", G_CALLBACK(origin_key_activity), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(origin_end_indicator), NULL);
#endif
    g_signal_connect_after(window, "show", G_CALLBACK(initial_editor), NULL);
#ifdef EX_NATIVE_INPUT_EVENTS
    g_signal_connect_after(window, "show", G_CALLBACK(listen_for_fields), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(field_key), NULL);
    g_signal_connect(window, "key-release-event", G_CALLBACK(field_key), NULL);
#endif
#ifdef EX_HEADER_BAR
    GtkWidget *bar = gtk_header_bar_new();
    gtk_header_bar_set_has_subtitle(GTK_HEADER_BAR(bar), FALSE);
    GtkWidget *title = gtk_label_new(NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "title");
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
    gtk_label_set_width_chars(GTK_LABEL(title), 5);
    label_metrics(title);
    g_object_bind_property(window, "title", title, "label", G_BINDING_SYNC_CREATE);
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(bar), title);
    gtk_widget_show(title);
    g_signal_connect(window, "map", G_CALLBACK(size_frame), NULL);
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(bar), TRUE);
    window_back = gtk_button_new_with_label("Back");
    set_id(window_back, "back");
    gtk_style_context_add_class(gtk_widget_get_style_context(window_back), "native");
    gtk_widget_set_valign(window_back, GTK_ALIGN_CENTER);
    g_signal_connect(window_back, "draw", G_CALLBACK(native_button_face), NULL);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(bar), window_back);
    g_signal_connect(window_back, "clicked", G_CALLBACK(window_back_clicked), NULL);
    g_object_add_weak_pointer(G_OBJECT(window_back), (gpointer *)&window_back);
    gtk_window_set_titlebar(window, bar);
    gtk_widget_show(bar);
    // Attaching the title bar replaces the caption's Pango context.
    label_metrics(gtk_bin_get_child(GTK_BIN(window_back)));
#endif
#ifdef EX_APP_NAME
    gtk_window_set_title(window, EX_APP_NAME);
#else
    gtk_window_set_title(window, "Exact");
#endif
}

static const char *module_label(GtkWidget *w, int i, const char *name) {
#ifdef EX_SHOP_HOST
    if (!strcmp(ex_tag(i), "item-entry")) return ex_placeholder(i);
#endif
    if (!strcmp(ex_tag(i), "image") && *property(i, "alt")) return property(i, "alt");
    if (GTK_IS_LINK_BUTTON(w) && gtk_button_get_label(GTK_BUTTON(w))) return gtk_button_get_label(GTK_BUTTON(w));
#ifdef EX_VIEWER_HOST
    if (w == viewer.area) return property(i, "description");
#endif
#ifdef EX_STOCK_HOST
    if (!strcmp(ex_tag(i), "camera-box")) return "Product scanner";
    if (!strcmp(ex_tag(i), "item-label")) gtk_widget_queue_draw(w);
#endif
#ifdef EX_FRAME_HOST
    if (w == finder.view) return preview_label();
#endif
    return name;
}

#if defined(EX_FRAME_HOST) || defined(EX_BADGE_HOST) || defined(EX_STOCK_HOST)
// GtkBox expands by equal increments. Respect the Contract's relative
// widths instead, including non-integral weights on competing buttons.
static void button_layout(GtkWidget *box, GtkAllocation *allocation, gpointer data) {
    (void)box;
    int parent = GPOINTER_TO_INT(data);
    bool horizontal = ex_kind(parent) == EX_ROW;
    bool space = !strcmp(property(parent, "justify-content"), "space-around");
    double weight = 0;
    int fixed = 0, count = 0;
    for (int i = parent + 1; i < ex_count() && ex_parent(i) >= parent; ++i) {
        if (ex_parent(i) != parent || !ex_visible(i) || !widgets[i]) continue;
        count++;
        if (horizontal) {
            weight += number(property(i, "flex"), ex_flex(i));
            fixed += ex_width(i);
        } else fixed += gtk_widget_get_allocated_height(widgets[i]);
    }
    if (!count || (horizontal && !space && weight <= 0)) return;
    int gap = ex_gap(parent);
    int extra = (horizontal ? allocation->width : allocation->height) - fixed - (count - 1) * gap;
    if (extra < 0) return;
    double at = horizontal ? allocation->x : allocation->y + extra * .5;
    for (int i = parent + 1; i < ex_count() && ex_parent(i) >= parent; ++i) {
        if (ex_parent(i) != parent || !ex_visible(i) || !widgets[i]) continue;
        GtkAllocation a;
        gtk_widget_get_allocation(widgets[i], &a);
        if (!horizontal) {
            a.y = lround(at);
            at += a.height;
        } else if (space) {
            double between = (double)extra / count;
            a.x = lround(at + between * .5);
            a.width = ex_width(i);
            at += between + a.width;
        } else {
            double fraction = number(property(i, "flex"), ex_flex(i)) / weight;
            a.x = lround(at);
            at += extra * fraction + ex_width(i);
            a.width = MAX(1, lround(at) - a.x);
        }
        gtk_widget_size_allocate(widgets[i], &a);
        at += gap;
    }
}

// GTK 3 floors the free span when centering a child. The scene rounds
// the position to the nearest logical pixel, including odd spans.
static void module_center(GtkWidget *w, GtkAllocation *frame, gpointer data) {
    (void) data;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    for (GList *node = children; node; node = node->next) {
        GtkWidget *child = node->data;
        if (!gtk_widget_get_visible(child)) continue;
        GtkAllocation a;
        gtk_widget_get_allocation(child, &a);
#if defined(EX_BADGE_HOST) || defined(EX_FRAME_HOST)
        // A width-constrained nowrap label can request a second line
        // from GTK 3. Center its actual line box within that allocation.
        if (GTK_IS_LABEL(child) && !gtk_label_get_line_wrap(GTK_LABEL(child)) &&
            gtk_widget_get_valign(child) == GTK_ALIGN_CENTER) {
            int height, line;
            gtk_widget_get_size_request(child, NULL, &height);
            pango_layout_get_pixel_size(gtk_label_get_layout(GTK_LABEL(child)), NULL, &line);
            if (height >= line && height > 0 && height < a.height) {
                a.y += (a.height - height + 1) / 2;
                a.height = height;
                gtk_widget_size_allocate(child, &a);
                continue;
            }
        }
#endif
        int h = frame->height - a.height;
        int x = frame->width - a.width;
        bool dx = gtk_widget_get_halign(child) == GTK_ALIGN_CENTER &&
                  x > 0 && x % 2 && a.x == frame->x + x / 2;
        bool dy = gtk_widget_get_valign(child) == GTK_ALIGN_CENTER &&
                  h > 0 && h % 2 && a.y == frame->y + h / 2;
        if (!dx && !dy) continue;
        a.x += dx;
        a.y += dy;
        gtk_widget_size_allocate(child, &a);
    }
    g_list_free(children);
}

static void module_layout(GtkWidget *w, int i) {
#if defined(EX_FRAME_HOST) || defined(EX_BADGE_HOST)
    // A single caption in a flexible button is centered by GTK itself.
    if (GTK_IS_BUTTON(w) && ex_flex(i) && i + 1 < ex_count() &&
        ex_parent(i + 1) == i && ex_kind(i + 1) == EX_TEXT &&
        (i + 2 == ex_count() || ex_parent(i + 2) < i)) return;
#endif
    if ((GTK_IS_BOX(w) || GTK_IS_BUTTON(w)) && !strcmp(property(i, "align-items"), "center"))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(module_center), NULL);
    if (!GTK_IS_BOX(w)) return;
    if ((ex_kind(i) == EX_ROW && ex_kind(i + 1) == EX_BUTTON) ||
        (ex_kind(i) == EX_COLUMN && ex_height(i) && !strcmp(property(i, "justify-content"), "center")))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(button_layout), GINT_TO_POINTER(i));
}
#endif
