// Variable-height transcript with a real adjustment and viewport-sized
// native windows. Eager pages retain their complete text records. Lazy
// ones keep only keys and height estimates outside the visible range.
typedef struct {
    GtkWidget *widget;
    char *key;
    char *sender, *body, *meta;
    int height;
} MessageRow;

typedef struct {
    int node, version, count, first, end, width, height;
    int message, sender, body, meta, hit, reply;
    int *prefix;
    MessageRow *rows;
    GtkWidget *port;
    GtkAdjustment *adjustment;
    double drag_origin;
    bool lazy, active, positioning, follow;
    char *command;
    guint pending;
} History;

static int history_top(const History *h) {
    return (int)gtk_adjustment_get_value(h->adjustment);
}

static int history_limit(const History *h) {
    if (!h->count) return 0;
    return MAX(0, h->prefix[h->count] - h->height);
}

static int history_index(const History *h, int offset) {
    int lo = 0, hi = h->count;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (h->prefix[mid + 1] <= offset) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

static int history_lookup(const History *h, const char *key) {
    if (key)
        for (int i = 0; i < h->count; ++i)
            if (!strcmp(h->rows[i].key, key)) return i;
    return -1;
}

static void message_free(MessageRow *m) {
    g_clear_pointer(&m->sender, g_free);
    g_clear_pointer(&m->body, g_free);
    g_clear_pointer(&m->meta, g_free);
}

static void history_clear(History *h, bool detach) {
    for (int i = 0; i < h->count; ++i) {
        MessageRow *m = &h->rows[i];
        if (detach && m->widget) gtk_widget_destroy(m->widget);
        g_free(m->key);
        message_free(m);
    }
    g_clear_pointer(&h->rows, g_free);
    g_clear_pointer(&h->prefix, g_free);
    g_clear_pointer(&h->command, g_free);
    h->first = h->end = h->count = 0;
    h->active = false;
}

static void history_free(gpointer data) {
    History *h = data;
    if (h->pending) g_source_remove(h->pending);
    history_clear(h, false);
    g_object_unref(h->adjustment);
    g_free(h);
}

static void history_bind(History *h, int row) {
    if (!ex_list_bind(h->node, row)) return;
    MessageRow *m = &h->rows[row];
    if (m->body) return;
    m->body = g_strdup(ex_text(h->body));
    if (h->sender >= 0) m->sender = g_strdup(ex_text(h->sender));
    if (h->meta >= 0) m->meta = g_strdup(ex_text(h->meta));
}

static void reply_event(GtkWidget *w, bool swipe) {
    History *h = g_object_get_data(G_OBJECT(w), "history");
    int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "message-index"));
    if (!h->active || !ex_list_bind(h->node, row)) return;
    bool handled = swipe ? ex_event(h->hit, EX_SWIPE, "") : ex_press(h->reply);
    ex_list_bind(h->node, -1);
    if (handled) refresh();
}

static void press_reply(GtkButton *w, gpointer data) {
    (void)data;
    reply_event(GTK_WIDGET(w), false);
}

static void hold_message(GtkGestureLongPress *hold, double x, double y, gpointer data) {
    (void)x;
    (void)y;
    if (gtk_gesture_is_active(GTK_GESTURE(hold)))
        gtk_gesture_set_state(GTK_GESTURE(hold), GTK_EVENT_SEQUENCE_CLAIMED);
    reply_event(data, true);
}

static void drag_message(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    if (fabs(dx) < 5 && fabs(dy) < 5) return;
    if (dx <= fabs(dy)) {
        gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_DENIED);
        return;
    }
    if (gtk_gesture_is_active(GTK_GESTURE(gesture)))
        gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
    guint previous = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(data), "spring"));
    if (previous) {
        gtk_widget_remove_tick_callback(data, previous);
        g_object_set_data(G_OBJECT(data), "spring", NULL);
    }
    gtk_widget_set_margin_start(data, (int)MIN(dx, 72));
}

typedef struct {
    gint64 start;
    int shift;
} MessageReturn;

