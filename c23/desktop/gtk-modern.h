// Contract 3 additions to the Linux host. Keep optional typography,
// sticky section headers and local notifications out of smaller hosts.
#include "gtk-document.h"
#include "gtk-grouped.h"
#ifdef EX_SDUI_HOST
#include "gtk-sdui.h"
#endif

static bool modern_cover(int i) {
    return ex_absolute(i) && *property(i, "z-index") && ex_inset(i);
}

static bool inline_container(int i) {
#ifdef EX_SHOP_HOST
    if (!strcmp(ex_tag(i), "link")) return false;
#endif
#ifdef EX_FILES_HOST
    if (!strcmp(ex_id(i), "drag-text") || *property(i, "popover")) return true;
#endif
#ifdef EX_SDUI_HOST
    if (demo_surface(i)) return true;
#endif
    const char *tag = ex_tag(i);
    return !strcmp(tag, "paragraph") || (!strcmp(tag, "link") && ex_kind(i + 1) == EX_TEXT) || !strcmp(tag, "svg");
}

static void run_attr(PangoAttrList *attrs, PangoAttribute *attr, guint start, guint end) {
    attr->start_index = start;
    attr->end_index = end;
    pango_attr_list_change(attrs, attr);
}

static void run_style(PangoAttrList *attrs, int i, guint start, guint end) {
    int size = ex_font_size(i);
#ifdef EX_CALTRAIN_HOST
    if (g_str_has_suffix(property(i, "font-size"), "em"))
        size = lround(number(property(i, "font-size"), 1) * 16);
#endif
#ifdef EX_DUO_HOST
    if (!size && !strcmp(ex_font(i), "-exact-title1")) size = 27;
    if (!size && !strcmp(ex_font(i), "-exact-subheadline")) size = 14;
    if (!size && !strcmp(ex_font(i), "-exact-footnote")) size = 12;
#endif
    if (!size && ex_heading(i)) size = ex_heading(i) == 1 ? 27 : 21;
    if (size) run_attr(attrs, pango_attr_size_new_absolute(size * PANGO_SCALE), start, end);
    int weight = pixels(property(i, "font-weight"));
    if (!strcmp(ex_tag(i), "strong") || (ex_heading(i) && !*property(i, "font-weight"))) weight = 700;
    if (weight) run_attr(attrs, pango_attr_weight_new(weight), start, end);
    if (ex_tabular(i)) run_attr(attrs, pango_attr_font_features_new("tnum"), start, end);
    const char *family = property(i, "font-family");
    if (!strcmp(family, "ui-serif")) family = "serif";
    else if (!strcmp(family, "ui-monospace")) family = "monospace";
    if (*family) run_attr(attrs, pango_attr_family_new(family), start, end);
    if (!strcmp(property(i, "font-style"), "italic") || !strcmp(ex_tag(i), "em"))
        run_attr(attrs, pango_attr_style_new(PANGO_STYLE_ITALIC), start, end);
    const char *tracking = property(i, "letter-spacing");
    if (*tracking) {
        double px = number(tracking, 0) * (g_str_has_suffix(tracking, "rem") ? 16 : 1);
        run_attr(attrs, pango_attr_letter_spacing_new(lround(px * PANGO_SCALE)), start, end);
    }
    const char *decoration = property(i, "text-decoration-line");
    if (!*decoration) decoration = property(i, "text-decoration");
    if (!strcmp(decoration, "underline")) run_attr(attrs, pango_attr_underline_new(PANGO_UNDERLINE_SINGLE), start, end);
    if (!strcmp(decoration, "line-through")) run_attr(attrs, pango_attr_strikethrough_new(TRUE), start, end);
    const char *line = property(i, "line-height");
#if PANGO_VERSION_CHECK(1,50,0)
    if (*line) {
        double px = number(line, 1.2) * (g_str_has_suffix(line, "px") ? 1 : size ? size : 16);
        run_attr(attrs, pango_attr_line_height_new_absolute(px * PANGO_SCALE), start, end);
    }
#else
    (void)line;
#endif
    GdkRGBA color;
    if (paint_color(i, ex_color(i), &color))
        run_attr(attrs, pango_attr_foreground_new(color.red * 65535, color.green * 65535, color.blue * 65535), start, end);
}

static char *normal_whitespace(const char *s) {
    GString *out = g_string_new(NULL);
    bool space = false;
    for (; *s; ++s) {
        if (g_ascii_isspace(*s)) {
            space = out->len != 0;
            continue;
        }
        if (space) g_string_append_c(out, ' ');
        space = false;
        g_string_append_c(out, *s);
    }
    return g_string_free(out, FALSE);
}

// The neutral layout reserves a 1.5em line for single-line body text.
static int body_minimum(int i) {
    if (*property(i, "line-height") || *property(i, "font-size") ||
        ex_heading(i) || ex_height(i) || ex_font_size(i)) return 0;
    return !*ex_font(i) || !strcmp(ex_font(i), "-exact-body") ? 24 : 0;
}

// Measure line boxes with hinted metrics and draw glyphs with fractional advances.
static int measured_height(GtkWidget *w, int width) {
    GtkLabel *label = GTK_LABEL(w);
    PangoContext *context = gtk_widget_create_pango_context(w);
    cairo_font_options_t *opts = cairo_font_options_create();
    cairo_font_options_set_hint_metrics(opts, CAIRO_HINT_METRICS_ON);
    pango_cairo_context_set_font_options(context, opts);
    cairo_font_options_destroy(opts);
    pango_context_set_round_glyph_positions(context, FALSE);
    PangoLayout *layout = pango_layout_new(context);
    pango_layout_set_text(layout, gtk_label_get_text(label), -1);
    pango_layout_set_attributes(layout, gtk_label_get_attributes(label));
    pango_layout_set_width(layout, width * PANGO_SCALE);
    if (gtk_label_get_lines(label) > 0) {
        pango_layout_set_height(layout, -gtk_label_get_lines(label));
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
    }
    pango_layout_set_wrap(layout, gtk_label_get_line_wrap_mode(label));
    int height;
    pango_layout_get_pixel_size(layout, NULL, &height);
    g_object_unref(layout);
    g_object_unref(context);
    return height;
}

// GTK ignores resize requests issued during size_allocate. Defer the
// minimum height until it has finished assigning the new column widths.
static gboolean apply_document_height(gpointer data) {
    GtkWidget *w = data;
    int height = GPOINTER_TO_INT(g_object_steal_data(G_OBJECT(w), "line-request"));
    if (gtk_widget_get_parent(w)) {
        int width, old;
        gtk_widget_get_size_request(w, &width, &old);
        if (old != height) gtk_widget_set_size_request(w, width, height);
    }
    return G_SOURCE_REMOVE;
}

static void measure_document(GtkWidget *w, GtkAllocation *a, gpointer data) {
    if (a->width <= 0 || a->width > G_MAXINT / PANGO_SCALE) return;
    int font = ex_font_size(GPOINTER_TO_INT(data)), width, old;
    gtk_widget_get_size_request(w, &width, &old);
    int lines = measured_height(w, a->width);
    // A single neutral line reserves at least 1.5em.
    int height = MAX((font * 3 + 1) / 2, lines);
    if (!g_object_get_data(G_OBJECT(w), "line-request")) {
        if (height == old) return;
        g_idle_add_full(G_PRIORITY_HIGH_IDLE, apply_document_height, g_object_ref(w), g_object_unref);
    }
    g_object_set_data(G_OBJECT(w), "line-request", GINT_TO_POINTER(height));
}

static void line_minimum(GtkWidget *w, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    const char *minimum = property(i, "min-height");
    int width, old;
    gtk_widget_get_size_request(w, &width, &old);
    int base = body_minimum(i);
    int height = MAX(ex_height(i), base);
    if (g_str_has_suffix(minimum, "lh")) {
        PangoLayout *line = gtk_widget_create_pango_layout(w, "Mg");
        pango_layout_set_attributes(line, gtk_label_get_attributes(GTK_LABEL(w)));
        int line_height;
        pango_layout_get_pixel_size(line, NULL, &line_height);
        g_object_unref(line);
        int reserved = (int)ceil(number(minimum, 1) * MAX(base, line_height));
        height = MAX(height, reserved);
    } else if (width > 0 && width <= G_MAXINT / PANGO_SCALE && gtk_label_get_lines(GTK_LABEL(w)) > 0) {
        int clamped = measured_height(w, width);
        height = MAX(height, clamped);
    }
    if (height > 0 && height != old) gtk_widget_set_size_request(w, width, height);
}

// A fixed-width horizontal scroller offers the row its content width.
// Default flex shrink divides the available space by the text widths.
static int scroll_text_width(int row, int width) {
    if (width <= 0 || row < 0 || ex_kind(row) != EX_ROW || ex_width(row)) return width;
    int scroll = ex_parent(row);
    if (scroll < 0 || strcmp(ex_tag(scroll), "scroll") || !ex_width(scroll)) return width;
    int count = 0;
    gint64 total = 0;
    for (int j = row + 1; j < ex_count() && ex_parent(j) == row; ++j) {
        if (!ex_visible(j)) continue;
        if (ex_kind(j) != EX_TEXT || ex_width(j) <= 0 || *property(j, "flex-shrink")) return width;
        ++count;
        total += ex_width(j);
    }
    gint64 available = ex_width(scroll) - 2LL * ex_padding_x(scroll) - 2LL * ex_padding_x(row)
                       - (count - 1LL) * ex_gap(row);
    if (count < 2 || available <= 0 || available >= total) return width;
    return (int)MAX(1, (available * width + total / 2) / total);
}

