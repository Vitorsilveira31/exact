// Reflow's paper, text and illustrations share coordinates. A GtkLayout
// holds just the current sheet at its logical size. In particular the
// 1,200-card wall never creates a native window the height of the deck.
typedef struct {
    int i, x, y, width, height;
    GtkWidget *widget;
} Piece;

typedef struct {
    int first, end, top;
    GtkWidget *paper, *bar;
    GtkAdjustment *scroll;
    bool adjusting;
    Piece pieces[];
} Sheet;

static bool reflow_sheet(int i) {
    const char *id = ex_id(i);
    return !strcmp(id, "balls-page") || !strcmp(id, "manuscript") ||
           !strcmp(id, "masonry") || !strcmp(id, "magazine-frame") ||
           !strcmp(id, "ascii-art") || !strcmp(id, "wall-scroll") || !strcmp(id, "spread-page");
}

static int paper_length(int i, const char *name, int size, int fallback) {
    const char *value = property(i, name);
    return g_str_has_suffix(value, "%") ? lround(size * number(value, 0) / 100.) : number(value, fallback);
}

static double leading(int i) {
    const char *value = property(i, "line-height");
    double line = number(value, 1.2);
    return g_str_has_suffix(value, "px") ? line : line * flow_size(i);
}

// Use the original face's advances and kerning table for soft breaks.
// Pango shapes the chosen byte spans at fractional glyph positions.
static int paper_text(Piece *part, cairo_t *cr) {
    int i = part->i, limit = ex_height(i), width = part->width;
    double advance = leading(i);
    bool centered = !strcmp(property(i, "text-align"), "center");
    bool ascii = g_str_has_prefix(ex_id(i), "row-");
    const char *start = ex_text(i);
    PangoLayout *layout = flow_layout(part->widget, cr, i);
    pango_context_set_round_glyph_positions(pango_layout_get_context(layout), FALSE);
    pango_layout_set_single_paragraph_mode(layout, TRUE);
    pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    double y = 0;
    const char *s = start;
#ifdef EX_GTK_TEST
    int widest = 0;
#endif
    for (; *s && y + advance <= (limit ? limit : 32768); y += advance) {
        int bands = ex_absolute(i) ? ex_flow_line(i, pixels(property(i, "left")), y, width, advance) : -1;
        for (int k = 0; k < (bands < 0 ? 1 : bands) && *s; ++k) {
            double left = bands < 0 ? 0 : ex_flow_left(k);
            double space = (bands < 0 ? width : ex_flow_right(k)) - left;
            // exact-textflow skips fragments narrower than four em.
            if (space < MIN(width, 4 * flow_size(i))) continue;
            int n = ascii ? (int)strlen(s) : ex_reflow_line(i, s - start, space);
            if (!n && space < width) continue;
            if (!n) {
                // A single word wider than an unobstructed line.
                pango_layout_set_width(layout, space * PANGO_SCALE);
                pango_layout_set_text(layout, s, -1);
                n = pango_layout_get_line_readonly(layout, 0)->length;
                if (n <= 0) n = g_utf8_next_char(s) - s;
            }
            bool hard = s[n - 1] == '\n';
            if (cr) {
                pango_layout_set_width(layout, -1);
                pango_layout_set_text(layout, s, n - hard);
                PangoLayoutLine *line = pango_layout_get_line_readonly(layout, 0);
                PangoRectangle logical;
                pango_layout_line_get_extents(line, NULL, &logical);
#ifdef EX_GTK_TEST
                widest = MAX(widest, PANGO_PIXELS_CEIL(logical.width));
#endif
                double x = centered ? (width - (double)logical.width / PANGO_SCALE) / 2 : left;
                double baseline = y + advance / 2 - (logical.y + logical.height * .5) / PANGO_SCALE;
                cairo_move_to(cr, x, baseline);
                pango_cairo_show_layout_line(cr, line);
            }
            s += n;
            if (hard) break;
        }
    }
#ifdef EX_GTK_TEST
    if (cr) {
        g_object_set_data(G_OBJECT(part->widget), "reflow-complete", GINT_TO_POINTER(!*s));
        g_object_set_data(G_OBJECT(part->widget), "reflow-lines", GINT_TO_POINTER(lround(y / advance)));
        g_object_set_data(G_OBJECT(part->widget), "reflow-width", GINT_TO_POINTER(widest));
    }
#endif
    g_object_unref(layout);
    return (int)ceil(y);
}

