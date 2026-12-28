#if (defined(EX_PERSIST_HOST) || defined(EX_LISTEN_HOST) || defined(EX_LIVE_LIST_HOST) || defined(EX_STOCK_HOST) || defined(EX_PLAYER_HOST) || defined(EX_FIELDBOOK_HOST) || defined(EX_FILES_HOST) || defined(EX_SHEET_HOST)) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "exact.h"
#include <gtk/gtk.h>
#include <string.h>
#if defined(EX_PERSIST_HOST) || defined(EX_MODERN_HOST)
#define EX_CONFIG
#include <app.h>
#undef EX_CONFIG
#endif
#ifdef EX_PERSIST_HOST
#include "gtk-persist.h"
#endif
#include "gtk-theme.h"
#include "gtk-charts.h"

static GtkWidget **widgets;
static gboolean rendering;
static GtkWidget *overlay, *shade;
static int presented = -1;
static void refresh(void);
static void mount_widgets(GtkWidget *scroll);
#ifdef EX_STREAM_HOST
#include "gtk-stream.h"
#endif
#ifdef EX_VIDEO_HOST
#include "gtk-video.h"
#endif
#ifdef EX_MOTION_HOST
#include "gtk-motion.h"
#include "gtk-svg.h"
#endif

#ifdef EX_LISTEN_HOST
#include "gtk-listen.h"
#endif

#ifdef EX_HTTP_HOST
#include "gtk-http.h"
#endif

static void set_id(GtkWidget *w, const char *id);
#ifdef EX_MAP_HOST
#include "gtk-map.h"
#endif
#ifdef EX_FLOW_HOST
#include "gtk-flow.h"
#endif

#include "gtk-timers.h"

static void set_id(GtkWidget *w, const char *id) {
    if (!w) return;
    const char *previous = gtk_buildable_get_name(GTK_BUILDABLE(w));
    if (strcmp(previous ? previous : "", id))
        gtk_buildable_set_name(GTK_BUILDABLE(w), id);
}

// GTK always selects one button in a group. Keep an unmounted member
// for an unchecked radio or a group without a current selection.
static GtkWidget *radio_button(int i, bool segment) {
    GtkWidget *none = NULL;
    for (int j = i - 1; j >= 0 && !none; --j) {
        if (!GTK_IS_RADIO_BUTTON(widgets[j])) continue;
        if (segment ? ex_kind(j) == EX_BUTTON && ex_parent(j) == ex_parent(i)
                    : ex_radio(j) && *ex_name(i) && !strcmp(ex_name(j), ex_name(i)))
            none = g_object_get_data(G_OBJECT(widgets[j]), "unchecked");
    }
    if (!none) none = gtk_radio_button_new(NULL);
    GtkWidget *w = gtk_radio_button_new_from_widget(GTK_RADIO_BUTTON(none));
    g_object_set_data_full(G_OBJECT(w), "unchecked", g_object_ref_sink(none), g_object_unref);
    if (segment) gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(w), FALSE);
    return w;
}

static void check_radio(GtkWidget *w, int checked) {
    if (checked)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), TRUE);
    else if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w))) {
        GtkWidget *none = g_object_get_data(G_OBJECT(w), "unchecked");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(none), TRUE);
    }
}

// Stroke the 24-unit symbol paths from kernel/tables/schema.json in the current ink.
static gboolean draw_symbol(GtkWidget *w, cairo_t *cr, gpointer data) {
    const char *source = ex_icon(GPOINTER_TO_INT(data));
    GtkStyleContext *context = gtk_widget_get_style_context(w);
    GdkRGBA color;
    gtk_style_context_get_color(context, gtk_style_context_get_state(context), &color);
    gdk_cairo_set_source_rgba(cr, &color);
    cairo_scale(cr, gtk_widget_get_allocated_width(w) / 24., gtk_widget_get_allocated_height(w) / 24.);
    cairo_set_line_width(cr, 2);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
#ifdef EX_DUO_HOST
    if (duo_symbol(cr, source)) return TRUE;
#endif
    if (!strcmp(source, "symbol:add")) {
        cairo_move_to(cr, 12, 5);
        cairo_line_to(cr, 12, 19);
        cairo_move_to(cr, 5, 12);
        cairo_line_to(cr, 19, 12);
    } else if (!strcmp(source, "symbol:more")) {
        for (int x = 5; x <= 19; x += 7) {
            cairo_arc(cr, x, 12, 1.8, 0, 2 * G_PI);
            cairo_fill(cr);
        }
    } else if (!strcmp(source, "symbol:pencil")) {
        cairo_move_to(cr, 4, 20);
        cairo_line_to(cr, 5, 15);
        cairo_line_to(cr, 16, 4);
        cairo_line_to(cr, 20, 8);
        cairo_line_to(cr, 9, 19);
        cairo_close_path(cr);
        cairo_move_to(cr, 14, 6);
        cairo_line_to(cr, 18, 10);
    } else if (!strcmp(source, "symbol:home")) {
        cairo_move_to(cr, 3, 10);
        cairo_line_to(cr, 12, 3);
        cairo_line_to(cr, 21, 10);
        cairo_move_to(cr, 5, 9);
        cairo_line_to(cr, 5, 21);
        cairo_line_to(cr, 10, 21);
        cairo_line_to(cr, 10, 14);
        cairo_line_to(cr, 14, 14);
        cairo_line_to(cr, 14, 21);
        cairo_line_to(cr, 19, 21);
        cairo_line_to(cr, 19, 9);
    } else if (!strcmp(source, "symbol:star") || !strcmp(source, "symbol:sf/star") || !strcmp(source, "symbol:sf/star.fill")) {
        static const double points[][2] = {{12,3.5},{14.6,8.8},{20.5,9.7},{16.2,13.8},{17.2,19.6},
                                           {12,16.9},{6.8,19.6},{7.8,13.8},{3.5,9.7},{9.4,8.8}};
        for (size_t i = 0; i < G_N_ELEMENTS(points); ++i)
            cairo_line_to(cr, points[i][0], points[i][1]);
        cairo_close_path(cr);
        if (g_str_has_suffix(source, ".fill")) cairo_fill(cr);
    } else if (!strcmp(source, "symbol:sf/checkmark.circle")) {
        cairo_arc(cr, 12, 12, 9, 0, 2 * G_PI);
        cairo_close_path(cr);
        cairo_move_to(cr, 8, 12);
        cairo_line_to(cr, 11, 15);
        cairo_line_to(cr, 16, 9);
    } else if (!strcmp(source, "symbol:settings")) {
        static const int points[][2] = {{9,3},{15,3},{15,6},{18,8},{21,7},{22,12},{19,14},{19,17},
                                        {15,20},{12,18},{9,20},{5,17},{5,14},{2,12},{3,7},{6,8},{9,6}};
        for (size_t i = 0; i < G_N_ELEMENTS(points); ++i)
            cairo_line_to(cr, points[i][0], points[i][1]);
        cairo_close_path(cr);
        cairo_new_sub_path(cr);
        cairo_arc(cr, 12, 12, 3, 0, 2 * G_PI);
    }
    cairo_stroke(cr);
    return TRUE;
}

static void add_icon(GtkWidget *button, int i, bool tab, GtkWidget *icon) {
    GtkWidget *face = gtk_box_new(tab ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, tab ? 2 : 8);
    gtk_widget_set_halign(face, icon ? GTK_ALIGN_START : GTK_ALIGN_CENTER);
    gtk_widget_set_valign(face, GTK_ALIGN_CENTER);
    if (!icon) {
        icon = gtk_drawing_area_new();
        int size = tab ? 22 : 24;
        gtk_widget_set_size_request(icon, size, size);
        g_signal_connect(icon, "draw", G_CALLBACK(draw_symbol), GINT_TO_POINTER(i));
    }
    gtk_widget_set_halign(icon, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    atk_object_set_role(gtk_widget_get_accessible(icon), ATK_ROLE_REDUNDANT_OBJECT);
    gtk_container_add(GTK_CONTAINER(face), icon);
    GtkWidget *caption = gtk_label_new(NULL);
    gtk_container_add(GTK_CONTAINER(face), caption);
    gtk_container_add(GTK_CONTAINER(button), face);
    g_object_set_data(G_OBJECT(button), "caption", caption);
}

static void update_tab(GtkWidget *w, int i) {
    bool selected = ex_selected(i);
    if (selected != gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w))) {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), selected);
        atk_object_notify_state_change(gtk_widget_get_accessible(w), ATK_STATE_SELECTED, selected);
    }
    gtk_widget_set_can_focus(w, selected);
    const char *controls = ex_controls(i);
    GtkWidget *old = g_object_get_data(G_OBJECT(w), "panel");
    if (old && *controls && !g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(old)), controls))
        return;
    AtkObject *tab = gtk_widget_get_accessible(w);
    if (old) {
        atk_object_remove_relationship(tab, ATK_RELATION_CONTROLLER_FOR, gtk_widget_get_accessible(old));
        g_object_set_data(G_OBJECT(w), "panel", NULL);
    }
    if (*controls) {
        for (int j = 0; j < ex_count(); ++j) {
            if (widgets[j] && !strcmp(ex_dom_id(j), controls)) {
                atk_object_add_relationship(tab, ATK_RELATION_CONTROLLER_FOR, gtk_widget_get_accessible(widgets[j]));
                g_object_set_data(G_OBJECT(w), "panel", widgets[j]);
                break;
            }
        }
    }
}

