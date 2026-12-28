// Only an installed, root-owned app may handle the private callback URI.
// A secondary invocation forwards the URI without opening any app data.
#define ACCOUNT_APP_DIR "/usr/lib/" EX_ORIGIN_APP
#define ACCOUNT_PROGRAM ACCOUNT_APP_DIR "/app"

#ifndef EX_GTK_TEST
static bool account_installed(void) {
    struct stat dir, file, running;
    return !lstat(ACCOUNT_APP_DIR, &dir) && S_ISDIR(dir.st_mode) &&
           !dir.st_uid && !(dir.st_mode & 0022) &&
           !lstat(ACCOUNT_PROGRAM, &file) && S_ISREG(file.st_mode) &&
           !file.st_uid && !(file.st_mode & 0022) && !stat("/proc/self/exe", &running) &&
           file.st_dev == running.st_dev && file.st_ino == running.st_ino;
}

static bool account_handler(void) {
    if (!account_installed()) return false;
    GAppInfo *info = g_app_info_get_default_for_uri_scheme(EX_ORIGIN_APP);
    bool valid = G_IS_DESKTOP_APP_INFO(info) &&
        !g_desktop_app_info_get_boolean(G_DESKTOP_APP_INFO(info), "DBusActivatable") &&
        !g_strcmp0(g_app_info_get_id(info), EX_ORIGIN_APP ".desktop") &&
        !g_strcmp0(g_app_info_get_commandline(info), ACCOUNT_PROGRAM " %u");
    g_clear_object(&info);
    return valid;
}
#else
// An isolated test binary drives the same GApplication open signal.
extern bool test_account_installed(void);
static bool account_installed(void) { return test_account_installed(); }
static bool account_handler(void) { return test_account_installed(); }
extern bool test_account_launch(GApplication *, const char *);
#endif

static void account_received(GApplication *app, GFile **files, gint n, const char *hint, gpointer data) {
    (void)app; (void)hint; (void)data;
    if (n != 1 || login_host.closing || !login_host.flow || ex_account_request() != EX_SIGN_IN) return;
    char *uri = g_file_get_uri(files[0]);
    if (!uri || !oauth_matches(login_host.flow, uri)) {
        oauth_drop(uri);
        return;
    }
    account_dismiss();
    if (login_host.window) gtk_window_present(login_host.window);
    const char *denial = oauth_denial(login_host.flow, uri);
    if (!account_handler() || denial) {
        oauth_drop(uri);
        account_cancel();
        ex_account_refuse(!g_strcmp0(denial, "access_denied") ? EX_AUTH_CANCELLED : EX_AUTH_REFUSED);
        refresh();
        return;
    }
    AccountWork *work = g_new0(AccountWork, 1);
    work->flow = g_steal_pointer(&login_host.flow);
    work->uri = uri;
    account_start_work(work);
}

static bool account_register(int argc, char **argv) {
    const char *callback = argc == 2 && g_str_has_prefix(argv[1], EX_ORIGIN_APP ":/") ? argv[1] : NULL;
#ifndef EX_GTK_TEST
    if (argc > 1 && !callback) return false;
#endif
    if (callback && (!account_installed() || strlen(callback) > 16384)) return false;
    if (callback && !g_str_has_prefix(callback, EX_ACCOUNT_CALLBACK "?")) exit(0);
    const char *id = "org.exact3.Login." EX_ORIGIN_APP;
    if (!g_application_id_is_valid(id)) return false;
    GApplication *app = g_application_new(id, G_APPLICATION_HANDLES_OPEN);
    login_host.app = app;
    g_signal_connect(app, "open", G_CALLBACK(account_received), NULL);
    if (!g_application_register(app, NULL, NULL) || !g_application_get_dbus_connection(app)) return false;
    if (!callback) {
        if (!g_application_get_is_remote(app)) return true;
        g_printerr("Close the running copy of %s before starting another build.\n", EX_ORIGIN_APP);
        return false;
    }
    if (!g_application_get_is_remote(app)) exit(0);
    GFile *file = g_file_new_for_uri(callback);
    g_application_open(app, &file, 1, "");
    g_object_unref(file);
    g_dbus_connection_flush_sync(g_application_get_dbus_connection(app), NULL, NULL);
    g_object_unref(app);
    exit(0);
}

static void account_abandon(GtkDialog *dialog, gint response, gpointer data) {
    (void)dialog; (void)response; (void)data;
    if (!login_host.flow || login_host.closing) return;
    account_cancel();
    ex_account_refuse(EX_AUTH_CANCELLED);
    refresh();
}

static gboolean account_timeout(gpointer data) {
    (void)data;
    login_host.timeout = 0;
    account_abandon(NULL, 0, NULL);
    account_problem("Sign-in timed out. Try again.");
    return G_SOURCE_REMOVE;
}

static bool account_launch(void) {
    if (!account_handler()) return false;
    login_host.flow = oauth_begin();
    if (!login_host.flow) return false;
    account_message("Complete sign-in in your browser", NULL, GTK_BUTTONS_CANCEL);
    g_signal_connect(login_host.notice, "response", G_CALLBACK(account_abandon), NULL);
    login_host.timeout = g_timeout_add_seconds(180, account_timeout, NULL);
#ifdef EX_GTK_TEST
    return test_account_launch(login_host.app, oauth_url(login_host.flow));
#else
    return g_app_info_launch_default_for_uri(oauth_url(login_host.flow), NULL, NULL);
#endif
}
