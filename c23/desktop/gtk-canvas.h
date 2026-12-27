// Direct Cairo port of the fixtures in apps/canvas-gallery. Each mounted
// surface has its own bitmap and context. Retain both across steps and
// backdrop changes, and replace both on a bitmap resize or remount.
#include "gtk-fonts.h"

typedef struct {
    cairo_surface_t *bitmap;
    cairo_t *cr;
    int width, height, scale, step;
    bool saved;
} Canvas;

static GdkPixbuf *tile_image, *preview;
static char *capture_path;
static GBytes *capture_bytes;
#ifdef EX_GTK_TEST
GBytes *canvas_file(void) { return capture_bytes; }
#endif

enum { INK = 0x0f172a, RED = 0xef4444, BLUE = 0x2563eb, GREEN = 0x16a34a,
       SKY = 0x0ea5e9, VIOLET = 0x7c3aed, ORANGE = 0xf97316, CRIMSON = 0xdc2626 };
static const double tau = 2 * G_PI;

static void canvas_alpha(cairo_t *c, int rgb, double a) {
    cairo_set_source_rgba(c, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255., a);
}

static void ink_color(cairo_t *c, int rgb) { canvas_alpha(c, rgb, 1); }

static void canvas_box(cairo_t *c, double x, double y, double w, double h) {
    cairo_rectangle(c, x, y, w, h);
    cairo_fill(c);
}

static void canvas_frame(cairo_t *c, double x, double y, double w, double h, double line) {
    cairo_rectangle(c, x, y, w, h);
    cairo_set_line_width(c, line);
    cairo_stroke(c);
}

static void canvas_clear(cairo_t *c, double x, double y, double w, double h) {
    cairo_save(c);
    cairo_set_operator(c, CAIRO_OPERATOR_CLEAR);
    canvas_box(c, x, y, w, h);
    cairo_restore(c);
}

static void segment(cairo_t *c, double x, double y, double x2, double y2, double line) {
    cairo_set_line_width(c, line);
    cairo_move_to(c, x, y);
    cairo_line_to(c, x2, y2);
    cairo_stroke(c);
}

static void color_stop(cairo_pattern_t *g, double stop, int rgb) {
    cairo_pattern_add_color_stop_rgb(g, stop, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255.);
}

static void round_path(cairo_t *c, double x, double y, double w, double h, double a, double b, double d, double e) {
    cairo_arc(c, x + w - b, y + b, b, -G_PI_2, 0);
    cairo_arc(c, x + w - d, y + h - d, d, 0, G_PI_2);
    cairo_arc(c, x + e, y + h - e, e, G_PI_2, G_PI);
    cairo_arc(c, x + a, y + a, a, G_PI, G_PI * 1.5);
    cairo_close_path(c);
}

static void star_path(cairo_t *c, double x, double y, double r) {
    for (int j = 0; j < 5; ++j) {
        double a = -G_PI_2 + 4 * G_PI * j / 5;
        cairo_line_to(c, x + r * cos(a), y + r * sin(a));
    }
    cairo_close_path(c);
}

