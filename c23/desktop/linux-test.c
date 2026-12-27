// Drive the GTK controls and observe their rendered values, including the
// test IDs GTK exposes after an action. No direct access to the C23 model.
#include <gtk/gtk.h>
#include <string.h>

static GtkWidget *window;
static int failures;
#define CHECK(expr) do { \
    if (!(expr)) { \
        g_printerr("%s:%d: %s\n", __FILE__, __LINE__, #expr); \
        ++failures; \
    } \
} while (0)

static GtkWidget *find(GtkWidget *w, const char *id) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (id ? !g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id) : GTK_IS_LABEL(w))
        return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next)
        found = find(p->data, id);
    g_list_free(children);
    return found;
}

static void text(const char *id, const char *expected) {
    GtkWidget *w = find(window, id);
    const char *actual = GTK_IS_LABEL(w) ? gtk_label_get_text(GTK_LABEL(w)) : NULL;
    if (g_strcmp0(actual, expected)) {
        g_printerr("%s: expected '%s', got '%s'\n", id ? id : "first text",
                   expected, actual ? actual : "(missing)");
        ++failures;
    }
}

static void tap(const char *id) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w));
    if (GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w))
        gtk_button_clicked(GTK_BUTTON(w));
}

static void edit(const char *id, const char *value, gboolean enter) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_ENTRY(w) && gtk_widget_is_sensitive(w));
    if (!GTK_IS_ENTRY(w) || !gtk_widget_is_sensitive(w)) return;
    gtk_entry_set_text(GTK_ENTRY(w), value);
    if (enter) g_signal_emit_by_name(w, "activate");
}

static void blur(const char *id) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_ENTRY(w));
    if (!GTK_IS_ENTRY(w)) return;
    GdkEvent *event = gdk_event_new(GDK_FOCUS_CHANGE);
    event->focus_change.window = g_object_ref(gtk_widget_get_window(w));
    event->focus_change.in = FALSE;
    gtk_widget_send_focus_change(w, event);
    gdk_event_free(event);
}

static GtkWidget *ancestor(GtkWidget *w, const char *id) {
    while (w && (w = gtk_widget_get_parent(w)))
        if (!g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id)) return w;
    return NULL;
}

// The slot hosts in scripts/forma-select-walk.test.mjs must survive as
// separate native subtrees even though the two cards use the same IDs.
static void check_slots(void) {
    text("body", "body");
    text("glyph", "g");
    text("panel-fill", "panel fill");
    text("wrapped", "wrapped");
    GtkWidget *root = find(window, "root");
    GtkWidget *body = find(window, "body");
    GtkWidget *post = find(window, "post");
    GtkWidget *first = ancestor(body, "card");
    GtkWidget *second = ancestor(find(window, "wrapped"), "card");
    CHECK(first && second && first != second);
    CHECK(ancestor(find(window, "glyph"), "card") == first);
    CHECK(post && ancestor(first, "post") == post);
    CHECK(ancestor(second, "outer"));
    CHECK(ancestor(find(window, "panel-fill"), "frame"));
    CHECK(root);
    if (!root || !body || !post) return;
    CHECK(gtk_widget_get_allocated_width(root) == gtk_widget_get_allocated_width(window));
    int x = -1, y = -1;
    CHECK(gtk_widget_translate_coordinates(post, root, 0, 0, &x, &y));
    CHECK(x == 4 && y == 240);
    CHECK(gtk_widget_get_allocated_width(post) == gtk_widget_get_allocated_width(root) - 8);
    CHECK(gtk_widget_translate_coordinates(body, root, 0, 0, &x, &y));
    // Root left/top padding plus the three 2 px insets in Post and Card.
    CHECK(x == 10 && y == 246);
}

static void check_segments(GtkWidget *group) {
    CHECK(GTK_IS_BOX(group));
    if (!GTK_IS_BOX(group)) return;
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(group)), "Choice"));
    GList *children = gtk_container_get_children(GTK_CONTAINER(group));
    CHECK(g_list_length(children) == 3);
    const char *names[] = {"One", "Two", "Three"};
    for (int i = 0; i < 3; ++i) {
        GtkWidget *button = g_list_nth_data(children, i);
        CHECK(GTK_IS_RADIO_BUTTON(button));
        if (!GTK_IS_RADIO_BUTTON(button)) continue;
        CHECK(!g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), names[i]));
        CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)) == (i == 1));
    }
    g_list_free(children);
}

