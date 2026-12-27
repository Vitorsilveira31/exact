// Resolve Forma tokens in the node's mode before supplying GTK with
// colors, lengths or brushes. No Contract string is loaded as a stylesheet.
#include <math.h>
#include <stdio.h>

static bool system_dark;

static const char *property(int i, const char *key) {
    for (int n = 0; n < ex_style_count(i); ++n)
        if (!strcmp(ex_style_key(i, n), key)) return ex_style_value(i, n);
    return "";
}

static bool parse_color(int i, const char *name, GdkRGBA *color) {
    bool dark = ex_dark(i, system_dark);
    if (!strcmp(name, "-exact-label")) name = dark ? "#fff" : "#000";
    if (!strcmp(name, "-exact-secondary-label")) name = dark ? "#bdbdbd" : "#474747";
    if (*name == '#' && strlen(name) == 9) {
        char rgb[8] = {0};
        memcpy(rgb, name, 7);
        int a = g_ascii_xdigit_value(name[7]), b = g_ascii_xdigit_value(name[8]);
        if (a < 0 || b < 0 || !gdk_rgba_parse(color, rgb)) return false;
        color->alpha = (16 * a + b) / 255.;
        return true;
    }
    return gdk_rgba_parse(color, name);
}

static bool paint_color(int i, const char *name, GdkRGBA *color) {
    if (!*name) return false;
    for (int n = 0; n < ex_token_count(); ++n)
        if (!strcmp(name, ex_token_name(n)))
            return parse_color(i, ex_token_value(i, n, system_dark), color);
    return parse_color(i, name, color);
}

// Native GTK children can query their local palette with
// gtk_style_context_lookup_color. An empty slot emits no native messages.
static void add_palette(GString *css, int i) {
    for (int n = 0; n < ex_token_count(); ++n) {
        GdkRGBA color;
        if (!parse_color(i, ex_token_value(i, n, system_dark), &color)) continue;
        char *name = g_strdup(ex_token_name(n));
        g_strcanon(name, G_CSET_A_2_Z G_CSET_a_2_z G_CSET_DIGITS "_-", '_');
        char *value = gdk_rgba_to_string(&color);
        g_string_append_printf(css, "@define-color exact_%s %s;", name, value);
        g_free(name);
        g_free(value);
    }
}

static void add_color(GString *css, const char *key, const GdkRGBA *color) {
    char *value = gdk_rgba_to_string(color);
    g_string_append_printf(css, "%s: %s;", key, value);
    g_free(value);
}

// The neutral painter chooses black ink above CIE lightness 49
// (host/painted/src/paint/look.rs). Compare in relative luminance.
static double linear(double s) {
    return s <= .04045 ? s / 12.92 : pow((s + .055) / 1.055, 2.4);
}

static void add_accent(GString *css, GdkRGBA color) {
    add_color(css, "background-color", &color);
    double y = .2126 * linear(color.red) + .7152 * linear(color.green) + .0722 * linear(color.blue);
    double threshold = (49. + 16.) / 116.;
    g_string_append(css, y > threshold * threshold * threshold ? "color: #000;" : "color: #fff;");
}

static int pixels(const char *text) {
    char *end;
    gint64 value = g_ascii_strtoll(text, &end, 10);
    if (end == text || (*end && strcmp(end, "px")) || value < -4096 || value > 4096) return 0;
    return (int)value;
}

static void add_shadow(GString *css, int i) {
    char x[32], y[32], blur[32], name[128];
    int opacity = 100, factor = 1;
    GdkRGBA color;
    if (sscanf(property(i, "filter"), "drop-shadow(%31s %31s %31s %127[^)])",
               x, y, blur, name) == 4) {
        // A drop shadow's blur is the standard deviation. A GTK box
        // shadow's blur radius is twice that, on this rounded rectangle.
        factor = 2;
    } else if (sscanf(property(i, "box-shadow"),
                      "%31s %31s %31s color-mix(in srgb, %127s %3d%%, transparent)",
                      x, y, blur, name, &opacity) != 5 || opacity < 0 || opacity > 100)
        return;
    if (!paint_color(i, name, &color) || pixels(blur) < 0) return;
    color.alpha *= opacity / 100.;
    char *value = gdk_rgba_to_string(&color);
    g_string_append_printf(css, "box-shadow: %dpx %dpx %dpx %s;",
                           pixels(x), pixels(y), factor * pixels(blur), value);
    g_free(value);
}