#include "gtk-buttons.h"

static char *buffer_text(GtkTextBuffer *buffer) {
    GtkTextIter begin, end;
    gtk_text_buffer_get_bounds(buffer, &begin, &end);
    return gtk_text_buffer_get_text(buffer, &begin, &end, TRUE);
}

// The options are rows of the native combo box, not separate GTK controls.
static void update_options(GtkComboBoxText *combo, int i) {
#if defined(EX_TYPE_TOUR_HOST) || defined(EX_VIDEO_HOST)
    if (gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) >= 0) {
        if (g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo)), ex_text(i)))
            gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), ex_text(i));
        return;
    }
#endif
    char *selected = g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo)));
    gtk_combo_box_text_remove_all(combo);
    for (int j = i + 1; j < ex_count() && ex_parent(j) == i; ++j) {
        if (ex_visible(j)) gtk_combo_box_text_append(combo, ex_option(j), ex_text(j));
    }
    if (!selected || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), selected))
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);
    g_free(selected);
}

#ifdef EX_MODERN_HOST
#include "gtk-adapters.h"
#include "gtk-modern.h"
#endif

// Keep modal pages mounted over the previous route. Each has an independent
// viewport, so scrolling a sheet cannot displace the page or its header.
static gboolean position_layer(GtkOverlay *host, GtkWidget *frame, GdkRectangle *rect, gpointer data) {
    (void)data;
    GtkWidget *body = g_object_get_data(G_OBJECT(frame), "body");
    if (!body) return FALSE;
    int width = gtk_widget_get_allocated_width(GTK_WIDGET(host));
    int height = gtk_widget_get_allocated_height(GTK_WIDGET(host));
    GtkStyleContext *context = gtk_widget_get_style_context(frame);
    // Neutral sheet dimensions from kernel/tables/schema.json.
    *rect = (GdkRectangle){0, 0, width, height};
#ifdef EX_MODERN_HOST
    if (gtk_style_context_has_class(context, "cover")) return TRUE;
    if (!gtk_style_context_has_class(context, "dialog") && modern_detent(body, rect)) return TRUE;
#endif
    if (gtk_style_context_has_class(context, "dialog")) {
        rect->width = CLAMP(width - 32, 1, 416);
#ifdef EX_MODERN_HOST
        if (ex_width(ex_dialog())) rect->width = MIN(rect->width, ex_width(ex_dialog()));
#endif
        int natural;
        gtk_widget_get_preferred_height_for_width(body, rect->width, NULL, &natural);
        rect->height = CLAMP(natural, 1, MAX(height - 32, 1));
    } else if (width >= 840) {
        rect->width = 560;
        rect->height = CLAMP(height - 128, 1, 720);
        gtk_style_context_add_class(context, "wide");
    } else {
        gtk_style_context_remove_class(context, "wide");
        rect->y = MIN(12, height - 1);
        rect->height -= rect->y;
        return TRUE;
    }
    rect->x = (width - rect->width) / 2;
    rect->y = (height - rect->height) / 2;
    return TRUE;
}

static bool is_layer(int i) {
#ifdef EX_MODERN_HOST
    if (modern_cover(i)) return true;
#endif
    return !strcmp(ex_tag(i), "dialog") || !strcmp(property(i, "navigationPresentation"), "modal");
}

static void add_layer(GtkWidget *body, int i) {
    GtkWidget *frame = gtk_scrolled_window_new(NULL, NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(frame),
                                !strcmp(ex_tag(i), "dialog") ? "dialog" : "sheet");
#ifdef EX_MODERN_HOST
    if (modern_cover(i)) gtk_style_context_add_class(gtk_widget_get_style_context(frame), "cover");
#endif
    gtk_container_add(GTK_CONTAINER(frame), body);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), frame);
    atk_object_set_role(gtk_widget_get_accessible(body), ATK_ROLE_DIALOG);
    g_object_set_data(G_OBJECT(body), "frame", frame);
    g_object_set_data(G_OBJECT(frame), "body", body);
}

// The foreground dialog, sheet or cover is shared by all accessibility
// checks for this render. Finding it for every widget costs two tree walks
// per control on a screen with modal routes.
static int top_layer(void) {
    if (!overlay) return -1;
    int top = ex_dialog() >= 0 ? ex_dialog() : ex_modal();
#ifdef EX_MODERN_HOST
    if (top < 0)
        for (int i = 0; i < ex_count(); ++i)
            if (ex_visible(i) && modern_cover(i)) top = i;
#endif
    return top;
}

static void update_layers(int top) {
    if (!overlay || top == presented) return;
    GtkWidget *window = gtk_widget_get_toplevel(overlay);
    GtkWidget *focus = NULL;
    if (presented >= 0 && !ex_visible(presented))
        focus = g_object_get_data(G_OBJECT(widgets[presented]), "return-focus");
    else if (top >= 0)
        g_object_set_data(G_OBJECT(widgets[top]), "return-focus", gtk_window_get_focus(GTK_WINDOW(window)));
    gtk_widget_set_sensitive(gtk_bin_get_child(GTK_BIN(overlay)), top < 0);
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !is_layer(i)) continue;
        GtkWidget *frame = g_object_get_data(G_OBJECT(widgets[i]), "frame");
        gtk_widget_set_sensitive(frame, i == top);
        atk_object_notify_state_change(gtk_widget_get_accessible(widgets[i]), ATK_STATE_MODAL, i == top);
    }
    gtk_widget_set_visible(shade, top >= 0);
    if (top >= 0) {
        GtkWidget *frame = g_object_get_data(G_OBJECT(widgets[top]), "frame");
        gtk_overlay_reorder_overlay(GTK_OVERLAY(overlay), shade, -1);
        gtk_overlay_reorder_overlay(GTK_OVERLAY(overlay), frame, -1);
    }
    if (focus && gtk_widget_is_sensitive(focus) && gtk_widget_is_visible(focus))
        gtk_widget_grab_focus(focus);
    else if (top >= 0)
        gtk_widget_child_focus(widgets[top], GTK_DIR_TAB_FORWARD);
    presented = top;
}

#if defined(EX_SURFACES_HOST) || defined(EX_DUO_HOST)
#include "gtk-popovers.h"
#endif
#ifdef EX_SURFACES_HOST
#include "gtk-surfaces.h"
#endif
#ifdef EX_TYPE_TOUR_HOST
#include "gtk-tour.h"
#endif
#ifdef EX_CANVAS_HOST
#include "gtk-canvas.h"
#endif
#ifdef EX_HISTORY_HOST
static GtkWidget *make_widget(int i);
static GtkWidget *layout_widget(int i, GtkWidget *w);
#include "gtk-history.h"
#ifdef EX_LIVE_LIST_HOST
#include "gtk-store.h"
#endif
#elif defined(EX_LIST_HOST)
#include "gtk-lists.h"
#endif
#ifdef EX_SHARED_HOST
#include "gtk-shared.h"
#endif

// The contacts and calendar packages have no Linux implementation. Their
// Linux restrictions override availability and access, retaining the
// default permission state. Unsupported reads and sends settle as errors.
static void local_services(void) {
    const char *status = "{\"available\":false,\"state\":\"prompt\",\"access\":\"unknown\",\"editor\":false}";
    for (int i = 0; i < ex_service_count(); ++i) {
        int token = ex_service_token(i);
        if (token <= 0) continue;
        const char *name = ex_service_name(i);
        if (!strcmp(name, "contactsStatus") || !strcmp(name, "calendarStatus"))
            ex_service_reply(i, token, status, strlen(status));
        else if (!strcmp(name, "queryContacts") || !strcmp(name, "selectContacts") ||
                 !strcmp(name, "calendars") || !strcmp(name, "calendarEvents") ||
                 !strcmp(name, "saveEvent") || !strcmp(name, "showEventEditor") ||
                 !strcmp(name, "requestFullCalendarAccess"))
            ex_service_reply(i, token, NULL, 0);
    }
}

