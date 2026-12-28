// Each window has its own Contract state. Only publish if the library
// still matches the exact bytes this window last loaded or saved.
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <glib/gstdio.h>

static struct {
    char *folder, *directory, *path, *copy;
    GBytes *last;
    int lock, version;
    GtkWindow *window;
    GFileMonitor *changes;
    guint fit_idle;
    bool warning, problem;
#ifdef EX_GTK_TEST
    int opens;
#endif
} library = {.lock = -1};

static bool private_file(int fd) {
    struct stat info;
    return fd >= 0 && !fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_uid == geteuid() &&
           info.st_nlink == 1 && !(info.st_mode & 077);
}

// Distinguish a missing library (first launch) from malformed or untrusted
// data. Never replace the latter with an empty library.
static GBytes *book_read(void) {
    int fd = g_open(library.path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0);
    if (fd < 0) return errno == ENOENT ? g_bytes_new_static("", 0) : NULL;
    char *buffer = g_malloc((1 << 20) + 1);
    int size = 0, limit = (1 << 20) + 1;
    if (private_file(fd)) {
        while (size < limit) {
            ssize_t got = read(fd, buffer + size, limit - size);
            if (got < 0 && errno == EINTR) continue;
            if (got < 0) size = -1;
            if (got <= 0) break;
            size += got;
        }
    }
    close(fd);
    if (size > 0 && size < limit) return g_bytes_new_take(g_realloc(buffer, size), size);
    g_free(buffer);
    return NULL;
}

static bool book_read_current(bool initial) {
    if (!initial && (ex_book_dirty() || library.copy || library.version != ex_book_version())) return false;
    GBytes *data = book_read();
    if (!data) return false;
    if (library.last && g_bytes_equal(data, library.last)) {
        g_bytes_unref(data);
        return false;
    }
    gsize length = 0;
    const char *text = g_bytes_get_data(data, &length);
    if ((length == 0 && !initial) || (length && !ex_book_restore(text, length))) {
        g_bytes_unref(data);
        return false;
    }
    g_clear_pointer(&library.last, g_bytes_unref);
    library.last = data;
    library.version = ex_book_version();
    return true;
}

#ifndef EX_GTK_TEST
// A fresh launch chooses the library. A window opened from an existing
// one receives the same folder so it can observe edits by that window.
static char *book_folder(int argc, char **argv, bool *dismissed) {
    if (argc == 3 && !strcmp(argv[1], "--library"))
        return *argv[2] ? g_canonicalize_filename(argv[2], NULL) : NULL;
    GtkFileChooserNative *dialog = gtk_file_chooser_native_new(
        "Choose a folder for the document library", NULL, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "Open Library", "_Cancel");
    GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
    gtk_file_chooser_set_local_only(chooser, TRUE);
    int answer = gtk_native_dialog_run(GTK_NATIVE_DIALOG(dialog));
    *dismissed = answer == GTK_RESPONSE_CANCEL || answer == GTK_RESPONSE_DELETE_EVENT;
    char *path = answer == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filename(chooser) : NULL;
    g_object_unref(dialog);
    return path;
}
#endif

