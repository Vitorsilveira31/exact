// apps/frame/modules/camera/linux. The preview and frozen crop stay in
// memory. A real stream shares Stocktake's portal and PipeWire reader.
#include "gtk-camera.h"
#ifndef EX_GTK_TEST
#include <gio/gdesktopappinfo.h>
#endif

enum { FRAME_PHASE = 65536, FRAME_COLOR = 131072 };
static struct {
    GtkWidget *view;
    const char *phase;
    char *feed;
    GdkPixbuf *shot;
    bool grid, marked, paused;
    double x, y;
    gint64 deadline;
    guint timer;
#ifdef EX_GTK_TEST
    char clip[8];
    int settings;
#endif
} finder = {.phase="ask"};

static void scene_gradient(cairo_t *cr, unsigned top, unsigned bottom, int y, int height) {
    cairo_pattern_t *paint = cairo_pattern_create_linear(0, y, 0, y + height);
    for (int i = 0; i <= 1; ++i) {
        unsigned rgb = i ? bottom : top;
        cairo_pattern_add_color_stop_rgb(paint, i, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255.);
    }
    cairo_set_source(cr, paint);
    cairo_rectangle(cr, 0, y, 900, height);
    cairo_fill(cr);
    cairo_pattern_destroy(paint);
}

static void scene_shape(cairo_t *cr, unsigned rgb, const int *points, int count) {
    cairo_set_source_rgb(cr, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255.);
    cairo_move_to(cr, points[0], points[1]);
    for (int j = 2; j + 1 < count; j += 2) cairo_line_to(cr, points[j], points[j + 1]);
    cairo_fill(cr);
}

static GdkPixbuf *landscape(void) {
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 900, 1200);
    cairo_t *cr = cairo_create(surface);
#define SHAPE(rgb, ...) do { const int points[] = {__VA_ARGS__}; scene_shape(cr,rgb,points,G_N_ELEMENTS(points)); } while (0)
    scene_gradient(cr, 0xf89578, 0xffe7a4, 0, 662);
    cairo_set_source_rgb(cr, 1, 79/255., 39/255.);
    cairo_arc(cr, 568, 324, 150, 0, G_PI * 2);
    cairo_fill(cr);
    const int birds[][2] = {{211,310}, {268,256}, {322,292}};
    for (unsigned k = 0; k < G_N_ELEMENTS(birds); ++k) {
        int x = birds[k][0], y = birds[k][1];
        SHAPE(0x382d44, x-25,y-10,x-5,y-5,x,y,x+6,y-9,x+25,y-16,x+9,y-5,x,y+7);
    }
    SHAPE(0x28375a, 0,490,105,522,169,585,268,605,431,668,0,668);
    SHAPE(0x29394f, 900,485,834,537,792,584,692,612,628,668,900,668);
    scene_gradient(cr, 0x5bc1b6, 0x056577, 662, 538);
    for (int i = 0; i < 24; ++i) {
        int y = 665 + i * 9 + i * i / 2;
        int x = 529 + i * 53 % 89;
        int half = 55 + i * 11 % 90;
        SHAPE(i < 12 ? 0xffe69d : 0xfba26a, x-half,y,x+half,y-2,x+half/2,y+6,x-half*3/5,y+8);
    }
    SHAPE(0x144059, 0,670,398,670,220,689,306,698,155,706,211,726,0,777);
    SHAPE(0x22506b, 900,670,671,670,783,687,729,697,900,732);
    SHAPE(0xfef3cc, 325,638,325,812,207,812);
    SHAPE(0xff6336, 337,676,408,810,337,810);
    SHAPE(0x172f41, 189,824,430,824,384,851,225,851);
    SHAPE(0x96d8c5, 190,859,438,856,231,869);
    SHAPE(0xfcde9e, 262,884,350,879,313,890,357,905,257,901);
    SHAPE(0x0a4957, 0,911,85,939,181,1029,320,1084,425,1200,0,1200);
    SHAPE(0x152e3e, 900,803,814,882,791,975,658,1028,592,1097,423,1158,402,1200,900,1200);
    SHAPE(0x10293b, 0,948,83,980,156,1090,342,1155,408,1200,0,1200);