// Closed form of the authored spring (300, 30, 1) with zero initial velocity.
static gboolean settle_message(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    MessageReturn *state = data;
    double t = (gdk_frame_clock_get_frame_time(clock) - state->start) / 1e6;
    double wt = sqrt(75) * t;
    double x = state->shift * exp(-15 * t) * (cos(wt) + sqrt(3) * sin(wt));
    gtk_widget_set_margin_start(w, MAX(0, (int)round(x)));
    if (x > .5 && t < .35) return G_SOURCE_CONTINUE;
    g_object_set_data(G_OBJECT(w), "spring", NULL);
    return G_SOURCE_REMOVE;
}

static void release_message(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    (void)gesture;
    int followed = gtk_widget_get_margin_start(data);
    if (!followed || g_object_get_data(G_OBJECT(data), "spring")) return;
    MessageReturn *state = g_new(MessageReturn, 1);
    *state = (MessageReturn){g_get_monotonic_time(), followed};
    guint id = gtk_widget_add_tick_callback(data, settle_message, state, g_free);
    g_object_set_data(G_OBJECT(data), "spring", GUINT_TO_POINTER(id));
    if (dx > 48 && dx > fabs(dy)) reply_event(data, true);
}

static GtkWidget *history_label(int i, const char *text) {
    GtkWidget *w = make_widget(i);
    set_id(w, ex_id(i));
    gtk_label_set_text(GTK_LABEL(w), text);
    gtk_label_set_xalign(GTK_LABEL(w), 0);
    apply_theme(w, i);
    return w;
}

static GtkWidget *history_button(History *h, int row) {
    int i = h->reply;
    GtkWidget *button = gtk_button_new();
    set_id(button, ex_id(i));
    gtk_widget_set_halign(button, GTK_ALIGN_END);
    gtk_widget_set_focus_on_click(button, FALSE);
    gtk_container_add(GTK_CONTAINER(button), history_label(i + 1, ex_text(i + 1)));
    apply_theme(button, i);
    g_object_set_data(G_OBJECT(button), "history", h);
    g_object_set_data(G_OBJECT(button), "message-index", GINT_TO_POINTER(row));
    g_signal_connect(button, "clicked", G_CALLBACK(press_reply), NULL);
    return button;
}

static GtkWidget *history_hit(History *h, int row, GtkWidget *message) {
    GtkWidget *box = gtk_event_box_new();
    set_id(box, ex_id(h->hit));
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(box), FALSE);
    gtk_container_add(GTK_CONTAINER(box), message);
    g_object_set_data(G_OBJECT(box), "history", h);
    g_object_set_data(G_OBJECT(box), "message-index", GINT_TO_POINTER(row));
    GtkGesture *drag = gtk_gesture_drag_new(box);
    g_object_set_data_full(G_OBJECT(box), "swipe", drag, g_object_unref);
    g_signal_connect(drag, "drag-update", G_CALLBACK(drag_message), box);
    g_signal_connect(drag, "drag-end", G_CALLBACK(release_message), box);
    GtkGesture *hold = gtk_gesture_long_press_new(box);
    g_object_set_data_full(G_OBJECT(box), "hold", hold, g_object_unref);
    g_signal_connect(hold, "pressed", G_CALLBACK(hold_message), box);
    return box;
}

