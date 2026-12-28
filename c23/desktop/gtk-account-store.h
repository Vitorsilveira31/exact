// Private Linux account storage. The authenticated account provider owns
// the subject and session format. Do not expose this API to Contract code.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include "gtk-account-store-vault.h"

enum { ACCOUNT_CAP = 262144, ACCOUNT_OVERHEAD = ACCOUNT_NONCE + ACCOUNT_TAG };
static struct {
    int lock, directory;
    char *scope, *name;
    GBytes *session, *snapshot, *locator, *key;
    bool loaded, uncertain;
} account_disk = {.lock = -1, .directory = -1};

static bool account_sync(int fd) {
    int rc;
    do rc = fsync(fd); while (rc < 0 && errno == EINTR);
    return rc == 0;
}

static int account_child(int parent, const char *component, bool owned) {
    if (!*component || strchr(component, '/') || !strcmp(component, ".") || !strcmp(component, ".."))
        return -1;
    const int flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
    int fd = openat(parent, component, flags);
    if (fd < 0 && errno == ENOENT) {
        if (mkdirat(parent, component, 0700) && errno != EEXIST) return -1;
        if (!account_sync(parent)) return -1;
        fd = openat(parent, component, flags);
    }
    if (fd >= 0 && owned) {
        struct stat st;
        if (fstat(fd, &st) || st.st_uid != geteuid() || (st.st_mode & 07777) != 0700) {
            close(fd);
            return -1;
        }
    }
    return fd;
}

static int account_directory(const char *id) {
    const char *base = g_get_user_data_dir();
    if (!base || !g_path_is_absolute(base)) return -1;
    int dir = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    char **parts = g_strsplit(base, "/", -1);
    for (char **p = parts; dir >= 0 && *p; ++p) {
        if (!**p) continue;
        int child = account_child(dir, *p, false);
        close(dir);
        dir = child;
    }
    g_strfreev(parts);
    const char *path[] = {"exact-c23", "accounts", id};
    for (guint j = 0; dir >= 0 && j < G_N_ELEMENTS(path); ++j) {
        int child = account_child(dir, path[j], true);
        close(dir);
        dir = child;
    }
    return dir;
}

static void account_detach(void) {
    g_clear_pointer(&account_disk.name, g_free);
    g_clear_pointer(&account_disk.snapshot, g_bytes_unref);
    g_clear_pointer(&account_disk.locator, g_bytes_unref);
    g_clear_pointer(&account_disk.key, g_bytes_unref);
}

static void account_forget(void) {
    account_detach();
    g_clear_pointer(&account_disk.session, g_bytes_unref);
    account_disk.loaded = false;
}

static void account_store_stop(void) {
    account_forget();
    if (account_disk.directory >= 0) close(account_disk.directory);
    if (account_disk.lock >= 0) close(account_disk.lock);
    account_disk.directory = account_disk.lock = -1;
    g_clear_pointer(&account_disk.scope, g_free);
}

static bool account_store_start(const char *id, const char *issuer, const char *client) {
    if (account_disk.lock >= 0 || !id || !g_application_id_is_valid(id) ||
        !issuer || !*issuer || !client || !*client || !account_crypto_start()) return false;
    int lock = account_directory(id);
    if (lock < 0) return false;
    if (flock(lock, LOCK_EX | LOCK_NB)) {
        int saved = errno;
        close(lock);
        errno = saved;
        return false;
    }
    // Include the NUL delimiters so different splits of the same bytes
    // cannot alias each other. These public identifiers are not credentials.
    GChecksum *hash = g_checksum_new(G_CHECKSUM_SHA256);
    const char *parts[] = {"Exact C23 account v1", id, issuer, client};
    for (guint i = 0; i < G_N_ELEMENTS(parts); ++i)
        g_checksum_update(hash, (const guint8 *)parts[i], strlen(parts[i]) + 1);
    account_disk.scope = g_strdup(g_checksum_get_string(hash));
    g_checksum_free(hash);
    account_disk.lock = lock;
    account_disk.directory = account_child(lock, account_disk.scope, true);
    if (account_disk.directory < 0) {
        account_store_stop();
        return false;
    }
    account_disk.uncertain = false;
    return true;
}

static bool account_equal(GBytes *a, GBytes *b) {
    if (!a || !b) return a == b;
    gsize n = g_bytes_get_size(a);
    return n == g_bytes_get_size(b) && !account_crypto.sodium_memcmp(
        g_bytes_get_data(a, NULL), g_bytes_get_data(b, NULL), n);
}