static bool canvas_shapes(cairo_t *c, const char *name) {
    ink_color(c, INK);
    cairo_set_line_width(c, 3);
    if (!strcmp(name, "arc")) {
        ink_color(c, RED);
        cairo_arc(c, 40, 50, 28, 0, G_PI);
        cairo_fill(c);
        ink_color(c, BLUE);
        cairo_arc_negative(c, 110, 50, 28, 0, -G_PI);
        cairo_fill(c);
        ink_color(c, INK);
        cairo_arc(c, 75, 50, 40, -G_PI_2, 0);
        cairo_stroke(c);
        cairo_arc(c, 75, 50, 12, 0, tau);
        cairo_stroke(c);
        ink_color(c, GREEN);
        cairo_move_to(c, 75, 85);
        cairo_arc(c, 75, 85, 12, G_PI, 1.5 * G_PI);
        cairo_fill(c);
    } else if (!strcmp(name, "caps")) {
        cairo_line_cap_t caps[] = {CAIRO_LINE_CAP_BUTT, CAIRO_LINE_CAP_ROUND, CAIRO_LINE_CAP_SQUARE};
        cairo_line_join_t joins[] = {CAIRO_LINE_JOIN_MITER, CAIRO_LINE_JOIN_ROUND, CAIRO_LINE_JOIN_BEVEL};
        for (int j = 0; j < 3; ++j) {
            cairo_set_line_cap(c, caps[j]);
            segment(c, 15, 15 + 18 * j, 60, 15 + 18 * j, 10);
        }
        cairo_set_line_cap(c, CAIRO_LINE_CAP_BUTT);
        ink_color(c, VIOLET);
        cairo_set_line_width(c, 8);
        for (int j = 0; j < 3; ++j) {
            cairo_set_line_join(c, joins[j]);
            cairo_move_to(c, 80 + 22 * j, 85);
            cairo_line_to(c, 90 + 22 * j, 20);
            cairo_line_to(c, 100 + 22 * j, 85);
            cairo_stroke(c);
        }
        cairo_set_line_join(c, CAIRO_LINE_JOIN_MITER);
        cairo_set_miter_limit(c, 1.5);
        cairo_set_line_width(c, 6);
        ink_color(c, ORANGE);
        cairo_move_to(c, 10, 90);
        cairo_line_to(c, 30, 70);
        cairo_line_to(c, 50, 90);
        cairo_stroke(c);
    } else if (!strcmp(name, "dash")) {
        cairo_set_dash(c, (double[]){10, 5}, 2, 0);
        segment(c, 10, 15, 140, 15, 3);
        for (int j = 0; j < 2; ++j) {
            cairo_set_dash(c, (double[]){8, 4, 2}, 3, j * 6);
            segment(c, 10, 35 + 20 * j, 140, 35 + 20 * j, 3);
        }
        cairo_set_dash(c, (double[]){12, 6}, 2, 0);
        cairo_set_line_width(c, 4);
        ink_color(c, CRIMSON);
        cairo_arc(c, 75, 78, 16, 0, tau);
        cairo_stroke(c);
        cairo_set_dash(c, NULL, 0, 0);
        canvas_frame(c, 110, 65, 30, 25, 4);
    } else if (!strcmp(name, "arcto")) {
        cairo_move_to(c, 10, 90);
        cairo_arc(c, 30, 30, 20, G_PI, G_PI * 1.5);
        cairo_arc(c, 40, 40, 30, -G_PI_2, 0);
        cairo_line_to(c, 70, 90);
        cairo_stroke(c);
        ink_color(c, BLUE);
        cairo_move_to(c, 85, 20);
        cairo_line_to(c, 110, 20);
        cairo_line_to(c, 140, 45);
        cairo_stroke(c);
        cairo_move_to(c, 85, 60);
        cairo_line_to(c, 140, 60);
        cairo_line_to(c, 140, 90);
        cairo_stroke(c);
    } else if (!strcmp(name, "roundrect")) {
        ink_color(c, SKY);
        round_path(c, 8, 8, 60, 38, 10, 10, 10, 10);
        cairo_fill(c);
        ink_color(c, 0xa855f7);
        round_path(c, 80, 8, 62, 38, 2, 10, 18, 26);
        cairo_fill(c);
        ink_color(c, 0xf59e0b);
        cairo_save(c);
        cairo_scale(c, 1, .4);
        round_path(c, 8, 135, 60, 95, 20, 20, 20, 20);
        cairo_restore(c);
        cairo_fill(c);
        ink_color(c, INK);
        round_path(c, 80, 54, 62, 38, 16, 4, 16, 4);
        cairo_stroke(c);
        ink_color(c, RED);
        cairo_arc(c, 110, 72, 10, 0, tau);
        cairo_fill(c);
    } else if (!strcmp(name, "ellipse")) {
        cairo_save(c);
        cairo_translate(c, 40, 50);
        cairo_rotate(c, .5);
        cairo_scale(c, 30, 16);
        ink_color(c, GREEN);
        cairo_arc(c, 0, 0, 1, 0, tau);
        cairo_fill(c);
        cairo_arc_negative(c, 0, 0, 1, 0, -G_PI);
        cairo_restore(c);
        cairo_set_line_width(c, 2);
        cairo_stroke(c);
        ink_color(c, 0xe11d48);
        cairo_set_fill_rule(c, CAIRO_FILL_RULE_EVEN_ODD);
        star_path(c, 110, 52, 32);
        cairo_fill(c);
    } else if (!strcmp(name, "transform")) {
        cairo_save(c);
        cairo_translate(c, 30, 30);
        cairo_rotate(c, .4);
        ink_color(c, SKY);
        canvas_box(c, -15, -10, 30, 20);
        cairo_restore(c);
        cairo_save(c);
        cairo_translate(c, 75, 50);
        cairo_scale(c, 3, 1);
        ink_color(c, CRIMSON);
        cairo_set_line_width(c, 2);
        cairo_arc(c, 0, 0, 10, 0, tau);
        cairo_stroke(c);
        cairo_restore(c);
        cairo_save(c);
        cairo_transform(c, &(cairo_matrix_t){1, .3, -.4, 1, 110, 60});
        ink_color(c, 0x84cc16);
        canvas_box(c, 0, 0, 25, 25);
        cairo_restore(c);
        ink_color(c, VIOLET);
        canvas_frame(c, 10, 70, 40, 20, 4);
        ink_color(c, INK);
        canvas_box(c, 140, 5, 5, 5);
    } else if (!strcmp(name, "kept")) {
        cairo_move_to(c, 20, 80);
        cairo_line_to(c, 60, 15);
        cairo_line_to(c, 100, 80);
        cairo_close_path(c);
        cairo_path_t *path = cairo_copy_path(c);
        ink_color(c, 0xfde047);
        cairo_fill(c);
        canvas_clear(c, 50, 50, 20, 20);
        ink_color(c, INK);
        cairo_set_line_width(c, 4);
        cairo_append_path(c, path);
        cairo_stroke_preserve(c);
        cairo_path_destroy(path);
        cairo_rectangle(c, 110, 20, 30, 60);
        canvas_alpha(c, BLUE, .5);
        cairo_fill(c);
    } else return false;
    return true;
}