static bool book_open(int argc, char **argv, bool *dismissed) {
    struct stat info;
#ifdef EX_GTK_TEST
    (void)argc;
    (void)argv;
    (void)dismissed;
    library.directory = g_dir_make_tmp("exact-fieldbook-XXXXXX", NULL);
#else
    library.folder = book_folder(argc, argv, dismissed);
    if (*dismissed) return false;
    if (!library.folder || lstat(library.folder, &info) || !S_ISDIR(info.st_mode)) {
        g_printerr("Choose a local library folder.\n");
        return false;
    }
    // Leave the Rust store and unrelated files in the selected folder
    // alone. The original C23 data directory keeps its existing layout.
    g_autofree char *legacy = g_build_filename(g_get_user_data_dir(), "exact-fieldbook", NULL);
    library.directory = !strcmp(legacy, library.folder) ? g_strdup(legacy)
        : g_build_filename(library.folder, ".exact-c23", NULL);
#endif
    if (!library.directory || (g_mkdir(library.directory, 0700) && errno != EEXIST) ||
        lstat(library.directory, &info) || !S_ISDIR(info.st_mode) ||
        info.st_uid != geteuid() || (info.st_mode & 077)) {
        g_printerr("Fieldbook requires a private directory. Check the data directory permissions.\n");
        return false;
    }
    library.path = g_build_filename(library.directory, "library.json", NULL);
    char *lock = g_build_filename(library.directory, "library.lock", NULL);
    library.lock = g_open(lock, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
    g_free(lock);
    if (!private_file(library.lock) || !book_read_current(true)) {
        g_printerr("Cannot read the private Fieldbook library. Existing files are unchanged.\n");
        return false;
    }
    return true;
}

static bool book_write(void) {
    if (library.version == ex_book_version()) return true;
    const char *data = ex_book_data();
    size_t n = data ? strlen(data) : 0;
    if (!n || n > (1 << 20) || flock(library.lock, LOCK_EX | LOCK_NB)) return false;
    if (!library.copy) {
        GBytes *previous = book_read();
        if (!previous || !g_bytes_equal(previous, library.last)) {
            char *id = g_uuid_string_random();
            library.copy = g_strdup_printf("%s/conflict-%s.json", library.directory, id);
            g_free(id);
        }
        g_clear_pointer(&previous, g_bytes_unref);
    }
    bool saved = g_file_set_contents_full(library.copy ? library.copy : library.path, data, n,
        G_FILE_SET_CONTENTS_CONSISTENT | G_FILE_SET_CONTENTS_DURABLE, 0600, NULL);
    flock(library.lock, LOCK_UN);
    if (saved) {
        library.version = ex_book_version();
        g_clear_pointer(&library.last, g_bytes_unref);
        library.last = g_bytes_new(data, n);
    }
    return saved;
}

static void book_message(const char *title, const char *detail) {
#ifndef EX_GTK_TEST
    GtkWidget *dialog = gtk_message_dialog_new(library.window, GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_WARNING, GTK_BUTTONS_CLOSE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", detail);
    g_signal_connect_swapped(dialog, "response", G_CALLBACK(gtk_widget_destroy), dialog);
    gtk_widget_show(dialog);
#else
    (void)title;
    (void)detail;
#endif
}

static void book_publish(void) {
    if (library.version == ex_book_version()) return;
    if (!book_write()) {
        if (!library.problem) book_message("Fieldbook could not save this change",
            "Keep the window open and check available space and permissions. Fieldbook will retry.");
        library.problem = true;
    } else {
        library.problem = false;
        if (library.copy && !library.warning) {
            library.warning = true;
            char *detail = g_strdup_printf("Another window changed the library. Changes in this window "
                                           "will stay in a separate copy at %s", library.copy);
            book_message("Fieldbook kept both versions", detail);
            g_free(detail);
        }
    }
    gtk_window_set_title(library.window, library.problem ? "Unsaved changes — Fieldbook" :
                        library.copy ? "Conflict copy — Fieldbook" : "Fieldbook");
}

static void book_changed(GFileMonitor *monitor, GFile *file, GFile *other, GFileMonitorEvent event, gpointer data) {
    (void)monitor;
    (void)data;
    (void)event;
    GFile *current = g_file_new_for_path(library.path);
    bool ours = g_file_equal(current, file) || (other && g_file_equal(current, other));
    g_object_unref(current);
    if (ours && book_read_current(false)) refresh();
}

static gboolean book_window_focus(GtkWidget *w, GdkEventFocus *event, gpointer data) {
    (void)w;
    (void)data;
    if (event->in) book_read_current(false);
    if (ex_book_focus(event->in)) refresh();
    return FALSE;
}

static void book_command_press(int i) {
    if (ex_dialog() >= 0 || !ex_visible(i) || ex_disabled(i)) return;
    if (!strcmp(ex_id(i), "reload")) book_read_current(false);
    if (ex_press(i)) refresh();
}

static GtkWidget *book_editor(void) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), "editor-body")) return widgets[i];
    return NULL;
}