// The host re-reads the session on keyring lock or ownership changes.
// A previously attached subject must never survive a change of login.
static bool account_store_load_session(GBytes **out) {
    if (!out) return false;
    *out = NULL;
    if (!account_disk.scope || !account_vault(account_disk.scope, "session", out, NULL)) {
        account_forget();
        return false;
    }
    if (!account_equal(*out, account_disk.session)) {
        account_forget();
        if (*out) account_disk.session = g_bytes_ref(*out);
    }
    account_disk.loaded = true;
    return true;
}

static bool account_current(void) {
    GBytes *record = NULL;
    bool ok = account_disk.loaded && account_vault(account_disk.scope, "session", &record, NULL) &&
              account_equal(record, account_disk.session);
    g_clear_pointer(&record, g_bytes_unref);
    if (!ok) account_forget();
    return ok;
}

static bool account_store_save_session(GBytes *data) {
    account_detach();
    gsize n = data ? g_bytes_get_size(data) : 0;
    if ((data && (!n || n > ACCOUNT_SESSION_MAX)) || !account_current()) return false;
    bool ok = account_vault(account_disk.scope, "session", NULL, data);
    account_forget();
    GBytes *saved = NULL;
    ok = ok && account_store_load_session(&saved) && account_equal(data, saved);
    g_clear_pointer(&saved, g_bytes_unref);
    if (!ok) account_forget();
    return ok;
}

// Zero-length GBytes denote a missing file. NULL is always an error.
static GBytes *account_file_read(int dir, const char *name) {
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return errno == ENOENT ? g_bytes_new(NULL, 0) : NULL;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_nlink != 1 ||
        (st.st_mode & 07777) != 0600 || st.st_size <= ACCOUNT_OVERHEAD ||
        st.st_size >= ACCOUNT_CAP + ACCOUNT_OVERHEAD) {
        close(fd);
        return NULL;
    }
    guint8 *bytes = g_malloc(st.st_size + 1);
    ssize_t used = 0;
    while (used <= st.st_size) {
        ssize_t n = read(fd, bytes + used, st.st_size + 1 - used);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) used = -1;
        if (n <= 0) break;
        used += n;
    }
    close(fd);
    if (used == st.st_size) return g_bytes_new_take(bytes, used);
    g_free(bytes);
    return NULL;
}

static bool account_empty(void) {
    int fd = openat(account_disk.directory, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return false;
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return false; }
    errno = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)))
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) break;
    bool empty = !entry && !errno;
    closedir(dir);
    return empty;
}

// Locator and encryption keys are independent random records. Missing
// keys for existing partitions must not silently create replacement keys.
static GBytes *account_key(const char *slot, bool create) {
    GBytes *key = NULL;
    if (!account_vault(account_disk.scope, slot, &key, NULL)) return NULL;
    if (!key && create) {
        guint8 bytes[ACCOUNT_KEY];
        account_crypto.randombytes_buf(bytes, sizeof bytes);
        GBytes *fresh = account_protected_bytes(bytes, sizeof bytes);
        account_crypto.sodium_memzero(bytes, sizeof bytes);
        bool ok = account_vault(account_disk.scope, slot, NULL, fresh) &&
                  account_vault(account_disk.scope, slot, &key, NULL) && account_equal(key, fresh);
        g_bytes_unref(fresh);
        if (!ok) g_clear_pointer(&key, g_bytes_unref);
    }
    if (key && g_bytes_get_size(key) != ACCOUNT_KEY) g_clear_pointer(&key, g_bytes_unref);
    return key;
}

static char *account_locator(const char *subject) {
    account_disk.locator = account_key("locator", account_empty());
    if (!account_disk.locator) return NULL;
    GHmac *hash = g_hmac_new(G_CHECKSUM_SHA256, g_bytes_get_data(account_disk.locator, NULL), ACCOUNT_KEY);
    g_hmac_update(hash, (const guint8 *)EX_ORIGIN_NAME, sizeof(EX_ORIGIN_NAME));
    g_hmac_update(hash, (const guint8 *)subject, strlen(subject));
    char *name = g_strdup(g_hmac_get_string(hash));
    g_hmac_unref(hash);
    return name;
}

static bool account_key_current(const char *slot, GBytes *expected) {
    GBytes *key = account_key(slot, false);
    bool ok = key && account_equal(key, expected);
    g_clear_pointer(&key, g_bytes_unref);
    return ok;
}