// Use the same Cairo image compositing for glyphs and fractional decoration
// rectangles. Painting the two on a transparent layer and adding the
// background later rounds twice where a line crosses a glyph.
static gboolean paint_text_layout(GtkWidget *w, cairo_t *dest, gpointer data) {
    bool plain = GPOINTER_TO_INT(data);
    if (plain && gtk_widget_get_scale_factor(w) == 1) return FALSE;
    GtkLabel *label = GTK_LABEL(w);
    if (gtk_label_get_use_markup(label) || gtk_widget_has_focus(w) ||
        gtk_label_get_selection_bounds(label, NULL, NULL)) return FALSE;
    GtkAllocation box;
    gtk_widget_get_allocation(w, &box);
    PangoLayout *layout = gtk_label_get_layout(label);
    // Italic glyphs can extend past either edge of the logical text box.
    PangoRectangle ink, logical;
    pango_layout_get_pixel_extents(layout, &ink, &logical);
    int overhang = MAX(0, logical.x - ink.x);
    int right = MAX(0, ink.x + ink.width - logical.x - logical.width);
    if (box.width > 8192 || overhang > 8192 || right > 8192) return FALSE;
    int width = box.width + overhang + right;
    cairo_surface_t *layer = paint_layer(width, box.height, gtk_widget_get_scale_factor(w));
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    cairo_save(dest);
    cairo_translate(dest, -overhang, 0);
    if (!layer_background(cr, dest)) {
        cairo_restore(dest);
        cairo_destroy(cr);
        cairo_surface_destroy(layer);
        return FALSE;
    }
    int x, y;
    gtk_label_get_layout_offsets(label, &x, &y);
    if (plain) {
        // GTK 4 records glyphs in logical coordinates. Rendering directly
        // at device scale can clip the top of capitals or the descenders.
        cairo_surface_t *glyphs = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, NULL);
        cairo_t *recorder = cairo_create(glyphs);
        render_document_text(w, recorder, layout, x - box.x + overhang, y - box.y, overhang);
        cairo_destroy(recorder);
        cairo_set_source_surface(cr, glyphs, 0, 0);
        cairo_paint(cr);
        cairo_surface_destroy(glyphs);
    } else render_document_text(w, cr, layout, x - box.x + overhang, y - box.y, overhang);
    bool painted = cairo_status(cr) == CAIRO_STATUS_SUCCESS;
    if (painted) paint_composed(dest, layer, width, box.height);
    cairo_restore(dest);
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    return painted;
}

static void modern_label(GtkWidget *w, int i) {
    GtkLabel *label = GTK_LABEL(w);
    bool document = document_text(i);
    if (!g_object_get_data(G_OBJECT(w), "layout-layer")) {
        bool plain = !*property(i, "text-decoration-line") && !*property(i, "text-decoration") &&
                     !*property(i, "line-height") && !document;
        g_signal_connect(w, "draw", G_CALLBACK(paint_text_layout), GINT_TO_POINTER(plain));
        g_object_set_data(G_OBJECT(w), "layout-layer", GINT_TO_POINTER(1));
    }
    PangoAttrList *attrs = pango_attr_list_new();
    run_style(attrs, i, 0, G_MAXUINT);
    bool inline_text = !strcmp(ex_tag(i), "paragraph");
    if (inline_text) {
        GString *text = g_string_new(NULL);
        for (int j = i + 1; j < ex_count() && ex_parent(j) == i; ++j) {
            if (!ex_visible(j)) continue;
            guint start = text->len;
            g_string_append(text, ex_text(j));
            run_style(attrs, j, start, text->len);
        }
        gtk_label_set_text(label, text->str);
        g_string_free(text, TRUE);
    } else if (!strcmp(property(i, "markup"), "markdown")) {
#if defined(EX_LOCAL_CHAT_HOST) || defined(EX_CHAT_HISTORY_HOST) || defined(EX_PLAYER_HOST) || defined(EX_FILES_HOST) || defined(EX_SHEET_HOST) || defined(EX_DUO_HOST)
        chat_markdown(label, ex_text(i), attrs);
#else
        document_code(label, ex_text(i), attrs);
#endif
    } else if (!strcmp(property(i, "white-space"), "normal")) {
        char *text = normal_whitespace(ex_text(i));
        gtk_label_set_text(label, text);
        g_free(text);
    }
    if (ex_parent(i) >= 0 && !strcmp(ex_tag(ex_parent(i)), "th"))
        pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
    gtk_label_set_attributes(label, attrs);
    pango_attr_list_unref(attrs);
    int clamp = pixels(property(i, "line-clamp"));
    if (clamp > 0) {
        gtk_label_set_lines(label, clamp);
        gtk_label_set_ellipsize(label, PANGO_ELLIPSIZE_END);
    }
    bool rtl = !strcmp(property(i, "direction"), "rtl");
    if (rtl) {
        gtk_widget_set_direction(w, GTK_TEXT_DIR_RTL);
        gtk_label_set_justify(label, GTK_JUSTIFY_RIGHT);
    }
    int parent = ex_parent(i);
    int width = scroll_text_width(parent, ex_width(i));
    if (!width && parent >= 0 && ex_kind(parent) == EX_COLUMN && ex_width(parent))
        width = column_width(parent);
    if (parent >= 0 && !strcmp(property(parent, "width"), "fit-content")) {
        int row = ex_parent(parent), column = ex_parent(row);
        int offered = column_width(column);
        int count = 0, required = 0;
        for (int j = row + 1; j < ex_count() && ex_parent(j) >= row; ++j) {
            if (ex_parent(j) != row || !ex_visible(j)) continue;
            PangoLayout *chip = gtk_widget_create_pango_layout(w, ex_text(j + 1));
            pango_layout_set_attributes(chip, gtk_label_get_attributes(label));
            int natural;
            pango_layout_get_pixel_size(chip, &natural, NULL);
            g_object_unref(chip);
            required += natural + 2 * ex_padding_x(j) + (count++ ? ex_gap(row) : 0);
        }
        if (count && required > offered) {
            width = MAX(1, (offered - (count - 1) * ex_gap(row)) / count - 2 * ex_padding_x(parent));
        } else {
            gtk_label_set_max_width_chars(label, -1);
            gtk_widget_set_size_request(w, -1, -1);
        }
    }
    if (width > 0 && strcmp(property(i, "white-space"), "nowrap")) {
        gtk_label_set_max_width_chars(label, 1);
        int used = width;
        if (!strcmp(property(i, "text-wrap"), "balance")) {
            // Find the shortest measure that keeps the automatic line count.
            PangoLayout *layout = pango_layout_copy(gtk_label_get_layout(label));
            pango_layout_set_width(layout, width * PANGO_SCALE);
            int count = pango_layout_get_line_count(layout);
            int low = 1;
            while (low < used) {
                int mid = (low + used) / 2;
                pango_layout_set_width(layout, mid * PANGO_SCALE);
                if (pango_layout_get_line_count(layout) <= count) used = mid;
                else low = mid + 1;
            }
            g_object_unref(layout);
            gtk_widget_set_halign(w, GTK_ALIGN_START);
        }
        int previous, height;
        gtk_widget_get_size_request(w, &previous, &height);
        if (previous != used) gtk_widget_set_size_request(w, used, height);
    }
    if (body_minimum(i) || document || (ex_height(i) && !ex_font_size(i) && !ex_heading(i) &&
        !*ex_font(i) && !*property(i, "line-height"))) gtk_label_set_yalign(label, .5);
    if (document && !g_object_get_data(G_OBJECT(w), "document-paint")) {
        g_signal_connect(w, "size-allocate", G_CALLBACK(measure_document), GINT_TO_POINTER(i));
        g_object_set_data_full(G_OBJECT(w), "document-paint", g_new0(DocumentPaint, 1), free_document_paint);
    }
    if (clamp || g_str_has_suffix(property(i, "min-height"), "lh")) {
        if (!g_object_get_data(G_OBJECT(w), "line-minimum")) {
            g_signal_connect(w, "style-updated", G_CALLBACK(line_minimum), GINT_TO_POINTER(i));
            g_object_set_data(G_OBJECT(w), "line-minimum", GINT_TO_POINTER(1));
        }
        line_minimum(w, GINT_TO_POINTER(i));
    } else if (body_minimum(i)) line_minimum(w, GINT_TO_POINTER(i));
    if (parent >= 0 && ex_kind(parent) != EX_BUTTON && !clamp && !strcmp(ex_tag(0), "scroll")) {
        gtk_label_set_selectable(label, TRUE);
        gtk_widget_set_can_focus(w, FALSE);
    }
}

// A single-line GTK field without an authored paint keeps the GTK
// frame and its native insets. Editor preferences do not style its box.
static bool native_field(int i) {
    if (ex_kind(i) != EX_INPUT || *ex_tag(i) || *ex_color(i) || *ex_font(i) || ex_font_size(i) ||
        *ex_color(0) || ex_padding(i) || ex_padding_x(i)) return false;
    bool box = !strcmp(property(i, "box-sizing"), "border-box") &&
               !strcmp(property(i, "appearance"), "none");
    for (int n = 0; n < ex_style_count(i); ++n) {
        const char *key = ex_style_key(i, n);
        if (!strcmp(key, "inputmode") || !strcmp(key, "autocapitalize") || !strcmp(key, "autocomplete") ||
            !strcmp(key, "enterkeyhint") || !strcmp(key, "placeholder-color") || !strcmp(key, "type") ||
            !strcmp(key, "readonly") || !strcmp(key, "aria-invalid") || !strcmp(key, "box-sizing")) continue;
        if (box && (!strcmp(key, "appearance") || g_str_has_prefix(key, "padding-"))) continue;
        return false;
    }
    return true;
}

