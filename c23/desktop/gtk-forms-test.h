#ifdef EX_HTTP_HOST
extern bool allows_inventory(const char *url, const char *method);

static gint inventory_patches, inventory_lists, inventory_items, inventory_rejected;

long test_inventory(const char *url, bool patch, const char *body, curl_write_callback output, void *data) {
    static const char base[] = "http://127.0.0.1:43189/api/items";
    if (!g_str_has_prefix(url, base)) return 0;
    const char *path = url + sizeof base - 1;
    const char *pencils = "{\"id\":1,\"title\":\"Pencils\",\"quantity\":3}";
    const char *pens = "{\"id\":1,\"title\":\"Pens\",\"quantity\":4}";
    const char *folders = "{\"id\":2,\"title\":\"Folders\",\"quantity\":5}";
    const char *first = g_atomic_int_get(&inventory_patches) >= 2 ? pens : pencils;
    const char *reply = NULL;
    char list[256];
    int status = 200;
    if (patch) {
        if (strcmp(path, "/1") || strcmp(body, "{\"id\":\"1\",\"title\":\"Pens\",\"quantity\":4}")) {
            g_atomic_int_inc(&inventory_rejected);
            return 404;
        }
        int n = g_atomic_int_add(&inventory_patches, 1);
        status = n == 0 ? 409 : 200;
        reply = n == 0 ? "{}" : pens;
    } else if (!*path && !*body) {
        g_atomic_int_inc(&inventory_lists);
        g_snprintf(list, sizeof list, "[%s,%s]", first, folders);
        reply = list;
    } else if (!*body && (!strcmp(path, "/1") || !strcmp(path, "/2"))) {
        g_atomic_int_inc(&inventory_items);
        reply = path[1] == '1' ? first : folders;
    } else {
        g_atomic_int_inc(&inventory_rejected);
        return 404;
    }
    size_t n = strlen(reply);
    return output((char *)reply, 1, n, data) == n ? status : 0;
}

static void inventory_entry(const char *id, const char *expected) {
    GtkWidget *field = find(window, id);
    CHECK(GTK_IS_ENTRY(field) && !strcmp(gtk_entry_get_text(GTK_ENTRY(field)), expected));
}

static void check_forms(void) {
    CHECK(!allows_inventory("http://127.0.0.1:43189/api/items", "PATCH"));
    CHECK(!allows_inventory("http://127.0.0.1:43189/api/items/2", "POST"));
    CHECK(!allows_inventory("http://127.0.0.1:43189/api/items/..", "PATCH"));
    CHECK(!allows_inventory("http://127.0.0.1:43189/api/items/2?type=x", "GET"));
    CHECK(!allows_inventory("http://127.0.0.1:43189/api/items/1/2", "GET"));
    CHECK(!allows_inventory("http://127.0.0.1:43188/api/items/1", "PATCH"));
    drain_requests();
    CHECK(find(window, "items-pane") && named_widget(window, "Pencils"));
    tap("item-1");
    GtkWidget *title = find(window, "title");
    CHECK(title && find(window, "loading-item") && !gtk_editable_get_editable(GTK_EDITABLE(title)));
    if (!title) return;
    drain_requests();
    CHECK(gtk_editable_get_editable(GTK_EDITABLE(title)));
    inventory_entry("title", "Pencils");
    inventory_entry("quantity", "3");
    edit("title", "  ", FALSE);
    text("title-error", "Enter a title.");
    CHECK(gtk_style_context_has_class(gtk_widget_get_style_context(title), "error"));
    edit("quantity", "1.25", FALSE);
    text("quantity-error", "Enter a whole quantity of zero or more.");
    CHECK(!gtk_widget_is_sensitive(find(window, "save")));
    edit("quantity", "4", FALSE);
    edit("title", "Pens", FALSE);
    CHECK(!find(window, "quantity-error") && !find(window, "title-error"));
    CHECK(!gtk_style_context_has_class(gtk_widget_get_style_context(title), "error"));
    key(window, GDK_KEY_Left, GDK_MOD1_MASK);
    CHECK(find(window, "discard-dialog"));
    tap("keep-editing");
    edit("quantity", "4", TRUE);
    CHECK(!gtk_widget_is_sensitive(title) && !gtk_widget_is_sensitive(find(window, "save")));
    drain_requests();
    text("save-error", "Could not save. Try again.");
    CHECK(g_atomic_int_get(&inventory_lists) == 2 && g_atomic_int_get(&inventory_items) == 2);
    inventory_entry("title", "Pens");
    tap("save");
    drain_requests();
    CHECK(!find(window, "save-error"));
    CHECK(g_atomic_int_get(&inventory_lists) == 3 && g_atomic_int_get(&inventory_items) == 3);
    inventory_entry("title", "Pens");
    edit("title", "Unsaved", FALSE);
    tap("other-item");
    drain_requests();
    inventory_entry("title", "Folders");
    tap("items-tab");
    tap("keep-stack");
    key(window, GDK_KEY_Back, 0);
    drain_requests();
    inventory_entry("title", "Unsaved");
    tap("cancel");
    tap("discard-edits");
    CHECK(find(window, "items-pane"));
    tap("settings-tab");
    tap("preference");
    tap("reminders");
    GtkWidget *check = find(window, "reminders");
    CHECK(GTK_IS_TOGGLE_BUTTON(check) && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check)));
    CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(check)), "Reminders"));
    GtkWidget *frequency = find(window, "frequency");
    CHECK(GTK_IS_COMBO_BOX(frequency) && gtk_combo_box_set_active_id(GTK_COMBO_BOX(frequency), "weekly"));
    tap("details");
    text("status", "Reminders on");
    text("interval", "weekly");
    tap("details-back");
    text("meaning-title", "Meaning");
    tap("meaning");
    edit("meaning-field", "Things", FALSE);
    tap("save-meaning");
    text("summary-value", "Things");
    text("meaning-value", "Things");
    tap("items-tab");
    CHECK(named_widget(window, "Quantity: 4"));
    CHECK(g_atomic_int_get(&inventory_patches) == 2 && !g_atomic_int_get(&inventory_rejected));
}
#endif
