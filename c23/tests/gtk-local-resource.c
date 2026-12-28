// host/linux/src/local.rs over a private C23 directory. Use the real
// seed, request URLs and mutation payloads emitted by the Notes app.
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include "exact.h"
#define EX_CONFIG
#include <app.h>
#undef EX_CONFIG
#include "desktop/gtk-local-resource.h"

static void request(const char *method, const char *url, const char *body, int expected, const char *text) {
    GString *reply = g_string_new(NULL);
    g_assert_cmpint(local_fetch(&store, method, url, body, reply), ==, expected);
    g_assert_cmpstr(reply->str, ==, text);
    g_string_free(reply, TRUE);
}

#define ITEM EX_LOCAL_URL "/2"
#define GET_ONE "{\"id\":2,\"title\":\"Ideas\"}"
#define PATCH "{\"id\":\"2\",\"title\":\"Café \\\"tea\\\" \\\\ and \\t ☕\"}"
#define EDITED "{\"id\":2,\"title\":\"Café \\\"tea\\\" \\\\ and \\t ☕\"}"

int main(void) {
    LocalResource second = {.directory = -1};
    g_assert_true(local_boot());
    g_assert_cmpstr(store.schema, ==, "58a6febdc1cf3d65336495522a2fe7efe126cb0ef66eb15460641b38bb2696ca");
    g_assert_false(local_open(&second, EX_LOCAL_APP_ID, EX_LOCAL_URL, EX_LOCAL_SEED));
    request("GET", EX_LOCAL_URL, "", 200, "[{\"id\":1,\"title\":\"Groceries\"}," GET_ONE "]");
    request("GET", ITEM, "", 200, GET_ONE);
    request("GET", EX_LOCAL_URL "/02", "", 404, "null");
    request("GET", EX_LOCAL_URL "/3", "", 404, "null");
    request("GET", EX_LOCAL_URL "/2?x", "", 404, "null");
    request("GET", "https://another.example/notes", "", 404, "null");
    request("POST", ITEM, "", 405, "null");
    request("PATCH", EX_LOCAL_URL, PATCH, 404, "null");
    const char *invalid[] = {"{", "[]", "{}", "{\"id\":2,\"title\":\"bad\"}",
        "{\"id\":\"1\",\"title\":\"bad\"}", "{\"id\":\"2\",\"title\":1}",
        "{\"id\":\"2\",\"title\":\"bad\",\"extra\":1}", "{\"id\":\"2\",\"title\":\"\\n\"}",
        "{\"id\":\"2\",\"title\":\"\\r\"}", "{\"id\":\"2\",\"title\":\"\\u0000\"}"};
    for (guint i=0; i<G_N_ELEMENTS(invalid); ++i) request("PATCH", ITEM, invalid[i], 400, "null");
    request("GET", ITEM, "", 200, GET_ONE);
    request("PATCH", ITEM, PATCH, 200, EDITED);
    local_close();
    g_assert_false(local_open(&second, EX_LOCAL_APP_ID, EX_LOCAL_URL "/changed", EX_LOCAL_SEED));
    g_assert_false(local_open(&second, EX_LOCAL_APP_ID, EX_LOCAL_URL,
        "[{\"id\":2,\"title\":\"Ideas\"},{\"id\":1,\"title\":\"Groceries\"}]"));
    g_assert_true(local_boot());
    request("GET", ITEM, "", 200, EDITED);
    request("PATCH", ITEM, "{\"id\":\"2\",\"title\":\"\"}", 200, "{\"id\":2,\"title\":\"\"}");
    local_close();

    // A new release may amend the shipped titles without replacing live data.
    g_assert_true(local_open(&store, EX_LOCAL_APP_ID, EX_LOCAL_URL,
        "[{\"id\":1,\"title\":\"new\"},{\"id\":2,\"title\":\"seed\"}]"));
    request("GET", ITEM, "", 200, "{\"id\":2,\"title\":\"\"}");
    char *path = g_build_filename(g_get_user_data_dir(), "exact-c23", "apps", EX_LOCAL_APP_ID,
                                  "Local", "selector", NULL);
    struct stat st;
    g_assert_cmpint(g_stat(path,&st), ==, 0);
    g_assert_cmpint(st.st_mode & 0777, ==, 0600);
    g_assert_true(g_file_set_contents(path, "invalid", -1, NULL));
    request("PATCH", ITEM, PATCH, 507, "null");
    request("GET", ITEM, "", 200, "{\"id\":2,\"title\":\"\"}");
    local_close();
    g_assert_false(local_boot());
    char *contents;
    g_assert_true(g_file_get_contents(path, &contents, NULL, NULL));
    g_assert_cmpstr(contents, ==, "invalid");
    g_free(contents);
    const char *malformed[] = {
        "{\"format\":1.0,\"schema\":\"%s\",\"rows\":" EX_LOCAL_SEED "}",
        "{\"format\":1,\"schema\":\"%s\",\"rows\":[{\"id\":1e0,\"title\":\"A\"},{\"id\":2,\"title\":\"B\"}]}",
        "{\"format\":1,\"schema\":\"%s\",\"rows\":[{\"id\":2,\"title\":\"B\"},{\"id\":1,\"title\":\"A\"}]}"
    };
    for (guint j = 0; j < G_N_ELEMENTS(malformed); ++j) {
        g_autofree char *bad = g_strdup_printf(malformed[j],
            "58a6febdc1cf3d65336495522a2fe7efe126cb0ef66eb15460641b38bb2696ca");
        g_assert_true(g_file_set_contents(path, bad, -1, NULL));
        g_assert_cmpint(g_chmod(path, 0600), ==, 0);
        g_assert_false(local_open(&second, EX_LOCAL_APP_ID, EX_LOCAL_URL, EX_LOCAL_SEED));
    }
    g_assert_cmpint(g_unlink(path), ==, 0);
    g_assert_cmpint(symlink("/dev/null", path), ==, 0);
    g_assert_false(local_boot());
    g_free(path);
    puts("Local binding passed seed, request, restart, compatibility, locking and rollback checks");
}