static void check_icon(GtkWidget *button, const char *fixture) {
    CHECK(GTK_IS_BUTTON(button));
    if (!GTK_IS_BUTTON(button)) return;
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(button)), "Add"));
    GtkWidget *face = gtk_bin_get_child(GTK_BIN(button));
    CHECK(GTK_IS_BOX(face));
    if (!GTK_IS_BOX(face)) return;
    GList *children = gtk_container_get_children(GTK_CONTAINER(face));
    GtkWidget *icon = g_list_nth_data(children, 0);
    CHECK(GTK_IS_DRAWING_AREA(icon) && gtk_widget_get_mapped(icon));
    g_list_free(children);
    if (g_str_has_suffix(fixture, "-icon"))
        text("label", "Add");
    else
        CHECK(gtk_widget_get_allocated_width(button) == 36);
    if (!strcmp(fixture, "icon-toggle-checked"))
        CHECK(GTK_IS_TOGGLE_BUTTON(button) && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)));
    const char *style = !strcmp(fixture, "icon-button-tonal") ? "tinted" :
                        !strcmp(fixture, "icon-button-outlined") ? "bordered" :
                        !strcmp(fixture, "filled-button-icon") ? "filled" : "plain";
    CHECK(gtk_style_context_has_class(gtk_widget_get_style_context(button), style));
}

static void check_desk(void) {
    text("heading", "Windows Desk");
    text("status", "Ready");
    GtkWidget *title = find(window, "title");
    GtkWidget *body = find(window, "body");
    GtkWidget *samples = find(window, "samples");
    GtkWidget *font = find(window, "font");
    GtkWidget *pin = find(window, "pin");
    CHECK(GTK_IS_ENTRY(title) && GTK_IS_TEXT_VIEW(body) && GTK_IS_BOX(samples));
    CHECK(GTK_IS_COMBO_BOX_TEXT(font) && GTK_IS_CHECK_BUTTON(pin));
    if (failures) return;
    CHECK(gtk_widget_get_allocated_width(samples) == 210);
    CHECK(gtk_widget_get_allocated_height(samples) == 180);
    CHECK(gtk_widget_get_allocated_height(title) == 38);
    CHECK(gtk_widget_get_allocated_height(font) == 32);
    CHECK(!g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(font)), "Segoe UI"));
    CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(font), "Georgia"));
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(body));
    CHECK(gtk_text_buffer_get_line_count(buffer) > 6);
    tap("checklist");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Today's checklist"));
    tap("scratch");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Scratchpad"));
    tap("pin");
    CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pin)));
    tap("new");
    CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pin)));
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Untitled"));
    CHECK(gtk_text_buffer_get_char_count(buffer) == 0);
    text("status", "Ready");
    gtk_text_buffer_insert_at_cursor(buffer, "Café\nSão Paulo", -1);
    text("status", "Unsaved changes");
    tap("save");
    text("status", "Ready");
    edit("title", "Viagem", FALSE);
    text("status", "Unsaved changes");
    GtkTextIter begin, end;
    gtk_text_buffer_get_bounds(buffer, &begin, &end);
    char *content = gtk_text_buffer_get_text(buffer, &begin, &end, TRUE);
    CHECK(!strcmp(content, "Café\nSão Paulo"));
    g_free(content);
    tap("welcome");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(title)), "Welcome to Windows Desk"));
    CHECK(!g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(font)), "Georgia"));
    text("status", "Ready");
}

static void key(GtkWidget *w, guint keyval, GdkModifierType state) {
    GdkEvent *event = gdk_event_new(GDK_KEY_PRESS);
    event->key.window = g_object_ref(gtk_widget_get_window(w));
    event->key.keyval = keyval;
    event->key.state = state;
    gdk_event_set_device(event, gdk_seat_get_keyboard(gdk_display_get_default_seat(gtk_widget_get_display(w))));
    gboolean handled = FALSE;
    g_signal_emit_by_name(w, "key-press-event", event, &handled);
    CHECK(handled);
    event->type = GDK_KEY_RELEASE;
    g_signal_emit_by_name(w, "key-release-event", event, &handled);
    gdk_event_free(event);
}

