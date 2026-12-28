// A C23 snapshot is local to this app and collection. Never open the Rust
// partition as a single JSON document, even if the application ids match.
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

static struct {
    int directory;
    GBytes *snapshot;
    gint64 started;
    guint idle;
    bool uncertain;
    struct { guint signal; gulong id; } hooks[5];
} origin_store = {.directory = -1};

#ifdef EX_ACCOUNT
#include "gtk-account-store.h"
#else
static bool origin_sync(int fd) {
    int result;
    do result = fsync(fd); while (result < 0 && errno == EINTR);
    return result == 0;
}

// Walk a component at a time using directory descriptors. NOFOLLOW on
// the final file alone would allow symlinks higher up in the path.
static int origin_descend(int parent, const char *name, bool private) {
    if (!*name || strchr(name, '/') || !strcmp(name, ".") || !strcmp(name, "..")) return -1;
    int flags = O_RDONLY | O_NOFOLLOW | O_DIRECTORY | O_CLOEXEC;
    int fd = openat(parent, name, flags);
    if (fd < 0 && errno == ENOENT) {
        if (mkdirat(parent, name, 0700) && errno != EEXIST) return -1;
        if (!origin_sync(parent)) return -1;
        fd = openat(parent, name, flags);
    }
    if (fd >= 0 && private) {
        struct stat st;
        if (fstat(fd, &st) || st.st_uid != geteuid() || (st.st_mode & 07777) != 0700) {
            close(fd);
            return -1;
        }
    }
    return fd;
}

static int origin_directory(void) {
    const char *base = g_get_user_data_dir();
    if (!base || !g_path_is_absolute(base)) return -1;
    int dir = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    char **parts = g_strsplit(base, "/", -1);
    for (char **p = parts; dir >= 0 && *p; ++p) {
        if (!**p) continue;
        int child = origin_descend(dir, *p, false);
        close(dir);
        dir = child;
    }
    g_strfreev(parts);
    const char *path[] = {"exact-c23", "apps", EX_ORIGIN_APP, "Origin", EX_ORIGIN_NAME};
    for (guint i = 0; dir >= 0 && i < G_N_ELEMENTS(path); ++i) {
        int child = origin_descend(dir, path[i], true);
        close(dir);
        dir = child;
    }
    return dir;
}

// Zero bytes represent a missing selector only. An existing empty file
// is a failed read, as are a partial read and a file that grew in flight.
static GBytes *origin_read(int dir) {
    int fd = openat(dir, "selector", O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return errno == ENOENT ? g_bytes_new(NULL, 0) : NULL;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1 || st.st_uid != geteuid() ||
        (st.st_mode & 07777) != 0600 || st.st_size <= 0 || st.st_size >= EX_ORIGIN_BYTES) {
        close(fd);
        return NULL;
    }
    char *bytes = g_malloc(st.st_size + 1);
    ssize_t used = 0;
    while (used <= st.st_size) {
        ssize_t n = read(fd, bytes + used, st.st_size + 1 - used);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) used = -1;
        if (n <= 0) break;
        used += n;
    }
    close(fd);
    if (used != st.st_size || memchr(bytes, 0, used)) {
        g_free(bytes);
        return NULL;
    }
    bytes[used] = 0;
    return g_bytes_new_take(bytes, used);
}

#endif

