// Local font bindings and flex alignment for the phone-sized type specimen.
#include "gtk-fonts.h"

static char **tour_paths, **tour_families;

static const char *tour_family(int i) {
    while (i >= 0 && !*property(i, "font-family")) i = ex_parent(i);
    const char *name = property(i, "font-family");
    for (int j = 0; j < ex_face_count(); ++j)
        if (!strcmp(name, ex_face_name(j))) return tour_families[j];
    return "Sans";
}

static bool start_tour(GtkWidget *window) {
    int count = ex_face_count();
    tour_paths = g_new0(char *, count);
    tour_families = g_new0(char *, count);
    for (int j = 0; j < count; ++j) {
        if (!register_face(j, &tour_paths[j])) return false;
        int first = 0;
        while (first < j && strcmp(ex_face_name(j), ex_face_name(first))) ++first;
        tour_families[j] = g_strdup_printf("Exact Embedded %d", first);
    }
    // The Contract can alias the internal family of a TTF. Register private
    // family names to disambiguate even if a system font has the same name.
    FcFontSet *set = FcConfigGetFonts(NULL, FcSetApplication);
    for (int n = 0; set && n < set->nfont; ++n) {
        FcPattern *face = set->fonts[n];
        FcChar8 *file;
        if (FcPatternGetString(face, FC_FILE, 0, &file) != FcResultMatch) continue;
        for (int j = 0; j < count; ++j) {
            if (strcmp((char *)file, tour_paths[j])) continue;
            FcPatternDel(face, FC_FAMILY);
            FcPatternAddString(face, FC_FAMILY, (FcChar8 *)tour_families[j]);
            FcPatternDel(face, FC_WEIGHT);
            FcPatternAddInteger(face, FC_WEIGHT, FcWeightFromOpenType(ex_face_weight(j)));
            FcPatternDel(face, FC_SLANT);
            FcPatternAddInteger(face, FC_SLANT, ex_face_italic(j) ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
        }
    }
    pango_font_map_changed(pango_cairo_font_map_get_default());
    gtk_window_set_default_size(GTK_WINDOW(window), 402, 874);
    GtkCssProvider *theme = gtk_css_provider_new();
    const char *rules =
        ".exact .tour-button {padding:0; border:none; min-width:0; min-height:0;"
        " background:transparent; color:inherit; border-radius:0; font-weight:normal;}"
        ".exact .tour-button:active {opacity:.72;}"
        ".exact .tour-entry {padding:0; border:none; min-width:0; min-height:0; background:transparent;}"
        ".exact .tour-date {padding:0 4px; min-height:28px; border-color:transparent;}"
        ".exact viewport {background:transparent;}"
        ".exact .tour-dark combobox button, .exact .tour-dark .tour-date {background:#232323; color:#fff;}"
        ".exact .tour-dark combobox button {border-color:#aaaaaa;}"
        ".exact .tour-dark .tour-entry {background:transparent; color:#fff;}";
    gtk_css_provider_load_from_data(theme, rules, -1, NULL);
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window), GTK_STYLE_PROVIDER(theme),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(theme);
    return true;
}

static void stop_tour(void) {
    for (int j = 0; j < ex_face_count(); ++j) {
        unregister_face(tour_paths[j]);
        g_free(tour_families[j]);
    }
    g_free(tour_paths);
    g_free(tour_families);
}

static void tour_scale(GtkRange *range, gpointer data) {
    if (rendering) return;
    char value[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(value, sizeof value, "%.6g", gtk_range_get_value(range));
    ex_input(GPOINTER_TO_INT(data), value);
    refresh();
}

static void tour_selected(GtkComboBox *combo, gpointer data) {
    if (rendering) return;
    const char *value = gtk_combo_box_get_active_id(combo);
    if (value && ex_input(GPOINTER_TO_INT(data), value)) refresh();
}

static gboolean tour_arrow(GtkRange *range, GdkEventKey *event, gpointer data) {
    (void)data;
    if (event->state & gtk_accelerator_get_default_mod_mask()) return FALSE;
    if (event->keyval != GDK_KEY_Left && event->keyval != GDK_KEY_Right) return FALSE;
    double step = gtk_adjustment_get_step_increment(gtk_range_get_adjustment(range));
    if (gtk_widget_get_direction(GTK_WIDGET(range)) == GTK_TEXT_DIR_RTL) step = -step;
    gtk_range_set_value(range, gtk_range_get_value(range) + (event->keyval == GDK_KEY_Left ? -step : step));
    return TRUE;
}

static GtkWidget *tour_slider(int i) {
    double step = number(property(i, "step"), 1);
    GtkWidget *w = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
        number(property(i, "min"), 0), number(property(i, "max"), 100), step);
    gtk_range_set_increments(GTK_RANGE(w), step, step * 10);
    gtk_scale_set_draw_value(GTK_SCALE(w), FALSE);
    g_signal_connect(w, "key-press-event", G_CALLBACK(tour_arrow), NULL);
    g_signal_connect(w, "value-changed", G_CALLBACK(tour_scale), GINT_TO_POINTER(i));
    return w;
}

