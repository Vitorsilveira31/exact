#ifdef EX_HTTP_HOST
extern bool allows_note(const char *url, const char *method);
static gint note_reads, note_lists, note_holds, note_cancelled, note_patches, note_bad;

long test_note(const char *url, bool patch, const char *body, curl_write_callback output, void *data,
               GCancellable *cancel) {
    static const char base[] = "https://notes.example/notes";
    if (!g_str_has_prefix(url, base)) return 0;
    const char *suffix = url + sizeof base - 1;
    const char *one = "{\"id\":1,\"title\":\"Groceries\"}";
    const char *two = "{\"id\":2,\"title\":\"Ideas\"}";
    const char *saved = "{\"id\":2,\"title\":\"Ideas, sorted\"}";
    const char *reply = NULL;
    char list[256];
    if (patch && !strcmp(suffix, "/2")) {
        int n = g_atomic_int_add(&note_patches, 1);
        const char *expected = n < 2 ? "{\"id\":\"2\",\"title\":\"Ideas, sorted\"}" :
                                      "{\"id\":\"2\",\"title\":\"\"}";
        if (strcmp(body, expected)) g_atomic_int_inc(&note_bad);
        if (!n) return 503;
        reply = n == 1 ? saved : "{\"id\":2,\"title\":\"\"}";
    } else if (!patch && !*body && !*suffix) {
        int n = g_atomic_int_add(&note_lists, 1);
        if (n == 0) return 503;
        if (n == 1) one = "{\"id\":1,\"title\":\"Groceries\",\"pinned\":true}";
        g_snprintf(list, sizeof list, "[%s,%s]", one, n <= 2 ? two :
                   n == 3 ? saved : "{\"id\":2,\"title\":\"\"}");
        reply = list;
    } else if (!patch && !*body && !strcmp(suffix, "/1")) {
        if (g_atomic_int_add(&note_reads, 1) == 0) return 503;
        reply = one;
    } else if (!patch && !*body && !strcmp(suffix, "/2")) {
        if (!g_atomic_int_add(&note_holds, 1)) {
            for (int i = 0; i < 300 && !g_cancellable_is_cancelled(cancel); ++i) g_usleep(10000);
            if (g_cancellable_is_cancelled(cancel)) g_atomic_int_inc(&note_cancelled);
        }
        reply = two;
    } else {
        g_atomic_int_inc(&note_bad);
        return 404;
    }
    size_t n = strlen(reply);
    return output((char *)reply, 1, n, data) == n ? 200 : 0;
}

static void check_notes(void) {
    CHECK(allows_note("https://notes.example/notes", "GET"));
    CHECK(allows_note("https://notes.example/notes/2", "PATCH"));
    CHECK(!allows_note("https://notes.example/notes", "PATCH"));
    CHECK(!allows_note("http://notes.example/notes/2", "PATCH"));
    CHECK(!allows_note("https://notes.example/notes/2?other", "GET"));
    CHECK(!allows_note("https://notes.example/notes/2/more", "PATCH"));
    drain_requests();
    CHECK(find(window, "retry-list"));
    CHECK(gtk_test_visit("/notes/1"));
    tap("save");
    drain_requests();
    CHECK(!g_atomic_int_get(&note_patches));
    CHECK(find(window, "retry-list") && find(window, "retry-detail"));
    edit("title", "Remember this", false);
    tap("retry-detail");
    drain_requests();
    CHECK(find(window, "retry-list") && !find(window, "retry-detail"));
    inventory_entry("title", "Remember this");
    tap("retry-list");
    drain_requests();
    inventory_entry("title", "Remember this");
    CHECK(!find(window, "retry-list"));
    key(window, GDK_KEY_Back, 0);
    CHECK(find(window, "row-1") && find(window, "row-2"));
    CHECK(find(window, "pinned-1") && !find(window, "pinned-2"));
    tap("row-2");
    for (int i = 0; i < 50 && !g_atomic_int_get(&note_holds); ++i) modern_idle(10);
    inventory_entry("title", "");
    key(window, GDK_KEY_Back, 0);
    drain_requests();
    CHECK(g_atomic_int_get(&note_cancelled) == 1);
    CHECK(!find(window, "title") && find(window, "row-2"));
    tap("row-2");
    drain_requests();
    inventory_entry("title", "Ideas");
    edit("title", "Ideas, sorted", false);
    tap("save");
    drain_requests();
    CHECK(find(window, "error") && g_atomic_int_get(&note_lists) == 3);
    inventory_entry("title", "Ideas, sorted");
    tap("save");
    drain_requests();
    CHECK(!find(window, "error") && g_atomic_int_get(&note_lists) == 4);
    key(window, GDK_KEY_Back, 0);
    CHECK(named_widget(window, "Ideas, sorted"));
    tap("row-2");
    drain_requests();
    edit("title", "", false);
    tap("save");
    drain_requests();
    CHECK(!g_atomic_int_get(&note_bad) && g_atomic_int_get(&note_patches) == 3);
    CHECK(gtk_test_visit("/unlisted") && find(window, "not-found"));
    tap("not-found-home");
    CHECK(find(window, "list"));
}
#endif