static bool origin_fresh_id(char id[33]) {
    unsigned char bytes[16];
    size_t used = 0;
    while (used < sizeof bytes) {
        ssize_t n = getrandom(bytes + used, sizeof bytes - used, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        used += n;
    }
    const char *hex = "0123456789abcdef";
    for (size_t i = 0; i < sizeof bytes; ++i) {
        id[2*i] = hex[bytes[i] >> 4];
        id[2*i+1] = hex[bytes[i] & 15];
    }
    id[32] = 0;
    return true;
}

#ifdef EX_ACCOUNT
static bool origin_store_snapshot(const char *id, const char *json) {
    (void)id;
    if (!json) return false;
    GBytes *data = g_bytes_new_static(json, strlen(json));
    bool saved = account_store_write(data);
    g_bytes_unref(data);
    return saved;
}
#else
static bool origin_store_snapshot(const char *id, const char *json) {
    int dir = origin_store.directory;
    size_t size = json ? strnlen(json, EX_ORIGIN_BYTES) : 0;
    if (!size || size >= EX_ORIGIN_BYTES) return false;
    char tmp[48];
    g_snprintf(tmp, sizeof tmp, ".selector-%s", id);
    int fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return false;
    size_t used = 0;
    while (used < size) {
        ssize_t n = write(fd, json + used, size - used);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        used += n;
    }
    bool ok = used == size && !fchmod(fd, 0600) && origin_sync(fd);
    if (close(fd)) ok = false;
    // Reject outside edits even when the writer ignores our advisory lock.
    GBytes *old = ok ? origin_read(dir) : NULL;
    ok = old && g_bytes_equal(old, origin_store.snapshot);
    g_clear_pointer(&old, g_bytes_unref);
    if (!ok || renameat(dir, tmp, dir, "selector")) {
        unlinkat(dir, tmp, 0);
        return false;
    }
    if (!origin_sync(dir)) {
        // The new name may already be visible. Never publish a second
        // write from a model that still believes the old snapshot won.
        origin_store.uncertain = true;
        g_printerr("Collection %s was replaced but its durability is uncertain. "
                   "Reopen the app before saving again.\n", EX_ORIGIN_NAME);
        return false;
    }
    g_bytes_unref(origin_store.snapshot);
    origin_store.snapshot = g_bytes_new(json, size);
    return true;
}
#endif

static bool origin_flush(void) {
    if (!ex_origin_pending()) return false;
    char id[33];
    bool saved = !origin_store.uncertain && origin_fresh_id(id) && origin_store_snapshot(id, ex_origin_stage(id));
    return ex_origin_finish(saved);
}

#ifndef EX_ACCOUNT
static gboolean origin_idle(gpointer data) {
    (void)data;
    origin_store.idle = 0;
    if (origin_flush()) refresh();
    return G_SOURCE_REMOVE;
}

static void origin_schedule(void) {
    if (origin_store.directory >= 0 && !origin_store.idle && ex_origin_pending())
        origin_store.idle = g_idle_add(origin_idle, NULL);
}
#endif

#ifdef EX_ORIGIN
// GTK 4 moves focus back to the entry when a focused editor button
// disappears. Compare the old widget tree with the new Contract visibility
// before GTK 3 hides the button and clears the window's focus.
static int origin_return_entry = -1;

static void origin_before_update(void) {
    origin_return_entry = -1;
    if (!widgets || !widgets[0]) return;
    GtkWidget *window = gtk_widget_get_toplevel(widgets[0]);
    if (!GTK_IS_WINDOW(window)) return;
    GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(window));
    if (!GTK_IS_BUTTON(focus)) return;
    for (int i = 0; i < ex_count(); ++i) {
        if (widgets[i] != focus || ex_visible(i)) continue;
        for (int j = 0; j < ex_count(); ++j) {
            if (ex_parent(j) != ex_parent(i) || !GTK_IS_ENTRY(widgets[j])) continue;
            if (gtk_widget_get_visible(widgets[j]) || !ex_visible(j) || ex_disabled(j)) continue;
            origin_return_entry = j;
            return;
        }
    }
}

static void origin_after_update(void) {
    int i = origin_return_entry;
    origin_return_entry = -1;
    if (i < 0) return;
    GtkWidget *entry = widgets[i];
    GtkWindow *window = GTK_WINDOW(gtk_widget_get_toplevel(entry));
    if (gtk_window_get_focus(window) || !gtk_widget_get_mapped(entry) || !gtk_widget_is_sensitive(entry)) return;
#ifdef EX_NATIVE_INPUT_EVENTS
    if (window_fields(window)->count) return;
#endif
    gtk_widget_grab_focus(entry);
    if (gtk_window_get_focus(window) == entry) gtk_editable_select_region(GTK_EDITABLE(entry), 0, -1);
}
#endif

