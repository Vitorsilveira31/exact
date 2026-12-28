// Runtime dependencies of account-backed Linux builds only. A missing ABI
// disables protected storage; there is no plaintext or file credential path.
#include <gio/gio.h>
#include <gmodule.h>

enum { ACCOUNT_KEY = 32, ACCOUNT_NONCE = 24, ACCOUNT_TAG = 16, ACCOUNT_SESSION_MAX = 131072 };
typedef unsigned long long AccountSize;
static struct {
    int (*sodium_init)(void);
    void (*sodium_memzero)(void *, size_t);
    int (*sodium_memcmp)(const void *, const void *, size_t);
    void (*randombytes_buf)(void *, size_t);
    int (*crypto_aead_xchacha20poly1305_ietf_encrypt)(
        guint8 *, AccountSize *, const guint8 *, AccountSize, const guint8 *, AccountSize,
        const guint8 *, const guint8 *, const guint8 *);
    int (*crypto_aead_xchacha20poly1305_ietf_decrypt)(
        guint8 *, AccountSize *, guint8 *, const guint8 *, AccountSize, const guint8 *,
        AccountSize, const guint8 *, const guint8 *);
} account_crypto;

static bool account_symbol(GModule *lib, const char *name, void *target) {
    gpointer symbol;
    if (!g_module_symbol(lib, name, &symbol)) return false;
    memcpy(target, &symbol, sizeof symbol);
    return true;
}

static bool account_crypto_start(void) {
    static GModule *lib;
    if (!lib) lib = g_module_open("libsodium.so.23", G_MODULE_BIND_LOCAL);
    if (!lib) return false;
#define BIND_SODIUM(f) if (!account_symbol(lib, #f, &account_crypto.f)) return false
    BIND_SODIUM(sodium_init);
    BIND_SODIUM(sodium_memzero);
    BIND_SODIUM(sodium_memcmp);
    BIND_SODIUM(randombytes_buf);
    BIND_SODIUM(crypto_aead_xchacha20poly1305_ietf_encrypt);
    BIND_SODIUM(crypto_aead_xchacha20poly1305_ietf_decrypt);
#undef BIND_SODIUM
    return account_crypto.sodium_init() >= 0;
}

// Wipe our copies of the token record, partition keys and decrypted notes
// on the last GBytes unref, even when a GTK callback retains a reference.
typedef struct { gsize n; guint8 data[]; } AccountBuffer;

static void account_buffer_free(gpointer self) {
    AccountBuffer *buffer = self;
    account_crypto.sodium_memzero(buffer->data, buffer->n);
    g_free(buffer);
}

static GBytes *account_protected_bytes(const void *data, gsize n) {
    AccountBuffer *buffer = g_malloc(sizeof *buffer + n);
    buffer->n = n;
    memcpy(buffer->data, data, n);
    return g_bytes_new_with_free_func(buffer->data, n, account_buffer_free, buffer);
}

#ifdef EX_ACCOUNT_STORE_TEST
#define account_vault test_vault
#else
// The libsecret 1 ABI. The opaque objects stay owned by libsecret/GObject.
static struct {
    GType (*service_get_type)(void);
    gpointer (*service_open_sync)(GType, const char *, int, GCancellable *, GError **);
    gpointer (*collection_for_alias_sync)(gpointer, const char *, int, GCancellable *, GError **);
    gboolean (*collection_get_locked)(gpointer);
    GList *(*collection_search_sync)(gpointer, gpointer, GHashTable *, int, GCancellable *, GError **);
    gpointer (*schema_new)(const char *, int, ...);
    void (*schema_unref)(gpointer);
    gboolean (*item_get_locked)(gpointer);
    gboolean (*item_load_secret_sync)(gpointer, GCancellable *, GError **);
    gpointer (*item_get_secret)(gpointer);
    gboolean (*item_set_secret_sync)(gpointer, gpointer, GCancellable *, GError **);
    gboolean (*item_delete_sync)(gpointer, GCancellable *, GError **);
    gpointer (*item_create_sync)(gpointer, gpointer, GHashTable *, const char *, gpointer, int,
                                 GCancellable *, GError **);
    gpointer (*value_new)(const char *, gssize, const char *);
    const char *(*value_get)(gpointer, gsize *);
    void (*value_unref)(gpointer);
} account_secret;

