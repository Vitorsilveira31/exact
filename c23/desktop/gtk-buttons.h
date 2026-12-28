#ifdef EX_ORIGIN
#define ORIGIN_BUTTON_RULES ".exact button.native:focus { outline-style:none; }"
#else
#define ORIGIN_BUTTON_RULES ""
#endif

static GtkWidget *single_line_field(int i) {
#ifdef EX_FIELDBOOK_HOST
    // The workspace draws a plain entry even for the search field.
    (void)i;
#else
    if (!strcmp(ex_tag(i), "search")) return gtk_search_entry_new();
#endif
    return gtk_entry_new();
}

// GTK 4 uses fractional advances and light hinting for text and captions.
static void label_metrics(GtkWidget *w) {
    cairo_font_options_t *options = cairo_font_options_create();
    cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_SLIGHT);
#ifdef EX_MODERN_HOST
    cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
#endif
    gtk_widget_set_font_options(w, options);
    cairo_font_options_destroy(options);
    pango_context_set_round_glyph_positions(gtk_widget_get_pango_context(w), FALSE);
}

#ifdef EX_MODERN_HOST
static bool inset_section(int i) {
    return i >= 0 && !strcmp(ex_tag(i), "section") && !strcmp(property(ex_parent(i), "listStyle"), "inset-grouped");
}

// Commands accepted by contract/lower/src/controls.rs::check_native_button.
// Others, e.g. request-close, use a pressable with a plain caption.
static bool custom_command(int i) {
    const char *cmd = property(i, "command");
    return *property(i, "commandfor") && strcmp(cmd, "close") && strcmp(cmd, "show-modal") &&
           strcmp(cmd, "show-popover") && strcmp(cmd, "toggle-popover");
}

static double button_share(int i) {
    if (ex_kind(i) != EX_BUTTON || ex_rich_button(i) || ex_flex(i) || ex_absolute(i)) return 0;
    const char *value = property(i, "width");
    char *end;
    double percent = g_ascii_strtod(value, &end);
    return !strcmp(end, "%") && percent > 0 && percent <= 100 ? percent / 100 : 0;
}

static bool native_appearance(int i) {
    if (inset_section(ex_parent(i))) return false;
    // A fixed caption can still use the native face if it fits GTK's minima.
    int width = ex_width(i), height = ex_height(i);
    if ((width || height) && (ex_rich_button(i) || *ex_icon(i) ||
        (width && width < 64) || (height && height < 34))) return false;
    // Plain tabs and fixed radio choices use native selection controls.
    bool choice = !strcmp(ex_role(i), "tab") || (width && height && !strcmp(ex_role(i), "radio"));
    if (ex_explicit_style(i) || (*ex_role(i) && !choice) || (*ex_icon(i) && *ex_text(i)) || ex_list_rows(ex_parent(i)) ||
        ex_padding(i) || ex_padding_x(i) || ex_padding_top(i) ||
        ex_font_size(i) || (ex_pressed(i) >= 0 && !(width && height)) ||
        (*ex_color(i) && !ex_inherited_dial(i, ex_color(i), system_dark))) return false;
    for (int n = 0; n < ex_style_count(i); ++n) {
        const char *key = ex_style_key(i, n);
        if (!strcmp(key, "width") && ex_kind(ex_parent(i)) == EX_ROW && button_share(i)) continue;
        if (!strcmp(key, "flex-shrink") && !strcmp(ex_style_value(i, n), "0")) continue;
        if (!strcmp(key, "commandfor") || !strcmp(key, "command") || !strcmp(key, "pointer-events")) continue;
        if (!strcmp(key, "border-radius") && ex_inherited_dial(i, ex_style_value(i, n), system_dark)) continue;
        return false;
    }
    return true;
}