static GtkWidget *mount_message(History *h, int row) {
    MessageRow *m = &h->rows[row];
    history_bind(h, row);
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    if (h->sender < 0) {
        // A simple text row uses authored padding and the list width.
        GtkWidget *body = history_label(h->body, m->body);
        layout_widget(h->body, body);
        gtk_box_pack_start(GTK_BOX(root), body, TRUE, TRUE, 0);
    } else {
        int message = h->message, bubble = ex_parent(h->body);
        int parent = h->node + 1;
        int left = h->lazy ? pixels(property(parent, "padding-left")) : ex_padding_x(h->node);
        int right = h->lazy ? pixels(property(parent, "padding-right")) : ex_padding_x(h->node);
        int space = h->lazy ? ex_padding_top(parent) : ex_gap(h->node) / 2;
        GtkWidget *stack = gtk_box_new(GTK_ORIENTATION_VERTICAL, ex_gap(message));
        set_id(stack, ex_id(message));
        GtkAlign align = !strcmp(property(message, "align-items"), "flex-end") ? GTK_ALIGN_END : GTK_ALIGN_START;
        GtkWidget *from = history_label(h->sender, m->sender);
        gtk_widget_set_halign(from, align);
        gtk_box_pack_start(GTK_BOX(stack), from, FALSE, TRUE, 0);
        GtkWidget *card = make_widget(bubble);
        apply_theme(card, bubble);
        gtk_widget_set_halign(card, align);
        GtkWidget *body = history_label(h->body, m->body);
        GtkWidget *meta = history_label(h->meta, m->meta);
        gtk_container_add(GTK_CONTAINER(card), body);
        gtk_container_add(GTK_CONTAINER(card), meta);
        gtk_widget_show_all(card);
        int natural;
        gtk_widget_get_preferred_width(card, NULL, &natural);
        double percent = number(property(bubble, "max-width"), 100);
        int max_width = MAX(50, (int)((h->width - left - right) * percent / 100));
        gtk_label_set_max_width_chars(GTK_LABEL(body), 1);
        gtk_label_set_max_width_chars(GTK_LABEL(meta), 1);
        gtk_widget_set_size_request(card, MIN(max_width, natural), -1);
        gtk_box_pack_start(GTK_BOX(stack), card, FALSE, TRUE, 0);
        GtkWidget *row_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_set_margin_start(row_box, left);
        gtk_widget_set_margin_end(row_box, right);
        gtk_widget_set_margin_top(row_box, space);
        gtk_widget_set_margin_bottom(row_box, space);
        gtk_box_pack_start(GTK_BOX(row_box), h->hit < 0 ? stack : history_hit(h, row, stack), FALSE, TRUE, 0);
        if (h->reply >= 0) gtk_box_pack_start(GTK_BOX(row_box), history_button(h, row), FALSE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(root), row_box);
    }
    atk_object_set_role(gtk_widget_get_accessible(root), ATK_ROLE_LIST_ITEM);
    gtk_layout_put(GTK_LAYOUT(h->port), root, 0, 0);
    gtk_widget_show_all(root);
    int measured;
    gtk_widget_get_preferred_height_for_width(root, h->width, NULL, &measured);
    m->height = MAX(measured, pixels(property(h->body, "min-height")));
    gtk_widget_set_size_request(root, h->width, m->height);
    return root;
}

static void history_sum(History *h) {
    for (int j = 0; j < h->count; ++j) h->prefix[j + 1] = h->prefix[j] + h->rows[j].height;
}

static void history_position(History *h, int target, bool tail) {
    if (h->positioning || !h->active || !h->count || h->width < 32 || h->height < 2) return;
    h->positioning = true;
    int first = 0, end = 0;
    // Layout newly exposed rows before committing scrollbar coordinates.
    // Keep the chosen end attached while estimates become measured heights.
    for (int pass = 0; pass < 8; ++pass) {
        target = tail ? history_limit(h) : CLAMP(target, 0, history_limit(h));
        first = history_index(h, target);
        end = MIN(h->count, history_index(h, target + h->height - 1) + 1);
        bool measured = false;
        for (int j = first; j < end; ++j) {
            MessageRow *m = &h->rows[j];
            if (m->widget) continue;
            int estimate = m->height;
            m->widget = mount_message(h, j);
            if (m->height != estimate) measured = true;
        }
        if (!measured) break;
        history_sum(h);
    }
    ex_list_bind(h->node, -1);
    for (int j = 0; j < h->count; ++j) {
        MessageRow *m = &h->rows[j];
        if (!m->widget) continue;
        if (j < first || j >= end) {
            gtk_widget_destroy(m->widget);
            m->widget = NULL;
            if (h->lazy) message_free(m);
        } else gtk_layout_move(GTK_LAYOUT(h->port), m->widget, 0, h->prefix[j] - target);
    }
    h->first = first;
    h->end = end;
    gtk_adjustment_configure(h->adjustment, target, 0, MAX(h->height, h->prefix[h->count]),
                             72, h->height * .9, h->height);
    h->positioning = false;
}

