// Koma accepts one interactive screenshot portal response per launch.
// Don't open the returned URI, copy pixels or install a global shortcut.
static struct {
    int slot, token;
    GtkWidget *window;
    char summary[192];
#ifndef EX_GTK_TEST
    GDBusConnection *bus;
    GCancellable *request;
    char *owner, *path;
    guint subscription, timeout;
    bool answered, matched, approved;
#endif
} koma;

static gboolean koma_key(GtkWidget *window, GdkEventKey *event, gpointer data) {
    (void)window;
    (void)data;
    guint modifiers = event->state & gtk_accelerator_get_default_mod_mask();
    if ((event->keyval != GDK_KEY_Print && event->keyval != GDK_KEY_Sys_Req) ||
        modifiers != (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) return FALSE;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || ex_disabled(i) || !GTK_IS_BUTTON(widgets[i])) continue;
        if (strcmp(property(i, "aria-keyshortcuts"), "Control+Shift+PrintScreen")) continue;
        gtk_button_clicked(GTK_BUTTON(widgets[i]));
        break;
    }
    return TRUE;
}

static void koma_summary(int count, int index, int x, int y, int dpi) {
    if (index >= 0 && index < count && x >= 0 && y >= 0)
        g_snprintf(koma.summary, sizeof koma.summary,
                   "\"Displays: %d. Pointer on display %d at pixel (%d, %d), %d DPI.\"",
                   count, index + 1, x, y, dpi);
    else g_snprintf(koma.summary, sizeof koma.summary, "\"Displays: %d. Capture approved.\"", count);
}

static void stop_koma(void) {
#ifndef EX_GTK_TEST
    if (koma.timeout) g_source_remove(koma.timeout);
    if (koma.request) g_cancellable_cancel(koma.request);
    if (koma.subscription) g_dbus_connection_signal_unsubscribe(koma.bus, koma.subscription);
    if (koma.path && !koma.answered)
        g_dbus_connection_call(koma.bus, koma.owner, koma.path, "org.freedesktop.portal.Request",
            "Close", NULL, NULL, G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL, NULL);
    g_clear_pointer(&koma.owner, g_free);
    g_clear_pointer(&koma.path, g_free);
    g_clear_object(&koma.bus);
    g_clear_object(&koma.request);
    koma.timeout = koma.subscription = 0;
#endif
    koma.token = 0;
}

static void finish_koma(bool accepted) {
    int token = koma.token;
    if (!token) return;
    stop_koma();
    if (ex_service_reply(koma.slot, token, accepted ? koma.summary : NULL,
                         accepted ? (int)strlen(koma.summary) : 0)) refresh();
}

#ifdef EX_GTK_TEST
void mock_capture(bool approved) {
    koma_summary(2, 0, 12, 48, 144);
    finish_koma(approved);
}
#else
static const char portal_path[] = "/org/freedesktop/portal/desktop";
static const char screenshot_iface[] = "org.freedesktop.portal.Screenshot";

static void monitor_info(void) {
    GdkDisplay *display = gtk_widget_get_display(koma.window);
    GdkSeat *seat = gdk_display_get_default_seat(display);
    GdkDevice *pointer = seat ? gdk_seat_get_pointer(seat) : NULL;
    int count = gdk_display_get_n_monitors(display);
    koma_summary(count, -1, 0, 0, 0);
    if (!pointer) return;
    int x = 0, y = 0;
    gdk_device_get_position(pointer, NULL, &x, &y);
    for (int i = 0; i < count; ++i) {
        GdkMonitor *monitor = gdk_display_get_monitor(display, i);
        GdkRectangle bounds;
        gdk_monitor_get_geometry(monitor, &bounds);
        if (x < bounds.x || y < bounds.y || x >= bounds.x + bounds.width || y >= bounds.y + bounds.height) continue;
        int scale = gdk_monitor_get_scale_factor(monitor);
        int mm = gdk_monitor_get_width_mm(monitor);
        int dpi = mm > 0 ? lround(bounds.width * scale * 25.4 / mm) : 96 * scale;
        koma_summary(count, i, (x - bounds.x) * scale, (y - bounds.y) * scale, dpi);
        return;
    }
}

static gboolean koma_expired(gpointer data) {
    (void)data;
    koma.timeout = 0;
    finish_koma(false);
    return G_SOURCE_REMOVE;
}