static void refresh(void) {
    rendering = TRUE;
    local_services();
#ifdef EX_MODERN_HOST
    sync_window_back();
    modern_identity();
    module_actions();
#ifdef EX_DUO_HOST
    mount_widgets(NULL);
#endif
#endif
#ifdef EX_STREAM_HOST
    update_streams();
#endif
#ifdef EX_LISTEN_HOST
    update_listener();
#endif
    // packages/geolocation has no Linux provider. The resource starts at
    // the module's default status and its position substitute fails.
    int ticket = ex_geo_token();
    if (ticket > 0) ex_geo_reply(ticket, 0, 0, "POSITION_UNAVAILABLE");
    int layer = top_layer();
    for (int i = 0; i < ex_count(); ++i) {
        GtkWidget *w = widgets[i];
        if (!w) continue;
#ifdef EX_DUO_HOST
        if (!ex_visible(i) && !gtk_widget_get_visible(w)) continue;
#endif
        const char *label = ex_label(i);
        const char *text = ex_text(i);
        set_id(w, *ex_id(i) ? ex_id(i) : ex_dom_id(i));
#ifdef EX_HISTORY_HOST
        if (ex_list_end(i)) update_history(w);
#elif defined(EX_LIST_HOST)
        if (ex_list_end(i)) update_list(w, i);
#endif
#ifdef EX_MOTION_HOST
        if (g_object_get_data(G_OBJECT(w), "drawing")) update_drawing(w);
        else if (motion_node(i)) motion_update(w);
        else
#endif
        {
#ifdef EX_REFLOW_HOST
            if (!GTK_IS_LAYOUT(w))
#endif
            if (ex_token_count() || ex_style_count(i) || *ex_color(i)) apply_theme(w, i);
            if (!strcmp(ex_tag(i), "svg") && !GTK_IS_IMAGE(w)) update_svg(w);
        }
#ifdef EX_TYPE_TOUR_HOST
        update_tour(w, i);
#endif
        switch (ex_kind(i)) {
        case EX_COLUMN:
#ifdef EX_SURFACES_HOST
            if (GTK_IS_LINK_BUTTON(w) && ex_visible(i)) {
                gtk_button_set_label(GTK_BUTTON(w), ex_text(i + 1));
                gtk_link_button_set_uri(GTK_LINK_BUTTON(w), property(i, "href"));
            }
            GtkWidget *title = g_object_get_data(G_OBJECT(w), "dialog-title");
            if (title && ex_visible(i)) gtk_label_set_text(GTK_LABEL(title), ex_label(i));
#endif
#ifdef EX_MAP_HOST
            if (!strcmp(ex_tag(i), "exact-map")) update_map(i);
#endif
#ifdef EX_CANVAS_HOST
            if (canvas_node(i)) paint_canvas(w, i);
#endif
            if (GTK_IS_COMBO_BOX_TEXT(w)) update_options(GTK_COMBO_BOX_TEXT(w), i);
            if (GTK_IS_SPINNER(w)) {
                if (ex_visible(i)) gtk_spinner_start(GTK_SPINNER(w));
                else gtk_spinner_stop(GTK_SPINNER(w));
            }
#ifdef EX_SHARED_HOST
            if (!strcmp(ex_tag(i), "image")) shared_picture(w, i);
#endif
            if (!strcmp(ex_tag(i), "header")) {
                GtkStyleContext *context = gtk_widget_get_style_context(w);
                bool bar = *ex_nav_key(ex_parent(i)) && !*property(ex_parent(i), "navigationBar");
#ifdef EX_MODERN_HOST
                if (document_layout()) bar = false;
#endif
                if (bar)
                    gtk_style_context_add_class(context, "route-header");
                else
                    gtk_style_context_remove_class(context, "route-header");
            }
            break;
        case EX_INPUT: {
            if (GTK_IS_RANGE(w)) break;
            // Writing even unchanged text resets the caret and composition.
            if (!ex_visible(i) || ex_disabled(i))
                g_object_set_data(G_OBJECT(w), "editing", NULL);
            if (GTK_IS_TEXT_VIEW(w)) {
                gtk_widget_set_visible(gtk_widget_get_parent(w), ex_visible(i));
                if (g_object_get_data(G_OBJECT(w), "editing")) break;
                GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(w));
                char *current = buffer_text(buffer);
                if (strcmp(current, text)) gtk_text_buffer_set_text(buffer, text, -1);
                g_free(current);
            } else {
                GtkEntry *entry = GTK_ENTRY(w);
                if (!g_object_get_data(G_OBJECT(w), "editing") && strcmp(gtk_entry_get_text(entry), text))
                    gtk_entry_set_text(entry, text);
                gtk_entry_set_placeholder_text(entry, ex_placeholder(i));
            }
            break;
        }
        case EX_TEXT:
            gtk_label_set_text(GTK_LABEL(w), text);
            break;
        case EX_BUTTON:
            if (!ex_rich_button(i)) update_button(w, i, text);
            break;
        case EX_TOGGLE:
            if (ex_radio(i))
                check_radio(w, ex_checked(i));
            else if (ex_switch(i))
                gtk_switch_set_active(GTK_SWITCH(w), ex_checked(i));
            else
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), ex_checked(i));
            break;
        }
#ifdef EX_MODERN_HOST
        modern_update(w, i);
#endif
        // Hidden and reused rows must lose the previous item's accessible name.
        AtkObject *accessible = gtk_widget_get_accessible(w);
        const char *fallback = ex_kind(i) == EX_INPUT ? ex_placeholder(i) : text;
        char *caption = !*label && ex_visible(i) && ex_rich_button(i) ? button_name(i) : NULL;
        if (caption) fallback = caption;
        if (GTK_IS_LINK_BUTTON(w)) fallback = ex_text(i + 1);
#ifdef EX_MODERN_HOST
        if (GTK_IS_LABEL(w)) fallback = gtk_label_get_text(GTK_LABEL(w));
        if (GTK_IS_LINK_BUTTON(w) && !inline_container(i)) fallback = caption = button_name(i);
        if ((GTK_IS_COMBO_BOX_TEXT(w) || ex_kind(i) == EX_TOGGLE) && !strcmp(ex_tag(ex_parent(i)), "label"))
            fallback = ex_text(ex_parent(i) + 1);
#endif
        const char *name = *label ? label : fallback;
#ifdef EX_MODERN_HOST
        name = module_label(w, i, name);
        if (modern_hidden(i, layer)) name = "";
#endif
        const char *previous = atk_object_get_name(accessible);
        if (strcmp(previous ? previous : "", name))
            atk_object_set_name(accessible, name);
        g_free(caption);
        gtk_widget_set_sensitive(w, !ex_disabled(i));
#ifdef EX_VIDEO_HOST
        video_layout(w, i);
        bool hidden = player.fullscreen && ex_parent(i) == 0 && i != player.node;
        gtk_widget_set_visible(w, ex_visible(i) && !hidden);
#elif defined(EX_MODERN_HOST)
        gtk_widget_set_visible(w, modern_visible(i));
#else
        gtk_widget_set_visible(w, ex_visible(i));
#endif
#ifdef EX_FLOW_HOST
        flow_update(w, i);
#endif
        if (GTK_IS_FLOW_BOX_CHILD(gtk_widget_get_parent(w)))
            gtk_widget_set_visible(gtk_widget_get_parent(w), ex_visible(i));
        GtkWidget *frame = g_object_get_data(G_OBJECT(w), "frame");
        if (frame) gtk_widget_set_visible(frame, ex_visible(i));
    }
#ifdef EX_VIDEO_HOST
    update_player();
#endif
    update_layers(layer);
#ifdef EX_SHARED_HOST
    update_shared();
#endif
    rendering = FALSE;
#ifdef EX_CANVAS_HOST
    if (capture_canvas()) refresh();
#endif
#ifdef EX_LIVE_LIST_HOST
    update_store();
#endif
#ifdef EX_PERSIST_HOST
    save_settings();
#endif
#if defined(EX_LOCAL_CHAT_HOST) || defined(EX_CHAT_HISTORY_HOST) || defined(EX_PLAYER_HOST) || defined(EX_FILES_HOST) || defined(EX_SHEET_HOST)
    chat_effects();
