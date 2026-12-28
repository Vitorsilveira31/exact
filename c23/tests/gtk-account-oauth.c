// Driven by gtk-account-oauth.py with a new loopback server for each run.
#include "exact.h"
#include <gio/gio.h>
#include <curl/curl.h>
#include <stdio.h>
#include <string.h>

static const char *fixture_issuer;
#define EX_ACCOUNT_ISSUER fixture_issuer
#define EX_ACCOUNT_CLIENT "public client+1"
#define EX_ACCOUNT_SCOPES "openid profile"
#define EX_ACCOUNT_CALLBACK "com.example.book:/oauth"
#include "desktop/gtk-account-oauth.h"

static gpointer cancel_worker(gpointer token) {
    g_usleep(100000);
    g_cancellable_cancel(token);
    return NULL;
}

static void roundtrip(OAuthSession **active) {
    GBytes *secret = oauth_encode(*active);
    g_assert_nonnull(secret);
    oauth_session_free(*active);
    *active = oauth_decode(secret);
    g_assert_nonnull(*active);
    g_assert_true(!strcmp(oauth_subject(*active), "alice"));
    const char *saved = fixture_issuer;
    fixture_issuer = "http://127.0.0.1:42";
    g_assert_null(oauth_decode(secret));
    fixture_issuer = saved;
    GBytes *truncated = g_bytes_new_from_bytes(secret, 0, g_bytes_get_size(secret) - 1);
    g_assert_null(oauth_decode(truncated));
    g_bytes_unref(truncated);
    gsize length;
    const guchar *data = g_bytes_get_data(secret, &length);
    guchar *copy = g_memdup2(data, length);
    copy[0] ^= 1;
    GBytes *changed = g_bytes_new_take(copy, length);
    g_assert_null(oauth_decode(changed));
    g_bytes_unref(changed);
    g_bytes_unref(secret);
}

static char *callback(OAuthFlow *flow) {
    const char *url = oauth_url(flow);
    GHashTable *args = g_uri_parse_params(strchr(url, '?') + 1, -1, "&", G_URI_PARAMS_WWW_FORM, NULL);
    g_assert_nonnull(args);
    const char *state = g_hash_table_lookup(args, "state");
    g_assert_nonnull(state);
    const char *invalid[] = {
        "com.example.book://oauth?state=%s&code=ok",
        EX_ACCOUNT_CALLBACK "?code=bad&state=x%s",
        EX_ACCOUNT_CALLBACK "?code=bad&state=%s&i%%73s=http://127.0.0.1:42",
        EX_ACCOUNT_CALLBACK "?state=%s&code=a&co%%64e=b",
        EX_ACCOUNT_CALLBACK "?state=%s&code=ok&state=",
        EX_ACCOUNT_CALLBACK "?state=%s&code=",
        EX_ACCOUNT_CALLBACK "?state=%s&code=ok#frag",
        EX_ACCOUNT_CALLBACK "?state=%s&code=ok%%00suffix",
        EX_ACCOUNT_CALLBACK "?state=%s&code=ok&error=access_denied"
    };
    for (guint i = 0; i < G_N_ELEMENTS(invalid); ++i) {
        char *bad = g_strdup_printf(invalid[i], state);
        g_assert_false(oauth_matches(flow, bad));
        g_assert_null(oauth_exchange(flow, bad, NULL));
        g_free(bad);
    }
    char *denied = g_strdup_printf(EX_ACCOUNT_CALLBACK "?state=%s&error=access_denied", state);
    g_assert_true(oauth_matches(flow, denied));
    g_assert_true(!g_strcmp0(oauth_denial(flow, denied), "access_denied"));
    g_free(denied);
    char *encoded = g_uri_escape_string(fixture_issuer, NULL, FALSE);
    char *uri = g_strdup_printf(EX_ACCOUNT_CALLBACK "?state=%s&code=grant%%2B%%3D%%26&iss=%s", state, encoded);
    g_free(encoded);
    g_hash_table_unref(args);
    return uri;
}

int main(int argc, char **argv) {
    g_assert_cmpint(argc, ==, 3);
    fixture_issuer = argv[1];
    const char *mode = argv[2];
    g_assert_cmpint(curl_global_init(CURL_GLOBAL_DEFAULT), ==, CURLE_OK);
    OAuthFlow *flow = oauth_begin();
    if (!strcmp(mode, "invalid-config")) {
        g_assert_null(flow);
        curl_global_cleanup();
        return 0;
    }
    g_assert_nonnull(flow);
    char *uri = callback(flow);
    g_assert_true(oauth_matches(flow, uri));
    OAuthFlow *other = oauth_begin();
    g_assert_false(oauth_matches(other, uri));
    oauth_flow_free(other);
    // Only the fixture receives this public authorization URL. No browser is started.
    puts(oauth_url(flow));
    fflush(stdout);
    g_assert_cmpint(getchar(), ==, '\n');
    GCancellable *cancel = g_cancellable_new();
    if (!strcmp(mode, "cancel")) g_cancellable_cancel(cancel);
    GThread *worker = !strcmp(mode, "interrupt") ? g_thread_new("stop", cancel_worker, cancel) : NULL;
    OAuthSession *active = oauth_exchange(flow, uri, cancel);
    if (worker) g_thread_join(worker);
    if (worker || !strcmp(mode, "cancel") || !strcmp(mode, "oversize")) g_assert_cmpint(flow->status, ==, 0);
    else if (!strcmp(mode, "reject")) g_assert_true(flow->status == 200 || flow->status == 302);
    else g_assert_cmpint(flow->status, ==, 200);
    g_assert_false(oauth_matches(flow, uri));
    g_assert_null(oauth_exchange(flow, uri, cancel));
    oauth_flow_free(flow);
    g_free(uri);
    if (!strcmp(mode, "reject") || !strcmp(mode, "oversize") || worker || !strcmp(mode, "cancel")) {
        g_assert_null(active);
    } else {
        g_assert_nonnull(active);
        // Deterministic expiration, including the subsequent process restore.
        if (!strcmp(mode, "rotated-expiry")) active->expires = 1;
        roundtrip(&active);
        bool expired = false, refreshed = false;
        if (!strcmp(mode, "cancel-profile")) g_cancellable_cancel(cancel);
        GBytes *profile = oauth_profile(active, cancel, &refreshed, &expired);
        g_assert_cmpint(refreshed, ==, g_str_has_prefix(mode, "rotated"));
        g_assert_cmpint(expired, ==, !strcmp(mode, "expired"));
        if (!strcmp(mode, "ok") || (refreshed && strcmp(mode, "rotated-failed"))) {
            g_assert_nonnull(profile);
            gsize size;
            const char *raw = g_bytes_get_data(profile, &size);
            const char expected[] = "{\"subject\":\"alice\",\"name\":\"Alice\"}";
            g_assert_true(size == sizeof expected - 1 && !memcmp(raw, expected, size));
            g_bytes_unref(profile);
        } else g_assert_null(profile);
        if (refreshed) roundtrip(&active);
        if (!strcmp(mode, "rotated-again")) {
            // A refresh answer may omit refresh_token. A restored session
            // must still be able to use the original refresh token.
            profile = oauth_profile(active, cancel, &refreshed, &expired);
            g_assert_true(refreshed && !expired && profile);
            g_bytes_unref(profile);
        }
        oauth_session_free(active);
    }
    g_object_unref(cancel);
    curl_global_cleanup();
    return 0;
}
