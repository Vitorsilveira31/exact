// Each root field is its own private, atomically replaced JSON file. The
// generated keys contain only identifier characters and separators.
#include <fcntl.h>
#include <glib/gstdio.h>
#include <sys/stat.h>
#include <unistd.h>

static struct {
    char *path, *saved;
    bool lost;
} settings[EX_PERSIST];

static bool read_setting(int i) {
    int fd = g_open(settings[i].path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW, 0);
    if (fd < 0) return errno == ENOENT;
    GStatBuf info;
    bool ok = !fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_size > 0 && info.st_size < EX_PERSIST_BYTES;
    int used = 0;
    char *bytes = ex_persist_buffer();
    while (ok && used < info.st_size) {
        ssize_t n = read(fd, bytes + used, info.st_size - used);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) ok = false;
        else used += n;
    }
    close(fd);
    return ok && ex_persist_load(i, bytes, used);
}

static void open_settings(void) {
    char *dir = g_build_filename(g_get_user_data_dir(), "exact", "settings", NULL);
    if (g_mkdir_with_parents(dir, 0700)) {
        g_printerr("Unable to open the settings directory. Changes will not be saved.\n");
        g_free(dir);
        return;
    }
    ex_persist_begin();
    for (int i = 0; i < EX_PERSIST; ++i) {
        settings[i].path = g_build_filename(dir, ex_persist_key(i), NULL);
        if (!read_setting(i)) g_printerr("Unable to load %s. Keeping its initial value.\n", ex_persist_key(i));
    }
    g_free(dir);
    if (!ex_persist_apply()) g_printerr("Unable to apply the stored settings. Keeping the initial values.\n");
    for (int i = 0; i < EX_PERSIST; ++i) settings[i].saved = g_strdup(ex_persist_json(i));
}

static void save_settings(void) {
    if (!settings[0].path) return;
    for (int i = 0; i < EX_PERSIST; ++i) {
        const char *value = ex_persist_json(i);
        if (!strcmp(value, settings[i].saved)) continue;
        if (*value && g_file_set_contents_full(settings[i].path, value, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL)) {
            g_free(settings[i].saved);
            settings[i].saved = g_strdup(value);
            settings[i].lost = false;
        } else if (!settings[i].lost) {
            g_printerr("Unable to save %s. Keeping the previous file.\n", ex_persist_key(i));
            settings[i].lost = true;
        }
    }
}

static void close_settings(void) {
    for (int i = 0; i < EX_PERSIST; ++i) {
        g_clear_pointer(&settings[i].saved, g_free);
        g_clear_pointer(&settings[i].path, g_free);
    }
}