#endif
#ifdef EX_SURFACES_HOST
    perform_effects();
#endif
#ifdef EX_MODERN_HOST
    module_after_update();
#endif
    if (ex_take_focus()) gtk_window_present(GTK_WINDOW(gtk_widget_get_toplevel(widgets[0])));
#ifdef EX_HTTP_HOST
    start_requests();
#endif
}

static void activated(GtkWidget *w, gpointer data) {
    if (rendering) return;
#ifdef EX_FLOW_HOST
    page_time();
#endif
#ifdef EX_VIDEO_HOST
    mark_time();
#endif
    if (GTK_IS_RADIO_BUTTON(w) && !gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w))) return;
    int i = GPOINTER_TO_INT(data);
#if defined(EX_SURFACES_HOST) || defined(EX_DUO_HOST)
    if (GTK_IS_BUTTON(w)) surface_command(w, i);
#ifdef EX_DUO_HOST
    duo_sample(i);
#endif
#endif
#ifdef EX_REFLOW_HOST
    reflow_action(i);
#endif
    if (GTK_IS_TEXT_VIEW(w)) {
        char *value = buffer_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(w)));
        ex_input(i, value);
        g_free(value);
    } else if (ex_kind(i) == EX_INPUT) {
#ifdef EX_TYPE_TOUR_HOST
        if (!tour_date_valid(i, gtk_entry_get_text(GTK_ENTRY(w)))) {
            refresh();
            return;
        }
#endif
        bool accepted = ex_input(i, gtk_entry_get_text(GTK_ENTRY(w)));
#if defined(EX_SURFACES_HOST) || defined(EX_MODERN_HOST)
        // An unbound field keeps its native edit until its page disappears.
        if (!accepted && !*ex_text(i)) g_object_set_data(G_OBJECT(w), "editing", GINT_TO_POINTER(1));
#else
        (void)accepted;
#endif
    } else
        ex_press(i);
    // Also restore the last value if the runtime rejected the edit.
    refresh();
    if (!strcmp(ex_role(i), "tab") && ex_selected(i))
        gtk_widget_grab_focus(w);
}

// A tablist contributes one stop. The arrows move focus around the list.
// Pressing the focused tab runs its Contract action.
static gboolean tab_key(GtkWidget *w, GdkEventKey *event, gpointer data) {
    if (event->state & gtk_accelerator_get_default_mod_mask()) return FALSE;
    int i = GPOINTER_TO_INT(data), parent = ex_parent(i);
    int step = 1, start = i;
    switch (event->keyval) {
    case GDK_KEY_Home:
        start = -1;
        break;
    case GDK_KEY_End:
        start = ex_count();
        step = -1;
        break;
    case GDK_KEY_Left:
    case GDK_KEY_Right:
        if ((event->keyval == GDK_KEY_Left) != (gtk_widget_get_direction(w) == GTK_TEXT_DIR_RTL))
            step = -1;
        break;
    default:
        return FALSE;
    }
    for (int k = 1; k <= ex_count(); ++k) {
        int j = (start + k * step + ex_count()) % ex_count();
        if (ex_parent(j) == parent && !strcmp(ex_role(j), "tab") && ex_visible(j) && !ex_disabled(j)) {
            if (j != i) {
                gtk_widget_set_can_focus(widgets[j], TRUE);
                gtk_widget_grab_focus(widgets[j]);
                gtk_widget_set_can_focus(w, FALSE);
#ifdef EX_MODERN_HOST
                gtk_button_clicked(GTK_BUTTON(widgets[j]));
#endif
            }
            break;
        }
    }
    return TRUE;
}

static gboolean go_back(void) {
#ifdef EX_DUO_HOST
    duo_commit_search();
#endif
    if (!ex_can_back() || !ex_back()) return FALSE;
    refresh();
    return TRUE;
}

// Desktop back gestures in host/painted/src/presenter/back.rs. A key
// held through a pop must not consume a second route on autorepeat.
static gboolean navigation_key(GtkWidget *window, GdkEventKey *event, gpointer data) {
    (void)data;
#if defined(EX_SURFACES_HOST) || defined(EX_DUO_HOST)
    if (open_popover && event->type == GDK_KEY_PRESS &&
        (event->keyval == GDK_KEY_Escape || event->keyval == GDK_KEY_Back)) {
        hide_popover();
        return TRUE;
    }
#endif
    if (event->keyval != GDK_KEY_Left && event->keyval != GDK_KEY_Back &&
        event->keyval != GDK_KEY_Escape) return FALSE;
    if (event->type == GDK_KEY_RELEASE) {
        g_object_set_data(G_OBJECT(window), "back-key", NULL);
        return FALSE;
    }
    if (event->keyval == GDK_KEY_Escape && presented < 0) return FALSE;
    if (event->keyval == GDK_KEY_Left &&
        (event->state & gtk_accelerator_get_default_mod_mask()) != GDK_MOD1_MASK) return FALSE;
    if (g_object_get_data(G_OBJECT(window), "back-key")) return TRUE;
    if (!go_back()) return FALSE;
    g_object_set_data(G_OBJECT(window), "back-key", GINT_TO_POINTER(1));
    return TRUE;
}

static gboolean navigation_mouse(GtkWidget *window, GdkEventButton *event, gpointer data) {
    (void)window;
    (void)data;
    return event->button == 8 && event->type == GDK_BUTTON_PRESS && go_back();
}

static void switch_changed(GtkWidget *w, GParamSpec *property, gpointer data) {
    (void)property;
    activated(w, data);
}

// An input= binding receives each edit. A change= binding commits only
// when the user presses Enter or leaves an edited field.
static void edited(GtkEntry *entry, gpointer data) {
    (void)data;
    if (!rendering)
        g_object_set_data(G_OBJECT(entry), "editing", GINT_TO_POINTER(1));
}

static void buffer_changed(GtkTextBuffer *buffer, gpointer data) {
    (void)buffer;
    if (rendering) return;
    int i = GPOINTER_TO_INT(data);
    if (ex_commit_only(i))
        g_object_set_data(G_OBJECT(widgets[i]), "editing", GINT_TO_POINTER(1));
    else
        activated(widgets[i], data);
}

static void commit(GtkWidget *w, gpointer data) {
    if (rendering || !g_object_get_data(G_OBJECT(w), "editing")) return;
    g_object_set_data(G_OBJECT(w), "editing", NULL);
    activated(w, data);
}

static gboolean focus_out(GtkWidget *w, GdkEventFocus *event, gpointer data) {
    (void)event;
    commit(w, data);
    return FALSE;
}