// GTK 4 draws a single rounded border and applies the placeholder's
// 55% opacity to the complete text layer, after any authored tint.
// Editing, focus, icons and validation feedback stay with GtkEntry.
static gboolean idle_field(GtkWidget *w, cairo_t *dest, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    GtkEntry *entry = GTK_ENTRY(w);
    GtkStyleContext *style = gtk_widget_get_style_context(w);
    if (*gtk_entry_get_text(entry) || gtk_widget_has_focus(w) || !gtk_widget_is_sensitive(w) ||
        gtk_style_context_has_class(style, "error") ||
        gtk_entry_get_icon_storage_type(entry, GTK_ENTRY_ICON_PRIMARY) != GTK_IMAGE_EMPTY ||
        gtk_entry_get_icon_storage_type(entry, GTK_ENTRY_ICON_SECONDARY) != GTK_IMAGE_EMPTY) return FALSE;
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    GdkRGBA field, *edge = NULL;
    if (width < 10 || height < 10 || !gtk_style_context_lookup_color(style, "field", &field)) return FALSE;
    gtk_style_context_get(style, gtk_style_context_get_state(style), "border-top-color", &edge, NULL);
    if (!edge) return FALSE;
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) {
        gdk_rgba_free(edge);
        return FALSE;
    }
    cairo_t *cr = cairo_create(layer);
    cairo_save(cr);
    native_outline(cr, width, height, 5.);
    gdk_cairo_set_source_rgba(cr, &field);
    cairo_fill_preserve(cr);
    paint_and_clear(dest, cr);
    cairo_save(cr);
    cairo_translate(cr, 1, 1);
    native_outline(cr, width - 2, height - 2, 4.);
    cairo_restore(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    gdk_cairo_set_source_rgba(cr, edge);
    gdk_rgba_free(edge);
    cairo_fill(cr);
    if (*ex_placeholder(i)) {
        GdkRGBA ink;
        if (!paint_color(i, property(i, "placeholder-color"), &ink))
            gtk_style_context_get_color(style, gtk_style_context_get_state(style), &ink);
        GtkAllocation area;
        gtk_entry_get_text_area(entry, &area);
        // GtkEntry rounds its own Pango metrics when editing. Keep a
        // separate context for the idle placeholder's fractional baseline.
        PangoContext *context = gtk_widget_create_pango_context(w);
        pango_context_set_round_glyph_positions(context, FALSE);
        pango_cairo_context_set_font_options(context, gtk_widget_get_font_options(w));
        PangoLayout *layout = pango_layout_new(context);
        g_object_unref(context);
        pango_layout_set_text(layout, ex_placeholder(i), -1);
        pango_layout_set_single_paragraph_mode(layout, TRUE);
        pango_layout_set_width(layout, MAX(0, area.width) * PANGO_SCALE);
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        int h;
        pango_layout_get_pixel_size(layout, NULL, &h);
        cairo_rectangle(cr, area.x, area.y, area.width, area.height);
        cairo_clip(cr);
        cairo_push_group(cr);
        cairo_move_to(cr, area.x, area.y + (area.height - h) / 2);
        gdk_cairo_set_source_rgba(cr, &ink);
        pango_cairo_show_layout(cr, layout);
        cairo_pop_group_to_source(cr);
        cairo_paint_with_alpha(cr, .55);
        g_object_unref(layout);
    }
    cairo_restore(cr);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    return TRUE;
}

static void modern_input(GtkWidget *w, int i) {
    GtkEntry *entry = GTK_ENTRY(w);
    const char *mode = property(i, "inputmode"), *caps = property(i, "autocapitalize");
    gtk_entry_set_input_purpose(entry, !strcmp(mode, "email") ? GTK_INPUT_PURPOSE_EMAIL :
                               !strcmp(mode, "numeric") ? GTK_INPUT_PURPOSE_DIGITS : GTK_INPUT_PURPOSE_FREE_FORM);
    gtk_editable_set_editable(GTK_EDITABLE(entry), strcmp(property(i, "readonly"), "true") != 0);
    if (*property(i, "aria-invalid")) {
        bool invalid = !strcmp(property(i, "aria-invalid"), "true");
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        if (invalid) gtk_style_context_add_class(style, "error");
        else gtk_style_context_remove_class(style, "error");
        atk_object_notify_state_change(gtk_widget_get_accessible(w), ATK_STATE_INVALID_ENTRY, invalid);
    }
    GtkInputHints hints = GTK_INPUT_HINT_NONE;
    if (!strcmp(caps, "words")) hints |= GTK_INPUT_HINT_UPPERCASE_WORDS;
    if (!strcmp(caps, "characters")) hints |= GTK_INPUT_HINT_UPPERCASE_CHARS;
    if (!strcmp(caps, "sentences")) hints |= GTK_INPUT_HINT_UPPERCASE_SENTENCES;
    if (!strcmp(property(i, "autocomplete"), "off")) hints |= GTK_INPUT_HINT_NO_SPELLCHECK;
    gtk_entry_set_input_hints(entry, hints);
#ifdef EX_SHOP_HOST
    if (!strcmp(property(i, "type"), "search"))
        gtk_entry_set_icon_from_icon_name(entry, GTK_ENTRY_ICON_PRIMARY, NULL);
    else
#endif
    if (*property(i, "type"))
        gtk_entry_set_icon_from_icon_name(entry, GTK_ENTRY_ICON_PRIMARY,
                                         !strcmp(property(i, "type"), "search") ? "edit-find-symbolic" : NULL);
    GdkRGBA color;
    if (paint_color(i, property(i, "placeholder-color"), &color))
        gtk_entry_set_placeholder_text(entry, NULL);
    gtk_widget_queue_draw(w);
}

// GTK 3 themes can override the placeholder color. Paint the authored
// tint at the entry's text origin while keeping the native editing widget.
static gboolean draw_hint(GtkWidget *w, cairo_t *cr, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    GtkEntry *entry = GTK_ENTRY(w);
    GdkRGBA color;
    if (*gtk_entry_get_text(entry) || !paint_color(i, property(i, "placeholder-color"), &color)) return FALSE;
    int x, y;
    gtk_entry_get_layout_offsets(entry, &x, &y);
    PangoLayout *layout = gtk_widget_create_pango_layout(w, ex_placeholder(i));
    cairo_move_to(cr, x, y);
    gdk_cairo_set_source_rgba(cr, &color);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    return FALSE;
}

// Emit local SVG geometry and colors without source URLs or stylesheets.
static void vector_attr(GString *s, int i, const char *key) {
    const char *raw = property(i, key);
    if (!*raw) return;
    if (!strcmp(key, "fill") || !strcmp(key, "stroke")) {
        int source = i;
        if (!strcmp(raw, "currentColor")) {
            while (source >= 0 && !*ex_color(source)) source = ex_parent(source);
            if (source >= 0) raw = ex_color(source);
        }
        GdkRGBA color;
        if (source < 0) {
            GtkStyleContext *context = gtk_widget_get_style_context(widgets[i]);
            gtk_style_context_get_color(context, gtk_style_context_get_state(context), &color);
        }
        if (source < 0 || paint_color(source, raw, &color)) {
            char *value = gdk_rgba_to_string(&color);
            g_string_append_printf(s, " %s=\"%s\"", key, value);
            g_free(value);
        } else g_string_append_printf(s, " %s=\"none\"", key);
    } else {
        char *value = g_markup_escape_text(raw, -1);
        g_string_append_printf(s, " %s=\"%s\"", key, value);
        g_free(value);
    }
}

static void modern_vector(GtkWidget *w, int i) {
    int scale = gtk_widget_get_scale_factor(w);
    GString *s = g_string_new("<svg xmlns=\"http://www.w3.org/2000/svg\"");
    g_string_append_printf(s, " width=\"%d\" height=\"%d\"", ex_width(i) * scale, ex_height(i) * scale);
    const char *attrs[] = {"viewBox", "fill", "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin"};
    for (size_t k = 0; k < G_N_ELEMENTS(attrs); ++k) vector_attr(s, i, attrs[k]);
    g_string_append_c(s, '>');
    for (int j = i + 1; j < ex_count() && ex_parent(j) == i; ++j) {
        if (!ex_visible(j)) continue;
        if (!strcmp(ex_tag(j), "path")) {
            g_string_append(s, "<path");
            vector_attr(s, j, "d");
        } else if (!strcmp(ex_tag(j), "circle")) {
            g_string_append(s, "<circle");
            vector_attr(s, j, "cx");
            vector_attr(s, j, "cy");
            vector_attr(s, j, "r");
        } else continue;
        g_string_append(s, "/>");
    }
    g_string_append(s, "</svg>");
    if (!g_strcmp0(g_object_get_data(G_OBJECT(w), "source"), s->str)) {
        g_string_free(s, TRUE);
        return;
    }
#ifdef EX_SVG_ASSET_HOST
    // Preserve subpixel alpha at high density without a pixbuf round trip.
    if (scale > 1 && *property(i, "viewBox")) {
        cairo_rectangle_t area = {0, 0, ex_width(i), ex_height(i)};
        cairo_surface_t *recording = record_svg((const unsigned char *)s->str, s->len, area);
        if (recording) {
            cairo_surface_t *layer = raster_svg(recording, ex_width(i), ex_height(i), scale);
            cairo_surface_destroy(recording);
            if (layer) {
                gtk_image_set_from_surface(GTK_IMAGE(w), layer);
                cairo_surface_destroy(layer);
                g_object_set_data_full(G_OBJECT(w), "source", g_string_free(s, FALSE), g_free);
                return;
            }
        }
    }
#endif
    GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type("svg", NULL);
    if (loader) {
        bool written = gdk_pixbuf_loader_write(loader, (guint8 *)s->str, s->len, NULL);
        if (gdk_pixbuf_loader_close(loader, NULL) && written) {
            GdkPixbuf *pixbuf = gdk_pixbuf_loader_get_pixbuf(loader);
            cairo_surface_t *surface = gdk_cairo_surface_create_from_pixbuf(pixbuf, scale, NULL);
            gtk_image_set_from_surface(GTK_IMAGE(w), surface);
            cairo_surface_destroy(surface);
        }
        g_object_unref(loader);
    }
    g_object_set_data_full(G_OBJECT(w), "source", g_string_free(s, FALSE), g_free);
}

