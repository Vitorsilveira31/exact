#include "gtk-markdown.h"
// Duo Lab uses one GTK viewport by default. The optional fold shortcuts
// set the Contract's viewport facts without adding any controls to the app.
static struct {
    GtkWindow *window;
    int width, height, horizontal, vertical;
    int focus, wanted;
    bool changing, sizing;
    guint resize, focus_source;
} duo;

static gboolean duo_resized(gpointer data) {
    (void)data;
    duo.resize = 0;
    if (ex_viewport(duo.width, duo.height, 0, EX_FINE)) refresh();
    return G_SOURCE_REMOVE;
}

static void duo_allocate(GtkWidget *window, GtkAllocation *a, gpointer data) {
    (void)window;
    (void)data;
    if (duo.width == a->width && duo.height == a->height) return;
    duo.width = a->width;
    duo.height = a->height;
    if (!duo.resize) duo.resize = g_idle_add(duo_resized, NULL);
}

static gboolean duo_key(GtkWindow *window, GdkEventKey *e, gpointer data) {
    (void)data;
    GtkWidget *focus = gtk_window_get_focus(window);
    if ((e->state & gtk_accelerator_get_default_mod_mask()) != GDK_CONTROL_MASK ||
        GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus)) return FALSE;
    if (e->keyval < GDK_KEY_1 || e->keyval > GDK_KEY_3) return FALSE;
    duo.horizontal = e->keyval == GDK_KEY_2 ? 2 : 1;
    duo.vertical = e->keyval == GDK_KEY_3 ? 2 : 1;
    ex_duo_segments(duo.horizontal, duo.vertical);
    refresh();
    return TRUE;
}

static void duo_commit_search(void) {
    if (duo.focus >= 0 && ex_visible(duo.focus) && !strcmp(ex_id(duo.focus), "keyboard-search-field")) {
        int i = duo.focus;
        duo.focus = -1;
        ex_duo_focus(i, 0);
    }
}

// An optional sibling that appears after the initial mount must still
// precede later controls, e.g. the first field of a keyboard section.
static void duo_mounted(GtkWidget *item, int i) {
    g_object_set_data(G_OBJECT(item), "duo-index", GINT_TO_POINTER(i + 1));
    GtkWidget *box = gtk_widget_get_parent(item);
    if (duo.window && GTK_IS_BOX(box)) {
        GList *children = gtk_container_get_children(GTK_CONTAINER(box));
        int at = 0;
        for (GList *l = children; l; l = l->next) {
            if (l->data == item) break;
            if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(l->data), "duo-index")) > i + 1) {
                gtk_box_reorder_child(GTK_BOX(box), item, at);
                break;
            }
            at++;
        }
        g_list_free(children);
    }
    gtk_widget_show_all(item);
}

static void duo_begin(void) {
    if (!duo.window) {
        duo.window = GTK_WINDOW(gtk_widget_get_toplevel(widgets[0]));
        gtk_window_set_default_size(duo.window, 940, 760);
        duo.focus = duo.wanted = -1;
        duo.vertical = duo.horizontal = 1;
        g_signal_connect(duo.window, "key-press-event", G_CALLBACK(duo_key), NULL);
        g_signal_connect(duo.window, "size-allocate", G_CALLBACK(duo_allocate), NULL);
    }
}

static void duo_close(void) {
    if (duo.focus_source) g_source_remove(duo.focus_source);
    if (duo.resize) g_source_remove(duo.resize);
}

static gboolean duo_focus(GtkWidget *w, GdkEventFocus *event, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data);
    if (rendering || duo.changing || !ex_visible(i)) return FALSE;
    if (event->in) {
        if (duo.focus == i) return FALSE;
        duo.focus = i;
    } else {
        if (duo.focus != i) return FALSE;
        duo.focus = -1;
    }
    if (ex_duo_focus(i, event->in)) refresh();
    return FALSE;
}

