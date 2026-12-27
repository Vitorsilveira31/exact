// The timeline, reading thread and matched lines share the list viewport
// but have different row templates. Measure mounted text at its actual width.
typedef struct { int list, row, action; } ConversationPress;

static void conversation_select(GtkButton *button, gpointer data) {
    (void)button;
    ConversationPress press = *(ConversationPress *)data;
    if (!ex_list_bind(press.list, press.row)) return;
#ifdef EX_FILES_HOST
    int modifiers = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "file-modifiers"));
    g_object_set_data(G_OBJECT(button), "file-modifiers", NULL);
    bool changed = !strcmp(ex_dom_id(press.list), "entries") ?
                   ex_mouse_press(press.action, modifiers) : ex_press(press.action);
#elif defined(EX_SHEET_HOST)
    int modifiers = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "cell-modifiers"));
    g_object_set_data(G_OBJECT(button), "cell-modifiers", NULL);
    bool changed = ex_mouse_press(press.action, modifiers);
#else
    bool changed = ex_press(press.action);
#endif
    ex_list_bind(press.list, -1);
    if (changed) refresh();
}

static GtkWidget *conversation_record(int list, int row) {
    int root = list + 1, end = ex_list_end(list);
    GtkWidget **items = g_new0(GtkWidget *, end - root);
    for (int i = root; i < end; ++i) {
        if (!ex_visible(i)) continue;
        int kind = ex_kind(i);
        GtkWidget *w;
        if (kind == EX_BUTTON) {
            w = ex_rich_button(i) ? gtk_button_new() : gtk_button_new_with_label(ex_text(i));
            gtk_widget_set_sensitive(w, !ex_disabled(i));
            ConversationPress *press = g_new(ConversationPress, 1);
            *press = (ConversationPress){list, row, i};
            g_object_set_data_full(G_OBJECT(w), "conversation-row", press, g_free);
            g_signal_connect(w, "clicked", G_CALLBACK(conversation_select), press);
#ifdef EX_PLAYER_HOST
            g_object_set_data_full(G_OBJECT(w), "track-id", g_strdup(ex_dom_id(i)), g_free);
            g_object_set_data(G_OBJECT(w), "queue-list", GINT_TO_POINTER(list + 1));
            g_object_set_data(G_OBJECT(w), "queue-row", GINT_TO_POINTER(row + 1));
            if (ex_event_mask(i) & 65536)
                g_object_set_data(G_OBJECT(w), "queue-key", GINT_TO_POINTER(i));
            if (*property(i, "reorderFor")) player_drag(w);
#endif
#ifdef EX_FILES_HOST
            files_record(w, list, row, i);
#endif
#ifdef EX_SHEET_HOST
            g_signal_connect(w, "button-press-event", G_CALLBACK(sheet_button), NULL);
            gtk_widget_set_can_focus(w, FALSE);
#endif
            if (*ex_label(i)) atk_object_set_name(gtk_widget_get_accessible(w), ex_label(i));
#if defined(EX_FIELDBOOK_HOST) || defined(EX_SHOP_HOST)
            if (ex_rich_button(i)) {
                bool horizontal = !strcmp(property(i, "flex-direction"), "row");
                GtkWidget *body = gtk_box_new(horizontal ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL, ex_gap(i));
                gtk_container_add(GTK_CONTAINER(w), body);
                gtk_widget_set_margin_bottom(w, ex_gap(list));
            }
#endif
            if (i == root) gtk_button_set_relief(GTK_BUTTON(w), GTK_RELIEF_NONE);
        } else if (kind == EX_TEXT) w = gtk_label_new(NULL);
        else {
            w = gtk_box_new(kind == EX_ROW ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL, ex_gap(i));
            if (ex_padding(i)) gtk_container_set_border_width(GTK_CONTAINER(w), ex_padding(i));
            if (ex_padding_x(i) > ex_padding(i)) {
                gtk_widget_set_margin_start(w, ex_padding_x(i) - ex_padding(i));
                gtk_widget_set_margin_end(w, ex_padding_x(i) - ex_padding(i));
            }
#ifndef EX_SHOP_HOST
            if (*property(i, "padding-bottom"))
                gtk_widget_set_margin_bottom(w, pixels(property(i, "padding-bottom")));
#endif
        }
#ifdef EX_SHEET_HOST
        if (kind == EX_ROW) g_signal_connect_after(w, "size-allocate", G_CALLBACK(sheet_allocate), NULL);
        if (kind == EX_TEXT) {
            gtk_widget_set_margin_start(w, pixels(property(ex_parent(i), "padding-left")));
            gtk_widget_set_margin_end(w, pixels(property(ex_parent(i), "padding-right")));
            gtk_widget_set_vexpand(w, TRUE);
        }
#endif
        items[i - root] = w;
        style_record(w, i);
        if (kind == EX_TEXT) {
            gtk_label_set_xalign(GTK_LABEL(w), 0);
#ifndef EX_PLAYER_HOST
            gtk_label_set_max_width_chars(GTK_LABEL(w), 1);
#endif
            gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
            gtk_label_set_line_wrap_mode(GTK_LABEL(w), PANGO_WRAP_WORD_CHAR);
            modern_label(w, i);
#ifdef EX_SHEET_HOST
            gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
            gtk_label_set_xalign(GTK_LABEL(w), !strcmp(property(i, "text-align"), "right") ? 1 : 0);
#endif
#if defined(EX_FIELDBOOK_HOST) || defined(EX_SHOP_HOST)
            int limit = pixels(property(i, "line-clamp"));
            if (limit > 0) {
                gtk_label_set_lines(GTK_LABEL(w), limit);
                gtk_label_set_ellipsize(GTK_LABEL(w), PANGO_ELLIPSIZE_END);
            }
#endif
            if (!strcmp(property(i, "white-space"), "nowrap")) {
                gtk_label_set_line_wrap(GTK_LABEL(w), FALSE);
                gtk_label_set_ellipsize(GTK_LABEL(w), PANGO_ELLIPSIZE_END);
            }
        }
        int h = MAX(ex_height(i), pixels(property(i, "min-height")));
        if (ex_width(i) || h) gtk_widget_set_size_request(w, ex_width(i) ? ex_width(i) : -1, h ? h : -1);
#if defined(EX_PLAYER_HOST) || defined(EX_FILES_HOST)
        if (*property(i, "padding-left")) gtk_widget_set_margin_start(w, pixels(property(i, "padding-left")));
        if (!strcmp(property(ex_parent(i), "align-items"), "center")) gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
        if (*property(i, "padding-right")) gtk_widget_set_margin_end(w, pixels(property(i, "padding-right")));
#endif
#ifdef EX_SHOP_HOST
        shop_record(w, i, list);
#endif
        if (i == root) continue;
        GtkWidget *parent = items[ex_parent(i) - root];
#if defined(EX_FIELDBOOK_HOST) || defined(EX_SHOP_HOST)
        if (GTK_IS_BUTTON(parent)) parent = gtk_bin_get_child(GTK_BIN(parent));
#endif
        if (GTK_IS_BUTTON(parent)) gtk_container_add(GTK_CONTAINER(parent), w);
        else gtk_box_pack_start(GTK_BOX(parent), w, ex_flex(i) > 0, TRUE, 0);
    }
    GtkWidget *item = items[0];
    g_free(items);
    return item;
}