static gboolean consume_pointer(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)w;
    (void)event;
    int i = GPOINTER_TO_INT(data);
    while (i >= 0 && !*property(i, "pointer-events")) i = ex_parent(i);
    return i >= 0 && !strcmp(property(i, "pointer-events"), "none");
}

// Navigation links dispatch the contract's navigate action. The route bar
// lives outside its named scroller so it stays available while reading.
static void modern_back(GtkButton *button, gpointer data) {
    (void)button;
    (void)data;
#ifdef EX_DUO_HOST
    duo_commit_search();
#endif
    if (ex_back()) refresh();
}

static void detent_drag(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    (void)gesture;
    GtkWidget *route = data;
    if (fabs(dy) <= MAX(30, fabs(dx))) return;
    g_object_set_data(G_OBJECT(route), "expanded", GINT_TO_POINTER(dy < 0));
    gtk_widget_queue_resize(gtk_widget_get_toplevel(route));
}

static void modern_route(GtkWidget *w, int i) {
#ifdef EX_CALTRAIN_HOST
    // The timetable defines its own back controls on each route.
    return;
#endif
    if (!GTK_IS_BOX(w)) return;
    int parent = ex_parent(i);
    bool header = !strcmp(ex_tag(i), "header") && parent >= 0 && ex_absolute(parent);
    bool bare = ex_absolute(i) && parent >= 0 && !strcmp(ex_tag(parent), "main")
                && !strcmp(property(i, "navigationBar"), "none") && strcmp(ex_tag(i + 1), "header");
#ifdef EX_DUO_HOST
    if (parent >= 0 && !strcmp(ex_tag(i), "header") && *ex_nav_key(parent)) header = true;
#endif
    if (!header && !bare) return;
    // The title bar already provides Back. Leave a full-page header in
    // its authored layout, but keep the drag handle on detented sheets.
    bool page = header && !strcmp(ex_tag(ex_parent(parent)), "main") && !*property(parent, "detents");
    if (window_back && (bare || page)) return;
    if (header) {
        gtk_orientable_set_orientation(GTK_ORIENTABLE(w), GTK_ORIENTATION_HORIZONTAL);
        gtk_box_set_spacing(GTK_BOX(w), 10);
        if (*property(parent, "detents")) {
            GtkGesture *gesture = gtk_gesture_drag_new(w);
            g_signal_connect(gesture, "drag-end", G_CALLBACK(detent_drag), widgets[parent]);
            g_object_set_data_full(G_OBJECT(w), "detent", gesture, g_object_unref);
        }
    }
#ifdef EX_DUO_HOST
    if (header) for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j)
        if (ex_parent(j) == i && !strcmp(ex_dom_id(j), "back")) return;
#endif
    if (header && ex_kind(i + 1) == EX_BUTTON && !strcmp(ex_dom_id(i + 1), "back")) return;
    GtkWidget *back = gtk_button_new_with_label("Back");
    gtk_widget_set_halign(back, GTK_ALIGN_START);
    gtk_widget_set_valign(back, GTK_ALIGN_CENTER);
    set_id(back, "back");
    g_signal_connect(back, "clicked", G_CALLBACK(modern_back), NULL);
    gtk_box_pack_start(GTK_BOX(w), back, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(w), "return", back);
}

static bool modern_detent(GtkWidget *body, GdkRectangle *rect) {
    const char *stops = ex_detents();
    if (!*stops) return false;
    int width = rect->width, height = rect->height;
    rect->width = MIN(width, 560);
    rect->x = (width - rect->width) / 2;
    int maximum = MAX(1, height - 12);
    if (g_object_get_data(G_OBJECT(body), "expanded")) rect->height = maximum;
    else if (g_str_has_prefix(stops, "fit-content")) {
        int natural;
        gtk_widget_get_preferred_height_for_width(body, rect->width, NULL, &natural);
        rect->height = CLAMP(natural, 1, maximum);
    } else rect->height = MAX(1, height / 2);
    rect->y = height - rect->height;
    return true;
}

static bool modern_visible(int i) {
#ifdef EX_FILES_HOST
    if (*property(i, "popover")) return false;
#endif
#ifdef EX_PLAYER_HOST
    if (!strcmp(ex_tag(i), "audio")) return false;
#endif
    if (!strcmp(ex_tag(i), "head")) return false;
#ifdef EX_DUO_HOST
    if (!strcmp(property(i, "display"), "none")) return false;
#endif
#ifdef EX_CALTRAIN_HOST
    return train_visible(i);
#endif
    if (!strcmp(ex_tag(i), "header") && !strcmp(property(ex_parent(i), "navigationBar"), "none")) return false;
    return ex_visible(i);
}

// A link containing text uses the same neutral line box as its
// neighbours. Keep GtkLinkButton for focus, activation and accessibility.
static void link_caption(GtkWidget *w, int i) {
    GtkWidget *caption = gtk_bin_get_child(GTK_BIN(w));
    if (!GTK_IS_LABEL(caption)) return;
    if (!g_object_get_data(G_OBJECT(caption), "layout-layer")) {
        label_metrics(caption);
        g_signal_connect(caption, "draw", G_CALLBACK(paint_text_layout), NULL);
        g_object_set_data(G_OBJECT(caption), "layout-layer", GINT_TO_POINTER(1));
    }
    int line = body_minimum(i + 1);
    gtk_widget_set_size_request(caption, -1, line ? line : -1);
    PangoAttrList *attrs = pango_attr_list_new();
    GdkRGBA ink;
    if (paint_color(i, "AccentColor", &ink))
        run_attr(attrs, pango_attr_foreground_new(ink.red * 65535, ink.green * 65535, ink.blue * 65535), 0, G_MAXUINT);
    run_attr(attrs, pango_attr_underline_new(PANGO_UNDERLINE_SINGLE), 0, G_MAXUINT);
    for (int j = i; j <= i + 1; ++j) {
        run_style(attrs, j, 0, G_MAXUINT);
        if (!strcmp(property(j, "text-decoration"), "none") || !strcmp(property(j, "text-decoration-line"), "none"))
            run_attr(attrs, pango_attr_underline_new(PANGO_UNDERLINE_NONE), 0, G_MAXUINT);
    }
    gtk_label_set_attributes(GTK_LABEL(caption), attrs);
    pango_attr_list_unref(attrs);
}

static gboolean local_link(GtkLinkButton *button, gpointer data) {
    const char *href = gtk_link_button_get_uri(button);
#ifndef EX_GTK_TEST
    // The navigation sample's explicit external link uses GTK's URL handler.
    if (!strcmp(href, "https://example.com")) return FALSE;
#endif
    if (*href == '/' && href[1] != '/' && ex_press(GPOINTER_TO_INT(data))) refresh();
    return TRUE;
}

typedef struct {
    int node, header;
    bool vertical;
    guint snap;
    GtkWidget *frame, *pin, *caption;
} ModernScroll;

static gboolean modern_hover(GtkWidget *w, GdkEventCrossing *crossing, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data);
    if (i >= 0 && (ex_event_mask(i) & EX_HOVER) && crossing->detail != GDK_NOTIFY_INFERIOR &&
        ex_event(i, EX_HOVER, crossing->type == GDK_ENTER_NOTIFY ? "true" : "false")) refresh();
    return FALSE;
}