static bool canvas_paint(cairo_t *c, const char *name) {
    if (!strcmp(name, "linear")) {
        cairo_pattern_t *g = cairo_pattern_create_linear(10, 0, 140, 0);
        color_stop(g, 0, RED);
        color_stop(g, 1, BLUE);
        cairo_set_source(c, g);
        canvas_box(c, 10, 10, 130, 35);
        color_stop(g, .5, 0xfacc15);
        canvas_box(c, 10, 55, 130, 35);
        cairo_pattern_destroy(g);
    } else if (!strcmp(name, "radial")) {
        cairo_pattern_t *g = cairo_pattern_create_radial(40, 50, 4, 40, 50, 36);
        color_stop(g, 0, 0xffffff);
        cairo_pattern_add_color_stop_rgb(g, .6, .08, .72, .50666667);
        cairo_pattern_add_color_stop_rgba(g, 1, 0, 0, 0, 0);
        cairo_set_source(c, g);
        canvas_box(c, 0, 0, 80, 100);
        cairo_pattern_t *b = cairo_pattern_create_radial(100, 40, 5, 115, 55, 30);
        color_stop(b, 0, ORANGE);
        color_stop(b, 1, 0x7c2d12);
        cairo_set_source(c, b);
        cairo_arc(c, 115, 55, 30, 0, tau);
        cairo_fill(c);
        cairo_pattern_destroy(b);
        cairo_set_source(c, g);
        canvas_frame(c, 85, 8, 55, 12, 6);
        cairo_pattern_destroy(g);
    } else if (!strcmp(name, "alpha")) {
        canvas_alpha(c, RED, .6);
        canvas_box(c, 15, 15, 60, 50);
        canvas_alpha(c, BLUE, .6);
        canvas_box(c, 45, 35, 60, 50);
        canvas_alpha(c, GREEN, .5);
        cairo_arc(c, 110, 40, 26, 0, tau);
        cairo_fill(c);
        canvas_alpha(c, INK, .25);
        canvas_frame(c, 10, 70, 130, 20, 8);
    } else if (!strcmp(name, "composite")) {
        cairo_operator_t modes[] = {CAIRO_OPERATOR_OVER, CAIRO_OPERATOR_ATOP, CAIRO_OPERATOR_DEST_OVER,
            CAIRO_OPERATOR_DEST_OUT, CAIRO_OPERATOR_XOR, CAIRO_OPERATOR_ADD, CAIRO_OPERATOR_MULTIPLY,
            CAIRO_OPERATOR_SCREEN, CAIRO_OPERATOR_OVERLAY, CAIRO_OPERATOR_DARKEN, CAIRO_OPERATOR_LIGHTEN,
            CAIRO_OPERATOR_COLOR_DODGE, CAIRO_OPERATOR_COLOR_BURN, CAIRO_OPERATOR_HARD_LIGHT,
            CAIRO_OPERATOR_SOFT_LIGHT, CAIRO_OPERATOR_DIFFERENCE, CAIRO_OPERATOR_EXCLUSION,
            CAIRO_OPERATOR_HSL_HUE, CAIRO_OPERATOR_HSL_SATURATION, CAIRO_OPERATOR_HSL_COLOR,
            CAIRO_OPERATOR_HSL_LUMINOSITY};
        for (int j = 0; j < (int)G_N_ELEMENTS(modes); ++j) {
            int x = j % 7 * 21 + 2, y = j / 7 * 33 + 2;
            cairo_save(c);
            cairo_rectangle(c, x, y, 20, 32);
            cairo_clip(c);
            canvas_alpha(c, BLUE, .7);
            canvas_box(c, x, y, 14, 22);
            cairo_set_operator(c, modes[j]);
            canvas_alpha(c, RED, .8);
            cairo_arc(c, x + 13, y + 20, 9, 0, tau);
            cairo_fill(c);
            cairo_restore(c);
        }
    } else if (!strcmp(name, "clip")) {
        for (int j = 0; j < 2; ++j) {
            cairo_save(c);
            if (j) cairo_set_fill_rule(c, CAIRO_FILL_RULE_EVEN_ODD);
            star_path(c, 38 + 74 * j, 52, 34);
            cairo_clip(c);
            ink_color(c, j ? 0xf43f5e : SKY);
            canvas_box(c, j * 75, 0, 75, 100);
            cairo_restore(c);
        }
        ink_color(c, INK);
        canvas_box(c, 70, 45, 10, 10);
    } else if (!strcmp(name, "clear")) {
        ink_color(c, 0x1e293b);
        canvas_box(c, 0, 0, 150, 100);
        cairo_save(c);
        cairo_translate(c, 45, 50);
        cairo_rotate(c, .5);
        canvas_clear(c, -20, -12, 40, 24);
        cairo_restore(c);
        cairo_arc(c, 110, 50, 25, 0, tau);
        cairo_clip(c);
        canvas_clear(c, 90, 20, 60, 30);
    } else if (!strcmp(name, "bitmap")) {
        ink_color(c, 0xe2e8f0);
        canvas_box(c, 0, 0, 40, 25);
        ink_color(c, INK);
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 8; ++x)
                if ((x + y) % 2) canvas_box(c, x * 5, y * 5, 5, 5);
        ink_color(c, CRIMSON);
        segment(c, 0, 25, 40, 0, 1);
    } else return false;
    return true;
}

typedef struct {
    double size, spacing, limit;
    int align;  // -1 left, 0 center, 1 right
    const char *baseline;
    bool bold, italic, stroke, measure, rtl;
} CanvasType;