static gboolean book_key(GtkWindow *window, GdkEventKey *event, gpointer data) {
    (void)window;
    (void)data;
    if (ex_dialog() >= 0 || !(event->state & (GDK_CONTROL_MASK | GDK_META_MASK)) ||
        (event->state & GDK_MOD1_MASK)) return FALSE;
    const char *key = gdk_keyval_name(event->keyval);
    if (!key || strlen(key) != 1) return FALSE;
    char command[24];
    g_snprintf(command, sizeof command, "Meta+%s%c",
               (event->state & GDK_SHIFT_MASK) ? "Shift+" : "", g_ascii_toupper(key[0]));
    for (int i = 0; i < ex_count(); ++i) {
        if (ex_kind(i) != EX_BUTTON || !widgets[i] || !ex_visible(i) || ex_disabled(i)) continue;
        if (strcmp(property(i, "aria-keyshortcuts"), command)) continue;
        book_command_press(i);
        return TRUE;
    }
    if (!(event->state & GDK_SHIFT_MASK)) {
        if (event->keyval == GDK_KEY_3 && book_editor()) {
            gtk_widget_grab_focus(book_editor());
            return TRUE;
        }
        if (event->keyval == GDK_KEY_w) {
            gtk_window_close(window);
            return TRUE;
        }
    }
    return FALSE;
}

static gboolean book_delete(GtkWidget *window, GdkEvent *event, gpointer data) {
    (void)event;
    (void)data;
    if (book_write()) return FALSE;
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
        GTK_BUTTONS_NONE, "Fieldbook has unsaved edits. Close anyway?");
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), "_Keep editing", GTK_RESPONSE_CANCEL,
                           "_Discard unsaved edits", GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    int result = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return result != GTK_RESPONSE_ACCEPT;
}

static void book_dividers(void);
static void book_commands(void);

static void book_actions(void) {
    if (!library.window) {
        library.window = GTK_WINDOW(gtk_widget_get_toplevel(widgets[0]));
        gtk_window_set_default_size(library.window, 1160, 760);
        gtk_widget_set_size_request(GTK_WIDGET(library.window), 820, 540);
        book_dividers();
        g_signal_connect(library.window, "focus-in-event", G_CALLBACK(book_window_focus), NULL);
        g_signal_connect(library.window, "focus-out-event", G_CALLBACK(book_window_focus), NULL);
        g_signal_connect(library.window, "key-press-event", G_CALLBACK(book_key), NULL);
        g_signal_connect(library.window, "delete-event", G_CALLBACK(book_delete), NULL);
        GFile *folder = g_file_new_for_path(library.directory);
        library.changes = g_file_monitor_directory(folder, G_FILE_MONITOR_WATCH_MOVES, NULL, NULL);
        if (library.changes)
            g_signal_connect(library.changes, "changed", G_CALLBACK(book_changed), NULL);
        g_object_unref(folder);
    }
    book_commands();
    book_publish();
    while (*ex_effect_kind()) {
        if (!strcmp(ex_effect_kind(), "openWindow")) {
#ifdef EX_GTK_TEST
            ++library.opens;
#else
            char *args[] = {"/proc/self/exe", "--library", library.folder, NULL};
            if (!g_spawn_async(NULL, args, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL))
                book_message("Fieldbook could not open a second window", "Your current window is still open.");
#endif
        }
        ex_effect_pop();
    }
}

static void book_close(void) {
    g_clear_handle_id(&library.fit_idle, g_source_remove);
    if (library.changes) g_file_monitor_cancel(library.changes);
    g_clear_object(&library.changes);
    if (library.lock >= 0) close(library.lock);
#ifdef EX_GTK_TEST
    char *lock = g_build_filename(library.directory, "library.lock", NULL);
    g_remove(lock);
    g_free(lock);
    if (library.copy) g_remove(library.copy);
    g_remove(library.path);
    g_rmdir(library.directory);
#endif
    g_clear_pointer(&library.last, g_bytes_unref);
    g_free(library.folder);
    g_free(library.directory);
    g_free(library.copy);
    g_free(library.path);
}

#ifdef EX_GTK_TEST
const char *test_book_path(void) { return library.path; }
const char *test_book_copy(void) { return library.copy; }
int test_book_opens(void) { return library.opens; }
bool test_book_reload(void) {
    if (!book_read_current(false)) return false;
    refresh();
    return true;
}
#endif

#include "gtk-fieldbook-ui.h"