static gboolean duo_place_focus(gpointer data) {
    (void)data;
    duo.focus_source = 0;
    int i = duo.wanted;
    duo.wanted = -1;
    if (i >= 0 && i < ex_count() && widgets[i] && ex_visible(i)) {
        GtkWidget *w = widgets[i];
        gtk_widget_grab_focus(w);
        GtkWidget *frame = gtk_widget_get_ancestor(w, GTK_TYPE_SCROLLED_WINDOW);
        if (frame) {
            GtkWidget *page = gtk_bin_get_child(GTK_BIN(frame));
            int x, y;
            if (GTK_IS_VIEWPORT(page) &&
                gtk_widget_translate_coordinates(w, gtk_bin_get_child(GTK_BIN(page)), 0, 0, &x, &y)) {
                GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(frame));
                gtk_adjustment_clamp_page(a, MAX(0, y - 8), y + gtk_widget_get_allocated_height(w) + 8);
            }
        }
    }
    return G_SOURCE_REMOVE;
}

static void duo_effects(void) {
    if (duo.changing) return;
    int target = ex_take_focus_target();
    if (target >= 0) duo.wanted = target;
    if (ex_duo_take_blur()) {
        int old = duo.focus;
        duo.focus = duo.wanted = -1;
        duo.changing = true;
        gtk_window_set_focus(duo.window, NULL);
        if (old >= 0 && ex_visible(old) && ex_duo_focus(old, 0)) refresh();
        duo.changing = false;
    }
    if (duo.wanted >= 0 && !duo.focus_source) duo.focus_source = g_idle_add(duo_place_focus, NULL);
}

static void duo_chosen(GtkComboBox *combo, gpointer data) {
    if (!rendering && ex_input(GPOINTER_TO_INT(data), gtk_combo_box_get_active(combo) == 1 ? "true" : "false")) refresh();
}

static void duo_queried(GtkEntry *entry, gpointer data) {
    if (!rendering && ex_input(GPOINTER_TO_INT(data), gtk_entry_get_text(entry))) refresh();
}

static GtkWidget *duo_guide(int i) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *control;
    if (!strcmp(ex_tag(i), "guide-segments")) {
        control = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "List");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Summary");
        atk_object_set_name(gtk_widget_get_accessible(control), "View");
        g_signal_connect(control, "changed", G_CALLBACK(duo_chosen), GINT_TO_POINTER(i));
    } else if (!strcmp(ex_tag(i), "guide-list")) {
        // The sample guest page only measures the four viewport edges.
        // GTK draws the client area below its title bar, with zero insets.
        control = gtk_label_new("Web page safe area in CSS pixels\n\ntop 0 · right 0 · bottom 0 · left 0");
        gtk_label_set_xalign(GTK_LABEL(control), 0);
        gtk_widget_set_margin_start(control, 12);
        gtk_widget_set_margin_top(control, 12);
        atk_object_set_name(gtk_widget_get_accessible(control), "Embedded safe area");
        gtk_label_set_line_wrap(GTK_LABEL(control), TRUE);
    } else {
        control = gtk_search_entry_new();
        if (!strcmp(ex_tag(i), "guide-query"))
            g_signal_connect(control, "changed", G_CALLBACK(duo_queried), GINT_TO_POINTER(i));
    }
    g_object_set_data(G_OBJECT(box), "duo-guide", control);
    gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(box), control, GTK_IS_COMBO_BOX(control), TRUE, 0);
    return box;
}

static void duo_guide_update(GtkWidget *guide, int i) {
    if (GTK_IS_COMBO_BOX(guide)) {
        gtk_combo_box_set_active(GTK_COMBO_BOX(guide), !strcmp(property(i, "summary"), "true"));
    } else if (GTK_IS_ENTRY(guide)) {
        const char *hint = *ex_placeholder(i) ? ex_placeholder(i) : property(i, "prompt");
        gtk_entry_set_placeholder_text(GTK_ENTRY(guide), hint);
        atk_object_set_name(gtk_widget_get_accessible(guide), hint);
        if (!strcmp(ex_tag(i), "guide-query")) {
            const char *content = *property(i, "text") ? property(i, "text") : ex_text(i);
            if (strcmp(gtk_entry_get_text(GTK_ENTRY(guide)), content)) gtk_entry_set_text(GTK_ENTRY(guide), content);
        }
    }
}

