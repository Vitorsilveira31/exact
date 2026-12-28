// OAuth for the Linux development provider. Only the authorization URL is
// public. Call exchange/profile on a worker that exclusively owns its session.
#pragma once
#include <errno.h>
#include <string.h>
#include <sys/random.h>
#include <gio/gio.h>
#include <curl/curl.h>

#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

typedef struct OAuthFlow {
    char *url, *verifier, *state;
    long status;
    bool used;
} OAuthFlow;

typedef struct OAuthSession {
    char *subject, *access, *refresh;
    gint64 expires;
} OAuthSession;

enum { OAUTH_TOKEN_LIMIT = 32768, OAUTH_STORE_LIMIT = 68 * 1024 };

static void oauth_wipe(void *data, gsize length) {
    volatile unsigned char *p = data;
    while (length--) *p++ = 0;
}

static void oauth_drop(gpointer value) {
    if (!value) return;
    oauth_wipe(value, strlen(value));
    g_free(value);
}

static inline void oauth_flow_free(OAuthFlow *flow) {
    if (!flow) return;
    oauth_drop(flow->verifier);
    oauth_drop(flow->state);
    oauth_drop(flow->url);
    g_free(flow);
}

static inline void oauth_session_free(OAuthSession *session) {
    if (!session) return;
    oauth_drop(session->access);
    oauth_drop(session->refresh);
    g_free(session->subject);
    g_free(session);
}

static inline const char *oauth_url(const OAuthFlow *flow) { return flow->url; }
static inline const char *oauth_subject(const OAuthSession *session) { return session->subject; }

// Match Transport::Loopback. No URL normalization or host name resolution
// is involved in constructing any request that carries credentials.
static bool oauth_config(void) {
    const char *prefix = "http://127.0.0.1:";
    const char *issuer = EX_ACCOUNT_ISSUER;
    if (!g_str_has_prefix(issuer, prefix)) return false;
    const char *p = issuer + strlen(prefix);
    if (!*p || *p == '0') return false;
    unsigned port = 0;
    for (; *p; ++p) {
        if (!g_ascii_isdigit(*p)) return false;
        port = port * 10 + (*p - '0');
        if (port > 65535) return false;
    }
    const char *id = EX_ACCOUNT_CALLBACK;
    if (!g_ascii_isalpha(*id) || !strchr(id, '.')) return false;
    for (p = id; g_ascii_isalnum(*p) || *p == '.' || *p == '-' || *p == '+'; ++p) {}
    if (strcmp(p, ":/oauth")) return false;
    const char *scopes = EX_ACCOUNT_SCOPES;
    if (!*EX_ACCOUNT_CLIENT || !*scopes || !g_utf8_validate(scopes, -1, NULL)) return false;
    for (p = scopes; *p; p = g_utf8_next_char(p)) {
        gunichar c = g_utf8_get_char(p);
        if (c == ' ') {
            if (p == scopes || p[1] == ' ' || !p[1]) return false;
        } else if (g_unichar_isspace(c) || g_unichar_iscntrl(c)) return false;
    }
    return true;
}

static char *oauth_base64(const guchar *bytes, gsize size) {
    char *value = g_base64_encode(bytes, size);
    for (char *p = value; *p; ++p) {
        if (*p == '/') *p = '_';
        else if (*p == '+') *p = '-';
        else if (*p == '=') { *p = 0; break; }
    }
    return value;
}