static void tour_submit(GtkEntry *entry, gpointer data) {
    (void)entry;
    if (!rendering && ex_submit(GPOINTER_TO_INT(data))) refresh();
}

static void update_tour(GtkWidget *w, int i) {
    if (!ex_visible(i)) return;
    if (!i) {
        GtkStyleContext *context = gtk_widget_get_style_context(w);
        if (ex_dark(i, system_dark)) gtk_style_context_add_class(context, "tour-dark");
        else gtk_style_context_remove_class(context, "tour-dark");
    }
    if (GTK_IS_RANGE(w)) {
        gtk_range_set_value(GTK_RANGE(w), number(property(i, "value"), 0));
        return;
    }
    if (!GTK_IS_LABEL(w) && !GTK_IS_ENTRY(w)) return;
    double size = number(property(i, "font-size"), ex_font_size(i));
    if (size <= 0) size = MAX(1, ex_font_size(0));
    int pixels_size = (int)round(size * PANGO_SCALE);
    if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "tour-font-size")) == pixels_size) return;
    g_object_set_data(G_OBJECT(w), "tour-font-size", GINT_TO_POINTER(pixels_size));
    int weight = number(property(i, "font-weight"), 400);
    PangoAttrList *font = pango_attr_list_new();
    pango_attr_list_insert(font, pango_attr_family_new(tour_family(i)));
    pango_attr_list_insert(font, pango_attr_size_new_absolute(pixels_size));
    pango_attr_list_insert(font, pango_attr_weight_new(weight));
    if (!strcmp(property(i, "font-style"), "italic"))
        pango_attr_list_insert(font, pango_attr_style_new(PANGO_STYLE_ITALIC));
    double tracking = number(property(i, "letter-spacing"), 0);
    if (tracking) pango_attr_list_insert(font, pango_attr_letter_spacing_new(tracking * PANGO_SCALE));
#if PANGO_VERSION_CHECK(1, 50, 0)
    double line = number(property(i, "line-height"), 0);
    if (line > 0) {
        if (!g_str_has_suffix(property(i, "line-height"), "px")) line *= size;
        pango_attr_list_insert(font, pango_attr_line_height_new_absolute((int)round(line * PANGO_SCALE)));
    }
#endif
    if (GTK_IS_LABEL(w)) gtk_label_set_attributes(GTK_LABEL(w), font);
    else gtk_entry_set_attributes(GTK_ENTRY(w), font);
    pango_attr_list_unref(font);
}

static bool tour_row(int i) {
    return ex_kind(i) == EX_ROW || !strcmp(property(i, "flex-direction"), "row");
}

// GTK 3 has no combined civil-date/time field. Keep the authored ISO
// value editable and offer the native calendar and hour/minute spinners.
typedef struct {
    GtkEntry *entry;
    GtkCalendar *calendar;
    GtkSpinButton *hour, *minute;
    GtkWidget *popup;
    int node;
} TourPicker;

static bool tour_date_valid(int i, const char *value) {
    const char *type = property(i, "type");
    bool date = !strcmp(type, "date") || !strcmp(type, "datetime-local");
    bool time = !strcmp(type, "time") || !strcmp(type, "datetime-local");
    if (!*value || (!date && !time)) return true;
    if (strlen(value) != (size_t)(date ? time ? 16 : 10 : 5)) return false;
    for (int k = 0; value[k]; ++k) {
        if (date && (k == 4 || k == 7)) {
            if (value[k] != '-') return false;
        } else if (k == 10) {
            if (value[k] != 'T') return false;
        } else if (time && k == (date ? 13 : 2)) {
            if (value[k] != ':') return false;
        } else if (!g_ascii_isdigit(value[k])) return false;
    }
    if (date && !g_date_valid_dmy(atoi(value + 8), atoi(value + 5), atoi(value))) return false;
    if (time) {
        const char *t = date ? value + 11 : value;
        if (atoi(t) > 23 || atoi(t + 3) > 59) return false;
    }
    return true;
}