#undef SHAPE
    cairo_destroy(cr);
    GdkPixbuf *image = gdk_pixbuf_get_from_surface(surface, 0, 0, 900, 1200);
    cairo_surface_destroy(surface);
    return image;
}

static bool phase_is(const char *name) { return !strcmp(finder.phase, name); }

static const char *preview_label(void) {
    if (phase_is("review")) return "Photo. Tap to pick a color";
    if (phase_is("sample")) return "Sample landscape";
    if (phase_is("preview")) return "Camera preview";
    if (phase_is("busy")) return "Capturing";
    return "Camera off";
}

static void set_phase(const char *name) {
    if (!phase_is(name)) {
        finder.phase = name;
        ex_event(scanner.node, FRAME_PHASE, name);
    }
    gtk_widget_queue_draw(finder.view);
}

static void stop_preview(void) {
    if (finder.timer) g_source_remove(finder.timer);
    finder.timer = 0;
    finder.deadline = 0;
    stop_scanner();
}

static void stop_finder(void) {
    stop_preview();
    g_clear_object(&finder.shot);
    g_clear_pointer(&finder.feed, g_free);
}

static void reply_flag(int i, int token, bool ok) {
    char *uuid = g_uuid_string_random();
    char *decision = g_strdup_printf("\"%s-%s\"", ok ? "approved" : "denied", uuid);
    ex_service_reply(i, token, decision, strlen(decision));
    g_free(decision);
    g_free(uuid);
}

static void camera_outcome(const char *code) {
    (void)code;
    stop_preview();
    set_phase("error");
    refresh();
}

static void camera_frame(GdkPixbuf *image) {
    if (finder.paused || finder.shot) return;
    g_set_object(&scanner.frame, image);
    if (!phase_is("preview") && !finder.deadline) {
        set_phase("preview");
        refresh();
    } else gtk_widget_queue_draw(finder.view);
}

static bool privacy_panel(bool launch) {
#ifdef EX_GTK_TEST
    if (launch) ++finder.settings;
    return true;
#else
    GDesktopAppInfo *app = g_desktop_app_info_new("gnome-privacy-panel.desktop");
    if (!app) return false;
    bool ok = !launch || g_app_info_launch(G_APP_INFO(app), NULL, NULL, NULL);
    g_object_unref(app);
    return ok;
#endif
}

static void resume_preview(bool new_decision) {
    if (finder.paused || !finder.feed) return;
    if (finder.shot) set_phase("review");
    else if (!strcmp(finder.feed, "sample")) {
        if (!scanner.frame) scanner.frame = landscape();
        set_phase(scanner.frame ? "sample" : "error");
    } else if (!new_decision || !strcmp(finder.feed, "auto")) set_phase("ask");
    else if (g_str_has_prefix(finder.feed, "approved-")) set_phase("busy");
    else set_phase(privacy_panel(false) ? "denied" : "error");
}

static GdkRectangle visible_photo(GdkPixbuf *image) {
    int w = gdk_pixbuf_get_width(image), h = gdk_pixbuf_get_height(image);
    int width = MAX(1, gtk_widget_get_allocated_width(finder.view));
    int height = MAX(1, gtk_widget_get_allocated_height(finder.view));
    double scale = MAX((double)width / w, (double)height / h);
    int cw = CLAMP(lround(width / scale), 1, w);
    int ch = CLAMP(lround(height / scale), 1, h);
    return (GdkRectangle){(w - cw) / 2, (h - ch) / 2, cw, ch};
}

static void pick_color(double x, double y) {
    if (!finder.shot || finder.paused) return;
    GdkRectangle r = visible_photo(finder.shot);
    finder.x = CLAMP(x, 0., 1.);
    finder.y = CLAMP(y, 0., 1.);
    finder.marked = true;
    int col = r.x + MIN((int)(finder.x * r.width), r.width - 1);
    int row = r.y + MIN((int)(finder.y * r.height), r.height - 1);
    const guchar *rgb = gdk_pixbuf_read_pixels(finder.shot) + row * gdk_pixbuf_get_rowstride(finder.shot) +
                        col * gdk_pixbuf_get_n_channels(finder.shot);
    char color[8];
    g_snprintf(color, sizeof color, "#%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
    ex_event(scanner.node, FRAME_COLOR, color);
    gtk_widget_queue_draw(finder.view);
}

static gboolean finder_click(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)data;
    if (event->button != GDK_BUTTON_PRIMARY || finder.paused || !finder.shot) return FALSE;
    pick_color(event->x / MAX(1, gtk_widget_get_allocated_width(w)),
               event->y / MAX(1, gtk_widget_get_allocated_height(w)));
    refresh();
    return TRUE;
}