static void update_history(GtkWidget *w) {
    History *h = g_object_get_data(G_OBJECT(w), "history");
    int i = h->node;
    if (!ex_visible(i)) {
        if (h->active) history_clear(h, true);
        return;
    }
    int count = ex_list_count(i), version = ex_list_version(i);
    const char *command = property(i, "scrollTop");
    bool moved = g_strcmp0(command, h->command) != 0;
    if (h->active && !moved && count == h->count && version == h->version) return;
    int old = history_top(h), anchor = history_index(h, old);
    char *key = anchor < h->count ? g_strdup(h->rows[anchor].key) : NULL;
    int inner = key ? old - h->prefix[anchor] : 0;
    bool follow = !strcmp(property(i, "scrollFollowEnd"), "true");
    bool tail = follow && (!h->active || old >= history_limit(h) - 2);
    if (moved && *command) {
        old = number(command, 0);
        if (old > 0) tail = true;
    }
    history_clear(h, true);
    h->lazy = !strcmp(property(i, "virtualized"), "true");
    h->command = g_strdup(command);
    h->active = true;
    h->follow = follow;
    h->count = count;
    h->version = version;
    h->rows = g_new0(MessageRow, count);
    h->prefix = g_new0(int, count + 1);
    h->sender = h->body = h->meta = h->hit = h->reply = -1;
    if (count && ex_list_bind(i, 0)) {
        for (int j = i + 1; j < ex_list_end(i); ++j) {
            if (ex_kind(j) == EX_BUTTON) h->reply = j;
            else if (ex_event_mask(j) & EX_SWIPE) h->hit = j;
            else if (ex_kind(j) == EX_TEXT && ex_kind(ex_parent(j)) != EX_BUTTON) {
                if (h->body < 0) h->body = j;
                else if (h->sender < 0) {
                    h->sender = h->body;
                    h->message = ex_parent(h->sender);
                    h->body = j;
                } else h->meta = j;
            }
        }
    }
    int estimate = count ? MAX(1, ex_list_offset(i, 1)) : 1;
    for (int j = 0; j < count; ++j) {
        h->rows[j].key = g_strdup(ex_list_key(i, j));
        h->rows[j].height = estimate;
        if (!h->lazy) history_bind(h, j);
    }
    ex_list_bind(i, -1);
    history_sum(h);
    int next = history_lookup(h, key);
    g_free(key);
    if (!moved && next >= 0) old = h->prefix[next] + inner;
    else if (!moved) old = 0;
    history_position(h, old, tail);
}

static void history_scroll(History *h, int offset) {
    if (h->positioning || !h->active || !h->count) return;
    bool top = offset <= 0, bottom = offset >= history_limit(h);
    history_position(h, offset, bottom);
    int i = h->node;
    bool changed = ex_scroll(i, 0, history_top(h));
    int kind = top ? EX_REACHSTART : bottom ? EX_REACHEND : 0;
    if (kind && (ex_event_mask(i) & kind)) changed |= ex_event(i, kind, "");
    if (changed) refresh();
}

static void history_adjusted(GtkAdjustment *adjustment, gpointer data) {
    history_scroll(data, gtk_adjustment_get_value(adjustment));
}

static gboolean history_wheel(GtkWidget *w, GdkEventScroll *event, gpointer data) {
    (void)w;
    History *h = data;
    double dx, dy = 0;
    if (!gdk_event_get_scroll_deltas((GdkEvent *)event, &dx, &dy))
        dy = (event->direction == GDK_SCROLL_DOWN) - (event->direction == GDK_SCROLL_UP);
    if (!dy) return FALSE;
    history_scroll(h, history_top(h) + dy * 72);
    return TRUE;
}

static gboolean history_key(GtkWidget *w, GdkEventKey *event, gpointer data) {
    (void)w;
    History *h = data;
    int offset = history_top(h);
    switch (event->keyval) {
    case GDK_KEY_Home: offset = 0; break;
    case GDK_KEY_End: offset = history_limit(h); break;
    case GDK_KEY_Down: offset += 72; break;
    case GDK_KEY_Up: offset -= 72; break;
    case GDK_KEY_Page_Down: offset += h->height; break;
    case GDK_KEY_Page_Up: offset -= h->height; break;
    default: return FALSE;
    }
    history_scroll(h, offset);
    return TRUE;
}