static inline OAuthFlow *oauth_begin(void) {
    if (!oauth_config()) return NULL;
    guchar nonce[56], digest[32];
    for (gsize used = 0; used < sizeof nonce;) {
        ssize_t n = getrandom(nonce + used, sizeof nonce - used, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { oauth_wipe(nonce, sizeof nonce); return NULL; }
        used += n;
    }
    OAuthFlow *flow = g_new0(OAuthFlow, 1);
    flow->verifier = oauth_base64(nonce, 32);
    flow->state = oauth_base64(nonce + 32, 24);
    oauth_wipe(nonce, sizeof nonce);
    GChecksum *sha = g_checksum_new(G_CHECKSUM_SHA256);
    g_checksum_update(sha, (const guchar *)flow->verifier, -1);
    gsize length = sizeof digest;
    g_checksum_get_digest(sha, digest, &length);
    g_checksum_free(sha);
    char *challenge = oauth_base64(digest, length);
    char *client = g_uri_escape_string(EX_ACCOUNT_CLIENT, NULL, FALSE);
    char *callback = g_uri_escape_string(EX_ACCOUNT_CALLBACK, NULL, FALSE);
    char *scopes = g_uri_escape_string(EX_ACCOUNT_SCOPES, NULL, FALSE);
    flow->url = g_strdup_printf("%s/oauth/authorize?response_type=code&client_id=%s&redirect_uri=%s"
                                "&code_challenge=%s&code_challenge_method=S256&state=%s&scope=%s",
                                EX_ACCOUNT_ISSUER, client, callback, challenge, flow->state, scopes);
    g_free(scopes);
    g_free(callback);
    g_free(client);
    g_free(challenge);
    return flow;
}

static unsigned oauth_diff(const unsigned char *a, const unsigned char *b, gsize length) {
    volatile unsigned diff = 0;
    for (gsize i = 0; i < length; ++i) diff |= a[i] ^ b[i];
    return diff;
}

static GHashTable *oauth_callback(const OAuthFlow *flow, const char *uri) {
    const char *path = EX_ACCOUNT_CALLBACK;
    if (!flow || flow->used || !uri || !g_str_has_prefix(uri, path) ||
        uri[strlen(path)] != '?' || strlen(uri) > OAUTH_TOKEN_LIMIT) return NULL;
    for (const char *p = uri; *p; ++p)
        if (*p == '#' || *p == '\\' || g_ascii_iscntrl(*p) || *p == ' ') return NULL;
    // Inspect all decoded names before using any value. A duplicate encoded
    // name must not override state, issuer, or the provider's refusal.
    GHashTable *args = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, oauth_drop);
    GUriParamsIter iter;
    g_uri_params_iter_init(&iter, uri + strlen(path) + 1, -1, "&", G_URI_PARAMS_WWW_FORM);
    char *name, *value;
    GError *error = NULL;
    while (g_uri_params_iter_next(&iter, &name, &value, &error)) {
        if (!g_hash_table_insert(args, name, value)) goto invalid;
    }
    if (error) { g_error_free(error); goto invalid; }
    const char *state = g_hash_table_lookup(args, "state");
    const char *issuer = g_hash_table_lookup(args, "iss");
    const char *code = g_hash_table_lookup(args, "code");
    const char *denial = g_hash_table_lookup(args, "error");
    if (state && strlen(state) == strlen(flow->state) &&
        !oauth_diff((const guchar *)state, (const guchar *)flow->state, strlen(state)) &&
        (!issuer || !strcmp(issuer, EX_ACCOUNT_ISSUER)) &&
        ((code && *code && !denial) || (denial && *denial && !code))) return args;
invalid:
    g_hash_table_unref(args);
    return NULL;
}

static inline bool oauth_matches(const OAuthFlow *flow, const char *uri) {
    GHashTable *args = oauth_callback(flow, uri);
    if (!args) return false;
    g_hash_table_unref(args);
    return true;
}

static inline const char *oauth_denial(const OAuthFlow *flow, const char *uri) {
    GHashTable *args = oauth_callback(flow, uri);
    if (!args) return NULL;
    const char *denial = g_hash_table_lookup(args, "error");
    const char *reason = !denial ? NULL : !strcmp(denial, "access_denied") ?
                         "access_denied" : "authorization_refused";
    g_hash_table_unref(args);
    return reason;
}

