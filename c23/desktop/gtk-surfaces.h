// Native controls and transient widgets for Contracts whose components
// request a menu, form submission or platform effects.
#ifndef EX_MAP_HOST
#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER
#endif

static GtkWidget *open_popover;

static void hide_popover(void) {
    if (!open_popover) return;
    gtk_popover_popdown(GTK_POPOVER(open_popover));
    open_popover = NULL;
}

static void popover_closed(GtkPopover *popover, gpointer data) {
    (void)data;
    if (GTK_WIDGET(popover) == open_popover) open_popover = NULL;
}

static void mount_popover(GtkWidget *body, int i) {
    GtkWidget *popup = gtk_popover_new(widgets[0]);
    gtk_container_set_border_width(GTK_CONTAINER(body), 12);
    gtk_box_set_spacing(GTK_BOX(body), MAX(4, ex_gap(i)));
    gtk_container_add(GTK_CONTAINER(popup), body);
    gtk_popover_set_position(GTK_POPOVER(popup), GTK_POS_BOTTOM);
    g_signal_connect(popup, "closed", G_CALLBACK(popover_closed), NULL);
    if (!strcmp(ex_role(i), "menu")) {
        atk_object_set_role(gtk_widget_get_accessible(body), ATK_ROLE_MENU);
    } else {
        gtk_widget_set_size_request(body, 272, -1);
    }
}

static void show_popover(GtkWidget *anchor, const char *target) {
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i) || !*property(i, "popover") || strcmp(ex_dom_id(i), target)) continue;
        GtkWidget *popup = gtk_widget_get_parent(widgets[i]);
        if (!GTK_IS_POPOVER(popup)) return;
        if (popup == open_popover && anchor == gtk_popover_get_relative_to(GTK_POPOVER(popup))) {
            hide_popover();
            return;
        }
        hide_popover();
        open_popover = popup;
        gtk_popover_set_relative_to(GTK_POPOVER(popup), anchor);
        gtk_widget_show_all(widgets[i]);
        gtk_popover_popup(GTK_POPOVER(popup));
        return;
    }
}

static void surface_command(GtkWidget *button, int i) {
    const char *target = property(i, "popovertarget");
    if (!*target) return;
    if (!strcmp(property(i, "popovertargetaction"), "hide")) hide_popover();
    else show_popover(button, target);
}

static void context_menu(GtkWidget *button, int i) {
    if (ex_event(i, EX_CONTEXTMENU, "")) refresh();
    show_popover(button, property(i, "contextPopover"));
}

static gboolean context_click(GtkWidget *button, GdkEventButton *event, gpointer data) {
    if (event->button != GDK_BUTTON_SECONDARY) return FALSE;
    context_menu(button, GPOINTER_TO_INT(data));
    return TRUE;
}

static void context_hold(GtkGestureLongPress *gesture, double x, double y, gpointer data) {
    (void)x;
    (void)y;
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
    context_menu(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture)), GPOINTER_TO_INT(data));
}

static gboolean context_key(GtkWidget *button, gpointer data) {
    context_menu(button, GPOINTER_TO_INT(data));
    return TRUE;
}

static void submit_entry(GtkEntry *entry, gpointer data) {
    (void)entry;
    int i = GPOINTER_TO_INT(data);
    if (!strcmp(property(i, "enterkeyhint"), "next")) {
        for (int j = i + 1; j < ex_count(); ++j) {
            if (!widgets[j] || !ex_visible(j) || ex_disabled(j) || ex_kind(j) != EX_INPUT) continue;
            gtk_widget_grab_focus(widgets[j]);
            return;
        }
    } else if (ex_submit(i)) {
        refresh();
    }
}

#ifdef EX_GTK_TEST
GtkWidget *current_popover(void) { return open_popover; }
char test_uri[1024], test_copy[1024], test_share[2048], test_haptic[64];
#endif

