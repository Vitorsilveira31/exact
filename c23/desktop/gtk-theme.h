// Resolve Forma tokens in the node's mode before supplying GTK with
// colors, lengths or brushes. No Contract string is loaded as a stylesheet.
#include <math.h>
#include <stdio.h>

#ifdef EX_DUO_HOST
#include "gtk-duo-icons.h"
#endif

static void initialize_model(void) {
#ifdef EX_LANGUAGES
    for (const char *const *l = g_get_language_names(); *l; ++l) {
        char *tag = g_strndup(*l, strcspn(*l, ".@"));
        g_strdelimit(tag, "_", '-');
        int selected = ex_language(tag);
        g_free(tag);
        if (selected) break;
    }
#endif
    ex_init();
}

// Snapshot the mounted border boxes before the action changes the layout.
// Translate into the content viewport so ancestor scrolling is included.
static int action_source(GtkWidget **items, gpointer data) {
    int source = GPOINTER_TO_INT(data);
#ifdef EX_BOX_COUNT
    ex_read_boxes(source);
    GtkWidget *window = gtk_widget_get_toplevel(items[source]);
    if (!GTK_IS_WINDOW(window)) return source;
    GtkWidget *viewport = gtk_bin_get_child(GTK_BIN(window));
    for (int i = 0; i < ex_count(); ++i) {
        GtkWidget *w = items[i];
        int x, y;
        if (!w || !*ex_dom_id(i) || !gtk_widget_get_mapped(w) ||
            !gtk_widget_translate_coordinates(w, viewport, 0, 0, &x, &y)) continue;
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        GtkBorder margin;
        gtk_style_context_get_margin(style, gtk_style_context_get_state(style), &margin);
        int width = gtk_widget_get_allocated_width(w) - margin.left - margin.right;
        int height = gtk_widget_get_allocated_height(w) - margin.top - margin.bottom;
        ex_box(i, x + margin.left, y + margin.top, width, height, width, height);
    }
#else
    (void)items;
#endif
    return source;
}

static bool system_dark;
static bool full_redraw;

// GTK 3 uses Cairo directly. Honor GTK 4's full-redraw diagnostic by
// expanding existing invalidations without scheduling extra frames.
static void invalidate_full(GdkWindow *window, cairo_region_t *region) {
    GdkRectangle client = {0, 0, gdk_window_get_width(window), gdk_window_get_height(window)};
    cairo_region_union_rectangle(region, &client);
}

static void configure_redraw(GtkWidget *window, gpointer data) {
    (void)data;
    gdk_window_set_invalidate_handler(gtk_widget_get_window(window), invalidate_full);
}

static GtkWidget *new_window(void) {
    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    full_redraw = !g_strcmp0(g_getenv("GSK_DEBUG"), "full-redraw");
    if (full_redraw) g_signal_connect(window, "realize", G_CALLBACK(configure_redraw), NULL);
    return window;
}

#ifdef EX_MODERN_HOST
// A translucent group forms a stacking context. Paint it over ordinary
// siblings as one unit, including the shadows at the group's edges.
static bool translucent_group(GtkWidget *w) {
    return GTK_IS_BOX(w) && gtk_widget_get_opacity(w) > 0 && gtk_widget_get_opacity(w) < 1;
}

static gboolean paint_groups(GtkWidget *box, cairo_t *cr, gpointer data) {
    (void)data;
    GList *children = gtk_container_get_children(GTK_CONTAINER(box));
    bool raised = false;
    for (GList *it = children; it; it = it->next)
        if (gtk_widget_get_visible(it->data) && translucent_group(it->data)) raised = true;
    if (raised) {
        GtkStyleContext *style = gtk_widget_get_style_context(box);
        int width = gtk_widget_get_allocated_width(box), height = gtk_widget_get_allocated_height(box);
        gtk_render_background(style, cr, 0, 0, width, height);
        gtk_render_frame(style, cr, 0, 0, width, height);
        for (int layer = 0; layer < 2; ++layer)
            for (GList *it = children; it; it = it->next)
                if (translucent_group(it->data) == layer)
                    gtk_container_propagate_draw(GTK_CONTAINER(box), it->data, cr);
    }
    g_list_free(children);
    return raised;
}
#endif