// Match the Rust provider's public identity guard, including the account key
// obtained by hashing length-prefixed issuer and subject strings.
static bool oauth_identity_ok(const char *subject, const char *first, const char *second) {
    if (!*subject || !*first || (second && !*second)) return false;
    GChecksum *sha = g_checksum_new(G_CHECKSUM_SHA256);
    const char *fields[] = {EX_ACCOUNT_ISSUER, subject};
    for (guint n = 0; n < G_N_ELEMENTS(fields); ++n) {
        guint32 len = GUINT32_TO_BE((guint32)strlen(fields[n]));
        g_checksum_update(sha, (const guchar *)&len, sizeof len);
        g_checksum_update(sha, (const guchar *)fields[n], -1);
    }
    const char *key = g_checksum_get_string(sha);
    bool ok = !strstr(subject, first) && !strstr(EX_ACCOUNT_ISSUER, first) && !strstr(key, first) &&
              (!second || (!strstr(subject, second) && !strstr(EX_ACCOUNT_ISSUER, second) &&
                           !strstr(key, second)));
    g_checksum_free(sha);
    return ok;
}

static bool oauth_valid(const char *subject, const char *access, const char *refresh) {
    if (!subject || !access) return false;
    const char *end = access;
    while (*end && (g_ascii_isalnum(*end) || strchr("-._~+/", *end))) ++end;
    if (end == access) return false;
    while (*end == '=') ++end;
    return !*end && oauth_identity_ok(subject, access, refresh);
}

static void oauth_free_array(gpointer data) {
    GByteArray *bytes = data;
    oauth_wipe(bytes->data, bytes->len);
    g_byte_array_unref(bytes);
}

static GBytes *oauth_bytes(GByteArray *bytes) {
    return g_bytes_new_with_free_func(bytes->data, bytes->len, oauth_free_array, bytes);
}

// These bytes belong in the secret store. The checksum detects corruption
// and prevents accidentally opening a session with a different manifest.
// It provides neither confidentiality nor authentication.
static void oauth_checksum(const guchar *bytes, gsize size, guchar out[32]) {
    const char *fields[] = {"Exact Linux OAuth 1", EX_ACCOUNT_ISSUER, EX_ACCOUNT_CLIENT,
                            EX_ACCOUNT_CALLBACK, EX_ACCOUNT_SCOPES};
    GChecksum *sha = g_checksum_new(G_CHECKSUM_SHA256);
    for (guint i = 0; i < G_N_ELEMENTS(fields); ++i)
        g_checksum_update(sha, (const guchar *)fields[i], strlen(fields[i]) + 1);
    g_checksum_update(sha, bytes, size);
    gsize length = 32;
    g_checksum_get_digest(sha, out, &length);
    g_checksum_free(sha);
}

static inline GBytes *oauth_encode(const OAuthSession *session) {
    if (!session) return NULL;
    const char *fields[] = {session->subject, session->access, session->refresh ? session->refresh : ""};
    guint64 expires = GUINT64_TO_BE((guint64)session->expires);
    guchar checksum[32];
    gsize length = sizeof expires + sizeof checksum;
    for (guint i = 0; i < G_N_ELEMENTS(fields); ++i) length += strlen(fields[i]) + 1;
    if (length > OAUTH_STORE_LIMIT) return NULL;
    GByteArray *store = g_byte_array_sized_new(length);
    g_byte_array_append(store, (const guchar *)&expires, sizeof expires);
    for (guint i = 0; i < G_N_ELEMENTS(fields); ++i)
        g_byte_array_append(store, (const guchar *)fields[i], strlen(fields[i]) + 1);
    oauth_checksum(store->data, store->len, checksum);
    g_byte_array_append(store, checksum, sizeof checksum);
    return oauth_bytes(store);
}