// Neutral column of kernel/tables/schema.json, as painted by
// host/painted/src/paint/look.rs and styled in host/web/neutral.css.
// GTK measures the content box. A 1px border brings 34px up to 36px.
static void neutral_look(GtkWidget *window) {
    GtkStyleContext *context = gtk_widget_get_style_context(window);
    GdkRGBA bg;
    bool dark = gtk_style_context_lookup_color(context, "theme_bg_color", &bg)
                && bg.red + bg.green + bg.blue < 1.5;
    system_dark = dark;
    dark = ex_dark(0, dark);
    const char *colors = dark ?
        "@define-color page #121212; @define-color ink #fff; @define-color accent #68a5fe;"
        "@define-color surface #1e1e1e; @define-color gray #929292; @define-color edge alpha(#fff,.16);"
        "@define-color field #1e1e1e; @define-color secondary #bdbdbd; @define-color tertiary alpha(#fff,.09);" :
        "@define-color page #fff; @define-color ink #000; @define-color accent #0b66d6;"
        "@define-color surface #f5f5f5; @define-color gray #707070; @define-color edge alpha(#000,.12);"
        "@define-color field #fff; @define-color secondary #474747; @define-color tertiary alpha(#000,.07);";
    const char *rules =
        ".exact, .exact viewport { background-color: @page; color: @ink; font-size: 16px; }"
        ".exact button, .exact entry:not(.native-field) { min-height: 34px; min-width: 2px; padding: 0 16px;"
        "  border: 1px solid alpha(@ink,.45); border-radius: 8px; background: transparent;"
        "  box-shadow: none; text-shadow: none; color: @ink; font-size: 16px; }"
        ".exact button { font-weight: 500; }"
#ifdef EX_MODERN_HOST
#ifdef EX_HEADER_BAR
        ".exact headerbar { font-size:10pt; color:@theme_fg_color; }"
        ".exact headerbar button.native { font-size:10pt; margin:0; color:@theme_fg_color; }"
        // Center odd title widths rounding right like GTK 4 instead of left.
        ".exact headerbar .title { margin:0 7px 0 8px; }"
        ".exact headerbar button.titlebutton { border:none; padding:0; min-width:34px; min-height:30px;"
        " margin:0; border-radius:100px; -gtk-icon-shadow:none; color:inherit; }"
        ".exact headerbar button.titlebutton:hover { background: @tertiary; }"
#endif
        INSET_LIST_RULES ORIGIN_BUTTON_RULES
        ".exact viewport > box.page { background-color: @page; }"
        ".exact button.content { border:none; padding:0; min-height:0; min-width:0; color:inherit; font-weight:normal; }"
        ".exact entry.native-field { font-size:10pt; background-color:@field; }"
        ".exact button.content image { -gtk-icon-shadow:none; }"
        ".exact button.native { border:none; padding:0; min-height:34px; min-width:64px; border-radius:5px;"
        "  font-weight:normal; color:@ink; background:none;"
        "  box-shadow:0 1px 0 transparent; transition:none; }"
        ".exact button.native:hover { background: alpha(@ink,.04); }"
        ".exact button.native:active { background: @tertiary; }"
#endif
        ".exact button.record { color: @ink; font-weight: normal; padding: 0; border: none; }"
        ".exact button.record:hover { background: @tertiary; }"
        ".exact button.grip { background:transparent; padding:0; min-height:0; min-width:0; border:none; }"
        ".exact button.icon-only:not(.content) { padding: 0 5px; }"
        ".exact button.toggle:checked:not(.native) { background: alpha(@accent,.12); color: @accent; }"
        ".exact button.native.suggested-action:not(:disabled) { color:white; }"
        ".exact button.bordered:hover { background: alpha(@ink,.04); }"
        ".exact button.bordered:active { background: @tertiary; }"
        ".exact button.filled { background: @accent; color: @page; border-color: transparent; }"
        ".exact button.plain, .exact button.tinted { color: @accent; border-color: transparent; }"
        ".exact button.tinted { background: alpha(@accent,.12); }"
        ".exact button.tinted:hover { background: alpha(@accent,.19); }"
        ".exact button.tinted:active { background: alpha(@accent,.26); }"
        ".exact button.filled:active, .exact button.plain:active { opacity: .75; }"
        ".exact button:disabled { color: @gray; }"
        ".exact button.bordered:disabled { border-color: @edge; }"
        ".exact button.filled:disabled, .exact button.tinted:disabled { background: @tertiary; }"
        ".exact .list-rows > label, .exact .list-rows > button.cell { padding: 0 16px; border: none;"
        "  border-radius: 0; font-weight: normal; min-height: 0; }"
        ".exact .list-rows > :not(:last-child) { box-shadow: inset 0 -1px @edge; }"
        ".exact spinner, .exact .secondary { color: @secondary; }"
        ".exact entry:not(.native-field) { padding: 0 12px; background: @field; }"
        ".exact entry:not(.native-field):focus { border-color: @accent; }"
        ".exact entry:not(.native-field):disabled { color: @gray; background: @surface; border-color: @edge; }"
        ".exact combobox button { min-height: 30px; padding: 0 12px; }"
        ".exact .textarea { border: 1px solid alpha(@ink,.45); border-radius: 8px; padding: 7px 12px; }"
        ".exact textview text { background: @field; color: @ink; font-size: 16px; }"
        ".exact checkbutton, .exact radiobutton { padding: 0; }"
        ".exact checkbutton check, .exact radiobutton radio { margin: 0; min-width: 18px; min-height: 18px; padding: 0;"
        "  border: 1px solid alpha(@ink,.45); border-radius: 4px; background: @field;"
        "  box-shadow: none; }"
        ".exact checkbutton check:checked { background: @accent; border-color: transparent; color: @page; }"
        ".exact radiobutton radio { border-radius: 50%; }"
        ".exact radiobutton radio:checked { color: @accent; border-color: @accent; }"
        ".exact .segments { background: @tertiary; padding: 3px; border-radius: 8px; }"
        ".exact .segments button { min-height: 28px; padding: 0 12px; border-color: transparent;"
        "  border-radius: 6px; color: alpha(@ink,.72); }"
        ".exact .segments button:checked { background: @page; color: @ink;"
        "  box-shadow: 0 1px 2px rgba(0,0,0,.16); }"
        ".exact .route-header { background: @page; color: @ink; border-bottom: 1px solid @edge;"
        "  padding: 6px 16px; min-height: 40px; }"
        ".exact flowboxchild { padding: 0; margin: 0; }"
        ".exact .shade { background-color: alpha(#000,.2); }"
        ".exact .dialog viewport { border-radius: 12px; }"
        ".exact .sheet viewport { border-radius: 12px 12px 0 0; }"
        ".exact .sheet.wide viewport { border-radius: 32px; }"
        ".exact .tab-bar { background: @page; border-top: 1px solid @edge; }"
        ".exact .tab-bar button { min-height: 44px; padding: 6px 8px; border: none; border-radius: 0;"
        "  background: transparent; color: alpha(@ink,.6); font-size: 12px; }"
        ".exact .tab-bar button:hover { color: @ink; }"
        ".exact .tab-bar button:checked { background: transparent; color: @accent; }"
        ".exact .tab-bar button:disabled { color: @gray; }";
    // Exact's GTK 4 host inherits the theme foreground in automatic
    // light mode. A pinned scheme or a dark desktop uses the palette.
    GdkRGBA foreground;
    bool inherit = !dark && ex_dark(0, true) && gtk_style_context_lookup_color(context, "theme_fg_color", &foreground);
    const char *text = inherit ? ".exact, .exact viewport, .exact button.native:not(:disabled) { color: @theme_fg_color; }" : "";
    GtkCssProvider *sheet = gtk_css_provider_new();
    char *css = g_strconcat(colors, rules, text, NULL);
    gtk_css_provider_load_from_data(sheet, css, -1, NULL);
    gtk_style_context_add_class(context, "exact");
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window),
        GTK_STYLE_PROVIDER(sheet), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(sheet);
    g_free(css);
}

// Equal flex children share the row's whole width. Expanding nonhomogeneous
// GTK boxes would divide only the space left after measuring each title.
static bool equal_columns(int i) {
    int weight = ex_flex(i + 1);
    if (weight <= 0) return false;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j)
        if (ex_parent(j) == i && ex_flex(j) != weight) return false;
    return true;
}

// A line of mixed controls keeps its authored gap. When the line
// cannot fit, leave wrapping to GtkFlowBox.
static void align_controls(GtkWidget *w, GtkAllocation *area, gpointer data) {
    int gap = GPOINTER_TO_INT(data), width = 0;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    for (GList *p = children; p; p = p->next) {
        if (!gtk_widget_get_visible(p->data)) continue;
        int natural;
        gtk_widget_get_preferred_width(p->data, NULL, &natural);
        width += natural + gap;
    }
    if (width - gap <= area->width) {
        int x = 0;
        for (GList *p = children; p; p = p->next) {
            if (!gtk_widget_get_visible(p->data)) continue;
            int natural;
            gtk_widget_get_preferred_width(p->data, NULL, &natural);
            if (!p->next && g_object_get_data(G_OBJECT(w), "justify")) x = area->width - natural;
            GtkAllocation size = {x, 0, natural, area->height};
            gtk_widget_size_allocate(p->data, &size);
            x += natural + gap;
        }
    }
    g_list_free(children);
}