// Run before the widget handlers, including buttons in recycled rows.
static gboolean origin_activity(GSignalInvocationHint *hint, guint n, const GValue *args, gpointer data) {
    (void)hint; (void)n; (void)args; (void)data;
    if (!rendering) ex_set_time((g_get_monotonic_time() - origin_store.started) / 1000.);
    return TRUE;
}

static void origin_watch(void) {
    const struct { GType type; const char *name; } signals[] = {
        {GTK_TYPE_BUTTON, "clicked"}, {GTK_TYPE_ENTRY, "changed"}, {GTK_TYPE_ENTRY, "activate"},
        {GTK_TYPE_TEXT_BUFFER, "changed"}, {GTK_TYPE_TOGGLE_BUTTON, "toggled"}
    };
    static_assert(G_N_ELEMENTS(signals) == G_N_ELEMENTS(origin_store.hooks));
    for (guint i = 0; i < G_N_ELEMENTS(signals); ++i) {
        gpointer klass = g_type_class_ref(signals[i].type);
        guint signal = g_signal_lookup(signals[i].name, signals[i].type);
        origin_store.hooks[i].signal = signal;
        origin_store.hooks[i].id = g_signal_add_emission_hook(signal, 0, origin_activity, NULL, NULL);
        g_type_class_unref(klass);
    }
}

static void origin_unwatch(void) {
    for (guint i = 0; i < G_N_ELEMENTS(origin_store.hooks); ++i)
        g_signal_remove_emission_hook(origin_store.hooks[i].signal, origin_store.hooks[i].id);
}

#ifdef EX_ACCOUNT
#include "gtk-account.h"
#else
static void origin_close(void) {
    if (origin_store.directory < 0) return;
    g_clear_handle_id(&origin_store.idle, g_source_remove);
    // The window may already be gone. Finish the last accepted action
    // without scheduling another paint or leaving a dangling callback.
    origin_flush();
    origin_unwatch();
    g_clear_pointer(&origin_store.snapshot, g_bytes_unref);
    close(origin_store.directory);
    origin_store.directory = -1;
}

static const char *origin_try_open(void) {
    int dir = origin_directory();
    if (dir < 0) return "cannot access the collection directory";
    // Lock the containing directory, not the selector inode that every
    // successful transaction replaces.
    if (flock(dir, LOCK_EX | LOCK_NB)) {
        bool busy = errno == EWOULDBLOCK;
        close(dir);
        return busy ? "store is busy; retry" : "cannot lock the collection directory";
    }
    GBytes *snapshot = origin_read(dir);
    gsize n = 0;
    const char *json = snapshot ? g_bytes_get_data(snapshot, &n) : NULL;
    origin_store.started = g_get_monotonic_time();
    if (!snapshot || !ex_origin_open(n ? json : NULL, n, g_get_real_time() / 1000.)) {
        g_clear_pointer(&snapshot, g_bytes_unref);
        close(dir);
        return "file is not a byte store; use another directory";
    }
    origin_store.directory = dir;
    origin_store.snapshot = snapshot;
    origin_store.uncertain = false;
    ex_origin_generator(origin_fresh_id);
    origin_watch();
    return NULL;
}

static bool origin_boot(void) {
    for (;;) {
        const char *why = origin_try_open();
        if (!why) return true;
        GtkWidget *dialog = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
                                                   GTK_BUTTONS_NONE, "Collection unavailable");
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
            "the collection `%s` cannot open: %s", EX_ORIGIN_NAME, why);
        gtk_dialog_add_buttons(GTK_DIALOG(dialog), "Close", GTK_RESPONSE_CLOSE, "Retry", GTK_RESPONSE_ACCEPT, NULL);
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CLOSE);
        int response = gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        if (response != GTK_RESPONSE_ACCEPT) return false;
    }
}
#endif