static inline OAuthSession *oauth_decode(GBytes *encoded) {
    if (!encoded || !oauth_config()) return NULL;
    gsize size;
    const guchar *bytes = g_bytes_get_data(encoded, &size);
    guchar checksum[32];
    guint64 expires;
    if (size > OAUTH_STORE_LIMIT || size < sizeof expires + sizeof checksum + 3) return NULL;
    size -= sizeof checksum;
    oauth_checksum(bytes, size, checksum);
    if (oauth_diff(checksum, bytes + size, sizeof checksum)) return NULL;
    memcpy(&expires, bytes, sizeof expires);
    expires = GUINT64_FROM_BE(expires);
    if (expires > G_MAXINT64) return NULL;
    const char *fields[3];
    const char *p = (const char *)bytes + sizeof expires, *end = (const char *)bytes + size;
    for (guint i = 0; i < G_N_ELEMENTS(fields); ++i) {
        const char *zero = memchr(p, 0, end - p);
        if (!zero || !g_utf8_validate(p, zero - p, NULL)) return NULL;
        fields[i] = p;
        p = zero + 1;
    }
    if (p != end) return NULL;
    const char *refresh = *fields[2] ? fields[2] : NULL;
    if (!oauth_valid(fields[0], fields[1], refresh)) return NULL;
    OAuthSession *session = g_new0(OAuthSession, 1);
    *session = (OAuthSession){g_strdup(fields[0]), g_strdup(fields[1]), g_strdup(refresh), expires};
    return session;
}

typedef struct {
    GByteArray *body;
    GCancellable *cancel;
    gsize remaining, headers;
} OAuthTransfer;

static size_t oauth_receive(char *data, size_t size, size_t count, void *context) {
    OAuthTransfer *io = context;
    if (!size || count > io->remaining / size || g_cancellable_is_cancelled(io->cancel)) return 0;
    g_byte_array_append(io->body, (const guchar *)data, size * count);
    io->remaining -= size * count;
    return size * count;
}

static size_t oauth_headers(char *data, size_t size, size_t count, void *context) {
    (void)data;
    OAuthTransfer *io = context;
    if (!size || count > io->headers / size) return 0;
    io->headers -= size * count;
    return size * count;
}

static int oauth_cancelled(void *context, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
    (void)a; (void)b; (void)c; (void)d;
    return g_cancellable_is_cancelled(context);
}

// Use a fresh easy handle per request. Never accept a caller-supplied URL,
// environment proxy, redirect, authentication challenge, or cookie jar.
static GBytes *oauth_http(const char *form, const char *access, GCancellable *cancel, long *status) {
    *status = 0;
    if (g_cancellable_is_cancelled(cancel) || !oauth_config() || !!form == !!access) return NULL;
    CURL *curl = curl_easy_init();
    if (!curl) return NULL;
    char *url = g_strconcat(EX_ACCOUNT_ISSUER, form ? "/oauth/token" : "/api/me", NULL);
    char *auth = access ? g_strconcat("Authorization: Bearer ", access, NULL) : NULL;
    // Avoid reallocating a token response into a second, unwiped buffer.
    OAuthTransfer io = {g_byte_array_sized_new(form ? OAUTH_TOKEN_LIMIT : 0), cancel,
                        form ? OAUTH_TOKEN_LIMIT : JSON_BYTES - 1, 16384};
    struct curl_slist *headers = curl_slist_append(NULL, "Accept: application/json");
    GBytes *reply = NULL;
    if (!headers || !curl_slist_append(headers, form ? "Content-Type: application/x-www-form-urlencoded" : auth))
        goto done;
#define OAUTH_SET(option, value) do { if (curl_easy_setopt(curl, option, value) != CURLE_OK) goto done; } while (0)
    OAUTH_SET(CURLOPT_URL, url);
    OAUTH_SET(CURLOPT_PROTOCOLS_STR, "http");
    OAUTH_SET(CURLOPT_FOLLOWLOCATION, 0L);
    OAUTH_SET(CURLOPT_PROXY, "");
    OAUTH_SET(CURLOPT_NETRC, (long)CURL_NETRC_IGNORED);
    OAUTH_SET(CURLOPT_HTTPHEADER, headers);
    OAUTH_SET(CURLOPT_TIMEOUT_MS, 10000L);
    OAUTH_SET(CURLOPT_NOSIGNAL, 1L);
    OAUTH_SET(CURLOPT_WRITEFUNCTION, oauth_receive);
    OAUTH_SET(CURLOPT_WRITEDATA, &io);
    OAUTH_SET(CURLOPT_HEADERFUNCTION, oauth_headers);
    OAUTH_SET(CURLOPT_HEADERDATA, &io);
    OAUTH_SET(CURLOPT_NOPROGRESS, 0L);
    OAUTH_SET(CURLOPT_XFERINFOFUNCTION, oauth_cancelled);
    OAUTH_SET(CURLOPT_XFERINFODATA, cancel);
    if (form) OAUTH_SET(CURLOPT_POSTFIELDS, form);
#undef OAUTH_SET
    if (curl_easy_perform(curl) == CURLE_OK && !g_cancellable_is_cancelled(cancel) &&
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, status) == CURLE_OK)
        reply = oauth_bytes(io.body);