// GtkBox divides all available space equally. Keep authored percentages,
// including unused trailing space, and round only the cumulative edges.
static void allocate_buttons(GtkWidget *row, GtkAllocation *a, gpointer data) {
    int i = GPOINTER_TO_INT(data), gap = ex_gap(i);
    bool rtl = gtk_widget_get_direction(row) == GTK_TEXT_DIR_RTL;
    double total = 0;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
        if (ex_parent(j) != i || !ex_visible(j)) continue;
        double share = button_share(j);
        if (!share || !widgets[j] || gtk_widget_get_parent(widgets[j]) != row) return;
        total += share * a->width + gap;
    }
    if (lround(total) - gap > a->width) return;
    double at = 0;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
        if (ex_parent(j) != i || !ex_visible(j)) continue;
        GtkAllocation child;
        gtk_widget_get_allocation(widgets[j], &child);
        int left = lround(at);
        at += button_share(j) * a->width;
        child.width = MAX(1, lround(at) - left);
        child.x = a->x + (rtl ? a->width - left - child.width : left);
        gtk_widget_size_allocate(widgets[j], &child);
        at += gap;
    }
}

static void configure_button_layout(GtkWidget *w, int i) {
    // GTK 4 centers a lone caption when appearance="none" is the only
    // style on the button. Keep explicitly aligned content in its own box.
    bool fixed = ex_height(i) && (ex_full_width(i) || ex_width(i));
    bool plain = ex_style_count(i) == 1 && !ex_padding(i) && !ex_padding_x(i);
    if (GTK_IS_BUTTON(w) && ex_rich_button(i) && !strcmp(property(i, "appearance"), "none") &&
        (fixed || plain) && ex_parent(i + 1) == i &&
        ex_kind(i + 1) == EX_TEXT && ex_parent(i + 2) < i && !ex_absolute(i + 1) &&
        !ex_width(i + 1) && !ex_height(i + 1) && !ex_full_width(i + 1) && !ex_full_height(i + 1) &&
        !*property(i, "align-items") && !*property(i, "justify-content") && !*property(i + 1, "text-align")) {
        GtkWidget *content = gtk_bin_get_child(GTK_BIN(w));
        gtk_widget_set_halign(content, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(content, GTK_ALIGN_CENTER);
    }
    if (ex_kind(i) == EX_ROW && GTK_IS_BOX(w) && button_share(i + 1) &&
        !ex_padding_x(i) && !*property(i, "justify-content"))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(allocate_buttons), GINT_TO_POINTER(i));

    if (strcmp(ex_role(i), "tablist") && strcmp(ex_role(i), "radiogroup")) return;
    bool any = false;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
        if (ex_parent(j) != i) continue;
        if (ex_kind(j) != EX_BUTTON || !native_appearance(j)) return;
        any = true;
    }
    if (any) {
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        gtk_style_context_remove_class(style, "segments");
        gtk_style_context_remove_class(style, "tab-bar");
        if (!strcmp(ex_role(i), "tablist") && GTK_IS_BOX(w) && !ex_full_width(i) &&
            !ex_width(i) && !ex_flex(i) && !ex_width(i + 1) && !ex_flex(i + 1)) {
            gtk_box_set_homogeneous(GTK_BOX(w), FALSE);
            gtk_widget_set_halign(w, GTK_ALIGN_START);
        }
    }
}

// GTK 4 resolves themed images after layout. Reserve their intrinsic
// size and defer loading until the frame following the first paint.
static gboolean load_symbol(GtkWidget *icon, GdkFrameClock *clock, gpointer data) {
    (void)clock;
    gtk_image_set_from_icon_name(GTK_IMAGE(icon), data, GTK_ICON_SIZE_BUTTON);
    return G_SOURCE_REMOVE;
}

static gboolean queue_symbol(GtkWidget *icon, cairo_t *cr, gpointer data) {
    (void)cr;
    g_signal_handlers_disconnect_by_func(icon, G_CALLBACK(queue_symbol), data);
    gtk_widget_add_tick_callback(icon, load_symbol, data, NULL);
    return FALSE;
}