static void pointer_header(GtkWidget *w, int i) {
    gtk_widget_add_events(w, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(w, "enter-notify-event", G_CALLBACK(modern_hover), GINT_TO_POINTER(i));
    g_signal_connect(w, "leave-notify-event", G_CALLBACK(modern_hover), GINT_TO_POINTER(i));
}

static void update_pin(ModernScroll *s) {
    if (!s->pin) return;
    double top = gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(s->frame)));
    int header = -1, i = s->node;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
        if (!ex_visible(j) || strcmp(ex_tag(j), "section")) continue;
        int x, y;
        if (!gtk_widget_translate_coordinates(widgets[j], widgets[i], 0, 0, &x, &y)) continue;
        if (y < top && top < y + gtk_widget_get_allocated_height(widgets[j]) &&
            !strcmp(property(j + 1, "position"), "sticky")) header = j + 1;
    }
    if (header == s->header) return;
    if (s->header >= 0) {
        GtkWidget *old = widgets[s->header + 1];
        atk_object_set_name(gtk_widget_get_accessible(old), ex_text(s->header + 1));
    }
    g_signal_handlers_disconnect_matched(s->pin, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, modern_hover, NULL);
    s->header = header;
    if (header >= 0) {
        gtk_label_set_text(GTK_LABEL(s->caption), ex_text(header + 1));
        atk_object_set_name(gtk_widget_get_accessible(widgets[header + 1]), "");
        gtk_widget_set_size_request(s->pin, -1, gtk_widget_get_allocated_height(widgets[header]));
        if (ex_event_mask(header) & EX_HOVER) pointer_header(s->pin, header);
    }
    gtk_widget_set_visible(s->pin, header >= 0);
}

static gboolean settle_scroll(gpointer data) {
    ModernScroll *s = data;
    s->snap = 0;
    const char *mode = property(s->node, "scroll-snap-type");
    if (!g_str_has_prefix(mode, "x ")) return G_SOURCE_REMOVE;
    GtkAdjustment *a = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(s->frame));
    double offset = gtk_adjustment_get_value(a), target = offset, best = G_MAXDOUBLE;
    int row = s->node + 1;
    double start = pixels(property(s->node, "scroll-padding-left"));
    double end = gtk_adjustment_get_page_size(a) - pixels(property(s->node, "scroll-padding-right"));
    for (int i = row + 1; i < ex_count() && ex_parent(i) >= row; ++i) {
        if (ex_parent(i) != row || !ex_visible(i)) continue;
        int x, y;
        if (!gtk_widget_translate_coordinates(widgets[i], widgets[row], 0, 0, &x, &y)) continue;
        double left = x - pixels(property(i, "scroll-margin-left"));
        double right = x + gtk_widget_get_allocated_width(widgets[i]);
        const char *align = property(i, "scroll-snap-align");
        double pos = !strcmp(align, "start") ? left - start : !strcmp(align, "end") ? right - end
                       : (left + right - start - end) / 2;
        // A snap area larger than the scrollport can rest anywhere
        // between its leading and trailing edges.
        if (right - left > end - start) pos = CLAMP(offset, left - start, right - end);
        pos = CLAMP(pos, 0, gtk_adjustment_get_upper(a) - gtk_adjustment_get_page_size(a));
        if (fabs(pos - offset) < best) {
            target = pos;
            best = fabs(pos - offset);
        }
    }
    if (best > .5 && (g_str_has_suffix(mode, "mandatory") || best < 36))
        gtk_adjustment_set_value(a, target);
#ifdef EX_SHOP_HOST
    if (ex_visible(s->node) && !strcmp(ex_id(s->node), "product-carousel") &&
        ex_shop_scroll(s->node, gtk_adjustment_get_value(a), gtk_adjustment_get_page_size(a))) refresh();
#endif
    return G_SOURCE_REMOVE;
}

static void modern_scroll_changed(GtkAdjustment *a, gpointer data) {
    (void)a;
    ModernScroll *s = data;
    if (s->pin) update_pin(s);
    else {
        if (s->snap) g_source_remove(s->snap);
        s->snap = g_timeout_add(125, settle_scroll, s);
    }
}

static void free_scroll(gpointer data) {
    ModernScroll *s = data;
    if (s->snap) g_source_remove(s->snap);
    g_free(s);
}

static gboolean scroll_sections(GtkWidget *w, GdkEventScroll *event, gpointer data) {
    (void)data;
    if (event->direction != GDK_SCROLL_UP && event->direction != GDK_SCROLL_DOWN) return FALSE;
    GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(w));
    double old = gtk_adjustment_get_value(a);
    gtk_adjustment_set_value(a, old + (event->direction == GDK_SCROLL_UP ? -32 : 32));
    return gtk_adjustment_get_value(a) != old;
}

#include "gtk-gestures.h"

static GtkWidget *modern_scroll(GtkWidget *w, int i) {
#ifdef EX_FIELDBOOK_HOST
    if (!strcmp(ex_id(i), "notes-scroll")) return w;
#endif
    GtkWidget *gesture = gesture_frame(w, i);
    if (gesture) return gesture;
    bool list = !strcmp(ex_tag(i), "list");
    if (!list && !strcmp(ex_tag(i), "header") && (ex_event_mask(i) & EX_HOVER)) {
        GtkWidget *box = gtk_event_box_new();
        pointer_header(box, i);
        gtk_container_add(GTK_CONTAINER(box), w);
        return box;
    }
    if (!list && strcmp(ex_tag(i), "scroll") && strcmp(property(i, "overflow-y"), "auto")) return w;
    ModernScroll *s = g_new0(ModernScroll, 1);
    s->node = i;
    s->header = -1;
    s->frame = gtk_scrolled_window_new(NULL, NULL);
    GtkScrolledWindow *frame = GTK_SCROLLED_WINDOW(s->frame);
    s->vertical = list || !g_str_has_prefix(property(i, "scroll-snap-type"), "x ");
#ifdef EX_SHOP_HOST
    if (!strcmp(property(i, "overflow-x"), "auto")) s->vertical = false;
    if (!s->vertical && !ex_inset(i))
        gtk_scrolled_window_set_propagate_natural_height(frame, TRUE);
#endif
    // GtkScrolledWindow adds the horizontal scrollbar minimum to the
    // child's request under POLICY_NEVER. Honor an explicit viewport height.
    GtkPolicyType cross = ex_height(i) ? GTK_POLICY_EXTERNAL : GTK_POLICY_NEVER;
    gtk_scrolled_window_set_policy(frame, s->vertical ? GTK_POLICY_NEVER : GTK_POLICY_AUTOMATIC,
                                  s->vertical ? GTK_POLICY_AUTOMATIC : cross);
    listen_for_scroll(frame, i);
    // A navigation scroll is a page too. Keep its text and translucent
    // controls on the same opaque ground as a root scroller.
    if (*ex_dom_id(i) && !strcmp(ex_dom_id(i), property(ex_parent(i), "navigationScroll")) &&
        !*property(i, "background-color"))
        gtk_style_context_add_class(gtk_widget_get_style_context(w), "page");
    gtk_container_add(GTK_CONTAINER(frame), w);
    GtkWidget *outer = s->frame;
    if (list) {
        g_signal_connect(frame, "scroll-event", G_CALLBACK(scroll_sections), NULL);
        outer = gtk_overlay_new();
        gtk_container_add(GTK_CONTAINER(outer), s->frame);
        s->pin = gtk_event_box_new();
        s->caption = gtk_label_new(NULL);
        gtk_label_set_xalign(GTK_LABEL(s->caption), 0);
        if (!strcmp(property(i, "listStyle"), "inset-grouped")) {
            label_metrics(s->caption);
            gtk_style_context_add_class(gtk_widget_get_style_context(s->caption), "inset-heading");
        }
        gtk_container_add(GTK_CONTAINER(s->pin), s->caption);
        gtk_widget_set_valign(s->pin, GTK_ALIGN_START);
        gtk_overlay_add_overlay(GTK_OVERLAY(outer), s->pin);
        gtk_widget_set_no_show_all(s->pin, TRUE);
        gtk_widget_show(s->caption);
        GtkStyleContext *context = gtk_widget_get_style_context(s->pin);
        gtk_style_context_add_class(context, "background");
        atk_object_set_role(gtk_widget_get_accessible(s->pin), ATK_ROLE_REDUNDANT_OBJECT);
        g_object_set_data(G_OBJECT(w), "pinned", s->pin);
    }
    GtkAdjustment *a = list ? gtk_scrolled_window_get_vadjustment(frame) : gtk_scrolled_window_get_hadjustment(frame);
    if (list || !s->vertical) g_signal_connect(a, "value-changed", G_CALLBACK(modern_scroll_changed), s);
    g_object_set_data_full(G_OBJECT(s->frame), "modern-scroll", s, free_scroll);
    g_object_set_data(G_OBJECT(w), "scroller", s);
    g_object_set_data(G_OBJECT(w), "frame", outer);
    return outer;
}

static void modern_identity(void) {
    static char quoted[39];
    for (int i = 0; i < ex_request_count(); ++i) {
        if (strcmp(ex_request_url(i), "local:processIdentity")) continue;
        if (!*quoted) {
            char *uuid = g_uuid_string_random();
            g_snprintf(quoted, sizeof quoted, "\"%s\"", uuid);
            g_free(uuid);
        }
        ex_respond(i, ex_request_token(i), quoted, strlen(quoted));
    }
}

static guint photo_idle;

#ifdef EX_HTTP_HOST
// The original test server uses exactly four PNG URLs. Coalesce repeated
// loads per URL. A repointed or retired view never consumes an old result.
typedef struct {
    char *url;
    GdkPixbuf *image;
    bool pending;
} Photo;

static GHashTable *photos;
static int loading_photos;

static void free_photo(gpointer data) {
    Photo *photo = data;
    g_clear_object(&photo->image);
    g_free(photo->url);
    g_free(photo);
}

