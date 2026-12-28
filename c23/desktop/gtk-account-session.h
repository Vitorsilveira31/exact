// Keep all writes and transitions on the GTK thread. In particular, flush
// an accepted edit before dropping its account lease on sign-out or close.
static bool account_restore(void) {
    GBytes *bytes = NULL;
    if (!login_host.available || !account_store_load_session(&bytes)) return false;
    if (!bytes) return true;
    OAuthSession *session = oauth_decode(bytes);
    g_bytes_unref(bytes);
    if (!session) return false;
    if (account_mount(session)) return true;
    oauth_session_free(session);
    return false;
}

static gboolean account_idle(gpointer data) {
    (void)data;
    origin_store.idle = 0;
    if (login_host.closing) return G_SOURCE_REMOVE;
    bool changed = origin_flush();
    if (login_host.signed_in && !account_disk.key) {
        account_seal(EX_LOCKED);
        changed = true;
    }
    int request = ex_account_request();
    if (request == EX_SIGN_IN && !login_host.active && !login_host.flow) {
        if (!account_handler()) {
            ex_account_refuse(EX_AUTH_REFUSED);
            account_problem("Install the matching account package and set it as your sign-in link handler.");
        } else if (!account_restore()) {
            account_seal(EX_LOCKED);
            account_problem("Unlock the desktop keyring and check the protected collection.");
        } else if (!login_host.signed_in && !account_launch()) {
            account_cancel();
            ex_account_refuse(EX_AUTH_REFUSED);
            account_problem("Choose a default browser and try again.");
        }
        changed = true;
    }
    if (changed) refresh();
    return G_SOURCE_REMOVE;
}

static void origin_schedule(void) {
    int request = ex_account_request();
    bool start = request == EX_SIGN_IN && !login_host.flow && !login_host.active;
    if (!login_host.closing && !origin_store.idle && (start || ex_origin_pending()))
        origin_store.idle = g_idle_add(account_idle, NULL);
}

static void account_key_change(GDBusConnection *connection, const char *sender, const char *path,
                               const char *interface, const char *signal, GVariant *args, gpointer data) {
    (void)connection; (void)sender; (void)path; (void)interface; (void)data;
    if (login_host.closing || (!login_host.signed_in && !login_host.flow && !login_host.active)) return;
    if (!strcmp(signal, "PropertiesChanged")) {
        if (!g_variant_is_of_type(args, G_VARIANT_TYPE("(sa{sv}as)"))) return;
        GVariant *values = g_variant_get_child_value(args, 1);
        gboolean locked = FALSE;
        g_variant_lookup(values, "Locked", "b", &locked);
        g_variant_unref(values);
        GVariant *invalid = g_variant_get_child_value(args, 2);
        gsize count;
        const char **keys = g_variant_get_strv(invalid, &count);
        for (gsize i = 0; i < count; ++i)
            if (!strcmp(keys[i], "Locked")) locked = TRUE;
        g_free(keys);
        g_variant_unref(invalid);
        if (!locked || account_current()) return;
    } else if (!strcmp(signal, "NameOwnerChanged")) {
        if (!g_variant_is_of_type(args, G_VARIANT_TYPE("(sss)"))) return;
        const char *before;
        g_variant_get_child(args, 1, "&s", &before);
        if (!*before) return;
    } else {
        if (strcmp(signal, "ItemDeleted") && strcmp(signal, "ItemChanged")) return;
        if (account_current() && (!login_host.signed_in ||
            (account_disk.key && account_key_current("locator", account_disk.locator) &&
             account_key_current(account_disk.name, account_disk.key)))) return;
    }
    account_seal(EX_LOCKED);
    if (login_host.window) refresh();
}

static bool account_boot(int argc, char **argv) {
    if (!account_register(argc, argv)) {
        g_printerr("A desktop session bus and a single running account application are required.\n");
        return false;
    }
    origin_store.started = g_get_monotonic_time();
    ex_origin_generator(origin_fresh_id);
    origin_watch();
    if (!account_installed()) return true;
    login_host.available = account_store_start(EX_ORIGIN_APP, EX_ACCOUNT_ISSUER, EX_ACCOUNT_CLIENT);
    if (!login_host.available) {
        g_printerr("Could not lock protected application storage.\n");
        origin_unwatch();
        return false;
    }
    GDBusConnection *bus = g_application_get_dbus_connection(login_host.app);
    login_host.owner = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.DBus",
        "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus",
        "org.freedesktop.secrets", G_DBUS_SIGNAL_FLAGS_NONE, account_key_change, NULL, NULL);
    login_host.properties = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.secrets",
        "org.freedesktop.DBus.Properties", "PropertiesChanged", NULL, "org.freedesktop.Secret.Collection",
        G_DBUS_SIGNAL_FLAGS_NONE, account_key_change, NULL, NULL);
    login_host.items = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.secrets",
        "org.freedesktop.Secret.Collection", NULL, NULL, NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, account_key_change, NULL, NULL);
    if (!account_restore()) account_seal(EX_LOCKED);
    return true;
}

static void account_destroy(GtkWidget *window, gpointer data) {
    (void)window; (void)data;
    login_host.closing = true;
    login_host.window = NULL;
}

static void account_window(GtkWindow *window) {
    login_host.window = window;
    g_signal_connect(window, "destroy", G_CALLBACK(account_destroy), NULL);
}

static void origin_close(void) {
    login_host.closing = true;
    g_clear_handle_id(&origin_store.idle, g_source_remove);
    origin_unwatch();
    account_cancel();
    origin_flush();
    if (ex_account_request() == EX_SIGN_OUT) account_sign_out();
    GDBusConnection *bus = g_application_get_dbus_connection(login_host.app);
    if (login_host.owner) g_dbus_connection_signal_unsubscribe(bus, login_host.owner);
    if (login_host.properties) g_dbus_connection_signal_unsubscribe(bus, login_host.properties);
    if (login_host.items) g_dbus_connection_signal_unsubscribe(bus, login_host.items);
    while (login_host.workers) g_main_context_iteration(NULL, TRUE);
    account_store_stop();
    g_clear_object(&login_host.app);
}