static GtkWidget *make_widget(int i) {
    GtkWidget *w;
    const char *signal = NULL;
#ifdef EX_MODERN_HOST
    if ((w = modern_widget(i))) return w;
#endif
#ifdef EX_SURFACES_HOST
    if ((w = surface_widget(i))) return w;
#endif
    switch (ex_kind(i)) {
    case EX_ROW:
    case EX_COLUMN: {
#ifdef EX_MAP_HOST
        if (!strcmp(ex_tag(i), "exact-map")) {
            w = map_widget(i);
            break;
        }
#endif
#ifdef EX_REFLOW_HOST
        if (reflow_sheet(i)) return flow_widget(i);
#elif defined(EX_FLOW_HOST)
        if (!strcmp(ex_tag(i), "box") && !ex_absolute(i)) {
            w = flow_widget(i);
            break;
        }
#endif
#ifdef EX_STREAM_HOST
        if (*property(i, "animation") && (w = turn_widget(i))) break;
#endif
#ifdef EX_HISTORY_HOST
        if (ex_list_end(i)) {
            w = history_widget(i);
            break;
        }
#elif defined(EX_LIST_HOST)
        if (record_viewport(i)) {
            w = record_port(i, -1, -1);
            break;
        }
#endif
#ifdef EX_SHARED_HOST
        if (!strcmp(ex_tag(i), "image")) {
            w = shared_image();
            break;
        }
#endif
#ifdef EX_VIDEO_HOST
        if (!strcmp(ex_tag(i), "video")) {
            w = video_widget(i);
            break;
        }
#endif
#ifdef EX_MOTION_HOST
        if (drawing_node(i)) {
            w = drawing_widget(i);
            break;
        }
        if (motion_node(i)) {
            w = motion_widget(i);
            break;
        }
#endif
#ifdef EX_CANVAS_HOST
        if (canvas_node(i)) {
            w = canvas_widget();
            break;
        }
#endif
        if (!strcmp(ex_tag(i), "svg")) {
            w = svg_widget(i);
            break;
        }
        if (ex_kind(i) == EX_ROW && !strcmp(property(i, "flex-wrap"), "wrap")
#ifdef EX_REFLOW_HOST
            && ex_width(i) && strcmp(property(i, "justify-content"), "space-between")
#endif
           ) {
            w = gtk_flow_box_new();
#ifdef EX_MOTION_HOST
            if (motion_node(i + 1) || ex_svg(i + 1)) {
                gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(w), TRUE);
                g_signal_connect_after(w, "size-allocate", G_CALLBACK(pack_tiles), GINT_TO_POINTER(i));
            }
#endif
#if defined(EX_FLOW_HOST) || defined(EX_MAP_HOST) || defined(EX_HISTORY_HOST)
            g_object_set_data(G_OBJECT(w), "justify", GINT_TO_POINTER(!strcmp(property(i, "justify-content"), "space-between")));
#else
            if (ex_parent(i + 1) == i && (ex_kind(i + 1) == EX_TEXT || ex_kind(i + 1) == EX_BUTTON))
#endif
                g_signal_connect_after(w, "size-allocate", G_CALLBACK(align_controls), GINT_TO_POINTER(ex_gap(i)));
            gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(w), GTK_SELECTION_NONE);
            gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(w), 1);
            gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(w), ex_gap(i));
            gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(w), ex_gap(i));
            break;
        }
        if (!strcmp(ex_tag(i), "select")) {
            w = gtk_combo_box_text_new();
#ifdef EX_VIDEO_HOST
            g_signal_connect(w, "changed", G_CALLBACK(video_selected), GINT_TO_POINTER(i));
#elif defined(EX_TYPE_TOUR_HOST)
            g_signal_connect(w, "changed", G_CALLBACK(tour_selected), GINT_TO_POINTER(i));
#endif
            break;
        }
        if (!strcmp(ex_tag(i), "progress")) {
            w = gtk_spinner_new();
            gtk_widget_set_size_request(w, 20, 20);
            gtk_widget_set_halign(w, GTK_ALIGN_CENTER);
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_PROGRESS_BAR);
            break;
        }
        GtkOrientation axis = ex_kind(i) == EX_ROW ? GTK_ORIENTATION_HORIZONTAL
                                                    : GTK_ORIENTATION_VERTICAL;
        w = gtk_box_new(axis, ex_gap(i));
        if (axis == GTK_ORIENTATION_HORIZONTAL && equal_columns(i))
            gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
        if (!strcmp(ex_role(i), "radiogroup")) {
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "segments");
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_GROUPING);
        } else if (!strcmp(ex_role(i), "tablist")) {
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "tab-bar");
            gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_PAGE_TAB_LIST);
        } else if (!strcmp(ex_role(i), "tabpanel")) {
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_PANEL);
        } else if (!strcmp(ex_tag(i), "header")) {
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_HEADER);
        } else if (!strcmp(ex_tag(i), "list")) {
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_LIST);
            if (ex_list_rows(i)) gtk_style_context_add_class(gtk_widget_get_style_context(w), "list-rows");
        }
        int padding = ex_padding(i), top = ex_padding_top(i), horizontal = ex_padding_x(i);
        // Keep padding inside the measured box, including on nested cards.
        if (top || padding || horizontal) {
            GtkCssProvider *insets = gtk_css_provider_new();
            const char *pattern = "box { padding: %dpx %dpx %dpx; }";
#ifdef EX_MODERN_HOST
            // A 100% content box extends by its padding at the far edge.
            if (content_column(i) && ex_full_width(i))
                pattern = "box { padding: %dpx %dpx %dpx; margin-right: -%dpx; }";
#endif
            char *css = g_strdup_printf(pattern, top, horizontal, padding, 2 * horizontal);
            gtk_css_provider_load_from_data(insets, css, -1, NULL);
            gtk_style_context_add_provider(gtk_widget_get_style_context(w), GTK_STYLE_PROVIDER(insets),
                                           GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
            g_object_unref(insets);
            g_free(css);
        }
        break;
    }
    case EX_BUTTON: {
        bool tab = !strcmp(ex_role(i), "tab");
        if (tab) {
            w = gtk_toggle_button_new();
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_PAGE_TAB);
            g_signal_connect(w, "key-press-event", G_CALLBACK(tab_key), GINT_TO_POINTER(i));
        } else if (!strcmp(ex_role(i), "radio"))
            w = radio_button(i, true);
        else if (ex_pressed(i) >= 0)
            w = gtk_toggle_button_new();
        else
            w = ordinary_button(i);
        GtkWidget *symbol = NULL;
#ifdef EX_MODERN_HOST
        bool native = native_appearance(i);
        if (native && !ex_rich_button(i) && *ex_icon(i)) symbol = themed_symbol(i);
#endif
        if (ex_rich_button(i)) {
            bool vertical = !strcmp(property(i, "flex-direction"), "column");
            GtkWidget *content = gtk_box_new(vertical ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, ex_gap(i));
            if ((ex_padding(i) || !strcmp(property(i, "justify-content"), "center")) && !ex_explicit_style(i)) {
                gtk_widget_set_halign(content, GTK_ALIGN_CENTER);
                gtk_widget_set_valign(content, GTK_ALIGN_CENTER);
            }
            gtk_container_add(GTK_CONTAINER(w), content);
        } else if (*ex_icon(i))
            add_icon(w, i, tab, symbol);
        if (ex_list_rows(ex_parent(i)) && !ex_explicit_style(i))
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "cell");
        const char *style = ex_button_style(i);
#ifdef EX_MODERN_HOST
        if (native && (!*ex_icon(i) || symbol)) {
            bool custom = custom_command(i);
            if (custom && !ex_rich_button(i)) gtk_widget_set_size_request(w, -1, 24);
            bool content = ex_rich_button(i) || custom || symbol;
            style = content ? "content" : "native";
            if (!content) g_signal_connect(w, "draw", G_CALLBACK(native_button_face), GINT_TO_POINTER(i));
        }
#endif
        gtk_style_context_add_class(gtk_widget_get_style_context(w), style);
        signal = "clicked";
        break;
    }
    case EX_TOGGLE:
        if (ex_radio(i)) {
            w = radio_button(i, false);
            signal = "toggled";
        } else if (ex_switch(i)) {
            w = gtk_switch_new();
            gtk_widget_set_halign(w, GTK_ALIGN_START);
            g_signal_connect(w, "notify::active", G_CALLBACK(switch_changed), GINT_TO_POINTER(i));
        } else {
            w = gtk_check_button_new();
            signal = "toggled";
        }
        break;
    case EX_INPUT:
#ifdef EX_TYPE_TOUR_HOST
        if (!strcmp(ex_tag(i), "range")) {
            w = tour_slider(i);
            break;
        }
#endif
        if (!strcmp(ex_tag(i), "textarea")) {
            w = gtk_text_view_new();
            gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(w), GTK_WRAP_WORD_CHAR);
            g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(w)), "changed",
                             G_CALLBACK(buffer_changed), GINT_TO_POINTER(i));
            if (ex_commit_only(i))
                g_signal_connect(w, "focus-out-event", G_CALLBACK(focus_out), GINT_TO_POINTER(i));
            break;
        }
        w = !strcmp(ex_tag(i), "search") ? gtk_search_entry_new() : gtk_entry_new();
        gtk_entry_set_width_chars(GTK_ENTRY(w), 8);
#ifdef EX_HISTORY_HOST
        g_signal_connect(w, "activate", G_CALLBACK(history_submit), GINT_TO_POINTER(i));