// Match host/linux/api/src/lib.rs::symbol for controls whose only
// content is a themed image. Keep the portable path as a fallback.
static const char *symbol_name(int i) {
    const char *source = ex_icon(i);
    if (!g_str_has_prefix(source, "symbol:")) return NULL;
    static const struct { const char *source, *name; } symbols[] = {
        {"star-fill", "starred-symbolic"}, {"sf/star.fill", "starred-symbolic"}, {"alert", "dialog-warning-symbolic"}, {"add", "list-add-symbolic"},
        {"remove", "list-remove-symbolic"}, {"search", "edit-find-symbolic"}, {"close", "window-close-symbolic"},
        {"back", "go-previous-symbolic"}, {"forward", "go-next-symbolic"}, {"delete", "user-trash-symbolic"},
        {"edit", "document-edit-symbolic"}, {"save", "document-save-symbolic"}, {"settings", "emblem-system-symbolic"},
        {"refresh", "view-refresh-symbolic"}, {"home", "go-home-symbolic"},
        {"sf/arrowtriangle.forward.fill", "pan-end-symbolic"}, {"sf/arrowtriangle.down.fill", "pan-down-symbolic"}
    };
    for (size_t j = 0; j < G_N_ELEMENTS(symbols); ++j) {
        if (strcmp(source + 7, symbols[j].source)) continue;
        const char *symbol = symbols[j].name;
        if (!gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), symbol)) return NULL;
        return symbol;
    }
    return NULL;
}

static GtkWidget *themed_symbol(int i) {
    const char *symbol = symbol_name(i);
    if (!symbol) return NULL;
    GtkWidget *icon = gtk_image_new();
    gtk_widget_set_size_request(icon, 34, 34);
    gtk_image_set_pixel_size(GTK_IMAGE(icon), 34);
    g_signal_connect(icon, "draw", G_CALLBACK(queue_symbol), (gpointer)symbol);
    return icon;
}

static void native_outline(cairo_t *cr, double width, double height, double radius) {
    double r = MIN(radius, MIN(width, height) * .5);
    cairo_new_sub_path(cr);
    cairo_arc(cr, width - r, r, r, -G_PI_2, 0);
    cairo_arc(cr, width - r, height - r, r, 0, G_PI_2);
    cairo_arc(cr, r, height - r, r, G_PI_2, G_PI);
    cairo_arc(cr, r, r, r, G_PI, 3 * G_PI_2);
    cairo_close_path(cr);
}

// Bound temporary ARGB layers to 16 MiB, including the device scale.
static cairo_surface_t *paint_layer(int width, int height, int scale) {
    if (width <= 0 || height <= 0 || scale <= 0 ||
        width > 8192 / scale || height > 8192 / scale ||
        width * scale * height * scale > 4194304) return NULL;
    cairo_surface_t *layer = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width * scale, height * scale);
    if (cairo_surface_status(layer) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(layer);
        return NULL;
    }
    cairo_surface_set_device_scale(layer, scale, scale);
    return layer;
}

// GTK 4 records standalone vector paths at logical size before rasterizing
// them at device scale. Direct X11 drawing rounds the stroke edges differently.
static gboolean draw_inline_symbol(GtkWidget *w, cairo_t *dest, gpointer data) {
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    cairo_surface_t *layer = paint_layer(width, height, gtk_widget_get_scale_factor(w));
    if (!layer) return draw_symbol(w, dest, data);
    cairo_surface_t *symbol = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, NULL);
    cairo_t *record = cairo_create(symbol);
    draw_symbol(w, record, data);
    cairo_destroy(record);
    cairo_t *cr = cairo_create(layer);
    cairo_set_source_surface(cr, symbol, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(symbol);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_surface_destroy(layer);
    return TRUE;
}