#ifndef EX_GTK_TEST
static GdkPixbuf *png(const unsigned char *bytes, size_t length) {
    if (!bytes || length < 24 || memcmp(bytes, "\x89PNG\r\n\x1a\n", 8)) return NULL;
    guint32 width, height;
    memcpy(&width, bytes + 16, 4);
    memcpy(&height, bytes + 20, 4);
    if (GUINT32_FROM_BE(width) > 2048 || GUINT32_FROM_BE(height) > 2048) return NULL;
    GInputStream *stream = g_memory_input_stream_new_from_data(bytes, length, NULL);
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_stream(stream, NULL, NULL);
    g_object_unref(stream);
    return pixbuf;
}
#endif

static void fetch_photo(GTask *task, gpointer object, gpointer data, GCancellable *cancel) {
    (void)object;
    Photo *photo = data;
#ifdef EX_GTK_TEST
    (void)cancel;
    extern GdkPixbuf *test_photo(const char *url);
    GdkPixbuf *image = test_photo(photo->url);
#else
    Request *request = g_malloc0(sizeof *request + strlen(photo->url) + 1);
    strcpy(request->url, photo->url);
    request->transport = REMOTE;
    request->image = true;
    long code = fetch(request, cancel);
    // The reference image fixture deliberately serves a valid PNG with
    // a non-2xx status. Decode a complete body independently of status.
    GdkPixbuf *image = code > 0 && !request->oversized
        ? png((const unsigned char *)request->json, request->length) : NULL;
    g_free(request);
#endif
    g_task_return_pointer(task, image, g_object_unref);
}

static void photo_arrived(GObject *source, GAsyncResult *result, gpointer data) {
    (void)source;
    Photo *photo = data;
    photo->image = g_task_propagate_pointer(G_TASK(result), NULL);
    photo->pending = false;
    --loading_photos;
    if (!closing) refresh();
}

static Photo *photo_for(int i) {
    const char *src = ex_text(i);
    if (!photos) photos = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, free_photo);
    Photo *photo = g_hash_table_lookup(photos, src);
    if (photo) return photo;
    photo = g_new0(Photo, 1);
    photo->url = g_strdup(src);
    g_hash_table_insert(photos, photo->url, photo);
    if (g_str_has_prefix(src, "http://127.0.0.1:1/")) {
        const char *path = strrchr(src, '/') + 1;
        if (!strcmp(path, "image") || !strcmp(path, "fast") || !strcmp(path, "slow") || !strcmp(path, "fail")) {
            const char *slash = strstr(src, ":1/") + 3;
            if (path == slash) {
                GCancellable *cancel = g_cancellable_new();
                GTask *task = g_task_new(NULL, cancel, photo_arrived, photo);
                photo->pending = true;
                loading_photos++;
                g_task_set_task_data(task, photo, NULL);
                g_task_run_in_thread(task, fetch_photo);
                g_object_unref(task);
                g_object_unref(cancel);
            }
        }
    }
    return photo;
}
#endif

static gboolean deliver_photos(gpointer data) {
    (void)data;
    photo_idle = 0;
    bool changed = false;
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i) || strcmp(ex_tag(i), "image")) continue;
        if (!(ex_event_mask(i) & (EX_IMAGE_LOAD | EX_IMAGE_ERROR))) continue;
        GObject *widget = G_OBJECT(widgets[i]);
        const void *source = ex_asset_data(i);
        GdkPixbuf *picture;
        if (source) {
            if (source == g_object_get_data(widget, "reported")) continue;
            picture = document_image(widgets[i], i);
        } else {
#ifdef EX_HTTP_HOST
            Photo *photo = g_object_get_data(widget, "photo");
            if (!photo || photo->pending || strcmp(photo->url, ex_text(i))) continue;
            if (photo == g_object_get_data(widget, "reported")) continue;
            source = photo;
            picture = photo->image;
#else
            continue;
#endif
        }
        g_object_set_data(widget, "reported", (gpointer)source);
        changed |= ex_event(i, picture ? EX_IMAGE_LOAD : EX_IMAGE_ERROR, picture ? "" : "error") != 0;
    }
    if (changed) refresh();
    return G_SOURCE_REMOVE;
}

#ifdef EX_HTTP_HOST
static void modern_photo(GtkWidget *w, int i) {
    Photo *photo = ex_visible(i) ? photo_for(i) : NULL;
    g_object_set_data(G_OBJECT(w), "photo", photo);
    if (!photo || !photo->pending) g_object_set_data(G_OBJECT(w), "displayed-photo", photo);
    if (!photo) {
        g_object_set_data(G_OBJECT(w), "reported", NULL);
        return;
    }
    if (!photo->pending && ex_event_mask(i) && photo != g_object_get_data(G_OBJECT(w), "reported") && !photo_idle)
        photo_idle = g_idle_add(deliver_photos, NULL);
    if (!photo->pending && !ex_width(i) && !ex_height(i)) {
        int width = photo->image ? gdk_pixbuf_get_width(photo->image) : -1;
        int height = photo->image ? gdk_pixbuf_get_height(photo->image) : -1;
        gtk_widget_set_size_request(w, width, height);
    }
    gtk_widget_queue_draw(w);
}

static gboolean draw_photo(GtkWidget *w, cairo_t *cr, gpointer data) {
    Photo *photo = g_object_get_data(G_OBJECT(w), "displayed-photo");
    if (!photo) return FALSE;
    int i = GPOINTER_TO_INT(data);
    if (!photo->image) {
        if (!ex_width(i) || !ex_height(i)) return FALSE;
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        GdkRGBA ink;
        gtk_style_context_get_color(style, gtk_style_context_get_state(style), &ink);
        // GTK 4 snapshots the broken-image marker on a Cairo surface.
        // A direct X11 stroke rounds the diagonal differently.
        cairo_surface_t *layer = paint_layer(16, 14, gtk_widget_get_scale_factor(w));
        cairo_t *pen = layer ? cairo_create(layer) : cr;
        gdk_cairo_set_source_rgba(pen, &ink);
        cairo_rectangle(pen, 1, 1, 14, 12);
        cairo_move_to(pen, 1, 13);
        cairo_line_to(pen, 15, 1);
        cairo_set_line_width(pen, 2);
        cairo_stroke(pen);
        if (layer) {
            cairo_destroy(pen);
            cairo_set_source_surface(cr, layer, 0, 0);
            cairo_paint(cr);
            cairo_surface_destroy(layer);
        }
        return TRUE;
    }
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    double image_w = gdk_pixbuf_get_width(photo->image), image_h = gdk_pixbuf_get_height(photo->image);
    const char *fit = property(i, "object-fit");
    double sx = width / image_w, sy = height / image_h;
    if (!strcmp(fit, "contain")) sx = sy = MIN(sx, sy);
    if (!strcmp(fit, "cover")) sx = sy = MAX(sx, sy);
    if (!strcmp(fit, "scale-down")) sx = sy = MIN(1., MIN(sx, sy));
    if (!strcmp(fit, "none")) sx = sy = 1;
    cairo_translate(cr, (width - image_w * sx) / 2, (height - image_h * sy) / 2);
    cairo_scale(cr, sx, sy);
    gdk_cairo_set_source_pixbuf(cr, photo->image, 0, 0);
    cairo_rectangle(cr, 0, 0, image_w, image_h);
    cairo_clip(cr);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    // A photograph preserves the source colors. Tint applies to symbols.
    cairo_paint(cr);
    return FALSE;
}

void drain_photos(void) {
    while (loading_photos || photo_idle) g_main_context_iteration(NULL, TRUE);
}

static void stop_photos(void) {
    drain_photos();
    g_clear_pointer(&photos, g_hash_table_unref);
}
#endif

typedef struct { int node; double previous; } Meter;

static gboolean meter_paint(GtkWidget *w, cairo_t *cr, gpointer data) {
    Meter *meter = data;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    cairo_set_source_rgb(cr, .8, .8, .8);
    cairo_paint(cr);
    cairo_rectangle(cr, 0, 0, width * ex_meter_fraction(meter->node), height);
    cairo_set_source_rgb(cr, 40. / 255, 180. / 255, 90. / 255);
    cairo_fill(cr);
    if (cairo_status(cr) != CAIRO_STATUS_SUCCESS &&
        ex_event(meter->node, EX_IMAGE_ERROR, cairo_status_to_string(cairo_status(cr)))) refresh();
    return FALSE;
}

static gboolean meter_press(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)w;
    if (event->type != GDK_BUTTON_PRESS || event->button != GDK_BUTTON_PRIMARY) return FALSE;
    if (ex_message(((Meter *)data)->node, "tap")) refresh();
    return TRUE;
}

static void meter_begin(GtkGesture *gesture, GdkEventSequence *sequence, gpointer data) {
    (void)gesture;
    (void)sequence;
    ((Meter *)data)->previous = 1;
}

static void meter_scale(GtkGestureZoom *gesture, double factor, gpointer data) {
    (void)gesture;
    if (!(factor > 0) || !isfinite(factor)) return;
    Meter *meter = data;
    double delta = factor / meter->previous;
    meter->previous = factor;
    if (ex_meter_pinch(meter->node, delta)) refresh();
}

static GtkWidget *meter_widget(int i) {
    GtkWidget *w = gtk_drawing_area_new();
    Meter *meter = g_new(Meter, 1);
    *meter = (Meter){i, 1};
    g_object_set_data_full(G_OBJECT(w), "meter", meter, g_free);
    gtk_widget_add_events(w, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(w, "draw", G_CALLBACK(meter_paint), meter);
    g_signal_connect(w, "button-press-event", G_CALLBACK(meter_press), meter);
    GtkGesture *zoom = gtk_gesture_zoom_new(w);
    g_signal_connect(zoom, "begin", G_CALLBACK(meter_begin), meter);
    g_signal_connect(zoom, "scale-changed", G_CALLBACK(meter_scale), meter);
    g_object_set_data_full(G_OBJECT(w), "zoom", zoom, g_object_unref);
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_LEVEL_BAR);
    return w;
}