static void paper_shape(cairo_t *cr, int i, int width, int height) {
    flow_outline(cr, i, width, height);
    GdkRGBA color;
    if (paint_color(i, property(i, "background-color"), &color)) {
        color.alpha *= number(property(i, "opacity"), 1);
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_fill_preserve(cr);
    }
    int border = pixels(property(i, "border-width"));
    if (border && paint_color(i, property(i, "border-color"), &color)) {
        cairo_clip_preserve(cr);
        cairo_set_line_width(cr, border * 2);
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_stroke(cr);
    }
    cairo_new_path(cr);
}

static gboolean paint_piece(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)w;
    Piece *part = data;
    int i = part->i;
    if (!ex_visible(i)) return FALSE;
    if (ex_kind(i) == EX_TEXT) paper_text(part, cr);
    else {
        paper_shape(cr, i, part->width, part->height);
        // Clip the belly and the eye to the manuscript's painted silhouette.
        if (*property(i, "clip-path")) {
            int width = part->width, height = part->height;
            flow_outline(cr, i, width, height);
            cairo_clip(cr);
            for (int j = i + 1; j < ex_count() && ex_parent(j) == i; ++j) {
                cairo_save(cr);
                cairo_translate(cr, paper_length(j, "left", width, 0), paper_length(j, "top", height, 0));
                paper_shape(cr, j, ex_width(j), ex_height(j));
                cairo_restore(cr);
            }
        }
    }
    return FALSE;
}

static Piece *paper_piece(Sheet *sheet, int i) {
    Piece *part = &sheet->pieces[i - sheet->first];
    if (!part->widget) {
        part->i = i;
        GtkWidget *w = part->widget = gtk_drawing_area_new();
        gtk_widget_set_has_window(w, FALSE);
        g_signal_connect(w, "draw", G_CALLBACK(paint_piece), part);
        gtk_layout_put(GTK_LAYOUT(sheet->paper), w, 0, 0);
    }
    GtkWidget *w = part->widget;
    if (i != sheet->first) set_id(w, ex_id(i));
    AtkObject *a = gtk_widget_get_accessible(w);
    bool text = ex_kind(i) == EX_TEXT;
    atk_object_set_role(a, text ? ATK_ROLE_PARAGRAPH : ATK_ROLE_IMAGE);
    atk_object_set_name(a, text ? ex_text(i) : ex_id(i));
    gtk_widget_show(w);
    return part;
}

// Widths already include the border and inset. Relative descendants stack
// in contract order, absolute ones use the same local origin as exclusions.
static int place_piece(Sheet *sheet, int i, int x, int y, int offered, int tall) {
    Piece *part = paper_piece(sheet, i);
    int width = paper_length(i, "width", offered, ex_width(i) ? ex_width(i) : offered);
    int height = paper_length(i, "height", tall, ex_height(i));
    bool wall = sheet->scroll && i == sheet->first + 1;
    if (wall) height = tall;
    if (ex_absolute(i)) {
        x += paper_length(i, "left", offered, 0);
        y += paper_length(i, "top", tall, 0);
    }
    if (g_str_has_prefix(ex_id(i), "row-")) width = offered;
    part->x = x;
    part->y = y;
    part->width = width;
    bool row = ex_kind(i) == EX_ROW;
    if (ex_kind(i) == EX_TEXT) {
        if (!height) height = paper_text(part, NULL);
    } else if (!*property(i, "clip-path")) {
        int border = pixels(property(i, "border-width"));
        int left = ex_padding_x(i) + border, top = ex_padding_top(i) + border;
        int right = pixels(property(i, "padding-right"));
        right = right ? right + border : left;
        int advance = 0, bottom = 0;
        for (int j = i + 1; j < sheet->end && ex_parent(j) >= i; ++j) {
            if (ex_parent(j) != i || !ex_visible(j)) continue;
            int px = x + left, py = y + top;
            if (wall) py -= sheet->top;
            if (!ex_absolute(j)) {
                if (row) px += advance;
                else py += advance;
            }
            int h = place_piece(sheet, j, px, py, width - left - right, height);
            if (!ex_absolute(j)) {
                bottom = MAX(bottom, py - y + h);
                advance += (row ? sheet->pieces[j - sheet->first].width : h) + ex_gap(i);
            }
        }
        if (!height) height = bottom + ex_padding(i) + border;
    }
    part->height = height;
    gtk_layout_move(GTK_LAYOUT(sheet->paper), part->widget, x, y);
    gtk_widget_set_size_request(part->widget, width, height);
    gtk_widget_queue_draw(part->widget);
    return height;
}

