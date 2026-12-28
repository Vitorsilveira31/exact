// Disk and GTK lifecycle checks, independent of the generated collection
// schema. The model stub accepts only a snapshot it previously staged.
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <string.h>
#include <unistd.h>

#define EX_ORIGIN_APP "com.exact.test"
#define EX_ORIGIN_NAME "notes"
#define EX_ORIGIN_BYTES 262144

static bool rendering, pending, saved;
static int frames, stages, finishes;
static char snapshot[64], staged[64];
static double now;

static void refresh(void) { ++frames; }
static void ex_origin_generator(bool (*fresh)(char[33])) {
    char key[33];
    g_assert_true(fresh(key));
    g_assert_cmpuint(strlen(key), ==, 32);
}
static void ex_set_time(double ms) { now = ms; }
static int ex_origin_pending(void) { return pending; }
static int ex_origin_open(const char *json, int length, double epoch) {
    g_assert_cmpfloat(epoch, >, 1000000000000.);
    return json ? length == (int)strlen(snapshot) && !memcmp(json, snapshot, length)
                : !length && !*snapshot;
}
static const char *ex_origin_stage(const char *id) {
    g_assert_true(pending);
    g_assert_cmpuint(strlen(id), ==, 32);
    g_assert_cmpuint(strspn(id, "0123456789abcdef"), ==, 32);
    g_snprintf(staged, sizeof staged, "{\"id\":\"%s\"}", id);
    g_assert_cmpstr(staged, !=, snapshot);
    ++stages;
    return staged;
}
static int ex_origin_finish(int success) {
    g_assert_true(pending);
    pending = false;
    if ((saved = success)) g_strlcpy(snapshot, staged, sizeof snapshot);
    ++finishes;
    return 1;
}

static bool fail_directory_sync, warned;
static int test_sync(int fd) {
    struct stat st;
    if (fail_directory_sync && !fstat(fd, &st) && S_ISDIR(st.st_mode)) {
        errno = EIO;
        return -1;
    }
    return fsync(fd);
}
static void capture_warning(const char *text) {
    warned = strstr(text, "durability is uncertain") != NULL;
}

#define fsync test_sync
#include "desktop/gtk-origin.h"
#undef fsync

static int other = -1;
static void acted(GtkWidget *w, gpointer data) {
    (void)w;
    double *last = data;
    g_assert_cmpfloat(now, >, *last);
    *last = now;
}

static gboolean answer(gpointer data) {
    GList *windows = gtk_window_list_toplevels();
    GtkDialog *dialog = NULL;
    for (GList *p = windows; p; p = p->next)
        if (GTK_IS_MESSAGE_DIALOG(p->data)) dialog = p->data;
    g_assert_nonnull(dialog);
    gchar *label, *message;
    g_object_get(dialog, "text", &label, "secondary-text", &message, NULL);
    g_assert_cmpstr(label, ==, "Collection unavailable");
    g_assert_nonnull(strstr(message, data));
    bool retry = other >= 0;
    if (retry) close(other);
    other = -1;
    gtk_dialog_response(dialog, retry ? GTK_RESPONSE_ACCEPT : GTK_RESPONSE_CLOSE);
    g_free(label);
    g_free(message);
    g_list_free(windows);
    return G_SOURCE_REMOVE;
}