static void canvas_text(cairo_t *c, const char *text, double x, double y, CanvasType style) {
    PangoLayout *layout = pango_cairo_create_layout(c);
    PangoContext *context = pango_layout_get_context(layout);
    pango_context_set_round_glyph_positions(context, FALSE);
    pango_layout_set_auto_dir(layout, FALSE);
    pango_context_set_base_dir(context, style.rtl ? PANGO_DIRECTION_RTL : PANGO_DIRECTION_LTR);
    pango_layout_set_text(layout, text, -1);
    PangoFontDescription *desc = pango_font_description_new();
    pango_font_description_set_family(desc, fonts.families[0]);
    pango_font_description_set_absolute_size(desc, style.size * PANGO_SCALE);
    pango_font_description_set_weight(desc, style.bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_font_description_set_style(desc, style.italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
    pango_layout_set_font_description(layout, desc);
    pango_font_description_free(desc);
    if (style.spacing) {
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_letter_spacing_new(style.spacing * PANGO_SCALE));
        pango_layout_set_attributes(layout, attrs);
        pango_attr_list_unref(attrs);
    }
    PangoRectangle extent, logical;
    pango_layout_get_extents(layout, &extent, &logical);
    double ascent = pango_layout_get_baseline(layout) / (double)PANGO_SCALE;
    double width = logical.width / (double)PANGO_SCALE, height = logical.height / (double)PANGO_SCALE;
    const char *base = style.baseline ? style.baseline : "alphabetic";
    double baseline = ascent;
    if (!strcmp(base, "top")) baseline = 0;
    if (!strcmp(base, "hanging")) baseline = ascent * .2;
    if (!strcmp(base, "middle")) baseline = height * .5;
    if (!strcmp(base, "ideographic") || !strcmp(base, "bottom")) baseline = height;
    cairo_save(c);
    cairo_translate(c, x - width * (1 + style.align) * .5, y - baseline);
    if (style.limit && width > style.limit) cairo_scale(c, style.limit / width, 1);
    if (style.measure) {
        double left = extent.x / (double)PANGO_SCALE, top = extent.y / (double)PANGO_SCALE;
        double w = extent.width / (double)PANGO_SCALE, h = extent.height / (double)PANGO_SCALE;
        cairo_save(c);
        ink_color(c, RED);
        canvas_frame(c, left, top, w, h, 1);
        cairo_restore(c);
        canvas_box(c, left, top + h + 2, width, 2);
    }
    cairo_move_to(c, 0, 0);
    if (style.stroke) {
        pango_cairo_layout_path(c, layout);
        cairo_set_line_width(c, 1);
        cairo_stroke(c);
    } else pango_cairo_show_layout(c, layout);
    cairo_restore(c);
    cairo_new_path(c);
    g_object_unref(layout);
}

static bool canvas_typography(cairo_t *c, int node, const char *name) {
    if (!strcmp(name, "textalign")) {
        ink_color(c, 0x94a3b8);
        segment(c, 75.5, 0, 75.5, 100, 1);
        ink_color(c, INK);
        const char *labels[] = {"start", "end", "left", "right", "center"};
        for (int j = 0; j < 5; ++j)
            canvas_text(c, labels[j], 75, 16 + 19 * j,
                        (CanvasType){.size=15, .align=j == 4 ? 0 : j % 2 ? 1 : -1});
    } else if (!strcmp(name, "baseline")) {
        ink_color(c, RED);
        segment(c, 0, 50.5, 150, 50.5, 1);
        ink_color(c, 0x1e293b);
        const char *bases[] = {"top", "hanging", "middle", "alphabetic", "ideographic", "bottom"};
        for (int j = 0; j < 6; ++j)
            canvas_text(c, "Ág", 2 + 25 * j, 50, (CanvasType){.size=18, .align=-1, .bold=true, .baseline=bases[j]});
    } else if (!strcmp(name, "textstyle")) {
        ink_color(c, VIOLET);
        canvas_text(c, "Italic", 6, 20, (CanvasType){.size=16, .align=-1, .italic=true});
        ink_color(c, INK);
        canvas_text(c, "Stroke", 70, 22, (CanvasType){.size=22, .align=-1, .bold=true, .stroke=true});
        cairo_pattern_t *g = cairo_pattern_create_linear(6, 0, 140, 0);
        color_stop(g, 0, RED);
        color_stop(g, 1, BLUE);
        cairo_set_source(c, g);
        canvas_text(c, "Gradient", 6, 52, (CanvasType){.size=24, .align=-1, .bold=true});
        cairo_pattern_destroy(g);
        ink_color(c, GREEN);
        canvas_text(c, "Squeezed into sixty", 6, 74, (CanvasType){.size=16, .align=-1, .limit=60});
        ink_color(c, INK);
        canvas_text(c, "spaced", 72, 74, (CanvasType){.size=16, .align=-1, .spacing=3});
        cairo_translate(c, 20, 92);
        cairo_rotate(c, -.12);
        ink_color(c, 0xb45309);
        canvas_text(c, "rotated 12°", 0, 0, (CanvasType){.size=16, .align=-1});
    } else if (!strcmp(name, "textmeasure")) {
        ink_color(c, INK);
        canvas_text(c, "Measure", 8, 36, (CanvasType){.size=26, .align=-1, .measure=true});
        canvas_text(c, "jumpy", 75, 60, (CanvasType){.size=20, .baseline="top", .bold=true, .measure=true});
    } else if (!strcmp(name, "textrtl")) {
        ink_color(c, INK);
        canvas_text(c, "Hello, world!", 144, 22, (CanvasType){.size=16, .align=1, .rtl=true});
        canvas_text(c, "(end) 42", 144, 46, (CanvasType){.size=16, .align=-1, .rtl=true});
        ink_color(c, BLUE);
        canvas_text(c, "Hello, world!", 6, 72, (CanvasType){.size=16, .align=-1});
        GdkRGBA color;
        if (paint_color(node, ex_color(node), &color)) gdk_cairo_set_source_rgba(c, &color);
        canvas_text(c, "current colour", 6, 94, (CanvasType){.size=16, .align=-1});
    } else return false;
    return true;
}

static void tile(cairo_t *c, double x, double y, double w, double h, double alpha, bool smooth) {
    if (!tile_image) return;
    cairo_save(c);
    cairo_translate(c, x, y);
    cairo_scale(c, w / 40, h / 30);
    gdk_cairo_set_source_pixbuf(c, tile_image, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(c), smooth ? CAIRO_FILTER_BILINEAR : CAIRO_FILTER_NEAREST);
    cairo_rectangle(c, 0, 0, 40, 30);
    cairo_clip(c);
    cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_PAD);
    cairo_paint_with_alpha(c, alpha);
    cairo_restore(c);
}