// Composite translucent fills and text against the existing pixels once.
// A transparent intermediate can round fractional coverage a second time.
static bool layer_background(cairo_t *cr, cairo_t *dest) {
    cairo_matrix_t matrix;
    cairo_get_matrix(dest, &matrix);
    if (matrix.xx != 1 || matrix.yy != 1 || matrix.xy || matrix.yx) return false;
    cairo_surface_t *target = cairo_get_group_target(dest);
    cairo_surface_type_t type = cairo_surface_get_type(target);
    if (type != CAIRO_SURFACE_TYPE_IMAGE && type != CAIRO_SURFACE_TYPE_XLIB &&
        type != CAIRO_SURFACE_TYPE_XCB) return false;
    cairo_set_source_surface(cr, target, -matrix.x0, -matrix.y0);
    cairo_paint(cr);
    return cairo_status(cr) == CAIRO_STATUS_SUCCESS;
}

static void paint_composed(cairo_t *dest, cairo_surface_t *layer, int width, int height) {
    cairo_save(dest);
    cairo_rectangle(dest, 0, 0, width, height);
    cairo_clip(dest);
    cairo_set_operator(dest, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_restore(dest);
}

// Composite each translucent edge before starting the next layer.
static void paint_and_clear(cairo_t *dest, cairo_t *cr) {
    cairo_set_source_surface(dest, cairo_get_target(cr), 0, 0);
    cairo_paint(dest);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
}

// GTK 4 sizes the symbolic icon to the available square. GTK 3's
// GtkSpinner hardcodes 16 px even when a scalable theme icon exists.
static gboolean native_spinner_face(GtkWidget *w, cairo_t *cr, gpointer data) {
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int size = MIN(width, height), scale = gtk_widget_get_scale_factor(w);
    if (size <= 16 || size > 512 / scale) return FALSE;
    GtkIconTheme *theme = gtk_icon_theme_get_for_screen(gtk_widget_get_screen(w));
    GtkIconInfo *icon = gtk_icon_theme_lookup_icon_for_scale(theme, "process-working-symbolic",
                                                            size, scale, GTK_ICON_LOOKUP_FORCE_SIZE);
    if (!icon) return FALSE;
    const char *file = gtk_icon_info_get_filename(icon);
    GdkPixbuf *pix = file && g_str_has_suffix(file, ".svg")
        ? gtk_icon_info_load_icon(icon, NULL) : NULL;
    g_object_unref(icon);
    if (!pix) return FALSE;
    cairo_surface_t *surface = paint_layer(size, size, scale);
    if (!surface) {
        g_object_unref(pix);
        return FALSE;
    }
    // Tint the alpha mask once, then let GTK apply the theme's rotation.
    cairo_surface_t *mask = gdk_cairo_surface_create_from_pixbuf(pix, scale, NULL);
    g_object_unref(pix);
    cairo_t *ctx = cairo_create(surface);
    if (ex_dark(GPOINTER_TO_INT(data), system_dark)) cairo_set_source_rgb(ctx, 1, 1, 1);
    else cairo_set_source_rgb(ctx, 46./255., 52./255., 54./255.);
    cairo_mask_surface(ctx, mask, 0, 0);
    cairo_surface_destroy(mask);
    cairo_destroy(ctx);
    gtk_render_icon_surface(gtk_widget_get_style_context(w), cr, surface, (width - size) * .5, (height - size) * .5);
    cairo_surface_destroy(surface);
    return TRUE;
}

// GTK 4 aligns a horizontal track to the top of the assigned frame.
// Keep the GTK widget for fraction, accessibility and animation.
static gboolean native_progress_face(GtkWidget *w, cairo_t *dest, gpointer data) {
    int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    int scale = gtk_widget_get_scale_factor(w);
    int track = MIN(4, height);
    cairo_surface_t *layer = paint_layer(width, track, scale);
    if (!layer) return FALSE;
    cairo_t *cr = cairo_create(layer);
    layer_background(cr, dest);
    bool dark = ex_dark(GPOINTER_TO_INT(data), system_dark);
    double value = gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(w));
    // Adwaita paints the background and the 1 px border separately.
    // Both use the same color but each covers the antialiased edge.
    if (dark) cairo_set_source_rgb(cr, 40./255., 40./255., 40./255.);
    else cairo_set_source_rgb(cr, 225./255., 222./255., 219./255.);
    native_outline(cr, width, track, 3);
    cairo_fill_preserve(cr);
    cairo_fill(cr);
    if (value > 0.) {
        int fill = MIN(width, 2 + (int)((width - 2) * value));
        if (gtk_widget_get_direction(w) == GTK_TEXT_DIR_RTL) {
            cairo_translate(cr, width, 0);
            cairo_scale(cr, -1, 1);
        }
        if (dark) cairo_set_source_rgb(cr, 21./255., 83./255., 158./255.);
        else cairo_set_source_rgb(cr, 53./255., 132./255., 228./255.);
        // The outer and inner radii (5 and 1.5 px) shrink together.
        double r = MIN(track * .5, fill * .5), end = fill == width ? r : r * (1.5 / 5.);
        cairo_new_sub_path(cr);
        cairo_arc(cr, fill - end, end, end, -G_PI_2, 0);
        cairo_arc(cr, fill - end, track - end, end, 0, G_PI_2);
        cairo_arc(cr, r, track - r, r, G_PI_2, G_PI);
        cairo_arc(cr, r, r, r, G_PI, 3 * G_PI_2);
        cairo_close_path(cr);
        cairo_fill_preserve(cr);
        cairo_fill(cr);
    }
    cairo_set_source_surface(dest, layer, 0, 0);
    cairo_paint(dest);
    cairo_destroy(cr);
    cairo_surface_destroy(layer);
    return TRUE;
}

