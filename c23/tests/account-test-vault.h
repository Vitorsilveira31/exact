static GDBusConnection *test_vault_bus(void) {
    const char *home = g_getenv("HOME");
    const char *data = g_getenv("XDG_DATA_HOME");
    if (!home || !data) return NULL;
    char *base = g_path_get_basename(home);
    char *expected = g_build_filename(home, "data", NULL);
    bool disposable = g_str_has_prefix(base, "exact-account-") && !g_strcmp0(expected, data);
    g_free(base);
    g_free(expected);
    if (!disposable) return NULL;
    // Refuse to read, write or lock a keyring on a developer's own bus.
    const char *pid = g_getenv("EXACT_TEST_KEYRING_PID");
    if (!pid || !g_getenv("DBUS_SESSION_BUS_ADDRESS")) return NULL;
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (!bus) return NULL;
    GVariant *owner = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
        "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetConnectionUnixProcessID",
        g_variant_new("(s)", "org.freedesktop.secrets"), G_VARIANT_TYPE("(u)"),
        G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, NULL);
    guint32 actual = 0;
    if (!owner) {
        g_object_unref(bus);
        return NULL;
    }
    g_variant_get(owner, "(u)", &actual);
    g_variant_unref(owner);
    if (actual && actual == g_ascii_strtoull(pid, NULL, 10)) return bus;
    g_object_unref(bus);
    return NULL;
}
