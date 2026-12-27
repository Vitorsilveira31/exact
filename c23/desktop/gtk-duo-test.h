extern GtkWidget *current_popover(void);

static void duo_focus_field(const char *id) {
    GtkWidget *field = find(window, id);
    CHECK(GTK_IS_ENTRY(field));
    if (!GTK_IS_ENTRY(field)) return;
    gtk_widget_grab_focus(field);
    // Xvfb without a window manager does not always activate the window.
    gboolean handled = FALSE;
    GdkEventFocus event = { .type = GDK_FOCUS_CHANGE, .in = TRUE, .window = gtk_widget_get_window(field) };
    g_signal_emit_by_name(field, "focus-in-event", &event, &handled);
}

static void check_duo_fold(void) {
    modern_idle(150);
    text("fold-title", "Fold");
    text("fact-posture", "continuous");
    text("fact-h", "1");
    text("fact-v", "1");
    text("detail-title", "The division region");
    tap("item-2");
    text("detail-title", "Two postures, no more");
    tap("item-24");
    text("detail-title", "The margins are UIKit's");
    CHECK(card_axis("pane-list", false) < card_axis("pane-detail", false));
    key(window, GDK_KEY_3, GDK_CONTROL_MASK);
    modern_idle(100);
    text("fact-v", "2");
    text("fact-posture", "folded");
    CHECK(card_axis("pane-list", true) < card_axis("pane-detail", true));
    key(window, GDK_KEY_2, GDK_CONTROL_MASK);
    modern_idle(100);
    text("fact-h", "2");
    text("fact-v", "1");
    CHECK(card_axis("pane-list", false) < card_axis("pane-detail", false));
    key(window, GDK_KEY_1, GDK_CONTROL_MASK);
    gtk_window_resize(GTK_WINDOW(window), 480, 760);
    for (int n = 0; n < 40 && card_axis("pane-list", true) == card_axis("pane-detail", true); ++n)
        modern_idle(75);
    text("fact-posture", "continuous");
    CHECK(card_axis("pane-list", true) < card_axis("pane-detail", true));
    gtk_window_resize(GTK_WINDOW(window), 940, 760);
    modern_idle(140);
}

static void check_duo_editor(void) {
    tap("tab-combos");
    modern_idle(110);
    text("combos-title", "Combinations");
    tap("open-note");
    modern_idle(120);
    text("note-title", "Note");
    CHECK(!find(window, "tab-bar"));
    duo_focus_field("note-title-input");
    edit("note-title-input", "ABC", FALSE);
    text("note-state", "editing");
    tap("note-dismiss");
    text("note-state", "idle");
    GtkWidget *body = find(window, "note-textarea");
    CHECK(GTK_IS_TEXT_VIEW(body));
    if (GTK_IS_TEXT_VIEW(body)) gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(body)), "body", -1);
    GtkWidget *sheet = find(window, "note-sheet");
    GtkWidget *handle = find(window, "sheet-handle");
    GtkWidget *frame = sheet ? g_object_get_data(G_OBJECT(sheet), "frame") : NULL;
    GtkWidget *box = handle ? g_object_get_data(G_OBJECT(handle), "frame") : NULL;
    GtkGesture *drag = box ? g_object_get_data(G_OBJECT(box), "duo-drag") : NULL;
    CHECK(drag && frame && gtk_widget_get_allocated_height(frame) == 400);
    if (drag && frame) {
        g_signal_emit_by_name(drag, "drag-begin", 0., 0.);
        g_signal_emit_by_name(drag, "drag-update", 0., 170.);
        g_signal_emit_by_name(drag, "drag-end", 0., 170.);
        modern_idle(150);
        CHECK(gtk_widget_get_allocated_height(frame) == 200);
    }
    tap("note-back");
    text("draft-echo", "Draft so far: ABC / body");
    CHECK(find(window, "tab-bar"));
    tap("open-geometry");
    modern_idle(150);
    tap("sa-geometry-measure");
    CHECK(find(window, "sa-geometry-window"));
    tap("back");
    tap("open-dialog");
    tap("dialog-open-centred");
    CHECK(find(window, "dialog-centred") && ex_dialog() >= 0);
    tap("dialog-centred-close");
    CHECK(ex_dialog() < 0);
    tap("back");
    tap("open-popover");
    modern_idle(100);
    tap("popover-open-stays");
    CHECK(current_popover());
    tap("popover-done");
    CHECK(!current_popover());
    tap("back");
}

static GtkWidget *duo_control(GtkWidget *w, GType type) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (G_TYPE_CHECK_INSTANCE_TYPE(w, type)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *result = NULL;
    for (GList *p = children; p && !result; p = p->next) result = duo_control(p->data, type);
    g_list_free(children);
    return result;
}

