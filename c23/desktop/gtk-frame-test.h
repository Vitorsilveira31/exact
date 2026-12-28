#include <math.h>
extern const char *frame_clip(void);
extern int frame_settings(void);
extern void test_camera_allow(bool allowed);
extern void test_camera_video(GdkPixbuf *image);

static void tap_pixel(GtkWidget *w, double x, double y) {
    GdkEventButton event = {.type=GDK_BUTTON_RELEASE, .button=GDK_BUTTON_PRIMARY,
        .x=x*gtk_widget_get_allocated_width(w), .y=y*gtk_widget_get_allocated_height(w)};
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "button-release-event", &event, &handled);
    CHECK(handled);
}

static void check_frame(void) {
    GtkWidget *finder = find(window, "finder");
    CHECK(GTK_IS_DRAWING_AREA(finder));
    if (!finder) return;
    CHECK(named_widget(window, "No photos saved"));
    GtkWidget *phase = named_widget(window, "CAMERA");
    CHECK(phase && gtk_widget_get_allocated_width(phase) >= 98);
    // The non-wrapping status should occupy one centered line, never
    // the entire rounded box just because a minimum width was requested.
    if (phase) {
        int line = gtk_widget_get_allocated_height(phase);
        CHECK(line > 0 && line < gtk_widget_get_allocated_height(gtk_widget_get_parent(phase)));
    }
    int sample_width = gtk_widget_get_allocated_width(named_button("Try sample"));
    int enable_width = gtk_widget_get_allocated_width(named_button("Enable camera"));
    CHECK(abs(enable_width - (int)round(1.4 * sample_width)) <= 2);
    // The original portrait crop exposes both the sun and the lower
    // headland. A wide viewfinder crops them out of the photo.
    gtk_window_resize(GTK_WINDOW(window), 480, 760);
    for (int n = 0; n < 50 && gtk_widget_get_allocated_height(finder) <= 500; ++n)
        modern_idle(20);
    CHECK(gtk_widget_get_allocated_height(finder) > 500);
    click_name("Enable camera");
    CHECK(named_widget(window, "Allow camera access in Settings."));
    click_name("Open Settings");
    CHECK(frame_settings() == 1);
    click_name("Try sample");
    modern_idle(70);
    CHECK(named_widget(window, "SAMPLE"));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(finder)), "Sample landscape"));
    GBytes *scene = sample(finder);
    int width = gtk_widget_get_allocated_width(finder), height = gtk_widget_get_allocated_height(finder);
    CHECK(pixel(finder, width * .63, height * .25) == 0xff4f27);
    tap("grid");
    modern_idle(70);
    CHECK(!same_sample(finder, scene));
    tap("grid");
    modern_idle(70);
    CHECK(same_sample(finder, scene));
    g_bytes_unref(scene);
    tap("timer");
    gint64 start = g_get_monotonic_time();
    tap("shutter");
    CHECK(named_widget(window, "CAPTURING") && named_widget(window, "Hold still"));
    for (int j = 0; j < 125 && !find(window, "copy"); ++j) modern_idle(40);
    CHECK(g_get_monotonic_time() >= start + 2995000);
    CHECK(named_widget(window, "COLOR PICKER"));
    tap_pixel(finder, .63, .25);
    CHECK(named_widget(window, "Copy #FF4F27"));
    tap("copy");
    CHECK(!strcmp(frame_clip(), "#FF4F27") && named_widget(window, "Copied #FF4F27"));
    tap_pixel(finder, .92, .94);
    CHECK(named_widget(window, "Copy #152E3E"));
    tap("retake");
    CHECK(named_widget(window, "SAMPLE"));
    tap("timer");
    click_name("Return to camera");
    CHECK(named_widget(window, "CAMERA"));
    test_camera_allow(true);
    click_name("Enable camera");
    CHECK(named_widget(window, "CAPTURING"));
    GdkPixbuf *frame = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, 640, 480);
    gdk_pixbuf_fill(frame, 0x17b78fff);
    test_camera_video(frame);
    CHECK(named_widget(window, "LIVE"));
    tap("shutter");
    CHECK(named_widget(window, "Copy #17B78F"));
    tap("retake");
    CHECK(named_widget(window, "No photos saved"));
    click_name("Enable camera");
    test_camera_video(NULL);
    CHECK(named_widget(window, "Camera unavailable"));
    click_name("Retry");
    CHECK(named_widget(window, "No photos saved"));
    g_object_unref(frame);
}