static void freeze_photo(void) {
    if (!scanner.frame) {
        stop_preview();
        set_phase("error");
        return;
    }
    GdkRectangle r = visible_photo(scanner.frame);
    GdkPixbuf *region = gdk_pixbuf_new_subpixbuf(scanner.frame, r.x, r.y, r.width, r.height);
    finder.shot = gdk_pixbuf_copy(region);
    g_object_unref(region);
    stop_preview();
    set_phase("review");
    pick_color(.5, .5);
}

static gboolean shutter_tick(gpointer data) {
    (void)data;
    if (g_get_monotonic_time() < finder.deadline) {
        gtk_widget_queue_draw(finder.view);
        return G_SOURCE_CONTINUE;
    }
    finder.timer = 0;
    if (!finder.paused && phase_is("busy")) {
        freeze_photo();
        refresh();
    }
    return G_SOURCE_REMOVE;
}

static void finder_effect(const char *action, const char *args) {
    if (!strcmp(action, "copyText")) {
        char hex[8];
        int n = 0;
        if (sscanf(args, "{\"text\":\"#%6[0-9A-Fa-f]\"}%n", hex + 1, &n) != 1 || !n || args[n]) return;
        hex[0] = '#';
        if (strlen(hex) != 7) return;
#ifdef EX_GTK_TEST
        g_strlcpy(finder.clip, hex, sizeof finder.clip);
#else
        GtkClipboard *clip = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
        if (clip) {
            gtk_clipboard_set_text(clip, hex, -1);
            gtk_clipboard_store(clip);
        }
#endif
        return;
    }
    if (finder.paused || !strstr(args, "\"target\":\"finder\"")) return;
    if (!strcmp(action, "shutter") && (phase_is("preview") || phase_is("sample"))) {
        set_phase("busy");
        if (strstr(args, "\"delay\":true")) {
            finder.deadline = g_get_monotonic_time() + 3000000;
            finder.timer = g_timeout_add(100, shutter_tick, NULL);
        } else freeze_photo();
    } else if (!strcmp(action, "retake") && (phase_is("review") || phase_is("error"))) {
        stop_preview();
        g_clear_object(&finder.shot);
        finder.marked = false;
        resume_preview(false);
    } else if (!strcmp(action, "settings") && phase_is("denied") && !privacy_panel(true))
        set_phase("error");
}

static void frame_services(void) {
    if (!finder.view || scanner.node < 0) return;
    for (int i = 0; i < ex_service_count(); ++i) {
        int token = ex_service_token(i);
        if (token > 0 && !strcmp(ex_service_name(i), "enable")) request_camera(i, token);
    }
    const char *feed = property(scanner.node, "feed");
    if (g_strcmp0(finder.feed, feed)) {
        if (!g_str_has_prefix(feed, "approved-")) stop_preview();
        g_free(finder.feed);
        finder.feed = g_strdup(feed);
        g_clear_object(&finder.shot);
        finder.marked = false;
        resume_preview(true);
    }
    finder.grid = !strcmp(property(scanner.node, "grid"), "true");
    while (*ex_effect_kind()) {
        char *action = g_strdup(ex_effect_kind()), *args = g_strdup(ex_effect_args());
        ex_effect_pop();
        finder_effect(action, args);
        g_free(action);
        g_free(args);
    }
    gtk_widget_queue_draw(finder.view);
}

