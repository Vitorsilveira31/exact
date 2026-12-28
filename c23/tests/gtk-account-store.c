// The default test substitutes only the credential provider. The separate
// libsecret test runs exclusively inside tests/account-session.sh.
#undef NDEBUG
#include <assert.h>
#include <gio/gio.h>
#include <sys/wait.h>

#ifndef EX_ACCOUNT_SERVICE_TEST
static GHashTable *secrets;
static bool locked, unavailable;
static bool test_vault(const char *scope, const char *record, GBytes **out, GBytes *put) {
    if (locked || unavailable) return false;
    char *id = g_strconcat(scope, ":", record, NULL);
    if (out) {
        *out = g_hash_table_lookup(secrets, id);
        if (*out) g_bytes_ref(*out);
    } else if (put) {
        g_hash_table_replace(secrets, id, g_bytes_ref(put));
        return true;
    } else g_hash_table_remove(secrets, id);
    g_free(id);
    return true;
}

#define EX_ACCOUNT_STORE_TEST
#endif
#define EX_ORIGIN_NAME "notes"
#include "desktop/gtk-account-store.h"

static const char app[] = "org.example.Test";
static const char issuer[] = "https://issuer.invalid";
static const char client[] = "test-client";
static const char subject[] = "user/../one";
static GBytes *login, *notes;

static void start(const char *application, const char *provider, const char *oauth_client, bool saved) {
    assert(account_store_start(application, provider, oauth_client));
    GBytes *session = NULL;
    assert(account_store_load_session(&session));
    if (saved) assert(session && g_bytes_equal(session, login));
    else assert(!session);
    g_clear_pointer(&session, g_bytes_unref);
}

static void open_partition(const char *user, GBytes *expected) {
    GBytes *data = NULL;
    assert(account_store_select(user, &data));
    if (expected) assert(data && g_bytes_equal(data, expected));
    else assert(!data);
    g_clear_pointer(&data, g_bytes_unref);
}

#ifdef EX_ACCOUNT_SERVICE_TEST
#include "account-test-vault.h"
int main(void) {
    GDBusConnection *bus = test_vault_bus();
    if (!bus) return 2;

    start(app, issuer, client, false);
    // Include embedded NULs and span the maximum OAuth record size.
    guint8 *bytes = g_malloc(70000);
    account_crypto.randombytes_buf(bytes, 70000);
    bytes[1] = 0;
    login = g_bytes_new_take(bytes, 70000);
    notes = g_bytes_new_static("private-title", 13);
    assert(account_store_save_session(login));
    open_partition(subject, NULL);
    assert(account_store_write(notes));
    assert(account_store_save_session(NULL));
    GBytes *data = NULL;
    assert(account_store_load_session(&data) && !data);
    assert(!account_store_select(subject, &data) && !data);
    assert(account_store_save_session(login));
    open_partition("second", NULL);
    account_store_stop();
    start(app, issuer, client, true);
    open_partition(subject, notes);

    // The next read and write must observe the lock without a prompt.
    const char *paths[] = {"/org/freedesktop/secrets/collection/login", NULL};
    GVariant *reply = g_dbus_connection_call_sync(bus, "org.freedesktop.secrets",
        "/org/freedesktop/secrets", "org.freedesktop.Secret.Service", "Lock",
        g_variant_new("(^ao)", paths), G_VARIANT_TYPE("(aoo)"),
        G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, NULL);
    assert(reply);
    g_variant_unref(reply);
    assert(!account_store_write(notes));
    assert(!account_store_load_session(&data) && !data);
    account_store_stop();
    g_object_unref(bus);
    g_bytes_unref(login);
    g_bytes_unref(notes);
    puts("Private Secret Service passed binary session, partition recovery and lock checks");
}
#else
static void isolation(const char *application, const char *provider, const char *oauth_client) {
    start(application, provider, oauth_client, false);
    assert(account_store_save_session(login));
    open_partition(subject, NULL);
    account_store_stop();
}

static void clean(const char *path) {
    GDir *dir = g_dir_open(path, 0, NULL);
    assert(dir);
    const char *entry;
    while ((entry = g_dir_read_name(dir))) {
        char *child = g_build_filename(path, entry, NULL);
        struct stat st;
        assert(!lstat(child, &st));
        if (S_ISDIR(st.st_mode)) {
            assert((st.st_mode & 07777) == 0700);
            clean(child);
        } else {
            assert(S_ISREG(st.st_mode) && (st.st_mode & 07777) == 0600);
            char *bytes;
            gsize n;
            assert(g_file_get_contents(child, &bytes, &n, NULL));
            assert(!memmem(bytes, n, "test-login", 10));
            assert(!memmem(bytes, n, "private-title", 13));
            assert(!memmem(bytes, n, subject, strlen(subject)));
            g_free(bytes);
            assert(!unlink(child));
        }
        g_free(child);
    }
    g_dir_close(dir);
    assert(!rmdir(path));
}