static void screenshot_response(GDBusConnection *bus, const char *sender, const char *path, const char *iface,
                                const char *name, GVariant *args, gpointer data) {
    (void)bus; (void)iface; (void)name; (void)data;
    if (!koma.token || koma.answered || g_strcmp0(sender, koma.owner) || g_strcmp0(path, koma.path) ||
        !g_variant_is_of_type(args, G_VARIANT_TYPE("(ua{sv})"))) return;
    guint status;
    GVariant *values = NULL;
    const char *uri = NULL;
    g_variant_get(args, "(u@a{sv})", &status, &values);
    koma.answered = true;
    koma.approved = !status && g_variant_lookup(values, "uri", "&s", &uri) && g_str_has_prefix(uri, "file:///");
    g_variant_unref(values);
    if (koma.matched) finish_koma(koma.approved);
}

static void screenshot_handle(GObject *obj, GAsyncResult *result, gpointer data) {
    (void)data;
    GVariant *reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj), result, NULL);
    if (koma.token) {
        const char *path = NULL;
        if (reply) g_variant_get(reply, "(&o)", &path);
        koma.matched = path && !g_strcmp0(path, koma.path);
        if (!koma.matched || koma.answered) finish_koma(koma.matched && koma.approved);
    }
    g_clear_pointer(&reply, g_variant_unref);
}

static void screenshot_portal(GObject *object, GAsyncResult *result, gpointer data) {
    (void)object; (void)data;
    GDBusProxy *proxy = g_dbus_proxy_new_for_bus_finish(result, NULL);
    if (!koma.token) { g_clear_object(&proxy); return; }
    if (proxy) {
        // Earlier implementations do not support the interactive option.
        GVariant *version = g_dbus_proxy_get_cached_property(proxy, "version");
        if (version && g_variant_is_of_type(version, G_VARIANT_TYPE_UINT32) && g_variant_get_uint32(version) >= 2) {
            koma.owner = g_dbus_proxy_get_name_owner(proxy);
            koma.bus = g_object_ref(g_dbus_proxy_get_connection(proxy));
        }
        g_clear_pointer(&version, g_variant_unref);
        g_object_unref(proxy);
    }
    const char *name = koma.bus ? g_dbus_connection_get_unique_name(koma.bus) : NULL;
    if (!koma.owner || !name || *name != ':') { finish_koma(false); return; }
    char *sender = g_strdelimit(g_strdup(name + 1), ".", '_');
    char *uuid = g_strdelimit(g_uuid_string_random(), "-", '_');
    char *token = g_strconcat("koma_", uuid, NULL);
    koma.path = g_strdup_printf("%s/request/%s/%s", portal_path, sender, token);
    koma.subscription = g_dbus_connection_signal_subscribe(koma.bus, koma.owner,
        "org.freedesktop.portal.Request", "Response", koma.path, NULL, G_DBUS_SIGNAL_FLAGS_NONE,
        screenshot_response, NULL, NULL);
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&options, "{sv}", "handle_token", g_variant_new_string(token));
    g_variant_builder_add(&options, "{sv}", "interactive", g_variant_new_boolean(TRUE));
    g_variant_builder_add(&options, "{sv}", "modal", g_variant_new_boolean(TRUE));
    g_dbus_connection_call(koma.bus, koma.owner, portal_path, screenshot_iface, "Screenshot",
        g_variant_new("(sa{sv})", "", &options), G_VARIANT_TYPE("(o)"), G_DBUS_CALL_FLAGS_NONE,
        10000, koma.request, screenshot_handle, NULL);
    g_free(sender);
    g_free(uuid);
    g_free(token);
}
#endif

static void koma_services(void) {
    if (!koma.window) {
        koma.window = gtk_widget_get_toplevel(widgets[0]);
        g_signal_connect(koma.window, "key-press-event", G_CALLBACK(koma_key), NULL);
    }
    if (koma.token) return;
    for (int i = 0; i < ex_service_count(); ++i) {
        int token = ex_service_token(i);
        if (token <= 0 || strcmp(ex_service_name(i), "captureScreens")) continue;
        koma.slot = i;
        koma.token = token;
#ifndef EX_GTK_TEST
        monitor_info();
        koma.request = g_cancellable_new();
        koma.timeout = g_timeout_add_seconds(120, koma_expired, NULL);
        g_dbus_proxy_new_for_bus(G_BUS_TYPE_SESSION, G_DBUS_PROXY_FLAGS_DO_NOT_CONNECT_SIGNALS, NULL,
            "org.freedesktop.portal.Desktop", portal_path, screenshot_iface, koma.request, screenshot_portal, NULL);
#endif
        return;
    }
}