static void duo_set_sheet(GtkWidget *w, int height);

typedef struct { int handle, sheet, height; gint64 start; } DuoDrag;

static void duo_drag_begin(GtkGestureDrag *gesture, double x, double y, gpointer data) {
    (void)gesture;
    (void)x;
    (void)y;
    DuoDrag *d = data;
    d->sheet = ex_parent(d->handle);
    GtkWidget *frame = g_object_get_data(G_OBJECT(widgets[d->sheet]), "frame");
    d->height = gtk_widget_get_allocated_height(frame ? frame : widgets[d->sheet]);
    d->start = g_get_monotonic_time();
    duo.sizing = true;
}

static void duo_drag_update(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    (void)gesture;
    (void)dx;
    DuoDrag *d = data;
    int height = CLAMP(d->height - (int)dy, 180, MAX(180, duo.height - 72));
    duo_set_sheet(widgets[d->sheet], height);
}

static void duo_drag_end(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    (void)gesture;
    (void)dx;
    DuoDrag *d = data;
    duo.sizing = false;
    double elapsed = MAX(.12, (g_get_monotonic_time() - d->start) / 1e6);
    ex_gesture(d->handle, 7, 0, MAX(0., d->height - dy), 1, 0, -dy / elapsed, 0);
    refresh();
}

static void duo_add_drag(GtkWidget *handle, int i) {
    DuoDrag *d = g_new0(DuoDrag, 1);
    d->handle = i;
    GtkGesture *drag = gtk_gesture_drag_new(handle);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(drag), GTK_PHASE_CAPTURE);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(duo_drag_begin), d);
    g_signal_connect(drag, "drag-update", G_CALLBACK(duo_drag_update), d);
    g_signal_connect(drag, "drag-end", G_CALLBACK(duo_drag_end), d);
    g_object_set_data_full(G_OBJECT(handle), "duo-drag", drag, g_object_unref);
    g_object_set_data_full(G_OBJECT(drag), "duo-position", d, g_free);
}

// Call the app's sample action with positions from this GTK allocation.
// For scrolls the contract references the viewport, not its taller body.
static void duo_sample(int action) {
    if (!strcmp(ex_role(action), "tab")) duo_commit_search();
    if (strcmp(ex_id(action), "sa-geometry-measure")) return;
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i)) continue;
        const char *id = ex_dom_id(i);
        if (strcmp(id, "sa-geometry-route") && strcmp(id, "sa-geometry-units") &&
            strcmp(id, "sa-geometry-caption") && strcmp(id, "sa-geometry-scroll")) continue;
        GtkWidget *body = widgets[i], *frame = g_object_get_data(G_OBJECT(body), "frame");
        if (frame) body = frame;
        int x, y;
        if (gtk_widget_translate_coordinates(body, GTK_WIDGET(duo.window), 0, 0, &x, &y))
            ex_duo_frame(i, x, y, gtk_widget_get_allocated_width(body), gtk_widget_get_allocated_height(body));
    }
}