static const char *property(int i, const char *key) {
    for (int n = 0; n < ex_style_count(i); ++n)
        if (!strcmp(ex_style_key(i, n), key)) return ex_style_value(i, n);
    return "";
}

static bool parse_color(int i, const char *name, GdkRGBA *color) {
    bool dark = ex_dark(i, system_dark);
#if defined(EX_SURFACES_HOST) || defined(EX_TYPE_TOUR_HOST) || defined(EX_SHARED_HOST) || defined(EX_MODERN_HOST)
    if (!strcmp(name, "AccentColorText") || !strcmp(name, "AccentColor")) {
        int node = i;
        while (node >= 0 && (!*property(node, "accent-color") || !strcmp(property(node, "accent-color"), "AccentColor")))
            node = ex_parent(node);
        const char *accent = node < 0 ? "auto" : property(node, "accent-color");
        if (!strcmp(accent, "auto") || !strcmp(accent, "AccentColorText"))
            accent = dark ? "#68a5fe" : "#0b66d6";
        if (!parse_color(i, accent, color)) return false;
        if (!strcmp(name, "AccentColorText")) {
            double y = .2126 * color->red + .7152 * color->green + .0722 * color->blue;
            return gdk_rgba_parse(color, y >= .5 ? "#000000" : "#ffffff");
        }
        return true;
    }
    if (!strcmp(name, "-exact-secondary-background") || !strcmp(name, "-exact-grouped-background"))
        name = dark ? "#1e1e1e" : "#f5f5f5";
    if (!strcmp(name, "-exact-tertiary-background") || !strcmp(name, "-exact-tertiary-grouped-background"))
        name = dark ? "#292929" : "#ededed";
    if (!strcmp(name, "-exact-secondary-grouped-background")) name = dark ? "#232323" : "#fff";
    if (!strcmp(name, "-exact-tertiary-label") || !strcmp(name, "GrayText"))
        name = dark ? "#929292" : "#707070";
    if (!strcmp(name, "-exact-quaternary-label")) name = dark ? "#666" : "#aaa";
    if (!strcmp(name, "-exact-placeholder")) name = dark ? "#999" : "#777";
    if (!strcmp(name, "-exact-system-blue") || !strcmp(name, "LinkText")) name = dark ? "#68a5fe" : "#0b66d6";
    if (!strcmp(name, "-exact-system-green")) name = dark ? "#30d158" : "#34c759";
    if (!strcmp(name, "-exact-system-orange")) name = dark ? "#ff9f0a" : "#ff9500";
    if (!strcmp(name, "-exact-system-yellow")) name = dark ? "#ffd60a" : "#ffcc00";
    if (!strcmp(name, "-exact-system-indigo")) name = dark ? "#5e5ce6" : "#5856d6";
    if (!strcmp(name, "-exact-system-pink")) name = dark ? "#ff375f" : "#ff2d55";
    if (!strcmp(name, "-exact-system-gray")) name = "#8e8e93";
#ifdef EX_DUO_HOST
    if (!strcmp(name, "-exact-tertiary-fill")) name = dark ? "#ffffff16" : "#00000010";
    // Forma has already chosen the light or dark value. GDK 3 only
    // parses the older comma-separated syntax for RGB colors.
    if (g_str_has_prefix(name, "rgb(") && strstr(name, " / ")) {
        int r, g, b, offset = 0;
        if (sscanf(name, "rgb(%3d %3d %3d / %n", &r, &g, &b, &offset) != 3 || !offset) return false;
        char *end;
        double alpha = g_ascii_strtod(name + offset, &end);
        if (!(*end == ')' && alpha >= 0 && alpha <= 1)) return false;
        *color = (GdkRGBA){ CLAMP(r, 0, 255) / 255., CLAMP(g, 0, 255) / 255.,
                            CLAMP(b, 0, 255) / 255., alpha };
        return true;
    }
#endif
    if (!strcmp(name, "-exact-secondary-fill")) name = dark ? "#ffffff1f" : "#00000019";
    if (!strcmp(name, "ButtonFace")) name = dark ? "#303030" : "#e5e5e5";
    if (!strcmp(name, "ButtonText")) name = dark ? "#fff" : "#000";
    if (!strcmp(name, "Highlight")) name = dark ? "#68a5fe" : "#0b66d6";
    if (!strcmp(name, "HighlightText")) name = dark ? "#000" : "#fff";
#else
    if (!strcmp(name, "AccentColor")) name = property(0, "accent-color");
#endif
#ifdef EX_CALTRAIN_HOST
    if (!strcmp(name, "CanvasText")) name = dark ? "#ffffff" : "#000000";
#endif
    if (!strcmp(name, "Field")) name = dark ? "#1e1e1e" : "#fff";
    if (!strcmp(name, "FieldText")) name = dark ? "#fff" : "#000";
    if (!strcmp(name, "-exact-system-red")) name = dark ? "#ff453a" : "#ff3b30";
    char light_value[32], dark_value[32];
    if (sscanf(name, "light-dark(%31[^,], %31[^)])", light_value, dark_value) == 2)
        name = dark ? dark_value : light_value;
    if (!strcmp(name, "-exact-label")) name = dark ? "#fff" : "#000";
    if (!strcmp(name, "-exact-background")) name = dark ? "#121212" : "#fff";
    if (!strcmp(name, "-exact-separator")) name = dark ? "#ffffff29" : "#0000001f";
    if (!strcmp(name, "-exact-fill")) name = dark ? "#ffffff29" : "#00000024";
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

#ifdef EX_CALTRAIN_HOST
static bool train_crt;
static void train_tone(GdkRGBA *color) {
    if (!train_crt) return;
    // Foreground black and white map to the app's CRT phosphor colors.
    double l = .2126 * color->red + .7152 * color->green + .0722 * color->blue;
    color->red = (138 - 135 * l) / 255.;
    color->green = (255 - 231 * l) / 255.;
    color->blue = (177 - 156 * l) / 255.;
}
#endif

static bool paint_color(int i, const char *name, GdkRGBA *color) {
    if (!*name) return false;
    for (int n = 0; n < ex_token_count(); ++n)
        if (!strcmp(name, ex_token_name(n)))
            return parse_color(i, ex_token_value(i, n, system_dark), color);
    if (!parse_color(i, name, color)) return false;
#ifdef EX_CALTRAIN_HOST
    train_tone(color);
#endif
    return true;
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

#ifdef EX_MOTION_HOST
static bool paused_color(int i, const char *key, GdkRGBA *out);
#endif

static void apply_theme(GtkWidget *w, int i) {
#ifdef EX_MODERN_HOST
    if (GTK_IS_ENTRY(w) && gtk_style_context_has_class(gtk_widget_get_style_context(w), "native-field")) return;
#endif
    GString *css = g_string_new(NULL);
    if (*property(i, "hatch") || g_str_has_prefix(ex_tag(i), "exact-")) add_palette(css, i);
    g_string_append(css, "* {");
    GdkRGBA color;
#if defined(EX_SHARED_HOST) || defined(EX_SHOP_HOST) || defined(EX_CALTRAIN_HOST)
    if (ex_kind(i) == EX_BUTTON) {
        g_string_append(css, "border:none; min-width:0; min-height:0; padding:0; background:transparent;");
        if (ex_font_size(i)) g_string_append_printf(css, "font-size:%dpx;", ex_font_size(i));
    }
#endif
    if (ex_kind(i) == EX_BUTTON && !ex_disabled(i) && !strcmp(ex_button_style(i), "filled") &&
        paint_color(i, "AccentColor", &color))
        add_accent(css, color);
    // Inherited text crosses a pin as a token, so resolve it here using
    // this subtree's scheme and axis values.
    int source = i;
    if (*property(i, "color-scheme") || *property(i, "-exact-mode") || *property(0, "color-scheme") || *ex_color(0))
        while (source >= 0 && !*ex_color(source)) source = ex_parent(source);
#ifdef EX_MODERN_HOST
    // A percentage width adds a style entry but does not make the native
    // button caption inherit the surrounding document's text color.
    if (source >= 0 && source != i && GTK_IS_BUTTON(w) && g_str_has_suffix(property(i, "width"), "%") &&
        gtk_style_context_has_class(gtk_widget_get_style_context(w), "native"))
        source = -1;
    if (source == i && ex_kind(i) == EX_BUTTON && ex_inherited_dial(i, ex_color(i), system_dark)) source = -1;
#endif
    if (source >= 0 && paint_color(i, ex_color(source), &color)) add_color(css, "color", &color);
#ifdef EX_CALTRAIN_HOST
    else if (paint_color(i, "CanvasText", &color)) add_color(css, "color", &color);
    if (g_str_has_suffix(property(i, "padding"), "px"))
        g_string_append_printf(css, "padding:%dpx;", MAX(0, pixels(property(i, "padding"))));
    if (ex_kind(i) == EX_BUTTON) g_string_append_printf(css, "padding:%dpx;", ex_padding(i));
#endif
    if (!g_object_get_data(G_OBJECT(w), "rounded-fill") && paint_color(i, property(i, "background-color"), &color))
        add_color(css, "background-color", &color);
#ifdef EX_MOTION_HOST
    if (paused_color(i, "color", &color)) add_color(css, "color", &color);
    if (paused_color(i, "background-color", &color)) add_color(css, "background-color", &color);
#endif
    if (paint_color(i, property(i, "border-color"), &color)) add_color(css, "border-color", &color);
    int width = pixels(property(i, "border-width")), radius = pixels(property(i, "border-radius"));
#ifdef EX_MODERN_HOST
#ifdef EX_FRAME_HOST
    if (ex_kind(i) == EX_BUTTON) g_string_append(css, "padding:0;");
#endif
    if ((GTK_IS_ENTRY(w) || GTK_IS_BUTTON(w)) && ex_font_size(i))
        g_string_append_printf(css, "font-size:%dpx;", ex_font_size(i));
    if (GTK_IS_ENTRY(w) && g_str_has_prefix(property(i, "border"), "1px solid ") &&
        paint_color(i, property(i, "border") + strlen("1px solid "), &color)) {
        g_string_append(css, "border-width:1px; border-style:solid;");
        add_color(css, "border-color", &color);
    }
    if (!strcmp(ex_tag(i), "header") && !strcmp(property(ex_parent(i), "navigationBar"), "transparent"))
        g_string_append(css, "background:transparent; border:none;");
    if (!strcmp(property(i, "appearance"), "none"))
        g_string_append(css, "border:none; background-image:none; box-shadow:none; min-width:0; min-height:0;");
    if (ex_kind(i) == EX_BUTTON && !strcmp(property(i, "appearance"), "none") &&
        (source < 0 || !*ex_color(source))) g_string_append(css, "color:inherit;");
    if (ex_kind(i) == EX_BUTTON && !strcmp(property(i, "appearance"), "none") &&
        !ex_padding_x(i) && !ex_padding(i) && !ex_padding_top(i))
        g_string_append(css, "min-height:24px; padding:0; font-weight:normal;");
    if (!strcmp(property(i, "appearance"), "none") && !*property(i, "background-color"))
        g_string_append(css, "background-color:transparent;");
    if (!strcmp(property(i, "destructive"), "true")) g_string_append(css,"color:#cc2020;");
    if (!radius && *property(i, "border-radius"))
        for (int j = 0; j < ex_token_count(); ++j)
            if (!strcmp(ex_token_name(j), property(i, "border-radius")))
                radius = pixels(ex_token_value(i, j, system_dark));
#endif
#ifdef EX_SHOP_HOST
    if (GTK_IS_LABEL(w) && !strcmp(ex_tag(ex_parent(i)), "link"))
        g_string_append(css, "text-decoration-line:none;");
    if (width > 0 && paint_color(i, property(i, "border-color"), &color))
        add_color(css, "border-color", &color);
    if (paint_color(i, property(i, "border-bottom-color"), &color)) add_color(css, "border-bottom-color", &color);
    int top = pixels(property(i, "border-top-width"));
    if (top > 0 && paint_color(i, property(i, "border-top-color"), &color)) {
        add_color(css, "border-top-color", &color);
        g_string_append_printf(css, "border-top-width:%dpx; border-top-style:solid;", top);
    }
    if (GTK_IS_ENTRY(w) && !strcmp(property(i, "appearance"), "none"))
        g_string_append(css, "padding:0; background:transparent;");
    if (g_str_has_suffix(property(i, "border-radius"), "rem"))
        radius = (int)(g_ascii_strtod(property(i, "border-radius"), NULL) * 16 + .5);
    if (!strcmp(property(i, "scroll-snap-align"), "start") &&
        paint_color(i, property(ex_parent(ex_parent(ex_parent(i))), "background-color"), &color))
        add_color(css, "background-color", &color);
#endif
#ifdef EX_DUO_HOST
    if (!strcmp(ex_role(i), "tab")) g_string_append(css, "padding:6px 2px;");
    if (GTK_IS_TEXT_VIEW(w)) width = 0;
#endif
    int bottom = pixels(property(i, "border-bottom-width"));
#ifdef EX_TYPE_TOUR_HOST
    if (!strcmp(property(i, "border-bottom-width"), "0.5px")) bottom = 1;
#endif
    if (bottom > 0 && !strcmp(property(i, "border-bottom-style"), "solid"))
        g_string_append_printf(css, "border-bottom-width: %dpx; border-bottom-style: solid;", bottom);
    if (width > 0 && !strcmp(property(i, "border-style"), "solid"))
        g_string_append_printf(css, "border-width: %dpx; border-style: solid;", width);
    if (radius > 0) g_string_append_printf(css, "border-radius: %dpx;", radius);
    if (*property(i, "padding-left") || *property(i, "padding-right") || *property(i, "padding-bottom")) {
        int left = pixels(property(i, "padding-left")), right = pixels(property(i, "padding-right"));
        if (!*property(i, "padding-left")) left = ex_padding_x(i);
        if (!*property(i, "padding-right")) right = ex_padding_x(i);
        int foot = pixels(property(i, "padding-bottom"));
#ifdef EX_SHOP_HOST
        if (g_str_has_prefix(property(i, "padding-bottom"), "calc(12px + env(")) foot = 12;
#endif
        g_string_append_printf(css, "padding: %dpx %dpx %dpx %dpx;", ex_padding_top(i),
                               MAX(0, right), MAX(0, foot), MAX(0, left));
        if (ex_rich_button(i) && !ex_explicit_style(i)) {
#ifdef EX_SHOP_HOST
            g_string_append(css, "min-height:0; font-weight:normal;");
#else
            g_string_append(css, "min-height:0; border:none; font-weight:normal;");
#endif
        }
    }
#ifdef EX_DUO_HOST
    if (g_str_has_prefix(property(i, "padding-left"), "max(calc(env(-exact-safe-area-"))
        g_string_append(css, "padding-left:16px; padding-right:16px;");
    if (!strcmp(ex_tag(i), "header") && g_str_has_prefix(property(i, "padding-top"), "calc(env("))
        g_string_append(css, "padding:8px 16px;");
    if (!strcmp(ex_id(i), "note-sheet")) g_string_append(css, "padding:16px; border-radius:20px 20px 0 0;");
    if (ex_kind(i) == EX_BUTTON && ex_rich_button(i) && *property(i, "background-color"))
        g_string_append(css, "border:none; background-image:none;");
    int first, second, end = 0;
    const char *padding = property(i, "padding");
    if (sscanf(padding, "%4dpx %4dpx%n", &first, &second, &end) == 2 && end && !padding[end] && first >= 0 && second >= 0)
        g_string_append_printf(css, "padding:%dpx %dpx;", first, second);
#endif
    bool plain_entry = ex_kind(i) == EX_INPUT && !strcmp(property(i, "appearance"), "none");
    bool custom_button = ex_kind(i) == EX_BUTTON && !ex_explicit_style(i) &&
                         (ex_rich_button(i) || *property(i, "background-color"));
    if (ex_padding(i) && (plain_entry || custom_button)) {
        g_string_append_printf(css, "min-height: 0; padding: %dpx %dpx %dpx;", ex_padding_top(i),
                               ex_padding_x(i), ex_padding(i));
        if (plain_entry) {
            if (!*property(i, "background-color")) g_string_append(css, "background-color: transparent;");
            if (ex_font_size(i)) g_string_append_printf(css, "font-size: %dpx;", ex_font_size(i));
            int parent = i;
            while (parent >= 0 && !*ex_color(parent)) parent = ex_parent(parent);
            if (parent >= 0 && paint_color(i, ex_color(parent), &color)) add_color(css, "color", &color);
        } else g_string_append(css, "border: none; font-weight: normal;");
    }
    int weight = pixels(property(i, "font-weight"));
    if (weight >= 100 && weight <= 900 && weight % 100 == 0)
        g_string_append_printf(css, "font-weight: %d;", weight);
    int ms;
    if (sscanf(property(i, "transition"), "background-color %6dms", &ms) == 1 && ms > 0)
        g_string_append_printf(css, "transition: background-color %dms;", ms);
    add_gradient(css, i);
    add_shadow(css, i);
#ifdef EX_SURFACES_HOST
    if (!strcmp(property(i, "destructive"), "true"))
        g_string_append(css, "color: #df372e;");
    if (GTK_IS_LINK_BUTTON(w))
        g_string_append(css, "color: @accent; padding: 0; border: none; text-decoration-line: underline;");
#endif
#ifdef EX_MODERN_HOST
    // Resolve on every theme update. An ancestor can switch writing direction
    // without changing this node's own declarations. Keep other edges intact.
    if (ex_has_logical_edges(i)) {
        static const char *const edges[] = {
            "padding-left", "padding-right", "padding-top", "padding-bottom",
            "margin-left", "margin-right", "margin-top", "margin-bottom"
        };
        for (int side = 0; side < 8; ++side) {
            float value = ex_box_edge(i, side, 16.f, NAN);
            if (!isfinite(value)) continue;
            char length[G_ASCII_DTOSTR_BUF_SIZE];
            g_ascii_formatd(length, sizeof length, "%.6f", value);
            g_string_append_printf(css, "%s:%spx;", edges[side], length);
        }
    }
#endif
    g_string_append_c(css, '}');
#ifdef EX_SURFACES_HOST
    if ((ex_kind(i) == EX_TOGGLE || GTK_IS_RANGE(w) || GTK_IS_PROGRESS_BAR(w)) &&
        parse_color(i, "AccentColor", &color)) {
        if (GTK_IS_PROGRESS_BAR(w)) g_string_append(css, "trough {min-width: 0;}");
        char *value = gdk_rgba_to_string(&color);
        g_string_append_printf(css, "check:checked, radio:checked, switch:checked, highlight, progress"
                               "{background-image:none; background-color:%s; border-color:%s;}", value, value);
        g_free(value);
    }
#endif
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