static void begin_history_drag(GtkGestureDrag *drag, double x, double y, gpointer data) {
    (void)drag;
    (void)x;
    (void)y;
    History *h = data;
    h->drag_origin = history_top(h);
}

static void drag_history(GtkGestureDrag *drag, double dx, double dy, gpointer data) {
    History *h = data;
    if (fabs(dy) <= fabs(dx) || fabs(dy) < 4) return;
    gtk_gesture_set_state(GTK_GESTURE(drag), GTK_EVENT_SEQUENCE_CLAIMED);
    history_scroll(h, h->drag_origin - dy);
}

static gboolean size_history(gpointer data) {
    History *h = data;
    h->pending = 0;
    bool tail = h->follow && (h->height <= 1 || history_top(h) >= history_limit(h) - 2);
    int width = gtk_widget_get_allocated_width(h->port);
    if (width != h->width)
        for (int j = h->first; j < h->end; ++j)
            if (h->rows[j].widget) {
                gtk_widget_destroy(h->rows[j].widget);
                h->rows[j].widget = NULL;
            }
    h->width = width;
    h->height = gtk_widget_get_allocated_height(h->port);
    history_position(h, history_top(h), tail);
    return G_SOURCE_REMOVE;
}

static void allocate_history(GtkWidget *w, GtkAllocation *size, gpointer data) {
    (void)w;
    History *h = data;
    if ((size->width != h->width || size->height != h->height) && !h->pending)
        h->pending = g_idle_add(size_history, h);
}

static void history_submit(GtkEntry *entry, gpointer data) {
    (void)entry;
    if (ex_submit(GPOINTER_TO_INT(data))) refresh();
}

static GtkWidget *history_widget(int i) {
    History *h = g_new0(History, 1);
    h->node = i;
    GtkWidget *w = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    g_object_set_data_full(G_OBJECT(w), "history", h, history_free);
    h->port = gtk_layout_new(NULL, NULL);
    h->adjustment = g_object_ref_sink(gtk_adjustment_new(0, 0, 1, 1, 1, 1));
    GtkWidget *bar = gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, h->adjustment);
    gtk_widget_set_can_focus(h->port, TRUE);
    gtk_widget_set_hexpand(h->port, TRUE);
    gtk_widget_set_vexpand(h->port, TRUE);
    gtk_widget_set_size_request(h->port, -1, MAX(80, pixels(property(i, "min-height"))));
    gtk_box_pack_start(GTK_BOX(w), h->port, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(w), bar, FALSE, TRUE, 0);
    atk_object_set_role(gtk_widget_get_accessible(h->port), ATK_ROLE_LIST);
    gtk_widget_add_events(h->port, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect_after(h->port, "size-allocate", G_CALLBACK(allocate_history), h);
    g_signal_connect(h->adjustment, "value-changed", G_CALLBACK(history_adjusted), h);
    g_signal_connect(h->port, "scroll-event", G_CALLBACK(history_wheel), h);
    g_signal_connect(h->port, "key-press-event", G_CALLBACK(history_key), h);
    GtkGesture *drag = gtk_gesture_drag_new(h->port);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(begin_history_drag), h);
    g_signal_connect(drag, "drag-update", G_CALLBACK(drag_history), h);
    g_object_set_data_full(G_OBJECT(h->port), "drag", drag, g_object_unref);
    return w;
}

#ifdef EX_GTK_TEST
GtkWidget *history_port(int *retained, int *mounted) {
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_list_end(i) || !ex_visible(i)) continue;
        History *h = g_object_get_data(G_OBJECT(widgets[i]), "history");
        if (mounted) *mounted = h->end - h->first;
        if (retained) *retained = h->lazy ? h->end - h->first : h->count;
        return h->port;
    }
    return NULL;
}
#endif