static GtkWidget *duo_layout(int i, GtkWidget *w) {
    if (GTK_IS_ENTRY(w) || GTK_IS_TEXT_VIEW(w)) {
        if (GTK_IS_ENTRY(w) && !strcmp(property(i, "type"), "password"))
            gtk_entry_set_visibility(GTK_ENTRY(w), FALSE);
        g_signal_connect(w, "focus-in-event", G_CALLBACK(duo_focus), GINT_TO_POINTER(i));
        g_signal_connect(w, "focus-out-event", G_CALLBACK(duo_focus), GINT_TO_POINTER(i));
    }
    if (ex_rich_button(i) && !strcmp(property(i, "align-items"), "flex-start"))
        gtk_widget_set_halign(gtk_bin_get_child(GTK_BIN(w)), GTK_ALIGN_FILL);
    if (GTK_IS_BUTTON(w) && !strcmp(property(i, "retainFocus"), "true"))
        gtk_widget_set_focus_on_click(w, FALSE);
    if (!strcmp(ex_role(i), "tab") && g_object_get_data(G_OBJECT(w), "caption")) {
        GtkLabel *label = GTK_LABEL(g_object_get_data(G_OBJECT(w), "caption"));
        gtk_label_set_ellipsize(label, PANGO_ELLIPSIZE_END);
        gtk_label_set_xalign(label, .5);
    }
    if (!strcmp(ex_id(i), "sheet-handle") || *property(i, "heightDragFor")) {
        GtkWidget *handle = gtk_event_box_new();
        gtk_event_box_set_visible_window(GTK_EVENT_BOX(handle), FALSE);
        gtk_container_add(GTK_CONTAINER(handle), w);
        g_object_set_data(G_OBJECT(w), "frame", handle);
        duo_add_drag(handle, i);
        return handle;
    }
    if (!strcmp(ex_id(i), "note-sheet")) {
        GtkWidget *frame = gtk_scrolled_window_new(NULL, NULL);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(frame), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_widget_set_valign(frame, GTK_ALIGN_END);
        gtk_container_add(GTK_CONTAINER(frame), w);
        g_object_set_data(G_OBJECT(w), "frame", frame);
        return frame;
    }
    if (!strcmp(ex_tag(i), "section") && !strcmp(property(ex_parent(i), "listStyle"), "inset-grouped"))
        gtk_box_set_spacing(GTK_BOX(w), 12);
    return w;
}

static bool duo_attach(GtkWidget *item, int i, int parent) {
    GtkWidget *box = widgets[parent];
    if (GTK_IS_OVERLAY(box) && !strcmp(ex_id(parent), "feedback-strip")) {
        if (ex_absolute(i)) {
            gtk_overlay_add_overlay(GTK_OVERLAY(box), item);
            gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(box), item, TRUE);
        } else gtk_container_add(GTK_CONTAINER(box), item);
        return true;
    }
    if (GTK_IS_FIXED(box)) {
        gtk_fixed_put(GTK_FIXED(box), item, 0, 0);
        return true;
    }
    if (!GTK_IS_BOX(box)) return false;
    if (GTK_IS_TEXT_VIEW(widgets[i])) {
        int min = pixels(property(i, "min-height"));
        if (min > 0) gtk_widget_set_size_request(item, -1, min);
        if (!*property(i, "border-width"))
            gtk_style_context_remove_class(gtk_widget_get_style_context(item), "textarea");
    }
    if (!strcmp(ex_role(parent), "tabpanel") || !strcmp(property(parent, "hatch"), "arranged-panes") ||
        !strcmp(ex_id(parent), "screen-fold")) {
        gtk_widget_set_halign(item, GTK_ALIGN_FILL);
        gtk_widget_set_valign(item, GTK_ALIGN_FILL);
        gtk_box_pack_start(GTK_BOX(box), item, TRUE, TRUE, 0);
        return true;
    }
    if (!strcmp(ex_id(i), "note-sheet")) {
        gtk_box_pack_end(GTK_BOX(box), item, FALSE, TRUE, 0);
        return true;
    }
    if (GTK_IS_SCROLLED_WINDOW(item) && ex_absolute(i)) {
        gtk_widget_set_valign(item, GTK_ALIGN_FILL);
        gtk_widget_set_halign(item, GTK_ALIGN_FILL);
    }
    return false;
}

static void duo_set_sheet(GtkWidget *w, int height) {
    GtkWidget *frame = g_object_get_data(G_OBJECT(w), "frame");
    if (!frame) return;
    int available = MAX(180, duo.height - 72);
    gtk_widget_set_size_request(frame, -1, CLAMP(height, 180, available));
    gtk_widget_set_size_request(w, -1, -1);
}