done:
    if (!reply) oauth_free_array(io.body);
    curl_easy_cleanup(curl);
    if (auth && headers && headers->next) oauth_wipe(headers->next->data, strlen(headers->next->data));
    curl_slist_free_all(headers);
    oauth_drop(auth);
    g_free(url);
    return reply;
}

// Use the same bounded JSON parser as the C23 model, in worker-owned storage.
static const Json *oauth_document(Document *doc, GBytes *reply) {
    gsize length;
    const char *bytes = g_bytes_get_data(reply, &length);
    const Json *root = json_read(doc, bytes, length);
    if (!root || root->kind != J_OBJECT) return NULL;
    GHashTable *names = g_hash_table_new(g_str_hash, g_str_equal);
    for (const Json *v = root->first; v; v = v->next) {
        if (!g_hash_table_add(names, (gpointer)v->key)) { root = NULL; break; }
    }
    g_hash_table_unref(names);
    return root;
}

static const char *oauth_claim(const Json *root, const char *name, const char *alias) {
    const Json *match = NULL;
    for (const Json *v = root->first; v; v = v->next) {
        if (strcmp(v->key, name) && strcmp(v->key, alias)) continue;
        if (match || v->kind != J_STRING) return NULL;
        match = v;
    }
    return match ? match->text : NULL;
}

static OAuthSession *oauth_tokens(const Json *root, const OAuthSession *prior) {
    const char *subject = oauth_claim(root, "subject", "sub");
    const char *issuer = oauth_claim(root, "issuer", "iss");
    const char *access = json_text(json_member(root, "access_token"));
    const Json *rotation = json_member(root, "refresh_token");
    const char *refresh = rotation ? json_text(rotation) : prior ? prior->refresh : NULL;
    if (g_ascii_strcasecmp(json_text(json_member(root, "token_type")), "Bearer") ||
        g_strcmp0(issuer, EX_ACCOUNT_ISSUER) || (prior && g_strcmp0(prior->subject, subject)) ||
        !oauth_valid(subject, access, refresh)) return NULL;
    gint64 expires = 0;
    const Json *ttl = json_member(root, "expires_in");
    if (ttl) {
        gint64 now = g_get_real_time();
        if (ttl->kind != J_NUMBER || ttl->number < 0 ||
            ttl->number > (G_MAXINT64 - now) / G_USEC_PER_SEC ||
            (double)(gint64)ttl->number != ttl->number || (!prior && !ttl->number)) return NULL;
        expires = now + (gint64)ttl->number * G_USEC_PER_SEC;
    }
    OAuthSession *next = g_new0(OAuthSession, 1);
    *next = (OAuthSession){g_strdup(subject), g_strdup(access), g_strdup(refresh), expires};
    return next;
}