static void accept_date(GtkButton *button, gpointer data) {
    (void)button;
    TourPicker *picker = data;
    char value[32] = {0};
    if (picker->calendar) {
        guint year, month, day;
        gtk_calendar_get_date(picker->calendar, &year, &month, &day);
        g_snprintf(value, sizeof value, "%04u-%02u-%02u", year, month + 1, day);
    }
    if (picker->hour) {
        int offset = strlen(value);
        g_snprintf(value + offset, sizeof value - offset, "%s%02d:%02d", offset ? "T" : "",
            gtk_spin_button_get_value_as_int(picker->hour), gtk_spin_button_get_value_as_int(picker->minute));
    }
    if (tour_date_valid(picker->node, value)) {
        gtk_entry_set_text(picker->entry, value);
        g_signal_emit_by_name(picker->entry, "activate");
    }
    gtk_popover_popdown(GTK_POPOVER(picker->popup));
}

static void open_date(GtkEntry *entry, GtkEntryIconPosition icon, GdkEvent *event, gpointer data) {
    (void)icon;
    (void)event;
    int i = GPOINTER_TO_INT(data);
    TourPicker *picker = g_new0(TourPicker, 1);
    picker->entry = entry;
    picker->node = i;
    picker->popup = gtk_popover_new(GTK_WIDGET(entry));
    g_object_set_data_full(G_OBJECT(picker->popup), "picker", picker, g_free);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_container_add(GTK_CONTAINER(picker->popup), box);
    const char *value = ex_text(i), *type = property(i, "type");
    if (!tour_date_valid(i, value)) value = "";
    if (strcmp(type, "time")) {
        picker->calendar = GTK_CALENDAR(gtk_calendar_new());
        gtk_container_add(GTK_CONTAINER(box), GTK_WIDGET(picker->calendar));
        if (*value) {
            gtk_calendar_select_month(picker->calendar, atoi(value + 5) - 1, atoi(value));
            gtk_calendar_select_day(picker->calendar, atoi(value + 8));
            value += MIN(strlen(value), (size_t)11);
        }
    }
    if (strcmp(type, "date")) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_widget_set_halign(row, GTK_ALIGN_CENTER);
        picker->hour = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(0, 23, 1));
        picker->minute = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(0, 59, 1));
        if (*value) {
            gtk_spin_button_set_value(picker->hour, atoi(value));
            gtk_spin_button_set_value(picker->minute, atoi(value + 3));
        }
        gtk_container_add(GTK_CONTAINER(row), GTK_WIDGET(picker->hour));
        gtk_container_add(GTK_CONTAINER(row), gtk_label_new(":"));
        gtk_container_add(GTK_CONTAINER(row), GTK_WIDGET(picker->minute));
        gtk_container_add(GTK_CONTAINER(box), row);
    }
    GtkWidget *done = gtk_button_new_with_label("Done");
    gtk_container_add(GTK_CONTAINER(box), done);
    g_signal_connect(done, "clicked", G_CALLBACK(accept_date), picker);
    g_signal_connect(picker->popup, "closed", G_CALLBACK(gtk_widget_destroy), NULL);
    gtk_widget_show_all(picker->popup);
    gtk_popover_popup(GTK_POPOVER(picker->popup));
}

static void tour_wrap(GtkWidget *row, GtkAllocation *size, gpointer data) {
    (void)row;
    GtkLabel *label = GTK_LABEL(data);
    int p = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(label), "tour-parent"));
    double width = size->width * number(property(p, "max-width"), 100) / 100;
    width -= pixels(property(p, "padding-left")) + pixels(property(p, "padding-right"));
    int chars = MAX(1, (int)(width / 9));
    if (gtk_label_get_max_width_chars(label) != chars) gtk_label_set_max_width_chars(label, chars);
}