static bool account_secret_start(void) {
    static GModule *lib;
    if (!lib) lib = g_module_open("libsecret-1.so.0", G_MODULE_BIND_LOCAL);
    if (!lib) return false;
#define BIND_SECRET(f) if (!account_symbol(lib, "secret_" #f, &account_secret.f)) return false
    BIND_SECRET(service_get_type);
    BIND_SECRET(service_open_sync);
    BIND_SECRET(collection_for_alias_sync);
    BIND_SECRET(collection_get_locked);
    BIND_SECRET(collection_search_sync);
    BIND_SECRET(schema_new);
    BIND_SECRET(schema_unref);
    BIND_SECRET(item_get_locked);
    BIND_SECRET(item_load_secret_sync);
    BIND_SECRET(item_get_secret);
    BIND_SECRET(item_set_secret_sync);
    BIND_SECRET(item_delete_sync);
    BIND_SECRET(item_create_sync);
    BIND_SECRET(value_new);
    BIND_SECRET(value_get);
    BIND_SECRET(value_unref);
#undef BIND_SECRET
    return true;
}

// Like secrets/src/linux.rs::Keyring, open a fresh session per access and
// reject locked or ambiguous items. Never request unlock or prompt the user.
// out != NULL reads; otherwise put replaces the item or NULL removes it.
static bool account_vault(const char *scope, const char *record, GBytes **out, GBytes *put) {
    enum { OPEN_SESSION = 2, SEARCH_ALL = 2, ATTRIBUTE_STRING = 0 };
    if (out) *out = NULL;
    if (!account_secret_start()) return false;
    GError *error = NULL;
    gpointer service = account_secret.service_open_sync(account_secret.service_get_type(), NULL,
                                                       OPEN_SESSION, NULL, &error);
    if (!service) { g_clear_error(&error); return false; }
    gpointer collection = account_secret.collection_for_alias_sync(service, "default", 0, NULL, &error);
    gpointer schema = account_secret.schema_new("org.exact3.C23.Account", 0,
                                               "scope", ATTRIBUTE_STRING, "record", ATTRIBUTE_STRING, NULL);
    GHashTable *attrs = g_hash_table_new(g_str_hash, g_str_equal);
    g_hash_table_insert(attrs, "scope", (gpointer)scope);
    g_hash_table_insert(attrs, "record", (gpointer)record);
    bool ok = false;
    GList *items = NULL;
    gpointer value = NULL;
    if (!schema || !collection || account_secret.collection_get_locked(collection)) goto done;
    items = account_secret.collection_search_sync(collection, schema, attrs, SEARCH_ALL, NULL, &error);
    if (error || (items && items->next) || account_secret.collection_get_locked(collection)) goto done;
    gpointer item = items ? items->data : NULL;
    if (item && account_secret.item_get_locked(item)) goto done;
    if (out) {
        if (!item) ok = true;
        else if (account_secret.item_load_secret_sync(item, NULL, &error)) {
            value = account_secret.item_get_secret(item);
            gsize n = 0;
            const char *data = value ? account_secret.value_get(value, &n) : NULL;
            if (data && n && n <= ACCOUNT_SESSION_MAX && !account_secret.item_get_locked(item)) {
                *out = account_protected_bytes(data, n);
                ok = true;
            }
        }
    } else if (!put) ok = !item || account_secret.item_delete_sync(item, NULL, &error);
    else {
        gsize n;
        const char *data = g_bytes_get_data(put, &n);
        value = account_secret.value_new(data, n, "application/octet-stream");
        if (!value) goto done;
        if (item) ok = account_secret.item_set_secret_sync(item, value, NULL, &error);
        else {
            gpointer created = account_secret.item_create_sync(collection, schema, attrs,
                "Exact account", value, 0, NULL, &error);
            ok = created != NULL;
            g_clear_object(&created);
        }
    }
done:
    ok = ok && !error && !account_secret.collection_get_locked(collection);
    if (!ok && out) g_clear_pointer(out, g_bytes_unref);
    if (value) account_secret.value_unref(value);
    g_list_free_full(items, g_object_unref);
    g_hash_table_unref(attrs);
    if (schema) account_secret.schema_unref(schema);
    g_clear_object(&collection);
    g_object_unref(service);
    g_clear_error(&error);
    return ok;
}
#endif