static OAuthSession *oauth_redeem(char *form, const OAuthSession *prior, GCancellable *cancel,
                                  bool *expired, long *response) {
    long status;
    GBytes *reply = oauth_http(form, NULL, cancel, &status);
    oauth_drop(form);
    if (response) *response = status;
    if (!reply) return NULL;
    Document *doc = g_new0(Document, 1);
    const Json *root = oauth_document(doc, reply);
    OAuthSession *next = NULL;
    if (root && status >= 200 && status < 300) next = oauth_tokens(root, prior);
    // A transport failure or malformed refusal is not proof of a revoked grant.
    if (expired && (status == 400 || status == 401) && root &&
        !strcmp(json_text(json_member(root, "error")), "invalid_grant")) *expired = true;
    oauth_wipe(doc, sizeof *doc);
    g_free(doc);
    g_bytes_unref(reply);
    return next;
}

static inline OAuthSession *oauth_exchange(OAuthFlow *flow, const char *uri, GCancellable *cancel) {
    GHashTable *args = oauth_callback(flow, uri);
    if (!args) return NULL;
    flow->used = true;
    const char *code = g_hash_table_lookup(args, "code");
    OAuthSession *session = NULL;
    if (code) {
        char *encoded = g_uri_escape_string(code, NULL, FALSE);
        char *client = g_uri_escape_string(EX_ACCOUNT_CLIENT, NULL, FALSE);
        char *callback = g_uri_escape_string(EX_ACCOUNT_CALLBACK, NULL, FALSE);
        char *form = g_strdup_printf("grant_type=authorization_code&client_id=%s&redirect_uri=%s"
                                     "&code=%s&code_verifier=%s", client, callback, encoded, flow->verifier);
        oauth_drop(encoded);
        g_free(client);
        g_free(callback);
        session = oauth_redeem(form, NULL, cancel, NULL, &flow->status);
        if (session && !oauth_identity_ok(session->subject, code, flow->verifier))
            g_clear_pointer(&session, oauth_session_free);
    }
    g_hash_table_unref(args);
    return session;
}

static GBytes *oauth_read_profile(OAuthSession *session, GCancellable *cancel, long *status) {
    GBytes *reply = oauth_http(NULL, session->access, cancel, status);
    if (!reply) return NULL;
    bool ok = false;
    if (*status >= 200 && *status < 300) {
        Document *doc = g_new0(Document, 1);
        const Json *root = oauth_document(doc, reply);
        ok = root && !strcmp(json_text(json_member(root, "subject")), session->subject);
        g_free(doc);
    }
    if (!ok) g_clear_pointer(&reply, g_bytes_unref);
    return reply;
}

// Persist a rotated grant even if the second profile read fails. Only one
// retry is allowed, and a transient endpoint failure must not clear a login.
static inline GBytes *oauth_profile(OAuthSession *session, GCancellable *cancel,
                                    bool *refreshed, bool *expired) {
    *refreshed = *expired = false;
    if (!session || g_cancellable_is_cancelled(cancel)) return NULL;
    long status = 0;
    if (!session->expires || session->expires > g_get_real_time()) {
        GBytes *reply = oauth_read_profile(session, cancel, &status);
        if (reply || status != 401 || g_cancellable_is_cancelled(cancel)) return reply;
    }
    // A profile's 401 alone is not a revocation of the session.
    if (!session->refresh) return NULL;
    char *token = g_uri_escape_string(session->refresh, NULL, FALSE);
    char *client = g_uri_escape_string(EX_ACCOUNT_CLIENT, NULL, FALSE);
    char *form = g_strdup_printf("grant_type=refresh_token&refresh_token=%s&client_id=%s", token, client);
    oauth_drop(token);
    g_free(client);
    OAuthSession *next = oauth_redeem(form, session, cancel, expired, NULL);
    if (!next) return NULL;
    OAuthSession old = *session;
    *session = *next;
    *next = old;
    oauth_session_free(next);
    *refreshed = true;
    if (session->expires && session->expires <= g_get_real_time()) return NULL;
    return oauth_read_profile(session, cancel, &status);
}
