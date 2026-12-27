// The test transport holds two workers until a separate release arrives.
// Only the URL, body, method and callback cross the worker boundary.
static gint gates, admitted, arrivals[5], inflight, cancelled_reads;

long test_local(const char *url, bool post, curl_write_callback emit, void *data, GCancellable *cancel) {
    char reply[256];
    int count, errors, wave, lane;
    long status = 200;
    if (sscanf(url, "http://127.0.0.1:4320/api/open?count=%d&errors=%d", &count, &errors) == 2) {
        g_assert_true(post);
        wave = g_atomic_int_add(&admitted, 1) + 1;
        g_assert_cmpint(wave, <=, 4);
        g_assert_cmpint(count, ==, wave <= 2 ? 128 : 6);
        g_assert_cmpint(errors, ==, wave <= 2 ? 50 : 0);
        g_snprintf(reply, sizeof reply, "{\"id\":%d,\"count\":%d}", wave, count);
    } else if (sscanf(url, "http://127.0.0.1:4319/api/hold?wave=%d&lane=%d", &wave, &lane) == 2) {
        g_assert_false(post);
        g_assert_cmpint(wave, >=, 1);
        g_assert_cmpint(wave, <=, 4);
        g_assert_cmpint(g_atomic_int_add(&inflight, 1), <, 2);
        g_atomic_int_inc(&arrivals[wave]);
        gint64 until = g_get_monotonic_time() + 30 * G_USEC_PER_SEC;
        while (g_atomic_int_get(&gates) < wave && !g_cancellable_is_cancelled(cancel)) {
            g_assert_cmpint(g_get_monotonic_time(), <, until);
            g_usleep(1000);
        }
        g_atomic_int_add(&inflight, -1);
        if (g_cancellable_is_cancelled(cancel)) {
            g_atomic_int_inc(&cancelled_reads);
            return 0;
        }
        if (wave == 2 && lane == 1) {
            char excess[4097] = {0};
            g_assert_cmpuint(emit(excess, 1, sizeof excess, data), ==, 0);
            return 200;
        }
        if (wave == 2 && lane % 2) status = 503;
        g_snprintf(reply, sizeof reply, "{\"wave\":%d,\"lane\":%d,\"value\":\"wave %d lane %d\"}",
                   wave, lane, wave, lane);
    } else if (!strcmp(url, "http://127.0.0.1:4320/api/stats")) {
        g_assert_false(post);
        int n = g_atomic_int_get(&inflight);
        g_snprintf(reply, sizeof reply, "{\"message\":\"snapshot\",\"received\":%d,\"held\":%d,\"issued\":0}", n, n);
    } else if (sscanf(url, "http://127.0.0.1:4320/api/release?wave=%d", &wave) == 1) {
        g_assert_true(post);
        g_assert_cmpint(wave, ==, g_atomic_int_get(&admitted) == 2 ? 2 : 0);
        g_atomic_int_set(&gates, wave ? wave : g_atomic_int_get(&admitted));
        g_strlcpy(reply, "{\"message\":\"released\"}", sizeof reply);
    } else g_error("Unexpected local URL %s", url);
    g_assert_cmpuint(emit(reply, 1, strlen(reply), data), ==, strlen(reply));
    return status;
}

static void wave_ready(int wave, const char *id, const char *label) {
    bool timed_out = false;
    guint deadline = g_timeout_add_seconds(12, expire, &timed_out);
    while (!timed_out) {
        GtkWidget *w = find(window, id);
        if (g_atomic_int_get(&arrivals[wave]) >= 2 && GTK_IS_LABEL(w) &&
            !g_strcmp0(gtk_label_get_text(GTK_LABEL(w)), label)) break;
        g_main_context_iteration(NULL, TRUE);
    }
    if (!timed_out) g_source_remove(deadline);
    CHECK(!timed_out);
    text(id, label);
}

static void check_storm(void) {
    text("wave-status", "No active wave.");
    tap("count-128");
    tap("errors-50");
    tap("start-wave");
    wave_ready(1, "pending-count", "128 pending lanes");
    text("result-127", "Pending — no current result yet");
    tap("navigate-away");
    CHECK(find(window, "away-screen") && !find(window, "results"));
    tap("start-wave");
    wave_ready(2, "pending-count", "128 pending lanes");
    CHECK(g_atomic_int_get(&cancelled_reads) == 2 && g_atomic_int_get(&arrivals[1]) == 2);
    edit("stress-input", "while held", FALSE);
    tap("interact");
    tap("inspect-fixture");
    wave_ready(2, "fixture-counts", "Fixture snapshot: 2 received · 0 responses issued · 2 held");
    text("interaction-count", "Still interactive: 1 click");
    tap("release-wave");
    tap("interact");
    drain_requests();
    text("stress-echo", "while held");
    text("interaction-count", "Still interactive: 2 clicks");
    text("fixture-message", "released");
    text("pending-count", "0 pending lanes");
    text("valid-count", "64 valid successes in this wave");
    text("failed-count", "64 failed or invalid replies in this wave");
    text("result-0", "VALID · wave 2 lane 0");
    text("result-1", "FAILED · Oversized fixture reply");
    text("result-127", "FAILED · HTTP 503");
    CHECK(g_atomic_int_get(&arrivals[2]) == 128);
    tap("count-6");
    tap("errors-0");
    tap("start-wave");
    wave_ready(3, "pending-count", "6 pending lanes");
    tap("release-all");
    drain_requests();
    text("result-5", "VALID · wave 3 lane 5");
    text("valid-count", "6 valid successes in this wave");
    CHECK(!find(window, "result-6"));
    // Close while the data workers still hold requests.
    tap("start-wave");
    wave_ready(4, "pending-count", "6 pending lanes");
}