static void check_duo_guides(void) {
    tap("open-feedback");
    modern_idle(100);
    int top = card_axis("feedback-chip", true);
    tap("feedback-wrap");
    modern_idle(100);
    CHECK(card_axis("feedback-chip", true) == top + 220);
    tap("feedback-reset");
    modern_idle(100);
    CHECK(card_axis("feedback-chip", true) == top);
    tap("back");
    tap("open-native-views");
    CHECK(find(window, "sa-native-list") && named_widget(window, "Web page safe area in CSS pixels"));
    tap("sa-native-toggle");
    CHECK(named_widget(window, "Extend reach"));
    tap("back");
    tap("open-scroll-owner");
    GtkWidget *view = duo_control(window, GTK_TYPE_COMBO_BOX);
    CHECK(view && duo_control(window, GTK_TYPE_SEARCH_ENTRY));
    if (view) {
        gtk_combo_box_set_active(GTK_COMBO_BOX(view), 1);
        CHECK(!duo_control(window, GTK_TYPE_SEARCH_ENTRY));
        click_name("Count");
        CHECK(named_widget(window, "Count 1"));
    }
    tap("back");
    tap("open-split-search");
    tap("open-cards");
    GtkWidget *search = duo_control(window, GTK_TYPE_SEARCH_ENTRY);
    CHECK(search);
    if (search) gtk_entry_set_text(GTK_ENTRY(search), "mock");
    text("split-search-text", "Search: mock");
    tap("back");
    tap("back");
}

static void duo_wait_focus(const char *id) {
    GtkWidget *widget = find(window, id);
    CHECK(widget);
    if (!widget) return;
    for (int n = 0; n < 50 && gtk_window_get_focus(GTK_WINDOW(window)) != widget; ++n) modern_idle(50);
    if (gtk_window_get_focus(GTK_WINDOW(window)) != widget) {
        g_printerr("Waiting for focus on %s\n", id);
        failures++;
    }
}

static void check_duo_keyboard(void) {
    tap("tab-keyboard");
    modern_idle(120);
    GtkWidget *password = find(window, "keyboard-password");
    CHECK(GTK_IS_ENTRY(password) && !gtk_entry_get_visibility(GTK_ENTRY(password)));
    tap("keyboard-open-editor");
    modern_idle(130);
    CHECK(find(window, "keyboard-editor"));
    tap("keyboard-dismiss-back");
    tap("keyboard-open-handoff");
    duo_wait_focus("keyboard-editor");
    tap("back");
    duo_wait_focus("keyboard-return");
    tap("keyboard-open-form");
    tap("keyboard-focus-last");
    duo_wait_focus("keyboard-last");
    tap("keyboard-focus-first");
    duo_wait_focus("keyboard-first");
    tap("keyboard-form-done");
    tap("back");
    tap("keyboard-open-search");
    duo_wait_focus("keyboard-search-field");
    duo_focus_field("keyboard-search-field");
    edit("keyboard-search-field", "sample", FALSE);
    tap("back");
    CHECK(named_widget(window, "Last committed search: sample. Blurs: 1."));
}

static void check_duo_panes(void) {
    tap("tab-panes");
    modern_idle(110);
    edit("panes-workspace-draft", "memo", FALSE);
    text("panes-workspace-echo", "memo");
    tap("panes-workspace-increment");
    text("panes-workspace-count", "1");
    tap("panes-workspace-clear");
    CHECK(find(window, "panes-workspace-confirmation"));
    tap("panes-workspace-confirm");
    text("panes-workspace-echo", "");
    tap("panes-next");
    tap("pushed-back");
    tap("tab-arrangement");
    modern_idle(180);
    text("arrangement-1-title", "Arrangement");
    CHECK(find(window, "arrangement-1-primary-row-150"));
    unsigned blue = pixel(find(window, "arrangement-1-primary-row-1"), 6, 6);
    unsigned orange = pixel(find(window, "arrangement-1-secondary-row-1"), 6, 6);
    CHECK((blue & 255) > (blue >> 16) && (orange >> 16) > (orange & 255));
    CHECK(card_axis("arrangement-1-primary", false) < card_axis("arrangement-1-secondary", false));
    tap("arrangement-1-next");
    text("arrangement-2-title", "Arrangement 2");
    tap("back");
    text("arrangement-1-title", "Arrangement");
}

static void check_duo(void) {
    check_duo_fold();
    tap("tab-images");
    text("images-title", "Images");
    CHECK(find(window, "image-list") && !find(window, "image-row-1"));
    check_duo_editor();
    check_duo_guides();
    check_duo_keyboard();
    check_duo_panes();
    tap("tab-reflow");
    modern_idle(170);
    text("reflow-title", "Reflow");
    CHECK(find(window, "document"));
    text("feed-title", "Feed");
    CHECK(find(window, "feed-200"));
    tap("tab-fold");
    text("detail-title", "The margins are UIKit's");
}
