// One durable snapshot under a private app directory. The caller holds
// the directory lock from the first read until all writes have finished.
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

static bool private_sync(int fd) {
    int result;
    do result = fsync(fd); while (result < 0 && errno == EINTR);
    return result == 0;
}

// Walk a component at a time using directory descriptors. NOFOLLOW on
// the final file alone would allow symlinks higher up in the path.
static int private_descend(int parent, const char *name, bool private) {
    if (!*name || strchr(name, '/') || !strcmp(name, ".") || !strcmp(name, "..")) return -1;
    int flags = O_RDONLY | O_NOFOLLOW | O_DIRECTORY | O_CLOEXEC;
    int fd = openat(parent, name, flags);
    if (fd < 0 && errno == ENOENT) {
        if (mkdirat(parent, name, 0700) && errno != EEXIST) return -1;
        if (!private_sync(parent)) return -1;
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

static int private_directory(const char *const *path, guint components) {
    const char *base = g_get_user_data_dir();
    if (!base || !g_path_is_absolute(base)) return -1;
    int dir = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    char **parts = g_strsplit(base, "/", -1);
    for (char **p = parts; dir >= 0 && *p; ++p) {
        if (!**p) continue;
        int child = private_descend(dir, *p, false);
        close(dir);
        dir = child;
    }
    g_strfreev(parts);
    for (guint i = 0; dir >= 0 && i < components; ++i) {
        int child = private_descend(dir, path[i], true);
        close(dir);
        dir = child;
    }
    return dir;
}

// Zero bytes represent a missing selector only. An existing empty file
// is a failed read, as are a partial read and a file that grew in flight.
static GBytes *private_read(int dir, off_t limit) {
    int fd = openat(dir, "selector", O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return errno == ENOENT ? g_bytes_new(NULL, 0) : NULL;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1 || st.st_uid != geteuid() ||
        (st.st_mode & 07777) != 0600 || st.st_size <= 0 || st.st_size >= limit) {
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

static bool private_replace(int dir, const char *name, const char *id, const char *json,
                            size_t limit, GBytes **snapshot, bool *uncertain) {
    size_t size = json ? strnlen(json, limit) : 0;
    if (*uncertain || !size || size >= limit) return false;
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
    bool ok = used == size && !fchmod(fd, 0600) && private_sync(fd);
    if (close(fd)) ok = false;
    // Reject outside edits even when the writer ignores our advisory lock.
    GBytes *old = ok ? private_read(dir, limit) : NULL;
    ok = old && g_bytes_equal(old, *snapshot);
    g_clear_pointer(&old, g_bytes_unref);
    if (!ok || renameat(dir, tmp, dir, "selector")) {
        unlinkat(dir, tmp, 0);
        return false;
    }
    if (!private_sync(dir)) {
        // The new name may already be visible. Never publish a second
        // write from a model that still believes the old snapshot won.
        *uncertain = true;
        g_printerr("Collection %s was replaced but its durability is uncertain. "
                   "Reopen the app before saving again.\n", name);
        return false;
    }
    g_bytes_unref(*snapshot);
    *snapshot = g_bytes_new(json, size);
    return true;
}