#endif
#ifdef EX_VIDEO_HOST
        g_signal_connect(w, "activate", G_CALLBACK(video_submit), GINT_TO_POINTER(i));
#endif
        if (ex_commit_only(i)) {
            g_signal_connect(w, "changed", G_CALLBACK(edited), NULL);
            g_signal_connect(w, "activate", G_CALLBACK(commit), GINT_TO_POINTER(i));
            g_signal_connect(w, "focus-out-event", G_CALLBACK(focus_out), GINT_TO_POINTER(i));
        } else {
            signal = "changed";
        }
        break;
    case EX_TEXT: {
        w = gtk_label_new(NULL);
        bool nowrap = !strcmp(property(i, "white-space"), "nowrap");
#ifdef EX_CANVAS_HOST
        // Keep the heading and page controls on one line.
        if (ex_flex(i) || ex_kind(ex_parent(i)) == EX_BUTTON) nowrap = true;
#endif
        gtk_label_set_line_wrap(GTK_LABEL(w), !nowrap);
        if (nowrap && (ex_min_zero(ex_parent(i)) & 1))
            gtk_label_set_ellipsize(GTK_LABEL(w), PANGO_ELLIPSIZE_END);
        gtk_label_set_line_wrap_mode(GTK_LABEL(w), PANGO_WRAP_WORD_CHAR);
        label_metrics(w);
        gtk_label_set_xalign(GTK_LABEL(w), 0);
        gtk_label_set_yalign(GTK_LABEL(w), 0);
        PangoAttrList *attrs = pango_attr_list_new();
        if (ex_tabular(i)) pango_attr_list_insert(attrs, pango_attr_font_features_new("tnum"));
        if (!strcmp(ex_color(i), "-exact-secondary-label"))
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "secondary");
        int tracking = pixels(property(i, "letter-spacing"));
        if (tracking) pango_attr_list_insert(attrs, pango_attr_letter_spacing_new(tracking * PANGO_SCALE));
        int size = ex_font_size(i);
        if (!size && !strcmp(ex_font(i), "-exact-large-title")) size = 33;
        if (!size && !strcmp(ex_font(i), "-exact-footnote")) size = 12;
        if (ex_heading(i)) {
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_HEADING);
            pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
            if (ex_heading(i) == 1) {
                if (!strcmp(ex_tag(ex_parent(i)), "header")) gtk_label_set_yalign(GTK_LABEL(w), .5);
                if (!size) size = 27;
            } else if (!size && ex_heading(i) == 2)
                size = 21;
            else if (!size)
                pango_attr_list_insert(attrs, pango_attr_scale_new(PANGO_SCALE_LARGE));
        }
        if (size)
            pango_attr_list_insert(attrs, pango_attr_size_new_absolute(size * PANGO_SCALE));
        gtk_label_set_attributes(GTK_LABEL(w), attrs);
        pango_attr_list_unref(attrs);
        break;
    }
    default:
        g_error("Unknown node kind %d", ex_kind(i));
    }
#ifdef EX_SURFACES_HOST
    configure_surface(w, i);
#endif
#ifdef EX_MODERN_HOST
    modern_configure(w, i);
#endif
    if (signal) g_signal_connect(w, signal, G_CALLBACK(activated), GINT_TO_POINTER(i));
    return w;
}

static GtkWidget *layout_widget(int i, GtkWidget *w) {
#ifdef EX_MODERN_HOST
    if (ex_parent(i) >= 0 && !GTK_IS_LAYOUT(w)) w = modern_scroll(w, i);
    w = module_position(i, w);
#else
    if (ex_parent(i) >= 0 && !GTK_IS_LAYOUT(w) &&
#ifdef EX_HISTORY_HOST
        !ex_list_end(i) && !ex_list_end(i + 1) &&
#endif
#ifdef EX_SHARED_HOST
        (strcmp(property(i, "overflow-x"), "scroll") == 0 ||
         !strcmp(ex_tag(i), "scroll") || !strcmp(property(i, "virtualized"), "true"))) {
#else
        (!strcmp(ex_tag(i), "scroll") || !strcmp(property(i, "virtualized"), "true"))) {
#endif
        GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
        bool horizontal = !strcmp(property(i, "overflow-x"), "scroll");
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
            horizontal ? GTK_POLICY_AUTOMATIC : GTK_POLICY_NEVER, horizontal ? GTK_POLICY_NEVER : GTK_POLICY_AUTOMATIC);
        gtk_container_add(GTK_CONTAINER(scroll), w);
        g_object_set_data(G_OBJECT(w), "frame", scroll);
        w = scroll;
    }
#endif
    if (GTK_IS_TEXT_VIEW(w)) {
        GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
        gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "textarea");
        gtk_container_add(GTK_CONTAINER(scroll), w);
        w = scroll;
    }
    int parent = ex_parent(i);
    if (parent < 0 && !ex_full_height(i) && !(ex_absolute(i) && ex_inset(i))) gtk_widget_set_valign(w, GTK_ALIGN_START);
#ifdef EX_SENTRY_HOST
    if (parent < 0 && g_str_has_suffix(property(i, "max-width"), "rem")) {
        gtk_widget_set_halign(w, GTK_ALIGN_CENTER);
        gtk_widget_set_size_request(w, 16 * number(property(i, "max-width"), 26), -1);
    }
#endif
    int width = ex_width(i);
#ifdef EX_MODERN_HOST
    // A document paints its fixed image in the available width. Clip it
    // at the viewport edge without stretching adjacent paragraphs.
    if (width && ex_height(i) && document_layout() && !strcmp(ex_tag(i), "image") && ex_asset_size(i) > 0)
        width = 0;
#endif
    if (ex_width(i) || ex_height(i))
        gtk_widget_set_size_request(w, width ? width : -1, ex_height(i) ? ex_height(i) : -1);
    if (width) gtk_widget_set_halign(w, GTK_ALIGN_START);
    if (ex_margin_top(i)) gtk_widget_set_margin_top(w, ex_margin_top(i));
#ifdef EX_MODERN_HOST
    // An opaque page keeps alpha blending stable inside a scrolling viewport.
    if (parent < 0 && GTK_IS_BOX(w) && !*property(i, "background-color"))
        gtk_style_context_add_class(gtk_widget_get_style_context(w), "page");
#endif
    if (GTK_IS_FLOW_BOX(w) && ex_padding(i)) {
        gtk_widget_set_margin_start(w, ex_padding_x(i));
        gtk_widget_set_margin_end(w, ex_padding_x(i));
        gtk_widget_set_margin_top(w, ex_padding_top(i));
        gtk_widget_set_margin_bottom(w, ex_padding(i));
    }
    if (ex_kind(i) == EX_TEXT && ex_padding(i)) {
        gtk_widget_set_margin_start(w, ex_padding_x(i));
        gtk_widget_set_margin_end(w, ex_padding_x(i));
        gtk_widget_set_margin_top(w, ex_padding_top(i));
        gtk_widget_set_margin_bottom(w, ex_padding(i));
    }
    if (parent >= 0) {
        const char *align = property(parent, "align-items");
        if (!strcmp(align, "center") || !strcmp(align, "flex-end")) {
            GtkAlign value = !strcmp(align, "center") ? GTK_ALIGN_CENTER : GTK_ALIGN_END;
            if (ex_kind(parent) == EX_ROW) gtk_widget_set_valign(w, value);
            else gtk_widget_set_halign(w, value);
        }
    }
#ifdef EX_MODERN_HOST
#ifdef EX_STOCK_HOST
    if (parent >= 0 && ex_kind(i) == EX_COLUMN && ex_flex(i) && !strcmp(property(i, "justify-content"), "center"))
        gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
#endif
    if (parent < 0 && !strcmp(property(i, "justify-content"), "center"))
        gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    if (parent >= 0 && !strcmp(property(parent, "align-items"), "start"))
        gtk_widget_set_halign(w, GTK_ALIGN_START);
    if (ex_absolute(i) && *property(i, "bottom")) gtk_widget_set_valign(w, GTK_ALIGN_END);
#endif
    if (parent >= 0 && ex_start(parent)) {
        if (ex_kind(parent) == EX_ROW)
            gtk_widget_set_valign(w, GTK_ALIGN_START);
        else
            gtk_widget_set_halign(w, GTK_ALIGN_START);
    }