static void heart(cairo_t *c) {
    cairo_arc(c, 40, 25, 10, G_PI, tau);
    cairo_arc(c, 60, 25, 10, G_PI, tau);
    cairo_curve_to(c, 70, 25 + 40./3, 50 + 40./3, 50, 50, 60);
    cairo_curve_to(c, 50 - 40./3, 50, 30, 25 + 40./3, 30, 25);
    cairo_close_path(c);
}

static void ring(cairo_t *c) {
    cairo_arc(c, 110, 50, 30, 0, tau);
    cairo_new_sub_path(c);
    cairo_arc_negative(c, 110, 50, 15, 0, -tau);
}

// Sample solid conical gradients at device-pixel centers before clipping.
static void conic(cairo_t *c, int scale, int x, int y, double start, const int *colors, int segments) {
    int n = 80 * scale;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, n, n);
    guint32 *buffer = (guint32 *)cairo_image_surface_get_data(surface);
    for (int v = 0; v < n; ++v) {
        for (int u = 0; u < n; ++u) {
            double turn = (atan2(v + .5 - n / 2, u + .5 - n / 2) - start) / tau;
            double pos = (turn - floor(turn)) * segments;
            int k = MIN(segments - 1, (int)pos);
            double f = pos - k;
            guint32 pixel = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                int a = (colors[k] >> shift) & 255, b = (colors[k + 1] >> shift) & 255;
                pixel |= (guint32)round(a + (b - a) * f) << shift;
            }
            buffer[v * n + u] = pixel;
        }
    }
    cairo_surface_mark_dirty(surface);
    cairo_surface_set_device_scale(surface, scale, scale);
    cairo_set_source_surface(c, surface, x - 40, y - 40);
    cairo_fill(c);
    cairo_surface_destroy(surface);
}

static void shadow_object(cairo_t *c, int which) {
    if (which == 0) {
        ink_color(c, 0x38bdf8);
        canvas_box(c, 10, 10, 50, 34);
    } else if (which == 1) {
        ink_color(c, ORANGE);
        cairo_set_line_width(c, 6);
        cairo_arc(c, 100, 30, 18, 0, tau);
        cairo_stroke(c);
    } else if (which == 2) {
        canvas_text(c, "Shadow", 10, 80, (CanvasType){.size=20, .align=-1, .bold=true});
    } else tile(c, 100, 62, 40, 30, 1, true);
}

static void shadow_scene(cairo_t *c, int scale) {
    int w = 150 * scale, h = 100 * scale;
    for (int j = 0; j < 4; ++j) {
        double sigma = (j < 2 ? 3 : j == 3 ? 1.5 : 0) * scale;
        cairo_surface_t *mask = cairo_image_surface_create(CAIRO_FORMAT_A8, w, h);
        cairo_surface_set_device_scale(mask, scale, scale);
        cairo_t *m = cairo_create(mask);
        shadow_object(m, j);
        cairo_destroy(m);
        cairo_surface_flush(mask);
        if (sigma) {
            int pitch = cairo_image_surface_get_stride(mask);
            unsigned char *out = cairo_image_surface_get_data(mask);
            unsigned char *tmp = g_malloc(pitch * h);
            int r = ceil(3 * sigma);
            double *weights = g_new(double, 2 * r + 1), total = 0;
            for (int k = -r; k <= r; ++k) total += (weights[k + r] = exp(-.5 * k * k / (sigma * sigma)));
            for (int axis = 0; axis < 2; ++axis) {
                memcpy(tmp, out, pitch * h);
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        double value = 0;
                        for (int k = -r; k <= r; ++k) {
                            int u = axis ? x : x + k, v = axis ? y + k : y;
                            if (u >= 0 && u < w && v >= 0 && v < h) value += tmp[v * pitch + u] * weights[k + r];
                        }
                        out[y * pitch + x] = round(value / total);
                    }
            }
            g_free(weights);
            g_free(tmp);
            cairo_surface_mark_dirty(mask);
        }
        canvas_alpha(c, j < 2 ? INK : CRIMSON, j < 2 ? .6 : 1);
        cairo_mask_surface(c, mask, j < 2 ? 4 : 3, j < 2 ? 5 : -3);
        cairo_surface_destroy(mask);
        ink_color(c, INK);
        shadow_object(c, j);
    }
}