static void wall_caption(int i) {
    if (GTK_IS_LABEL(widgets[i - 1])) gtk_label_set_text(GTK_LABEL(widgets[i - 1]), ex_text(i - 1));
}

static void paper_layout(Sheet *sheet) {
    int i = sheet->first, width = ex_width(i), height = ex_height(i);
    if (sheet->scroll) {
        int total = ex_height(i + 1);
        int top = CLAMP(sheet->top, 0, MAX(0, total - height));
        if (sheet->top != top) {
            sheet->top = top;
            ex_scroll(i, 0, top);
            wall_caption(i);
        }
        sheet->adjusting = true;
        gtk_adjustment_configure(sheet->scroll, sheet->top, 0, total, 44, height * .9, height);
        sheet->adjusting = false;
        gtk_widget_set_size_request(sheet->bar, 12, height);
        gtk_layout_move(GTK_LAYOUT(sheet->paper), sheet->bar, MAX(0, width - 12), 0);
        gtk_widget_show(sheet->bar);
    }
    for (int j = i + 1; j < sheet->end; ++j) {
        GtkWidget *item = sheet->pieces[j - i].widget;
        if (item && !ex_visible(j)) gtk_widget_hide(item);
    }
    height = place_piece(sheet, i, 0, 0, width, height);
    gtk_layout_set_size(GTK_LAYOUT(sheet->paper), width, height);
    gtk_widget_set_size_request(sheet->paper, width, height);
}

static void scroll_wall(GtkAdjustment *scroll, gpointer data) {
    Sheet *sheet = data;
    if (sheet->adjusting || !ex_visible(sheet->first)) return;
    sheet->top = lround(gtk_adjustment_get_value(scroll));
    if (!ex_scroll(sheet->first, 0, sheet->top)) return;
    paper_layout(sheet);
    wall_caption(sheet->first);
}

static gboolean wheel_wall(GtkWidget *w, GdkEventScroll *event, gpointer data) {
    (void)w;
    Sheet *sheet = data;
    double step;
    if (event->direction == GDK_SCROLL_SMOOTH) step = event->delta_y;
    else if (event->direction == GDK_SCROLL_UP) step = -1;
    else if (event->direction == GDK_SCROLL_DOWN) step = 1;
    else return FALSE;
    double before = gtk_adjustment_get_value(sheet->scroll);
    gtk_adjustment_set_value(sheet->scroll, before + step * 44);
    return gtk_adjustment_get_value(sheet->scroll) != before;
}

static gboolean paper_press(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)w;
    Sheet *sheet = data;
    if (event->button != GDK_BUTTON_PRIMARY) return FALSE;
    page.contact = -1;
    if (event->type == GDK_BUTTON_RELEASE) return TRUE;
    for (int i = sheet->first; i < sheet->end; ++i) {
        if (!(ex_event_mask(i) & EX_PAN) || !ex_visible(i)) continue;
        Piece *part = &sheet->pieces[i - sheet->first];
        if (event->x < part->x || event->x >= part->x + part->width ||
            event->y < part->y || event->y >= part->y + part->height) continue;
        page.contact = i;
        page.x = event->x_root;
        page.y = event->y_root;
        page.dragging = false;
        return TRUE;
    }
    return FALSE;
}

static gboolean paper_move(GtkWidget *w, GdkEventMotion *event, gpointer data) {
    (void)data;
    if (page.contact < 0) return FALSE;
    return flow_move(w, event, GINT_TO_POINTER(page.contact));
}

