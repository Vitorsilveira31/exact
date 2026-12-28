// Window focus identifies both ends of an edit session, including a move
// between two controls inside a single focusin/focusout listener.
#ifdef EX_NATIVE_INPUT_EVENTS
static int focused_node(GtkWidget *control) {
    if (!widgets) return -1;
    for (; control; control = gtk_widget_get_parent(control))
        for (int i = 0; i < ex_count(); ++i)
            if (widgets[i] == control) return i;
    return -1;
}

static void field_focus_changed(GtkWindow *window, GtkWidget *control, gpointer data) {
    (void)data;
    int previous = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(window), "focused-node")) - 1;
    int next = focused_node(control);
    if (previous == next) return;
    g_object_set_data(G_OBJECT(window), "focused-node", GINT_TO_POINTER(next + 1));
    if (rendering || !gtk_widget_get_mapped(GTK_WIDGET(window))) return;
    int changed = previous >= 0 && ex_field_focus(previous, next, 0);
    if (next >= 0) changed |= ex_field_focus(next, previous, 1);
    if (changed) refresh();
}

// On show GTK briefly selects the first editor. Wait until initial_editor
// has applied autofocus before reporting the first responder.
static void listen_for_fields(GtkWindow *window, gpointer data) {
    (void)data;
    if (g_object_get_data(G_OBJECT(window), "field-listener")) return;
    g_object_set_data(G_OBJECT(window), "field-listener", GINT_TO_POINTER(1));
    g_signal_connect_after(window, "set-focus", G_CALLBACK(field_focus_changed), NULL);
    field_focus_changed(window, gtk_window_get_focus(window), NULL);
}

static const char *field_key_name(guint key, char glyph[8]) {
    switch (key) {
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: return "Enter";
    case GDK_KEY_Tab: case GDK_KEY_ISO_Left_Tab: case GDK_KEY_KP_Tab: return "Tab";
    case GDK_KEY_BackSpace: return "Backspace";
    case GDK_KEY_Left: case GDK_KEY_KP_Left: return "ArrowLeft";
    case GDK_KEY_Right: case GDK_KEY_KP_Right: return "ArrowRight";
    case GDK_KEY_Up: case GDK_KEY_KP_Up: return "ArrowUp";
    case GDK_KEY_Down: case GDK_KEY_KP_Down: return "ArrowDown";
    case GDK_KEY_Page_Up: case GDK_KEY_KP_Page_Up: return "PageUp";
    case GDK_KEY_Page_Down: case GDK_KEY_KP_Page_Down: return "PageDown";
    case GDK_KEY_Shift_L: case GDK_KEY_Shift_R: return "Shift";
    case GDK_KEY_Control_L: case GDK_KEY_Control_R: return "Control";
    case GDK_KEY_Alt_L: case GDK_KEY_Alt_R: return "Alt";
    case GDK_KEY_Super_L: case GDK_KEY_Super_R: return "Meta";
    }
    gunichar c = gdk_keyval_to_unicode(key);
    if (c && g_unichar_isprint(c)) {
        g_unichar_to_utf8(c, glyph);
        return glyph;
    }
    return gdk_keyval_name(key);
}

// GTK sends key events to the window before its default handler forwards
// them to the focused widget. Capture outside-in, then bubble inside-out.
static gboolean field_key(GtkWindow *window, GdkEventKey *event, gpointer data) {
    (void)data;
    int node = focused_node(gtk_window_get_focus(window));
    if (rendering || node < 0) return FALSE;
    char glyph[8] = {0};
    const char *key = field_key_name(event->keyval, glyph);
    if (!key) return FALSE;
    int *path = g_new(int, ex_count());
    int count = 0;
    for (int i = node; i >= 0; i = ex_parent(i)) path[count++] = i;
    gboolean changed = FALSE, prevented = FALSE;
    int kind = event->type == GDK_KEY_PRESS ? EX_KEY_DOWN : EX_KEY_UP;
    for (int j = kind == EX_KEY_DOWN ? -count : 0; j < count; ++j) {
        int i = path[j < 0 ? -j - 1 : j];
        int mask = j < 0 ? EX_KEY_CAPTURE : kind;
        if ((ex_event_mask(i) & mask) && ex_event(i, mask, key)) {
            changed = TRUE;
            prevented |= ex_prevented();
        }
    }
    g_free(path);
    if (changed) refresh();
    return prevented;
}
#endif

#ifdef EX_NATIVE_SCROLL
typedef struct {
    GtkScrolledWindow *frame;
    int node;
    guint pending;
    double x, y;
} ScrollListener;

static void free_scroll_listener(gpointer data) {
    ScrollListener *s = data;
    if (s->pending) g_source_remove(s->pending);
    g_free(s);
}

static gboolean report_scroll(gpointer data) {
    ScrollListener *s = data;
    s->pending = 0;
    double x = gtk_adjustment_get_value(gtk_scrolled_window_get_hadjustment(s->frame));
    double y = gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(s->frame));
    if (s->x == x && s->y == y) return G_SOURCE_REMOVE;
    s->x = x;
    s->y = y;
    if (ex_visible(s->node) && ex_scroll(s->node, x, y)) refresh();
    return G_SOURCE_REMOVE;
}

// Adjustments change independently. Deliver one offset pair after both
// axes settle, outside the size-allocation callback.
static void scroll_changed(GtkAdjustment *adjustment, gpointer frame) {
    (void)adjustment;
    ScrollListener *s = g_object_get_data(G_OBJECT(frame), "scroll-listener");
    if (!s->pending) s->pending = g_idle_add(report_scroll, s);
}

static GtkPolicyType cross_scroll_policy(int i, bool hidden) {
    const char *overflow = property(i, "overflow-x");
    if (!(ex_event_mask(i) & EX_SCROLL_EVENT) ||
        (strcmp(overflow, "auto") && strcmp(overflow, "scroll"))) return GTK_POLICY_NEVER;
    return hidden ? GTK_POLICY_EXTERNAL : GTK_POLICY_AUTOMATIC;
}

static void listen_for_scroll(GtkScrolledWindow *frame, int i) {
    if (!(ex_event_mask(i) & EX_SCROLL_EVENT)) return;
    ScrollListener *s = g_new0(ScrollListener, 1);
    s->frame = frame;
    s->node = i;
    g_object_set_data_full(G_OBJECT(frame), "scroll-listener", s, free_scroll_listener);
    g_signal_connect_object(gtk_scrolled_window_get_hadjustment(frame), "value-changed",
                            G_CALLBACK(scroll_changed), frame, 0);
    g_signal_connect_object(gtk_scrolled_window_get_vadjustment(frame), "value-changed",
                            G_CALLBACK(scroll_changed), frame, 0);
}
#else
#define cross_scroll_policy(i, hidden) GTK_POLICY_NEVER
#define listen_for_scroll(frame, i) ((void)0)
#endif