static void button_gradient(cairo_t *cr, int height, bool suggested, bool dark) {
    cairo_pattern_t *fill = cairo_pattern_create_linear(0, height, 0, 0);
    if (suggested) {
        cairo_pattern_add_color_stop_rgb(fill, 2. / height, 44./255., 127./255., 227./255.);
        cairo_pattern_add_color_stop_rgb(fill, 1, 53./255., 132./255., 228./255.);
    } else if (dark) {
        cairo_pattern_add_color_stop_rgb(fill, 2. / height, 55./255., 55./255., 55./255.);
        cairo_pattern_add_color_stop_rgb(fill, 1, 58./255., 58./255., 58./255.);
    } else {
        cairo_pattern_add_color_stop_rgb(fill, 2. / height, 246./255., 245./255., 244./255.);
        cairo_pattern_add_color_stop_rgb(fill, 1, 251./255., 250./255., 250./255.);
    }
    cairo_set_source(cr, fill);
    cairo_pattern_destroy(fill);
}

#ifdef EX_ORIGIN
// Adwaita outlines focused controls inside the face with a two-pixel ring.
static void origin_focus_outline(cairo_t *cr, int width, int height) {
    cairo_save(cr);
    native_outline(cr, width, height, 5.);
    cairo_save(cr);
    cairo_translate(cr, 2, 2);
    native_outline(cr, width-4, height-4, 3.);
    cairo_restore(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    if (system_dark) cairo_set_source_rgba(cr, 21./255., 83./255., 158./255., .7);
    else cairo_set_source_rgba(cr, 53./255., 132./255., 228./255., .5);
    cairo_fill(cr);
    cairo_restore(cr);
}
#endif

// GTK 4 paints the button shadow only outside the rounded face. GTK 3
// antialiases the same contour twice when styling both layers with CSS.
static gboolean native_button_face(GtkWidget *w, cairo_t *dest, gpointer data) {
    int width = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w);
    int scale = gtk_widget_get_scale_factor(w);
    // Keep the shadow when a row refresh invalidates the entire bottom
    // edge. A narrower repaint (e.g. a deferred icon below a button)
    // only touches an ordinary button if it reaches the face.
    GdkRectangle damage;
    if (!gdk_cairo_get_clip_rectangle(dest, &damage)) return FALSE;
    bool full_row = damage.x <= 0 && damage.x + damage.width >= width;
    // A group can blend over part of the shadow without touching the face.
    GtkWidget *box = gtk_widget_get_parent(w);
    bool framed = GTK_IS_HEADER_BAR(box);
#ifdef EX_SDUI_HOST
    framed |= gtk_style_context_has_class(gtk_widget_get_style_context(w), "adwaita-panel");
#endif
    if (framed && (width <= 2 || height <= 2)) return FALSE;
    bool layered = box && g_object_get_data(G_OBJECT(box), "opacity-groups");
    // GTK 4 culls an opaque radio face when only the row immediately
    // below it is damaged. A translucent face still blends its shadow.
    bool opaque_radio = GTK_IS_RADIO_BUTTON(w) && !ex_dark(GPOINTER_TO_INT(data), system_dark);
    bool shadow = full_redraw || layered || (!opaque_radio && (full_row || GTK_IS_TOGGLE_BUTTON(w)));
    int extent = height + shadow;
    GdkRectangle face = {0, 0, width, extent};
    if (!gdk_rectangle_intersect(&face, &damage, NULL))
        return FALSE;
    // Rasterize each layer once at device scale, independently of the display
    // backend. Avoid temporary buffers for unusually large custom allocations.
    cairo_surface_t *layer = height < 8192 ? paint_layer(width, height + 1, scale) : NULL;
    cairo_t *cr = layer ? cairo_create(layer) : dest;
    cairo_save(cr);
    native_outline(cr, width, height, 5.);
    // The GTK 4 presenter clips children of named groups to their frame.
    int parent = framed ? -1 : ex_parent(GPOINTER_TO_INT(data)), bottom;
    bool clipped = parent >= 0 && *ex_dom_id(parent) && widgets[parent] &&
        gtk_widget_translate_coordinates(w, widgets[parent], 0, height, NULL, &bottom) &&
        bottom >= gtk_widget_get_allocated_height(widgets[parent]);
    cairo_rectangle(cr, 0, 0, width, clipped ? height : height + 1);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_clip(cr);
    cairo_translate(cr, 0, 1);
    native_outline(cr, width, height, 5.);
    cairo_set_source_rgba(cr, 0, 0, 0, .07);
    cairo_fill(cr);
    cairo_restore(cr);
    if (layer) paint_and_clear(dest, cr);
    bool composed = false;
    if (framed) {
        // Native GTK panels keep Adwaita's 1px border. Clip the inset
        // gradient to the outer contour, then draw the border above it.
        cairo_save(cr);
        native_outline(cr, width, height, 5.);
        cairo_clip(cr);
        cairo_translate(cr, 1, 1);
        button_gradient(cr, height - 2, false, system_dark);
        cairo_rectangle(cr, 0, 0, width - 2, height - 2);
        cairo_fill(cr);
        cairo_restore(cr);
        if (layer) paint_and_clear(dest, cr);
        if (system_dark) cairo_set_source_rgb(cr, 27./255., 27./255., 27./255.);
        else cairo_set_source_rgb(cr, 205./255., 199./255., 194./255.);
        cairo_save(cr);
        cairo_translate(cr, 1, 1);
        native_outline(cr, width - 2, height - 2, 4.);
        cairo_restore(cr);
        cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    } else if (ex_dark(GPOINTER_TO_INT(data), system_dark)) {
        if (layer) composed = layer_background(cr, dest);
        cairo_set_source_rgba(cr, 1, 1, 1, 31./255.);
#ifdef EX_TERMINAL_HOST
    } else if (!gtk_widget_is_sensitive(w)) {
        // Adwaita's insensitive light face is flat, including after a press.
        cairo_set_source_rgb(cr, 250./255., 249./255., 248./255.);
#endif
    } else {
        bool suggested = gtk_style_context_has_class(gtk_widget_get_style_context(w), "suggested-action");
        button_gradient(cr, height, suggested, false);
    }
    native_outline(cr, width, height, 5.);
    cairo_fill(cr);
#ifdef EX_ORIGIN
    if (gtk_widget_has_visible_focus(w) && width>4 && height>4) {
        if (layer && !composed) paint_and_clear(dest, cr);
        origin_focus_outline(cr, width, height);
    }
#endif
    if (cr != dest) {
        if (composed) paint_composed(dest, layer, width, height);
        else {
            cairo_set_source_surface(dest, layer, 0, 0);
            cairo_paint(dest);
        }
        cairo_destroy(cr);
    }
    if (layer) cairo_surface_destroy(layer);
    return FALSE;
}