static gboolean draw_finder(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    GdkPixbuf *image = finder.shot ? finder.shot : scanner.frame;
    if (finder.paused || !image) {
        cairo_set_source_rgb(cr, .105, .12, .14);
        cairo_paint(cr);
        cairo_set_source_rgba(cr, 1, 1, 1, .46);
        cairo_set_line_width(cr, 2);
        for (int dx = -1; dx <= 1; dx += 2) {
            for (int dy = -1; dy <= 1; dy += 2) {
                double x = width / 2 + dx * 40, y = height / 2 + dy * 35;
                cairo_move_to(cr, x - dx * 17, y);
                cairo_line_to(cr, x, y);
                cairo_line_to(cr, x, y - dy * 17);
            }
        }
        cairo_stroke(cr);
        cairo_arc(cr, width / 2, height / 2, 15, 0, 2 * G_PI);
        cairo_stroke(cr);
        return TRUE;
    }
    double iw = gdk_pixbuf_get_width(image), ih = gdk_pixbuf_get_height(image);
    double scale = MAX(width / iw, height / ih);
    cairo_save(cr);
    cairo_translate(cr, (width - iw * scale) * .5, (height - ih * scale) * .5);
    cairo_scale(cr, scale, scale);
    gdk_cairo_set_source_pixbuf(cr, image, 0, 0);
    cairo_paint(cr);
    cairo_restore(cr);
    if (finder.grid && !finder.shot) {
        cairo_set_source_rgba(cr, 1, 1, 1, .7);
        cairo_set_line_width(cr, 1);
        for (int k = 1; k <= 2; ++k) {
            cairo_move_to(cr, k * width / 3, 0);
            cairo_line_to(cr, k * width / 3, height);
            cairo_move_to(cr, 0, k * height / 3);
            cairo_line_to(cr, width, k * height / 3);
        }
        cairo_stroke(cr);
    }
    if (finder.deadline) {
        char text[16];
        int seconds = ceil((finder.deadline - g_get_monotonic_time()) / 1000000.);
        g_snprintf(text, sizeof text, "%d", MAX(1, seconds));
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 82);
        cairo_set_source_rgba(cr, 0, 0, 0, .48);
        cairo_arc(cr, width/2, height/2, 66, 0, 2 * G_PI);
        cairo_fill(cr);
        cairo_text_extents_t ext;
        cairo_text_extents(cr, text, &ext);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_move_to(cr, (width - ext.width) / 2 - ext.x_bearing, (height - ext.height) / 2 - ext.y_bearing);
        cairo_show_text(cr, text);
    }
    if (finder.marked && finder.shot) {
        for (int white = 0; white <= 1; ++white) {
            cairo_set_line_width(cr, white ? 3 : 5);
            cairo_set_source_rgba(cr, white, white, white, .95);
            cairo_arc(cr, width * finder.x, height * finder.y, 16, 0, 2 * G_PI);
            cairo_stroke(cr);
        }
    }
    return TRUE;
}

static gboolean finder_focus(GtkWidget *window, GdkEventFocus *e, gpointer data) {
    (void)window; (void)data;
    if (finder.paused == !e->in) return FALSE;
    finder.paused = !e->in;
    if (finder.paused) {
#ifndef EX_GTK_TEST
        if (!scanner.token)
#endif
            stop_preview();
    } else resume_preview(false);
    refresh();
    return FALSE;
}

static gboolean paint_finder(GtkWidget *w, cairo_t *dest, gpointer data) {
    if (finder.paused || (!finder.shot && !scanner.frame))
        return module_drawing(w, dest, data, draw_finder);
    return draw_finder(w, dest, data);
}

static GtkWidget *make_finder(int i) {
    scanner.node = i;
    finder.view = gtk_drawing_area_new();
    gtk_widget_add_events(finder.view, GDK_BUTTON_RELEASE_MASK | GDK_BUTTON_PRESS_MASK);
    g_signal_connect(finder.view, "button-release-event", G_CALLBACK(finder_click), NULL);
    g_signal_connect(finder.view, "draw", G_CALLBACK(paint_finder), NULL);
    atk_object_set_role(gtk_widget_get_accessible(finder.view), ATK_ROLE_IMAGE);
    GtkWidget *window = gtk_widget_get_toplevel(widgets[0]);
    g_signal_connect(window, "focus-in-event", G_CALLBACK(finder_focus), NULL);
    g_signal_connect(window, "focus-out-event", G_CALLBACK(finder_focus), NULL);
    return finder.view;
}

#ifdef EX_GTK_TEST
const char *frame_clip(void) { return finder.clip; }
int frame_settings(void) { return finder.settings; }
#endif