static void conversation_reset(RecordList *list) {
    int i = list->node;
    GHashTableIter it;
    gpointer child;
    g_hash_table_iter_init(&it, list->items);
    while (g_hash_table_iter_next(&it, NULL, &child)) {
        GtkWidget *item = child;
        if (gtk_widget_get_parent(item)) gtk_container_remove(GTK_CONTAINER(list->port), item);
    }
    g_hash_table_remove_all(list->items);
    list->version = ex_list_version(i);
    list->count = ex_list_count(i);
    list->measured_width = list->width;
    list->first = list->end = 0;
    g_free(list->prefix);
    list->prefix = g_new0(int, list->count + 1);
    int estimate = MAX(1, ex_list_offset(i, 1));
    for (int row = 1; row <= list->count; ++row) list->prefix[row] = estimate * row;
    list->extent = list->prefix[list->count];
}

static void conversation_measure(RecordList *list, GtkWidget *item, int row, int width) {
    gtk_widget_set_size_request(item, width, -1);
    gtk_widget_show_all(item);
    int height;
    gtk_widget_get_preferred_height_for_width(item, width, NULL, &height);
    int delta = MAX(1, height) - (list->prefix[row + 1] - list->prefix[row]);
    if (!delta) return;
    for (int j = row + 1; j <= list->count; ++j) list->prefix[j] += delta;
    list->extent += delta;
}