static void duo_update(GtkWidget *w, int i) {
    if (!ex_visible(i)) {
        if (duo.focus == i) duo.focus = -1;
        g_object_set_data(G_OBJECT(w), "duo-focused", NULL);
        return;
    }
    const char *id = ex_id(i);
    GtkWidget *frame = g_object_get_data(G_OBJECT(w), "frame");
    GtkWidget *guide = g_object_get_data(G_OBJECT(w), "duo-guide");
    if (guide) duo_guide_update(guide, i);
    if (GTK_IS_BOX(w) && (!strcmp(id, "screen-fold") || !strcmp(property(i, "hatch"), "arranged-panes"))) {
        bool horizontal = duo.horizontal == 2 || (duo.vertical != 2 && duo.width >= 700);
        gtk_orientable_set_orientation(GTK_ORIENTABLE(w), horizontal ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL);
        gtk_box_set_homogeneous(GTK_BOX(w), TRUE);
    } else if (GTK_IS_BOX(w) && (!strcmp(id, "screen-note") || !strcmp(id, "screen-combos"))) {
        gtk_orientable_set_orientation(GTK_ORIENTABLE(w), GTK_ORIENTATION_VERTICAL);
        gtk_box_set_homogeneous(GTK_BOX(w), FALSE);
    }
    if (GTK_IS_BOX(w) && *property(i, "gap")) gtk_box_set_spacing(GTK_BOX(w), MAX(0, pixels(property(i, "gap"))));
    if (!strcmp(id, "feedback-chip")) {
        // The strip deliberately overlaps its caption. The preceding
        // spacer changes from 0% to 64%, so the 40% chip wraps below it.
        GtkFixed *row = GTK_FIXED(gtk_widget_get_parent(w));
        int offset = g_ascii_strtod(property(i - 1, "width"), NULL) > 60 ? ex_height(i - 1) : 0;
        gtk_fixed_move(row, w, 0, offset);
        gtk_widget_set_size_request(w, MAX(1, duo.width * 2 / 5), ex_height(i));
    }
    if (!strcmp(id, "sa-geometry-units")) {
        gtk_widget_set_halign(w, GTK_ALIGN_START);
        gtk_widget_set_size_request(w, MAX(1, duo.width / 2), MAX(1, duo.height / 10));
    }
    if (!strcmp(id, "note-sheet") && !duo.sizing)
        duo_set_sheet(w, ex_height(i) ? ex_height(i) : pixels(property(i, "height")));
    if (GTK_IS_LABEL(w) && !strcmp(ex_tag(ex_parent(i)), "header")) gtk_label_set_yalign(GTK_LABEL(w), .5);
    if (GTK_IS_LABEL(w) && !strcmp(ex_font(i), "-exact-title1")) gtk_label_set_xalign(GTK_LABEL(w), 0);
    if (GTK_IS_ENTRY(w) || GTK_IS_TEXT_VIEW(w)) {
        bool focus = !strcmp(property(i, "autofocus"), "true") || *property(i, "data-focus-on-show");
        bool notified = g_object_get_data(G_OBJECT(w), "duo-focused") != NULL;
        if (focus && !notified) duo.wanted = i;
        if (notified != focus) g_object_set_data(G_OBJECT(w), "duo-focused", GINT_TO_POINTER(focus));
    }
    const char *left = property(i, !strcmp(id, "note-sheet") ? "left" : "margin-left");
    if (g_str_has_prefix(left, "max(0px, calc((100% - 480px)") || g_str_has_prefix(left, "env(viewport-segment-left")) {
        GtkWidget *target = frame ? frame : w;
        int margin = MAX(0, (duo.width - 480) / 2);
        gtk_widget_set_margin_start(target, duo.horizontal == 2 ? duo.width / 2 : margin);
        gtk_widget_set_margin_end(target, duo.horizontal == 2 ? 0 : margin);
    }
}