// GTK 4 tracks the face, symbol and shadow independently. GTK 3 requests
// the entire widget clip for hover and click-focus changes, including the
// unchanged shadow or the blank hit area around a frameless symbol.
typedef struct {
    GtkButton button;
    GtkStateFlags painted;
    bool focus_visible, restyling;
} ExactFace;
typedef GtkButtonClass ExactFaceClass;
G_DEFINE_TYPE(ExactFace, exact_face, GTK_TYPE_BUTTON)

static gboolean exact_face_draw(GtkWidget *w, cairo_t *cr) {
    ExactFace *face = (ExactFace *)w;
    face->painted = gtk_widget_get_state_flags(w);
    face->focus_visible = gtk_widget_has_visible_focus(w);
    return GTK_WIDGET_CLASS(exact_face_parent_class)->draw(w, cr);
}

// Adwaita can animate the image color for several frames after hover.
static void exact_face_style(GtkWidget *w) {
    ExactFace *face = (ExactFace *)w;
    face->restyling = true;
    GTK_WIDGET_CLASS(exact_face_parent_class)->style_updated(w);
    face->restyling = false;
}

static bool face_pointer_update(GtkWidget *w) {
    ExactFace *face = (ExactFace *)w;
    GtkWidget *parent = gtk_widget_get_parent(w);
    if (rendering || !face->painted || face->focus_visible || gtk_widget_has_visible_focus(w) ||
        !parent || GTK_IS_HEADER_BAR(parent) || g_object_get_data(G_OBJECT(parent), "opacity-groups") ||
        gtk_widget_get_opacity(w) != 1) return false;
    GtkStateFlags changes = gtk_widget_get_state_flags(w) ^ face->painted;
    if (changes & ~(GTK_STATE_FLAG_PRELIGHT | GTK_STATE_FLAG_ACTIVE | GTK_STATE_FLAG_FOCUSED)) return false;
    if (changes & GTK_STATE_FLAG_PRELIGHT) return true;
    // On focus transfer GTK invalidates the old button before clearing its focus flag.
    GdkEvent *event = gtk_get_current_event();
    if (!event) {
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        return face->restyling && !changes && gtk_style_context_has_class(style, "icon-only");
    }
    bool click = event->type == GDK_BUTTON_PRESS || event->type == GDK_BUTTON_RELEASE;
    gdk_event_free(event);
    return click;
}