#ifdef EX_MODERN_HOST
    // Reversing a row must not flip its alignment in a left-to-right column.
    if (parent >= 0 && !strcmp(property(i, "flex-direction"), "row-reverse") &&
        gtk_widget_get_direction(w) != gtk_widget_get_default_direction()) {
        GtkAlign align = gtk_widget_get_halign(w);
        if (align == GTK_ALIGN_START || align == GTK_ALIGN_END)
            gtk_widget_set_halign(w, align == GTK_ALIGN_START ? GTK_ALIGN_END : GTK_ALIGN_START);
    }
#endif
    if (ex_full_width(i)) {
        gtk_widget_set_hexpand(w, TRUE);
        gtk_widget_set_halign(w, GTK_ALIGN_FILL);
    }
    if (ex_full_height(i)) {
        gtk_widget_set_vexpand(w, TRUE);
        if (parent >= 0 || gtk_widget_get_valign(w) != GTK_ALIGN_CENTER) gtk_widget_set_valign(w, GTK_ALIGN_FILL);
    }
#ifdef EX_SHARED_HOST
    shared_layout(w, i);
#endif
#ifdef EX_TYPE_TOUR_HOST
    tour_layout(w, i);
#endif
    return w;
}

#ifdef EX_TYPE_HOST
#include "gtk-type.h"
#endif

#include "gtk-tree.h"

int main(int argc, char **argv) {
#ifdef EX_SENTRY_HOST
    reporter_init();
#endif
#if defined(EX_HTTP_HOST) || defined(EX_STREAM_HOST) || defined(EX_MAP_HOST) || defined(EX_LIVE_LIST_HOST) || defined(EX_SENTRY_HOST) || defined(EX_ACCOUNT)
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        g_printerr("Could not initialize libcurl\n");
        return 1;
    }
#endif
    gtk_init(&argc, &argv);
    initialize_model();
#ifdef EX_PERSIST_HOST
    open_settings();
#endif
#ifdef EX_MODERN_HOST
    if (!module_boot(argc, argv)) return module_dismissed ? 0 : 1;
#endif
#ifdef EX_LIVE_LIST_HOST
    if (!start_store()) {
        g_printerr("Cannot open the conversation store. Existing snapshots were left untouched.\n");
        curl_global_cleanup();
        return 1;
    }
#endif
    // Supply a local initial path to the Contract's navigate action.
    if (argc > 1 && g_str_has_prefix(argv[1], "--route=/")) {
        const char *path = argv[1] + strlen("--route=");
        if (strlen(path) > 1023 || !g_utf8_validate(path, -1, NULL) || !ex_go(path)) {
            g_printerr("The app did not accept the initial route.\n");
            return 1;
        }
        --argc;
        ++argv;
    }
#ifdef EX_STREAM_HOST
    network = curl_multi_init();
    if (!network) {
        curl_global_cleanup();
        return 1;
    }
    channels = g_new0(Stream, ex_stream_count());
#endif
#ifdef EX_LISTEN_HOST
    ex_listen_enable();
#endif
#ifdef EX_HTTP_HOST
    requests = g_new0(GTask *, ex_request_count());
#endif
    GtkWidget *window = new_window();
    neutral_look(window);
#ifdef EX_MODERN_HOST
    configure_window(GTK_WINDOW(window));
#else
    gtk_window_set_title(GTK_WINDOW(window), "Exact");
#endif
    // The default in host/linux/src/desktop/entry.rs applies unless a
    // layout or host module requests its own opening size.
#ifdef EX_HTTP_HOST
    if (ex_request_count() == 130)
        gtk_window_set_default_size(GTK_WINDOW(window), 1000, 1000);
    else
#endif
    if (ex_wants_viewport() && ex_full_height(0) && strcmp(ex_tag(0), "main") && strcmp(ex_tag(0), "scroll"))
        gtk_window_set_default_size(GTK_WINDOW(window), 1040, 860);
    else
        gtk_window_set_default_size(GTK_WINDOW(window), 540, 480);
#if defined(EX_STOCK_HOST) || defined(EX_FRAME_HOST) || defined(EX_SHOP_HOST) || defined(EX_CALTRAIN_HOST)
    gtk_window_set_default_size(GTK_WINDOW(window), 480, 760);
#endif
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
#ifdef EX_HISTORY_HOST
    gtk_window_set_default_size(GTK_WINDOW(window), 980, 820);
#endif
#ifdef EX_MAP_HOST
    ex_viewport(900, 700, 0, EX_FINE);
    gtk_window_set_default_size(GTK_WINDOW(window), 900, 700);
#endif
#ifdef EX_REFLOW_HOST
    if (!register_families()) {
        unregister_families();
        g_printerr("Could not register the Reflow fonts.\n");
        return 1;
    }
#endif
#ifdef EX_FLOW_HOST
    start_flow(window);
#endif
#ifdef EX_TYPE_TOUR_HOST
    if (!start_tour(window)) {
        stop_tour();
        g_printerr("Could not register the app fonts.\n");
        return 1;
    }
#endif
#ifdef EX_VIDEO_HOST
    start_player(window);
#endif
#ifdef EX_CANVAS_HOST
    gtk_window_set_default_size(GTK_WINDOW(window), 422, 700);
    if (!register_families()) {
        unregister_families();
        g_printerr("Could not register the canvas fonts.\n");
        return 1;
    }
#endif
#ifdef EX_TYPE_HOST
    if (ex_face_count() && ex_wants_viewport()) return run_poster(window, argc == 2 ? argv[1] : "");
#endif
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    GtkWidget *root = scroll;
    for (int i = 0; i < ex_count(); ++i) {
        if (!is_layer(i)) continue;
        root = overlay = gtk_overlay_new();
        gtk_container_add(GTK_CONTAINER(overlay), scroll);
        shade = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_style_context_add_class(gtk_widget_get_style_context(shade), "shade");
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), shade);
        g_signal_connect(overlay, "get-child-position", G_CALLBACK(position_layer), NULL);
        break;
    }
    // A route stack can mount after sign-in. go_back checks it at event time.
    gtk_widget_add_events(window, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(window, "key-press-event", G_CALLBACK(navigation_key), NULL);
    g_signal_connect(window, "key-release-event", G_CALLBACK(navigation_key), NULL);
    g_signal_connect(window, "button-press-event", G_CALLBACK(navigation_mouse), NULL);

    gtk_container_add(GTK_CONTAINER(window), root);
    widgets = g_new0(GtkWidget *, ex_count());
    mount_widgets(scroll);
    gtk_widget_show_all(root);
    if (shade) gtk_widget_hide(shade);
    refresh();
    gtk_widget_show(window);
    start_timers(window);
    int status = 0;
#ifdef EX_GTK_TEST
    extern int test_window(GtkWidget *, const char *);
    status = test_window(window, argc == 2 ? argv[1] : "");
#else
    gtk_main();
#endif
    // Network and media shutdown iterate the main context after the
    // window is destroyed. Stop model callbacks before draining workers.
    stop_timers();
#ifdef EX_MODERN_HOST
    g_clear_handle_id(&photo_idle, g_source_remove);
    module_close();
#endif
#ifdef EX_CANVAS_HOST
    stop_canvas();
#endif
#ifdef EX_SHARED_HOST
    stop_shared();
#endif
#ifdef EX_TYPE_TOUR_HOST
    stop_tour();
#endif
#ifdef EX_LIVE_LIST_HOST
    stop_store();
#endif
#ifdef EX_PERSIST_HOST
    close_settings();
#endif
#ifdef EX_HTTP_HOST
    closing = true;
#ifdef EX_MODERN_HOST
    stop_photos();
#endif
    if (redraw_requests) g_source_remove(redraw_requests);
    redraw_requests = 0;
    for (int i = 0; i < ex_request_count(); ++i)
        if (requests[i]) g_cancellable_cancel(g_task_get_cancellable(requests[i]));
    drain_requests();
    g_free(requests);
#endif
#ifdef EX_MAP_HOST
    stop_map();
#endif
#ifdef EX_STREAM_HOST
    shutdown_streams();
#endif
#if defined(EX_HTTP_HOST) || defined(EX_STREAM_HOST) || defined(EX_MAP_HOST) || defined(EX_LIVE_LIST_HOST) || defined(EX_SENTRY_HOST) || defined(EX_ACCOUNT)
    curl_global_cleanup();
#endif
#ifdef EX_LISTEN_HOST
    stop_listening();
#endif
#ifdef EX_REFLOW_HOST
    unregister_families();
#endif
#ifdef EX_FLOW_HOST
    if (page.resize) g_source_remove(page.resize);
#endif
#ifdef EX_VIDEO_HOST
    stop_player();
#endif
    g_free(widgets);
    return status;
}