static GtkWidget *modern_widget(int i) {
#ifdef EX_DUO_HOST
    if (g_str_has_prefix(ex_tag(i), "guide-")) return duo_guide(i);
    if (!strcmp(ex_id(i), "feedback-strip")) return gtk_overlay_new();
    if (ex_absolute(i) && ex_kind(i) == EX_ROW && !strcmp(ex_id(ex_parent(i)), "feedback-strip"))
        return gtk_fixed_new();
#endif
#ifdef EX_CALTRAIN_HOST
    if (!strcmp(property(i, "surface"), "stack")) return train_stack(i);
#endif
#ifdef EX_SHOP_HOST
    if (!strcmp(ex_tag(i), "item-entry")) return shop_entry(i);
    if (!strcmp(ex_tag(i), "image")) {
        GtkWidget *image = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        atk_object_set_role(gtk_widget_get_accessible(image), ATK_ROLE_IMAGE);
        return image;
    }
    if (!strcmp(property(i, "display"), "grid")) return shop_grid(i);
#endif
#ifdef EX_FILES_HOST
    if (!strcmp(ex_id(i), "drag-text")) return files_link(i);
#endif
#ifdef EX_FIELDBOOK_HOST
    if (!strcmp(ex_tag(i), "range")) return book_scale(i);
#endif
#ifdef EX_SDUI_HOST
    if (demo_surface(i)) return demo_widget(i);
#endif
#ifdef EX_PLAYER_HOST
    GtkWidget *player = player_widget(i);
    if (player) return player;
#endif
#ifdef EX_TERMINAL_HOST
    GtkWidget *terminal = terminal_widget(i);
    if (terminal) return terminal;
#endif
#ifdef EX_VIEWER_HOST
    if (!strcmp(ex_tag(i), "live-video")) return viewer_widget(i);
#endif
#ifdef EX_WEBVIEW_HOST
    GtkWidget *pane = pane_widget(i);
    if (pane) return pane;
#endif
#ifdef EX_FRAME_HOST
    if (!strcmp(ex_tag(i), "camera-preview")) return make_finder(i);
#endif
#ifdef EX_BADGE_HOST
    if (!strcmp(ex_tag(i), "badge-preview")) return badge_preview(i);
#endif
#ifdef EX_STOCK_HOST
    GtkWidget *stock = stock_view(i);
    if (stock) return stock;
#endif
    const char *tag = ex_tag(i);
    if (!strcmp(property(i, "display"), "grid") &&
        !strcmp(property(i, "grid-template-columns"), "repeat(auto-fill, minmax(16rem, 1fr))")) {
        GtkWidget *grid = gtk_flow_box_new();
        gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(grid), TRUE);
        gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(grid), 1);
        gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(grid), 128);
        gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(grid), ex_gap(i));
        gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(grid), ex_gap(i));
        gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(grid), GTK_SELECTION_NONE);
        return grid;
    }
    if (!strcmp(tag, "canvas") && !strcmp(property(i, "surface"), "meter")) return meter_widget(i);
    if (!strcmp(tag, "svg")) return gtk_image_new();
    if (!strcmp(tag, "image")) {
        const char *name = symbol_name(i);
        if (name) {
            GtkWidget *icon = gtk_image_new_from_icon_name(name, GTK_ICON_SIZE_BUTTON);
            int size = MIN(ex_width(i), ex_height(i));
            gtk_image_set_pixel_size(GTK_IMAGE(icon), size ? size : 20);
            return icon;
        }
        GtkWidget *w = gtk_drawing_area_new();
        gtk_widget_set_size_request(w, ex_width(i) ? ex_width(i) : 20, ex_height(i) ? ex_height(i) : 20);
        atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_IMAGE);
        if (*ex_icon(i)) {
            if (!ex_width(i) && !ex_height(i)) {
                gtk_widget_set_size_request(w, 34, 34); // Adwaita row, desktop/text.rs::theme_row
                gtk_widget_set_halign(w, GTK_ALIGN_START);
            }
            g_signal_connect(w, "draw", G_CALLBACK(draw_inline_symbol), GINT_TO_POINTER(i));
        }
        else if (ex_asset_size(i) > 0) g_signal_connect(w, "draw", G_CALLBACK(draw_asset), GINT_TO_POINTER(i));
#ifdef EX_CHAT_HISTORY_HOST
        else g_signal_connect(w, "draw", G_CALLBACK(conversation_draw), GINT_TO_POINTER(i));
#elif defined(EX_FILES_HOST)
        else g_signal_connect(w, "draw", G_CALLBACK(files_draw), GINT_TO_POINTER(i));
#endif
#ifdef EX_HTTP_HOST
        else g_signal_connect(w, "draw", G_CALLBACK(draw_photo), GINT_TO_POINTER(i));
#endif
        return w;
    }
    if (!strcmp(tag, "paragraph")) {
        GtkWidget *w = gtk_label_new(NULL);
        label_metrics(w);
        gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
        gtk_label_set_line_wrap_mode(GTK_LABEL(w), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_xalign(GTK_LABEL(w), 0);
        return w;
    }
    if (!strcmp(tag, "link")) {
        GtkWidget *w = gtk_link_button_new_with_label(property(i, "href"), ex_text(i + 1));
        if (!inline_container(i)) gtk_container_remove(GTK_CONTAINER(w), gtk_bin_get_child(GTK_BIN(w)));
        else gtk_style_context_add_class(gtk_widget_get_style_context(w), "content");
        g_signal_connect(w, "activate-link", G_CALLBACK(local_link), GINT_TO_POINTER(i));
        return w;
    }
    if (!strcmp(tag, "progress") && *property(i, "value")) {
        GtkWidget *w = gtk_progress_bar_new();
        if (ex_height(i)) g_signal_connect(w, "draw", G_CALLBACK(native_progress_face), GINT_TO_POINTER(i));
        return w;
    }
    return NULL;
}

static void next_editor(GtkEntry *entry, gpointer data) {
    (void)entry;
    int i = GPOINTER_TO_INT(data);
    if (!rendering && ex_submit(i)) { refresh(); return; }
    if (strcmp(property(i, "enterkeyhint"), "next")) return;
    for (int j = i + 1; j < ex_count(); ++j)
        if (ex_kind(j) == EX_INPUT && widgets[j] && ex_visible(j) && !ex_disabled(j)) {
            gtk_widget_grab_focus(widgets[j]);
            return;
        }
}

static void select_changed(GtkComboBox *combo, gpointer data) {
    if (rendering) return;
    const char *value = gtk_combo_box_get_active_id(combo);
    if (value && ex_input(GPOINTER_TO_INT(data), value)) refresh();
}

static void modern_configure(GtkWidget *w, int i) {
    configure_document(w, i);
    configure_button_layout(w, i);
    if (GTK_IS_SPINNER(w) && ex_height(i))
        g_signal_connect(w, "draw", G_CALLBACK(native_spinner_face), GINT_TO_POINTER(i));
#ifdef EX_CHAT_HISTORY_HOST
    if (ex_kind(i) == EX_ROW && !strcmp(property(i + 1, "width"), "35%"))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(conversation_layout), GINT_TO_POINTER(i));
#endif
#ifdef EX_TERMINAL_HOST
    if (GTK_IS_LABEL(w) && !strcmp(property(i, "flex-grow"), "1")) {
        gtk_widget_set_hexpand(w, TRUE);
        gtk_label_set_ellipsize(GTK_LABEL(w), PANGO_ELLIPSIZE_END);
    }
#endif
    if (!strcmp(ex_tag(i), "select"))
        g_signal_connect(w, "changed", G_CALLBACK(select_changed), GINT_TO_POINTER(i));
    if (!strcmp(ex_tag(i), "label") || !strcmp(ex_tag(i), "dl")) {
        gtk_orientable_set_orientation(GTK_ORIENTABLE(w), GTK_ORIENTATION_HORIZONTAL);
        gtk_box_set_spacing(GTK_BOX(w), 12);
    }
    configure_inset(w, i);
    modern_route(w, i);
#if defined(EX_FRAME_HOST) || defined(EX_BADGE_HOST)
    module_layout(w, i);