static void exact_face_damage(GtkWidget *w, const cairo_region_t *requested) {
    GtkWidgetClass *base = GTK_WIDGET_CLASS(exact_face_parent_class);
    GtkAllocation clip, area;
    gtk_widget_get_clip(w, &clip);
    cairo_region_get_extents(requested, &area);
    if (cairo_region_num_rectangles(requested) == 1 && gdk_rectangle_equal(&clip, &area) &&
        face_pointer_update(w)) {
        GtkStyleContext *style = gtk_widget_get_style_context(w);
        if (gtk_style_context_has_class(style, "native"))
            gtk_widget_get_allocation(w, &area);
        else if (gtk_style_context_has_class(style, "content") &&
                 gtk_style_context_has_class(style, "icon-only") && gtk_bin_get_child(GTK_BIN(w)))
            gtk_widget_get_clip(gtk_bin_get_child(GTK_BIN(w)), &area);
        if (gdk_rectangle_intersect(&clip, &area, &area) && !gdk_rectangle_equal(&area, &clip)) {
            cairo_region_t *dirty = cairo_region_create_rectangle(&area);
            base->queue_draw_region(w, dirty);
            cairo_region_destroy(dirty);
            return;
        }
    }
    base->queue_draw_region(w, requested);
}

static void exact_face_class_init(ExactFaceClass *klass) {
    GTK_WIDGET_CLASS(klass)->queue_draw_region = exact_face_damage;
    GTK_WIDGET_CLASS(klass)->draw = exact_face_draw;
    GTK_WIDGET_CLASS(klass)->style_updated = exact_face_style;
}