static GtkWidget *flow_widget(int i) {
    int end = i + 1;
    while (end < ex_count() && ex_parent(end) >= i) ++end;
    Sheet *sheet = g_malloc0(sizeof(Sheet) + (end - i) * sizeof(Piece));
    sheet->first = i;
    sheet->end = end;
    GtkWidget *w = sheet->paper = gtk_layout_new(NULL, NULL);
    g_object_set_data_full(G_OBJECT(w), "sheet", sheet, g_free);
    gtk_widget_add_events(w, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK);
    g_signal_connect(w, "button-press-event", G_CALLBACK(paper_press), sheet);
    g_signal_connect(w, "button-release-event", G_CALLBACK(paper_press), sheet);
    g_signal_connect(w, "motion-notify-event", G_CALLBACK(paper_move), sheet);
    if (!strcmp(ex_tag(i), "scroll")) {
        sheet->scroll = gtk_adjustment_new(0, 0, 1, 1, 1, 1);
        // The scrollbar has its own window above the windowless card tiles.
        sheet->bar = gtk_event_box_new();
        GtkWidget *bar = gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, sheet->scroll);
        gtk_container_add(GTK_CONTAINER(sheet->bar), bar);
        gtk_widget_show(bar);
        g_object_set_data(G_OBJECT(w), "wall-adjustment", sheet->scroll);
        gtk_layout_put(GTK_LAYOUT(w), sheet->bar, 0, 0);
        gtk_widget_add_events(w, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
        g_signal_connect(w, "scroll-event", G_CALLBACK(wheel_wall), sheet);
        g_signal_connect(sheet->scroll, "value-changed", G_CALLBACK(scroll_wall), sheet);
    }
    return w;
}

static void reflow_action(int button) {
    if (strcmp(ex_id(button), "scene-wall")) return;
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || strcmp(ex_id(i), "wall-scroll")) continue;
        Sheet *sheet = g_object_get_data(G_OBJECT(widgets[i]), "sheet");
        sheet->top = 0;
        return;
    }
}

static void flow_tick(void) {
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !GTK_IS_LAYOUT(widgets[i]) || !ex_visible(i)) continue;
        Sheet *sheet = g_object_get_data(G_OBJECT(widgets[i]), "sheet");
        if (!strcmp(ex_id(i), "balls-page")) {
            for (int j = i + 1; j < sheet->end; ++j) {
                Piece *part = &sheet->pieces[j - i];
                if (!part->widget || !ex_visible(j) || !ex_absolute(j)) continue;
                int x = pixels(property(j, "left")), y = pixels(property(j, "top"));
                if (x == part->x && y == part->y) continue;
                paper_layout(sheet);
                break;
            }
        } else if (!strcmp(ex_id(i), "ascii-art")) {
            for (int j = i + 1; j < sheet->end; ++j) {
                GtkWidget *w = sheet->pieces[j - i].widget;
                if (!w || !ex_visible(j)) continue;
                AtkObject *a = gtk_widget_get_accessible(w);
                if (g_strcmp0(atk_object_get_name(a), ex_text(j))) {
                    atk_object_set_name(a, ex_text(j));
                    gtk_widget_queue_draw(w);
                }
            }
        }
    }
}

static void flow_update(GtkWidget *w, int i) {
    if (page.contact >= 0 && !ex_visible(page.contact)) page.contact = -1;
    if (GTK_IS_LAYOUT(w)) {
        Sheet *sheet = g_object_get_data(G_OBJECT(w), "sheet");
        if (ex_visible(i)) paper_layout(sheet);
        else sheet->top = 0;
        return;
    }
    if (!ex_visible(i)) return;
    if (ex_width(i)) gtk_widget_set_size_request(w, ex_width(i), -1);
    if (GTK_IS_LABEL(w)) {
        int parent = ex_parent(i);
        if (ex_flex(i) || (ex_kind(parent) == EX_COLUMN && ex_width(parent)))
            gtk_label_set_max_width_chars(GTK_LABEL(w), 1);
        if (ex_kind(parent) == EX_BUTTON) gtk_label_set_line_wrap(GTK_LABEL(w), FALSE);
        PangoAttrList *attrs = flow_style(i);
        gtk_label_set_attributes(GTK_LABEL(w), attrs);
        pango_attr_list_unref(attrs);
    }
    if (!i) {
        gtk_widget_set_vexpand(w, TRUE);
        gtk_widget_set_valign(w, GTK_ALIGN_FILL);
    }
}