static void check_header(bool push) {
    text(NULL, "Library");
    GtkWidget *title = find(window, NULL);
    if (!title) return;
    GtkWidget *header = gtk_widget_get_parent(title);
    CHECK(atk_object_get_role(gtk_widget_get_accessible(header)) == ATK_ROLE_HEADER);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(title, window, 0, 0, &x, &y));
    CHECK(x == 16);
    // The Rust kernel's 52.6 px heading line and insets round to 53 px.
    CHECK(gtk_widget_get_allocated_height(header) == 53);
    if (!push) return;
    GtkWidget *button = find(window, "push");
    CHECK(GTK_IS_BUTTON(button));
    if (!button) return;
    CHECK(gtk_widget_translate_coordinates(button, window, 0, 0, &x, &y));
    CHECK(x == 0 && y == 453);
    for (int i = 0; i < 2; ++i) {
        tap("push");
        CHECK(!find(window, "push"));
        text(NULL, "Detail");
        if (i == 0) key(window, GDK_KEY_Left, GDK_MOD1_MASK);
        else key(window, GDK_KEY_Back, 0);
        text(NULL, "Library");
        CHECK(find(window, "push") == button);
    }
}

static void check_navigation(GtkWidget *bar) {
    CHECK(GTK_IS_BOX(bar));
    if (!GTK_IS_BOX(bar)) return;
    CHECK(atk_object_get_role(gtk_widget_get_accessible(bar)) == ATK_ROLE_PAGE_TAB_LIST);
    CHECK(gtk_widget_get_allocated_height(bar) == 57);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(bar, window, 0, 0, &x, &y));
    CHECK(x == 0 && y == gtk_widget_get_allocated_height(window) - 57);
    const char *labels[] = {"Home", "Starred", "Settings"};
    const char *panels[] = {"panel-home", "panel-starred", "panel-settings"};
    GList *children = gtk_container_get_children(GTK_CONTAINER(bar));
    CHECK(g_list_length(children) == 3);
    for (int i = 0; i < 3; ++i) {
        GtkWidget *tab = g_list_nth_data(children, i);
        CHECK(GTK_IS_TOGGLE_BUTTON(tab));
        if (!GTK_IS_TOGGLE_BUTTON(tab)) continue;
        AtkObject *accessible = gtk_widget_get_accessible(tab);
        CHECK(atk_object_get_role(accessible) == ATK_ROLE_PAGE_TAB);
        CHECK(!g_strcmp0(atk_object_get_name(accessible), labels[i]));
        CHECK(gtk_widget_get_allocated_width(tab) == gtk_widget_get_allocated_width(bar) / 3);
        CHECK(gtk_widget_get_allocated_height(tab) == 56);
        CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(tab)) == (i == 0));
        if (i > 0) gtk_button_clicked(GTK_BUTTON(tab));
        CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(tab)));
        for (int k = 0; k < 3; ++k) CHECK(!!find(window, panels[k]) == (k == i));
        GtkWidget *panel = find(window, panels[i]);
        if (panel) {
            AtkRelationSet *set = atk_object_ref_relation_set(accessible);
            CHECK(atk_relation_set_contains_target(set, ATK_RELATION_CONTROLLER_FOR,
                                                   gtk_widget_get_accessible(panel)));
            g_object_unref(set);
            if (!i) CHECK(gtk_widget_get_allocated_height(panel) == y);
        }
    }
    if (!failures) {
        GtkWidget *home = children->data, *last = g_list_last(children)->data;
        key(last, GDK_KEY_Right, 0);
        CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == home);
        CHECK(find(window, "panel-settings"));
        gtk_button_clicked(GTK_BUTTON(home));
        CHECK(find(window, "panel-home"));
        CHECK(!find(window, "panel-settings"));
        CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(last)));
    }
    g_list_free(children);
}