static void exact_face_init(ExactFace *face) {
    (void)face;
}
#endif

static GtkWidget *ordinary_button(int i) {
#ifdef EX_MODERN_HOST
    if (!full_redraw && native_appearance(i) && !ex_rich_button(i) && !custom_command(i))
        return g_object_new(exact_face_get_type(), NULL);
#else
    (void)i;
#endif
    return gtk_button_new();
}

static void update_button(GtkWidget *w, int i, const char *text) {
    GtkWidget *caption = g_object_get_data(G_OBJECT(w), "caption");
    if (caption) {
        GtkStyleContext *context = gtk_widget_get_style_context(w);
        if (*text) gtk_style_context_remove_class(context, "icon-only");
        else gtk_style_context_add_class(context, "icon-only");
        gtk_label_set_text(GTK_LABEL(caption), text);
        gtk_widget_set_visible(caption, *text != 0);
    } else {
        if (g_strcmp0(gtk_button_get_label(GTK_BUTTON(w)), text))
            gtk_button_set_label(GTK_BUTTON(w), text);
        caption = gtk_bin_get_child(GTK_BIN(w));
    }
#ifdef EX_MODERN_HOST
    if (GTK_IS_LABEL(caption) && !strcmp(property(i, "appearance"), "none") &&
        !g_object_get_data(G_OBJECT(caption), "content-font")) {
        label_metrics(caption);
        g_object_set_data(G_OBJECT(caption), "content-font", GINT_TO_POINTER(1));
    }
    GtkStyleContext *button = gtk_widget_get_style_context(w);
    if (GTK_IS_TOGGLE_BUTTON(w) && gtk_style_context_has_class(button, "native")) {
        if (ex_selected(i) || ex_checked(i) || ex_pressed(i) == 1)
            gtk_style_context_add_class(button, "suggested-action");
        else gtk_style_context_remove_class(button, "suggested-action");
    }
    if (GTK_IS_LABEL(caption) && (gtk_style_context_has_class(button, "native") ||
        gtk_style_context_has_class(button, "content")) &&
        gtk_label_get_ellipsize(GTK_LABEL(caption)) != PANGO_ELLIPSIZE_END) {
        label_metrics(caption);
        gtk_label_set_ellipsize(GTK_LABEL(caption), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(caption), 1);
    }
#endif
    set_id(caption, ex_label_id(i));
    if (!strcmp(ex_role(i), "tab"))
        update_tab(w, i);
    else if (GTK_IS_RADIO_BUTTON(w))
        check_radio(w, ex_checked(i));
    else if (GTK_IS_TOGGLE_BUTTON(w))
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), ex_pressed(i) == 1);
}

// GtkButton normally takes its accessible name from its single label.
// A rich button can draw several labels, including a row's subtitle.
static char *button_name(int i) {
    GString *name = g_string_new(NULL);
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j) {
        if (ex_kind(j) != EX_TEXT || !ex_visible(j) || !*ex_text(j)) continue;
        if (name->len) g_string_append_c(name, ' ');
        g_string_append(name, ex_text(j));
    }
    return g_string_free(name, FALSE);
}