int main(int argc, char **argv) {
    char *data = g_dir_make_tmp("exact-origin-XXXXXX", NULL);
    g_assert_nonnull(data);
    g_setenv("XDG_DATA_HOME", data, TRUE);
    gtk_init(&argc, &argv);
    char *dir = g_build_filename(data, "exact-c23", "apps", EX_ORIGIN_APP, "Origin", EX_ORIGIN_NAME, NULL);
    char *path = g_build_filename(dir, "selector", NULL);
    g_assert_true(origin_boot());
    int fd = open(dir, O_RDONLY | O_DIRECTORY);
    g_assert_cmpint(fd, >=, 0);
    struct stat st;
    g_assert_cmpint(fstat(fd, &st), ==, 0);
    g_assert_cmpint(st.st_mode & 0777, ==, 0700);
    g_assert_cmpint(flock(fd, LOCK_EX | LOCK_NB), ==, -1);
    g_assert_cmpint(errno, ==, EWOULDBLOCK);
    GtkWidget *entry = g_object_ref_sink(gtk_entry_new());
    GtkWidget *button = g_object_ref_sink(gtk_button_new());
    double last = 0;
    g_signal_connect(entry, "changed", G_CALLBACK(acted), &last);
    g_signal_connect(entry, "activate", G_CALLBACK(acted), &last);
    g_signal_connect(button, "clicked", G_CALLBACK(acted), &last);
    g_usleep(2000);
    gtk_entry_set_text(GTK_ENTRY(entry), "Olive");
    g_assert_cmpfloat(last, >, 0);
    g_usleep(2000);
    gtk_widget_activate(entry);
    g_usleep(2000);
    gtk_button_clicked(GTK_BUTTON(button));
    g_object_unref(button);
    g_object_unref(entry);
    pending = true;
    origin_schedule();
    origin_schedule();
    g_assert_cmpint(stages, ==, 0);
    while (g_main_context_iteration(NULL, FALSE)) {}
    g_assert_cmpint(frames, ==, 1);
    g_assert_cmpint(finishes, ==, 1);
    g_assert_true(saved);
    g_assert_cmpint(stat(path, &st), ==, 0);
    g_assert_cmpint(st.st_mode & 0777, ==, 0600);
    ino_t before = st.st_ino;
    pending = true;
    origin_schedule();
    origin_close();
    g_assert_cmpint(stages, ==, 2);
    g_assert_cmpint(finishes, ==, 2);
    g_assert_cmpint(frames, ==, 1);
    g_assert_cmpint(stat(path, &st), ==, 0);
    g_assert_cmpuint(st.st_ino, !=, before);
    g_assert_cmpint(flock(fd, LOCK_EX | LOCK_NB), ==, 0);
    other = fd;
    g_idle_add(answer, "the collection `notes` cannot open: store is busy; retry");
    g_assert_true(origin_boot());

    // A failed sync after rename leaves the new file visible but unconfirmed.
    // Never try another edit against the pre-rename model until reopening.
    GPrintFunc previous = g_set_printerr_handler(capture_warning);
    fail_directory_sync = true;
    pending = true;
    origin_schedule();
    while (g_main_context_iteration(NULL, FALSE)) {}
    fail_directory_sync = false;
    g_set_printerr_handler(previous);
    g_assert_true(warned);
    g_assert_false(saved);
    int attempts = stages;
    pending = true;
    origin_schedule();
    origin_close();
    g_assert_cmpint(stages, ==, attempts);
    g_assert_false(saved);
    g_strlcpy(snapshot, staged, sizeof snapshot);
    g_assert_true(origin_boot());
    pending = true;
    origin_schedule();
    while (g_main_context_iteration(NULL, FALSE)) {}
    g_assert_true(saved);

    // A replaced selector must never be silently overwritten.
    g_assert_true(g_file_set_contents(path, "invalid", -1, NULL));
    g_assert_cmpint(g_chmod(path, 0600), ==, 0);
    pending = true;
    origin_schedule();
    origin_close();
    g_assert_false(saved);
    g_idle_add(answer, "cannot open");
    g_assert_false(origin_boot());
    char *bytes;
    g_assert_true(g_file_get_contents(path, &bytes, NULL, NULL));
    g_assert_cmpstr(bytes, ==, "invalid");
    g_free(bytes);
    g_assert_cmpint(truncate(path, EX_ORIGIN_BYTES), ==, 0);
    fd = open(dir, O_RDONLY | O_DIRECTORY);
    g_assert_cmpint(fd, >=, 0);
    g_assert_null(origin_read(fd));
    close(fd);
    g_assert_cmpint(g_unlink(path), ==, 0);
    // The link target is valid and private. Only the path is unsafe.
    char *target = g_build_filename(data, "selector", NULL);
    g_assert_true(g_file_set_contents(target, snapshot, -1, NULL));
    g_assert_cmpint(g_chmod(target, 0600), ==, 0);
    g_assert_cmpint(symlink(target, path), ==, 0);
    g_idle_add(answer, "cannot open");
    g_assert_false(origin_boot());
    g_assert_true(g_file_test(path, G_FILE_TEST_IS_SYMLINK));
    g_assert_cmpint(g_unlink(path), ==, 0);
    g_assert_cmpint(g_rmdir(dir), ==, 0);
    g_assert_cmpint(symlink(data, dir), ==, 0);
    g_idle_add(answer, "cannot open");
    g_assert_false(origin_boot());
    g_assert_cmpint(g_unlink(dir), ==, 0);
    g_assert_cmpint(g_unlink(target), ==, 0);
    g_free(target);
    while (strcmp(dir, data)) {
        char *up = g_path_get_dirname(dir);
        g_free(dir);
        dir = up;
        g_assert_cmpint(g_rmdir(dir), ==, 0);
    }
    g_free(path);
    g_free(dir);
    g_free(data);
    return 0;
}