static void conversation_target(RecordList *list) {
    int target = list->requested - 1;
    if (target < 0 || target >= list->count) return;
    int top = list->prefix[target], bottom = list->prefix[target + 1];
    if (list->block == 1) list->offset = top;
    else if (list->block == 2) list->offset = bottom - list->height;
    else if (list->offset > top) list->offset = top;
    else if (bottom > list->offset + list->height) list->offset = MIN(top, bottom - list->height);
    list->offset += list->shift;
}

#if !defined(EX_FIELDBOOK_HOST) && !defined(EX_SHOP_HOST)
static void conversation_scroll(const Json *args) {
    const char *id = json_text(json_member(args, "id"));
    const char *block = json_text(json_member(args, "block"));
    const Json *value = json_member(args, "key");
    if (!*id || !value) return;
    char key[64];
    if (value->kind == J_NUMBER) g_snprintf(key, sizeof key, "%.0f", value->number);
    else g_strlcpy(key, json_text(value), sizeof key);
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i) || !ex_list_end(i) || strcmp(ex_dom_id(i), id)) continue;
        RecordList *list = g_object_get_data(G_OBJECT(widgets[i]), "records");
        if (!list) return;
        for (int row = 0; row < list->count; ++row) {
            if (strcmp(ex_list_key(i, row), key)) continue;
            list->requested = row + 1;
            list->block = !strcmp(block, "start") ? 1 : !strcmp(block, "end") ? 2 : 0;
            list->shift = (int)json_num(json_member(args, "offset"));
            position_items(list);
            return;
        }
    }
}

#endif

#ifdef EX_PLAYER_HOST
static void player_dragging(GtkGestureDrag *drag, double x, double y, gpointer data) {
    (void)x;
    (void)data;
    if (fabs(y) > 5) gtk_gesture_set_state(GTK_GESTURE(drag), GTK_EVENT_SEQUENCE_CLAIMED);
}

static void player_drop(GtkGestureDrag *drag, double x, double y, gpointer data) {
    (void)x;
    (void)data;
    if (fabs(y) < 5) return;
    GtkWidget *button = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(drag));
    ConversationPress press = *(ConversationPress *)g_object_get_data(G_OBJECT(button), "conversation-row");
    RecordList *list = g_object_get_data(G_OBJECT(widgets[press.list]), "records");
    if (!list || press.row >= list->count) return;
    double center = (list->prefix[press.row] + list->prefix[press.row + 1]) / 2.0 + y;
    int before = 0;
    while (before < list->count && center > (list->prefix[before] + list->prefix[before + 1]) / 2.0)
        ++before;
    move_track(press.list, press.row, before);
}

static void player_drag(GtkWidget *button) {
    GtkGesture *drag = gtk_gesture_drag_new(button);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(drag), GTK_PHASE_CAPTURE);
    g_signal_connect(drag, "drag-update", G_CALLBACK(player_dragging), NULL);
    g_signal_connect(drag, "drag-end", G_CALLBACK(player_drop), NULL);
    g_object_set_data_full(G_OBJECT(button), "player-drag", drag, g_object_unref);
}
#endif