static gboolean drive(gpointer data) {
    const char *fixture = data;
    GtkWidget *specimen = find(window, "specimen");
    if (!strcmp(fixture, "hello")) {
        text(NULL, "Hello world");
    } else if (!strcmp(fixture, "select-walk-fixture")) {
        check_slots();
    } else if (!strcmp(fixture, "windows-desk")) {
        check_desk();
    } else if (!strcmp(fixture, "material-specimens")) {
        text(NULL, "Launch with x_plan naming a specimen's plan.");
    } else if (!strcmp(fixture, "navigation-bar")) {
        check_navigation(specimen);
    } else if (!strcmp(fixture, "top-app-bar") || !strcmp(fixture, "top-app-bar-up")) {
        check_header(g_str_has_suffix(fixture, "-up"));
    } else if (!strcmp(fixture, "counter")) {
        text("msg", "hi: 0 (0)");
        tap("inc");
        text("msg", "hi: 1 (2)");
        tap("add");
        text("msg", "hi!: 7 (14)");
    } else if (!strcmp(fixture, "input-change")) {
        edit("first", "Ad", FALSE);
        text("full", "");
        edit("first", "Ada", TRUE);
        text("full", "Ada");
        blur("first");
        edit("last", "Lovelace", FALSE);
        text("full", "Ada");
        blur("last");
        text("full", "Ada Lovelace");
        text("meta", "last 2");
        edit("first", "João", TRUE);
        edit("last", "Gonçalves", TRUE);
        text("full", "João Gonçalves");
        edit("first", "", TRUE);
        text("full", "Gonçalves");
        text("meta", "last 5");
    } else if (!strcmp(fixture, "testid-dynamic")) {
        tap("btn-a");
        text("hits", "1");
        tap("flip");
        tap("btn-a");
        tap("btn-b");
        text("hits", "121");
    } else if (!strcmp(fixture, "when-else")) {
        text("zero", "zero");
        tap("inc");
        text("nonzero", "n=1");
        CHECK(!find(window, "zero"));
        tap("inc");
        CHECK(!find(window, "reset"));
        tap("inc");
        text("many", "many");
        tap("reset");
        text("zero", "zero");
        CHECK(!find(window, "nonzero"));
    } else if (g_str_has_prefix(fixture, "text-field-")) {
        CHECK(GTK_IS_ENTRY(specimen));
        if (GTK_IS_ENTRY(specimen)) {
            CHECK(gtk_widget_is_sensitive(specimen) == !!strcmp(fixture, "text-field-disabled"));
            CHECK(gtk_widget_get_allocated_width(specimen) == 280);
            CHECK(gtk_widget_get_allocated_height(specimen) == 36);
            CHECK(gtk_widget_get_halign(specimen) == GTK_ALIGN_START);
            const char *value = !strcmp(fixture, "text-field-empty") ? "" : "Moby-Dick";
            CHECK(!g_strcmp0(gtk_entry_get_text(GTK_ENTRY(specimen)), value));
            CHECK(!g_strcmp0(gtk_entry_get_placeholder_text(GTK_ENTRY(specimen)), "Title"));
        }
    } else if (!strcmp(fixture, "radio-selected") || !strcmp(fixture, "radio-unselected")) {
        CHECK(GTK_IS_RADIO_BUTTON(specimen));
        if (GTK_IS_RADIO_BUTTON(specimen)) {
            bool checked = !strcmp(fixture, "radio-selected");
            CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(specimen)) == checked);
            CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(specimen)), "Choice"));
        }
    } else if (!strcmp(fixture, "segmented-buttons")) {
        check_segments(specimen);
    } else if (g_str_has_prefix(fixture, "icon-") || g_str_has_suffix(fixture, "-icon")) {
        check_icon(specimen, fixture);
    } else if (!strcmp(fixture, "checkbox-checked") || !strcmp(fixture, "checkbox-unchecked")) {
        CHECK(GTK_IS_CHECK_BUTTON(specimen));
        if (GTK_IS_CHECK_BUTTON(specimen)) {
            bool checked = !strcmp(fixture, "checkbox-checked");
            CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(specimen)) == checked);
            CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(specimen)), "Done"));
        }
    } else if (!strcmp(fixture, "filled-button-disabled") || !strcmp(fixture, "text-button")
               || !strcmp(fixture, "filled-button") || !strcmp(fixture, "tonal-button-disabled")
               || !strcmp(fixture, "tonal-button") || !strcmp(fixture, "outlined-button")) {
        CHECK(GTK_IS_BUTTON(specimen));
        if (GTK_IS_BUTTON(specimen)) {
            bool disabled = g_str_has_suffix(fixture, "-disabled");
            CHECK(gtk_widget_is_sensitive(specimen) == !disabled);
            CHECK(gtk_widget_get_halign(specimen) == GTK_ALIGN_START);
            CHECK(gtk_widget_get_allocated_height(specimen) == 36);
            text("label", "Save");
        }
    } else {
        g_printerr("Unknown GTK fixture '%s'\n", fixture);
        ++failures;
    }
    g_print("%s: %d failure(s)\n", fixture, failures);
    gtk_widget_destroy(window);
    return G_SOURCE_REMOVE;
}

int test_window(GtkWidget *w, const char *fixture) {
    window = w;
    g_idle_add(drive, (gpointer)fixture);
    gtk_main();
    return failures != 0;
}