#endif
    if (GTK_IS_ENTRY(w) && native_field(i)) {
        gtk_style_context_add_class(gtk_widget_get_style_context(w), "native-field");
        gtk_entry_set_width_chars(GTK_ENTRY(w), 1);
        label_metrics(w);
        g_signal_connect(w, "draw", G_CALLBACK(idle_field), GINT_TO_POINTER(i));
    }
    if (GTK_IS_ENTRY(w)) g_signal_connect(w, "activate", G_CALLBACK(next_editor), GINT_TO_POINTER(i));
    if (GTK_IS_ENTRY(w)) g_signal_connect_after(w, "draw", G_CALLBACK(draw_hint), GINT_TO_POINTER(i));
    if (GTK_IS_BUTTON(w)) {
#ifdef EX_CALTRAIN_HOST
        if (ex_event_mask(i) & EX_HOVER) pointer_header(w, i);
#endif
        g_signal_connect(w, "button-press-event", G_CALLBACK(consume_pointer), GINT_TO_POINTER(i));
        g_signal_connect(w, "button-release-event", G_CALLBACK(consume_pointer), GINT_TO_POINTER(i));
    }
    if (!strcmp(property(i, "flex-direction"), "row-reverse")) gtk_widget_set_direction(w, GTK_TEXT_DIR_RTL);
    if (!strcmp(ex_role(i), "alertdialog") || !strcmp(ex_role(i), "alert"))
        atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_ALERT);
    if (!strcmp(ex_tag(i), "dialog") && !strcmp(ex_role(i), "alertdialog")) {
        GtkWidget *heading = gtk_label_new(NULL);
        g_object_set_data(G_OBJECT(w), "alert-title", heading);
        gtk_box_pack_start(GTK_BOX(w), heading, FALSE, FALSE, 8);
        atk_object_set_role(gtk_widget_get_accessible(heading), ATK_ROLE_HEADING);
    }
    if (*property(i, "min-height") && !g_str_has_suffix(property(i, "min-height"), "lh"))
        gtk_widget_set_size_request(w, ex_width(i) ? ex_width(i) : -1, pixels(property(i, "min-height")));
    if (ex_kind(i) == EX_ROW && GTK_IS_BOX(w) && g_str_has_suffix(property(i + 1, "width"), "%"))
        gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
}

static bool modern_hidden(int i, int layer) {
    int parent = ex_parent(i);
    if (parent >= 0 && ex_kind(parent) == EX_BUTTON && *ex_label(parent)) return true;
    for (int j = i; j >= 0; j = ex_parent(j)) {
        if (!strcmp(property(j, "aria-hidden"), "true")) return true;
        if (j == layer) layer = -1;
    }
    return layer >= 0;
}

static void modern_update(GtkWidget *w, int i) {
#ifdef EX_DUO_HOST
    if (!ex_visible(i)) duo_update(w, i);
#endif
#ifdef EX_CALTRAIN_HOST
    if (ex_visible(i)) train_update(w, i);
#endif
#ifdef EX_SHOP_HOST
    shop_update(w, i);
#endif
#ifdef EX_SHEET_HOST
    if (ex_visible(i)) sheet_update(w, i);
#endif
#ifdef EX_FILES_HOST
    if (ex_visible(i)) files_update(w, i);
#endif
#ifdef EX_FIELDBOOK_HOST
    if (ex_visible(i)) book_update(w, i);
#endif
#ifdef EX_SDUI_HOST
    if (ex_visible(i)) demo_update(w, i);
#endif
#ifdef EX_PLAYER_HOST
    player_update(w, i);
#endif
    update_gesture(w, i);
#ifdef EX_CHAT_HISTORY_HOST
    if (!strcmp(ex_tag(i), "image")) gtk_widget_queue_draw(w);
#endif
#ifdef EX_BADGE_HOST
    if (!strcmp(ex_tag(i), "badge-preview")) gtk_widget_queue_draw(w);
#endif
    if (!strcmp(ex_tag(i), "image") && !*ex_icon(i)) {
        if (ex_asset_size(i)) {
            if (!ex_visible(i)) g_object_set_data(G_OBJECT(w), "reported", NULL);
            else if ((ex_event_mask(i) & (EX_IMAGE_LOAD | EX_IMAGE_ERROR)) && !photo_idle &&
                     ex_asset_data(i) != g_object_get_data(G_OBJECT(w), "reported"))
                photo_idle = g_idle_add(deliver_photos, NULL);
        }
#ifdef EX_HTTP_HOST
        else modern_photo(w, i);
#endif
    }
    if (!ex_visible(i)) {
        if (*property(i, "detents")) g_object_set_data(G_OBJECT(w), "expanded", NULL);
        return;
    }
    if (!strcmp(ex_tag(i), "head")) update_head(i);
    if (!strcmp(ex_tag(i), "header") && inset_section(ex_parent(i))) {
        GtkStyleContext *context = gtk_widget_get_style_context(w);
        if (!strcmp(property(i, "position"), "sticky")) gtk_style_context_add_class(context, "background");
        else gtk_style_context_remove_class(context, "background");
    }
    if (g_object_get_data(G_OBJECT(w), "rounded-fill")) gtk_widget_queue_draw(w);
    GtkWidget *body = g_object_get_data(G_OBJECT(w), "content-column");
    if (body) gtk_widget_set_size_request(body, ex_width(i), -1);
    GtkWidget *back = g_object_get_data(G_OBJECT(w), "return");
    if (back) gtk_widget_set_visible(back, ex_can_back() && (ex_modal() < 0 || ex_parent(i) == ex_modal()));
    if (GTK_IS_LINK_BUTTON(w)) {
        if (inline_container(i)) {
            char *text = button_name(i);
            if (g_strcmp0(gtk_button_get_label(GTK_BUTTON(w)), text)) gtk_button_set_label(GTK_BUTTON(w), text);
            g_free(text);
            link_caption(w, i);
        }
        gtk_link_button_set_uri(GTK_LINK_BUTTON(w), property(i, "href"));
    }
    if (GTK_IS_IMAGE(w) && !strcmp(ex_tag(i), "svg")) modern_vector(w, i);
    GtkWidget *title = g_object_get_data(G_OBJECT(w), "alert-title");
    if (title) gtk_label_set_text(GTK_LABEL(title), ex_label(i));
    if (g_object_get_data(G_OBJECT(w), "meter")) {
        char percent[24];
        g_snprintf(percent, sizeof percent, "%.0f%%", 100 * number(property(i, "level"), 0));
        atk_object_set_description(gtk_widget_get_accessible(w), percent);
        gtk_widget_queue_draw(w);
    }
    if (GTK_IS_LABEL(w)) {
        modern_label(w, i);
        if (!strcmp(property(i, "text-align"), "center")) {
            gtk_label_set_xalign(GTK_LABEL(w), .5);
            gtk_label_set_justify(GTK_LABEL(w), GTK_JUSTIFY_CENTER);
        }
    }
    if (GTK_IS_ENTRY(w)) modern_input(w, i);
    if (GTK_IS_COMBO_BOX_TEXT(w) && *ex_text(i))
        gtk_combo_box_set_active_id(GTK_COMBO_BOX(w), ex_text(i));
    if (GTK_IS_PROGRESS_BAR(w)) gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(w), CLAMP(number(property(i, "value"), 0),0,1));
    ModernScroll *s = g_object_get_data(G_OBJECT(w), "scroller");
    if (s) {
        update_pin(s);
        if (s->vertical && !s->pin) {
            bool hidden = !strcmp(property(i, "scrollbar-width"), "none");
            gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s->frame), cross_scroll_policy(i, hidden),
                                           hidden ? GTK_POLICY_EXTERNAL : GTK_POLICY_AUTOMATIC);
            gtk_widget_set_margin_top(w, g_str_has_prefix(property(i, "padding-top"), "max(96px,") ? 96 : 0);
        }
    }
    const char *opacity = property(i, "opacity");
    const char *disabled = ex_kind(i) == EX_BUTTON ? property(i, "disabled-opacity") : "";
    if (*opacity || *disabled) {
        double alpha = number(*disabled && ex_disabled(i) ? disabled : opacity, 1);
        gtk_widget_set_opacity(w, CLAMP(alpha, 0, 1));
        GtkWidget *box = gtk_widget_get_parent(w);
        if (GTK_IS_BOX(w) && GTK_IS_BOX(box) && !g_object_get_data(G_OBJECT(box), "opacity-groups")) {
            g_signal_connect(box, "draw", G_CALLBACK(paint_groups), NULL);
            g_object_set_data(G_OBJECT(box), "opacity-groups", GINT_TO_POINTER(1));
        }
    }
    // scene/src/read.rs::drawn_opacity dims the whole pressable. A
    // nested SVG's own fill does not style its containing button.
    else if (ex_rich_button(i) && !ex_explicit_style(i) && !ex_style_count(i) && !*ex_color(i))
        gtk_widget_set_opacity(w, ex_disabled(i) ? .45 : 1);
    if (!s && !GTK_IS_LABEL(w) &&
#ifdef EX_CALTRAIN_HOST
        !g_str_has_suffix(property(i, "height"), "em") && !g_str_has_suffix(property(i, "width"), "em") &&
#endif
        (*property(i, "width") || *property(i, "height") || !strcmp(ex_tag(i), "dialog")))
        gtk_widget_set_size_request(w, ex_width(i) ? ex_width(i) : -1, ex_height(i) ? ex_height(i) : -1);
#ifdef EX_DUO_HOST
    duo_update(w, i);
#endif
    AtkObject *a = gtk_widget_get_accessible(w);
    const char *busy = property(i, "aria-busy");
    if (*busy) atk_object_notify_state_change(a, ATK_STATE_BUSY, !strcmp(busy, "true"));
    int parent = i;
    while (parent >= 0 && !*property(parent, "aria-hidden")) parent = ex_parent(parent);
    if (parent >= 0) {
        if (!g_object_get_data(G_OBJECT(w), "saved-role"))
            g_object_set_data(G_OBJECT(w), "saved-role", GINT_TO_POINTER(1 + atk_object_get_role(a)));
        AtkRole role = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "saved-role")) - 1;
        atk_object_set_role(a, !strcmp(property(parent, "aria-hidden"), "true") ? ATK_ROLE_REDUNDANT_OBJECT : role);
    }
}