static void add_gradient(GString *css, int i) {
    char start[128], end[128];
    int angle;
    GdkRGBA a, b;
    if (sscanf(property(i, "background-image"), "linear-gradient(%3ddeg, %127[^,], %127[^)])",
               &angle, start, end) != 3 || angle < 0 || angle > 270 || angle % 90 ||
        !paint_color(i, start, &a) || !paint_color(i, end, &b)) return;
    static const char *const direction[] = {"top", "right", "bottom", "left"};
    char *from = gdk_rgba_to_string(&a), *to = gdk_rgba_to_string(&b);
    g_string_append_printf(css, "background-image: linear-gradient(to %s, %s, %s);",
                           direction[angle / 90], from, to);
    g_free(from);
    g_free(to);
}

static void apply_theme(GtkWidget *w, int i) {
    if (GTK_IS_DRAWING_AREA(w)) {
        gtk_widget_queue_draw(w);
        return;
    }
    GString *css = g_string_new(NULL);
    if (*property(i, "hatch") || g_str_has_prefix(ex_tag(i), "exact-")) add_palette(css, i);
    g_string_append(css, "* {");
    GdkRGBA color;
    if (ex_kind(i) == EX_BUTTON && !ex_disabled(i) && !strcmp(ex_button_style(i), "filled") &&
        paint_color(i, "AccentColor", &color))
        add_accent(css, color);
    // Inherited text crosses a pin as a token, so resolve it here using
    // this subtree's scheme and axis values.
    int source = i;
    if (*property(i, "color-scheme") || *property(i, "-exact-mode"))
        while (source >= 0 && !*ex_color(source)) source = ex_parent(source);
    if (source >= 0 && paint_color(i, ex_color(source), &color)) add_color(css, "color", &color);
    if (paint_color(i, property(i, "background-color"), &color)) add_color(css, "background-color", &color);
    if (paint_color(i, property(i, "border-color"), &color)) add_color(css, "border-color", &color);
    int width = pixels(property(i, "border-width")), radius = pixels(property(i, "border-radius"));
    if (width > 0 && !strcmp(property(i, "border-style"), "solid"))
        g_string_append_printf(css, "border-width: %dpx; border-style: solid;", width);
    if (radius > 0) g_string_append_printf(css, "border-radius: %dpx;", radius);
    int ms;
    if (sscanf(property(i, "transition"), "background-color %6dms", &ms) == 1 && ms > 0)
        g_string_append_printf(css, "transition: background-color %dms;", ms);
    add_gradient(css, i);
    add_shadow(css, i);
    g_string_append_c(css, '}');
    const char *previous = g_object_get_data(G_OBJECT(w), "theme-css");
    if ((!previous && !strcmp(css->str, "* {}")) || !g_strcmp0(previous, css->str)) {
        g_string_free(css, TRUE);
        return;
    }
    GtkCssProvider *sheet = g_object_get_data(G_OBJECT(w), "theme-sheet");
    if (!sheet) {
        sheet = gtk_css_provider_new();
        gtk_style_context_add_provider(gtk_widget_get_style_context(w), GTK_STYLE_PROVIDER(sheet),
                                       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
        g_object_set_data_full(G_OBJECT(w), "theme-sheet", sheet, g_object_unref);
    }
    gtk_css_provider_load_from_data(sheet, css->str, -1, NULL);
    g_object_set_data_full(G_OBJECT(w), "theme-css", g_string_free(css, FALSE), g_free);
}

// A circle lives in the SVG's coordinate system and takes no layout slot.
static gboolean draw_svg(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double x, y, vw, vh;
    if (sscanf(property(i, "viewBox"), "%lf %lf %lf %lf", &x, &y, &vw, &vh) == 4 &&
        vw > 0 && vh > 0 && isfinite(x) && isfinite(y) && isfinite(vw) && isfinite(vh)) {
        double scale = MIN(width / vw, height / vh);
        cairo_translate(cr, (width - vw * scale) / 2., (height - vh * scale) / 2.);
        cairo_scale(cr, scale, scale);
        cairo_translate(cr, -x, -y);
    }
    for (int j = i + 1; j < ex_count() && ex_parent(j) == i; ++j) {
        if (strcmp(ex_tag(j), "circle") || !ex_visible(j)) continue;
        int r = pixels(property(j, "r"));
        if (r <= 0) continue;
        cairo_arc(cr, pixels(property(j, "cx")), pixels(property(j, "cy")), r, 0, 2 * G_PI);
        GdkRGBA ink;
        if (paint_color(j, property(j, "fill"), &ink)) {
            gdk_cairo_set_source_rgba(cr, &ink);
            cairo_fill_preserve(cr);
        }
        if (paint_color(j, property(j, "stroke"), &ink)) {
            gdk_cairo_set_source_rgba(cr, &ink);
            cairo_set_line_width(cr, 1);
            cairo_stroke(cr);
        }
        cairo_new_path(cr);
    }
    return TRUE;
}
