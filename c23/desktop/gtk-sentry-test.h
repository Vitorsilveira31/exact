extern void wait_reports(void);
static gint test_displays, test_errors, test_notes, test_messages, test_invalid;
static char first_event[33], last_event[33];

long test_report(const char *url, const char *body) {
    if (strcmp(url, "http://127.0.0.1:48761/api/1/envelope/?sentry_key=public&sentry_version=7")) {
        g_atomic_int_inc(&test_invalid);
        return 0;
    }
    char id[33];
    if (sscanf(body, "{\"event_id\":\"%32[a-f0-9]\"", id) != 1 || strlen(id) != 32 ||
        !strstr(body, "\"dsn\":\"http://public@127.0.0.1:48761/1\"")) {
        g_atomic_int_inc(&test_invalid);
        return 0;
    }
    if (strstr(body, "\"transaction\":\"Checkout\"")) {
        if (!(strstr(body, "time_to_initial_display") && strstr(body, "time_to_full_display")))
            g_atomic_int_inc(&test_invalid);
        g_atomic_int_inc(&test_displays);
    } else if (strstr(body, "\"type\":\"CheckoutError\"")) {
        if (!strstr(body, "demo-customer") || !strstr(body, "The coupon has expired."))
            g_atomic_int_inc(&test_invalid);
        g_strlcpy(first_event, id, sizeof first_event);
        g_atomic_int_inc(&test_errors);
    } else if (strstr(body, "\"type\":\"feedback\"")) {
        char *associated = g_strdup_printf("\"associated_event_id\":\"%s\"", first_event);
        if (!strcmp(id, first_event) || !strstr(body, associated) || !strstr(body, "\"message\":\"Try again\""))
            g_atomic_int_inc(&test_invalid);
        g_free(associated);
        if (g_atomic_int_add(&test_notes, 1) == 0) return 503;
    } else if (strstr(body, "Checkout opened")) {
        if (strstr(body, "demo-customer") || strstr(body, "\"user\"") || !strcmp(id, first_event))
            g_atomic_int_inc(&test_invalid);
        g_strlcpy(last_event, id, sizeof last_event);
        if (g_atomic_int_add(&test_messages, 1) == 0) return 0;
    } else g_atomic_int_inc(&test_invalid);
    return 202;
}

static void check_sentry(void) {
    CHECK(named_widget(window, "Sentry Local"));
    for (int i = 0; !g_atomic_int_get(&test_displays) && i < 150; ++i) modern_idle(20);
    wait_reports();
    CHECK(g_atomic_int_get(&test_displays) == 1);
    tap("send");
    CHECK(named_widget(window, "Capturing event..."));
    CHECK(!gtk_widget_get_sensitive(find(window, "message")));
    wait_reports();
    CHECK(g_atomic_int_get(&test_errors) == 1);
    text("event-id", first_event);
    CHECK(find(window, "feedback") && !gtk_widget_get_sensitive(find(window, "feedback")));
    edit("note", "  Try again  ", FALSE);
    tap("feedback");
    wait_reports();
    CHECK(named_widget(window, "Couldn’t capture feedback. Try again."));
    tap("feedback");
    wait_reports();
    text("feedback-sent", "Feedback queued for this event.");
    CHECK(g_atomic_int_get(&test_notes) == 2 && !find(window, "note"));
    tap("message");
    wait_reports();
    CHECK(named_widget(window, "No event ID. Check the reporting settings."));
    tap("message");
    wait_reports();
    text("event-id", last_event);
    CHECK(find(window, "note") && !find(window, "feedback-sent"));
    CHECK(g_atomic_int_get(&test_messages) == 2 && !g_atomic_int_get(&test_invalid));
}
