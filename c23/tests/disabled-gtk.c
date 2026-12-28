// Compare the centers of the five buttons in host/linux/tests/pixels.rs.
#include <gtk/gtk.h>

static GtkWidget *find(GtkWidget *w, const char *id) {
    if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next) found = find(p->data, id);
    g_list_free(children);
    return found;
}

static void check(GtkWidget *window, const char *id, bool disabled, double opacity) {
    GtkWidget *button = find(window, id);
    g_assert_true(GTK_IS_BUTTON(button));
    g_assert_cmpint(gtk_widget_is_sensitive(button), ==, !disabled);
    g_assert_cmpfloat_with_epsilon(gtk_widget_get_opacity(button), opacity, 1. / 255);
}

static unsigned center(GtkWidget *button) {
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 1, 1);
    cairo_t *cr = cairo_create(surface);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    cairo_translate(cr, -gtk_widget_get_allocated_width(button) / 2, -gtk_widget_get_allocated_height(button) / 2);
    gtk_widget_draw(button, cr);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    unsigned value;
    memcpy(&value, cairo_image_surface_get_data(surface), sizeof value);
    cairo_surface_destroy(surface);
    return value & 0xffffff;
}

int test_window(GtkWidget *window, const char *fixture) {
    if (!strcmp(fixture, "disabled-buttons")) {
        check(window, "native", true, 1);
        check(window, "bare", true, .45);
        check(window, "literal", true, .45);
        check(window, "half", true, .5);
        check(window, "derived", true, 1);
        check(window, "reverse", true, 1);
        check(window, "sibling", true, .45);
        return 0;
    }
    const char *ids[] = {"turn", "plain", "styled", "full", "grouped"};
    const unsigned colors[] = {0x0000ff, 0x8c8cff, 0x00ff00, 0x0000ff, 0x8c8cff};
    g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, NULL);
    for (int frame = 0; frame < 3; ++frame) {
        if (frame) gtk_button_clicked(GTK_BUTTON(find(window, "turn")));
        while (g_main_context_iteration(NULL, FALSE)) {}
        for (int i = 0; i < 5; ++i) {
            bool disabled = frame != 1 && i != 0;
            check(window, ids[i], disabled, disabled && (i == 1 || i == 4) ? .45 : 1);
            g_assert_cmphex(center(find(window, ids[i])), ==, disabled ? colors[i] : 0x0000ff);
        }
    }
    return 0;
}