static void tour_layout(GtkWidget *w, int i) {
    int width = MAX(ex_width(i), pixels(property(i, "min-width")));
    int height = MAX(ex_height(i), pixels(property(i, "min-height")));
    if (width || height) gtk_widget_set_size_request(w, width ? width : -1, height ? height : -1);
    gtk_widget_set_margin_start(w, pixels(property(i, "margin-left")));
    gtk_widget_set_margin_end(w, pixels(property(i, "margin-right")));
    gtk_widget_set_margin_bottom(w, pixels(property(i, "margin-bottom")));
    if (GTK_IS_ENTRY(w)) {
        const char *type = property(i, "type");
        bool date = !strcmp(type, "date"), time = !strcmp(type, "time");
        if (date || time || !strcmp(type, "datetime-local")) {
            gtk_entry_set_width_chars(GTK_ENTRY(w), time ? 5 : date ? 10 : 16);
            gtk_entry_set_max_length(GTK_ENTRY(w), time ? 5 : date ? 10 : 16);
            gtk_entry_set_alignment(GTK_ENTRY(w), 1);
            gtk_entry_set_icon_from_icon_name(GTK_ENTRY(w), GTK_ENTRY_ICON_SECONDARY,
                time ? "alarm-symbolic" : "x-office-calendar-symbolic");
            g_signal_connect(w, "icon-press", G_CALLBACK(open_date), GINT_TO_POINTER(i));
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "tour-date");
        } else {
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "tour-entry");
            g_signal_connect(w, "activate", G_CALLBACK(tour_submit), GINT_TO_POINTER(i));
        }
    }
    if (GTK_IS_BUTTON(w) && ex_rich_button(i)) {
        GtkWidget *content = gtk_bin_get_child(GTK_BIN(w));
        gtk_style_context_add_class(gtk_widget_get_style_context(w), "tour-button");
        gtk_orientable_set_orientation(GTK_ORIENTABLE(content),
            tour_row(i) ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL);
        gtk_widget_set_halign(content, GTK_ALIGN_FILL);
        gtk_widget_set_valign(content, GTK_ALIGN_FILL);
    }
    if (GTK_IS_LABEL(w)) {
        int lines = pixels(property(i, "line-clamp"));
        if (lines > 0) {
            gtk_label_set_ellipsize(GTK_LABEL(w), PANGO_ELLIPSIZE_END);
            gtk_label_set_lines(GTK_LABEL(w), lines);
        }
        const char *alignment = property(i, "text-align");
        gtk_label_set_xalign(GTK_LABEL(w), !strcmp(alignment, "center") ? .5 :
            !strcmp(alignment, "right") ? 1 : 0);
        gtk_label_set_yalign(GTK_LABEL(w), .5);
        if (!strcmp(alignment, "center")) gtk_label_set_justify(GTK_LABEL(w), GTK_JUSTIFY_CENTER);
    }
    int p = ex_parent(i);
    if (p < 0) return;
    const char *align = property(i, "align-self");
    if (!*align) align = property(p, "align-items");
    GtkAlign value = !strcmp(align, "center") ? GTK_ALIGN_CENTER :
        !strcmp(align, "flex-end") ? GTK_ALIGN_END :
        !strcmp(align, "flex-start") ? GTK_ALIGN_START : GTK_ALIGN_FILL;
    if (tour_row(p)) {
        gtk_widget_set_halign(w, GTK_ALIGN_FILL);
        gtk_widget_set_valign(w, value);
    } else if (!ex_full_width(i)) gtk_widget_set_halign(w, width && value == GTK_ALIGN_FILL ? GTK_ALIGN_START : value);
    if (*property(p, "max-width") && GTK_IS_LABEL(w)) {
        g_object_set_data(G_OBJECT(w), "tour-parent", GINT_TO_POINTER(p));
        gtk_label_set_max_width_chars(GTK_LABEL(w), 28);
        g_signal_connect_object(widgets[ex_parent(p)], "size-allocate", G_CALLBACK(tour_wrap), w, G_CONNECT_AFTER);
    }
}

static void tour_spacer(GtkBox *box) {
    gtk_box_pack_start(box, gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TRUE, TRUE, 0);
}

static void pack_tour(GtkBox *box, GtkWidget *w, int i, int p) {
    const char *justify = property(p, "justify-content");
    bool first = i == p + 1, flex = ex_flex(i) || ex_absolute(i);
    bool center = !strcmp(justify, "center"), end = !strcmp(justify, "flex-end");
    bool around = !strcmp(justify, "space-around"), between = !strcmp(justify, "space-between");
    bool last = true, grows = false;
    if (center || around || between || end)
        for (int j = p + 1; j < ex_count() && ex_parent(j) >= p; ++j) {
            if (ex_parent(j) != p) continue;
            if (j > i) last = false;
            if (ex_flex(j)) grows = true;
        }
    if (!grows && ((first && (center || end)) || (!first && between) || around)) tour_spacer(box);
    gtk_box_pack_start(box, w, flex, TRUE, 0);
    if (!grows && ((last && center) || around)) tour_spacer(box);
}