// XChaCha20-Poly1305 (libsodium). Bind each envelope to the provider
// scope and opaque partition, even if a file is moved between accounts.
static GBytes *account_transform(GBytes *input, bool encrypt) {
    gsize n;
    const guint8 *source = g_bytes_get_data(input, &n);
    gsize size = encrypt ? n + ACCOUNT_OVERHEAD : n - ACCOUNT_OVERHEAD;
    guint8 *result = g_malloc(size);
    const guint8 *key = g_bytes_get_data(account_disk.key, NULL);
    char *aad = g_strconcat("Exact C23 snapshot v1:", account_disk.scope, ":", account_disk.name, NULL);
    int rc;
    if (encrypt) {
        account_crypto.randombytes_buf(result, ACCOUNT_NONCE);
        rc = account_crypto.crypto_aead_xchacha20poly1305_ietf_encrypt(
            result + ACCOUNT_NONCE, NULL, source, n, (guint8 *)aad, strlen(aad), NULL, result, key);
    } else {
        rc = account_crypto.crypto_aead_xchacha20poly1305_ietf_decrypt(
            result, NULL, NULL, source + ACCOUNT_NONCE, n - ACCOUNT_NONCE, (guint8 *)aad, strlen(aad), source, key);
    }
    g_free(aad);
    if (!rc && encrypt) return g_bytes_new_take(result, size);
    GBytes *plain = rc ? NULL : account_protected_bytes(result, size);
    account_crypto.sodium_memzero(result, size);
    g_free(result);
    return plain;
}

static bool account_store_select(const char *subject, GBytes **out) {
    account_detach();
    if (out) *out = NULL;
    if (!subject) return true;
    if (!out || !*subject || !g_utf8_validate(subject, -1, NULL) || !account_disk.session ||
        !account_current() || account_disk.uncertain) return false;
    account_disk.name = account_locator(subject);
    if (!account_disk.name) return false;
    account_disk.snapshot = account_file_read(account_disk.directory, account_disk.name);
    if (!account_disk.snapshot) goto failed;
    bool present = g_bytes_get_size(account_disk.snapshot) != 0;
    account_disk.key = account_key(account_disk.name, !present);
    if (!account_disk.key) goto failed;
    if (present && !(*out = account_transform(account_disk.snapshot, false))) goto failed;
    if (account_current()) return true;
failed:
    g_clear_pointer(out, g_bytes_unref);
    account_detach();
    return false;
}

static bool account_commit(GBytes *bytes) {
    int dir = account_disk.directory;
    char *uuid = g_uuid_string_random();
    char *tmp = g_strconcat(".pending-", uuid, NULL);
    g_free(uuid);
    int fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) { g_free(tmp); return false; }
    gsize size, used = 0;
    const guint8 *src = g_bytes_get_data(bytes, &size);
    while (used < size) {
        ssize_t n = write(fd, src + used, size - used);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        used += n;
    }
    bool ok = used == size && !fchmod(fd, 0600) && account_sync(fd);
    if (close(fd)) ok = false;
    // Check for a keyring lock or a foreign replacement before publishing.
    ok = ok && account_key_current("locator", account_disk.locator) &&
         account_key_current(account_disk.name, account_disk.key) && account_current();
    GBytes *old = ok ? account_file_read(dir, account_disk.name) : NULL;
    ok = old && g_bytes_equal(old, account_disk.snapshot) && !renameat(dir, tmp, dir, account_disk.name);
    g_clear_pointer(&old, g_bytes_unref);
    if (!ok) unlinkat(dir, tmp, 0);
    else if (!account_sync(dir)) {
        // The rename may have succeeded without reaching stable storage.
        // Only reopening can establish which snapshot is authoritative.
        account_disk.uncertain = true;
        ok = false;
    }
    g_free(tmp);
    return ok;
}

static bool account_store_write(GBytes *data) {
    if (!data || !account_disk.key || account_disk.uncertain || !g_bytes_get_size(data) ||
        g_bytes_get_size(data) >= ACCOUNT_CAP || !account_current()) return false;
    GBytes *bytes = account_transform(data, true);
    if (!bytes || !account_commit(bytes)) {
        g_clear_pointer(&bytes, g_bytes_unref);
        account_detach();
        return false;
    }
    g_bytes_unref(account_disk.snapshot);
    account_disk.snapshot = bytes;
    return true;
}