static void open_uri(const char *uri) {
    if (!g_str_has_prefix(uri, "https://") && !g_str_has_prefix(uri, "mailto:") &&
        !g_str_has_prefix(uri, "tel:")) return;
#ifdef EX_GTK_TEST
    g_strlcpy(test_uri, uri, sizeof test_uri);
#else
    GError *error = NULL;
    GtkWindow *window = GTK_WINDOW(gtk_widget_get_toplevel(widgets[0]));
    if (!gtk_show_uri_on_window(window, uri, GDK_CURRENT_TIME, &error)) {
        g_printerr("Could not open link: %s\n", error->message);
        g_clear_error(&error);
    }
#endif
}

static gboolean link_activated(GtkLinkButton *button, gpointer data) {
    (void)data;
    open_uri(gtk_link_button_get_uri(button));
    return TRUE;
}

static void copy_text(const char *text) {
#ifdef EX_GTK_TEST
    g_strlcpy(test_copy, text, sizeof test_copy);
#else
    gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), text, -1);
#endif
}

#ifndef EX_GTK_TEST
static void share_choice(GtkDialog *dialog, int response, gpointer data) {
    const char *content = data;
    if (response == 1) copy_text(content);
    if (response == 2) {
        char *text = g_uri_escape_string(content, NULL, FALSE);
        char *uri = g_strconcat("mailto:?body=", text, NULL);
        open_uri(uri);
        g_free(uri);
        g_free(text);
    }
    gtk_widget_destroy(GTK_WIDGET(dialog));
}
#endif

static void share_text(const char *title, const char *text, const char *url) {
    char *content = g_strconcat(text, *url && *text ? "\n" : "", url, NULL);
#ifdef EX_GTK_TEST
    g_snprintf(test_share, sizeof test_share, "%s\n%s", title, content);
    g_free(content);
#else
    GtkWindow *window = GTK_WINDOW(gtk_widget_get_toplevel(widgets[0]));
    GtkWidget *dialog = gtk_message_dialog_new(window, GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                             GTK_MESSAGE_INFO, GTK_BUTTONS_NONE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", content);
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL, "Copy", 1, "Email", 2, NULL);
    g_object_set_data_full(G_OBJECT(dialog), "share-content", content, g_free);
    g_signal_connect(dialog, "response", G_CALLBACK(share_choice), content);
    gtk_widget_show(dialog);
#endif
}

static void perform_effects(void) {
    static Document doc;
    while (*ex_effect_kind()) {
        const char *kind = ex_effect_kind(), *args = ex_effect_args();
        const Json *object = json_read(&doc, args, strlen(args));
        const char *text = json_text(json_member(object, "text"));
        const char *url = json_text(json_member(object, "url"));
        if (!strcmp(kind, "copyText")) copy_text(text);
        else if (!strcmp(kind, "openURL")) open_uri(url);
        else if (!strcmp(kind, "share")) share_text(json_text(json_member(object, "title")), text, url);
        // GTK desktops offer no standard vibration device.
#ifdef EX_GTK_TEST
        else if (!strcmp(kind, "haptic")) g_strlcpy(test_haptic, json_text(json_member(object, "kind")), sizeof test_haptic);
#endif
        ex_effect_pop();
    }
}

static GtkWidget *surface_widget(int i) {
    if (!strcmp(ex_tag(i), "hr")) return gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    if (!strcmp(ex_tag(i), "progress") && *property(i, "value")) {
        GtkWidget *bar = gtk_progress_bar_new();
        double max = MAX(1, number(property(i, "max"), 1));
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(bar), CLAMP(number(property(i, "value"), 0) / max, 0., 1.));
        return bar;
    }
    if (!strcmp(ex_tag(i), "link")) {
        GtkWidget *link = gtk_link_button_new_with_label(property(i, "href"), ex_text(i + 1));
        g_signal_connect(link, "activate-link", G_CALLBACK(link_activated), NULL);
        return link;
    }
    if (!strcmp(ex_tag(i), "range")) {
        double min = number(property(i, "min"), 0), max = number(property(i, "max"), 100);
        GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, min, MAX(max, min + 1), 1);
        gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
        gtk_range_set_value(GTK_RANGE(scale), number(property(i, "value"), min));
        return scale;
    }
    if (!strcmp(property(i, "display"), "grid")) {
        GtkWidget *grid = gtk_grid_new();
        gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
        gtk_grid_set_row_spacing(GTK_GRID(grid), ex_gap(i));
        gtk_grid_set_column_spacing(GTK_GRID(grid), ex_gap(i));
        return grid;
    }
    return NULL;
}