int main(void) {
    char *home = g_dir_make_tmp("exact-vault-XXXXXX", NULL);
    assert(home && g_setenv("XDG_DATA_HOME", home, TRUE));
    secrets = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)g_bytes_unref);
    login = g_bytes_new_static("test-login", 10);
    notes = g_bytes_new_static("private-title", 13);
    GBytes *data = NULL;
    assert(!account_store_start("../invalid", issuer, client));
    char *link = g_build_filename(home, "exact-c23", NULL);
    assert(!symlink(home, link));
    assert(!account_store_start(app, issuer, client));
    assert(!unlink(link));
    g_free(link);
    start(app, issuer, client, false);

    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        account_store_stop();
        _exit(!account_store_start(app, issuer, client) && errno == EWOULDBLOCK ? 0 : 1);
    }
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(!account_store_select(subject, &data) && !data);
    assert(!account_store_write(notes));
    assert(account_store_save_session(login));
    assert(!account_store_select("", &data));
    open_partition(subject, NULL);
    GBytes *oversize = g_bytes_new_take(g_malloc0(ACCOUNT_CAP), ACCOUNT_CAP);
    assert(!account_store_write(oversize));
    g_bytes_unref(oversize);
    assert(account_store_write(notes));
    int dir = dup(account_disk.directory);
    char *name = g_strdup(account_disk.name);
    assert(dir >= 0 && !strstr(name, "user"));
    GBytes *first = account_file_read(dir, name);
    assert(first && !g_bytes_equal(first, notes));
    assert(account_store_write(notes));
    GBytes *second = account_file_read(dir, name);
    assert(second && !g_bytes_equal(second, first));
    assert(account_store_save_session(NULL) && !account_store_write(notes));
    assert(!account_store_select(subject, &data));
    account_store_stop();

    isolation("org.example.Other", issuer, client);
    isolation(app, "https://other.invalid", client);
    isolation(app, issuer, "other");
    start(app, issuer, client, false);
    assert(account_store_save_session(login));
    open_partition("second", NULL);
    assert(account_store_write(login));
    // A valid envelope copied from another subject must fail authentication.
    char *other = g_strdup(account_disk.name);
    assert(renameat(dir, other, dir, name) == 0);
    assert(!account_store_select(subject, &data) && !data);
    assert(!account_store_write(login));
    assert(!renameat(dir, name, dir, other));
    g_free(other);
    gsize length;
    const char *cipher = g_bytes_get_data(second, &length);
    int fd = openat(dir, name, O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(fd >= 0 && write(fd, cipher, length) == (ssize_t)length && !close(fd));
    open_partition(subject, notes);
    account_store_stop();
    start(app, issuer, client, true);
    open_partition(subject, notes);
    locked = true;
    assert(!account_store_write(login));
    assert(!account_store_load_session(&data) && !data);
    assert(!account_store_select(subject, &data) && !data);
    locked = false;
    assert(account_store_load_session(&data) && g_bytes_equal(data, login));
    g_clear_pointer(&data, g_bytes_unref);
    assert(!account_store_write(login));
    open_partition(subject, notes);
    unavailable = true;
    assert(!account_store_select(subject, &data) && !data);
    unavailable = false;
    account_store_stop();
    start(app, issuer, client, true);
    open_partition(subject, notes);
    assert(account_store_select(NULL, NULL) && !account_store_write(login));
    open_partition(subject, notes);
    assert(test_vault(account_disk.scope, "session", NULL, notes));
    assert(!account_store_write(notes));
    assert(!account_store_save_session(login));
    assert(account_store_load_session(&data) && g_bytes_equal(data, notes));
    g_clear_pointer(&data, g_bytes_unref);
    assert(account_store_save_session(login));
    open_partition(subject, notes);
    // Losing a partition key must not cause the ciphertext to be replaced.
    GBytes *key = g_bytes_ref(account_disk.key);
    assert(test_vault(account_disk.scope, name, NULL, NULL));
    assert(!account_store_select(subject, &data) && !data);
    assert(test_vault(account_disk.scope, name, NULL, key));
    g_bytes_unref(key);
    open_partition(subject, notes);
    GBytes *locator = g_bytes_ref(account_disk.locator);
    assert(test_vault(account_disk.scope, "locator", NULL, NULL));
    assert(!account_store_write(login));
    assert(!account_store_select(subject, &data) && !data);
    assert(test_vault(account_disk.scope, "locator", NULL, locator));
    g_bytes_unref(locator);
    open_partition(subject, notes);
    // A foreign edit between load and commit must survive the failed save.
    fd = openat(dir, name, O_WRONLY);
    char corrupt = cipher[length - 1] ^ 1;
    assert(fd >= 0 && pwrite(fd, &corrupt, 1, length - 1) == 1 && !close(fd));
    assert(!account_store_write(login));
    assert(!account_store_select(subject, &data) && !data);
    assert(!unlinkat(dir, name, 0));
    assert(!symlinkat(".", dir, name));
    assert(!account_store_select(subject, &data) && !data);
    assert(!unlinkat(dir, name, 0));
    close(dir);
    g_free(name);
    g_bytes_unref(first);
    g_bytes_unref(second);
    account_store_stop();
    g_bytes_unref(login);
    g_bytes_unref(notes);
    g_hash_table_unref(secrets);
    clean(home);
    g_free(home);
    puts("Account store passed isolation, locking, encrypted snapshots and conflict checks");
}
#endif