static void canvas_pixels(cairo_t *c, int scale) {
    ink_color(c, 0xe2e8f0);
    canvas_box(c, 0, 0, 150, 100);
    int w = 40 * scale, h = 30 * scale;
    cairo_surface_t *src = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    guint32 *buffer = (guint32 *)cairo_image_surface_get_data(src);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        guint a = x < w / 2 ? 255 : 128;
        guint r = round(x * a / (double)w), g = round(y * a / (double)h);
        buffer[y * w + x] = (a << 24) | (r << 16) | (g << 8) | (160 * a / 255);
    }
    cairo_surface_mark_dirty(src);
    cairo_surface_set_device_scale(src, scale, scale);
    cairo_save(c);
    cairo_set_operator(c, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_surface(c, src, 10, 10);
    canvas_box(c, 10, 10, 40, 30);
    cairo_set_source_surface(c, src, 40, 50);
    canvas_box(c, 50, 55, 30, 18);
    cairo_restore(c);
    cairo_surface_destroy(src);
    // 8-bit sRGB projections of the authored Lab, Oklch and Display P3 samples.
    ink_color(c, 0xbf5700);
    canvas_box(c, 100, 8, 40, 20);
    canvas_alpha(c, 0x40b1b7, .8);
    canvas_box(c, 100, 34, 40, 20);
    ink_color(c, 0x009c42);
    canvas_box(c, 100, 60, 40, 20);
}

static bool canvas_pictures(cairo_t *c, const char *name, int scale) {
    if (!strcmp(name, "image")) {
        tile(c, 4, 4, 40, 30, 1, true);
        tile(c, 50, 4, 60, 45, 1, true);
        cairo_save(c);
        cairo_rectangle(c, 114, 4, 32, 24);
        cairo_clip(c);
        tile(c, 82, -20, 64, 48, 1, true);
        cairo_restore(c);
        tile(c, 4, 52, 80, 45, 1, false);
        cairo_save(c);
        cairo_rectangle(c, 90, 55, 56, 42);
        cairo_clip(c);
        tile(c, 104, 69, 56, 42, .5, true);
        cairo_restore(c);
    } else if (!strcmp(name, "pattern") && tile_image) {
        gdk_cairo_set_source_pixbuf(c, tile_image, 0, 0);
        cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_REPEAT);
        canvas_box(c, 0, 0, 70, 100);
        cairo_save(c);
        cairo_translate(c, 75, 10);
        cairo_scale(c, .5, .5);
        gdk_cairo_set_source_pixbuf(c, tile_image, 0, 0);
        cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_REPEAT);
        canvas_box(c, 0, 0, 150, 30);
        cairo_restore(c);
        gdk_cairo_set_source_pixbuf(c, tile_image, 0, 0);
        canvas_frame(c, 84, 66, 50, 26, 12);
    } else if (!strcmp(name, "conic")) {
        cairo_arc(c, 40, 50, 36, 0, tau);
        conic(c, scale, 40, 50, -G_PI_2, (int[]){RED, 0xf59e0b, GREEN, BLUE, RED}, 4);
        cairo_rectangle(c, 80, 20, 60, 60);
        conic(c, scale, 110, 50, .8, (int[]){INK, 0xe2e8f0, INK}, 2);
    } else if (!strcmp(name, "path2d")) {
        heart(c);
        ink_color(c, 0xe11d48);
        cairo_fill(c);
        ring(c);
        ink_color(c, SKY);
        cairo_fill(c);
        cairo_save(c);
        cairo_translate(c, -10, 55);
        cairo_scale(c, .6, .6);
        heart(c);
        cairo_restore(c);
        ink_color(c, INK);
        cairo_set_line_width(c, 2);
        cairo_stroke(c);
        cairo_save(c);
        ring(c);
        cairo_clip(c);
        canvas_alpha(c, 0xfacc15, .8);
        canvas_box(c, 80, 40, 70, 20);
        cairo_restore(c);
        heart(c);
        ink_color(c, SKY);
        cairo_fill(c);
        ink_color(c, GREEN);
        canvas_box(c, 2, 2, 10, 10);
    } else if (!strcmp(name, "shadow")) shadow_scene(c, scale);
    else if (!strcmp(name, "extent")) {
        cairo_operator_t modes[] = {CAIRO_OPERATOR_IN, CAIRO_OPERATOR_OUT, CAIRO_OPERATOR_DEST_IN,
                                    CAIRO_OPERATOR_DEST_ATOP, CAIRO_OPERATOR_SOURCE};
        for (int j = 0; j < 5; ++j) {
            int x = j * 30 + 1;
            cairo_save(c);
            cairo_rectangle(c, x, 2, 28, 60);
            cairo_clip(c);
            canvas_alpha(c, BLUE, .8);
            canvas_box(c, x, 2, 20, 40);
            cairo_push_group(c);
            canvas_alpha(c, RED, .7);
            cairo_arc(c, x + 17, 34, 11, 0, tau);
            cairo_fill(c);
            cairo_pop_group_to_source(c);
            cairo_set_operator(c, modes[j]);
            cairo_paint(c);
            cairo_restore(c);
        }
        cairo_rectangle(c, 4, 66, 142, 30);
        cairo_clip(c);
        ink_color(c, GREEN);
        canvas_box(c, 0, 60, 150, 40);
        cairo_push_group(c);
        tile(c, 60, 70, 30, 22, .6, true);
        cairo_pop_group_to_source(c);
        cairo_set_operator(c, CAIRO_OPERATOR_SOURCE);
        cairo_paint(c);
    } else if (!strcmp(name, "pixels")) canvas_pixels(c, scale);
    else return false;
    return true;
}

