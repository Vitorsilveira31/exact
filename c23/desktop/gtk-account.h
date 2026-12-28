// The GTK thread owns the model and keyring. A worker owns one OAuth
// exchange or profile read. Only a matching, still-active task can publish.
#include "gtk-account-oauth.h"
#include <gio/gdesktopappinfo.h>

static struct {
    GtkWindow *window;
    GtkWidget *notice;
    GApplication *app;
    OAuthFlow *flow;
    GCancellable *active;
    guint timeout, workers, properties, owner, items;
    bool available, signed_in, closing;
} login_host;

typedef struct {
    OAuthFlow *flow;
    char *uri;
    OAuthSession *session;
    bool current, refreshed, expired;
} AccountWork;

static void account_release_work(gpointer data) {
    AccountWork *work = data;
    oauth_session_free(work->session);
    oauth_flow_free(work->flow);
    oauth_drop(work->uri);
    g_free(work);
}

static void account_worker(GTask *task, gpointer source, gpointer data, GCancellable *cancel) {
    (void)source;
    AccountWork *work = data;
    if (work->flow)
        work->session = oauth_exchange(work->flow, work->uri, cancel);
    else {
        GBytes *profile = oauth_profile(work->session, cancel, &work->refreshed, &work->expired);
        work->current = profile != NULL;
        g_clear_pointer(&profile, g_bytes_unref);
    }
    g_task_return_boolean(task, TRUE);
}

static void account_dismiss(void) {
    g_clear_handle_id(&login_host.timeout, g_source_remove);
    if (login_host.notice) gtk_widget_destroy(login_host.notice);
}

static void account_cancel(void) {
    account_dismiss();
    g_clear_pointer(&login_host.flow, oauth_flow_free);
    if (login_host.active) g_cancellable_cancel(login_host.active);
    g_clear_object(&login_host.active);
}

static void account_message(const char *message, const char *detail, GtkButtonsType buttons) {
    account_dismiss();
    GtkWidget *dialog = gtk_message_dialog_new(login_host.window, GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_INFO, buttons, "%s", message);
    if (detail) gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", detail);
    login_host.notice = dialog;
    g_signal_connect(dialog, "destroy", G_CALLBACK(gtk_widget_destroyed), &login_host.notice);
    gtk_widget_show(dialog);
}

static void account_problem(const char *detail) {
    if (login_host.closing || !login_host.window) return;
    account_message("Sign-in unavailable", detail, GTK_BUTTONS_CLOSE);
    g_signal_connect_swapped(login_host.notice, "response", G_CALLBACK(gtk_widget_destroy), login_host.notice);
}

static void account_seal(int state) {
    account_cancel();
    account_forget();
    login_host.signed_in = false;
    ex_account_close(state);
}

static void account_sign_out(void) {
    bool saved = login_host.available && account_store_save_session(NULL);
    account_seal(saved ? EX_SIGNED_OUT : EX_UNAVAILABLE);
    if (!saved) account_problem("Could not remove the saved session. Unlock your keyring and try again.");
}

static bool account_persist(OAuthSession *session) {
    GBytes *bytes = oauth_encode(session);
    bool saved = bytes && account_store_save_session(bytes);
    g_clear_pointer(&bytes, g_bytes_unref);
    return saved;
}

// Re-selecting after rotation must not silently adopt a different
// snapshot while the model is still editing the old one.
static bool account_rotate(OAuthSession *session) {
    if (!account_disk.snapshot) return false;
    GBytes *before = g_bytes_ref(account_disk.snapshot);
    GBytes *rows = NULL;
    bool ok = account_persist(session) && account_store_select(oauth_subject(session), &rows) &&
              g_bytes_equal(before, account_disk.snapshot);
    g_bytes_unref(before);
    g_clear_pointer(&rows, g_bytes_unref);
    return ok;
}

static void account_start_work(AccountWork *work);

// Mount before publishing the identity. Offline startup needs no provider
// response. An invalid snapshot leaves the partition inaccessible.
static bool account_mount(OAuthSession *session) {
    const char *subject = oauth_subject(session);
    GBytes *rows = NULL;
    if (!account_store_select(subject, &rows)) return false;
    gsize n = 0;
    const char *bytes = rows ? g_bytes_get_data(rows, &n) : NULL;
    bool ready = n < EX_ORIGIN_BYTES && ex_account_open(subject, n ? bytes : NULL, n, g_get_real_time()/1000.);
    g_clear_pointer(&rows, g_bytes_unref);
    if (!ready) return false;
    origin_store.started = g_get_monotonic_time();
    login_host.signed_in = true;
#ifdef EX_ACCOUNT_PROFILE
    AccountWork *read = g_new0(AccountWork, 1);
    read->session = session;
    account_start_work(read);
#else
    oauth_session_free(session);
#endif
    return true;
}

static void account_result(GObject *source, GAsyncResult *result, gpointer data) {
    (void)source;
    (void)data;
    GTask *task = G_TASK(result);
    --login_host.workers;
    if (login_host.closing || g_task_get_cancellable(task) != login_host.active) return;
    g_clear_object(&login_host.active);
    if (ex_account_request() == EX_SIGN_OUT) return;
    AccountWork *work = g_task_get_task_data(task);
    if (work->flow) {
        if (!work->session) {
            long status = work->flow->status;
            ex_account_refuse(!status ? EX_AUTH_TRANSPORT :
                              status >= 200 && status < 300 ? EX_AUTH_TOKEN :
                              status == 429 || status >= 500 ? EX_AUTH_RETRY : EX_AUTH_HTTP);
            account_problem("The provider refused the sign-in request.");
        } else if (account_persist(work->session)) {
            if (account_mount(work->session)) work->session = NULL;
            else {
                // The new identity or its snapshot may exceed model limits.
                // Do not turn a rejected login into a permanent startup loop.
                account_sign_out();
                account_problem("This account or its collection could not be opened.");
            }
        } else {
            account_seal(EX_UNAVAILABLE);
            account_problem("Could not open the protected account. Check the desktop keyring.");
        }
    } else if (work->expired) account_sign_out();
    else {
        bool valid = work->refreshed ? account_rotate(work->session) : account_current();
        if (!valid) account_seal(EX_LOCKED);
        else ex_account_profile(work->current ? oauth_subject(work->session) : NULL);
    }
    refresh();
}

static void account_start_work(AccountWork *work) {
    g_assert(!login_host.active);
    login_host.active = g_cancellable_new();
    GTask *task = g_task_new(NULL, login_host.active, account_result, NULL);
    g_task_set_task_data(task, work, account_release_work);
    ++login_host.workers;
    g_task_run_in_thread(task, account_worker);
    g_object_unref(task);
}

#include "gtk-account-browser.h"
#include "gtk-account-session.h"