static void mount_grid(GtkWidget *grid, GtkWidget *item, int i) {
    int slot = 0;
    for (int j = ex_parent(i) + 1; j < i; ++j)
        if (ex_parent(j) == ex_parent(i)) ++slot;
    gtk_grid_attach(GTK_GRID(grid), item, slot % 2, slot / 2, 1, 1);
}

static void configure_surface(GtkWidget *w, int i) {
    if (GTK_IS_ENTRY(w)) {
        const char *type = property(i, "type");
        GtkInputPurpose purpose = GTK_INPUT_PURPOSE_FREE_FORM;
        if (!strcmp(type, "email")) purpose = GTK_INPUT_PURPOSE_EMAIL;
        if (!strcmp(type, "number")) purpose = GTK_INPUT_PURPOSE_NUMBER;
        if (!strcmp(type, "password")) {
            purpose = GTK_INPUT_PURPOSE_PASSWORD;
            gtk_entry_set_visibility(GTK_ENTRY(w), FALSE);
        }
        gtk_entry_set_input_purpose(GTK_ENTRY(w), purpose);
        int limit = pixels(property(i, "maxlength"));
        if (limit > 0) gtk_entry_set_max_length(GTK_ENTRY(w), limit);
        if (*property(i, "enterkeyhint")) g_signal_connect(w, "activate", G_CALLBACK(submit_entry), GINT_TO_POINTER(i));
    }
    if (GTK_IS_TEXT_VIEW(w)) {
        int rows = pixels(property(i, "rows"));
        if (rows > 0) gtk_widget_set_size_request(w, -1, rows * 24);
    }
    if (!strcmp(ex_role(i), "alertdialog")) {
        GtkWidget *title = gtk_label_new(ex_label(i));
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
        gtk_label_set_attributes(GTK_LABEL(title), attrs);
        pango_attr_list_unref(attrs);
        gtk_label_set_xalign(GTK_LABEL(title), 0);
        gtk_container_set_border_width(GTK_CONTAINER(w), 16);
        gtk_box_set_spacing(GTK_BOX(w), 10);
        gtk_box_pack_start(GTK_BOX(w), title, FALSE, TRUE, 0);
        g_object_set_data(G_OBJECT(w), "dialog-title", title);
    }
    if (GTK_IS_LABEL(w) && *property(ex_parent(i), "popover"))
        gtk_label_set_max_width_chars(GTK_LABEL(w), 30);
    if (GTK_IS_BUTTON(w) && *property(i, "contextPopover")) {
        GtkGesture *hold = gtk_gesture_long_press_new(w);
        gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(hold), GTK_PHASE_CAPTURE);
        g_signal_connect(hold, "pressed", G_CALLBACK(context_hold), GINT_TO_POINTER(i));
        g_object_set_data_full(G_OBJECT(w), "long-press", hold, g_object_unref);
        g_signal_connect(w, "button-press-event", G_CALLBACK(context_click), GINT_TO_POINTER(i));
        g_signal_connect(w, "popup-menu", G_CALLBACK(context_key), GINT_TO_POINTER(i));
    }
    if (GTK_IS_FLOW_BOX(w)) {
        if (*property(i, "column-gap")) gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(w), pixels(property(i, "column-gap")));
        if (*property(i, "row-gap")) gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(w), pixels(property(i, "row-gap")));
    }
}