static void hue_color(cairo_t *c, double hue, double saturation, double lightness) {
    double l = lightness, a = saturation * MIN(l, 1-l), rgb[3];
    for (int j = 0; j < 3; ++j) {
        double k = fmod(hue / 30 + (j ? 12 - j * 4 : 0), 12);
        rgb[j] = l - a * CLAMP(MIN(k - 3, 9 - k), -1, 1);
    }
    cairo_set_source_rgb(c, rgb[0], rgb[1], rgb[2]);
}

static void canvas_step(Canvas *canvas, const char *name, bool mounted) {
    cairo_t *c = canvas->cr;
    double step = canvas->step;
    int width = canvas->width, height = canvas->height;
    if (!strcmp(name, "accumulate")) {
        hue_color(c, step * 60, .7, .45);
        cairo_arc(c, 20 + step * 28, 50, 11, 0, tau);
        cairo_fill(c);
    } else if (!strcmp(name, "stack")) {
        if (step == 0) {
            cairo_save(c);
            canvas->saved = true;
            ink_color(c, RED);
            cairo_translate(c, 40, 0);
        }
        canvas_box(c, 10 + step * 12, 20 + step * 18, 30, 14);
        if (step == 1 && canvas->saved) {
            cairo_restore(c);
            canvas->saved = false;
        }
    } else if (!strcmp(name, "reset")) {
        if (step == 0) {
            ink_color(c, GREEN);
            canvas_box(c, 0, 0, width, height);
            cairo_rectangle(c, 0, 0, 75, 100);
            cairo_clip(c);
        }
        if (step == 1) canvas_clear(c, 0, 0, width, height);
        if (step == 2) {
            cairo_reset_clip(c);
            canvas_clear(c, 0, 0, width, height);
            ink_color(c, BLUE);
            canvas_box(c, 20, 20, 110, 60);
        }
        if (step == 3) canvas_clear(c, 0, 0, 60, 60);
    } else if (!strcmp(name, "throws")) {
        ink_color(c, 0xf59e0b);
        canvas_box(c, 10 + step * 20, 10, 18, 18);
        if (canvas->step % 2) {
            ink_color(c, INK);
            canvas_box(c, 10 + step * 20, 40, 18, 18);
            // The negative radius throws after the two valid operations.
            return;
        }
        ink_color(c, CRIMSON);
        canvas_box(c, 10 + step * 20, 70, 18, 18);
    } else if (!strcmp(name, "resize")) {
        if (step == 0) ink_color(c, VIOLET);
        canvas_box(c, 4, 4, width - 8, 14);
        ink_color(c, 0);
        canvas_frame(c, .5, .5, width - 1, height - 1, 1);
    } else if (!strcmp(name, "annotate")) {
        if (mounted) {
            tile(c, 0, 0, 150, 100, 1, true);
            ink_color(c, INK);
            canvas_text(c, "Exact", 10, 28, (CanvasType){.size=18, .bold=true, .align=-1});
        }
        int x = 12 + (canvas->step % 4) * 30;
        hue_color(c, step * 70, .8, .4);
        cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
        segment(c, x, 85, x + 20, 50, 4);
        ink_color(c, canvas->step % 2 ? RED : BLUE);
        canvas_box(c, 0, 92, 150, 8);
    } else if (!strcmp(name, "captureOrder")) {
        ink_color(c, canvas->step % 2 ? 0x0000ff : 0xff0000);
        canvas_box(c, 0, 0, width, height);
    }
}

static bool canvas_node(int i) { return !strcmp(ex_tag(i), "canvas") || !strcmp(ex_tag(i), "image"); }

static void clear_canvas(Canvas *canvas) {
    if (canvas->cr) cairo_destroy(canvas->cr);
    if (canvas->bitmap) cairo_surface_destroy(canvas->bitmap);
    *canvas = (Canvas){0};
}

static void free_canvas(gpointer data) {
    clear_canvas(data);
    g_free(data);
}

static gboolean show_canvas(GtkWidget *w, cairo_t *c, gpointer data) {
    Canvas *canvas = data;
    if (!canvas->bitmap) return FALSE;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    gtk_render_background(gtk_widget_get_style_context(w), c, 0, 0, width, height);
    cairo_scale(c, width / canvas->width, height / canvas->height);
    cairo_set_source_surface(c, canvas->bitmap, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_PAD);
    cairo_paint(c);
    return FALSE;
}

static GtkWidget *canvas_widget(void) {
    GtkWidget *w = gtk_drawing_area_new();
    Canvas *canvas = g_new0(Canvas, 1);
    g_object_set_data_full(G_OBJECT(w), "canvas", canvas, free_canvas);
    g_signal_connect(w, "draw", G_CALLBACK(show_canvas), canvas);
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
    gtk_widget_set_valign(w, GTK_ALIGN_START);
    return w;
}

static void paint_canvas(GtkWidget *w, int i) {
    Canvas *canvas = g_object_get_data(G_OBJECT(w), "canvas");
    if (!ex_visible(i)) {
        clear_canvas(canvas);
        return;
    }
    int width = ex_width(i), height = ex_height(i);
    int scale = CLAMP(gtk_widget_get_scale_factor(w), 1, 8);
    gtk_widget_set_size_request(w, width, height);
    // The pending capture hides the previous preview. GTK caches the old
    // requisition when width changes while hidden.
    if (!gtk_widget_get_visible(w)) gtk_widget_queue_resize(w);
    if (!strcmp(ex_tag(i), "image")) {
        clear_canvas(canvas);
        if (!preview || g_strcmp0(ex_text(i), capture_path)) return;
        canvas->bitmap = gdk_cairo_surface_create_from_pixbuf(preview, scale, NULL);
        canvas->width = gdk_pixbuf_get_width(preview) / scale;
        canvas->height = gdk_pixbuf_get_height(preview) / scale;
        gtk_widget_queue_draw(w);
        return;
    }
    if (*property(i, "bitmap-width")) {
        width = pixels(property(i, "bitmap-width"));
        height = pixels(property(i, "bitmap-height"));
        scale = 1;
    }
    if (width <= 0 || height <= 0 || width > 8192 / scale || height > 8192 / scale) {
        clear_canvas(canvas);
        return;
    }
    bool mounted = !canvas->bitmap || canvas->width != width || canvas->height != height || canvas->scale != scale;
    int step = pixels(property(i, "step"));
    if (mounted) {
        clear_canvas(canvas);
        canvas->width = width;
        canvas->height = height;
        canvas->scale = scale;
        canvas->bitmap = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width * scale, height * scale);
        cairo_surface_set_device_scale(canvas->bitmap, scale, scale);
        canvas->cr = cairo_create(canvas->bitmap);
    } else if (canvas->step == step) return;
    canvas->step = step;
    if (!tile_image && ex_asset_size(i) > 0) {
        GInputStream *stream = g_memory_input_stream_new_from_data(ex_asset_data(i), ex_asset_size(i), NULL);
        tile_image = gdk_pixbuf_new_from_stream(stream, NULL, NULL);
        g_object_unref(stream);
    }
    const char *name = property(i, "surface");
    cairo_t *c = canvas->cr;
    if (*property(i, "step")) canvas_step(canvas, name, mounted);
    else if (!canvas_shapes(c, name) && !canvas_paint(c, name) && !canvas_typography(c, i, name))
        canvas_pictures(c, name, scale);
    gtk_widget_queue_draw(w);
}

// Encode into memory, then decode the actual result for cap-file. App
// paths name a sandboxed preview and never become filesystem paths.
static bool encode_canvas(Canvas *canvas, const char *path) {
    int width = canvas->width * canvas->scale, height = canvas->height * canvas->scale;
    cairo_surface_flush(canvas->bitmap);
    cairo_surface_set_device_scale(canvas->bitmap, 1, 1);
    GdkPixbuf *source = gdk_pixbuf_get_from_surface(canvas->bitmap, 0, 0, width, height);
    cairo_surface_set_device_scale(canvas->bitmap, canvas->scale, canvas->scale);
    if (!source) return false;
    char *bytes = NULL;
    gsize count;
    bool jpeg = g_str_has_suffix(path, ".jpg");
    if (jpeg) {
        GdkPixbuf *opaque = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, width, height);
        gdk_pixbuf_fill(opaque, 0x000000ff);
        gdk_pixbuf_composite(source, opaque, 0, 0, width, height, 0, 0, 1, 1, GDK_INTERP_NEAREST, 255);
        g_object_unref(source);
        source = opaque;
    }
    bool encoded = jpeg ? gdk_pixbuf_save_to_buffer(source, &bytes, &count, "jpeg", NULL, "quality", "92", NULL)
                        : gdk_pixbuf_save_to_buffer(source, &bytes, &count, "png", NULL, NULL);
    g_object_unref(source);
    if (!encoded) return false;
    g_clear_pointer(&capture_bytes, g_bytes_unref);
    capture_bytes = g_bytes_new_take(bytes, count);
    GInputStream *stream = g_memory_input_stream_new_from_bytes(capture_bytes);
    g_clear_object(&preview);
    preview = gdk_pixbuf_new_from_stream(stream, NULL, NULL);
    g_object_unref(stream);
    g_free(capture_path);
    capture_path = g_strdup(path);
    return preview != NULL;
}

static bool capture_canvas(void) {
    int token = ex_capture_token(), i = ex_capture_node();
    if (token <= 0) return false;
    Canvas *canvas = i >= 0 && i < ex_count() && widgets[i] ? g_object_get_data(G_OBJECT(widgets[i]), "canvas") : NULL;
    if (!canvas || !canvas->bitmap || !ex_visible(i) || !encode_canvas(canvas, ex_capture_path()))
        return ex_capture_done(token, 0, 0, 1);
    return ex_capture_done(token, canvas->width * canvas->scale, canvas->height * canvas->scale, canvas->scale);
}

static void stop_canvas(void) {
    g_free(capture_path);
    g_clear_object(&tile_image);
    g_clear_object(&preview);
    g_clear_pointer(&capture_bytes, g_bytes_unref);
    unregister_families();
}
